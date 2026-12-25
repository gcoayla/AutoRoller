#include "ble_provisioning.h"

#include <atomic>
#include <cstring>

#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <WiFi.h>
#include <nvs.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

#include "buttons.h"
#include "config.h"
#include "motor_controller.h"
#include "mqtt_client.h"
#include "scheduler.h"
#include "settings_lock.h"
#include "time_sync.h"
#include "validation.h"
#include "wifi_manager.h"

namespace bleprov {

enum class BleAction : uint8_t {
    NONE,
    SCAN_WIFI,
    RECONFIG_WIFI,
    BLE_OFF,
    REBOOT,
    FACTORY_RESET,
};

struct ActionItem {
    BleAction action;
    uint32_t  dueMs;
};

static storage::Settings*    s_settings      = nullptr;
static NimBLEServer*         s_server        = nullptr;
static NimBLECharacteristic* s_chrReq        = nullptr;
static NimBLECharacteristic* s_chrResp       = nullptr;
static NimBLECharacteristic* s_chrStat       = nullptr;

static std::atomic<bool>     s_initialized{false};
static std::atomic<bool>     s_connected{false};
static std::atomic<bool>     s_useAuth{false};
static std::atomic<bool>     s_reqStart{false};
static std::atomic<bool>     s_reqStop{false};
static std::atomic<bool>     s_manualGrace{false};
static std::atomic<uint32_t> s_startedMs{0};
static std::atomic<uint32_t> s_manualStartMs{0};
static std::atomic<uint16_t> s_payloadMTU{20};

static SemaphoreHandle_t     s_bleMtx        = nullptr;
static QueueHandle_t         s_actionQueue   = nullptr;
static String                s_rxBuf;
static constexpr size_t      RX_BUF_MAX      = 1024;

static uint32_t              s_lastStatusMs  = 0;
static int32_t               s_lastStatusPos = INT32_MIN;
static uint8_t               s_lastStatusSt  = 255;
static bool                  s_lastStatusCal = false;

static ActionItem            s_pendingTimed{BleAction::NONE, 0};

struct BleLock {
    BleLock()  { if (s_bleMtx) xSemaphoreTakeRecursive(s_bleMtx, portMAX_DELAY); }
    ~BleLock() { if (s_bleMtx) xSemaphoreGiveRecursive(s_bleMtx); }
};

static void ensureSyncPrimitives() {
    if (!s_bleMtx)      s_bleMtx = xSemaphoreCreateRecursiveMutex();
    if (!s_actionQueue) s_actionQueue = xQueueCreate(8, sizeof(ActionItem));
}

static void enqueueAction(BleAction act, uint32_t delayMs = 0) {
    ensureSyncPrimitives();
    if (!s_actionQueue) return;
    ActionItem item{act, millis() + delayMs};
    xQueueSend(s_actionQueue, &item, 0);
}

static bool isLinkAuthorized(const ble_gap_conn_desc* desc) {
    if (!s_useAuth.load()) return true;
    if (!desc) return false;
    return desc->sec_state.encrypted && desc->sec_state.authenticated;
}

// ---------------------------------------------------------------------------
// Reenvío de respuestas en chunks por la característica RESPONSE ('\n' final).
// ---------------------------------------------------------------------------
static void writeResponse(const String& json) {
    BleLock l;
    if (!s_initialized.load() || !s_chrResp) return;
    String body = json;
    body += '\n';
    const char* data = body.c_str();
    size_t      len  = body.length();
    size_t      off  = 0;
    uint16_t    mtu  = s_payloadMTU.load();
    if (mtu < 20) mtu = 20;
    while (off < len) {
        size_t n = std::min<size_t>(mtu, len - off);
        s_chrResp->setValue(reinterpret_cast<const uint8_t*>(data + off), n);
        s_chrResp->notify();
        off += n;
        if (off < len) vTaskDelay(pdMS_TO_TICKS(8));
    }
}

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

static String statusJson() {
    String hostname;
    {
        SettingsLock l;
        hostname = s_settings ? s_settings->hostname : String("");
    }
    JsonDocument doc;
    doc["device"]     = hostname;
    doc["fw"]         = AUTOROLLER_FIRMWARE_VERSION;
    doc["state"]      = stateName(motor::state());
    doc["position"]   = motor::position();
    doc["max"]        = motor::maxPosition();
    doc["percent"]    = motor::positionPercent();
    doc["calibrated"] = motor::isCalibrated();
    doc["wifi_ssid"]  = netcfg::currentSSID();
    doc["wifi_ip"]    = netcfg::currentIP();
    doc["wifi_rssi"]  = WiFi.RSSI();
    String out;
    serializeJson(doc, out);
    return out;
}

// ---------------------------------------------------------------------------
// Servidor: callbacks
// ---------------------------------------------------------------------------
class ServerCB : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* srv, ble_gap_conn_desc* desc) override {
        s_connected.store(true);
        uint16_t peerMtu = (srv && desc) ? srv->getPeerMTU(desc->conn_handle) : NimBLEDevice::getMTU();
        uint16_t eff = (peerMtu > 3) ? static_cast<uint16_t>(peerMtu - 3) : 20;
        if (eff < 20) eff = 20;
        s_payloadMTU.store(eff);
        {
            BleLock l;
            s_rxBuf = "";
        }
        Serial.printf("[BLE] cliente conectado, MTU efectivo=%u\n", eff);
    }

    void onDisconnect(NimBLEServer* srv) override {
        s_connected.store(false);
        {
            BleLock l;
            s_rxBuf = "";
        }
        Serial.println("[BLE] cliente desconectado");
        if (s_initialized.load() && srv) {
            srv->startAdvertising();
        }
    }

    void onMTUChange(uint16_t mtu, ble_gap_conn_desc*) override {
        uint16_t eff = (mtu > 3) ? static_cast<uint16_t>(mtu - 3) : 20;
        if (eff < 20) eff = 20;
        s_payloadMTU.store(eff);
    }
};

// ---------------------------------------------------------------------------
// Operaciones JSON
// ---------------------------------------------------------------------------
static void opInfo(JsonDocument& resp) {
    String hostname;
    {
        SettingsLock l;
        hostname = s_settings->hostname;
    }
    resp["op"]          = "info";
    resp["device"]      = hostname;
    resp["fw"]          = AUTOROLLER_FIRMWARE_VERSION;
    resp["mac"]         = WiFi.macAddress();
    resp["wifi_ip"]     = netcfg::currentIP();
    resp["wifi_ssid"]   = netcfg::currentSSID();
    resp["wifi_rssi"]   = WiFi.RSSI();
    resp["calibrated"]  = motor::isCalibrated();
    resp["percent"]     = motor::positionPercent();
    resp["hw_board"]    = HW_BOARD_NAME;
    resp["hw_driver"]   = HW_DRIVER_NAME;
    resp["hw_led"]      = HW_LED_NAME;
    resp["hw_buttons"]  = HW_BUTTONS_NAME;
    resp["hw_endstops"] = HW_ENDSTOPS_NAME;
}

static void runWifiScanAndRespond() {
    netcfg::prepareForScan();
    int n = WiFi.scanNetworks(false /*async*/, true /*hidden*/);
    if (n < 0) n = 0;
    JsonDocument resp;
    resp["op"] = "scan_wifi";
    resp["ok"] = true;
    JsonArray arr = resp["networks"].to<JsonArray>();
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
    serializeJson(resp, out);
    writeResponse(out);
}

static void opSetWifi(JsonDocument& req, JsonDocument& resp) {
    String ssid = req["ssid"] | "";
    if (ssid.length() == 0 || ssid.length() > 32) {
        resp["ok"] = false;
        resp["error"] = "ssid inválido";
        return;
    }
    {
        SettingsLock l;
        s_settings->wifi_ssid = ssid;
        bool clearPass = req["clear_password"] | false;
        if (clearPass) {
            s_settings->wifi_password = "";
        } else if (req["password"].is<const char*>()) {
            String pass = req["password"].as<String>();
            if (pass.length() > 0) s_settings->wifi_password = pass;
        }
        storage::save(*s_settings);
    }
    resp["op"]  = "set_wifi";
    resp["ok"]  = true;
    resp["msg"] = "Credenciales guardadas, intentando conectar";
    enqueueAction(BleAction::RECONFIG_WIFI, 50);
}

static void opSetMqtt(JsonDocument& req, JsonDocument& resp) {
    SettingsLock l;
    storage::Settings next = *s_settings;
    if (req["enabled"].is<bool>())         next.mqtt_enabled = req["enabled"].as<bool>();
    if (req["tls"].is<bool>())             next.mqtt_tls     = req["tls"].as<bool>();
    if (req["host"].is<const char*>())     next.mqtt_host    = req["host"].as<String>();
    if (req["port"].is<int>()) {
        int32_t port = req["port"].as<int32_t>();
        if (!validation::isValidMqttPort(port)) {
            resp["ok"] = false; resp["error"] = "puerto mqtt inválido"; return;
        }
        next.mqtt_port = static_cast<uint16_t>(port);
    }
    if (req["user"].is<const char*>())     next.mqtt_user = req["user"].as<String>();
    bool clearPass = req["clear_password"] | false;
    if (clearPass) {
        next.mqtt_password = "";
    } else if (req["password"].is<const char*>()) {
        String p = req["password"].as<String>();
        if (p.length() > 0) next.mqtt_password = p;
    }
    if (req["base_topic"].is<const char*>()) {
        String topic = req["base_topic"].as<String>();
        if (!validation::isValidMqttBaseTopic(topic.c_str())) {
            resp["ok"] = false; resp["error"] = "base_topic inválido"; return;
        }
        next.mqtt_base_topic = topic;
    }
    *s_settings = next;
    storage::save(*s_settings);
    mqtt::reconfigureFromSettings();
    resp["op"] = "set_mqtt";
    resp["ok"] = true;
}

static void opSetHostname(JsonDocument& req, JsonDocument& resp) {
    String h = req["hostname"] | "";
    if (!validation::isValidHostname(h.c_str())) {
        resp["ok"] = false; resp["error"] = "hostname inválido"; return;
    }
    {
        SettingsLock l;
        s_settings->hostname = h;
        storage::save(*s_settings);
    }
    resp["op"]              = "set_hostname";
    resp["ok"]              = true;
    resp["reboot_required"] = true;
}

static void opSetLimits(JsonDocument& req, JsonDocument& resp) {
    SettingsLock l;
    int lo = req["limit_open"].is<int>()  ? req["limit_open"].as<int>()  : s_settings->limit_open;
    int hi = req["limit_close"].is<int>() ? req["limit_close"].as<int>() : s_settings->limit_close;
    if (lo < 0 || hi > 100 || lo >= hi) {
        resp["ok"] = false; resp["error"] = "límites inválidos (0 <= open < close <= 100)"; return;
    }
    s_settings->limit_open  = static_cast<uint8_t>(lo);
    s_settings->limit_close = static_cast<uint8_t>(hi);
    storage::save(*s_settings);
    motor::reloadFromSettings(*s_settings);
    resp["op"] = "set_limits";
    resp["ok"] = true;
}

static void opSetMotor(JsonDocument& req, JsonDocument& resp) {
    SettingsLock l;
    storage::Settings next = *s_settings;
    if (req["invert_direction"].is<bool>()) next.invert_direction = req["invert_direction"].as<bool>();
    if (req["hold_torque"].is<bool>())      next.hold_torque      = req["hold_torque"].as<bool>();
    if (req["max_speed_hz"].is<int>()) {
        int spd = req["max_speed_hz"].as<int>();
        if (spd < 100) spd = 100;
        if (spd > 50000) spd = 50000;
        next.max_speed_hz = static_cast<uint32_t>(spd);
    }
    if (req["accel_hz_per_s"].is<int>()) {
        int acc = req["accel_hz_per_s"].as<int>();
        if (acc < 100) acc = 100;
        if (acc > 100000) acc = 100000;
        next.accel_hz_per_s = static_cast<uint32_t>(acc);
    }
    if (req["use_endstops"].is<bool>())     next.use_endstops = req["use_endstops"].as<bool>();
    if (req["mechanism_type"].is<int>()) {
        int m = req["mechanism_type"].as<int>();
        if (m < 0 || m > 1) {
            resp["ok"] = false; resp["error"] = "mechanism_type inválido"; return;
        }
        next.mechanism_type = static_cast<uint8_t>(m);
    }
    if (req["led_brightness"].is<int>()) {
        int b = req["led_brightness"].as<int>();
        if (b < 0) b = 0;
        if (b > 255) b = 255;
        next.led_brightness = static_cast<uint8_t>(b);
    }
    if (req["limit_open"].is<int>())  next.limit_open  = static_cast<uint8_t>(std::min(100, std::max(0, req["limit_open"].as<int>())));
    if (req["limit_close"].is<int>()) next.limit_close = static_cast<uint8_t>(std::min(100, std::max(0, req["limit_close"].as<int>())));
    if (!validation::isValidLimits(next.limit_open, next.limit_close)) {
        resp["ok"] = false; resp["error"] = "límites inválidos"; return;
    }

    *s_settings = next;
    storage::save(*s_settings);
    motor::reloadFromSettings(*s_settings);
    ui::setLedBrightness(s_settings->led_brightness);
    resp["op"] = "set_motor";
    resp["ok"] = true;
}

static void opSetBle(JsonDocument& req, JsonDocument& resp) {
    bool rebootReq = false;
    {
        SettingsLock l;
        storage::Settings next = *s_settings;
        if (req["enabled"].is<bool>()) next.ble_enabled = req["enabled"].as<bool>();
        if (req["policy"].is<int>()) {
            int p = req["policy"].as<int>();
            if (p < 0 || p > 3) {
                resp["ok"] = false; resp["error"] = "policy debe ser 0..3"; return;
            }
            next.ble_policy = static_cast<uint8_t>(p);
        }
        bool clearPin = req["clear_passkey"] | false;
        if (clearPin) {
            if (next.ble_passkey != 0) rebootReq = true;
            next.ble_passkey = 0;
        } else if (req["passkey"].is<uint32_t>() || req["passkey"].is<int>()) {
            int64_t pin64 = req["passkey"].as<int64_t>();
            if (pin64 < 0 || !validation::isValidBlePasskey(static_cast<uint32_t>(pin64))) {
                resp["ok"] = false; resp["error"] = "passkey debe ser 0 o 100000..999999"; return;
            }
            uint32_t pin = static_cast<uint32_t>(pin64);
            if (pin != next.ble_passkey) rebootReq = true;
            next.ble_passkey = pin;
        }
        *s_settings = next;
        storage::save(*s_settings);
    }
    if (rebootReq) {
        clearAllBonds();
    }
    resp["op"]              = "set_ble";
    resp["ok"]              = true;
    resp["reboot_required"] = rebootReq;
}

static void opSetApiToken(JsonDocument& req, JsonDocument& resp) {
    SettingsLock l;
    bool clearTok = req["clear"] | false;
    if (clearTok) {
        s_settings->api_token = "";
    } else {
        String candidate;
        bool hasField = false;
        if (req["api_token"].is<const char*>()) {
            candidate = req["api_token"].as<String>();
            hasField = true;
        } else if (req["token"].is<const char*>()) {
            candidate = req["token"].as<String>();
            hasField = true;
        }
        if (!hasField) {
            resp["ok"] = false; resp["error"] = "falta api_token"; return;
        }
        String trimmed = candidate;
        trimmed.trim();
        if (trimmed.length() == 0) {
            resp["ok"] = false; resp["error"] = "token vacío (usa clear:true para borrar)"; return;
        }
        s_settings->api_token = candidate;
    }
    storage::save(*s_settings);
    resp["op"]              = "set_api_token";
    resp["ok"]              = true;
    resp["api_token_set"]   = (s_settings->api_token.length() > 0);
    resp["reboot_required"] = true;
}

static void opGetFavorites(JsonDocument& resp) {
    SettingsLock l;
    resp["op"] = "get_favorites";
    JsonArray arr = resp["favorites"].to<JsonArray>();
    for (size_t i = 0; i < storage::FAVORITES_COUNT; ++i) {
        JsonObject f = arr.add<JsonObject>();
        f["i"]          = (int)i;
        f["enabled"]    = s_settings->favorites[i].enabled;
        f["target_pct"] = s_settings->favorites[i].target_pct;
        f["name"]       = s_settings->favorites[i].name;
    }
}

static void opSetFavorite(JsonDocument& req, JsonDocument& resp) {
    int i = req["i"] | -1;
    if (i < 0 || i >= static_cast<int>(storage::FAVORITES_COUNT)) {
        resp["ok"] = false; resp["error"] = "índice fuera de rango"; return;
    }
    SettingsLock l;
    auto& f = s_settings->favorites[i];
    if (req["enabled"].is<bool>()) f.enabled = req["enabled"].as<bool>();
    if (req["target_pct"].is<int>()) {
        int v = req["target_pct"].as<int>();
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        f.target_pct = static_cast<uint8_t>(v);
    }
    if (req["name"].is<const char*>()) {
        validation::utf8Truncate(f.name, sizeof(f.name), req["name"].as<const char*>());
    }
    storage::saveFavorites(*s_settings);
    resp["op"] = "set_favorite";
    resp["ok"] = true;
}

static void opDelFavorite(JsonDocument& req, JsonDocument& resp) {
    int i = req["i"] | -1;
    if (i < 0 || i >= static_cast<int>(storage::FAVORITES_COUNT)) {
        resp["ok"] = false; resp["error"] = "índice fuera de rango"; return;
    }
    SettingsLock l;
    s_settings->favorites[i] = storage::FavoritePreset{};
    storage::saveFavorites(*s_settings);
    resp["op"] = "del_favorite";
    resp["ok"] = true;
}

static void opSetTime(JsonDocument& req, JsonDocument& resp) {
    storage::Settings snap;
    {
        SettingsLock l;
        if (req["enabled"].is<bool>())         s_settings->ntp_enabled = req["enabled"].as<bool>();
        if (req["server"].is<const char*>())   s_settings->ntp_server  = req["server"].as<String>();
        if (req["timezone"].is<const char*>()) s_settings->timezone    = req["timezone"].as<String>();
        storage::save(*s_settings);
        snap = *s_settings;
    }
    timesync::reconfigureFromSettings(snap);
    if (req["epoch"].is<int64_t>() || req["epoch"].is<uint32_t>()) {
        time_t ep = static_cast<time_t>(req["epoch"].as<int64_t>());
        if (!timesync::setManualEpoch(ep)) {
            resp["ok"] = false; resp["error"] = "epoch inválido"; return;
        }
    }
    resp["op"] = "set_time";
    resp["ok"] = true;
}

static void opGetConfig(JsonDocument& resp) {
    SettingsLock l;
    resp["op"]                = "get_config";
    resp["hostname"]          = s_settings->hostname;
    resp["wifi_ssid"]         = s_settings->wifi_ssid;
    resp["wifi_password_set"] = (s_settings->wifi_password.length() > 0);
    resp["mqtt_enabled"]      = s_settings->mqtt_enabled;
    resp["mqtt_tls"]          = s_settings->mqtt_tls;
    resp["mqtt_host"]         = s_settings->mqtt_host;
    resp["mqtt_port"]         = s_settings->mqtt_port;
    resp["mqtt_user"]         = s_settings->mqtt_user;
    resp["mqtt_password_set"] = (s_settings->mqtt_password.length() > 0);
    resp["mqtt_base_topic"]   = s_settings->mqtt_base_topic;
    resp["invert_direction"]  = s_settings->invert_direction;
    resp["hold_torque"]       = s_settings->hold_torque;
    resp["max_speed_hz"]      = s_settings->max_speed_hz;
    resp["accel_hz_per_s"]    = s_settings->accel_hz_per_s;
    resp["use_endstops"]      = s_settings->use_endstops;
    resp["mechanism_type"]    = s_settings->mechanism_type;
    resp["limit_open"]        = s_settings->limit_open;
    resp["limit_close"]       = s_settings->limit_close;
    resp["led_brightness"]    = s_settings->led_brightness;
    resp["ble_enabled"]       = s_settings->ble_enabled;
    resp["ble_policy"]        = s_settings->ble_policy;
    resp["ble_passkey_set"]   = (s_settings->ble_passkey >= 100000u);
    resp["api_token_set"]     = (s_settings->api_token.length() > 0);
    resp["ntp_enabled"]       = s_settings->ntp_enabled;
    resp["ntp_server"]        = s_settings->ntp_server;
    resp["timezone"]          = s_settings->timezone;
    resp["hw_board"]          = HW_BOARD_NAME;
    resp["hw_driver"]         = HW_DRIVER_NAME;
    resp["hw_led"]            = HW_LED_NAME;
    resp["hw_buttons"]        = HW_BUTTONS_NAME;
    resp["hw_endstops"]       = HW_ENDSTOPS_NAME;
}

static void opGetSchedules(JsonDocument& resp) {
    SettingsLock l;
    resp["op"] = "get_schedules";
    JsonArray arr = resp["schedules"].to<JsonArray>();
    for (size_t i = 0; i < SCHEDULER_MAX_ENTRIES; ++i) {
        JsonObject e = arr.add<JsonObject>();
        e["i"]          = (int)i;
        e["enabled"]    = s_settings->schedules[i].enabled;
        e["hour"]       = s_settings->schedules[i].hour;
        e["minute"]     = s_settings->schedules[i].minute;
        e["days_mask"]  = s_settings->schedules[i].days_mask;
        e["target_pct"] = s_settings->schedules[i].target_pct;
    }
}

static void opSetSchedule(JsonDocument& req, JsonDocument& resp) {
    int i = req["i"] | -1;
    if (i < 0 || i >= static_cast<int>(SCHEDULER_MAX_ENTRIES)) {
        resp["ok"] = false; resp["error"] = "índice fuera de rango"; return;
    }
    SettingsLock l;
    storage::ScheduleEntry e = s_settings->schedules[i];
    int hour      = e.hour;
    int minute    = e.minute;
    int daysMask  = e.days_mask;
    int targetPct = e.target_pct;
    if (req["enabled"].is<bool>())    e.enabled = req["enabled"].as<bool>();
    if (req["hour"].is<int>())        hour      = req["hour"].as<int>();
    if (req["minute"].is<int>())      minute    = req["minute"].as<int>();
    if (req["days_mask"].is<int>())   daysMask  = req["days_mask"].as<int>();
    if (req["target_pct"].is<int>())  targetPct = req["target_pct"].as<int>();
    if (hour < 0 || hour > 23 ||
        minute < 0 || minute > 59 ||
        daysMask < 0 || daysMask > 127 ||
        targetPct < 0 || targetPct > 100) {
        resp["ok"] = false; resp["error"] = "horario inválido"; return;
    }
    e.hour       = static_cast<uint8_t>(hour);
    e.minute     = static_cast<uint8_t>(minute);
    e.days_mask  = static_cast<uint8_t>(daysMask);
    e.target_pct = static_cast<uint8_t>(targetPct);
    if (!validation::isValidSchedule(e.hour, e.minute, e.days_mask, e.target_pct)) {
        resp["ok"] = false; resp["error"] = "horario inválido"; return;
    }
    s_settings->schedules[i] = e;
    storage::saveSchedules(*s_settings);
    scheduler::resetSlot(static_cast<uint8_t>(i));
    resp["op"] = "set_schedule";
    resp["ok"] = true;
}

static void opDelSchedule(JsonDocument& req, JsonDocument& resp) {
    int i = req["i"] | -1;
    if (i < 0 || i >= static_cast<int>(SCHEDULER_MAX_ENTRIES)) {
        resp["ok"] = false; resp["error"] = "índice fuera de rango"; return;
    }
    SettingsLock l;
    s_settings->schedules[i] = storage::ScheduleEntry{};
    storage::saveSchedules(*s_settings);
    scheduler::resetSlot(static_cast<uint8_t>(i));
    resp["op"] = "del_schedule";
    resp["ok"] = true;
}

static void opControl(JsonDocument& req, JsonDocument& resp) {
    String action = req["action"] | "";
    if      (action == "open")  motor::moveToPercent(0);
    else if (action == "close") motor::moveToPercent(100);
    else if (action == "stop")      motor::stop();
    else if (action == "calibrate") motor::calibrate();
    else if (action == "set") {
        int v = req["value"] | -1;
        if (v < 0 || v > 100) {
            resp["ok"] = false; resp["error"] = "value debe ser 0..100"; return;
        }
        motor::moveToPercent(static_cast<uint8_t>(v));
    } else if (action == "set_here") {
        int32_t v = req["value"] | 0;
        if (v == 0) motor::setZeroHere();
        else        motor::setHere(v);
    } else if (action == "set_max_here") {
        if (!motor::setMaxHere()) {
            resp["ok"] = false; resp["error"] = "posición < 100 pasos"; return;
        }
    } else if (action == "go_favorite") {
        int idx = req["i"].is<int>() ? req["i"].as<int>() : (req["value"] | -1);
        if (idx < 0 || idx >= static_cast<int>(storage::FAVORITES_COUNT)) {
            resp["ok"] = false; resp["error"] = "índice inválido"; return;
        }
        bool en = false;
        uint8_t pct = 0;
        {
            SettingsLock l;
            en  = s_settings->favorites[idx].enabled;
            pct = s_settings->favorites[idx].target_pct;
        }
        if (!en) {
            resp["ok"] = false; resp["error"] = "favorita deshabilitada"; return;
        }
        motor::moveToPercent(pct);
    } else {
        resp["ok"] = false; resp["error"] = "acción desconocida"; return;
    }
    resp["op"] = "control";
    resp["ok"] = true;
}

static void dispatchJsonLine(const String& line) {
    JsonDocument req;
    DeserializationError e = deserializeJson(req, line);
    JsonDocument resp;
    if (e) {
        resp["ok"]    = false;
        resp["error"] = "json inválido";
        String out;
        serializeJson(resp, out);
        writeResponse(out);
        return;
    }

    String op = req["op"] | "";
    resp["ok"] = true;

    if      (op == "info")          opInfo(resp);
    else if (op == "status")        { opInfo(resp); resp["op"] = "status"; }
    else if (op == "scan_wifi") {
        // Offload al networkTask para no bloquear callback NimBLE.
        enqueueAction(BleAction::SCAN_WIFI, 0);
        return;
    }
    else if (op == "set_wifi")      opSetWifi(req, resp);
    else if (op == "set_mqtt")      opSetMqtt(req, resp);
    else if (op == "set_hostname")  opSetHostname(req, resp);
    else if (op == "set_motor")     opSetMotor(req, resp);
    else if (op == "set_limits")    opSetLimits(req, resp);
    else if (op == "set_ble")       opSetBle(req, resp);
    else if (op == "set_api_token") opSetApiToken(req, resp);
    else if (op == "set_time")      opSetTime(req, resp);
    else if (op == "get_config")    opGetConfig(resp);
    else if (op == "get_schedules") opGetSchedules(resp);
    else if (op == "set_schedule")  opSetSchedule(req, resp);
    else if (op == "del_schedule")  opDelSchedule(req, resp);
    else if (op == "get_favorites") opGetFavorites(resp);
    else if (op == "set_favorite")  opSetFavorite(req, resp);
    else if (op == "del_favorite")  opDelFavorite(req, resp);
    else if (op == "control")       opControl(req, resp);
    else if (op == "calibrate")     { motor::calibrate(); resp["op"] = "calibrate"; }
    else if (op == "reboot") {
        resp["op"] = "reboot";
        resp["rebooting"] = true;
        enqueueAction(BleAction::REBOOT, 400);
    }
    else if (op == "factory_reset") {
        storage::disablePositionWrites();
        storage::factoryReset();
        resp["op"] = "factory_reset";
        resp["rebooting"] = true;
        enqueueAction(BleAction::FACTORY_RESET, 400);
    }
    else if (op == "ble_off") {
        resp["op"] = "ble_off";
        enqueueAction(BleAction::BLE_OFF, 200);
    }
    else {
        resp["ok"] = false;
        resp["error"] = "op desconocida";
    }

    String out;
    serializeJson(resp, out);
    writeResponse(out);
}

// ---------------------------------------------------------------------------
// Callbacks GATT con verificación explícita de enlace cifrado/autenticado
// ---------------------------------------------------------------------------
class RequestCB : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c, ble_gap_conn_desc* desc) override {
        if (!isLinkAuthorized(desc)) {
            Serial.println("[BLE] escritura rechazada: enlace no autenticado");
            return;
        }
        std::string val = c->getValue();
        if (val.empty()) return;

        // Reensamblado delimitado por '\n' (máx 1024 B) compatible con JSON en un paquete.
        String completeLines[4];
        size_t lineCount = 0;
        bool overflow = false;
        {
            BleLock l;
            if (s_rxBuf.length() + val.size() > RX_BUF_MAX) {
                s_rxBuf = "";
                overflow = true;
            } else {
                s_rxBuf.concat(val.data(), val.size());
                int nl;
                while ((nl = s_rxBuf.indexOf('\n')) >= 0) {
                    String line = s_rxBuf.substring(0, nl);
                    s_rxBuf.remove(0, nl + 1);
                    line.trim();
                    if (line.length() > 0 && lineCount < 4) {
                        completeLines[lineCount++] = line;
                    }
                }
                // Compatibilidad: paquete único JSON completo sin '\n'.
                if (lineCount == 0 && s_rxBuf.length() >= 2) {
                    String trimmed = s_rxBuf;
                    trimmed.trim();
                    if (trimmed.startsWith("{") && trimmed.endsWith("}")) {
                        JsonDocument probe;
                        if (deserializeJson(probe, trimmed) == DeserializationError::Ok) {
                            completeLines[lineCount++] = trimmed;
                            s_rxBuf = "";
                        }
                    }
                }
            }
        }
        if (overflow) {
            writeResponse("{\"ok\":false,\"error\":\"payload demasiado grande\"}");
            return;
        }
        for (size_t i = 0; i < lineCount; ++i) {
            dispatchJsonLine(completeLines[i]);
        }
    }
};

class StatusReadCB : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic* c, ble_gap_conn_desc* desc) override {
        if (!isLinkAuthorized(desc)) {
            c->setValue("{\"error\":\"unauthorized\"}");
            return;
        }
        String j = statusJson();
        c->setValue(reinterpret_cast<const uint8_t*>(j.c_str()), j.length());
    }
};

// Singletons de callbacks (NimBLE no toma ownership).
static ServerCB     s_serverCB;
static RequestCB    s_requestCB;
static StatusReadCB s_statusCB;

static void startInternal(bool manual) {
    BleLock l;
    if (s_initialized.load() || !s_settings) return;

    uint32_t passkey = 0;
    {
        SettingsLock sl;
        passkey = s_settings->ble_passkey;
    }
    const bool useAuth = (passkey >= 100000u && passkey <= 999999u);
    s_useAuth.store(useAuth);

    char nameBuf[40];
    snprintf(nameBuf, sizeof(nameBuf), "%s-%04x",
             BLE_NAME_PREFIX, (uint16_t)(ESP.getEfuseMac() & 0xFFFF));

    NimBLEDevice::init(nameBuf);
#if defined(CONFIG_IDF_TARGET_ESP32)
    NimBLEDevice::setPower(ESP_PWR_LVL_P7);
#else
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);
#endif
    NimBLEDevice::setMTU(517);

    if (useAuth) {
        NimBLEDevice::setSecurityAuth(true, true, true);
        NimBLEDevice::setSecurityPasskey(passkey);
        NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    } else {
        NimBLEDevice::setSecurityAuth(false, false, true);
    }

    s_server = NimBLEDevice::createServer();
    s_server->setCallbacks(&s_serverCB);

    NimBLEService* svc = s_server->createService(BLE_SVC_UUID);

    uint32_t reqProps  = NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR;
    uint32_t respProps = NIMBLE_PROPERTY::READ  | NIMBLE_PROPERTY::NOTIFY;
    uint32_t statProps = NIMBLE_PROPERTY::READ  | NIMBLE_PROPERTY::NOTIFY;
    if (useAuth) {
        reqProps  |= NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN;
        respProps |= NIMBLE_PROPERTY::READ_ENC  | NIMBLE_PROPERTY::READ_AUTHEN;
        statProps |= NIMBLE_PROPERTY::READ_ENC  | NIMBLE_PROPERTY::READ_AUTHEN;
    }

    s_chrReq = svc->createCharacteristic(BLE_CHR_REQUEST_UUID, reqProps);
    s_chrReq->setCallbacks(&s_requestCB);

    s_chrResp = svc->createCharacteristic(BLE_CHR_RESPONSE_UUID, respProps);

    s_chrStat = svc->createCharacteristic(BLE_CHR_STATUS_UUID, statProps);
    s_chrStat->setCallbacks(&s_statusCB);
    {
        String j = statusJson();
        s_chrStat->setValue(reinterpret_cast<const uint8_t*>(j.c_str()), j.length());
    }

    svc->start();

    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(BLE_SVC_UUID);
    adv->setName(nameBuf);
    adv->setScanResponse(true);
    adv->setMinPreferred(0x06);
    adv->setMaxPreferred(0x12);
    adv->start();

    uint32_t now = millis();
    s_startedMs.store(now);
    if (manual) {
        s_manualGrace.store(true);
        s_manualStartMs.store(now);
    } else {
        s_manualGrace.store(false);
    }
    s_rxBuf = "";
    s_initialized.store(true);
    Serial.printf("[BLE] anunciando como \"%s\" (auth=%d)\n", nameBuf, (int)useAuth);
}

static void stopInternal() {
    BleLock l;
    if (!s_initialized.load()) return;
    Serial.println("[BLE] apagando radio");
    s_initialized.store(false);
    s_connected.store(false);
    s_server  = nullptr;
    s_chrReq  = nullptr;
    s_chrResp = nullptr;
    s_chrStat = nullptr;
    s_rxBuf   = "";
    NimBLEDevice::deinit(true);
}

// ---------------------------------------------------------------------------
// API pública (thread-safe desde cualquier núcleo)
// ---------------------------------------------------------------------------
void begin(storage::Settings& settings) {
    ensureSyncPrimitives();
    s_settings = &settings;
    bool en = false;
    uint8_t pol = 0;
    {
        SettingsLock l;
        en  = settings.ble_enabled;
        pol = settings.ble_policy;
    }
    if (!en || pol == 3) {
        Serial.println("[BLE] deshabilitado por configuración");
        return;
    }
    startInternal(/*manual=*/false);
}

void start() {
    s_reqStop.store(false);
    s_reqStart.store(true);
}

void stop() {
    s_reqStart.store(false);
    s_reqStop.store(true);
}

bool isInitialized() { return s_initialized.load(); }
bool isAdvertising() {
    BleLock l;
    return s_initialized.load() && NimBLEDevice::getAdvertising()->isAdvertising();
}
bool isConnected() { return s_connected.load(); }

void notifyStatusChange() {
    if (!s_initialized.load()) return;
    BleLock l;
    if (!s_initialized.load() || !s_chrStat) return;
    String j = statusJson();
    s_chrStat->setValue(reinterpret_cast<const uint8_t*>(j.c_str()), j.length());
    if (s_connected.load()) s_chrStat->notify();
}

void clearAllBonds() {
    ensureSyncPrimitives();
    BleLock l;
    if (s_initialized.load()) {
        NimBLEDevice::deleteAllBonds();
        return;
    }
    nvs_handle_t h;
    if (nvs_open("nimble_bond", NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void executeAction(BleAction act) {
    switch (act) {
        case BleAction::SCAN_WIFI:
            runWifiScanAndRespond();
            break;
        case BleAction::RECONFIG_WIFI:
            if (s_settings) {
                storage::Settings snap;
                {
                    SettingsLock l;
                    snap = *s_settings;
                }
                netcfg::reconfigureFromSettings(snap);
            }
            break;
        case BleAction::BLE_OFF:
            stopInternal();
            break;
        case BleAction::REBOOT:
            ESP.restart();
            break;
        case BleAction::FACTORY_RESET:
            clearAllBonds();
            ESP.restart();
            break;
        default:
            break;
    }
}

void loop() {
    if (!s_settings) return;
    ensureSyncPrimitives();

    if (s_reqStop.exchange(false)) {
        stopInternal();
    }
    if (s_reqStart.exchange(false)) {
        startInternal(/*manual=*/true);
    }

    // Procesar acciones diferidas fuera del callback de NimBLE.
    if (s_pendingTimed.action != BleAction::NONE &&
        static_cast<int32_t>(millis() - s_pendingTimed.dueMs) >= 0) {
        BleAction act = s_pendingTimed.action;
        s_pendingTimed.action = BleAction::NONE;
        executeAction(act);
    }

    ActionItem item;
    while (s_actionQueue && xQueueReceive(s_actionQueue, &item, 0) == pdTRUE) {
        if (static_cast<int32_t>(millis() - item.dueMs) >= 0) {
            executeAction(item.action);
        } else {
            s_pendingTimed = item;
        }
    }

    uint32_t now = millis();

    // Política de apagado
    if (s_initialized.load() && !s_connected.load()) {
        uint8_t pol = 0;
        {
            SettingsLock l;
            pol = s_settings->ble_policy;
        }
        switch (pol) {
            case 1: {  // until_wifi (respeta ventana de gracia de 5 min si arranque manual)
                bool inGrace = s_manualGrace.load() &&
                               ((now - s_manualStartMs.load()) < BLE_MANUAL_GRACE_MS);
                if (!inGrace && WiFi.status() == WL_CONNECTED) {
                    Serial.println("[BLE] WiFi conectado, apagando BLE");
                    stopInternal();
                }
                break;
            }
            case 2: {  // 5min
                if ((now - s_startedMs.load()) > BLE_TIMED_OFF_MS) {
                    Serial.println("[BLE] timeout 5 min, apagando BLE");
                    stopInternal();
                }
                break;
            }
            default:
                break;
        }
    }

    // Notificación de cambios (solo desde networkTask Core 0)
    if (s_initialized.load() && s_connected.load() && (now - s_lastStatusMs) >= 500) {
        int32_t pos = motor::position();
        uint8_t st  = static_cast<uint8_t>(motor::state());
        bool    cal = motor::isCalibrated();
        if (pos != s_lastStatusPos || st != s_lastStatusSt || cal != s_lastStatusCal) {
            s_lastStatusPos = pos;
            s_lastStatusSt  = st;
            s_lastStatusCal = cal;
            s_lastStatusMs  = now;
            notifyStatusChange();
        }
    }
}

}  // namespace bleprov
