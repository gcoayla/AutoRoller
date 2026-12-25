# API REST, WebSocket, MQTT y BLE (v1.2.0)

Cada nodo AutoRoller expone cuatro interfaces sobre el mismo modelo de estado:

1. **HTTP REST** (síncrono, puerto `80`).
2. **WebSocket** (`/ws`, eventos push en tiempo real).
3. **MQTT** (asíncrono, TLS opcional, **Home Assistant Auto-Discovery**).
4. **BLE GATT** (provisión y control sin WiFi — ver [`docs/ble-provisioning.md`](ble-provisioning.md)).

## Modelo de estado

### `GET /api/status` y WebSocket `/ws`

Devuelve el estado completo del nodo (incluyendo perfil de hardware y reloj):

```json
{
  "device":      "autoroller-salon",
  "fw":          "1.2.0",
  "state":       "idle",
  "position":    12450,
  "max":         20000,
  "percent":     62,
  "calibrated":    true,
  "auth_required": false,
  "wifi_ssid":     "MiWifi",
  "wifi_ip":       "192.168.1.42",
  "wifi_rssi":     -58,
  "mqtt_on":       true,
  "mqtt_conn":     true,
  "ble_on":        true,
  "ble_conn":      false,
  "hw_board":      "esp32-devkit",
  "hw_driver":     "tmc2209",
  "hw_led":        "ws2812",
  "hw_buttons":    "2-button",
  "hw_endstops":   "none",
  "time":          "2026-12-25 18:30:00",
  "uptime_s":      4321
}
```

### Payload compacto MQTT (`<base>/<hostname>/state`)

Por eficiencia, el mensaje publicado en MQTT (retain) incluye únicamente los 5
campos esenciales:

```json
{
  "state":      "idle",
  "position":   12450,
  "max":        20000,
  "percent":    62,
  "calibrated": true
}
```

### Valores de `state`

| Valor | Significado |
| --- | --- |
| `idle` | Reposo, motor parado |
| `moving_up` | Subiendo (hacia `0 %` abierta) |
| `moving_down` | Bajando (hacia `100 %` cerrada) |
| `homing` | Buscando referencia inicial |
| `calibrating` | Rutina de auto-calibración en curso |
| `fault` | Error (driver, timeout de calibración de `90 s`, etc.) |

---

## Autenticación, cabeceras y rate-limiting

Cuando `api_token` está **vacío**, el acceso REST/WS es abierto (compatibilidad
LAN). Cuando configuras un `api_token` (desde la web, BLE o `POST /api/config`):

- **Endpoints públicos** (no requieren token): `GET /api/status` y archivos
  estáticos (`/`, `/script.js`, `/style.css`).
- **Endpoints protegidos** (EXIGEN token): **todos los demás**, incluidos
  `GET /api/config`, `GET /api/scan`, `GET /api/schedules`, `GET /api/favorites`,
  `POST /api/favorites/go`, `POST /api/time`, `POST /api/ota`, `POST /api/set-max-here`,
  control de motor, reinicio y reset.
- Formas aceptadas para enviar el token en HTTP:
  1. `Authorization: Bearer <token>`
  2. `X-AutoRoller-Token: <token>` *(recomendado en CLI/scripts/Node-RED)*
  3. `?token=<token>` *(último recurso; evita registrarlo en proxies/logs)*
- Comparación en tiempo constante (`validation::constantTimeEquals`).
- **Rate-limiting por IP**: tras **10 fallos en 60 s**, el nodo bloquea esa IP
  durante **30 s** devolviendo `429 Too Many Requests` con header `Retry-After`.
- **Cabeceras de seguridad** en todas las respuestas: `X-Content-Type-Options: nosniff`,
  `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer` (y `Cache-Control: no-store`
  en JSON).

---

## REST

Base: `http://<hostname>.local/` o `http://<ip>/`.

| Método | Ruta | Auth | Acción / Detalles |
| --- | --- | --- | --- |
| `GET` | `/api/status` | No | JSON completo de estado (`hw_*`, `wifi_rssi`, `ble_*`, `time`, `uptime_s`) |
| `GET` | `/api/config` | **Sí** | Devuelve config **sin secretos**: usa `wifi_password_set`, `mqtt_password_set`, `ble_passkey_set`, `api_token_set` (NUNCA devuelve contraseñas, token ni `ble_passkey`) |
| `POST` | `/api/config` | **Sí** | Actualiza config JSON (admite `clear_wifi_password`, `clear_mqtt_password`, `clear_ble_passkey`, `clear_api_token`); devuelve `{"ok":true,"reboot_required":<bool>}` |
| `GET` | `/api/scan` | **Sí** | Escaneo WiFi asíncrono: devuelve `202 {"running":true}` mientras escanea y luego `200 {"networks":[...]}` (hasta 16 redes) |
| `GET` | `/api/schedules` | **Sí** | Lista las 8 entradas del programador + `time` local actual |
| `POST` | `/api/schedules` | **Sí** | Crea/edita entrada (`i`, `enabled`, `hour`, `minute`, `days_mask`, `target_pct`) |
| `DELETE` | `/api/schedules?i=N` | **Sí** | Borra la entrada `N` (`0..7`) |
| `GET` | `/api/favorites` | **Sí** | Lista las 6 posiciones favoritas (`i`, `enabled`, `target_pct`, `name`) |
| `POST` | `/api/favorites` | **Sí** | Edita una favorita (`name` truncado en borde UTF-8 a `15` bytes) |
| `DELETE` | `/api/favorites?i=N` | **Sí** | Borra/resetea la favorita `N` (`0..5`) |
| `POST` | `/api/favorites/go` | **Sí** | Mueve a la favorita `N` vía query `?i=N` **o** JSON `{"i":N}` (falla con `400` si está deshabilitada) |
| `POST` | `/api/time` | **Sí** | Fija hora manual con JSON `{"epoch": <unix_s>}` (`>= 1700000000`); útil sin Internet |
| `POST` | `/api/ble` | **Sí** | Enciende/apaga radio BLE: `{"action":"on" \| "off"}` |
| `POST` | `/api/open` | **Sí** | Sube a `0 %` (clampeado a `limit_open`) |
| `POST` | `/api/close` | **Sí** | Baja a `100 %` (clampeado a `limit_close`) |
| `POST` | `/api/stop` | **Sí** | Detiene el motor (y aborta calibración en curso) |
| `POST` | `/api/set?value=N` | **Sí** | Mueve al entero estricto `N` (`0..100`, clampeado a límites) |
| `POST` | `/api/calibrate` | **Sí** | Lanza auto-calibración (requiere endstops o TMC2209 StallGuard4) |
| `POST` | `/api/set-here?value=N` | **Sí** | Fija la posición actual como `N` pasos (default `0` → **"Marcar arriba 0%"**) |
| `POST` | `/api/set-max-here` | **Sí** | Fija la posición actual como `max` (`100 %`) y marca `calibrated: true` (requiere `≥ 100` pasos; si no, `400`) |
| `POST` | `/api/forget-wifi` | **Sí** | Borra `wifi_ssid`/`wifi_password` en NVS y abre portal cautivo |
| `POST` | `/api/factory-reset` | **Sí** | Borra NVS completa y reinicia |
| `POST` | `/api/reboot` | **Sí** | Reinicia el nodo |
| `POST` | `/api/ota` | **Sí** | Subida `.bin` (multipart). Verifica token antes de tocar `Update`; `409` si hay otra OTA en curso; `400` si vacío |

### Atajos legacy (`GET /up`, `/down`, `/stop`)

**Desactivados por defecto en v1.2.0** para evitar ataques CSRF mediante tags
`<img>`. Solo existen si compilas con `-DAUTOROLLER_ENABLE_LEGACY_GET=1`, y aun
entonces respetan `AUTH_GUARD` (requieren token si está configurado).

### Campos de `POST /api/config`

- Identidad / red: `hostname` (`[a-zA-Z0-9-]`, 1–32 chars, sin `-` al inicio/fin), `wifi_ssid`, `wifi_password`, `clear_wifi_password`.
- MQTT: `mqtt_enabled`, `mqtt_tls`, `mqtt_host`, `mqtt_port` (`1..65535`), `mqtt_user`, `mqtt_password`, `clear_mqtt_password`, `mqtt_base_topic` (1–64 chars, sin espacios, `+`, `#`, ni `/` inicial/final).
- Motor y UX: `invert_direction`, `hold_torque`, `max_speed_hz` (`100..50000`), `accel_hz_per_s` (`100..100000`), `use_endstops`, `mechanism_type` (`0` = chain_puller, `1` = in_tube), `limit_open` (`0..99`), `limit_close` (`1..100`, exige `limit_open < limit_close`), `led_brightness` (`0..255`, `0` = noche).
- BLE y auth: `ble_enabled`, `ble_policy` (`0..3`), `ble_passkey` (`0` o `100000..999999`), `clear_ble_passkey`, `api_token`, `clear_api_token`.
- Hora: `ntp_enabled`, `ntp_server`, `timezone` (POSIX TZ).

### Ejemplos `curl`

```bash
# Estado público
curl http://autoroller-salon.local/api/status

# Configurar token y usarlo en adelante
curl -X POST http://autoroller-salon.local/api/config \
     -H 'Content-Type: application/json' \
     -d '{"api_token":"miSecretoLargo123"}'

# Mover al 40 % con token
curl -X POST -H 'X-AutoRoller-Token: miSecretoLargo123' \
     'http://autoroller-salon.local/api/set?value=40'

# Calibración manual: marcar 0 arriba y 100 abajo
curl -X POST -H 'X-AutoRoller-Token: miSecretoLargo123' 'http://autoroller-salon.local/api/set-here?value=0'
curl -X POST -H 'X-AutoRoller-Token: miSecretoLargo123' http://autoroller-salon.local/api/set-max-here

# Ir a favorita #0 (query o JSON)
curl -X POST -H 'X-AutoRoller-Token: miSecretoLargo123' \
     -H 'Content-Type: application/json' -d '{"i":0}' \
     http://autoroller-salon.local/api/favorites/go

# Fijar hora manual (sin acceso a NTP)
curl -X POST -H 'X-AutoRoller-Token: miSecretoLargo123' \
     -H 'Content-Type: application/json' -d "{\"epoch\":$(date +%s)}" \
     http://autoroller-salon.local/api/time
```

---

## WebSocket (`/ws`)

Endpoint: `ws://<host>/ws` (máximo 8 slots simultáneos; `1013 busy` si se llena).

- **Sin `api_token`**: al conectar recibe inmediatamente el JSON de estado.
- **Con `api_token`**, se admiten **3 formas de autenticación**:
  1. Header HTTP en el handshake (`Authorization: Bearer <token>` o `X-AutoRoller-Token: <token>`).
  2. Query string `ws://<host>/ws?token=<token>` (útil en React Native Android).
  3. **Primer mensaje JSON de texto** dentro de los primeros **5 s** (usado por la UI web embebida):
     ```json
     {"auth": "<token>"}
     ```
     Si falla o expira el plazo de 5 s, el servidor cierra el socket con código `1008` (*Policy Violation*).
- Envía actualizaciones cuando cambian `position`, `max`, `state`, `calibrated` o `ble_conn` (throttled a `200 ms`, ~5 msg/s máx.).

---

## MQTT

Suponiendo `mqtt_base_topic = "autoroller"` y `hostname = "autoroller-salon"`:

| Topic | Dirección | Payload / Notas |
| --- | --- | --- |
| `autoroller/autoroller-salon/state` | publish (retain) | JSON compacto (`state`, `position`, `max`, `percent`, `calibrated`). Máx `4 Hz` moviéndose + heartbeat cada `60 s` |
| `autoroller/autoroller-salon/availability` | publish (retain) | `online` / `offline` (LWT) |
| `homeassistant/cover/autoroller-salon/config` | publish (retain) | **Auto-Discovery nativo de Home Assistant** |
| `autoroller/autoroller-salon/cmd/set` | subscribe | Entero estricto `0..100` (rechaza cadenas/basura) |
| `autoroller/autoroller-salon/cmd/open` | subscribe | Cualquier payload → `0 %` |
| `autoroller/autoroller-salon/cmd/close` | subscribe | Cualquier payload → `100 %` |
| `autoroller/autoroller-salon/cmd/stop` | subscribe | Cualquier payload → detener |
| `autoroller/autoroller-salon/cmd/calibrate` | subscribe | Cualquier payload → calibrar |
| `autoroller/autoroller-salon/cmd/command` | subscribe | `OPEN` \| `CLOSE` \| `STOP` \| `CALIBRATE` (insensible a mayúsculas) |
| `autoroller/autoroller-salon/cmd/favorite` | subscribe | Entero estricto `0..5` (ejecuta la favorita si está habilitada) |

Reconexión con backoff exponencial (`5 s → 10 s → 30 s → 60 s`) y buffer de
`1024` bytes.

### Home Assistant — MQTT Cover Auto-Discovery (nativo en v1.2.0)

Al conectar al broker MQTT, el nodo publica automáticamente su tarjeta en
`homeassistant/cover/<hostname>/config` con:

- `device_class: "shade"` y `unique_id: "<hostname>-<mac6>"`.
- `command_topic: "<base>/<hostname>/cmd/command"` (`OPEN` / `CLOSE` / `STOP`).
- `set_position_topic: "<base>/<hostname>/cmd/set"`.
- **Inversión correcta `0/100`** entre AutoRoller (`0` = abierta, `100` = cerrada)
  y Home Assistant (`100` = abierta, `0` = cerrada):
  - `position_template`: `"{{ 100 - (value_json.percent | int) }}"`
  - `set_position_template`: `"{{ 100 - (position | int) }}"`
  - `position_open: 100`, `position_closed: 0`.
- Metadatos `device`: `manufacturer: "AutoRoller"`, `model: HW_BOARD_NAME`,
  `sw_version: "1.2.0"`.

Si prefieres declararlo manualmente en YAML, usa el ejemplo actualizado en
[`examples/home-assistant.yaml`](../examples/home-assistant.yaml).

### Seguridad MQTT (TLS + ACLs)

Activa `mqtt_tls: true` (puerto `8883`) y define ACLs por usuario en Mosquitto:

```text
user autoroller-salon
topic read  autoroller/autoroller-salon/cmd/#
topic write autoroller/autoroller-salon/state
topic write autoroller/autoroller-salon/availability
topic write homeassistant/cover/autoroller-salon/config
```

*(Nota: el firmware usa `setInsecure()` por defecto con `mqtt_tls: true` para
aceptar certificados autofirmados locales; para verificación estricta de CA en
producción, añade `s_wifiSecure.setCACert(ROOT_CA_PEM)` en
`firmware/src/mqtt_client.cpp`.)*

### Ejemplos `mosquitto_pub`

```bash
mosquitto_pub -h 192.168.1.10 -t autoroller/autoroller-salon/cmd/set -m 50
mosquitto_pub -h 192.168.1.10 -t autoroller/autoroller-salon/cmd/command -m OPEN
mosquitto_pub -h 192.168.1.10 -t autoroller/autoroller-salon/cmd/favorite -m 0
mosquitto_sub -h 192.168.1.10 -t 'autoroller/+/state'
```

---

## OTA

- **HTTP (recomendado)**: `POST /api/ota` con archivo `.bin` (multipart) y
  header `X-AutoRoller-Token` si `api_token` está activo. También disponible
  desde la UI web o `scripts/control.py <host> ota firmware.bin`.
- **ArduinoOTA (puerto `3232`)**: **deshabilitado por defecto** si `api_token`
  está vacío (salvo que compiles con `-DAUTOROLLER_DEV_OTA=1`). Cuando
  `api_token` está configurado, se habilita protegido con ese mismo token como
  contraseña (con anuncio mDNS de ArduinoOTA desactivado):
  ```ini
  upload_protocol = espota
  upload_port     = autoroller-salon.local
  upload_flags    = --auth=miSecretoLargo123
  ```
