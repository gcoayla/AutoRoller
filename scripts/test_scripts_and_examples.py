"""Unit and static checks for scripts/, examples/, companion/, and mobile/assets/."""

from __future__ import annotations

import importlib.util
import ipaddress
import json
import py_compile
import re
import sys
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

import pytest

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS_DIR = ROOT / "scripts"
EXAMPLES_DIR = ROOT / "examples"
COMPANION_HTML = ROOT / "companion" / "index.html"
ASSETS_DIR = ROOT / "mobile" / "assets"


def _load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod


ble_provision = _load_module("ar_ble_provision", SCRIPTS_DIR / "ble_provision.py")
control = _load_module("ar_control", SCRIPTS_DIR / "control.py")
discover = _load_module("ar_discover", SCRIPTS_DIR / "discover.py")
provision = _load_module("ar_provision", SCRIPTS_DIR / "provision.py")
voice_bridge = _load_module("ar_voice_bridge", EXAMPLES_DIR / "voice-bridge.py")


# ---------------------------------------------------------------------------
# 1. Syntax checks
# ---------------------------------------------------------------------------
@pytest.mark.parametrize(
    "path",
    [
        SCRIPTS_DIR / "ble_provision.py",
        SCRIPTS_DIR / "control.py",
        SCRIPTS_DIR / "discover.py",
        SCRIPTS_DIR / "provision.py",
        EXAMPLES_DIR / "voice-bridge.py",
    ],
)
def test_python_compiles(path: Path) -> None:
    py_compile.compile(str(path), doraise=True)


# ---------------------------------------------------------------------------
# 2. voice-bridge.py intent parser & MQTT v2 contract
# ---------------------------------------------------------------------------
@pytest.mark.parametrize(
    "phrase,expected",
    [
        ("pon la cortina para dormir", ("noop", None, None)),
        ("abre el salón", ("open", "", "autoroller-salon")),
        ("sube la cortina de la cocina", ("open", "", "autoroller-cocina")),
        ("baja la habitación", ("close", "", "autoroller-habitacion")),
        ("para el dormitorio", ("stop", "", "autoroller-dormitorio")),
        ("detén el salón", ("stop", "", "autoroller-salon")),
        ("frena la cocina", ("stop", "", "autoroller-cocina")),
        ("calibra el salón", ("noop", None, "autoroller-salon")),
        ("sube la cortina", ("open", "", None)),
        ("para la cortina", ("stop", "", None)),
        ("pon el salón a la mitad", ("set", "50", "autoroller-salon")),
        ("pon el salón a cero", ("set", "0", "autoroller-salon")),
        ("baja la cocina al veinticinco por ciento", ("set", "25", "autoroller-cocina")),
        ("pon el dormitorio al setenta y cinco por ciento", ("set", "75", "autoroller-dormitorio")),
        ("pon la cortina del salón al 35 por ciento", ("set", "35", "autoroller-salon")),
        ("baja el salón al 120%", ("set", "100", "autoroller-salon")),
    ],
)
def test_voice_bridge_parse(phrase: str, expected: tuple) -> None:
    assert voice_bridge.parse(phrase) == expected


def test_voice_bridge_uses_paho_v2_and_wait_for_publish() -> None:
    src = (EXAMPLES_DIR / "voice-bridge.py").read_text(encoding="utf-8")
    assert "CallbackAPIVersion.VERSION2" in src
    assert "loop_start()" in src
    assert "wait_for_publish" in src
    assert "192.168.1.10" not in src.split("def ", 1)[1]  # no hardcoded broker in runtime code


def test_voice_bridge_missing_room_returns_nonzero(capsys) -> None:
    rc = voice_bridge.main(["--dry-run", "abre la cortina"])
    assert rc == 1
    assert "habitación" in capsys.readouterr().err


# ---------------------------------------------------------------------------
# 3. discover.py IPv4/IPv6 + SSRF guard + ANSI sanitization
# ---------------------------------------------------------------------------
def test_discover_parse_ip_v4_and_v6() -> None:
    v4 = discover.parse_ip(bytes([192, 168, 1, 42]))
    assert v4 == ipaddress.IPv4Address("192.168.1.42")
    assert discover.format_url(v4, 80) == "http://192.168.1.42:80"

    v6 = discover.parse_ip(ipaddress.IPv6Address("fe80::1").packed)
    assert v6 == ipaddress.IPv6Address("fe80::1")
    assert discover.format_url(v6, 8080) == "http://[fe80::1]:8080"

    assert discover.parse_ip(b"bad") is None


@pytest.mark.parametrize(
    "addr,allowed",
    [
        ("192.168.1.10", True),
        ("10.0.0.5", True),
        ("172.16.4.2", True),
        ("169.254.1.2", True),
        ("fe80::1", True),
        ("8.8.8.8", False),
        ("93.184.216.34", False),
        ("127.0.0.1", False),
        ("::1", False),
        ("0.0.0.0", False),
        ("224.0.0.251", False),
    ],
)
def test_discover_ssrf_guard(addr: str, allowed: bool) -> None:
    assert discover.is_safe_lan_ip(ipaddress.ip_address(addr)) is allowed


def test_discover_sanitize_ansi_and_control() -> None:
    raw = "\x1b[31mAutoRoller\x1b[0m\r\n\x07-salon"
    assert discover.sanitize_text(raw) == "AutoRoller-salon"


def test_discover_fetch_status_disables_redirects_and_caps_size() -> None:
    fake_resp = MagicMock()
    fake_resp.status_code = 200
    fake_resp.iter_content.return_value = [b"x" * (discover.MAX_RESPONSE_BYTES + 10)]
    fake_resp.__enter__.return_value = fake_resp
    fake_resp.__exit__.return_value = False

    with patch.object(discover.requests, "get", return_value=fake_resp) as mock_get:
        res = discover.fetch_status("http://192.168.1.20:80")
        assert res == {}
        assert mock_get.call_args.kwargs["allow_redirects"] is False


# ---------------------------------------------------------------------------
# 4. provision.py redaction & validation
# ---------------------------------------------------------------------------
def test_provision_redacts_secrets() -> None:
    cfg = {
        "wifi_ssid": "Home",
        "wifi_password": "super-secret-wifi",
        "mqtt_host": "192.168.1.10",
        "mqtt_password": "super-secret-mqtt",
        "api_token": "tok-123456",
        "ble_passkey": 654321,
        "hostname": "autoroller-salon",
    }
    red = provision.redact_config(cfg)
    assert red["wifi_ssid"] == "Home"
    assert red["mqtt_host"] == "192.168.1.10"
    assert red["hostname"] == "autoroller-salon"
    assert red["wifi_password"] == "<redacted>"
    assert red["mqtt_password"] == "<redacted>"
    assert red["api_token"] == "<redacted>"
    assert red["ble_passkey"] == "<redacted>"

    red_empty = provision.redact_config({"wifi_password": "", "ble_passkey": 0})
    assert red_empty["wifi_password"] == ""
    assert red_empty["ble_passkey"] == 0


def test_provision_passkey_validation() -> None:
    assert provision.validate_passkey(0) == 0
    assert provision.validate_passkey(100000) == 100000
    assert provision.validate_passkey(999999) == 999999
    with pytest.raises(Exception):
        provision.validate_passkey(12345)
    with pytest.raises(Exception):
        provision.validate_passkey(1000000)


# ---------------------------------------------------------------------------
# 5. control.py URL & range validation
# ---------------------------------------------------------------------------
def test_control_url_normalization() -> None:
    assert control.normalize_base_url("autoroller-salon.local/") == "http://autoroller-salon.local"
    assert control.normalize_base_url("http://192.168.1.5/") == "http://192.168.1.5"
    assert control.normalize_base_url("https://roller.lan///") == "https://roller.lan"
    with pytest.raises(ValueError):
        control.normalize_base_url("   ")


def test_control_percent_validation() -> None:
    assert control.parse_percent("0") == 0
    assert control.parse_percent("50") == 50
    assert control.parse_percent("100") == 100
    for bad in ("-1", "101", "abc"):
        with pytest.raises(Exception):
            control.parse_percent(bad)


def test_control_auth_headers() -> None:
    assert control.build_headers(None) == {}
    assert control.build_headers("my-tok") == {"X-AutoRoller-Token": "my-tok"}


# ---------------------------------------------------------------------------
# 6. ble_provision.py chunking & UUID filtering
# ---------------------------------------------------------------------------
def test_ble_provision_chunking_and_uuid_filter() -> None:
    payload = {"op": "set_wifi", "ssid": "MiRedWiFiLarga", "password": "A" * 45}
    chunks = ble_provision.chunk_payload(payload, mtu=23)
    assert all(len(c) <= 20 for c in chunks)
    reassembled = b"".join(chunks)
    assert reassembled.endswith(b"\n")
    assert json.loads(reassembled.decode("utf-8")) == payload

    chunks_big = ble_provision.chunk_payload(payload, mtu=247)
    assert len(chunks_big) == 1
    assert chunks_big[0].endswith(b"\n")

    adv_ok = SimpleNamespace(service_uuids=[ble_provision.SVC_UUID.upper()])
    adv_bad = SimpleNamespace(service_uuids=["0000180f-0000-1000-8000-00805f9b34fb"])
    assert ble_provision._matches_service(adv_ok) is True
    assert ble_provision._matches_service(adv_bad) is False


# ---------------------------------------------------------------------------
# 7. examples/node-red-flow.json
# ---------------------------------------------------------------------------
def test_node_red_flow_valid_and_has_auth_and_error_handling() -> None:
    data = json.loads((EXAMPLES_DIR / "node-red-flow.json").read_text(encoding="utf-8"))
    assert isinstance(data, list)
    types = {n["type"] for n in data}
    assert {"tab", "function", "http request", "catch", "debug"}.issubset(types)

    fn_nodes = [n for n in data if n["type"] == "function"]
    assert any(
        "X-AutoRoller-Token" in n.get("func", "") and "AUTOROLLER_TOKEN" in n.get("func", "")
        for n in fn_nodes
    )

    urls = {n["url"] for n in data if n["type"] == "http request"}
    assert "http://autoroller-salon.local/api/open" in urls
    assert "http://autoroller-salon.local/api/close" in urls
    assert "http://autoroller-salon.local/api/stop" in urls
    assert "http://autoroller-salon.local/api/set?value=50" in urls
    assert "http://autoroller-salon.local/api/status" in urls


# ---------------------------------------------------------------------------
# 8. examples/home-assistant.yaml
# ---------------------------------------------------------------------------
def test_home_assistant_yaml_contract() -> None:
    raw = (EXAMPLES_DIR / "home-assistant.yaml").read_text(encoding="utf-8")

    # Optional strict YAML parse if PyYAML is installed.
    try:
        import yaml  # type: ignore
        parsed = yaml.safe_load(raw)
        cover = parsed["mqtt"]["cover"][0]
        assert cover["position_template"] == "{{ 100 - (value_json.percent | int(0)) }}"
        assert cover["set_position_template"] == "{{ 100 - (position | int(0)) }}"
        assert cover["command_topic"] == "autoroller/autoroller-salon/cmd/command"
        assert cover["payload_open"] == "OPEN"
        assert cover["payload_close"] == "CLOSE"
        assert cover["payload_stop"] == "STOP"
        assert "state_topic" in cover and "value_template" in cover
        assert "triggers" in parsed["automation"][0]
        assert "actions" in parsed["automation"][0]
    except ImportError:
        pass

    # Structural assertions run regardless of PyYAML availability.
    assert "{{ 100 - (value_json.percent | int(0)) }}" in raw
    assert "{{ 100 - (position | int(0)) }}" in raw
    assert 'command_topic: "autoroller/autoroller-salon/cmd/command"' in raw
    assert 'payload_open: "OPEN"' in raw
    assert 'payload_close: "CLOSE"' in raw
    assert 'payload_stop: "STOP"' in raw
    assert 'state_topic: "autoroller/autoroller-salon/state"' in raw
    assert "value_template:" in raw
    assert re.search(r"^\s*triggers:\s*$", raw, re.MULTILINE)
    assert re.search(r"^\s*actions:\s*$", raw, re.MULTILINE)
    assert "action: cover.open_cover" in raw
    assert "mqtt_tls" in raw


# ---------------------------------------------------------------------------
# 9. companion/index.html XSS & BLE hardening
# ---------------------------------------------------------------------------
def test_companion_html_no_innerhtml_and_hardened_ble() -> None:
    html = COMPANION_HTML.read_text(encoding="utf-8")
    assert "innerHTML" not in html
    assert "outerHTML" not in html
    assert "document.write" not in html
    assert "Content-Security-Policy" in html
    assert "document.createElement" in html
    assert "textContent" in html
    assert "clearTimeout(" in html
    assert "pending.indexOf(entry)" in html
    assert "BLE_CHUNK_BYTES = 20" in html
    assert "stream: true" in html
    assert '{ op: "calibrate" }' in html
    assert 'action: "set_here"' in html
    assert 'action: "set_max_here"' in html
    assert 'op: "set_limits"' in html
    assert 'op: "set_ble"' in html
    assert 'op: "set_api_token"' in html
    assert "mqtt_tls" in html
    assert "hold_torque" in html
    assert "led_brightness" in html
    assert "14000" in html


# ---------------------------------------------------------------------------
# 10. mobile/assets/ PNG verification
# ---------------------------------------------------------------------------
@pytest.mark.parametrize(
    "filename,expected_size",
    [
        ("icon.png", (1024, 1024)),
        ("adaptive-icon.png", (1024, 1024)),
        ("splash.png", (1242, 2436)),
        ("favicon.png", (48, 48)),
    ],
)
def test_mobile_png_assets(filename: str, expected_size: tuple[int, int]) -> None:
    from PIL import Image

    path = ASSETS_DIR / filename
    assert path.is_file(), f"Missing asset: {path}"
    with Image.open(path) as img:
        assert img.format == "PNG"
        assert img.size == expected_size
