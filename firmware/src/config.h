// AutoRoller — configuración global
// Cambia aquí los valores por defecto o selecciona un perfil de hardware vía
// build_flags en platformio.ini (ver hardware_profiles.h). Casi todo se puede
// sobreescribir en runtime desde el portal web o BLE.

#pragma once

#include <Arduino.h>

#include "hardware_profiles.h"

// =============================================================================
//  Identidad del dispositivo
// =============================================================================
#define AUTOROLLER_DEFAULT_HOSTNAME_PREFIX  "autoroller"
#ifndef AUTOROLLER_AP_PASSWORD
  #define AUTOROLLER_AP_PASSWORD            ""        // vacío = abierta (o define WPA2 >= 8 chars)
#endif
#define AUTOROLLER_HTTP_PORT                80
#define AUTOROLLER_OTA_PORT                 3232

// =============================================================================
//  Lógica de I/O
// =============================================================================
#ifndef BUTTON_ACTIVE_LOW
  #define BUTTON_ACTIVE_LOW  1
#endif
#ifndef EN_ACTIVE_LOW
  #define EN_ACTIVE_LOW      1   // TMC2208/TMC2209/A4988/DRV8825 → EN activo en LOW
#endif
#ifndef ENDSTOP_DEBOUNCE_MS
  #define ENDSTOP_DEBOUNCE_MS 15
#endif
#ifndef STALLGUARD_BLANKING_MS
  #define STALLGUARD_BLANKING_MS 150
#endif

// =============================================================================
//  Motor
// =============================================================================
#if defined(MOTOR_DRIVER_ULN2003)
  // 28BYJ-48 (5V/12V) con reductora 1:63.68395 -> ~4076 medios pasos/vuelta.
  #define DEFAULT_STEPS_PER_REV       4076
  #define DEFAULT_MICROSTEPS          2
  #define DEFAULT_MAX_SPEED_HZ        800
  #define DEFAULT_ACCEL_HZ_PER_S      1000
  #define DEFAULT_HOMING_SPEED_HZ     400
  #define DEFAULT_MAX_POSITION_STEPS  16304   // ~4 vueltas
#elif defined(MOTOR_DRIVER_DC_HBRIDGE)
  // Motor DC con puente H (L298N / TB6612FNG / DRV8833).
  // Con encoder usa pulsos/s; sin encoder estima pasos virtuales/s.
  #define DEFAULT_STEPS_PER_REV       1000
  #define DEFAULT_MICROSTEPS          1
  #define DEFAULT_MAX_SPEED_HZ        1000
  #define DEFAULT_ACCEL_HZ_PER_S      2000
  #define DEFAULT_HOMING_SPEED_HZ     500
  #define DEFAULT_MAX_POSITION_STEPS  10000
#else
  // Paso a paso STEP/DIR (TMC2209, TMC2208, A4988, DRV8825).
  #define DEFAULT_STEPS_PER_REV       200
  #define DEFAULT_MICROSTEPS          16
  #define DEFAULT_MAX_SPEED_HZ        2400    // pasos/s — suave para chain-puller
  #define DEFAULT_ACCEL_HZ_PER_S      3000
  #define DEFAULT_HOMING_SPEED_HZ     600
  #define DEFAULT_MAX_POSITION_STEPS  12000
#endif

#define DEFAULT_INVERT_DIRECTION    false

// =============================================================================
//  Mecanismo
// =============================================================================
// 0 = chain_puller (DEFAULT): rueda dentada externa sobre cadena de bolitas.
// 1 = in_tube: motor acoplado al tubo del estor enrollable.
#define MECH_CHAIN_PULLER  0
#define MECH_IN_TUBE       1
#define DEFAULT_MECHANISM  MECH_CHAIN_PULLER

// =============================================================================
//  LED de estado
// =============================================================================
#ifndef LED_COUNT
  #define LED_COUNT  1   // pon 8 ó 12 si usas un anillo WS2812
#endif
#define DEFAULT_LED_BRIGHTNESS  64   // 0..255 (0 = modo noche apagado)

// =============================================================================
//  Anti-rebote botones (ms)
// =============================================================================
#define BUTTON_DEBOUNCE_MS         30
#define BUTTON_LONGPRESS_MS        800

// =============================================================================
//  MQTT — defaults (vacío = deshabilitado)
// =============================================================================
#define MQTT_DEFAULT_PORT          1883
#define MQTT_DEFAULT_BASE_TOPIC    "autoroller"
#define MQTT_KEEPALIVE_S           30
#define MQTT_RECONNECT_MS          5000

// =============================================================================
//  Almacenamiento NVS
// =============================================================================
#define NVS_NAMESPACE              "autoroller"

// =============================================================================
//  Bluetooth Low Energy (BLE) — provisionamiento y control
// =============================================================================
#define BLE_NAME_PREFIX            "AutoRoller"

#define BLE_SVC_UUID               "5a6f7e10-1a0e-4b0f-bd54-aaaa00000001"
#define BLE_CHR_REQUEST_UUID       "5a6f7e10-1a0e-4b0f-bd54-aaaa00000002"
#define BLE_CHR_RESPONSE_UUID      "5a6f7e10-1a0e-4b0f-bd54-aaaa00000003"
#define BLE_CHR_STATUS_UUID        "5a6f7e10-1a0e-4b0f-bd54-aaaa00000004"

// Política por defecto:
//   0 = always     (BLE siempre encendido)
//   1 = until_wifi (apaga BLE cuando WiFi conecta)
//   2 = 5min       (apaga BLE 5 min tras arranque)
//   3 = off        (BLE deshabilitado salvo activación manual)
#define BLE_DEFAULT_POLICY         0
#define BLE_TIMED_OFF_MS           (5 * 60 * 1000UL)
#define BLE_MANUAL_GRACE_MS        (5 * 60 * 1000UL)
#define BLE_USE_PASSKEY            0

// =============================================================================
//  NTP / hora
// =============================================================================
#define NTP_DEFAULT_SERVER         "pool.ntp.org"
#define NTP_BACKUP_SERVER_1        "time.cloudflare.com"
#define NTP_BACKUP_SERVER_2        "time.nist.gov"
#define NTP_DEFAULT_TZ             "CET-1CEST,M3.5.0/2,M10.5.0/3"

// =============================================================================
//  Programador horario (schedules)
// =============================================================================
#define SCHEDULER_MAX_ENTRIES      8

// =============================================================================
//  Tareas FreeRTOS
// =============================================================================
// En ESP32 dual-core: MOTOR_TASK_CORE=1, NETWORK_TASK_CORE=0.
// En ESP32-C3 / unicore: ambos corren en Core 0.
#define MOTOR_TASK_STACK           4096
#define MOTOR_TASK_PRIO            5

#define NETWORK_TASK_CORE          0
#define NETWORK_TASK_STACK         8192
#define NETWORK_TASK_PRIO          3
