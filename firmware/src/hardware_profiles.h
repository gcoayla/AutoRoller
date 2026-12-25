// AutoRoller — perfiles de hardware (placas, drivers, LED, botones, finales)
// Seleccionables en tiempo de compilación vía build_flags en platformio.ini.
// Todos los mapeos evitan conflictos con Flash/PSRAM/strapping/USB nativo.

#pragma once

// =============================================================================
//  Placa (default: ESP32-WROOM-32 DevKit v1 30/38-pin)
// =============================================================================
#if !defined(AUTOROLLER_BOARD_ESP32_DEVKIT) && \
    !defined(AUTOROLLER_BOARD_S3) && \
    !defined(AUTOROLLER_BOARD_C3) && \
    !defined(AUTOROLLER_BOARD_D1_MINI) && \
    !defined(AUTOROLLER_BOARD_XIAO_C3)
  #define AUTOROLLER_BOARD_ESP32_DEVKIT 1
#endif

#if defined(AUTOROLLER_BOARD_S3)
  // ESP32-S3 DevKitC-1 — ZERO uso de 19, 20 (USB nativo) ni 26-37 (Flash/PSRAM)
  #define HW_BOARD_NAME           "esp32-s3"
  #ifndef PIN_STEP
    #define PIN_STEP              4
  #endif
  #ifndef PIN_DIR
    #define PIN_DIR               5
  #endif
  #ifndef PIN_EN
    #define PIN_EN                6
  #endif
  #ifndef PIN_MS1
    #define PIN_MS1               7
  #endif
  #ifndef PIN_MS2
    #define PIN_MS2               15
  #endif
  #ifndef PIN_MS3
    #define PIN_MS3               16
  #endif
  #ifndef PIN_ENDSTOP_TOP
    #define PIN_ENDSTOP_TOP       17
  #endif
  #ifndef PIN_ENDSTOP_BOTTOM
    #define PIN_ENDSTOP_BOTTOM    18
  #endif
  #ifndef PIN_DIAG
    #define PIN_DIAG              3
  #endif
  #ifndef PIN_BUTTON_UP
    #define PIN_BUTTON_UP         8
  #endif
  #ifndef PIN_BUTTON_DOWN
    #define PIN_BUTTON_DOWN       9
  #endif
  #ifndef PIN_BUTTON_STOP
    #define PIN_BUTTON_STOP       10
  #endif
  #ifndef PIN_LED_STATUS
    #define PIN_LED_STATUS        48
  #endif
  #ifndef PIN_I2C_SDA
    #define PIN_I2C_SDA           41
  #endif
  #ifndef PIN_I2C_SCL
    #define PIN_I2C_SCL           42
  #endif
  #ifndef PIN_ULN_IN1
    #define PIN_ULN_IN1           4
  #endif
  #ifndef PIN_ULN_IN2
    #define PIN_ULN_IN2           5
  #endif
  #ifndef PIN_ULN_IN3
    #define PIN_ULN_IN3           6
  #endif
  #ifndef PIN_ULN_IN4
    #define PIN_ULN_IN4           7
  #endif
  #ifndef PIN_DC_IN1
    #define PIN_DC_IN1            4
  #endif
  #ifndef PIN_DC_IN2
    #define PIN_DC_IN2            5
  #endif
  #ifndef PIN_DC_PWM
    #define PIN_DC_PWM            6
  #endif
  #ifndef PIN_DC_ENC_A
    #define PIN_DC_ENC_A          17
  #endif
  #ifndef PIN_DC_ENC_B
    #define PIN_DC_ENC_B          18
  #endif
  #ifndef MOTOR_TASK_CORE
    #define MOTOR_TASK_CORE       1
  #endif

#elif defined(AUTOROLLER_BOARD_C3)
  // ESP32-C3 SuperMini / DevKitM-1 — evita strapping pins 8 y 9
  #define HW_BOARD_NAME           "esp32-c3"
  #ifndef PIN_STEP
    #define PIN_STEP              4
  #endif
  #ifndef PIN_DIR
    #define PIN_DIR               5
  #endif
  #ifndef PIN_EN
    #define PIN_EN                6
  #endif
  #ifndef PIN_MS1
    #define PIN_MS1               -1
  #endif
  #ifndef PIN_MS2
    #define PIN_MS2               -1
  #endif
  #ifndef PIN_MS3
    #define PIN_MS3               -1
  #endif
  #ifndef PIN_ENDSTOP_TOP
    #define PIN_ENDSTOP_TOP       7
  #endif
  #ifndef PIN_ENDSTOP_BOTTOM
    #define PIN_ENDSTOP_BOTTOM    10
  #endif
  #ifndef PIN_DIAG
    #define PIN_DIAG              20
  #endif
  #ifndef PIN_BUTTON_UP
    #define PIN_BUTTON_UP         0
  #endif
  #ifndef PIN_BUTTON_DOWN
    #define PIN_BUTTON_DOWN       1
  #endif
  #ifndef PIN_BUTTON_STOP
    #define PIN_BUTTON_STOP       21
  #endif
  #ifndef PIN_LED_STATUS
    #define PIN_LED_STATUS        3
  #endif
  #ifndef PIN_I2C_SDA
    #define PIN_I2C_SDA           2
  #endif
  #ifndef PIN_I2C_SCL
    #define PIN_I2C_SCL           -1
  #endif
  #ifndef PIN_ULN_IN1
    #define PIN_ULN_IN1           4
  #endif
  #ifndef PIN_ULN_IN2
    #define PIN_ULN_IN2           5
  #endif
  #ifndef PIN_ULN_IN3
    #define PIN_ULN_IN3           6
  #endif
  #ifndef PIN_ULN_IN4
    #define PIN_ULN_IN4           20
  #endif
  #ifndef PIN_DC_IN1
    #define PIN_DC_IN1            4
  #endif
  #ifndef PIN_DC_IN2
    #define PIN_DC_IN2            5
  #endif
  #ifndef PIN_DC_PWM
    #define PIN_DC_PWM            6
  #endif
  #ifndef PIN_DC_ENC_A
    #define PIN_DC_ENC_A          7
  #endif
  #ifndef PIN_DC_ENC_B
    #define PIN_DC_ENC_B          10
  #endif
  #ifndef MOTOR_TASK_CORE
    #define MOTOR_TASK_CORE       0
  #endif

#elif defined(AUTOROLLER_BOARD_XIAO_C3)
  // Seeed XIAO ESP32-C3
  #define HW_BOARD_NAME           "xiao-c3"
  #ifndef PIN_STEP
    #define PIN_STEP              4
  #endif
  #ifndef PIN_DIR
    #define PIN_DIR               5
  #endif
  #ifndef PIN_EN
    #define PIN_EN                6
  #endif
  #ifndef PIN_MS1
    #define PIN_MS1               -1
  #endif
  #ifndef PIN_MS2
    #define PIN_MS2               -1
  #endif
  #ifndef PIN_MS3
    #define PIN_MS3               -1
  #endif
  #ifndef PIN_ENDSTOP_TOP
    #define PIN_ENDSTOP_TOP       7
  #endif
  #ifndef PIN_ENDSTOP_BOTTOM
    #define PIN_ENDSTOP_BOTTOM    10
  #endif
  #ifndef PIN_DIAG
    #define PIN_DIAG              -1
  #endif
  #ifndef PIN_BUTTON_UP
    #define PIN_BUTTON_UP         2
  #endif
  #ifndef PIN_BUTTON_DOWN
    #define PIN_BUTTON_DOWN       3
  #endif
  #ifndef PIN_BUTTON_STOP
    #define PIN_BUTTON_STOP       -1
  #endif
  #ifndef PIN_LED_STATUS
    #define PIN_LED_STATUS        20
  #endif
  #ifndef PIN_I2C_SDA
    #define PIN_I2C_SDA           6
  #endif
  #ifndef PIN_I2C_SCL
    #define PIN_I2C_SCL           7
  #endif
  #ifndef PIN_ULN_IN1
    #define PIN_ULN_IN1           4
  #endif
  #ifndef PIN_ULN_IN2
    #define PIN_ULN_IN2           5
  #endif
  #ifndef PIN_ULN_IN3
    #define PIN_ULN_IN3           6
  #endif
  #ifndef PIN_ULN_IN4
    #define PIN_ULN_IN4           21
  #endif
  #ifndef PIN_DC_IN1
    #define PIN_DC_IN1            4
  #endif
  #ifndef PIN_DC_IN2
    #define PIN_DC_IN2            5
  #endif
  #ifndef PIN_DC_PWM
    #define PIN_DC_PWM            6
  #endif
  #ifndef PIN_DC_ENC_A
    #define PIN_DC_ENC_A          7
  #endif
  #ifndef PIN_DC_ENC_B
    #define PIN_DC_ENC_B          10
  #endif
  #ifndef MOTOR_TASK_CORE
    #define MOTOR_TASK_CORE       0
  #endif

#elif defined(AUTOROLLER_BOARD_D1_MINI)
  // Wemos D1 Mini ESP32
  #define HW_BOARD_NAME           "d1-mini-esp32"
  #ifndef PIN_STEP
    #define PIN_STEP              26
  #endif
  #ifndef PIN_DIR
    #define PIN_DIR               27
  #endif
  #ifndef PIN_EN
    #define PIN_EN                14
  #endif
  #ifndef PIN_MS1
    #define PIN_MS1               25
  #endif
  #ifndef PIN_MS2
    #define PIN_MS2               33
  #endif
  #ifndef PIN_MS3
    #define PIN_MS3               32
  #endif
  #ifndef PIN_ENDSTOP_TOP
    #define PIN_ENDSTOP_TOP       34  // input-only
  #endif
  #ifndef PIN_ENDSTOP_BOTTOM
    #define PIN_ENDSTOP_BOTTOM    35  // input-only
  #endif
  #ifndef PIN_DIAG
    #define PIN_DIAG              36  // input-only
  #endif
  #ifndef PIN_BUTTON_UP
    #define PIN_BUTTON_UP         18
  #endif
  #ifndef PIN_BUTTON_DOWN
    #define PIN_BUTTON_DOWN       19
  #endif
  #ifndef PIN_BUTTON_STOP
    #define PIN_BUTTON_STOP       17
  #endif
  #ifndef PIN_LED_STATUS
    #define PIN_LED_STATUS        23
  #endif
  #ifndef PIN_I2C_SDA
    #define PIN_I2C_SDA           21
  #endif
  #ifndef PIN_I2C_SCL
    #define PIN_I2C_SCL           22
  #endif
  #ifndef PIN_ULN_IN1
    #define PIN_ULN_IN1           26
  #endif
  #ifndef PIN_ULN_IN2
    #define PIN_ULN_IN2           27
  #endif
  #ifndef PIN_ULN_IN3
    #define PIN_ULN_IN3           14
  #endif
  #ifndef PIN_ULN_IN4
    #define PIN_ULN_IN4           25
  #endif
  #ifndef PIN_DC_IN1
    #define PIN_DC_IN1            26
  #endif
  #ifndef PIN_DC_IN2
    #define PIN_DC_IN2            27
  #endif
  #ifndef PIN_DC_PWM
    #define PIN_DC_PWM            14
  #endif
  #ifndef PIN_DC_ENC_A
    #define PIN_DC_ENC_A          34
  #endif
  #ifndef PIN_DC_ENC_B
    #define PIN_DC_ENC_B          35
  #endif
  #ifndef MOTOR_TASK_CORE
    #define MOTOR_TASK_CORE       1
  #endif

#else
  // ESP32-WROOM-32 DevKit v1 (30/38-pin, default)
  #define HW_BOARD_NAME           "esp32-devkit"
  #ifndef PIN_STEP
    #define PIN_STEP              26
  #endif
  #ifndef PIN_DIR
    #define PIN_DIR               27
  #endif
  #ifndef PIN_EN
    #define PIN_EN                14
  #endif
  #ifndef PIN_MS1
    #define PIN_MS1               25
  #endif
  #ifndef PIN_MS2
    #define PIN_MS2               33
  #endif
  #ifndef PIN_MS3
    #define PIN_MS3               32
  #endif
  #ifndef PIN_ENDSTOP_TOP
    #define PIN_ENDSTOP_TOP       34  // input-only
  #endif
  #ifndef PIN_ENDSTOP_BOTTOM
    #define PIN_ENDSTOP_BOTTOM    35  // input-only
  #endif
  #ifndef PIN_DIAG
    #define PIN_DIAG              36  // input-only
  #endif
  #ifndef PIN_BUTTON_UP
    #define PIN_BUTTON_UP         18
  #endif
  #ifndef PIN_BUTTON_DOWN
    #define PIN_BUTTON_DOWN       19
  #endif
  #ifndef PIN_BUTTON_STOP
    #define PIN_BUTTON_STOP       17
  #endif
  #ifndef PIN_LED_STATUS
    #define PIN_LED_STATUS        23
  #endif
  #ifndef PIN_I2C_SDA
    #define PIN_I2C_SDA           21
  #endif
  #ifndef PIN_I2C_SCL
    #define PIN_I2C_SCL           22
  #endif
  #ifndef PIN_ULN_IN1
    #define PIN_ULN_IN1           26
  #endif
  #ifndef PIN_ULN_IN2
    #define PIN_ULN_IN2           27
  #endif
  #ifndef PIN_ULN_IN3
    #define PIN_ULN_IN3           14
  #endif
  #ifndef PIN_ULN_IN4
    #define PIN_ULN_IN4           25
  #endif
  #ifndef PIN_DC_IN1
    #define PIN_DC_IN1            26
  #endif
  #ifndef PIN_DC_IN2
    #define PIN_DC_IN2            27
  #endif
  #ifndef PIN_DC_PWM
    #define PIN_DC_PWM            14
  #endif
  #ifndef PIN_DC_ENC_A
    #define PIN_DC_ENC_A          34
  #endif
  #ifndef PIN_DC_ENC_B
    #define PIN_DC_ENC_B          35
  #endif
  #ifndef MOTOR_TASK_CORE
    #define MOTOR_TASK_CORE       1
  #endif
#endif

// Forzar core 0 siempre en chips single-core (ESP32-C3 / unicore).
#if defined(CONFIG_FREERTOS_UNICORE) || defined(AUTOROLLER_BOARD_C3) || defined(AUTOROLLER_BOARD_XIAO_C3)
  #undef MOTOR_TASK_CORE
  #define MOTOR_TASK_CORE 0
#endif

// Pines RGB PWM opcionales (sobreescribir con -DPIN_LED_R/G/B=...).
#ifndef PIN_LED_R
  #define PIN_LED_R  PIN_LED_STATUS
#endif
#ifndef PIN_LED_G
  #define PIN_LED_G  -1
#endif
#ifndef PIN_LED_B
  #define PIN_LED_B  -1
#endif

// =============================================================================
//  Driver de motor (default: TMC2209)
// =============================================================================
#if !defined(MOTOR_DRIVER_TMC2209) && \
    !defined(MOTOR_DRIVER_TMC2208) && \
    !defined(MOTOR_DRIVER_A4988) && \
    !defined(MOTOR_DRIVER_DRV8825) && \
    !defined(MOTOR_DRIVER_ULN2003) && \
    !defined(MOTOR_DRIVER_DC_HBRIDGE)
  #define MOTOR_DRIVER_TMC2209 1
#endif

#if defined(MOTOR_DRIVER_TMC2209)
  #define HW_DRIVER_NAME "tmc2209"
  #define MOTOR_IS_STEPDIR 1
  #define HAS_STALLGUARD (PIN_DIAG >= 0)
#elif defined(MOTOR_DRIVER_TMC2208)
  #define HW_DRIVER_NAME "tmc2208"
  #define MOTOR_IS_STEPDIR 1
  #define HAS_STALLGUARD 0
#elif defined(MOTOR_DRIVER_A4988)
  #define HW_DRIVER_NAME "a4988"
  #define MOTOR_IS_STEPDIR 1
  #define HAS_STALLGUARD 0
#elif defined(MOTOR_DRIVER_DRV8825)
  #define HW_DRIVER_NAME "drv8825"
  #define MOTOR_IS_STEPDIR 1
  #define HAS_STALLGUARD 0
#elif defined(MOTOR_DRIVER_ULN2003)
  #define HW_DRIVER_NAME "uln2003"
  #define MOTOR_IS_STEPDIR 0
  #define HAS_STALLGUARD 0
#elif defined(MOTOR_DRIVER_DC_HBRIDGE)
  #define HW_DRIVER_NAME "dc-hbridge"
  #define MOTOR_IS_STEPDIR 0
  #define HAS_STALLGUARD 0
#endif

// =============================================================================
//  LED de estado (default: WS2812)
// =============================================================================
#if !defined(LED_TYPE_WS2812) && \
    !defined(LED_TYPE_SINGLE) && \
    !defined(LED_TYPE_RGB_PWM) && \
    !defined(LED_TYPE_NONE)
  #define LED_TYPE_WS2812 1
#endif

#if defined(LED_TYPE_WS2812)
  #define HW_LED_NAME "ws2812"
#elif defined(LED_TYPE_SINGLE)
  #define HW_LED_NAME "single"
#elif defined(LED_TYPE_RGB_PWM)
  #define HW_LED_NAME "rgb-pwm"
#else
  #define HW_LED_NAME "none"
#endif

// =============================================================================
//  Modo de botones (default: 2 botones UP + DOWN)
// =============================================================================
#if !defined(BUTTON_MODE_2) && \
    !defined(BUTTON_MODE_3) && \
    !defined(BUTTON_MODE_1) && \
    !defined(BUTTON_MODE_NONE)
  #define BUTTON_MODE_2 1
#endif

#if defined(BUTTON_MODE_3)
  #define HW_BUTTONS_NAME "3-button"
#elif defined(BUTTON_MODE_1)
  #define HW_BUTTONS_NAME "1-button"
#elif defined(BUTTON_MODE_NONE)
  #define HW_BUTTONS_NAME "none"
#else
  #define HW_BUTTONS_NAME "2-button"
#endif

// =============================================================================
//  Modo de finales de carrera / stall (default: ninguno para chain_puller)
// =============================================================================
#if !defined(ENDSTOP_NONE) && \
    !defined(ENDSTOP_SWITCH_NO) && \
    !defined(ENDSTOP_SWITCH_NC) && \
    !defined(ENDSTOP_STALLGUARD)
  #define ENDSTOP_NONE 1
#endif

#if defined(ENDSTOP_SWITCH_NO)
  #define HW_ENDSTOPS_NAME      "switch-no"
  #define ENDSTOP_ACTIVE_LOW    1
  #define DEFAULT_USE_ENDSTOPS  true
#elif defined(ENDSTOP_SWITCH_NC)
  #define HW_ENDSTOPS_NAME      "switch-nc"
  #define ENDSTOP_ACTIVE_LOW    0
  #define DEFAULT_USE_ENDSTOPS  true
#elif defined(ENDSTOP_STALLGUARD)
  #define HW_ENDSTOPS_NAME      "stallguard"
  #define ENDSTOP_ACTIVE_LOW    1
  #define DEFAULT_USE_ENDSTOPS  true
#else
  #define HW_ENDSTOPS_NAME      "none"
  #define ENDSTOP_ACTIVE_LOW    1
  #define DEFAULT_USE_ENDSTOPS  false
#endif

// Verificar conflicto de pines entre encoder DC y finales de carrera.
#if defined(MOTOR_DRIVER_DC_HBRIDGE) && defined(DC_USE_ENCODER) && DC_USE_ENCODER && \
    (defined(ENDSTOP_SWITCH_NO) || defined(ENDSTOP_SWITCH_NC))
  #if (PIN_DC_ENC_A >= 0 && (PIN_DC_ENC_A == PIN_ENDSTOP_TOP || PIN_DC_ENC_A == PIN_ENDSTOP_BOTTOM)) || \
      (PIN_DC_ENC_B >= 0 && (PIN_DC_ENC_B == PIN_ENDSTOP_TOP || PIN_DC_ENC_B == PIN_ENDSTOP_BOTTOM))
    #error "DC encoder pins (PIN_DC_ENC_A/B) conflict with endstop pins (PIN_ENDSTOP_TOP/BOTTOM); override pins via build_flags"
  #endif
#endif
