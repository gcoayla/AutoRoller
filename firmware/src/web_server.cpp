#include "web_server.h"

#include <algorithm>
#include <atomic>
#include <new>

#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <AsyncJson.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <Update.h>
#include <WiFi.h>

#include "ble_provisioning.h"
#include "buttons.h"
#include "config.h"
#include "motor_controller.h"
#include "mqtt_client.h"
#include "scheduler.h"
#include "settings_lock.h"
#include "time_sync.h"
#include "validation.h"
#include "wifi_manager.h"

namespace web {

static AsyncWebServer     server(AUTOROLLER_HTTP_PORT);
static AsyncWebSocket     ws("/ws");
static storage::Settings* s_settings = nullptr;

static uint32_t           s_lastPushMs  = 0;
static uint32_t           s_lastCleanMs = 0;
static int32_t            s_lastPushPos = INT32_MIN;
static int32_t            s_lastPushMax = INT32_MIN;
static uint8_t            s_lastPushSt  = 255;
static bool               s_lastPushCal = false;
static bool               s_lastPushBle = false;

static bool               s_arduinoOtaActive = false;

// Estado OTA HTTP
static std::atomic<bool>                   s_otaInProgress{false};
static std::atomic<AsyncWebServerRequest*> s_otaOwner{nullptr};
static std::atomic<size_t>                 s_otaBytes{0};
static std::atomic<bool>                   s_otaFailed{false};
static std::atomic<bool>                   s_otaStarted{false};
static std::atomic<bool>                   s_otaFinalized{false};

// ----------------------------------------------------------------------------
//  Headers de seguridad HTTP
// ----------------------------------------------------------------------------
static void addSecurityHeaders(AsyncWebServerResponse* resp, bool noStore) {
    if (!resp) return;
    resp->addHeader("X-Content-Type-Options", "nosniff");
    resp->addHeader("X-Frame-Options", "DENY");
    resp->addHeader("Referrer-Policy", "no-referrer");
    if (noStore) {
        resp->addHeader("Cache-Control", "no-store");
    }
}

static void sendJson(AsyncWebServerRequest* req, int code, const String& json) {
    auto* resp = req->beginResponse(code, "application/json", json);
    addSecurityHeaders(resp, /*noStore=*/true);
    req->send(resp);
}

// ----------------------------------------------------------------------------
//  Auth por token (constant-time) + rate limiter por IP (10 fallos/60s -> 30s)
// ----------------------------------------------------------------------------
struct AuthFailSlot {
    uint32_t ip            = 0;
    uint8_t  fails         = 0;
    uint32_t windowStartMs = 0;
    uint32_t lockedUntilMs = 0;
};

static constexpr size_t   AUTH_SLOTS      = 8;
static constexpr uint8_t  AUTH_MAX_FAILS  = 10;
static constexpr uint32_t AUTH_WINDOW_MS  = 60000UL;
static constexpr uint32_t AUTH_LOCKOUT_MS = 30000UL;
static AuthFailSlot       s_authFails[AUTH_SLOTS];
static portMUX_TYPE       s_authMux = portMUX_INITIALIZER_UNLOCKED;

static uint32_t requestIpKey(AsyncWebServerRequest* req) {
    if (!req || !req->client()) return 0;
    return static_cast<uint32_t>(req->client()->remoteIP());
}

static bool isRateLimited(uint32_t ip, uint32_t* retryAfterS = nullptr) {
    if (ip == 0) return false;
    uint32_t now = millis();
    portENTER_CRITICAL(&s_authMux);
    for (auto& slot : s_authFails) {
        if (slot.ip == ip) {
            if (slot.lockedUntilMs != 0 && static_cast<int32_t>(slot.lockedUntilMs - now) > 0) {
                if (retryAfterS) *retryAfterS = (slot.lockedUntilMs - now + 999) / 1000;
                portEXIT_CRITICAL(&s_authMux);
                return true;
            }
            if (slot.lockedUntilMs != 0 && static_cast<int32_t>(now - slot.lockedUntilMs) >= 0) {
                slot = AuthFailSlot{};
            }
            break;
        }
    }
    portEXIT_CRITICAL(&s_authMux);
    return false;
}

static void recordAuthResult(uint32_t ip, bool ok) {
    if (ip == 0) return;
    uint32_t now = millis();
    portENTER_CRITICAL(&s_authMux);
    int freeIdx = -1;
    int oldestIdx = 0;
    uint32_t oldestMs = UINT32_MAX;
    for (size_t i = 0; i < AUTH_SLOTS; ++i) {
        auto& slot = s_authFails[i];
        if (slot.ip == ip) {
            if (ok) {
                slot = AuthFailSlot{};
            } else {
                if ((now - slot.windowStartMs) > AUTH_WINDOW_MS) {
                    slot.fails = 1;
                    slot.windowStartMs = now;
                } else {
                    if (slot.fails < 255) slot.fails++;
                }
                if (slot.fails >= AUTH_MAX_FAILS) {
                    slot.lockedUntilMs = now + AUTH_LOCKOUT_MS;
                }
            }
            portEXIT_CRITICAL(&s_authMux);
            return;
        }
        if (slot.ip == 0 && freeIdx < 0) freeIdx = static_cast<int>(i);
        if (slot.windowStartMs < oldestMs) {
            oldestMs = slot.windowStartMs;
            oldestIdx = static_cast<int>(i);
        }
    }
    if (!ok) {
        int idx = (freeIdx >= 0) ? freeIdx : oldestIdx;
        s_authFails[idx].ip            = ip;
        s_authFails[idx].fails         = 1;
        s_authFails[idx].windowStartMs = now;
        s_authFails[idx].lockedUntilMs = 0;
    }
    portEXIT_CRITICAL(&s_authMux);
}

static String snapshotToken() {
    SettingsLock l;
    return s_settings ? s_settings->api_token : String("");
}

static bool tokenMatches(const String& candidate, const String& expected) {
    return validation::constantTimeEquals(
        candidate.c_str(), candidate.length(),
        expected.c_str(), expected.length());
}

static bool checkTokenNoRateLimit(AsyncWebServerRequest* req) {
    String tok = snapshotToken();
    if (tok.length() == 0) return true;
    if (isRateLimited(requestIpKey(req))) return false;
    if (req->hasHeader("Authorization")) {
        String h = req->header("Authorization");
        if (h.startsWith("Bearer ") && tokenMatches(h.substring(7), tok)) return true;
    }
    if (req->hasHeader("X-AutoRoller-Token") &&
        tokenMatches(req->header("X-AutoRoller-Token"), tok)) return true;
    if (req->hasParam("token") &&
        tokenMatches(req->getParam("token")->value(), tok)) return true;
    return false;
}

static bool requestHasToken(AsyncWebServerRequest* req, bool* outProvided = nullptr,
                            bool recordMissing = true) {
    if (outProvided) *outProvided = false;
    String tok = snapshotToken();
    if (tok.length() == 0) return true;

    uint32_t ip = requestIpKey(req);
    if (isRateLimited(ip)) return false;

    bool provided = false;
    bool ok = false;

    if (req->hasHeader("Authorization")) {
        String h = req->header("Authorization");
        if (h.startsWith("Bearer ")) {
            provided = true;
            if (tokenMatches(h.substring(7), tok)) ok = true;
        }
    }
    if (!ok && req->hasHeader("X-AutoRoller-Token")) {
        provided = true;
        if (tokenMatches(req->header("X-AutoRoller-Token"), tok)) ok = true;
    }
    if (!ok && req->hasParam("token")) {
        provided = true;
        if (tokenMatches(req->getParam("token")->value(), tok)) ok = true;
    }
    if (outProvided) *outProvided = provided;
    if (ok || provided || recordMissing) {
        recordAuthResult(ip, ok);
    }
    return ok;
}

static bool authReject(AsyncWebServerRequest* req) {
    String tok = snapshotToken();
    if (tok.length() == 0) return false;

    uint32_t ip = requestIpKey(req);
    uint32_t retryS = 0;
    if (isRateLimited(ip, &retryS)) {
        auto* resp = req->beginResponse(429, "application/json",
                                        "{\"error\":\"too many failed attempts\"}");
        resp->addHeader("Retry-After", String(retryS));
        addSecurityHeaders(resp, true);
        req->send(resp);
        return true;
    }

    if (requestHasToken(req)) return false;

    auto* resp = req->beginResponse(401, "application/json", "{\"error\":\"unauthorized\"}");
    resp->addHeader("WWW-Authenticate", "Bearer realm=\"autoroller\"");
    addSecurityHeaders(resp, true);
    req->send(resp);
    return true;
}

#define AUTH_GUARD(req) do { if (authReject(req)) return; } while (0)

// ----------------------------------------------------------------------------
//  Estado JSON y WebSocket (con auth opcional en primer mensaje {"auth":"..."})
// ----------------------------------------------------------------------------
struct WsClientSlot {
    uint32_t id          = 0;
    bool     used        = false;
    bool     authed      = false;
    uint32_t connectedMs = 0;
    uint32_t ip          = 0;
};

static constexpr size_t   WS_MAX_SLOTS      = 8;
static constexpr uint32_t WS_AUTH_GRACE_MS  = 5000UL;
static WsClientSlot       s_wsSlots[WS_MAX_SLOTS];
static portMUX_TYPE       s_wsMux = portMUX_INITIALIZER_UNLOCKED;

static const char* stateName(motor::State s) {
    switch (s) {
        case motor::State::IDLE:        return "idle";
        case motor::State::MOVING_UP:   return "moving_up";
        case motor::State::MOVING_DOWN: return "moving_down";
        case motor::State::HOMING:      return "homing";
        case motor::State::CALIBRATING: return "calibrating";
        case motor::State::FAULT:       return "fault";
    }
    return "unknown";
}

static String stateJson() {
    String hostname;
    bool mqttOn  = false;
    bool authReq = false;
    {
        SettingsLock l;
        hostname = s_settings->hostname;
        mqttOn   = s_settings->mqtt_enabled;
        authReq  = s_settings->api_token.length() > 0;
    }
    JsonDocument doc;
    doc["device"]        = hostname;
    doc["fw"]            = AUTOROLLER_FIRMWARE_VERSION;
    doc["state"]         = stateName(motor::state());
    doc["position"]      = motor::position();
    doc["max"]           = motor::maxPosition();
    doc["percent"]       = motor::positionPercent();
    doc["calibrated"]    = motor::isCalibrated();
    doc["auth_required"] = authReq;
    doc["wifi_ssid"]     = netcfg::currentSSID();
    doc["wifi_ip"]       = netcfg::currentIP();
    doc["wifi_rssi"]     = WiFi.RSSI();
    doc["mqtt_on"]       = mqttOn;
    doc["mqtt_conn"]     = mqtt::isConnected();
    doc["ble_on"]        = bleprov::isInitialized();
    doc["ble_conn"]      = bleprov::isConnected();
    doc["hw_board"]      = HW_BOARD_NAME;
    doc["hw_driver"]     = HW_DRIVER_NAME;
    doc["hw_led"]        = HW_LED_NAME;
    doc["hw_buttons"]    = HW_BUTTONS_NAME;
    doc["hw_endstops"]   = HW_ENDSTOPS_NAME;
    doc["time"]          = timesync::isSynced() ? timesync::currentLocalDateTime() : String("");
    doc["uptime_s"]      = static_cast<uint32_t>(millis() / 1000UL);
    String out;
    serializeJson(doc, out);
    return out;
}

static bool allocWsSlot(uint32_t id, uint32_t ip, bool authed) {
    uint32_t now = millis();
    portENTER_CRITICAL(&s_wsMux);
    for (auto& s : s_wsSlots) {
        if (s.used && s.id == id) {
            s.authed      = authed;
            s.connectedMs = now;
            s.ip          = ip;
            portEXIT_CRITICAL(&s_wsMux);
            return true;
        }
    }
    for (auto& s : s_wsSlots) {
        if (!s.used) {
            s.id          = id;
            s.used        = true;
            s.authed      = authed;
            s.connectedMs = now;
            s.ip          = ip;
            portEXIT_CRITICAL(&s_wsMux);
            return true;
        }
    }
    portEXIT_CRITICAL(&s_wsMux);
    return false;
}

static void freeWsSlot(uint32_t id) {
    portENTER_CRITICAL(&s_wsMux);
    for (auto& s : s_wsSlots) {
        if (s.used && s.id == id) {
            s.used   = false;
            s.authed = false;
            break;
        }
    }
    portEXIT_CRITICAL(&s_wsMux);
}

static bool getUnauthedWsSlotIp(uint32_t id, uint32_t* outIp) {
    bool found = false;
    portENTER_CRITICAL(&s_wsMux);
    for (auto& s : s_wsSlots) {
        if (s.used && s.id == id) {
            if (!s.authed) {
                if (outIp) *outIp = s.ip;
                found = true;
            }
            break;
        }
    }
    portEXIT_CRITICAL(&s_wsMux);
    return found;
}

static bool markWsSlotAuthed(uint32_t id) {
    bool ok = false;
    portENTER_CRITICAL(&s_wsMux);
    for (auto& s : s_wsSlots) {
        if (s.used && s.id == id) {
            s.authed = true;
            ok = true;
            break;
        }
    }
    portEXIT_CRITICAL(&s_wsMux);
    return ok;
}

static void closeAllWsClients(uint16_t code, const char* reason) {
    uint32_t ids[WS_MAX_SLOTS];
    size_t count = 0;
    portENTER_CRITICAL(&s_wsMux);
    for (auto& slot : s_wsSlots) {
        if (slot.used) {
            ids[count++] = slot.id;
            slot.used    = false;
            slot.authed  = false;
        }
    }
    portEXIT_CRITICAL(&s_wsMux);
    for (size_t i = 0; i < count; ++i) {
        AsyncWebSocketClient* c = ws.client(ids[i]);
        if (c) c->close(code, reason);
    }
}

void pushState() {
    if (ws.count() == 0) return;
    if (!ws.availableForWriteAll()) return;
    String json = stateJson();
    if (snapshotToken().length() == 0) {
        ws.textAll(json);
        return;
    }
    uint32_t ids[WS_MAX_SLOTS];
    size_t count = 0;
    portENTER_CRITICAL(&s_wsMux);
    for (auto& slot : s_wsSlots) {
        if (slot.used && slot.authed) {
            ids[count++] = slot.id;
        }
    }
    portEXIT_CRITICAL(&s_wsMux);
    for (size_t i = 0; i < count; ++i) {
        AsyncWebSocketClient* c = ws.client(ids[i]);
        if (c && c->canSend()) c->text(json);
    }
}

static void onWsEvent(AsyncWebSocket* /*srv*/, AsyncWebSocketClient* client,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
    if (type == WS_EVT_DISCONNECT) {
        freeWsSlot(client->id());
        return;
    }

    if (type == WS_EVT_CONNECT) {
        String tok = snapshotToken();
        auto* req = static_cast<AsyncWebServerRequest*>(arg);
        uint32_t ip = req ? requestIpKey(req) : static_cast<uint32_t>(client->remoteIP());

        if (tok.length() == 0) {
            if (!allocWsSlot(client->id(), ip, true)) {
                client->close(1013, "busy");
                return;
            }
            client->text(stateJson());
            return;
        }

        if (isRateLimited(ip)) {
            client->close(1008, "rate limited");
            return;
        }

        bool provided = false;
        bool ok = req ? requestHasToken(req, &provided, /*recordMissing=*/false) : false;
        if (ok) {
            if (!allocWsSlot(client->id(), ip, true)) {
                client->close(1013, "busy");
                return;
            }
            client->text(stateJson());
        } else if (provided) {
            Serial.println("[WS] handshake rechazado: token inválido");
            client->close(1008, "unauthorized");
        } else {
            // Permitir autenticación mediante primer mensaje {"auth":"..."} en 5 s.
            if (!allocWsSlot(client->id(), ip, false)) {
                client->close(1013, "busy");
            }
        }
        return;
    }

    if (type == WS_EVT_DATA) {
        auto* info = static_cast<AwsFrameInfo*>(arg);
        if (!info || !info->final || info->index != 0 || info->len != len ||
            info->opcode != WS_TEXT || len == 0 || len > 256) {
            return;
        }
        uint32_t ip = 0;
        if (!getUnauthedWsSlotIp(client->id(), &ip)) return;

        JsonDocument doc;
        if (deserializeJson(doc, data, len) != DeserializationError::Ok ||
            !doc["auth"].is<const char*>()) {
            recordAuthResult(ip, false);
            client->close(1008, "unauthorized");
            return;
        }
        String tok = snapshotToken();
        String cand = doc["auth"].as<String>();
        if (tok.length() == 0 || tokenMatches(cand, tok)) {
            recordAuthResult(ip, true);
            if (markWsSlotAuthed(client->id())) {
                client->text(stateJson());
            }
        } else {
            recordAuthResult(ip, false);
            client->close(1008, "unauthorized");
        }
    }
}

// ----------------------------------------------------------------------------
//  Acciones diferidas
// ----------------------------------------------------------------------------
static void scheduleAfter(uint32_t ms, void (*fn)()) {
    struct Job { uint32_t ms; void (*fn)(); };
    Job* j = new (std::nothrow) Job{ ms, fn };
    if (!j) {
        Serial.println("[HTTP] ERROR: sin memoria para tarea diferida");
        return;
    }
    BaseType_t ok = xTaskCreate(
        [](void* arg) {
            auto* job = static_cast<Job*>(arg);
            vTaskDelay(pdMS_TO_TICKS(job->ms));
            job->fn();
            delete job;
            vTaskDelete(nullptr);
        },
        "deferred", 2048, j, 1, nullptr);
    if (ok != pdPASS) {
        Serial.println("[HTTP] ERROR: xTaskCreate('deferred') falló");
        delete j;
    }
}

// ----------------------------------------------------------------------------
//  Handlers REST
// ----------------------------------------------------------------------------
static void handleStatus(AsyncWebServerRequest* req) {
    sendJson(req, 200, stateJson());
}

static void handleOpen(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    motor::moveToPercent(0);
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleClose(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    motor::moveToPercent(100);
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleStop(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    motor::stop();
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleSetPercent(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    if (!req->hasParam("value")) {
        sendJson(req, 400, "{\"error\":\"missing value\"}");
        return;
    }
    int32_t v = 0;
    if (!validation::parseStrictInt(req->getParam("value")->value().c_str(), v) ||
        v < 0 || v > 100) {
        sendJson(req, 400, "{\"error\":\"value must be integer 0..100\"}");
        return;
    }
    motor::moveToPercent(static_cast<uint8_t>(v));
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleCalibrate(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    motor::calibrate();
    sendJson(req, 200, "{\"ok\":true,\"calibrating\":true}");
}

static void handleSetHere(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    int32_t v = 0;
    if (req->hasParam("value")) {
        if (!validation::parseStrictInt(req->getParam("value")->value().c_str(), v) || v < 0) {
            sendJson(req, 400, "{\"error\":\"value must be integer >= 0\"}");
            return;
        }
    }
    if (v == 0) motor::setZeroHere();
    else        motor::setHere(v);
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleSetMaxHere(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    int32_t pos = motor::position();
    if (!motor::setMaxHere()) {
        sendJson(req, 400, "{\"error\":\"position must be >= 100 steps\"}");
        return;
    }
    JsonDocument doc;
    doc["ok"]         = true;
    doc["max"]        = pos;
    doc["calibrated"] = true;
    String out;
    serializeJson(doc, out);
    sendJson(req, 200, out);
}

static void handleConfigGet(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    storage::Settings snap;
    {
        SettingsLock l;
        snap = *s_settings;
    }
    JsonDocument doc;
    doc["hostname"]          = snap.hostname;
    doc["wifi_ssid"]         = snap.wifi_ssid;
    doc["wifi_password_set"] = (snap.wifi_password.length() > 0);
    doc["mqtt_enabled"]      = snap.mqtt_enabled;
    doc["mqtt_tls"]          = snap.mqtt_tls;
    doc["mqtt_host"]         = snap.mqtt_host;
    doc["mqtt_port"]         = snap.mqtt_port;
    doc["mqtt_user"]         = snap.mqtt_user;
    doc["mqtt_password_set"] = (snap.mqtt_password.length() > 0);
    doc["mqtt_base_topic"]   = snap.mqtt_base_topic;
    doc["invert_direction"]  = snap.invert_direction;
    doc["hold_torque"]       = snap.hold_torque;
    doc["max_speed_hz"]      = snap.max_speed_hz;
    doc["accel_hz_per_s"]    = snap.accel_hz_per_s;
    doc["use_endstops"]      = snap.use_endstops;
    doc["mechanism_type"]    = snap.mechanism_type;
    doc["limit_open"]        = snap.limit_open;
    doc["limit_close"]       = snap.limit_close;
    doc["led_brightness"]    = snap.led_brightness;
    doc["ble_enabled"]       = snap.ble_enabled;
    doc["ble_policy"]        = snap.ble_policy;
    doc["ble_passkey_set"]   = (snap.ble_passkey >= 100000u);
    doc["api_token_set"]     = (snap.api_token.length() > 0);
    doc["ntp_enabled"]       = snap.ntp_enabled;
    doc["ntp_server"]        = snap.ntp_server;
    doc["timezone"]          = snap.timezone;
    doc["hw_board"]          = HW_BOARD_NAME;
    doc["hw_driver"]         = HW_DRIVER_NAME;
    doc["hw_led"]            = HW_LED_NAME;
    doc["hw_buttons"]        = HW_BUTTONS_NAME;
    doc["hw_endstops"]       = HW_ENDSTOPS_NAME;
    String out;
    serializeJson(doc, out);
    sendJson(req, 200, out);
}

static void handleConfigPost(AsyncWebServerRequest* req, JsonVariant& body) {
    AUTH_GUARD(req);
    auto obj = body.as<JsonObject>();
    if (obj.isNull()) {
        sendJson(req, 400, "{\"error\":\"invalid json object\"}");
        return;
    }

    storage::Settings next;
    bool wifiChanged  = false;
    bool bleChanged   = false;
    bool tokenChanged = false;
    bool pinChanged   = false;
    bool rebootReq    = false;
    {
        SettingsLock l;
        next = *s_settings;
        const storage::Settings prev = *s_settings;

        if (obj["hostname"].is<const char*>()) {
            String h = obj["hostname"].as<String>();
            if (!validation::isValidHostname(h.c_str())) {
                sendJson(req, 400, "{\"error\":\"invalid hostname\"}");
                return;
            }
            next.hostname = h;
        }
        if (obj["wifi_ssid"].is<const char*>()) {
            next.wifi_ssid = obj["wifi_ssid"].as<String>();
        }
        bool clearWifiPass = obj["clear_wifi_password"] | false;
        if (clearWifiPass) {
            next.wifi_password = "";
        } else if (obj["wifi_password"].is<const char*>()) {
            String p = obj["wifi_password"].as<String>();
            if (p.length() > 0) next.wifi_password = p;
        }

        if (obj["mqtt_enabled"].is<bool>())     next.mqtt_enabled = obj["mqtt_enabled"].as<bool>();
        if (obj["mqtt_tls"].is<bool>())         next.mqtt_tls     = obj["mqtt_tls"].as<bool>();
        if (obj["mqtt_host"].is<const char*>()) next.mqtt_host    = obj["mqtt_host"].as<String>();
        if (obj["mqtt_port"].is<int>()) {
            int32_t port = obj["mqtt_port"].as<int32_t>();
            if (!validation::isValidMqttPort(port)) {
                sendJson(req, 400, "{\"error\":\"invalid mqtt_port (1..65535)\"}");
                return;
            }
            next.mqtt_port = static_cast<uint16_t>(port);
        }
        if (obj["mqtt_user"].is<const char*>()) next.mqtt_user = obj["mqtt_user"].as<String>();
        bool clearMqttPass = obj["clear_mqtt_password"] | false;
        if (clearMqttPass) {
            next.mqtt_password = "";
        } else if (obj["mqtt_password"].is<const char*>()) {
            String p = obj["mqtt_password"].as<String>();
            if (p.length() > 0) next.mqtt_password = p;
        }
        if (obj["mqtt_base_topic"].is<const char*>()) {
            String topic = obj["mqtt_base_topic"].as<String>();
            if (!validation::isValidMqttBaseTopic(topic.c_str())) {
                sendJson(req, 400, "{\"error\":\"invalid mqtt_base_topic\"}");
                return;
            }
            next.mqtt_base_topic = topic;
        }

        if (obj["invert_direction"].is<bool>()) next.invert_direction = obj["invert_direction"].as<bool>();
        if (obj["hold_torque"].is<bool>())      next.hold_torque      = obj["hold_torque"].as<bool>();
        if (obj["max_speed_hz"].is<int>()) {
            int32_t spd = obj["max_speed_hz"].as<int32_t>();
            if (spd < 100 || spd > 50000) {
                sendJson(req, 400, "{\"error\":\"max_speed_hz must be 100..50000\"}");
                return;
            }
            next.max_speed_hz = static_cast<uint32_t>(spd);
        }
        if (obj["accel_hz_per_s"].is<int>()) {
            int32_t acc = obj["accel_hz_per_s"].as<int32_t>();
            if (acc < 100 || acc > 100000) {
                sendJson(req, 400, "{\"error\":\"accel_hz_per_s must be 100..100000\"}");
                return;
            }
            next.accel_hz_per_s = static_cast<uint32_t>(acc);
        }
        if (obj["use_endstops"].is<bool>()) next.use_endstops = obj["use_endstops"].as<bool>();
        if (obj["mechanism_type"].is<int>()) {
            int m = obj["mechanism_type"].as<int>();
            if (m < 0 || m > 1) {
                sendJson(req, 400, "{\"error\":\"mechanism_type must be 0 or 1\"}");
                return;
            }
            next.mechanism_type = static_cast<uint8_t>(m);
        }

        if (obj["limit_open"].is<int>()) {
            int lo = obj["limit_open"].as<int>();
            if (lo < 0 || lo > 100) {
                sendJson(req, 400, "{\"error\":\"limit_open must be 0..100\"}");
                return;
            }
            next.limit_open = static_cast<uint8_t>(lo);
        }
        if (obj["limit_close"].is<int>()) {
            int hi = obj["limit_close"].as<int>();
            if (hi < 0 || hi > 100) {
                sendJson(req, 400, "{\"error\":\"limit_close must be 0..100\"}");
                return;
            }
            next.limit_close = static_cast<uint8_t>(hi);
        }
        if (!validation::isValidLimits(next.limit_open, next.limit_close)) {
            sendJson(req, 400, "{\"error\":\"limit_open must be less than limit_close\"}");
            return;
        }

        if (obj["led_brightness"].is<int>()) {
            int b = obj["led_brightness"].as<int>();
            next.led_brightness = static_cast<uint8_t>(std::min(255, std::max(0, b)));
        }

        if (obj["ble_enabled"].is<bool>()) next.ble_enabled = obj["ble_enabled"].as<bool>();
        if (obj["ble_policy"].is<int>()) {
            int pol = obj["ble_policy"].as<int>();
            if (pol < 0 || pol > 3) {
                sendJson(req, 400, "{\"error\":\"ble_policy must be 0..3\"}");
                return;
            }
            next.ble_policy = static_cast<uint8_t>(pol);
        }
        bool clearPin = obj["clear_ble_passkey"] | false;
        if (clearPin) {
            next.ble_passkey = 0;
        } else if (obj["ble_passkey"].is<uint32_t>() || obj["ble_passkey"].is<int>()) {
            int64_t pin64 = obj["ble_passkey"].as<int64_t>();
            if (pin64 < 0 || !validation::isValidBlePasskey(static_cast<uint32_t>(pin64))) {
                sendJson(req, 400, "{\"error\":\"ble_passkey must be 0 or 100000..999999\"}");
                return;
            }
            next.ble_passkey = static_cast<uint32_t>(pin64);
        }

        if (obj["ntp_enabled"].is<bool>())      next.ntp_enabled = obj["ntp_enabled"].as<bool>();
        if (obj["ntp_server"].is<const char*>()) next.ntp_server = obj["ntp_server"].as<String>();
        if (obj["timezone"].is<const char*>())  next.timezone    = obj["timezone"].as<String>();

        bool clearTok = obj["clear_api_token"] | false;
        if (clearTok) {
            next.api_token = "";
        } else if (obj["api_token"].is<const char*>()) {
            String t = obj["api_token"].as<String>();
            if (t.length() > 0) next.api_token = t;
        }

        // Persistir posición/calibración actual del motor en la copia antes de guardar.
        next.max_position     = motor::maxPosition();
        next.current_position = motor::position();
        next.calibrated       = motor::isCalibrated();

        wifiChanged  = (next.wifi_ssid != prev.wifi_ssid) ||
                       (next.wifi_password != prev.wifi_password);
        bleChanged   = (next.ble_enabled != prev.ble_enabled);
        tokenChanged = (next.api_token != prev.api_token);
        pinChanged   = (next.ble_passkey != prev.ble_passkey);
        rebootReq    = (next.hostname != prev.hostname) ||
                       pinChanged ||
                       tokenChanged;

        *s_settings = next;
        storage::save(*s_settings);
    }

    // Recarga en caliente de subsistemas.
    motor::reloadFromSettings(next);
    mqtt::reconfigureFromSettings();
    timesync::reconfigureFromSettings(next);
    ui::setLedBrightness(next.led_brightness);
    if (tokenChanged) {
        closeAllWsClients(1008, "token changed");
    }
    if (pinChanged) {
        bleprov::clearAllBonds();
    }
    if (bleChanged) {
        if (next.ble_enabled && next.ble_policy != 3) bleprov::start();
        else                                          bleprov::stop();
    }
    if (wifiChanged) {
        netcfg::reconfigureFromSettings(next);
    }

    JsonDocument outDoc;
    outDoc["ok"]              = true;
    outDoc["reboot_required"] = rebootReq;
    String out;
    serializeJson(outDoc, out);
    sendJson(req, 200, out);
}

static void handleTimePost(AsyncWebServerRequest* req, JsonVariant& body) {
    AUTH_GUARD(req);
    auto obj = body.as<JsonObject>();
    if (!obj["epoch"].is<int64_t>() && !obj["epoch"].is<uint32_t>()) {
        sendJson(req, 400, "{\"error\":\"missing epoch\"}");
        return;
    }
    time_t ep = static_cast<time_t>(obj["epoch"].as<int64_t>());
    if (!timesync::setManualEpoch(ep)) {
        sendJson(req, 400, "{\"error\":\"invalid epoch\"}");
        return;
    }
    JsonDocument outDoc;
    outDoc["ok"]   = true;
    outDoc["time"] = timesync::currentLocalDateTime();
    String out;
    serializeJson(outDoc, out);
    sendJson(req, 200, out);
}

static void handleScheduleGet(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    storage::ScheduleEntry snap[SCHEDULER_MAX_ENTRIES];
    {
        SettingsLock l;
        for (size_t i = 0; i < SCHEDULER_MAX_ENTRIES; ++i) {
            snap[i] = s_settings->schedules[i];
        }
    }
    JsonDocument doc;
    JsonArray arr = doc["schedules"].to<JsonArray>();
    for (size_t i = 0; i < SCHEDULER_MAX_ENTRIES; ++i) {
        JsonObject e = arr.add<JsonObject>();
        e["i"]          = (int)i;
        e["enabled"]    = snap[i].enabled;
        e["hour"]       = snap[i].hour;
        e["minute"]     = snap[i].minute;
        e["days_mask"]  = snap[i].days_mask;
        e["target_pct"] = snap[i].target_pct;
    }
    doc["time"] = timesync::isSynced() ? timesync::currentLocalDateTime() : String("");
    String out;
    serializeJson(doc, out);
    sendJson(req, 200, out);
}

static void handleSchedulePost(AsyncWebServerRequest* req, JsonVariant& body) {
    AUTH_GUARD(req);
    auto obj = body.as<JsonObject>();
    int i = obj["i"] | -1;
    if (i < 0 || i >= static_cast<int>(SCHEDULER_MAX_ENTRIES)) {
        sendJson(req, 400, "{\"error\":\"índice fuera de rango\"}");
        return;
    }
    {
        SettingsLock l;
        storage::ScheduleEntry e = s_settings->schedules[i];
        int hour      = e.hour;
        int minute    = e.minute;
        int daysMask  = e.days_mask;
        int targetPct = e.target_pct;
        if (obj["enabled"].is<bool>())    e.enabled = obj["enabled"].as<bool>();
        if (obj["hour"].is<int>())        hour      = obj["hour"].as<int>();
        if (obj["minute"].is<int>())      minute    = obj["minute"].as<int>();
        if (obj["days_mask"].is<int>())   daysMask  = obj["days_mask"].as<int>();
        if (obj["target_pct"].is<int>())  targetPct = obj["target_pct"].as<int>();
        if (hour < 0 || hour > 23 ||
            minute < 0 || minute > 59 ||
            daysMask < 0 || daysMask > 127 ||
            targetPct < 0 || targetPct > 100) {
            sendJson(req, 400, "{\"error\":\"horario inválido\"}");
            return;
        }
        e.hour       = static_cast<uint8_t>(hour);
        e.minute     = static_cast<uint8_t>(minute);
        e.days_mask  = static_cast<uint8_t>(daysMask);
        e.target_pct = static_cast<uint8_t>(targetPct);
        if (!validation::isValidSchedule(e.hour, e.minute, e.days_mask, e.target_pct)) {
            sendJson(req, 400, "{\"error\":\"horario inválido\"}");
            return;
        }
        s_settings->schedules[i] = e;
        storage::saveSchedules(*s_settings);
        scheduler::resetSlot(static_cast<uint8_t>(i));
    }
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleScheduleDelete(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    if (!req->hasParam("i")) {
        sendJson(req, 400, "{\"error\":\"falta i\"}");
        return;
    }
    int32_t i = -1;
    if (!validation::parseStrictInt(req->getParam("i")->value().c_str(), i) ||
        i < 0 || i >= static_cast<int32_t>(SCHEDULER_MAX_ENTRIES)) {
        sendJson(req, 400, "{\"error\":\"índice fuera de rango\"}");
        return;
    }
    {
        SettingsLock l;
        s_settings->schedules[i] = storage::ScheduleEntry{};
        storage::saveSchedules(*s_settings);
        scheduler::resetSlot(static_cast<uint8_t>(i));
    }
    sendJson(req, 200, "{\"ok\":true}");
}

// ----------------------- favoritos --------------------------------------
static void handleFavoritesGet(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    storage::FavoritePreset snap[storage::FAVORITES_COUNT];
    {
        SettingsLock l;
        for (size_t i = 0; i < storage::FAVORITES_COUNT; ++i) {
            snap[i] = s_settings->favorites[i];
        }
    }
    JsonDocument doc;
    JsonArray arr = doc["favorites"].to<JsonArray>();
    for (size_t i = 0; i < storage::FAVORITES_COUNT; ++i) {
        JsonObject f = arr.add<JsonObject>();
        f["i"]          = (int)i;
        f["enabled"]    = snap[i].enabled;
        f["target_pct"] = snap[i].target_pct;
        f["name"]       = snap[i].name;
    }
    String out;
    serializeJson(doc, out);
    sendJson(req, 200, out);
}

static void handleFavoritesPost(AsyncWebServerRequest* req, JsonVariant& body) {
    AUTH_GUARD(req);
    auto obj = body.as<JsonObject>();
    int i = obj["i"] | -1;
    if (i < 0 || i >= static_cast<int>(storage::FAVORITES_COUNT)) {
        sendJson(req, 400, "{\"error\":\"índice fuera de rango\"}");
        return;
    }
    {
        SettingsLock l;
        auto& f = s_settings->favorites[i];
        if (obj["enabled"].is<bool>()) f.enabled = obj["enabled"].as<bool>();
        if (obj["target_pct"].is<int>()) {
            f.target_pct = static_cast<uint8_t>(std::min(100, std::max(0, obj["target_pct"].as<int>())));
        }
        if (obj["name"].is<const char*>()) {
            validation::utf8Truncate(f.name, sizeof(f.name), obj["name"].as<const char*>());
        }
        storage::saveFavorites(*s_settings);
    }
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleFavoritesDelete(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    if (!req->hasParam("i")) {
        sendJson(req, 400, "{\"error\":\"falta i\"}");
        return;
    }
    int32_t i = -1;
    if (!validation::parseStrictInt(req->getParam("i")->value().c_str(), i) ||
        i < 0 || i >= static_cast<int32_t>(storage::FAVORITES_COUNT)) {
        sendJson(req, 400, "{\"error\":\"índice fuera de rango\"}");
        return;
    }
    {
        SettingsLock l;
        s_settings->favorites[i] = storage::FavoritePreset{};
        storage::saveFavorites(*s_settings);
    }
    sendJson(req, 200, "{\"ok\":true}");
}

static void goFavoriteByIndex(AsyncWebServerRequest* req, int32_t i) {
    if (i < 0 || i >= static_cast<int32_t>(storage::FAVORITES_COUNT)) {
        sendJson(req, 400, "{\"error\":\"índice fuera de rango\"}");
        return;
    }
    bool en = false;
    uint8_t pct = 0;
    {
        SettingsLock l;
        en  = s_settings->favorites[i].enabled;
        pct = s_settings->favorites[i].target_pct;
    }
    if (!en) {
        sendJson(req, 400, "{\"error\":\"favorita deshabilitada\"}");
        return;
    }
    motor::moveToPercent(pct);
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleFavoritesGoQuery(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    if (!req->hasParam("i")) {
        sendJson(req, 400, "{\"error\":\"falta i\"}");
        return;
    }
    int32_t i = -1;
    if (!validation::parseStrictInt(req->getParam("i")->value().c_str(), i)) {
        sendJson(req, 400, "{\"error\":\"índice inválido\"}");
        return;
    }
    goFavoriteByIndex(req, i);
}

static void handleFavoritesGoJson(AsyncWebServerRequest* req, JsonVariant& body) {
    AUTH_GUARD(req);
    auto obj = body.as<JsonObject>();
    if (!obj["i"].is<int>()) {
        sendJson(req, 400, "{\"error\":\"falta i\"}");
        return;
    }
    goFavoriteByIndex(req, obj["i"].as<int32_t>());
}

static void handleBlePost(AsyncWebServerRequest* req, JsonVariant& body) {
    AUTH_GUARD(req);
    auto obj = body.as<JsonObject>();
    String action = obj["action"] | "";
    if      (action == "on")  bleprov::start();
    else if (action == "off") bleprov::stop();
    else {
        sendJson(req, 400, "{\"error\":\"action: on|off\"}");
        return;
    }
    sendJson(req, 200, "{\"ok\":true}");
}

static void handleScan(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    netcfg::prepareForScan();
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) {
        sendJson(req, 202, "{\"running\":true}");
        return;
    }
    if (n == WIFI_SCAN_FAILED || n < 0) {
        WiFi.scanNetworks(/*async*/ true, /*hidden*/ true);
        sendJson(req, 202, "{\"running\":true}");
        return;
    }

    JsonDocument doc;
    JsonArray arr = doc["networks"].to<JsonArray>();
    int maxN = n > 16 ? 16 : n;
    for (int i = 0; i < maxN; ++i) {
        JsonObject net = arr.add<JsonObject>();
        net["ssid"]    = WiFi.SSID(i);
        net["rssi"]    = WiFi.RSSI(i);
        net["channel"] = WiFi.channel(i);
        net["open"]    = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
    }
    WiFi.scanDelete();
    String out;
    serializeJson(doc, out);
    sendJson(req, 200, out);
}

static void handleReboot(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    sendJson(req, 200, "{\"ok\":true,\"rebooting\":true}");
    scheduleAfter(200, []() { ESP.restart(); });
}

static void handleForgetWifi(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    storage::Settings snap;
    {
        SettingsLock l;
        s_settings->wifi_ssid     = "";
        s_settings->wifi_password = "";
        storage::save(*s_settings);
        snap = *s_settings;
    }
    sendJson(req, 200, "{\"ok\":true,\"portal\":true}");
    netcfg::reconfigureFromSettings(snap);
    scheduleAfter(200, []() { netcfg::forcePortal(); });
}

static void handleFactoryReset(AsyncWebServerRequest* req) {
    AUTH_GUARD(req);
    storage::disablePositionWrites();
    storage::factoryReset();
    bleprov::clearAllBonds();
    sendJson(req, 200, "{\"ok\":true,\"rebooting\":true}");
    scheduleAfter(200, []() { ESP.restart(); });
}

// ---- arranque --------------------------------------------------------------

void begin(storage::Settings& settings) {
    s_settings = &settings;

    if (!LittleFS.begin(false)) {
        Serial.println("[FS] ERROR: LittleFS no se pudo montar (sin formateo automático)");
    }

    // Cabeceras de seguridad globales para estáticos / redirects / 404.
    DefaultHeaders::Instance().addHeader("X-Content-Type-Options", "nosniff");
    DefaultHeaders::Instance().addHeader("X-Frame-Options", "DENY");
    DefaultHeaders::Instance().addHeader("Referrer-Policy", "no-referrer");

    ws.onEvent(onWsEvent);
    server.addHandler(&ws);

    // ---- API
    server.on("/api/status",         HTTP_GET,    handleStatus);
    server.on("/api/open",           HTTP_POST,   handleOpen);
    server.on("/api/close",          HTTP_POST,   handleClose);
    server.on("/api/stop",           HTTP_POST,   handleStop);
    server.on("/api/set",            HTTP_POST,   handleSetPercent);
    server.on("/api/calibrate",      HTTP_POST,   handleCalibrate);
    server.on("/api/set-here",       HTTP_POST,   handleSetHere);
    server.on("/api/set-max-here",   HTTP_POST,   handleSetMaxHere);
    server.on("/api/reboot",         HTTP_POST,   handleReboot);
    server.on("/api/forget-wifi",    HTTP_POST,   handleForgetWifi);
    server.on("/api/factory-reset",  HTTP_POST,   handleFactoryReset);
    server.on("/api/config",         HTTP_GET,    handleConfigGet);
    server.on("/api/scan",           HTTP_GET,    handleScan);
    server.on("/api/schedules",      HTTP_GET,    handleScheduleGet);
    server.on("/api/schedules",      HTTP_DELETE, handleScheduleDelete);
    server.on("/api/favorites",      HTTP_GET,    handleFavoritesGet);
    server.on("/api/favorites",      HTTP_DELETE, handleFavoritesDelete);

    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/config",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            handleConfigPost(req, json);
        }));
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/schedules",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            handleSchedulePost(req, json);
        }));
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/favorites",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            handleFavoritesPost(req, json);
        }));
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/favorites/go",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            handleFavoritesGoJson(req, json);
        }));
    server.on("/api/favorites/go",   HTTP_POST,   handleFavoritesGoQuery);

    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/time",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            handleTimePost(req, json);
        }));
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/ble",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            handleBlePost(req, json);
        }));

#ifdef AUTOROLLER_ENABLE_LEGACY_GET
    // Atajos legacy desactivados por defecto para evitar CSRF vía <img>.
    server.on("/up",   HTTP_GET, [](AsyncWebServerRequest* r) { AUTH_GUARD(r); motor::moveToPercent(0);   r->send(200, "text/plain", "ok"); });
    server.on("/down", HTTP_GET, [](AsyncWebServerRequest* r) { AUTH_GUARD(r); motor::moveToPercent(100); r->send(200, "text/plain", "ok"); });
    server.on("/stop", HTTP_GET, [](AsyncWebServerRequest* r) { AUTH_GUARD(r); motor::stop();             r->send(200, "text/plain", "ok"); });
#endif

    // ---- OTA por HTTP (subida directa de .bin)
    server.on("/api/ota", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            if (authReject(req)) return;
            if (s_otaOwner.load() != req) {
                if (s_otaInProgress.load()) {
                    sendJson(req, 409, "{\"error\":\"ota busy or not started\"}");
                } else {
                    sendJson(req, 400, "{\"ok\":false,\"error\":\"empty upload\"}");
                }
                return;
            }
            size_t totalBytes = s_otaBytes.load();
            bool failed = s_otaFailed.load();
            bool ok = !failed && !Update.hasError() && totalBytes > 0;
            if (s_otaStarted.load()) {
                Update.abort();
                s_otaStarted.store(false);
            }
            s_otaFinalized.store(false);
            s_otaFailed.store(false);
            s_otaBytes.store(0);
            s_otaOwner.store(nullptr);
            s_otaInProgress.store(false);

            if (totalBytes == 0 && !failed) {
                sendJson(req, 400, "{\"ok\":false,\"error\":\"empty upload\"}");
                return;
            }
            sendJson(req, ok ? 200 : 500,
                     ok ? "{\"ok\":true,\"rebooting\":true}" : "{\"ok\":false}");
            if (ok) scheduleAfter(250, []() { ESP.restart(); });
        },
        [](AsyncWebServerRequest* req, String /*filename*/, size_t index,
           uint8_t* data, size_t len, bool final) {
            // Verificar auth ANTES de tocar Update (nunca llamar Update.abort() sin auth).
            if (!checkTokenNoRateLimit(req)) return;

            // Ignorar archivos adicionales en la misma petición multipart tras final == true.
            if (s_otaOwner.load() == req && s_otaFinalized.load()) return;

            if (index == 0 && len > 0 && s_otaOwner.load() != req) {
                bool expected = false;
                if (!s_otaInProgress.compare_exchange_strong(expected, true)) {
                    Serial.println("[OTA] rechazada: otra actualización en curso");
                    return;
                }
                s_otaOwner.store(req);
                s_otaBytes.store(0);
                s_otaFailed.store(false);
                s_otaStarted.store(false);
                s_otaFinalized.store(false);
                req->onDisconnect([req]() {
                    if (s_otaOwner.load() == req) {
                        if (s_otaStarted.load()) {
                            Update.abort();
                        }
                        s_otaStarted.store(false);
                        s_otaFinalized.store(false);
                        s_otaFailed.store(false);
                        s_otaBytes.store(0);
                        s_otaOwner.store(nullptr);
                        s_otaInProgress.store(false);
                        Serial.println("[OTA] abortada: cliente desconectado");
                    }
                });
                motor::stop();
                Serial.println("[OTA] inicio de subida");
                if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
                    Update.printError(Serial);
                    s_otaFailed.store(true);
                } else {
                    s_otaStarted.store(true);
                }
            }

            if (s_otaOwner.load() != req) return;

            if (len > 0 && !s_otaFailed.load() && s_otaStarted.load()) {
                if (Update.write(data, len) != len) {
                    Update.printError(Serial);
                    s_otaFailed.store(true);
                } else {
                    s_otaBytes.fetch_add(len);
                }
            }

            if (final) {
                s_otaFinalized.store(true);
                if (!s_otaStarted.load()) {
                    s_otaFailed.store(true);
                } else if (s_otaBytes.load() == 0) {
                    Update.abort();
                    s_otaStarted.store(false);
                    s_otaFailed.store(true);
                    Serial.println("[OTA] abortada: archivo vacío");
                } else if (!s_otaFailed.load()) {
                    if (Update.end(true)) {
                        Serial.printf("[OTA] OK · %u bytes\n", (unsigned)s_otaBytes.load());
                    } else {
                        Update.printError(Serial);
                        s_otaFailed.store(true);
                    }
                    s_otaStarted.store(false);
                } else {
                    Update.abort();
                    s_otaStarted.store(false);
                }
            }
        });

    // ---- estáticos + portal cautivo
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

    server.onNotFound([](AsyncWebServerRequest* req) {
        if (netcfg::mode() == netcfg::Mode::PORTAL) {
            req->redirect(String("http://") + WiFi.softAPIP().toString() + "/");
        } else {
            sendJson(req, 404, "{\"error\":\"not found\"}");
        }
    });

    server.begin();

    // ArduinoOTA: solo habilitado con api_token o AUTOROLLER_DEV_OTA.
    String hostname, tok;
    {
        SettingsLock l;
        hostname = s_settings->hostname;
        tok      = s_settings->api_token;
    }
    ArduinoOTA.setMdnsEnabled(false);
    ArduinoOTA.setHostname(hostname.c_str());
    ArduinoOTA.setPort(AUTOROLLER_OTA_PORT);
    ArduinoOTA.onStart([]() { motor::stop(); });
#ifdef AUTOROLLER_DEV_OTA
    if (tok.length() > 0) ArduinoOTA.setPassword(tok.c_str());
    ArduinoOTA.begin();
    s_arduinoOtaActive = true;
    Serial.println("[OTA] ArduinoOTA habilitado (AUTOROLLER_DEV_OTA)");
#else
    if (tok.length() > 0) {
        ArduinoOTA.setPassword(tok.c_str());
        ArduinoOTA.begin();
        s_arduinoOtaActive = true;
        Serial.println("[OTA] ArduinoOTA habilitado con token");
    } else {
        s_arduinoOtaActive = false;
        Serial.println("[OTA] ArduinoOTA deshabilitado (configura api_token para activar)");
    }
#endif

    Serial.printf("[HTTP] Servidor en :%d\n", AUTOROLLER_HTTP_PORT);
}

void loop() {
    if (s_arduinoOtaActive) {
        ArduinoOTA.handle();
    }

    uint32_t now = millis();

    // Limpieza de clientes WS y cierre de sockets sin auth tras 5 s.
    if ((now - s_lastCleanMs) >= 1000UL) {
        s_lastCleanMs = now;
        ws.cleanupClients();
        uint32_t ids[WS_MAX_SLOTS];
        size_t count = 0;
        portENTER_CRITICAL(&s_wsMux);
        for (auto& slot : s_wsSlots) {
            if (slot.used && !slot.authed && (now - slot.connectedMs) >= WS_AUTH_GRACE_MS) {
                ids[count++] = slot.id;
                slot.used    = false;
                slot.authed  = false;
            }
        }
        portEXIT_CRITICAL(&s_wsMux);
        for (size_t i = 0; i < count; ++i) {
            AsyncWebSocketClient* c = ws.client(ids[i]);
            if (c) c->close(1008, "auth timeout");
        }
    }

    // Push por WebSocket cuando cambia estado/posición/max/calibración/ble_conn.
    if ((now - s_lastPushMs) >= 200UL) {
        int32_t pos = motor::position();
        int32_t maxP = motor::maxPosition();
        uint8_t st  = static_cast<uint8_t>(motor::state());
        bool    cal = motor::isCalibrated();
        bool    ble = bleprov::isConnected();
        if (pos != s_lastPushPos || maxP != s_lastPushMax ||
            st != s_lastPushSt || cal != s_lastPushCal || ble != s_lastPushBle) {
            s_lastPushPos = pos;
            s_lastPushMax = maxP;
            s_lastPushSt  = st;
            s_lastPushCal = cal;
            s_lastPushBle = ble;
            pushState();
        }
        s_lastPushMs = now;
    }
}

}  // namespace web
