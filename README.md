# AutoRoller (v1.2.0)

Sistema casero y abierto de motorización inalámbrica para estores con **cadena de
bolitas**, basado en **ESP32** (y variantes S3 / C3 / D1 Mini / XIAO). El módulo
cuelga al lado de la cortina mediante un soporte rápido de doble cola de milano;
una rueda dentada engrana la cadena y al girar el motor sube o baja el estor como
si tirases tú. **No hay que desmontar nada.**

Cada nodo se conecta por WiFi, expone una API REST, WebSocket y MQTT (con
**auto-discovery nativo para Home Assistant**), sirve una interfaz web embebida,
y se puede controlar desde el navegador, la app móvil propia (React Native /
Expo), la companion app Web Bluetooth, o scripts Python.

El objetivo es disponer de un dispositivo:

- **No invasivo**: se cuelga con cinta 3M VHB, tornillos o sargento C-clamp sin
  taladros (todos comparten el mismo anclaje rápido de doble cola de milano).
- **Universal**: válido para estores con cadena **ANSI #6** (3.0–3.2 mm / 4 mm),
  **ANSI #10** (4.5 mm / 6.0–6.1 mm) o **EU 6 mm / #13** (6.0 mm / 9.0 mm).
- **Modular y económico**: ~12–16 € (28BYJ-48 + ULN2003) o ~25–35 € (NEMA 17 +
  TMC2209 silencioso).
- **Imprimible sin soportes**: 6 archivos OpenSCAD paramétricos (+ librería común) y **33 `.stl`**
  auditados con `trimesh` (tapa plana + guía circular 360° en dos piezas, carcasa nativa ESP32-S3) listos para FDM en PETG.
- **Autónomo**: se configura por **BLE GATT** o portal cautivo WiFi y guarda
  posición/calibración en NVS incluso tras un corte de luz.
- **Abierto y seguro**: HTTP (token opcional con rate-limiting), MQTT (TLS
  opcional), BLE (passkey de 6 dígitos opcional), sin nube.
- **Programable**: sincronización **NTP** con ajuste DST automático y
  programador horario interno (8 reglas semanales + 6 favoritas por nodo).

## Matriz de hardware soportada

AutoRoller v1.2.0 abstrae placas, drivers, LEDs, botones y finales de carrera en
[`firmware/src/hardware_profiles.h`](firmware/src/hardware_profiles.h):

| Subsistema         | Opción recomendada                         | Alternativas soportadas                                                   |
| ------------------ | ------------------------------------------ | ------------------------------------------------------------------------- |
| **MCU / Placa**    | ESP32-WROOM-32 DevKit v1 (30/38 pines)     | ESP32-S3 DevKitC-1, ESP32-C3 SuperMini/DevKitM-1, Wemos D1 Mini ESP32, Seeed XIAO ESP32-C3 |
| **Motor**          | NEMA 17 corto (34 mm para >10 N / blackout)| NEMA 17 23/40 mm, 28BYJ-48 (5 V / 12 V), motor DC con reductora (JGA25-370 / JGY370 6 mm D-shaft) |
| **Driver**         | **TMC2209** (StealthChop + StallGuard4)    | TMC2208 (silencioso, **sin** StallGuard), A4988, DRV8825, ULN2003, TB6612FNG / DRV8833 / L298N |
| **LED de estado**  | WS2812B / NeoPixel (+ 330 Ω en serie)      | LED único PWM (`single`), RGB PWM 3 pines (`rgb-pwm`), sin LED (`none`)   |
| **Botones**        | 2 botones UP/DOWN (`2-button`)             | 3 botones (+ STOP), 1 botón (ciclo), sin botones (`none`)                 |
| **Endstops**       | Calibración manual (`none`, por defecto)   | Interruptores mecánicos / Hall NO o NC, o TMC2209 StallGuard4 (`DIAG`)    |
| **Alimentación**   | 12 V / 1–2 A + buck Mini-360 / MP1584EN    | 5 V / 2 A **solo** para 28BYJ-48 + ULN2003                                |

## Estructura del repositorio

| Carpeta          | Contenido                                                                    |
| ---------------- | ---------------------------------------------------------------------------- |
| `docs/`          | Documentación completa: hardware, impresión 3D, montaje, API, BLE, voz       |
| `firmware/`      | Proyecto PlatformIO v1.2.0 (10 entornos de placa/driver + tests `native`)    |
| `firmware/data/` | Interfaz web embebida servida desde LittleFS (auth, favoritas, horarios, OTA)|
| `3d-models/`     | 6 `.scad` paramétricos, librería común, 33 `.stl`, `build_stls.sh`, `verify_stls.py` |
| `mobile/`        | App móvil React Native (Expo 52 + NativeWind v4 + Zustand + SecureStore)     |
| `companion/`     | App standalone Web Bluetooth para configuración y control inicial            |
| `scripts/`       | Utilidades Python (`discover.py`, `control.py`, `provision.py`, `ble_provision.py`) |
| `examples/`      | Integración con Home Assistant (MQTT), Node-RED y puente de voz              |

## Documentación

1. [Selección de hardware](docs/hardware.md) — matriz multi-hardware, pinouts, torque y BOM realista.
2. [Piezas a imprimir en 3D](docs/3d-printing.md) — suite paramétrica, los 33 STLs y tornillería.
3. [Cableado y montaje](docs/installation.md) — esquemas seguros (fusible, Vref, VIO 3.3 V), montaje y calibración.
4. [Firmware y configuración](docs/configuration.md) — entornos PlatformIO, arquitectura v1.2.0, botones y seguridad.
5. [Provisionamiento por BLE](docs/ble-provisioning.md) — servicio GATT, cifrado con passkey y catálogo de `op`.
6. [API REST, WebSocket y MQTT](docs/api.md) — referencia exacta de endpoints, auth y HA Auto-Discovery.
7. [Asistente de voz](docs/voice-assistant.md) — arquitectura local-first y requisitos del satélite ESP32-S3.
8. [Solución de problemas](docs/troubleshooting.md) — fallos mecánicos, eléctricos y de red.
9. [Mockups de la app móvil](docs/mockups/README.md) — vista previa visual en SVG.

## Resumen del flujo

```
                    ┌──────────────────────────────┐
                    │   ESP32 / S3 / C3 / D1 / XIAO│
                    │        AutoRoller v1.2.0     │
  WiFi ───HTTP/WS─▶ │  AsyncWebServer + WS (auth)  │ ──STEP/DIR──▶ TMC2209 ──▶ NEMA 17
                    │  Portal cautivo + mDNS       │   (o ULN2003 / TB6612FNG)    │ eje 5/6 mm
       ───MQTT────▶ │  PubSubClient (TLS, LWT, HA) │                          ┌───▼───┐
                    │                              │                          │ rueda │
  BLE  ───GATT────▶ │  NimBLE (passkey, chunks \n) │ ◀─Botones───             │dentada│
                    │                              │   (1/2/3/none)           └───┬───┘
                    │  NTP (DST) + 8 horarios      │                              │
                    │  Endstops / StallGuard4 opc. │ ◀── tope cadena (opc.) ──────┘
                    └──────────────────────────────┘                       cadena de bolitas
                                                                              del estor
```

Tres formas de hablar con el nodo:

1. **HTTP / WebSocket** desde su panel web embebido, la app móvil o cualquier cliente REST.
2. **MQTT** con auto-discovery de Home Assistant, Node-RED o tu asistente de voz.
3. **BLE GATT** para configuración inicial y control de respaldo sin WiFi.

## Roadmap

- [x] Firmware ESP32 v1.2.0 con servidor web, REST, WebSocket autenticado, MQTT TLS, HA Auto-Discovery y OTA.
- [x] Soporte multi-placa (DevKit, S3, C3, D1 Mini, XIAO C3) y multi-driver (TMC2209, TMC2208, A4988, DRV8825, ULN2003, DC H-Bridge).
- [x] Suite paramétrica OpenSCAD con 33 STLs auditados (tapa + guía 360° en dos piezas, ESP32-S3) y doble cola de milano.
- [x] Interfaz web embebida (calibración manual 0/100 %, favoritas, horarios, brillo LED, seguridad).
- [x] Provisionamiento por **BLE GATT** + companion app Web Bluetooth.
- [x] Sincronización **NTP** (TZ POSIX / DST) y programador horario interno (8 reglas semanales).
- [x] **App móvil** React Native (Expo 52) con multi-dispositivo, habitaciones, escenas y `expo-secure-store`.
- [x] Tests unitarios nativos (`pio test -e native`) y validación de scripts/ejemplos.
- [ ] Satélite de voz casero dedicado (ESP32-S3 + INMP441 + wake word + Whisper + Piper → MQTT).
- [ ] Sensor de luz / temperatura I²C para automatizaciones por contexto.

## Licencia

MIT. Úsalo, modifícalo y comparte mejoras.
