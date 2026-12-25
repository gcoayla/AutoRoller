#!/usr/bin/env python3
"""
ble_provision.py — Configura un nodo AutoRoller vía Bluetooth Low Energy.

Permite:
  * Listar nodos AutoRoller cercanos (filtrando por SVC_UUID).
  * Pedir info del nodo, escanear WiFi, guardar credenciales, configurar MQTT
    (con soporte TLS), NTP, token API, passkey BLE, controlar el motor,
    calibrar, reiniciar y resetear de fábrica.

Requiere:
    pip install bleak

Variables de entorno soportadas (para no exponer secretos en argv):
    AUTOROLLER_WIFI_PASS
    AUTOROLLER_MQTT_PASS
    AUTOROLLER_API_TOKEN

Ejemplos:
    python3 ble_provision.py scan

    AUTOROLLER_WIFI_PASS=Secreta python3 ble_provision.py provision \\
        --name AutoRoller-a1b2 \\
        --hostname autoroller-salon \\
        --ssid MiWifi \\
        --mqtt-host 192.168.1.10 --mqtt-tls --reboot

    python3 ble_provision.py cmd --name AutoRoller-a1b2 \\
        '{"op":"control","action":"open"}'
"""

from __future__ import annotations

import argparse
import asyncio
import getpass
import json
import os
import sys
from typing import Any, Optional

try:
    from bleak import BleakClient, BleakScanner
    from bleak.exc import BleakError
    _BLEAK_AVAILABLE = True
except ImportError:
    BleakClient = Any  # type: ignore[misc,assignment]
    BleakScanner = None  # type: ignore[assignment]
    BleakError = Exception  # type: ignore[misc,assignment]
    _BLEAK_AVAILABLE = False


SVC_UUID          = "5a6f7e10-1a0e-4b0f-bd54-aaaa00000001"
CHR_REQUEST_UUID  = "5a6f7e10-1a0e-4b0f-bd54-aaaa00000002"
CHR_RESPONSE_UUID = "5a6f7e10-1a0e-4b0f-bd54-aaaa00000003"
CHR_STATUS_UUID   = "5a6f7e10-1a0e-4b0f-bd54-aaaa00000004"

DEFAULT_ATT_MTU = 23


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def chunk_payload(payload: dict, mtu: Optional[int] = DEFAULT_ATT_MTU) -> list[bytes]:
    """Serializa un JSON terminado en '\\n' y lo divide en bloques de MTU - 3."""
    eff_mtu = mtu if isinstance(mtu, int) and mtu > 3 else DEFAULT_ATT_MTU
    chunk_size = max(20, eff_mtu - 3)
    body = (json.dumps(payload, ensure_ascii=False) + "\n").encode("utf-8")
    return [body[i : i + chunk_size] for i in range(0, len(body), chunk_size)]


def validate_passkey(value: int) -> int:
    if value == 0 or (100000 <= value <= 999999):
        return value
    raise ValueError("ble_passkey debe ser 0 (sin PIN) o estar entre 100000 y 999999")


def _matches_service(adv_data: Any) -> bool:
    uuids = getattr(adv_data, "service_uuids", None) or []
    target = SVC_UUID.lower()
    return any(str(u).lower() == target for u in uuids)


def _resolve_secret(
    cli_val: Optional[str],
    env_name: str,
    prompt_label: str,
    allow_empty_tty: bool = True,
) -> Optional[str]:
    if cli_val is not None:
        if cli_val == "-":
            return getpass.getpass(f"{prompt_label}: ")
        return cli_val
    env_val = os.environ.get(env_name)
    if env_val is not None:
        return env_val
    if allow_empty_tty and sys.stdin.isatty():
        return getpass.getpass(f"{prompt_label} (vacío para omitir): ")
    return None


def _ensure_ok(resp: dict, label: str, strict: bool = False) -> None:
    if strict:
        if resp.get("ok") is not True:
            raise RuntimeError(f"{label} falló: {resp}")
    elif resp.get("ok") is False:
        raise RuntimeError(f"{label} falló: {resp}")


async def discover(timeout: float = 5.0) -> list[tuple[Any, int | None]]:
    print(f"Buscando dispositivos AutoRoller ({SVC_UUID}) durante {timeout}s ...")
    results = await BleakScanner.discover(timeout=timeout, return_adv=True)
    found: list[tuple[Any, int | None]] = []
    for _addr, (dev, adv) in results.items():
        if _matches_service(adv):
            rssi = getattr(adv, "rssi", None)
            found.append((dev, rssi))
    found.sort(key=lambda item: (item[1] if item[1] is not None else -999), reverse=True)
    return found


async def pick_device(name: Optional[str], timeout: float = 6.0):
    results = await BleakScanner.discover(timeout=timeout, return_adv=True)
    candidates = []
    for _addr, (dev, adv) in results.items():
        # Exige siempre el UUID de servicio AutoRoller para evitar suplantación por nombre.
        if not _matches_service(adv):
            continue
        dev_name = dev.name or getattr(adv, "local_name", None) or ""
        if name and dev_name != name:
            continue
        candidates.append((dev, getattr(adv, "rssi", None)))
    if not candidates:
        raise RuntimeError(f"No encontré ningún nodo con SVC_UUID (filter={name!r})")
    if len(candidates) > 1 and not name:
        names = ", ".join((c[0].name or c[0].address) for c in candidates)
        raise RuntimeError(f"Hay varios nodos cercanos: {names}. Usa --name")
    return candidates[0][0]


async def request(client: BleakClient, payload: dict, timeout: float = 8.0) -> dict:
    """Envía un JSON chunked ('\\n'-terminado) por REQUEST y lee la respuesta por NOTIFY."""
    queue: asyncio.Queue[str] = asyncio.Queue()
    buf = bytearray()

    def handle(_sender: Any, data: bytearray) -> None:
        buf.extend(data)
        while b"\n" in buf:
            idx = buf.index(b"\n")
            piece = bytes(buf[:idx]).decode("utf-8", errors="replace")
            del buf[: idx + 1]
            if piece.strip():
                queue.put_nowait(piece)

    await client.start_notify(CHR_RESPONSE_UUID, handle)
    try:
        mtu = getattr(client, "mtu_size", None)
        chunks = chunk_payload(payload, mtu)
        for idx, chunk in enumerate(chunks):
            await client.write_gatt_char(CHR_REQUEST_UUID, chunk, response=False)
            if idx + 1 < len(chunks):
                await asyncio.sleep(0.01)
        line = await asyncio.wait_for(queue.get(), timeout=timeout)
        parsed = json.loads(line)
        if not isinstance(parsed, dict):
            raise RuntimeError(f"Respuesta inesperada del nodo: {parsed!r}")
        return parsed
    finally:
        try:
            await client.stop_notify(CHR_RESPONSE_UUID)
        except Exception:
            pass


# ---------------------------------------------------------------------------
# Sub-comandos
# ---------------------------------------------------------------------------
async def cmd_scan(args: argparse.Namespace) -> int:
    found = await discover(args.timeout)
    if not found:
        print("(ningún nodo AutoRoller cercano)")
        return 1
    for dev, rssi in found:
        rssi_str = "n/a" if rssi is None else f"{rssi:>4} dBm"
        print(f"  {dev.name or '(sin nombre)'}  RSSI={rssi_str}  addr={dev.address}")
    return 0


async def cmd_info(args: argparse.Namespace) -> int:
    dev = await pick_device(args.name)
    async with BleakClient(dev) as c:
        r = await request(c, {"op": "info"})
        _ensure_ok(r, "info")
        print(json.dumps(r, indent=2, ensure_ascii=False))
    return 0


async def cmd_scan_wifi(args: argparse.Namespace) -> int:
    dev = await pick_device(args.name)
    async with BleakClient(dev) as c:
        r = await request(c, {"op": "scan_wifi"}, timeout=14.0)
        _ensure_ok(r, "scan_wifi")
        for net in r.get("networks", []):
            mark = " " if net.get("open") else "🔒"
            rssi = net.get("rssi", "?")
            ch = net.get("channel", "?")
            ssid = net.get("ssid") or "(oculta)"
            print(f"  {mark} {str(rssi):>4}dBm  ch{str(ch):<2}  {ssid}")
    return 0


async def cmd_provision(args: argparse.Namespace) -> int:
    if args.ble_passkey is not None:
        validate_passkey(args.ble_passkey)

    wifi_pass: Optional[str] = None
    if args.ssid:
        wifi_pass = _resolve_secret(
            args.password, "AUTOROLLER_WIFI_PASS", f"Contraseña WiFi ({args.ssid})", allow_empty_tty=True
        )
        if wifi_pass is None:
            wifi_pass = ""

    mqtt_pass: Optional[str] = None
    if args.mqtt_host:
        mqtt_pass = _resolve_secret(
            args.mqtt_password,
            "AUTOROLLER_MQTT_PASS",
            f"Contraseña MQTT ({args.mqtt_user or args.mqtt_host})",
            allow_empty_tty=bool(args.mqtt_user),
        )

    api_token = _resolve_secret(
        args.api_token, "AUTOROLLER_API_TOKEN", "API token (X-AutoRoller-Token)", allow_empty_tty=False
    )

    dev = await pick_device(args.name)
    async with BleakClient(dev) as c:
        if args.hostname:
            print("→ hostname")
            r = await request(c, {"op": "set_hostname", "hostname": args.hostname})
            print(" ", r)
            _ensure_ok(r, "set_hostname", strict=True)

        if args.ssid:
            print("→ wifi")
            r = await request(c, {
                "op": "set_wifi",
                "ssid": args.ssid,
                "password": wifi_pass or "",
            })
            print(" ", r)
            _ensure_ok(r, "set_wifi", strict=True)

        if args.mqtt_host:
            print("→ mqtt")
            payload: dict[str, Any] = {
                "op": "set_mqtt",
                "enabled": True,
                "host": args.mqtt_host,
                "port": args.mqtt_port,
                "base_topic": args.mqtt_base,
                "tls": bool(args.mqtt_tls),
            }
            if args.mqtt_user is not None:
                payload["user"] = args.mqtt_user
            if mqtt_pass is not None:
                payload["password"] = mqtt_pass
            r = await request(c, payload)
            print(" ", r)
            _ensure_ok(r, "set_mqtt", strict=True)

        if args.tz:
            print("→ tz")
            r = await request(c, {
                "op": "set_time",
                "enabled": True,
                "server": args.ntp_server,
                "timezone": args.tz,
            })
            print(" ", r)
            _ensure_ok(r, "set_time", strict=True)

        if api_token is not None:
            print("→ api_token")
            r = await request(c, {"op": "set_api_token", "api_token": api_token})
            print(" ", r)
            _ensure_ok(r, "set_api_token", strict=True)

        if args.ble_passkey is not None:
            print("→ ble_passkey")
            r = await request(c, {"op": "set_ble", "passkey": args.ble_passkey})
            print(" ", r)
            _ensure_ok(r, "set_ble", strict=True)

        if args.reboot:
            print("→ reboot")
            r = await request(c, {"op": "reboot"})
            print(" ", r)
            _ensure_ok(r, "reboot", strict=True)

        print("Provisionado.")
    return 0


async def cmd_cmd(args: argparse.Namespace) -> int:
    payload = json.loads(args.payload)
    if not isinstance(payload, dict):
        raise ValueError("El payload debe ser un objeto JSON")
    dev = await pick_device(args.name)
    async with BleakClient(dev) as c:
        r = await request(c, payload)
        print(json.dumps(r, indent=2, ensure_ascii=False))
        _ensure_ok(r, str(payload.get("op", "cmd")))
    return 0


# ---------------------------------------------------------------------------
# Entry
# ---------------------------------------------------------------------------
def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    sub = p.add_subparsers(dest="cmd", required=True)

    sp = sub.add_parser("scan", help="Buscar nodos cercanos")
    sp.add_argument("--timeout", type=float, default=5.0)
    sp.set_defaults(func=cmd_scan)

    sp = sub.add_parser("info", help="Pedir información a un nodo")
    sp.add_argument("--name", required=False)
    sp.set_defaults(func=cmd_info)

    sp = sub.add_parser("scan-wifi", help="Pedir al nodo que escanee WiFi")
    sp.add_argument("--name", required=False)
    sp.set_defaults(func=cmd_scan_wifi)

    sp = sub.add_parser("provision", help="Provisionar todo de una vez")
    sp.add_argument("--name", required=False)
    sp.add_argument("--hostname")
    sp.add_argument("--ssid")
    sp.add_argument("--password", default=None, help="Contraseña WiFi (usa '-' para prompt o AUTOROLLER_WIFI_PASS)")
    sp.add_argument("--mqtt-host")
    sp.add_argument("--mqtt-port", type=int, default=1883)
    sp.add_argument("--mqtt-user")
    sp.add_argument("--mqtt-password", default=None, help="Contraseña MQTT (usa '-' para prompt o AUTOROLLER_MQTT_PASS)")
    sp.add_argument("--mqtt-base", default="autoroller")
    sp.add_argument("--mqtt-tls", action="store_true", help="Activar TLS en MQTT")
    sp.add_argument("--ntp-server", default="pool.ntp.org")
    sp.add_argument("--tz", help="Zona POSIX, p.ej. CET-1CEST,M3.5.0/2,M10.5.0/3")
    sp.add_argument("--api-token", default=None, help="Token HTTP API (usa '-' para prompt o AUTOROLLER_API_TOKEN)")
    sp.add_argument("--ble-passkey", type=int, default=None, help="PIN BLE: 0 o 100000..999999")
    sp.add_argument("--reboot", action="store_true", help="Reiniciar el nodo al terminar")
    sp.set_defaults(func=cmd_provision)

    sp = sub.add_parser("cmd", help="Enviar un JSON arbitrario")
    sp.add_argument("--name", required=False)
    sp.add_argument("payload", help='JSON, p.ej. \'{"op":"control","action":"open"}\'')
    sp.set_defaults(func=cmd_cmd)

    return p


def main(argv: Optional[list[str]] = None) -> int:
    if not _BLEAK_AVAILABLE:
        sys.stderr.write("Falta dependencia: pip install bleak\n")
        return 1

    args = build_parser().parse_args(argv)
    try:
        return asyncio.run(args.func(args))
    except (RuntimeError, ValueError, BleakError, json.JSONDecodeError, asyncio.TimeoutError, TimeoutError) as e:
        print(f"Error: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
