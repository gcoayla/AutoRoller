#include "time_sync.h"

#include <atomic>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#include <WiFi.h>

#include "config.h"
#include "settings_lock.h"

namespace timesync {

static bool              s_started = false;
static std::atomic<bool> s_synced{false};
static String            s_tz;
static String            s_server;
static bool              s_enabled = true;
static uint32_t          s_lastCheck = 0;

static void applyTz(const String& tz) {
    if (tz.length() > 0) {
        setenv("TZ", tz.c_str(), 1);
        tzset();
    }
}

void begin(const storage::Settings& settings) {
    SettingsLock l;
    s_enabled = settings.ntp_enabled;
    s_server  = settings.ntp_server.length() ? settings.ntp_server : String(NTP_DEFAULT_SERVER);
    s_tz      = settings.timezone.length()   ? settings.timezone   : String(NTP_DEFAULT_TZ);
    applyTz(s_tz);
}

void reconfigureFromSettings(const storage::Settings& settings) {
    SettingsLock l;
    s_enabled = settings.ntp_enabled;
    s_server  = settings.ntp_server.length() ? settings.ntp_server : String(NTP_DEFAULT_SERVER);
    s_tz      = settings.timezone.length()   ? settings.timezone   : String(NTP_DEFAULT_TZ);
    s_started = false;
    applyTz(s_tz);
}

bool setManualEpoch(time_t epoch) {
    if (epoch < 1700000000) return false;
    struct timeval tv{};
    tv.tv_sec  = epoch;
    tv.tv_usec = 0;
    if (settimeofday(&tv, nullptr) != 0) return false;
    {
        SettingsLock l;
        applyTz(s_tz);
    }
    s_synced.store(true);
    Serial.printf("[NTP] hora fijada manualmente: %s\n", currentLocalDateTime().c_str());
    return true;
}

bool isSynced() {
    return s_synced.load();
}

static void doSync() {
    String srv, tz;
    bool en;
    {
        SettingsLock l;
        en  = s_enabled;
        srv = s_server;
        tz  = s_tz;
        if (!en || s_started) return;
        s_started = true;
    }
    Serial.printf("[NTP] sincronizando con %s (+ backups) · TZ=%s\n",
                  srv.c_str(), tz.c_str());
    configTzTime(tz.c_str(), srv.c_str(), NTP_BACKUP_SERVER_1, NTP_BACKUP_SERVER_2);
}

void loop() {
    bool en;
    {
        SettingsLock l;
        en = s_enabled;
    }
    if (!en) return;
    if (WiFi.status() != WL_CONNECTED) {
        SettingsLock l;
        s_started = false;
        return;
    }
    doSync();
    if (!s_synced.load() && (millis() - s_lastCheck > 1000)) {
        s_lastCheck = millis();
        time_t now = time(nullptr);
        if (now > 1700000000) {
            s_synced.store(true);
            Serial.printf("[NTP] hora sincronizada: %s\n",
                          currentLocalDateTime().c_str());
        }
    }
}

String currentLocalTime() {
    time_t now = time(nullptr);
    struct tm tm{};
    localtime_r(&now, &tm);
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return String(buf);
}

String currentLocalDateTime() {
    time_t now = time(nullptr);
    struct tm tm{};
    localtime_r(&now, &tm);
    char buf[24];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec);
    return String(buf);
}

}  // namespace timesync
