#include "mqtt_client.h"

#include <atomic>
#include <cstring>

#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "config.h"
#include "motor_controller.h"
#include "settings_lock.h"
#include "validation.h"

namespace mqtt {

struct MqttConfig {
    bool     enabled  = false;
    bool     tls      = false;
    String   hostname;
    String   host;
    uint16_t port     = MQTT_DEFAULT_PORT;
    String   user;
    String   password;
    String   base_topic = MQTT_DEFAULT_BASE_TOPIC;
};

static WiFiClient          s_wifiPlain;
static WiFiClientSecure    s_wifiSecure;
static PubSubClient        s_client;
static storage::Settings*  s_settings = nullptr;
static MqttConfig          s_cfg;

static std::atomic<bool>   s_enabled{false};
static std::atomic<bool>   s_connected{false};
static std::atomic<bool>   s_reqReconfigure{false};

static uint32_t            s_lastTryMs = 0;
static uint32_t            s_backoffMs = MQTT_RECONNECT_MS;
static uint32_t            s_lastPubMs = 0;
static int32_t             s_lastPubPos = INT32_MIN;
static uint8_t             s_lastPubState = 255;
static bool                s_lastPubCal = false;

static String              s_topicCmdPrefix;
static String              s_topicState;
static String              s_topicAvailability;
static String              s_topicHaConfig;
static String              s_clientId;

static constexpr uint32_t MQTT_BACKOFF_STEPS_MS[] = { 5000UL, 10000UL, 30000UL, 60000UL };
static constexpr uint32_t MQTT_MIN_PUB_MS         = 250UL;    // máx 4 Hz moviéndose
static constexpr uint32_t MQTT_IDLE_HEARTBEAT_MS  = 60000UL;  // 60 s en reposo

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

static void onMessage(char* topic, byte* payload, unsigned int len) {
    String t(topic);
    if (!t.startsWith(s_topicCmdPrefix)) return;
    String cmd = t.substring(s_topicCmdPrefix.length());

    char buf[65];
    size_t copyLen = len < (sizeof(buf) - 1) ? len : (sizeof(buf) - 1);
    if (copyLen > 0) std::memcpy(buf, payload, copyLen);
    buf[copyLen] = '\0';

    if (cmd == "set") {
        int32_t v = 0;
        if (!validation::parseStrictInt(buf, v) || v < 0 || v > 100) {
            Serial.printf("[MQTT] cmd/set inválido: '%s'\n", buf);
            return;
        }
        motor::moveToPercent(static_cast<uint8_t>(v));
    } else if (cmd == "open") {
        motor::moveToPercent(0);
    } else if (cmd == "close") {
        motor::moveToPercent(100);
    } else if (cmd == "stop") {
        motor::stop();
    } else if (cmd == "calibrate") {
        motor::calibrate();
    } else if (cmd == "command") {
        String p(buf);
        p.toUpperCase();
        if      (p == "OPEN")      motor::moveToPercent(0);
        else if (p == "CLOSE")     motor::moveToPercent(100);
        else if (p == "STOP")      motor::stop();
        else if (p == "CALIBRATE") motor::calibrate();
        else Serial.printf("[MQTT] cmd/command inválido: '%s'\n", buf);
    } else if (cmd == "favorite") {
        int32_t idx = -1;
        if (!validation::parseStrictInt(buf, idx) ||
            idx < 0 || idx >= static_cast<int32_t>(storage::FAVORITES_COUNT)) {
            Serial.printf("[MQTT] cmd/favorite inválido: '%s'\n", buf);
            return;
        }
        bool en = false;
        uint8_t pct = 0;
        if (s_settings) {
            SettingsLock l;
            en  = s_settings->favorites[idx].enabled;
            pct = s_settings->favorites[idx].target_pct;
        }
        if (en) motor::moveToPercent(pct);
    }
}

static String stateJson() {
    JsonDocument doc;
    doc["state"]      = stateName(motor::state());
    doc["position"]   = motor::position();
    doc["max"]        = motor::maxPosition();
    doc["percent"]    = motor::positionPercent();
    doc["calibrated"] = motor::isCalibrated();
    String out;
    serializeJson(doc, out);
    return out;
}

static void publishHaDiscovery() {
    JsonDocument doc;
    doc["name"]                  = s_cfg.hostname;
    doc["unique_id"]             = s_clientId;
    doc["device_class"]          = "shade";
    doc["command_topic"]         = s_topicCmdPrefix + "command";
    doc["payload_open"]          = "OPEN";
    doc["payload_close"]         = "CLOSE";
    doc["payload_stop"]          = "STOP";
    doc["position_topic"]        = s_topicState;
    // AutoRoller usa 0%=abierto, 100%=cerrado; Home Assistant usa 100=abierto, 0=cerrado.
    doc["position_template"]     = "{{ 100 - (value_json.percent | int) }}";
    doc["set_position_topic"]    = s_topicCmdPrefix + "set";
    doc["set_position_template"] = "{{ 100 - (position | int) }}";
    doc["position_open"]         = 100;
    doc["position_closed"]       = 0;
    doc["availability_topic"]    = s_topicAvailability;
    doc["payload_available"]     = "online";
    doc["payload_not_available"] = "offline";

    JsonObject dev = doc["device"].to<JsonObject>();
    JsonArray ids = dev["identifiers"].to<JsonArray>();
    ids.add(s_clientId);
    dev["name"]         = s_cfg.hostname;
    dev["manufacturer"] = "AutoRoller";
    dev["model"]        = HW_BOARD_NAME;
    dev["sw_version"]   = AUTOROLLER_FIRMWARE_VERSION;

    String out;
    serializeJson(doc, out);
    if (!s_client.publish(s_topicHaConfig.c_str(), out.c_str(), true)) {
        Serial.printf("[MQTT] WARN: HA discovery no publicado (%u bytes)\n", (unsigned)out.length());
    }
}

void publishState() {
    if (!s_client.connected()) return;
    s_client.publish(s_topicState.c_str(), stateJson().c_str(), true);
    s_lastPubMs    = millis();
    s_lastPubPos   = motor::position();
    s_lastPubState = static_cast<uint8_t>(motor::state());
    s_lastPubCal   = motor::isCalibrated();
}

bool isEnabled()   { return s_enabled.load(); }
bool isConnected() { return s_connected.load(); }

static void applyConfigInternal() {
    if (s_client.connected()) {
        s_client.publish(s_topicAvailability.c_str(), "offline", true);
        s_client.disconnect();
    }
    s_connected.store(false);
    s_backoffMs = MQTT_BACKOFF_STEPS_MS[0];
    s_lastTryMs = 0;

    if (!s_settings) {
        s_enabled.store(false);
        return;
    }

    {
        SettingsLock l;
        s_cfg.enabled    = s_settings->mqtt_enabled;
        s_cfg.tls        = s_settings->mqtt_tls;
        s_cfg.hostname   = s_settings->hostname;
        s_cfg.host       = s_settings->mqtt_host;
        s_cfg.port       = s_settings->mqtt_port;
        s_cfg.user       = s_settings->mqtt_user;
        s_cfg.password   = s_settings->mqtt_password;
        s_cfg.base_topic = s_settings->mqtt_base_topic;
    }

    if (!s_cfg.enabled || s_cfg.host.length() == 0) {
        s_enabled.store(false);
        Serial.println("[MQTT] deshabilitado");
        return;
    }

    s_wifiPlain.setTimeout(2);
    s_wifiSecure.setTimeout(2);
    if (s_cfg.tls) {
        // Por defecto acepta certificados autofirmados de brokers domésticos.
        // Para producción con CA propia, reemplaza por s_wifiSecure.setCACert(ROOT_CA_PEM).
        s_wifiSecure.setInsecure();
        s_client.setClient(s_wifiSecure);
    } else {
        s_client.setClient(s_wifiPlain);
    }

    s_client.setServer(s_cfg.host.c_str(), s_cfg.port);
    s_client.setKeepAlive(MQTT_KEEPALIVE_S);
    s_client.setSocketTimeout(2);
    s_client.setCallback(onMessage);
    s_client.setBufferSize(1024);

    uint64_t mac = ESP.getEfuseMac();
    char macSuffix[8];
    snprintf(macSuffix, sizeof(macSuffix), "%06lx", (unsigned long)(mac & 0xFFFFFFUL));
    s_clientId          = s_cfg.hostname + "-" + macSuffix;
    s_topicCmdPrefix    = s_cfg.base_topic + "/" + s_cfg.hostname + "/cmd/";
    s_topicState        = s_cfg.base_topic + "/" + s_cfg.hostname + "/state";
    s_topicAvailability = s_cfg.base_topic + "/" + s_cfg.hostname + "/availability";
    s_topicHaConfig     = "homeassistant/cover/" + s_cfg.hostname + "/config";

    s_enabled.store(true);
    Serial.printf("[MQTT] base=%s host=%s:%u tls=%d id=%s\n",
                  s_cfg.base_topic.c_str(), s_cfg.host.c_str(),
                  s_cfg.port, (int)s_cfg.tls, s_clientId.c_str());
}

static bool reconnect() {
    if (s_cfg.host.length() == 0) return false;
    bool ok;
    if (s_cfg.user.length() > 0) {
        ok = s_client.connect(s_clientId.c_str(),
                              s_cfg.user.c_str(),
                              s_cfg.password.c_str(),
                              s_topicAvailability.c_str(), 0, true,
                              "offline");
    } else {
        ok = s_client.connect(s_clientId.c_str(),
                              nullptr, nullptr,
                              s_topicAvailability.c_str(), 0, true,
                              "offline");
    }
    if (ok) {
        Serial.println("[MQTT] conectado");
        s_backoffMs = MQTT_BACKOFF_STEPS_MS[0];
        s_connected.store(true);
        s_client.subscribe((s_topicCmdPrefix + "+").c_str());
        s_client.publish(s_topicAvailability.c_str(), "online", true);
        publishHaDiscovery();
        publishState();
    } else {
        s_connected.store(false);
        Serial.printf("[MQTT] error de conexión: %d (próximo intento en %lus)\n",
                      s_client.state(), (unsigned long)(s_backoffMs / 1000UL));
        // Backoff exponencial: 5s -> 10s -> 30s -> 60s
        if (s_backoffMs < 10000UL)      s_backoffMs = 10000UL;
        else if (s_backoffMs < 30000UL) s_backoffMs = 30000UL;
        else                            s_backoffMs = 60000UL;
    }
    return ok;
}

void begin(storage::Settings& settings) {
    s_settings = &settings;
    applyConfigInternal();
}

void reconfigureFromSettings() {
    s_reqReconfigure.store(true);
}

void loop() {
    if (s_reqReconfigure.exchange(false)) {
        applyConfigInternal();
    }
    if (!s_enabled.load()) return;
    if (WiFi.status() != WL_CONNECTED) {
        s_connected.store(false);
        return;
    }

    uint32_t now = millis();
    if (!s_client.connected()) {
        s_connected.store(false);
        if (s_lastTryMs == 0 || (now - s_lastTryMs) >= s_backoffMs) {
            s_lastTryMs = now;
            reconnect();
        }
        return;
    }

    s_connected.store(true);
    s_client.loop();

    // Publicación orientada a cambios (máx 4 Hz) + heartbeat de 60 s.
    int32_t pos = motor::position();
    uint8_t st  = static_cast<uint8_t>(motor::state());
    bool    cal = motor::isCalibrated();
    bool changed = (pos != s_lastPubPos) || (st != s_lastPubState) || (cal != s_lastPubCal);
    if ((changed && (now - s_lastPubMs) >= MQTT_MIN_PUB_MS) ||
        (now - s_lastPubMs) >= MQTT_IDLE_HEARTBEAT_MS) {
        publishState();
    }
}

}  // namespace mqtt
