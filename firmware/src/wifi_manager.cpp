#include "wifi_manager.h"

#include <atomic>

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "config.h"
#include "settings_lock.h"

namespace netcfg {

static std::atomic<uint8_t> s_mode{static_cast<uint8_t>(Mode::BOOT)};
static std::atomic<bool>    s_forcePortal{false};
static std::atomic<bool>    s_reqReconfigure{false};
static std::atomic<bool>    s_mdnsStarted{false};

static DNSServer s_dns;
static bool      s_dnsStarted = false;
static uint32_t  s_lastTryMs = 0;
static uint32_t  s_portalEnteredMs = 0;
static uint32_t  s_lastPortalRetryMs = 0;

static constexpr uint32_t STA_CONNECT_TIMEOUT_MS = 30000UL;
static constexpr uint32_t PORTAL_STA_RETRY_MS    = 120000UL;

// Copias locales protegidas por SettingsLock (sin punteros colgantes).
static String s_hostname;
static String s_ssid;
static String s_password;

static void setMode(Mode m) {
    s_mode.store(static_cast<uint8_t>(m));
}

static void stopMdns() {
    if (s_mdnsStarted.exchange(false)) {
        MDNS.end();
    }
}

static void stopDns() {
    if (s_dnsStarted) {
        s_dns.stop();
        s_dnsStarted = false;
    }
}

static String buildApPassword() {
#if defined(AUTOROLLER_AP_AUTO_PASSWORD)
    uint64_t mac = ESP.getEfuseMac();
    char buf[16];
    snprintf(buf, sizeof(buf), "AR-%08lx", (unsigned long)(mac & 0xFFFFFFFFUL));
    return String(buf);
#else
    return String(AUTOROLLER_AP_PASSWORD);
#endif
}

static void snapshotFrom(const storage::Settings& settings) {
    SettingsLock l;
    s_hostname = settings.hostname;
    s_ssid     = settings.wifi_ssid;
    s_password = settings.wifi_password;
}

static void startPortal() {
    stopMdns();
    stopDns();

    String host;
    {
        SettingsLock l;
        host = s_hostname;
    }
    String apPass = buildApPassword();

    Serial.println("[WiFi] Arrancando portal cautivo...");
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_AP);
    if (apPass.length() >= 8) {
        WiFi.softAP(host.c_str(), apPass.c_str());
    } else {
        WiFi.softAP(host.c_str(), nullptr);
    }
    delay(100);
    s_dns.start(53, "*", WiFi.softAPIP());
    s_dnsStarted = true;
    s_portalEnteredMs = millis();
    s_lastPortalRetryMs = s_portalEnteredMs;
    setMode(Mode::PORTAL);

#if defined(AUTOROLLER_AP_AUTO_PASSWORD)
    Serial.printf("[WiFi] AP=\"%s\" PASS=\"%s\" IP=%s\n",
                  host.c_str(), apPass.c_str(), WiFi.softAPIP().toString().c_str());
#else
    Serial.printf("[WiFi] AP=\"%s\" IP=%s\n",
                  host.c_str(), WiFi.softAPIP().toString().c_str());
#endif
}

static void connectSTA() {
    stopMdns();
    stopDns();

    String host, ssid, pass;
    {
        SettingsLock l;
        host = s_hostname;
        ssid = s_ssid;
        pass = s_password;
    }

    if (ssid.length() == 0) {
        startPortal();
        return;
    }

    Serial.printf("[WiFi] Conectando a SSID=\"%s\"...\n", ssid.c_str());
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(host.c_str());
    WiFi.begin(ssid.c_str(), pass.c_str());
    setMode(Mode::CONNECTING);
    s_lastTryMs = millis();
}

void begin(storage::Settings& settings) {
    snapshotFrom(settings);
    String ssid;
    {
        SettingsLock l;
        ssid = s_ssid;
    }
    if (ssid.length() == 0) {
        startPortal();
        return;
    }
    connectSTA();
}

void forcePortal() {
    s_forcePortal.store(true);
}

void prepareForScan() {
    if (mode() == Mode::PORTAL && WiFi.getMode() == WIFI_AP) {
        WiFi.mode(WIFI_AP_STA);
    }
}

void reconfigureFromSettings(const storage::Settings& settings) {
    snapshotFrom(settings);
    s_reqReconfigure.store(true);
}

void loop() {
    if (s_forcePortal.exchange(false)) {
        stopMdns();
        stopDns();
        WiFi.disconnect(true, true);
        delay(100);
        startPortal();
        return;
    }

    if (s_reqReconfigure.exchange(false)) {
        stopMdns();
        stopDns();
        WiFi.softAPdisconnect(true);
        WiFi.disconnect(true, false);
        delay(100);
        String ssid;
        {
            SettingsLock l;
            ssid = s_ssid;
        }
        if (ssid.length() == 0) startPortal();
        else                    connectSTA();
        return;
    }

    Mode m = mode();
    if (m == Mode::PORTAL) {
        if (s_dnsStarted) s_dns.processNextRequest();

        // Si hay SSID configurado y nadie está conectado al AP, reintentar STA cada 120s
        // para no quedar aislado permanentemente tras un reinicio del router.
        uint32_t now = millis();
        if ((now - s_lastPortalRetryMs) >= PORTAL_STA_RETRY_MS) {
            s_lastPortalRetryMs = now;
            bool hasSsid = false;
            {
                SettingsLock l;
                hasSsid = (s_ssid.length() > 0);
            }
            if (hasSsid && WiFi.softAPgetStationNum() == 0) {
                Serial.println("[WiFi] Portal sin clientes: reintentando STA...");
                connectSTA();
            }
        }
        return;
    }

    if (m == Mode::CONNECTING) {
        if (WiFi.status() == WL_CONNECTED) {
            setMode(Mode::CONNECTED);
            String host;
            {
                SettingsLock l;
                host = s_hostname;
            }
            Serial.printf("[WiFi] Conectado: %s · IP=%s\n",
                          WiFi.SSID().c_str(),
                          WiFi.localIP().toString().c_str());
            stopMdns();
            if (MDNS.begin(host.c_str())) {
                MDNS.addService("http", "tcp", AUTOROLLER_HTTP_PORT);
                MDNS.addService("autoroller", "tcp", AUTOROLLER_HTTP_PORT);
                s_mdnsStarted.store(true);
                Serial.printf("[mDNS] http://%s.local/\n", host.c_str());
            }
        } else if ((millis() - s_lastTryMs) >= STA_CONNECT_TIMEOUT_MS) {
            Serial.println("[WiFi] Timeout. Volviendo al portal.");
            startPortal();
        }
        return;
    }

    if (m == Mode::CONNECTED && WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Desconectado. Reintentando...");
        connectSTA();
    }
}

Mode mode() {
    return static_cast<Mode>(s_mode.load());
}

String currentIP() {
    return (mode() == Mode::PORTAL)
        ? WiFi.softAPIP().toString()
        : WiFi.localIP().toString();
}

String currentSSID() {
    return WiFi.SSID();
}

String hostname() {
    SettingsLock l;
    return s_hostname;
}

}  // namespace netcfg
