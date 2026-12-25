# Provisionamiento por Bluetooth Low Energy (BLE)

Cada nodo AutoRoller arranca con un **servicio BLE GATT** (NimBLE) para
configuración inicial, mantenimiento y control de respaldo sin depender del
WiFi:

- Configurar **WiFi sin pasar por el portal cautivo** (escaneo de redes en vivo).
- **Cambiar credenciales, MQTT TLS, NTP, límites, `api_token` y `ble_passkey`**.
- **Controlar y calibrar la cortina** aunque se haya caído el router.
- **Provisionar varios nodos en serie** con `scripts/ble_provision.py` (`bleak`)
  o `companion/index.html` (Web Bluetooth).

## Servicio y características GATT

El nodo se anuncia con el nombre **`AutoRoller-xxxx`** (4 dígitos hex en
minúsculas y con ceros a la izquierda, tomados de los 16 bits inferiores de la
MAC eFuse) y el servicio UUID:

```
5a6f7e10-1a0e-4b0f-bd54-aaaa00000001
```

| Característica | UUID | Propiedades (sin PIN) | Propiedades (con `ble_passkey`) | Uso |
| --- | --- | --- | --- | --- |
| `REQUEST` | `5a6f7e10-1a0e-4b0f-bd54-aaaa00000002` | `WRITE`, `WRITE_NR` | `+ WRITE_ENC \| WRITE_AUTHEN` | Cliente → nodo. JSON UTF-8 terminado en `\n` |
| `RESPONSE` | `5a6f7e10-1a0e-4b0f-bd54-aaaa00000003` | `READ`, `NOTIFY` | `+ READ_ENC \| READ_AUTHEN` | Nodo → cliente. JSON en chunks terminado en `\n` |
| `STATUS` | `5a6f7e10-1a0e-4b0f-bd54-aaaa00000004` | `READ`, `NOTIFY` | `+ READ_ENC \| READ_AUTHEN` | Estado JSON (lectura o notificación cada `≥ 500 ms` si cambia) |

## Protocolo delimitado por `\n` y MTU

- El firmware solicita un **MTU de 517 bytes** al iniciar NimBLE.
- **En ambos sentidos** (cliente → nodo en `REQUEST` y nodo → cliente en
  `RESPONSE`), los mensajes JSON UTF-8 se fragmentan en bloques de `MTU - 3`
  bytes (mínimo `20` bytes) y terminan en `\n`.
- El receptor en `REQUEST` reensambla en un buffer de hasta **`1024` bytes** y
  procesa cada línea al detectar `\n` (por compatibilidad, también acepta un
  único paquete JSON completo `{...}` sin `\n`).
- En `RESPONSE`, el nodo emite notificaciones secuenciales (pausa `8 ms` entre
  chunks) hasta cerrar con `\n`.

## Política de encendido (`ble_policy`)

Configurable desde `/api/config`, la app móvil o por BLE (`{"op":"set_ble","policy":...}`):

| Valor | Comportamiento |
| --- | --- |
| `0` | **Always** *(default)*: BLE encendido siempre. |
| `1` | **Until WiFi**: se apaga cuando `WiFi.status() == WL_CONNECTED` (respeta una ventana de gracia de `5 min` si se encendió manualmente). |
| `2` | **5 min**: se apaga `5 min` después de arrancar (si no hay cliente conectado). |
| `3` | **Off**: BLE deshabilitado al arranque (solo activación manual). |

Para **reactivar BLE manualmente**:

- Mantén pulsado el botón físico **`UP` ≥ 800 ms**.
- O envía `POST /api/ble {"action":"on"}` por HTTP.
- O despiértalo tras un reinicio si la política es `0`, `1` o `2`.

## Seguridad BLE y emparejamiento

- **Sin `ble_passkey` (`0`, por defecto)**: modo sin autenticación (*Just Works*),
  cómodo para la primera puesta en marcha.
- **Con `ble_passkey` de 6 dígitos (`100000..999999`)**:
  - NimBLE activa emparejamiento cifrado y autenticado con *bonding*
    (`DISPLAY_ONLY`).
  - Las características añaden **`WRITE_ENC | WRITE_AUTHEN`** y
    **`READ_ENC | READ_AUTHEN`**, y los callbacks `onWrite` / `onRead`
    verifican explícitamente `encrypted && authenticated`.
  - **Nunca se expone `ble_passkey` en claro**: `get_config` (y `GET /api/config`)
    devuelven únicamente `"ble_passkey_set": true|false`.
  - **Cambiar o quitar el passkey devuelve `"reboot_required": true`**: el
    cambio de propiedades GATT y seguridad NimBLE se aplica tras reiniciar.
- **Borrado de emparejamientos (*bonds*)**: al ejecutar `factory_reset` por BLE,
  el firmware borra NVS y llama a `NimBLEDevice::deleteAllBonds()` antes de
  reiniciar.

## Flujo recomendado

### Opción A — Companion app Web Bluetooth (`companion/index.html`)

1. Sirve `companion/` en `http://localhost:8080` con
   `python3 -m http.server -d companion 8080` y ábrelo en **Chrome o Edge**
   (también funciona en `file://` o HTTPS; ver [`companion/README.md`](../companion/README.md)).
2. Pulsa **"Conectar nodo"** y elige `AutoRoller-xxxx`.
3. Configura WiFi, hostname, MQTT (con TLS), límites, `api_token`,
   `ble_policy` / `ble_passkey`, NTP o calibra manualmente desde el panel.

### Opción B — Script CLI `scripts/ble_provision.py` (`bleak`)

Usa variables de entorno para no exponer contraseñas ni tokens en la línea de
comandos:

```bash
pip install bleak

# Listar nodos AutoRoller cercanos (filtra por SVC_UUID)
python3 scripts/ble_provision.py scan

# Consultar info (incluye hw_board, hw_driver, hw_led, hw_buttons, hw_endstops)
python3 scripts/ble_provision.py info --name AutoRoller-a1b2

# Provisionar WiFi + MQTT TLS + NTP + token + passkey + reinicio
AUTOROLLER_WIFI_PASS='MiWifiSecreta' \
AUTOROLLER_MQTT_PASS='MiMqttSecreta' \
AUTOROLLER_API_TOKEN='MiTokenHttpLargo' \
python3 scripts/ble_provision.py provision \
    --name AutoRoller-a1b2 \
    --hostname autoroller-salon \
    --ssid MiWifi \
    --mqtt-host 192.168.1.10 --mqtt-port 8883 --mqtt-tls --mqtt-user autoroller-salon \
    --tz 'CET-1CEST,M3.5.0/2,M10.5.0/3' \
    --ble-passkey 482913 \
    --reboot

# Enviar un comando JSON puntual
python3 scripts/ble_provision.py cmd --name AutoRoller-a1b2 \
    '{"op":"control","action":"go_favorite","i":0}'
```

### Opción C — App móvil (`mobile/`) o nRF Connect

La app móvil integra el escaneo BLE y un wizard de 5 pasos (incluyendo
reconfiguración desde "Avanzado"). Para depuración manual también sirve
**nRF Connect** (Android/iOS).

## Catálogo completo de operaciones (`op` vía `REQUEST`)

| `op` | Campos | Notas / Respuesta |
| --- | --- | --- |
| `info` | — | `device, fw, mac, wifi_ip, wifi_ssid, wifi_rssi, calibrated, percent, hw_*` |
| `status` | — | Alias de `info` con `"op": "status"` |
| `scan_wifi` | — | Se ejecuta en `networkTask`; devuelve `networks[]` (máx. 16) |
| `set_wifi` | `ssid`, `password?`, `clear_password?` | Guarda en NVS y reconecta STA en `50 ms` |
| `set_mqtt` | `enabled?`, `tls?`, `host?`, `port?`, `user?`, `password?`, `clear_password?`, `base_topic?` | Valida puerto (`1..65535`) y `base_topic` |
| `set_hostname` | `hostname` | Valida formato; devuelve `reboot_required: true` |
| `set_motor` | `invert_direction?`, `hold_torque?`, `max_speed_hz?`, `accel_hz_per_s?`, `use_endstops?`, `mechanism_type?`, `led_brightness?`, `limit_open?`, `limit_close?` | Recarga en caliente motor y brillo LED |
| `set_limits` | `limit_open?`, `limit_close?` | Valida `0 <= open < close <= 100` |
| `set_ble` | `enabled?`, `policy?` (`0..3`), `passkey?` (`0` o `100000..999999`), `clear_passkey?` | Devuelve `reboot_required: true` si cambia `passkey` |
| `set_api_token` | `api_token` (o `token`) \| `clear: true` | Devuelve `api_token_set` (nunca el token) |
| `set_time` | `enabled?`, `server?`, `timezone?`, `epoch?` | Reconfigura NTP y/o fija reloj manual |
| `get_config` | — | Config sin secretos (`*_set` booleanos) + `hw_*` |
| `get_schedules` | — | `schedules[]` (8 slots) |
| `set_schedule` | `i`, `enabled`, `hour`, `minute`, `days_mask`, `target_pct` | `days_mask`: bit 0=Lun … 6=Dom (`0x7F` = todos) |
| `del_schedule` | `i` | Limpia slot `0..7` |
| `get_favorites` | — | `favorites[]` (6 slots) |
| `set_favorite` | `i`, `enabled`, `name`, `target_pct` | `name` truncado en borde UTF-8 a `15` bytes |
| `del_favorite` | `i` | Limpia slot `0..5` |
| `control` | `action`: `open` \| `close` \| `stop` \| `calibrate` \| `set` (`value`) \| `set_here` (`value?`) \| `set_max_here` \| `go_favorite` (`i` o `value`) | `set_max_here` falla si `< 100` pasos; `go_favorite` falla si deshabilitada |
| `calibrate` | — | Lanza auto-calibración (requiere endstops o TMC2209 StallGuard4) |
| `reboot` | — | Reinicia en `400 ms` |
| `factory_reset` | — | Borra NVS, ejecuta `deleteAllBonds()` y reinicia |
| `ble_off` | — | Apaga la radio BLE en `200 ms` |

## Diagnóstico BLE

| Síntoma | Causa probable |
| --- | --- |
| No aparece `AutoRoller-xxxx` | Política `off`, `until_wifi` ya disparada o timeout de `5 min`. Mantén `UP` ≥ 800 ms |
| Aparece pero no conecta | Otro cliente BLE ya está conectado (NimBLE acepta 1 conexión a la vez) |
| Conecta pero rechaza escrituras/lecturas | `ble_passkey` activo sin emparejar o PIN antiguo cacheado en el SO (olvida el dispositivo Bluetooth y vuelve a emparejar) |
| Respuesta cortada | El cliente no reensambla chunks hasta `\n` |
| No se aplicó el nuevo passkey | Cambiaste `ble_passkey` sin reiniciar (`reboot_required: true`) |
