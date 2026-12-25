# Asistente de voz casero — hoja de ruta

> Este documento recoge la **arquitectura propuesta** para el futuro asistente
> de voz local que controlará los nodos AutoRoller. El puente de ejemplo
> [`examples/voice-bridge.py`](../examples/voice-bridge.py) ya existe y es
> funcional para traducir frases en español → MQTT; el satélite de hardware y el
> pipeline de audio (wake word / STT / TTS) aún no están implementados.

## Principios

- **Local-first**: nada sale de tu LAN. Sin Alexa, sin Google, sin nube.
- **Modular**: wake word, STT, intents y TTS son piezas independientes.
- **MQTT como bus único**: traducir una orden consiste en publicar un mensaje
  en `autoroller/<hostname>/cmd/<acción>`.
- **Nodos de voz dedicados (separados del motor)**: el satélite de audio **no**
  debe correr en el mismo MCU que controla la cortina (un ESP32-WROOM-32 o
  ESP32-C3 estándar no tiene PSRAM suficiente y el procesamiento de audio
  competiría con la tarea de motor). Usa una placa **ESP32-S3 con PSRAM**
  dedicada exclusivamente como satélite.

## Arquitectura propuesta

```
       ┌──────────────────────┐  WAV/Opus  ┌──────────────────────┐
       │ Satélite ESP32-S3    │ ─────────▶ │ Servicio en tu PC /  │
       │ (PSRAM + USB nativo) │            │ Raspberry Pi / NAS   │
       │ INMP441 + MAX98357A  │ ◀───── TTS │  • STT (Whisper.cpp) │
       │ wake word local      │   audio    │  • voice-bridge.py   │
       └──────────────────────┘            │  • TTS (Piper)       │
                                           └──────────┬───────────┘
                                                      │ MQTT (TLS opc.)
                                                      ▼
                                      ┌─────────────────────────────┐
                                      │ Broker Mosquitto + Nodos    │
                                      │ AutoRoller v1.2.0 (cortinas)│
                                      │ (DevKit / C3 / D1 / XIAO)   │
                                      └─────────────────────────────┘
```

### Componentes recomendados

| Pieza | Recomendación | Notas |
| --- | --- | --- |
| Placa satélite | **ESP32-S3 con PSRAM y USB nativo** (p. ej. DevKitC-1 N8R8 / N16R8) | **Obligatoria** para `microWakeWord` / buffering de audio; los nodos estándar `esp32dev` / `esp32c3` no sustituyen al satélite |
| Micrófono | **INMP441** (I²S) | Económico, omnidireccional, buena relación señal/ruido |
| Altavoz | **MAX98357A** + altavoz 8 Ω 1–2 W | Amplificador I²S limpio |
| Wake word | [microWakeWord](https://github.com/kahrendt/microWakeWord) o [openWakeWord](https://github.com/dscripka/openWakeWord) | Local, entrenable |
| STT | **Whisper.cpp** (modelo `small` o `base`) en PC/RPi | Suficiente para órdenes cortas |
| Parser intents | [`examples/voice-bridge.py`](../examples/voice-bridge.py) (regex) o Rhasspy | Ya incluido; publica en MQTT con `paho-mqtt >= 2.0` |
| TTS | **Piper** (voces es-ES) | Síntesis local en < 1 s |
| Broker | **Mosquitto** (puerto `8883` con TLS + ACLs) | Mismo broker que AutoRoller y Home Assistant |

## Puente de intents ya disponible (`examples/voice-bridge.py`)

El repositorio incluye un parser funcional en español que convierte texto
transcrito en comandos MQTT usando los hostnames estandarizados v1.2.0
(`autoroller-salon`, `autoroller-cocina`, `autoroller-dormitorio`,
`autoroller-habitacion`):

```bash
pip install "paho-mqtt>=2.0"

# Probar sin broker (--dry-run)
python3 examples/voice-bridge.py --dry-run "pon el dormitorio a la mitad"

# Publicar en tu broker (variables de entorno recomendadas)
MQTT_HOST=192.168.1.10 MQTT_TLS=1 MQTT_PORT=8883 \
MQTT_USER=voice MQTT_PASS=Secreta \
python3 examples/voice-bridge.py "sube la cortina del salón"
```

Detalles de seguridad del puente:

- **No incluye broker por defecto** (exige `MQTT_HOST` o `--broker` salvo en `--dry-run`).
- Excluye deliberadamente la **calibración** por voz para evitar movimientos no deseados.
- Exige frases inequívocas para detener (`para la/el`, `detén`, `stop`, `frena`)
  para que *"para dormir"* nunca dispare `STOP`.
- Si quieres integración rápida con Home Assistant Assist / Wyoming, puedes
  exponer las entidades `cover` creadas automáticamente por el **MQTT
  Auto-Discovery** nativo de AutoRoller v1.2.0.

## Hitos propuestos (MVP)

1. **MVP1 — push-to-talk desde móvil / PC (sin hardware extra)**:
   grabar audio → Whisper.cpp → `examples/voice-bridge.py` → MQTT.
2. **MVP2 — satélite ESP32-S3 con botón físico**:
   INMP441 + botón → stream de audio → PC/RPi → respuesta opcional con Piper.
3. **MVP3 — wake word manos libres**:
   añadir `microWakeWord` en el ESP32-S3 (con PSRAM) y confirmar por LED/altavoz.

## Recursos

- [ESPHome voice assistant guide](https://esphome.io/components/voice_assistant.html)
- [Rhasspy 3](https://rhasspy.readthedocs.io/)
- [Whisper.cpp](https://github.com/ggerganov/whisper.cpp)
- [Piper](https://github.com/rhasspy/piper)
- [microWakeWord](https://github.com/kahrendt/microWakeWord)
