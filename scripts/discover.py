#!/usr/bin/env python3
"""
discover.py — Encuentra todos los nodos AutoRoller en la red local mediante
mDNS / Zeroconf y muestra su estado.

Requiere: zeroconf, requests
    pip install zeroconf requests

Uso:
    python3 discover.py
    python3 discover.py --timeout 6 --json
"""

from __future__ import annotations

import argparse
import ipaddress
import json
import re
import sys
import threading
import time
from typing import Dict, Optional

try:
    import requests
except ImportError as e:
    sys.stderr.write(
        "Falta una dependencia: " + str(e) + "\n"
        "  pip install zeroconf requests\n"
    )
    sys.exit(1)

try:
    from zeroconf import ServiceBrowser, ServiceListener, Zeroconf
    _ZEROCONF_AVAILABLE = True
except ImportError:
    ServiceBrowser = None  # type: ignore[assignment]
    ServiceListener = object  # type: ignore[misc,assignment]
    Zeroconf = None  # type: ignore[assignment]
    _ZEROCONF_AVAILABLE = False


SERVICE_TYPE = "_autoroller._tcp.local."
MAX_RESPONSE_BYTES = 65536
_ANSI_RE = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
_CTRL_RE = re.compile(r"[\x00-\x1f\x7f-\x9f]")


def parse_ip(raw_addr: bytes) -> Optional[ipaddress.IPv4Address | ipaddress.IPv6Address]:
    """Convierte bytes crudos de Zeroconf (4 o 16 bytes) en objeto IP válido."""
    try:
        return ipaddress.ip_address(raw_addr)
    except ValueError:
        return None


def is_safe_lan_ip(ip_obj: ipaddress.IPv4Address | ipaddress.IPv6Address) -> bool:
    """Permite únicamente direcciones privadas o link-local (protección SSRF)."""
    if ip_obj.is_multicast or ip_obj.is_unspecified or ip_obj.is_loopback:
        return False
    return bool(ip_obj.is_private or ip_obj.is_link_local)


def format_url(ip_obj: ipaddress.IPv4Address | ipaddress.IPv6Address, port: int) -> str:
    host = f"[{ip_obj}]" if ip_obj.version == 6 else str(ip_obj)
    return f"http://{host}:{port}"


def sanitize_text(value: object) -> str:
    """Elimina secuencias ANSI y caracteres de control antes de imprimir."""
    text = str(value)
    text = _ANSI_RE.sub("", text)
    text = _CTRL_RE.sub("", text)
    return text


def fetch_status(url: str, timeout: float = 2.0) -> dict:
    """Obtiene /api/status sin seguir redirecciones y acotando el tamaño de respuesta."""
    try:
        with requests.get(
            url + "/api/status",
            timeout=timeout,
            allow_redirects=False,
            stream=True,
        ) as r:
            if r.status_code != 200:
                return {}
            buf = bytearray()
            for chunk in r.iter_content(chunk_size=4096):
                buf.extend(chunk)
                if len(buf) > MAX_RESPONSE_BYTES:
                    return {}
            data = json.loads(buf.decode("utf-8", errors="replace"))
            return data if isinstance(data, dict) else {}
    except (requests.RequestException, ValueError):
        return {}


class Listener(ServiceListener):
    def __init__(self) -> None:
        self._lock = threading.Lock()
        self.found: Dict[str, dict] = {}

    def add_service(self, zc: Zeroconf, type_: str, name: str) -> None:
        info = zc.get_service_info(type_, name)
        if not info or not info.addresses:
            return
        ip_obj = None
        for raw in info.addresses:
            candidate = parse_ip(raw)
            if candidate is not None and is_safe_lan_ip(candidate):
                ip_obj = candidate
                break
        if ip_obj is None:
            return
        host = info.server.rstrip(".")
        port = info.port or 80
        url = format_url(ip_obj, port)
        with self._lock:
            self.found[host] = {"ip": str(ip_obj), "port": port, "url": url}

    def snapshot(self) -> Dict[str, dict]:
        with self._lock:
            return {k: dict(v) for k, v in self.found.items()}

    def remove_service(self, zc, type_, name):
        pass

    def update_service(self, zc, type_, name):
        pass


def _browse(service_type: str, timeout: float) -> Dict[str, dict]:
    zc = Zeroconf()
    listener = Listener()
    try:
        ServiceBrowser(zc, service_type, listener)
        time.sleep(timeout)
    finally:
        zc.close()
    return listener.snapshot()


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--timeout", type=float, default=4.0, help="Segundos de escucha por servicio")
    p.add_argument("--json", action="store_true", help="Imprimir salida en formato JSON")
    return p


def main(argv: Optional[list[str]] = None) -> int:
    if not _ZEROCONF_AVAILABLE:
        sys.stderr.write("Falta una dependencia: zeroconf\n  pip install zeroconf requests\n")
        return 1

    args = build_parser().parse_args(argv)
    if not args.json:
        print(f"Buscando nodos en {SERVICE_TYPE} ... (Ctrl+C para salir)")

    found = _browse(SERVICE_TYPE, args.timeout)

    if not found:
        if not args.json:
            print("(sin coincidencias en _autoroller._tcp; sondeando _http._tcp)")
        http_found = _browse("_http._tcp.local.", args.timeout)
        found = {k: v for k, v in http_found.items() if "autoroller" in k.lower()}

    if not found:
        if args.json:
            print("[]")
        else:
            print("No se encontraron nodos.")
        return 1

    # Consultar HTTP fuera del hilo de callback de Zeroconf.
    results = []
    for host, info in sorted(found.items()):
        status = fetch_status(info["url"])
        results.append({
            "host": host,
            "ip": info["ip"],
            "port": info["port"],
            "url": info["url"],
            "status": status,
        })

    if args.json:
        print(json.dumps(results, indent=2, ensure_ascii=False))
        return 0

    for item in results:
        s = item.get("status", {})
        host = sanitize_text(item["host"])
        ip = sanitize_text(item["ip"])
        url = sanitize_text(item["url"])
        state = sanitize_text(s.get("state", "?"))
        pct = sanitize_text(s.get("percent", "?"))
        fw = sanitize_text(s.get("fw", "?"))
        cal = sanitize_text(s.get("calibrated", "?"))
        board = sanitize_text(s.get("hw_board", ""))
        print(f"- {host}  →  {ip}")
        print(f"    estado: {state:<12}  posición: {pct}%")
        print(f"    fw:     {fw:<12}  calibrado: {cal}" + (f"  placa: {board}" if board else ""))
        print(f"    URL:    {url}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
