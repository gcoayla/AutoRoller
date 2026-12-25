# Solución de problemas

Síntomas más comunes en **AutoRoller v1.2.0** y cómo resolverlos. Si el
problema persiste, abre un issue adjuntando: log serie completo (`115200`),
foto del cableado y salida de `GET /api/status` (incluye `fw` y `hw_*`).

## La cadena patina en la rueda dentada

- **Cadena mal identificada (`6.0 mm` vs `6.1 mm`)**: imprime primero la galga
  [`calibration_chain_gauge.stl`](../3d-models/stl/calibration_chain_gauge.stl)
  para comprobar diámetro y paso exactos. Muchas cadenas EU/IKEA son `4.5 / 6.1 mm`
  y necesitan `bead_wheel_4.5mm_eu61_nema17.stl`.
- **Holgura excesiva**: en `3d-models/bead_wheel.scad` baja `clearance` de
  `0.25` a `0.15`, regenera y reimprime.
- **Tapa mal cerrada o falta de tensión**: aprieta los 4 `M3 × 8 mm` de
  `cover_*.stl` e instala el tensor inferior [`chain_tensioner.stl`](../3d-models/stl/chain_tensioner.stl).

## La cadena se atasca / no avanza

- **`clearance` demasiado justo**: súbelo a `0.35 mm` en `bead_wheel.scad`.
- **Garganta entre bolitas (`groove_w`) estrecha**: ajústala `±0.2 mm`.
- **Prisionero flojo o sin tuerca cautiva**: comprueba que colocaste la tuerca
  hexagonal M3 dentro del collarín y apretaste el `M3 × 6 mm` sobre el plano
  D-flat del eje a través del puerto superior de `Ø4.6 mm`.
- **Cadena mal enrutada**: entra por una ranura tangente inferior, rodea la
  rueda y sale por la otra sin cruzarse.

## La cortina sube/baja al revés

- Activa **"Invertir dirección"** (`invert_direction: true`) desde la web, BLE o
  app móvil. No necesitas recablear el motor (ideal si cambias el montaje de
  lado izquierdo a derecho).

## La posición se desincroniza con el tiempo

- Recalibra manualmente: sube al tope → **"Marcar arriba 0%"**
  (`POST /api/set-here?value=0`), baja al tope → **"Marcar abajo 100%"**
  (`POST /api/set-max-here`).
- Define **límites de seguridad** (`limit_open = 5`, `limit_close = 95`) para
  no golpear los topes reales ni forzar el deslizamiento de la cadena.
- Reduce `max_speed_hz` (en STEP/DIR o 28BYJ-48) para mejorar el agarre.
- En motores **DC sin encoder** (`esp32dev_dc`), la posición es una estimación
  virtual basada en PWM/tiempo; añade encoder (`-DDC_USE_ENCODER=1`) o
  recalibra periódicamente.

## El motor llega al tope y hace "click click"

Es normal cuando el motor sigue empujando contra el tope físico de la cadena
sin detección de final. Opciones:

- **Recomendada**: calibra manualmente y fija márgenes conservadores
  (`limit_open = 5 %`, `limit_close = 95 %`).
- **StallGuard4 automático**: **solo disponible con TMC2209** (pin `DIAG`
  cableado y compilado con `-DENDSTOP_STALLGUARD=1`). **El TMC2208 NO tiene
  StallGuard.** Ten en cuenta que en cadenas de baja fricción la rueda puede
  patinar antes de alcanzar el umbral de stall.
- **Finales de carrera físicos**: compila con `-DENDSTOP_SWITCH_NO=1` o
  `ENDSTOP_SWITCH_NC=1` (ver apartado de endstops abajo).

## El módulo se cae del marco

- **VHB**: limpia el marco con alcohol isopropílico, presiona 30 s y **espera
  mínimo 1 hora** antes de cargar el módulo.
- **Superficie texturizada (gotelé, papel)**: usa `mounting_bracket_screw.stl`
  (tornillos M4) o el sargento sin taladros `mounting_bracket_clamp.stl`
  (mordaza `12–28 mm`, perno `M4 × 25`).

## El nodo no aparece en mi WiFi / reinicios `Brownout`

1. Revisa si aparece el AP cautivo `autoroller-xxxx` (minúsculas) o el nodo BLE
   `AutoRoller-xxxx`.
2. El ESP32 solo soporta **WiFi 2.4 GHz** (no 5 GHz).
3. Si el monitor serie muestra `Brownout detector triggered`, la fuente USB o el
   buck no entregan corriente suficiente: revisa que el **buck Mini-360 /
   MP1584EN** esté ajustado a **`5.0 V`** (no uses nunca un `AMS1117` de 12 V a
   5 V: se sobrecalienta y corta por protección térmica).

## El motor vibra pero no gira

- Revisa las dos masas del driver (`GND_LOG` y `GND_PWR`) unidas en un punto
  común con el ESP32 y la fuente, y el condensador `100 µF / 25–35 V` en `VMOT`.
- Verifica que **`VIO`** esté alimentado a **`3.3 V`** (no 5 V).
- Sube `Vref` ligeramente (para TMC2209/2208 con `Rsense = 0.11 Ω`:
  `Vref ≈ I_RMS × 1.41`; empieza en `0.70–0.80 V`, sube hacia `0.90 V` para
  estores pesados).
- Comprueba continuidad de las 2 bobinas: par A → `1A/1B`, par B → `2A/2B`.

## Endstops no detectan o no dejan moverse

- **Pull-up obligatorio en ESP32 clásico**: en DevKit v1 y Wemos D1 Mini,
  `GPIO 34` y `GPIO 35` son *input-only* **sin resistencias pull-up internas**.
  Si usas `ENDSTOP_SWITCH_NO` (activo en bajo), instala **resistencias externas
  de 10 kΩ a `3.3 V`** en ambos pines; sin ellas los pines quedan flotando.
- Si el motor no arranca porque cree que está en el tope, desactiva **"Usar
  finales de carrera / StallGuard"** en config, mueve el estor fuera del
  switch, revisa la lógica (`NO` vs `NC`) y vuelve a activarlo.

## El nodo se queda en `calibrating` o pasa a `fault`

- `Auto-calibrar` (`POST /api/calibrate`) solo funciona con finales de carrera
  habilitados o **TMC2209 StallGuard4** (`ENDSTOP_STALLGUARD`). Si no los
  tienes, usa calibración manual (**Marcar arriba 0%** / **Marcar abajo 100%**).
- La rutina tiene un *timeout* de `90 s`; si no detecta el tope pasa a `fault`.
  Puedes abortarla en cualquier momento con **■ Parar** (`POST /api/stop`).

## Pierde la posición tras un corte de luz

- En v1.2.0 el firmware guarda la posición en NVS **inmediatamente al detenerse**
  y periódicamente **cada `15 s`** durante un movimiento largo. Si se corta la
  luz en mitad de un desplazamiento, puedes perder hasta 15 s de recorrido;
  recalibra desde la UI/app si notas desfase.

## `401 Unauthorized`, `429` o WebSocket cerrado (`1008`)

- Tienes un `api_token` configurado. En la web pulsa **Token**; en CLI/scripts
  usa `X-AutoRoller-Token: <token>` (o `AUTOROLLER_TOKEN`); en WebSocket usa
  `?token=<token>` o envía `{"auth":"<token>"}` en los primeros `5 s`.
- Si recibes `429 Too Many Requests`, el rate-limiter bloqueó tu IP durante
  `30 s` tras `10` fallos en `60 s` (revisa la cabecera `Retry-After`).
- `GET /up`, `/down`, `/stop` devuelven `404` porque están desactivados por
  defecto en v1.2.0 (usa `POST /api/open`, `/api/close`, `/api/stop`).

## MQTT no conecta o Home Assistant no ve la cortina

1. Verifica el broker con `mosquitto_pub` / `mosquitto_sub` y revisa usuario,
   contraseña y ACLs (incluye permiso de escritura en
   `homeassistant/cover/<hostname>/config`).
2. Si activaste `mqtt_tls`, comprueba que el puerto sea `8883` y que el broker
   tenga TLS activo.
3. Mira los códigos de `PubSubClient` en el log serie (`-2` = red/host
   inalcanzable, `5` = credenciales rechazadas).
4. Recuerda que Home Assistant usa `100` = abierta y AutoRoller `0` = abierta:
   el auto-discovery nativo ya aplica `100 - percent`, no dupliques el
   inversor si no usas YAML manual.

## Ruido excesivo del motor

- Usa **TMC2209** (o TMC2208 si no necesitas StallGuard) en lugar de A4988 o
  DRV8825.
- Verifica que `MS1` y `MS2` estén en `HIGH` (1/16 microstep, StealthChop).
- En **ESP32-C3 / XIAO C3**, fija los puentes `MS1`/`MS2` físicamente en el
  módulo driver (`PIN_MS*` están en `-1`).
- Ajusta `max_speed_hz` y `accel_hz_per_s` para evitar resonancias en el rango
  de tu estor.

## El portal cautivo no aparece

- Busca el AP en **minúsculas**: `autoroller-xxxx`.
- Si compilaste con `AUTOROLLER_AP_AUTO_PASSWORD`, consulta la contraseña
  `AR-xxxxxxxx` en el monitor serie.
- En Android desactiva temporalmente "WiFi inteligente / cambiar a datos" y
  abre `http://192.168.4.1` manualmente.

## Reset y recuperación

- **Mantener `UP + DOWN` ≥ 800 ms**: fuerza el portal cautivo WiFi **sin borrar
  NVS** (si nadie se conecta al AP en `120 s` y había un SSID guardado, vuelve
  a intentar conectar a tu router).
- **"Olvidar WiFi" / `POST /api/forget-wifi`**: borra solo las credenciales
  WiFi de NVS y abre el portal.
- **"Reset de fábrica" / `POST /api/factory-reset`**: borra toda la NVS y
  reinicia (vía BLE también ejecuta `deleteAllBonds()`).
- **Si olvidaste el `api_token` y no tienes acceso BLE**: borra la Flash
  completa desde PlatformIO (`pio run -e <entorno> -t erase`) y vuelve a subir
  firmware + LittleFS (`upload` y `uploadfs`). *No existe ningún comando serie
  `prefs.clear()` en el firmware.*
