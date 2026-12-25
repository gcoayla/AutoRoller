// AutoRoller — punto de entrada
//
// Arquitectura:
//   - Core 0: tarea de red (WiFi, BLE, HTTP, MQTT, NTP, scheduler).
//   - Core 1 (en dual-core) / Core 0 (en ESP32-C3 unicore): tarea de motor
//     (alta prioridad, baja latencia) y loop de Arduino (UI/botones/LED).

#include <Arduino.h>
#include <esp_idf_version.h>
#include <esp_task_wdt.h>

#include "ble_provisioning.h"
#include "buttons.h"
#include "config.h"
#include "motor_controller.h"
#include "mqtt_client.h"
#include "scheduler.h"
#include "settings_lock.h"
#include "storage.h"
#include "time_sync.h"
#include "web_server.h"
#include "wifi_manager.h"

static constexpr uint32_t TWDT_TIMEOUT_S = 30;

static storage::Settings g_settings;

static void networkTask(void* /*arg*/) {
    esp_task_wdt_add(NULL);
    for (;;) {
        netcfg::loop();
        web::loop();
        mqtt::loop();
        bleprov::loop();
        timesync::loop();
        scheduler::loop();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void setup() {
    Serial.begin(115200);
    delay(50);
    Serial.printf("\n\nAutoRoller v%s · arrancando...\n", AUTOROLLER_FIRMWARE_VERSION);
    Serial.printf("  hw        = %s / %s / led=%s / btn=%s / end=%s\n",
                  HW_BOARD_NAME, HW_DRIVER_NAME, HW_LED_NAME,
                  HW_BUTTONS_NAME, HW_ENDSTOPS_NAME);

    initSettingsLock();
    storage::begin();
    g_settings = storage::load();
    Serial.printf("  hostname  = %s\n", g_settings.hostname.c_str());
    Serial.printf("  mqtt      = %s (tls=%d)\n",
                  g_settings.mqtt_enabled ? "on" : "off", (int)g_settings.mqtt_tls);
    Serial.printf("  endstops  = %s\n", g_settings.use_endstops ? "on" : "off");
    Serial.printf("  ble       = %s (policy=%u)\n",
                  g_settings.ble_enabled ? "on" : "off", g_settings.ble_policy);
    Serial.printf("  ntp       = %s\n", g_settings.ntp_enabled ? "on" : "off");

    motor::begin(g_settings);
    netcfg::begin(g_settings);
    web::begin(g_settings);
    mqtt::begin(g_settings);
    bleprov::begin(g_settings);
    timesync::begin(g_settings);
    scheduler::begin(g_settings);
    ui::begin(g_settings.led_brightness);

    // Watchdog compatible con ESP-IDF v4 y v5.
#if defined(ESP_IDF_VERSION) && ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
    esp_task_wdt_config_t wdtCfg{};
    wdtCfg.timeout_ms     = TWDT_TIMEOUT_S * 1000U;
    wdtCfg.idle_core_mask = 0;
    wdtCfg.trigger_panic  = true;
    esp_err_t wdtErr = esp_task_wdt_reconfigure(&wdtCfg);
    if (wdtErr != ESP_OK) {
        esp_task_wdt_init(&wdtCfg);
    }
#else
    esp_task_wdt_init(TWDT_TIMEOUT_S, /*panic=*/true);
#endif

    BaseType_t okNet = xTaskCreatePinnedToCore(
        networkTask, "net", NETWORK_TASK_STACK,
        nullptr, NETWORK_TASK_PRIO, nullptr, NETWORK_TASK_CORE);
    if (okNet != pdPASS) {
        Serial.println("[BOOT] FATAL: no se pudo crear networkTask");
        delay(1000);
        ESP.restart();
    }

    BaseType_t okMotor = xTaskCreatePinnedToCore(
        motor::task, "motor", MOTOR_TASK_STACK,
        nullptr, MOTOR_TASK_PRIO, nullptr, MOTOR_TASK_CORE);
    if (okMotor != pdPASS) {
        Serial.println("[BOOT] FATAL: no se pudo crear motorTask");
        delay(1000);
        ESP.restart();
    }

    // Loop de Arduino también vigilado.
    esp_task_wdt_add(NULL);

    Serial.println("AutoRoller listo.");
}

void loop() {
    // UI local (botones + LED throttled a ~30 Hz).
    // MQTT y BLE se ejecutan exclusivamente en networkTask (Core 0).
    ui::loop();
    esp_task_wdt_reset();
    delay(5);
}
