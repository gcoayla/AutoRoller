# Companion app — Web Bluetooth

Página HTML autocontenida ([`index.html`](index.html)) que habla con un nodo
**AutoRoller v1.2.0** por **BLE GATT** desde el navegador. Útil para la primera
puesta en marcha, reconfiguración sin WiFi, calibración manual y control de
respaldo.

## Cómo usarla (recomendado: `localhost` o HTTPS)

La opción más fiable y coherente en todos los sistemas operativos es servirla
localmente por **`http://localhost`**:

```bash
python3 -m http.server -d companion 8080
```

Después abre **`http://localhost:8080`** en **Chrome o Edge** (escritorio o
Android).

> También puedes alojarla con **HTTPS** (por ejemplo, GitHub Pages en la
> carpeta `companion/`). Aunque Chrome de escritorio suele permitir Web
> Bluetooth en `file://`, algunos sistemas operativos o políticas bloquean
> `file://`; **`localhost` o HTTPS** es la vía recomendada. Web Bluetooth **no**
> funciona en `http://192.168.x.x`.

## Funcionalidades disponibles (v1.2.0)

1. **Estado en vivo**: posición (%), estado, IP WiFi, SSID, estado de
   calibración y hardware detectado (`hw_board` / `hw_driver`).
2. **Control y calibración**:
   - Botones **▲ Subir**, **■ Parar**, **▼ Bajar**, **Calibrar** y slider `0–100 %`.
   - Calibración manual: **"Marcar arriba (0%)"** (`set_here`) y
     **"Marcar abajo (100%)"** (`set_max_here`).
3. **WiFi y nombre**: escaneo de redes 2.4 GHz, SSID, contraseña (vacía = no
   sobrescribir si ya existe) y `hostname` mDNS.
4. **MQTT (opcional)**: activar/desactivar, **TLS (`mqtt_tls`)**, host, puerto,
   topic base, usuario y contraseña (vacía = conservar).
5. **Límites y hardware**: `limit_open` / `limit_close`, tipo de mecanismo
   (`chain_puller` / `in_tube`), `hold_torque` y **brillo LED** (`0–255`,
   `0` = modo noche).
6. **Seguridad**:
   - **API Token HTTP** (`set_api_token`): campo de solo escritura (nunca se lee
     en claro desde el nodo).
   - **Política BLE** (`0..3`) y **Passkey BLE** (`0` o `100000..999999`):
     muestra aviso de reinicio cuando se modifica el passkey.
7. **Hora / NTP**: servidor NTP y zona horaria POSIX.
8. **Mantenimiento**: reiniciar nodo, apagar BLE o **Reset de fábrica**
   (borra NVS y *bonds* BLE).

## Compatibilidad de navegadores

| Navegador | Soporte | Notas |
| --- | --- | --- |
| Chrome (escritorio) | ✅ | Recomendado |
| Edge (escritorio) | ✅ | Mismo motor Chromium |
| Chrome Android | ✅ | Requiere permisos Bluetooth |
| Safari iOS / iPadOS | ❌ | Apple no soporta Web Bluetooth |
| Firefox | ❌ | No soporta Web Bluetooth |

En iOS/iPadOS usa la app móvil o el portal cautivo WiFi (`autoroller-xxxx`);
desde PC/Mac sin Chrome puedes usar `scripts/ble_provision.py` (`bleak`).

## Seguridad y endurecimiento

- **Política CSP estricta** en `<meta http-equiv="Content-Security-Policy">`
  (`default-src 'none'`, `connect-src 'none'`, `base-uri 'none'`,
  `form-action 'none'`): la página no realiza ninguna petición de red externa.
- **Protección XSS**: toda información recibida del dispositivo o de redes WiFi
  (SSID, estado, logs, JSON de `info`) se inserta exclusivamente con
  **`textContent`**, nunca mediante `innerHTML`.
- **Secretos de solo escritura**: `api_token`, contraseñas y `ble_passkey` no
  se muestran en claro (el nodo solo informa si están configurados).
- **Framing `\n` bidireccional**: fragmenta comandos según el MTU efectivo y
  reensambla respuestas terminadas en `\n`.
