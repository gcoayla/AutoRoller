#!/usr/bin/env python3
"""
provision.py — Provisión masiva de nodos AutoRoller vía portal HTTP.

Cuando tienes 3-4 nodos y quieres configurarles WiFi y MQTT a la vez sin entrar
al portal de cada uno, conecta tu portátil a la red `AutoRoller-XXXX` (una a
una) y ejecuta este script con los datos.

Variables de entorno soportadas (para no exponer secretos en argv):
    AUTOROLLER_WIFI_PASS
    AUTOROLLER_MQTT_PASS
    AUTOROLLER_TOKEN       (token actual si el nodo ya está protegido)
    AUTOROLLER_API_TOKEN   (nuevo token a configurar en el nodo)

Uso:
    AUTOROLLER_WIFI_PASS=Secreta provision.py \\
        --ssid MiWifi --hostname autoroller-salon \\
        --mqtt-host 192.168.1.10 --mqtt-port 1883 --mqtt-tls \\
        --mqtt-base autoroller
"""

from __future__ import annotations

import argparse
import getpass
import json
import os
import sys
from typing import Any, Optional

try:
    import requests
except ImportError:
    sys.stderr.write("Instala dependencias: pip install requests\n")
    sys.exit(1)

PORTAL_IP = "192.168.4.1"
SENSITIVE_KEYS = frozenset({"wifi_password", "mqtt_password", "api_token", "ble_passkey"})


def redact_config(cfg: dict[str, Any]) -> dict[str, Any]:
    """Oculta secretos antes de mostrar la configuración por consola."""
    out: dict[str, Any] = {}
    for k, v in cfg.items():
        if k in SENSITIVE_KEYS and v not in ("", None, 0):
            out[k] = "<redacted>"
        else:
            out[k] = v
    return out


def validate_passkey(value: int) -> int:
    if value == 0 or (100000 <= value <= 999999):
        return value
    raise argparse.ArgumentTypeError("ble_passkey debe ser 0 o un número de 6 dígitos (100000..999999)")


def _resolve_secret(
    cli_val: Optional[str],
    env_name: str,
    prompt_label: str,
    prompt_if_missing: bool = False,
) -> Optional[str]:
    if cli_val is not None:
        return getpass.getpass(f"{prompt_label}: ") if cli_val == "-" else cli_val
    env_val = os.environ.get(env_name)
    if env_val is not None:
        return env_val
    if prompt_if_missing and sys.stdin.isatty():
        return getpass.getpass(f"{prompt_label} (vacío si no aplica): ")
    return None


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--portal-ip", default=PORTAL_IP, help="IP del portal o nodo (por defecto 192.168.4.1)")
    p.add_argument("--token", default=os.environ.get("AUTOROLLER_TOKEN"), help="Token actual del nodo (X-AutoRoller-Token)")
    p.add_argument("--ssid", required=True)
    p.add_argument("--password", default=None, help="Contraseña WiFi (usa '-' para prompt o AUTOROLLER_WIFI_PASS)")
    p.add_argument("--hostname", required=True)
    p.add_argument("--mqtt-host")
    p.add_argument("--mqtt-port", type=int, default=1883)
    p.add_argument("--mqtt-user", default=None)
    p.add_argument("--mqtt-password", default=None, help="Contraseña MQTT (usa '-' para prompt o AUTOROLLER_MQTT_PASS)")
    p.add_argument("--mqtt-base", default="autoroller")
    p.add_argument("--mqtt-tls", action="store_true", help="Activar TLS en MQTT")
    p.add_argument("--api-token", default=None, help="Nuevo token API a configurar (o AUTOROLLER_API_TOKEN)")
    p.add_argument("--ble-passkey", type=validate_passkey, default=None, help="PIN BLE: 0 o 100000..999999")
    p.add_argument("--no-reboot", action="store_true", help="No reiniciar automáticamente tras guardar")
    return p


def main(argv: Optional[list[str]] = None) -> int:
    args = build_parser().parse_args(argv)

    wifi_pass = _resolve_secret(
        args.password, "AUTOROLLER_WIFI_PASS", f"Contraseña WiFi ({args.ssid})", prompt_if_missing=True
    )
    cfg: dict[str, Any] = {
        "wifi_ssid": args.ssid,
        "hostname": args.hostname,
    }
    if wifi_pass is not None:
        cfg["wifi_password"] = wifi_pass

    if args.mqtt_host:
        mqtt_pass = _resolve_secret(
            args.mqtt_password,
            "AUTOROLLER_MQTT_PASS",
            f"Contraseña MQTT ({args.mqtt_user or args.mqtt_host})",
            prompt_if_missing=bool(args.mqtt_user),
        )
        cfg.update({
            "mqtt_enabled": True,
            "mqtt_host": args.mqtt_host,
            "mqtt_port": args.mqtt_port,
            "mqtt_base_topic": args.mqtt_base,
            "mqtt_tls": bool(args.mqtt_tls),
        })
        if args.mqtt_user is not None:
            cfg["mqtt_user"] = args.mqtt_user
        if mqtt_pass is not None:
            cfg["mqtt_password"] = mqtt_pass

    new_api_token = _resolve_secret(
        args.api_token, "AUTOROLLER_API_TOKEN", "Nuevo API token", prompt_if_missing=False
    )
    if new_api_token is not None:
        cfg["api_token"] = new_api_token

    if args.ble_passkey is not None:
        cfg["ble_passkey"] = args.ble_passkey

    base = f"http://{args.portal_ip.strip().rstrip('/')}"
    url = f"{base}/api/config"
    headers = {"X-AutoRoller-Token": args.token} if args.token else {}

    print(f"POST {url}")
    print(json.dumps(redact_config(cfg), indent=2, ensure_ascii=False))

    try:
        r = requests.post(url, json=cfg, headers=headers, timeout=5, allow_redirects=False)
        print("Respuesta:", r.status_code, r.text)
        r.raise_for_status()
        body = r.json()
    except requests.RequestException as e:
        print(f"Error de red/HTTP: {e}", file=sys.stderr)
        return 1
    except ValueError as e:
        print(f"Respuesta JSON inválida: {e}", file=sys.stderr)
        return 1

    if not isinstance(body, dict) or body.get("ok") is not True:
        print(f"El nodo no confirmó ok=true: {body}", file=sys.stderr)
        return 1

    if not args.no_reboot:
        reboot_token = new_api_token if new_api_token else args.token
        reboot_headers = {"X-AutoRoller-Token": reboot_token} if reboot_token else {}
        print("Reiniciando dispositivo...")
        try:
            requests.post(f"{base}/api/reboot", headers=reboot_headers, timeout=2, allow_redirects=False)
        except requests.RequestException:
            # Es normal que el nodo cierre la conexión al reiniciar.
            pass
        print("Listo. Reconéctate a tu WiFi habitual.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
