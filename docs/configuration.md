# Firmware y configuración (v1.2.0)

El firmware **AutoRoller v1.2.0** está escrito en C++17 para PlatformIO
(`framework = arduino`, `espressif32 @ ~6.9.0`, LittleFS, partición
`min_spiffs.csv`).

## Entornos PlatformIO disponibles (`firmware/platformio.ini`)

Todos los comandos `pio` se ejecutan desde la carpeta `firmware/`.

| Entorno | Placa | Driver de motor | Notas |
| --- | --- | --- | --- |
| `esp32dev` *(default)* | ESP32-WROOM-32 DevKit v1 | TMC2209 | Silencioso + StallGuard4 opcional |
| `esp32dev_a4988` | ESP32 DevKit v1 | A4988 | Microstepping 1/16 (`MS1/2/3 = H/H/H`) |
| `esp32dev_drv8825` | ESP32 DevKit v1 | DRV8825 | Fw configura 1/16 (`MS1/2/3 = L/L/H`) |
| `esp32dev_28byj48` | ESP32 DevKit v1 | ULN2003 | 28BYJ-48 (8 medios pasos, ~4076/vuelta) |
| `esp32dev_dc` | ESP32 DevKit v1 | DC H-Bridge | TB6612FNG / DRV8833 / L298N (`PWM 20 kHz`) |
| `esp32s3` | ESP32-S3 DevKitC-1 | TMC2209 | USB CDC nativo, LED integrado GPIO 48 |
| `esp32c3` | ESP32-C3 SuperMini / DevKitM-1 | TMC2209 | Unicore (`MOTOR_TASK_CORE=0`), USB CDC |
| `esp32c3_28byj48` | ESP32-C3 SuperMini / DevKitM-1 | ULN2003 | Combo compacto y económico |
| `d1_mini_esp32` | Wemos D1 Mini ESP32 | TMC2209 | Mismo mapa de pines seguros que DevKit |
| `xiao_c3` | Seeed XIAO ESP32-C3 | TMC2209 | Unicore (`MOTOR_TASK_CORE=0`), USB CDC |
| `native` | Host (PC/CI) | — | Tests unitarios (`validation.h` + scheduler DST) |

### Compilar, flashear y ejecutar tests

```bash
cd firmware

# Compilar y subir firmware + sistema de archivos web (LittleFS)
pio run -e esp32dev
pio run -e esp32dev -t upload
pio run -e esp32dev -t uploadfs
pio device monitor -b 115200

# Ejemplos con otros perfiles
pio run -e esp32c3_28byj48 -t upload
pio run -e esp32s3 -t upload
pio run -e esp32dev_dc -t upload

# Ejecutar tests unitarios en el host (no requiere ESP32 conectado)
pio test -e native
```

### Personalizar subsistemas mediante `build_flags`

Puedes combinar cualquier placa/driver con LED, botones, finales de carrera y
flags de seguridad en `platformio.ini` (ver [`hardware_profiles.h`](../firmware/src/hardware_profiles.h)):

- **Driver** (si sobrescribes manualmente): `-DMOTOR_DRIVER_TMC2209=1`, `TMC2208`, `A4988`, `DRV8825`, `ULN2003`, `DC_HBRIDGE` *(nota: `TMC2208` no soporta StallGuard).*
- **LED**: `-DLED_TYPE_WS2812=1` *(default)*, `-DLED_TYPE_SINGLE=1`, `-DLED_TYPE_RGB_PWM=1` (con `-DPIN_LED_R/G/B=...`), `-DLED_TYPE_NONE=1`.
- **Botones**: `-DBUTTON_MODE_2=1` *(default)*, `-DBUTTON_MODE_3=1`, `-DBUTTON_MODE_1=1`, `-DBUTTON_MODE_NONE=1`.
- **Finales de carrera**: `-DENDSTOP_NONE=1` *(default)*, `-DENDSTOP_SWITCH_NO=1`, `-DENDSTOP_SWITCH_NC=1`, `-DENDSTOP_STALLGUARD=1` *(solo TMC2209)*.
- **Encoder DC**: `-DDC_USE_ENCODER=1`.
- **Flags de seguridad**:
  - `-DAUTOROLLER_AP_PASSWORD=\"MiPassWPA2\"` — contraseña WPA2 fija (>= 8 chars) para el portal AP.
  - `-DAUTOROLLER_AP_AUTO_PASSWORD=1` — genera automáticamente una contraseña única `AR-<8hexMAC>` (visible por monitor serie).
  - `-DAUTOROLLER_ENABLE_LEGACY_GET=1` — reactiva los atajos `GET /up`, `/down`, `/stop` (desactivados por defecto para evitar CSRF vía `<img>`).
  - `-DAUTOROLLER_DEV_OTA=1` — activa `ArduinoOTA` en desarrollo incluso sin `api_token`.

## Primer arranque (resumen)

1. Conecta a la red WiFi `autoroller-xxxx` (minúsculas, 4 hex MAC; abierta por
   defecto salvo que hayas definido `AUTOROLLER_AP_PASSWORD` o
   `AUTOROLLER_AP_AUTO_PASSWORD`).
   Alternativamente usa BLE (`AutoRoller-xxxx`) desde `companion/index.html` o
   la app móvil.
2. Si no salta el portal cautivo automáticamente, visita `http://192.168.4.1`.
3. Configura SSID (2.4 GHz), contraseña, `hostname` (ej. `autoroller-salon`), y
   opcionalmente MQTT, `api_token`, `ble_passkey` y zona horaria POSIX.
4. Tras guardar, el nodo se conecta a tu WiFi y anuncia `mDNS` en
   `http://<hostname>.local`.

## Variables configurables en runtime

Casi todos los ajustes se modifican en caliente vía web, BLE o `POST /api/config`
(algunos cambios como `hostname`, `ble_passkey` o activar/desactivar `api_token`
devuelven `reboot_required: true`):

- WiFi (`wifi_ssid`, `wifi_password`, `clear_wifi_password`), `hostname`.
- MQTT (`mqtt_enabled`, `mqtt_tls`, `mqtt_host`, `mqtt_port`, `mqtt_user`, `mqtt_password`, `clear_mqtt_password`, `mqtt_base_topic`).
- Motor (`invert_direction`, `hold_torque`, `max_speed_hz`, `accel_hz_per_s`, `use_endstops`, `mechanism_type`, `limit_open`, `limit_close`).
- LED (`led_brightness`: `0..255`, **`0` = modo noche apagado**).
- BLE (`ble_enabled`, `ble_policy`: `0..3`, `ble_passkey`: `0` o `100000..999999`, `clear_ble_passkey`).
- Seguridad HTTP (`api_token`, `clear_api_token`).
- Hora / NTP (`ntp_enabled`, `ntp_server`, `timezone`, y fijado manual por `POST /api/time`).
- Horarios (`schedules`, hasta 8) y favoritas (`favorites`, hasta 6).

Solo requiere recompilar y reflashear: cambio de placa/driver, tipo de LED,
modo de botones, tipo de endstop, pines personalizados o flags de compilación.

## Gestos de botones físicos (`buttons.cpp`)

Todos los botones se evalúan **al soltar** (antirrebote `30 ms`; los pulsados
durante el arranque se ignoran):

| Modo | Toque corto (al soltar) | Pulsación larga (`≥ 800 ms`) |
| --- | --- | --- |
| `BUTTON_MODE_2` *(default)* | Si está en movimiento → **Stop**. En reposo → `UP` sube (`0%`), `DOWN` baja (`100%`) | **`UP`**: reactiva BLE (ventana de gracia de `5 min` si `until_wifi`)<br>**`UP + DOWN` simultáneos**: abre portal cautivo WiFi (**NO borra NVS**) |
| `BUTTON_MODE_3` | Igual que arriba + botón **`STOP`** dedicado | Igual que arriba |
| `BUTTON_MODE_1` | Si está en movimiento → **Stop**. En reposo → alterna subir / bajar | **`UP`**: reactiva BLE |
| `BUTTON_MODE_NONE` | — | — |

> **Comportamiento del portal forzado (`UP + DOWN`)**: fuerza la desconexión
> temporal de la radio WiFi y abre el AP cautivo sin borrar las credenciales
> guardadas en NVS. Si tras `120 s` ningún cliente se conecta al AP y existe un
> SSID guardado en NVS, el nodo vuelve a intentar conectarse a tu router
> automáticamente. Para borrar WiFi de NVS usa `POST /api/forget-wifi`.

## Reset y recuperación

| Escenario | Acción |
| --- | --- |
| Volver temporalmente al portal WiFi | Mantén **`UP + DOWN` ≥ 800 ms** (no borra NVS) |
| Borrar credenciales WiFi y abrir portal | Botón **"Olvidar WiFi"** o `POST /api/forget-wifi` |
| Borrar **TODO** (config, posición, horarios, favoritas y bonds BLE) | Botón **"Reset de fábrica"**, `POST /api/factory-reset` o BLE `{"op":"factory_reset"}` |
| Recuperación total si no hay acceso (token olvidado, etc.) | `pio run -e <entorno> -t erase` seguido de `upload` y `uploadfs` *(no existe comando serie `prefs.clear()`)* |
| Cortina desincronizada | Pulsa **■ Parar**, lleva arriba → **"Marcar arriba 0%"**, baja → **"Marcar abajo 100%"** |

## Estructura del firmware

```
firmware/
├── platformio.ini            ← 10 entornos placa/driver + env:native
├── data/                     ← LittleFS (UI web embebida XSS-safe + auth + WS backoff)
│   ├── index.html
│   ├── style.css
│   └── script.js
├── test/                     ← Tests unitarios host (C++17)
│   ├── test_native.cpp       ← validation.h + deduplicación DST del scheduler
│   └── test_custom_runner.py
└── src/
    ├── main.cpp              ← arranque, tareas FreeRTOS y Task Watchdog (30 s)
    ├── config.h              ← constantes y defaults globales
    ├── hardware_profiles.h   ← perfiles de placas, drivers, LED, botones y endstops
    ├── settings_lock.{h,cpp} ← mutex recursivo FreeRTOS para Settings en RAM
    ├── validation.h          ← validadores puros C++ + constantTimeEquals + DST mark
    ├── storage.{h,cpp}       ← NVS (Preferences) con cabecera magic/versión en blobs
    ├── motor_driver.{h,cpp}  ← IMotorDriver: StepDir (FastAccelStepper), ULN2003, DC H-Bridge
    ├── motor_controller.{h,cpp} ← cola FreeRTOS, límites, endstops/StallGuard, calibración
    ├── wifi_manager.{h,cpp}  ← STA, portal cautivo (reintento 120 s), mDNS, AP password
    ├── web_server.{h,cpp}    ← AsyncWebServer, WS auth, rate-limit, HTTP OTA y ArduinoOTA
    ├── mqtt_client.{h,cpp}   ← PubSubClient, TLS opcional, backoff, HA Auto-Discovery
    ├── ble_provisioning.{h,cpp} ← NimBLE GATT, passkey cifrado, chunks '\n', bonds
    ├── time_sync.{h,cpp}     ← NTP (3 servidores), TZ POSIX y ajuste manual /api/time
    ├── scheduler.{h,cpp}     ← 8 reglas semanales con deduplicación segura ante DST
    ├── status_led.{h,cpp}    ← IStatusLed: WS2812, single PWM, RGB PWM, none
    └── buttons.{h,cpp}       ← antirrebote 30 ms, gestos en liberación, LED de estado
```

## Seguridad y buenas prácticas

1. **Token HTTP (`api_token`)**: configúralo siempre en redes compartidas o no
   confiables. Protege **todos** los endpoints REST excepto `GET /api/status` y
   estáticos, usa comparación en tiempo constante (`constantTimeEquals`) e
   incorpora bloqueo por IP ante fuerza bruta (`10` fallos / `60 s` → `429`
   durante `30 s`). También protege `POST /api/ota` y habilita `ArduinoOTA`
   con contraseña.
2. **Passkey BLE (`ble_passkey`)**: fija un PIN de 6 dígitos (`100000..999999`).
   Cuando está activo, NimBLE exige enlace cifrado y autenticado
   (`WRITE_ENC | WRITE_AUTHEN`, `READ_ENC | READ_AUTHEN`) y los cambios
   requieren reinicio. En entornos fijos puedes usar `ble_policy = 1`
   (`until_wifi`) o `3` (`off`).
3. **MQTT con TLS (`mqtt_tls`)**: usa TLS en puerto `8883` y un usuario/ACL por
   nodo en Mosquitto. *Nota*: por defecto el firmware llama a `setInsecure()`
   para aceptar certificados autofirmados domésticos; en producción con CA
   propia, reemplaza por `s_wifiSecure.setCACert(ROOT_CA_PEM)` en
   `firmware/src/mqtt_client.cpp`.
4. **AP cautivo con contraseña**: si compilas para instalaciones expuestas,
   define `AUTOROLLER_AP_AUTO_PASSWORD=1` o `AUTOROLLER_AP_PASSWORD`.
5. **Legacy GET desactivado**: `GET /up`, `/down`, `/stop` no se compilan salvo
   que definas `AUTOROLLER_ENABLE_LEGACY_GET=1`.
6. **Mutex + Watchdog**: `SettingsLock` evita carreras entre `networkTask`
   (Core 0) y `motor::task` (Core 1 en dual-core, Core 0 en C3 unicore); el
   Task Watchdog de `30 s` vigila ambas tareas y `loop()`.

## Decisiones de diseño

- **Abstracción `IMotorDriver` / `IStatusLed`**: un único código base soporta
  STEP/DIR (con FastAccelStepper/RMT), 28BYJ-48/ULN2003 y puente H DC.
- **Cola FreeRTOS para el motor**: ningún handler HTTP/BLE/MQTT manipula el
  driver directamente; todo pasa por `motor::task`.
- **Blobs NVS versionados**: los arrays de horarios y favoritas llevan cabecera
  `magic + version + payload_size` para evitar corrupción tras cambios de struct.
- **Guardado NVS cuidadoso con la Flash**: la posición se guarda al detenerse y
  como máximo cada `15 s` durante el movimiento.
- **Scheduler seguro ante DST**: deduplica por tupla de calendario local
  `(tm_year, tm_yday, tm_hour, tm_min)` para que no se salte ni duplique en el
  cambio de hora.
