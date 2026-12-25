#!/usr/bin/env python3
"""
control.py — CLI para controlar y administrar un nodo AutoRoller vía HTTP.

Uso:
    control.py [--token TOKEN] [--timeout SEG] <host> status
    control.py <host> open | close | stop | calibrate | reboot
    control.py <host> set <0..100>
    control.py <host> set-here <pasos >= 0>
    control.py <host> set-max-here
    control.py <host> config
    control.py <host> ota <firmware.bin>

Donde <host> puede ser una IP, un FQDN o un hostname mDNS (`autoroller-salon.local`).
El token también puede pasarse vía la variable de entorno AUTOROLLER_TOKEN.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from typing import Optional

try:
    import requests
except ImportError:
    sys.stderr.write("Instala dependencias: pip install requests\n")
    sys.exit(1)


def normalize_base_url(host: str) -> str:
    cleaned = host.strip().rstrip("/")
    if not cleaned:
        raise ValueError("El host no puede estar vacío")
    if cleaned.startswith(("http://", "https://")):
        return cleaned
    return f"http://{cleaned}"


def parse_percent(raw: str) -> int:
    try:
        value = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"Porcentaje inválido: {raw!r}") from exc
    if not 0 <= value <= 100:
        raise argparse.ArgumentTypeError("El valor debe estar entre 0 y 100")
    return value


def parse_steps(raw: str) -> int:
    try:
        value = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"Pasos inválidos: {raw!r}") from exc
    if value < 0:
        raise argparse.ArgumentTypeError("El valor de pasos debe ser >= 0")
    return value


def build_headers(token: Optional[str]) -> dict[str, str]:
    return {"X-AutoRoller-Token": token} if token else {}


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    p.add_argument(
        "--token",
        default=os.environ.get("AUTOROLLER_TOKEN"),
        help="Token X-AutoRoller-Token (por defecto lee AUTOROLLER_TOKEN)",
    )
    p.add_argument("--timeout", type=float, default=5.0, help="Timeout HTTP en segundos")
    p.add_argument("host", help="IP, hostname o URL base del nodo")

    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("status", help="Leer /api/status")
    sub.add_parser("config", help="Leer /api/config (requiere token si está activo)")
    sub.add_parser("open", help="Abrir totalmente (0%%)")
    sub.add_parser("close", help="Cerrar totalmente (100%%)")
    sub.add_parser("stop", help="Parar el motor")
    sub.add_parser("calibrate", help="Ejecutar calibración")
    sub.add_parser("set-max-here", help="Fijar la posición actual como 100%% (máximo)")
    sub.add_parser("reboot", help="Reiniciar el nodo")

    sp_set = sub.add_parser("set", help="Mover a una posición 0..100")
    sp_set.add_argument("value", type=parse_percent, help="Entero 0..100 (0=abierta, 100=cerrada)")

    sp_here = sub.add_parser("set-here", help="Asignar la posición actual en pasos (>= 0) sin mover")
    sp_here.add_argument("value", type=parse_steps, help="Pasos (>= 0, 0 = arriba)")

    sp_ota = sub.add_parser("ota", help="Subir firmware .bin vía /api/ota")
    sp_ota.add_argument("firmware", help="Ruta al fichero .bin")
    return p


def main(argv: Optional[list[str]] = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        base = normalize_base_url(args.host)
    except ValueError as e:
        print(f"Error: {e}", file=sys.stderr)
        return 2

    headers = build_headers(args.token)
    timeout = args.timeout

    try:
        cmd = args.cmd
        if cmd in ("status", "config"):
            r = requests.get(
                f"{base}/api/{cmd}",
                headers=headers,
                timeout=timeout,
                allow_redirects=False,
            )
            r.raise_for_status()
            print(json.dumps(r.json(), indent=2, ensure_ascii=False))
        elif cmd in ("open", "close", "stop", "calibrate", "reboot", "set-max-here"):
            r = requests.post(
                f"{base}/api/{cmd}",
                headers=headers,
                timeout=timeout,
                allow_redirects=False,
            )
            r.raise_for_status()
            print(r.text)
        elif cmd == "set":
            r = requests.post(
                f"{base}/api/set",
                params={"value": args.value},
                headers=headers,
                timeout=timeout,
                allow_redirects=False,
            )
            r.raise_for_status()
            print(r.text)
        elif cmd == "set-here":
            r = requests.post(
                f"{base}/api/set-here",
                params={"value": args.value},
                headers=headers,
                timeout=timeout,
                allow_redirects=False,
            )
            r.raise_for_status()
            print(r.text)
        elif cmd == "ota":
            if not os.path.isfile(args.firmware):
                print(f"Error: fichero no encontrado: {args.firmware}", file=sys.stderr)
                return 2
            with open(args.firmware, "rb") as fh:
                r = requests.post(
                    f"{base}/api/ota",
                    headers=headers,
                    files={"firmware": (os.path.basename(args.firmware), fh, "application/octet-stream")},
                    timeout=max(timeout, 60.0),
                    allow_redirects=False,
                )
            r.raise_for_status()
            print(r.text)
        else:
            print(f"Comando desconocido: {cmd}", file=sys.stderr)
            return 2
    except requests.RequestException as e:
        print(f"Error de red/HTTP: {e}", file=sys.stderr)
        return 1
    except ValueError as e:
        print(f"Respuesta JSON inválida: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
