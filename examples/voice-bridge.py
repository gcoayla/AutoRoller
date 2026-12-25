#!/usr/bin/env python3
"""
voice-bridge.py — Puente STT → intents en español → MQTT para AutoRoller.

Acepta texto por línea de comandos (o desde un motor STT como Whisper en el
futuro), interpreta la orden en español y la publica en MQTT.

Requiere: paho-mqtt >= 2.0
    pip install paho-mqtt

Configuración por variables de entorno o flags CLI:
    MQTT_HOST        (obligatorio salvo --broker o --dry-run)
    MQTT_PORT        (por defecto 1883, o 8883 con TLS)
    MQTT_USER        (opcional)
    MQTT_PASS        (opcional)
    MQTT_TLS         ("1" / "true" para habilitar TLS)
    MQTT_BASE_TOPIC  (por defecto "autoroller")

Ejemplos:
    MQTT_HOST=192.168.1.10 python3 voice-bridge.py "sube la cortina del salón"
    MQTT_HOST=192.168.1.10 python3 voice-bridge.py "pon el dormitorio a la mitad"
    python3 voice-bridge.py --dry-run "para el salón"
"""

from __future__ import annotations

import argparse
import os
import re
import ssl
import sys
from typing import Optional

try:
    import paho.mqtt.client as mqtt
    _PAHO_AVAILABLE = True
except ImportError:
    mqtt = None  # type: ignore[assignment]
    _PAHO_AVAILABLE = False


# Vocabulario reconocido (nombre hablado → hostname MQTT estandarizado v1.2.0)
ROOMS: dict[str, str] = {
    "salón": "autoroller-salon",
    "salon": "autoroller-salon",
    "cocina": "autoroller-cocina",
    "dormitorio": "autoroller-dormitorio",
    "habitación": "autoroller-habitacion",
    "habitacion": "autoroller-habitacion",
}

NUMBERS_ES: dict[str, int] = {
    "cero": 0,
    "diez": 10,
    "veinte": 20,
    "veinticinco": 25,
    "treinta": 30,
    "cuarenta": 40,
    "cincuenta": 50,
    "sesenta": 60,
    "setenta y cinco": 75,
    "setenta": 70,
    "ochenta": 80,
    "noventa": 90,
    "cien": 100,
    "mitad": 50,
}

# Precompilar patrones ordenando claves de mayor a menor longitud.
_ROOM_PATTERNS = [
    (re.compile(rf"\b{re.escape(k)}\b"), v)
    for k, v in sorted(ROOMS.items(), key=lambda item: len(item[0]), reverse=True)
]

_NUMBER_PATTERNS = [
    (re.compile(rf"(?:\bal\s+|\ba\s+la\s+|\ba\s+){re.escape(word)}(?:\s+por\s+ciento|\s*%)?\b"), val)
    for word, val in sorted(NUMBERS_ES.items(), key=lambda item: len(item[0]), reverse=True)
]

_OPEN_RE = re.compile(r"\b(?:sube|subir|abre|abrir|arriba)\b")
_CLOSE_RE = re.compile(r"\b(?:baja|bajar|cierra|cerrar|abajo)\b")
# Exige "para la/el/las" o verbos inequívocos para que "para dormir" nunca dispare STOP.
_STOP_RE = re.compile(
    r"\b(?:parar|det[eé]n(?:la|lo|las|los)?|stop|quiet[oa]|frena(?:r)?|para\s+(?:la|el|las|los))\b"
)


def parse(text: str) -> tuple[str, Optional[str], Optional[str]]:
    """Devuelve (cmd, payload, room_hostname). room_hostname es None si no se especificó sala."""
    norm = re.sub(r"\s+", " ", text.lower().strip())

    room: Optional[str] = None
    for pat, hostname in _ROOM_PATTERNS:
        if pat.search(norm):
            room = hostname
            break

    # "al N %", "al N por ciento" o "N %"
    m = re.search(r"\bal\s+(\d{1,3})(?:\s*%|\s*por\s*ciento)?\b", norm)
    if not m:
        m = re.search(r"\b(\d{1,3})\s*%", norm)
    if m:
        v = max(0, min(100, int(m.group(1))))
        return ("set", str(v), room)

    # Números escritos en español ("al veinticinco por ciento", "a la mitad", "a cero").
    for pat, val in _NUMBER_PATTERNS:
        if pat.search(norm):
            return ("set", str(val), room)

    if _OPEN_RE.search(norm):
        return ("open", "", room)
    if _CLOSE_RE.search(norm):
        return ("close", "", room)
    if _STOP_RE.search(norm):
        return ("stop", "", room)

    # La calibración se excluye deliberadamente de órdenes de voz por seguridad.
    return ("noop", None, room)


def _env_bool(name: str) -> bool:
    return os.environ.get(name, "").strip().lower() in ("1", "true", "yes", "on")


def build_parser() -> argparse.ArgumentParser:
    tls_default = _env_bool("MQTT_TLS")
    port_default = int(os.environ.get("MQTT_PORT", "8883" if tls_default else "1883"))
    p = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    p.add_argument("--broker", default=os.environ.get("MQTT_HOST"), help="Host del broker MQTT (o MQTT_HOST)")
    p.add_argument("--port", type=int, default=port_default, help="Puerto MQTT (o MQTT_PORT)")
    p.add_argument("--user", default=os.environ.get("MQTT_USER"), help="Usuario MQTT (o MQTT_USER)")
    p.add_argument("--password", default=os.environ.get("MQTT_PASS"), help="Contraseña MQTT (o MQTT_PASS)")
    p.add_argument("--tls", action="store_true", default=tls_default, help="Activar TLS (o MQTT_TLS=1)")
    p.add_argument("--base-topic", default=os.environ.get("MQTT_BASE_TOPIC", "autoroller"))
    p.add_argument("--dry-run", action="store_true", help="Solo parsear e imprimir el topic sin conectar")
    p.add_argument("text", nargs="+", help="Frase de voz en español")
    return p


def publish_command(
    broker: str,
    port: int,
    topic: str,
    payload: str,
    user: Optional[str] = None,
    password: Optional[str] = None,
    use_tls: bool = False,
    timeout: float = 5.0,
) -> None:
    if not _PAHO_AVAILABLE:
        raise RuntimeError("Falta dependencia: pip install paho-mqtt")

    client = mqtt.Client(callback_api_version=mqtt.CallbackAPIVersion.VERSION2)
    if user:
        client.username_pw_set(user, password or "")
    if use_tls:
        client.tls_set(cert_reqs=ssl.CERT_REQUIRED)

    client.connect(broker, port, keepalive=30)
    client.loop_start()
    try:
        info = client.publish(topic, payload, qos=1)
        info.wait_for_publish(timeout=timeout)
        if not info.is_published():
            raise TimeoutError(f"Timeout publicando en {topic}")
    finally:
        client.loop_stop()
        client.disconnect()


def main(argv: Optional[list[str]] = None) -> int:
    args = build_parser().parse_args(argv)
    text = " ".join(args.text)
    cmd, payload, room = parse(text)

    if cmd == "noop":
        print(f"No reconozco la orden: {text!r}", file=sys.stderr)
        return 1
    if not room:
        available = ", ".join(sorted(set(ROOMS.values())))
        print(
            f"¿Qué cortina? No se especificó habitación en {text!r}. Disponibles: {available}",
            file=sys.stderr,
        )
        return 1

    topic = f"{args.base_topic.rstrip('/')}/{room}/cmd/{cmd}"
    print(f"[bridge] {text!r} → {topic} {payload!r}")

    if args.dry_run:
        return 0

    if not args.broker:
        print("Error: configura MQTT_HOST o usa --broker (no se usa broker por defecto).", file=sys.stderr)
        return 2

    try:
        publish_command(
            broker=args.broker,
            port=args.port,
            topic=topic,
            payload=payload or "",
            user=args.user,
            password=args.password,
            use_tls=args.tls,
        )
    except Exception as e:
        print(f"Error MQTT: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
