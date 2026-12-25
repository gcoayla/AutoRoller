#include "storage.h"

#include <atomic>
#include <cstring>

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config.h"
#include "validation.h"

namespace storage {

static Preferences       prefs;
static bool              s_ready = false;
static std::atomic<bool> s_posWritesDisabled{false};

// Recursivo: save() llama internamente a saveSchedules()/saveFavorites().
static SemaphoreHandle_t s_mtx = nullptr;

// Cabecera de versión/magic para blobs binarios en NVS.
static constexpr uint32_t SCHED_MAGIC   = 0x41525343u;  // "ARSC"
static constexpr uint16_t SCHED_VERSION = 1;
static constexpr uint32_t FAV_MAGIC     = 0x41524656u;  // "ARFV"
static constexpr uint16_t FAV_VERSION   = 1;

struct __attribute__((packed)) BlobHeader {
    uint32_t magic;
    uint16_t version;
    uint16_t payload_size;
};

struct Lock {
    Lock()  { if (s_mtx) xSemaphoreTakeRecursive(s_mtx, portMAX_DELAY); }
    ~Lock() { if (s_mtx) xSemaphoreGiveRecursive(s_mtx); }
};

void begin() {
    if (!s_mtx) s_mtx = xSemaphoreCreateRecursiveMutex();
    Lock l;
    s_posWritesDisabled.store(false);
    s_ready = prefs.begin(NVS_NAMESPACE, false);
    if (!s_ready) {
        Serial.println("[NVS] ERROR: no se pudo abrir Preferences");
    }
}

static String defaultHostname() {
    uint64_t mac = ESP.getEfuseMac();
    char buf[40];
    snprintf(buf, sizeof(buf), "%s-%04x",
             AUTOROLLER_DEFAULT_HOSTNAME_PREFIX,
             (uint16_t)(mac & 0xFFFF));
    return String(buf);
}

static bool writeBlobWithHeader(const char* key, uint32_t magic, uint16_t version,
                                const void* payload, size_t payloadSize) {
    if (!s_ready) return false;
    const size_t total = sizeof(BlobHeader) + payloadSize;
    uint8_t buf[sizeof(BlobHeader) + sizeof(Settings::schedules) + sizeof(Settings::favorites)];
    if (total > sizeof(buf)) return false;

    BlobHeader hdr{magic, version, static_cast<uint16_t>(payloadSize)};
    std::memcpy(buf, &hdr, sizeof(hdr));
    std::memcpy(buf + sizeof(hdr), payload, payloadSize);

    size_t written = prefs.putBytes(key, buf, total);
    if (written != total) {
        Serial.printf("[NVS] ERROR: putBytes('%s') escribió %u/%u\n",
                      key, (unsigned)written, (unsigned)total);
        return false;
    }
    return true;
}

static bool loadBlobWithHeader(const char* key, uint32_t magic, uint16_t version,
                               void* dst, size_t payloadSize, bool* wasLegacy) {
    if (wasLegacy) *wasLegacy = false;
    if (!s_ready) return false;

    size_t stored = prefs.getBytesLength(key);
    const size_t versionedSize = sizeof(BlobHeader) + payloadSize;

    if (stored == versionedSize) {
        uint8_t buf[sizeof(BlobHeader) + sizeof(Settings::schedules) + sizeof(Settings::favorites)];
        if (versionedSize > sizeof(buf)) return false;
        if (prefs.getBytes(key, buf, versionedSize) != versionedSize) return false;

        BlobHeader hdr{};
        std::memcpy(&hdr, buf, sizeof(hdr));
        if (hdr.magic != magic || hdr.version != version || hdr.payload_size != payloadSize) {
            Serial.printf("[NVS] blob '%s' con cabecera inválida; ignorado\n", key);
            return false;
        }
        std::memcpy(dst, buf + sizeof(hdr), payloadSize);
        return true;
    }

    // Compatibilidad con blobs heredados sin cabecera (se validan después).
    if (stored == payloadSize) {
        if (prefs.getBytes(key, dst, payloadSize) != payloadSize) return false;
        if (wasLegacy) *wasLegacy = true;
        return true;
    }
    return false;
}

Settings load() {
    Lock l;
    Settings s;
    if (!s_ready) {
        s.hostname = defaultHostname();
        return s;
    }

    s.hostname        = prefs.getString("hostname", defaultHostname());
    if (!validation::isValidHostname(s.hostname.c_str())) {
        s.hostname = defaultHostname();
    }
    s.wifi_ssid       = prefs.getString("wifi_ssid", "");
    s.wifi_password   = prefs.getString("wifi_pass", "");

    s.mqtt_enabled    = prefs.getBool("mqtt_en", false);
    s.mqtt_tls        = prefs.getBool("mqtt_tls", false);
    s.mqtt_host       = prefs.getString("mqtt_host", "");
    s.mqtt_port       = prefs.getUShort("mqtt_port", MQTT_DEFAULT_PORT);
    if (!validation::isValidMqttPort(s.mqtt_port)) s.mqtt_port = MQTT_DEFAULT_PORT;
    s.mqtt_user       = prefs.getString("mqtt_user", "");
    s.mqtt_password   = prefs.getString("mqtt_pass", "");
    s.mqtt_base_topic = prefs.getString("mqtt_topic", MQTT_DEFAULT_BASE_TOPIC);
    if (!validation::isValidMqttBaseTopic(s.mqtt_base_topic.c_str())) {
        s.mqtt_base_topic = MQTT_DEFAULT_BASE_TOPIC;
    }

    s.invert_direction = prefs.getBool("invert", DEFAULT_INVERT_DIRECTION);
    s.hold_torque      = prefs.getBool("hold_trq", false);
    s.max_speed_hz     = prefs.getUInt("max_speed", DEFAULT_MAX_SPEED_HZ);
    if (s.max_speed_hz < 100 || s.max_speed_hz > 50000) s.max_speed_hz = DEFAULT_MAX_SPEED_HZ;
    s.accel_hz_per_s   = prefs.getUInt("accel", DEFAULT_ACCEL_HZ_PER_S);
    if (s.accel_hz_per_s < 100 || s.accel_hz_per_s > 100000) s.accel_hz_per_s = DEFAULT_ACCEL_HZ_PER_S;
    s.max_position     = prefs.getInt("max_pos", DEFAULT_MAX_POSITION_STEPS);
    if (s.max_position < 100) s.max_position = DEFAULT_MAX_POSITION_STEPS;
    s.current_position = prefs.getInt("cur_pos", 0);
    if (s.current_position < 0) s.current_position = 0;
    if (s.current_position > s.max_position) s.current_position = s.max_position;

    s.mechanism_type   = prefs.getUChar("mech", DEFAULT_MECHANISM);
    if (s.mechanism_type > 1) s.mechanism_type = DEFAULT_MECHANISM;
    s.calibrated       = prefs.getBool("calibrated", false);
    s.use_endstops     = prefs.getBool("endstops", DEFAULT_USE_ENDSTOPS);

    uint8_t lo = prefs.getUChar("lim_open", 0);
    uint8_t hi = prefs.getUChar("lim_close", 100);
    auto lim = validation::clampLimits(lo, hi);
    s.limit_open  = lim.open;
    s.limit_close = lim.close;

    s.led_brightness   = prefs.getUChar("led_bri", DEFAULT_LED_BRIGHTNESS);

    s.ble_enabled      = prefs.getBool("ble_en", true);
    s.ble_policy       = prefs.getUChar("ble_pol", BLE_DEFAULT_POLICY);
    if (s.ble_policy > 3) s.ble_policy = BLE_DEFAULT_POLICY;
    s.ble_passkey      = prefs.getUInt("ble_pin", 0);
    if (!validation::isValidBlePasskey(s.ble_passkey)) s.ble_passkey = 0;
    s.api_token        = prefs.getString("api_tok", "");

    s.ntp_enabled      = prefs.getBool("ntp_en", true);
    s.ntp_server       = prefs.getString("ntp_srv", NTP_DEFAULT_SERVER);
    s.timezone         = prefs.getString("tz",      NTP_DEFAULT_TZ);

    // Schedules con magic/versión.
    bool legacySched = false;
    if (loadBlobWithHeader("sched", SCHED_MAGIC, SCHED_VERSION,
                           &s.schedules, sizeof(s.schedules), &legacySched)) {
        for (size_t i = 0; i < SCHEDULES_COUNT; ++i) {
            auto& e = s.schedules[i];
            if (!validation::isValidSchedule(e.hour, e.minute, e.days_mask, e.target_pct)) {
                e = ScheduleEntry{};
            }
        }
        (void)legacySched;
    }

    // Favoritas con magic/versión y NUL-termination forzada.
    bool legacyFavs = false;
    if (loadBlobWithHeader("favs", FAV_MAGIC, FAV_VERSION,
                           &s.favorites, sizeof(s.favorites), &legacyFavs)) {
        for (size_t i = 0; i < FAVORITES_COUNT; ++i) {
            auto& f = s.favorites[i];
            f.name[sizeof(f.name) - 1] = '\0';
            if (f.target_pct > 100) f.target_pct = 100;
        }
        (void)legacyFavs;
    }
    return s;
}

static bool putStrChecked(const char* key, const String& val) {
    size_t w = prefs.putString(key, val);
    return (val.length() == 0) ? (w <= 1) : (w == val.length());
}

bool save(const Settings& s) {
    Lock l;
    if (!s_ready) return false;
    bool ok = true;
    ok &= putStrChecked("hostname",   s.hostname);
    ok &= putStrChecked("wifi_ssid",  s.wifi_ssid);
    ok &= putStrChecked("wifi_pass",  s.wifi_password);

    ok &= (prefs.putBool("mqtt_en",     s.mqtt_enabled)    > 0);
    ok &= (prefs.putBool("mqtt_tls",    s.mqtt_tls)        > 0);
    ok &= putStrChecked("mqtt_host",  s.mqtt_host);
    ok &= (prefs.putUShort("mqtt_port", s.mqtt_port)       > 0);
    ok &= putStrChecked("mqtt_user",  s.mqtt_user);
    ok &= putStrChecked("mqtt_pass",  s.mqtt_password);
    ok &= putStrChecked("mqtt_topic", s.mqtt_base_topic);

    ok &= (prefs.putBool("invert",      s.invert_direction) > 0);
    ok &= (prefs.putBool("hold_trq",    s.hold_torque)      > 0);
    ok &= (prefs.putUInt("max_speed",   s.max_speed_hz)     > 0);
    ok &= (prefs.putUInt("accel",       s.accel_hz_per_s)   > 0);
    if (!s_posWritesDisabled.load()) {
        ok &= (prefs.putInt("max_pos",  s.max_position)     > 0);
        ok &= (prefs.putInt("cur_pos",  s.current_position) > 0);
        ok &= (prefs.putBool("calibrated", s.calibrated)    > 0);
    }
    ok &= (prefs.putBool("endstops",    s.use_endstops)     > 0);
    ok &= (prefs.putUChar("mech",       s.mechanism_type)   > 0);
    ok &= (prefs.putUChar("lim_open",   s.limit_open)       > 0);
    ok &= (prefs.putUChar("lim_close",  s.limit_close)      > 0);
    ok &= (prefs.putUChar("led_bri",    s.led_brightness)   > 0);

    ok &= (prefs.putBool("ble_en",      s.ble_enabled)      > 0);
    ok &= (prefs.putUChar("ble_pol",    s.ble_policy)       > 0);
    ok &= (prefs.putUInt("ble_pin",     s.ble_passkey)      > 0);
    ok &= putStrChecked("api_tok",    s.api_token);

    ok &= (prefs.putBool("ntp_en",      s.ntp_enabled)      > 0);
    ok &= putStrChecked("ntp_srv",    s.ntp_server);
    ok &= putStrChecked("tz",         s.timezone);

    ok &= saveSchedules(s);
    ok &= saveFavorites(s);
    if (!ok) Serial.println("[NVS] ERROR: una o más claves no se guardaron");
    return ok;
}

bool saveSchedules(const Settings& s) {
    Lock l;
    return writeBlobWithHeader("sched", SCHED_MAGIC, SCHED_VERSION,
                               &s.schedules, sizeof(s.schedules));
}

bool saveFavorites(const Settings& s) {
    Lock l;
    return writeBlobWithHeader("favs", FAV_MAGIC, FAV_VERSION,
                               &s.favorites, sizeof(s.favorites));
}

bool savePosition(int32_t position) {
    if (s_posWritesDisabled.load()) return false;
    Lock l;
    if (!s_ready || s_posWritesDisabled.load()) return false;
    return prefs.putInt("cur_pos", position) > 0;
}

bool saveCalibration(int32_t max_pos, int32_t cur_pos, bool calibrated) {
    if (s_posWritesDisabled.load()) return false;
    Lock l;
    if (!s_ready || s_posWritesDisabled.load()) return false;
    bool ok = true;
    ok &= (prefs.putInt("max_pos", max_pos) > 0);
    ok &= (prefs.putInt("cur_pos", cur_pos) > 0);
    ok &= (prefs.putBool("calibrated", calibrated) > 0);
    if (!ok) Serial.println("[NVS] ERROR: saveCalibration falló");
    return ok;
}

void disablePositionWrites() {
    s_posWritesDisabled.store(true);
}

bool factoryReset() {
    s_posWritesDisabled.store(true);
    Lock l;
    if (!s_ready) return false;
    bool ok = prefs.clear();
    if (!ok) Serial.println("[NVS] ERROR: prefs.clear() falló");
    return ok;
}

}  // namespace storage
