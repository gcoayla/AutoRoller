# Ejemplos de integración (v1.2.0)

Todos los ejemplos usan el hostname estandarizado **`autoroller-salon`** y son
compatibles con la autenticación por token (`X-AutoRoller-Token`) de v1.2.0.

| Archivo | Descripción |
| --- | --- |
| [`home-assistant.yaml`](home-assistant.yaml) | Integración MQTT manual con Home Assistant + automatizaciones amanecer/ocaso |
| [`node-red-flow.json`](node-red-flow.json) | Flujo Node-RED HTTP (`POST /api/open`, `close`, `stop`, `set?value=50`, `GET /api/status`) con `X-AutoRoller-Token` |
| [`voice-bridge.py`](voice-bridge.py) | Puente texto/STT en español → MQTT (`paho-mqtt >= 2.0`) |

## 1. Home Assistant (`home-assistant.yaml`)

> **Recomendado en v1.2.0 — Auto-Discovery nativo**: al activar MQTT en un
> nodo AutoRoller, el propio firmware publica automáticamente su entidad en
> `homeassistant/cover/<hostname>/config` con `device_class: shade`,
> `unique_id`, metadatos del hardware e **inversión `0/100` ya aplicada**. Solo
> necesitas el bloque YAML manual si quieres declarar o personalizar la entidad
> a mano.

Puntos clave de `home-assistant.yaml`:

- **Inversión de porcentaje `0/100`**:
  - AutoRoller: `0` = totalmente abierta (arriba), `100` = totalmente cerrada (abajo).
  - Home Assistant: `100` = totalmente abierta, `0` = totalmente cerrada.
  - Tanto `position_template` como `set_position_template` aplican `{{ 100 - ... }}`.
- Usa `command_topic: "autoroller/autoroller-salon/cmd/command"` (`OPEN` / `CLOSE` / `STOP`) y `set_position_topic: "autoroller/autoroller-salon/cmd/set"`.
- Incluye sintaxis moderna de automatizaciones (Home Assistant 2024.10+: `triggers` / `actions`).
- Fusiona el contenido bajo tus bloques `mqtt:` y `automation:` existentes en lugar de duplicar las claves raíz.
- **Seguridad MQTT**: activa `mqtt_tls: true` (puerto `8883`) y define usuarios/ACLs por nodo en Mosquitto (ejemplo comentado en la cabecera del YAML).

## 2. Node-RED (`node-red-flow.json`)

1. Importa el archivo desde **Menú → Importar → Pegar JSON**.
2. Apunta a `http://autoroller-salon.local` (o sustituye por la IP fija del nodo si tu red no resuelve mDNS).
3. Si el nodo tiene `api_token` configurado, define la variable de entorno **`AUTOROLLER_TOKEN`** en Node-RED: el nodo función *«Añadir X-AutoRoller-Token»* la inyectará automáticamente en la cabecera HTTP de cada petición.
4. Incluye inyectores para `open`, `close`, `stop`, `set50`, `status` y captura de errores HTTP (`catch`).

## 3. Puente de voz (`voice-bridge.py`)

Requiere **`paho-mqtt >= 2.0`** (usa `CallbackAPIVersion.VERSION2`):

```bash
pip install "paho-mqtt>=2.0"
```

### Variables de entorno y flags CLI

| Variable de entorno | Flag CLI | Valor por defecto / Notas |
| --- | --- | --- |
| `MQTT_HOST` | `--broker` | **Obligatorio** (salvo `--dry-run`; no hay broker por defecto) |
| `MQTT_PORT` | `--port` | `1883` (o `8883` si `MQTT_TLS` / `--tls` está activo) |
| `MQTT_USER` | `--user` | Opcional |
| `MQTT_PASS` | `--password` | Opcional |
| `MQTT_TLS` | `--tls` | `1` / `true` para activar TLS (`ssl.CERT_REQUIRED`) |
| `MQTT_BASE_TOPIC` | `--base-topic` | `autoroller` |
| — | `--dry-run` | Solo parsea e imprime el topic/payload sin conectar |

### Ejemplos

```bash
# Prueba local sin broker
python3 examples/voice-bridge.py --dry-run "pon el dormitorio a la mitad"
python3 examples/voice-bridge.py --dry-run "para el salón"

# Publicación real con TLS
MQTT_HOST=192.168.1.10 MQTT_TLS=1 MQTT_USER=voice MQTT_PASS=Secreta \
python3 examples/voice-bridge.py "baja la cortina de la cocina al 75%"
```

Habitaciones mapeadas por defecto: `autoroller-salon`, `autoroller-cocina`,
`autoroller-dormitorio` y `autoroller-habitacion`. Por seguridad, las órdenes
de calibración se excluyen de voz y `para` requiere artículo (`para la/el/...`).

## Utilidades relacionadas en `scripts/`

Además de `examples/`, la carpeta [`scripts/`](../scripts/) incluye:

- `discover.py` — descubrimiento mDNS (`_autoroller._tcp.local.`).
- `control.py` — CLI HTTP con `AUTOROLLER_TOKEN` (`status`, `open`, `close`, `stop`, `set`, `set-here`, `set-max-here`, `calibrate`, `config`, `ota`, `reboot`).
- `provision.py` — provisión HTTP vía portal (`192.168.4.1`) con variables de entorno (`AUTOROLLER_WIFI_PASS`, `AUTOROLLER_MQTT_PASS`, `AUTOROLLER_TOKEN`, `AUTOROLLER_API_TOKEN`).
- `ble_provision.py` — provisión y control vía BLE GATT (`bleak`, con soporte `--mqtt-tls`, `--api-token`, `--ble-passkey`).
- `test_scripts_and_examples.py` — tests automatizados de los scripts y ejemplos (`pytest`).
