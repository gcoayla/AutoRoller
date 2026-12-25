# Cableado y montaje

Guía paso a paso para montar un nodo **AutoRoller v1.2.0** desde cero. Tiempo
estimado: **60–90 minutos** la primera vez, **20–30 minutos** las siguientes.

## Esquema general — NEMA 17 + TMC2209 / TMC2208 (recomendado)

> **Seguridad**: el **fusible de 1.5 A va EN SERIE** inmediatamente después del
> positivo (`+12 V`) del jack de entrada y **ANTES** de bifurcar hacia el buck y
> `VMOT` del driver. Nunca lo conectes en paralelo ni a las bobinas del motor.

```
┌──────────────────┐   +12 V   ┌──────────────────┐
│ Fuente 12 V/1-2A ├──────────►│  Fusible 1.5 A   │ (en serie, 5×20 mm)
│  (barril 5.5×2.1)│           │    (en línea)    │
└────────┬─────────┘           └────────┬─────────┘
         │ GND                          │ +12 V protegido
         │                  ┌───────────┴────────────┐
         │                  ▼                        ▼
         │        ┌──────────────────┐     ┌──────────────────┐
         │        │ Buck 12 V → 5 V  │     │  TMC2209 (o 2208)│
         │        │ Mini-360 / MP1584│     │  VMOT ◄── +12 V  │
         │        └─────────┬────────┘     │   ├──[100µF/25V]─┼─ GND (pegado a VMOT)
         │                  │ 5.0 V        │  GND_PWR         │
         │                  ▼              │  VIO  ◄── 3.3 V  │ (¡NO 5 V!)
         │        ┌──────────────────┐     │  GND_LOG         │
         │        │ ESP32 DevKit v1  │     │                  │
         └───────►│ GND     VIN (5V) │     │  1A/1B · 2A/2B   │
       (punto     │         3V3 ─────┼────►│  (bobinas motor) ├────► NEMA 17 (4 hilos)
       único GND) │                  │     │                  │        │ eje 5 mm
                  │ GPIO26 ──STEP───►│────►│ STEP             │    ┌───▼────┐
                  │ GPIO27 ──DIR────►│────►│ DIR              │    │ Rueda  │
                  │ GPIO14 ──EN─────►│────►│ EN  (activo LOW) │    │dentada │
                  │ GPIO25 ──MS1────►│────►│ MS1 (HIGH)       │    └───┬────┘
                  │ GPIO33 ──MS2────►│────►│ MS2 (HIGH)       │        │
                  │ GPIO36 ◄─DIAG────┤◄────┤ DIAG (solo 2209) │    cadena de
                  │ GPIO18 ◄─Btn ↑   │     └──────────────────┘    bolitas del estor
                  │ GPIO19 ◄─Btn ↓   │
                  │ GPIO23 ──[330Ω]─►│────► WS2812B DATA (5 V / GND)
                  └──────────────────┘
```

Notas clave de este esquema:

- Une `GND` de la fuente, `GND` del buck, `GND` del ESP32, `GND_LOG` y `GND_PWR`
  del driver en un **único punto común**.
- **Alimenta `VIO` con `3.3 V`** (desde el pin `3V3` del ESP32), **nunca con 5 V**,
  para mantener el nivel lógico seguro para los GPIO.
- El **condensador de `100 µF / 25–35 V`** debe ir soldado lo más cerca posible
  entre `VMOT` y `GND_PWR` del driver.
- Añade una **resistencia de `330 Ω` en serie** en la línea `DATA` del WS2812B.
- El pin `DIAG` hacia `GPIO 36` solo aplica con **TMC2209** (StallGuard4) y el
  perfil `-DENDSTOP_STALLGUARD=1`. **El TMC2208 no tiene StallGuard.**
- Si usas **A4988** o **DRV8825**, conecta también `GPIO 32 → MS3` (el firmware
  configura 1/16 por defecto: `H/H/H` en A4988, `L/L/H` en DRV8825). En
  ESP32-C3 / XIAO C3, fija `MS1`/`MS2` con puentes físicos en la placa del
  driver porque `PIN_MS* = -1`.

---

## Esquemas alternativos (v1.2.0)

### 28BYJ-48 (5 V) + ULN2003 (opción económica)

Compila con `-e esp32dev_28byj48` o `-e esp32c3_28byj48`:

```
Fuente 5 V / 2 A ──► [Fusible 1.5 A en serie] ──┬──► ESP32 (5V/VIN)
                                                └──► ULN2003 (+)  (5 V)
GND común ──────────────────────────────────────────► ESP32 (GND) y ULN2003 (-)

ESP32 DevKit v1 (o ESP32-C3)          Placa ULN2003
  GPIO 26 (C3: GPIO 4) ──────────────► IN1
  GPIO 27 (C3: GPIO 5) ──────────────► IN2
  GPIO 14 (C3: GPIO 6) ──────────────► IN3
  GPIO 25 (C3: GPIO 20) ─────────────► IN4
  Conector blanco 5 hilos ───────────► Motor 28BYJ-48
```

> Si tu 28BYJ-48 es de **12 V**, alimenta la placa ULN2003 desde los `+12 V` (tras
> el fusible) y usa un buck **Mini-360 / MP1584EN** para dar `5.0 V` al ESP32.
> **No alimentes el motor de 5 V con 12 V.**

### Motor DC con reductora (JGA25-370) + TB6612FNG / DRV8833 / L298N

Compila con `-e esp32dev_dc` (recomendado **TB6612FNG** o **DRV8833** frente al
ineficiente L298N):

```
Fuente 12 V ──► [Fusible 1.5 A] ──┬──► Buck 12→5 V ──► ESP32 (VIN)
                                  └──► VM del puente H (+ 100 µF a GND)
ESP32 3V3 ───────────────────────────► VCC lógico (y STBY en TB6612FNG = HIGH)

ESP32 DevKit v1      TB6612FNG (canal A)     L298N (retirar jumper ENA)
  GPIO 26 ──────────► AIN1                   IN1
  GPIO 27 ──────────► AIN2                   IN2
  GPIO 14 (PWM 20k) ► PWMA                   ENA
  GND común ────────► GND                    GND
                      A01 / A02 ──► Motor DC (OUT1 / OUT2)
```

> Si añades encoder (con `-DDC_USE_ENCODER=1`), conecta `ENC_A` a `GPIO 34` y
> `ENC_B` a `GPIO 35` con **pull-ups externas de 10 kΩ a 3.3 V** si las salidas
> son open-collector.

---

## Lista de comprobación previa

- [ ] Piezas impresas de [`docs/3d-printing.md`](3d-printing.md) (imprime primero [`calibration_chain_gauge.stl`](../3d-models/stl/calibration_chain_gauge.stl) para validar tu cadena).
- [ ] Componentes comprados de [`docs/hardware.md`](hardware.md).
- [ ] [PlatformIO](https://platformio.org/) instalado (recomendado).
- [ ] Multímetro a mano para ajustar el buck (`5.0 V`) y `Vref` del driver.

## Paso 1 — Ajustar buck y driver (`Vref`)

1. **Buck (12 V → 5 V)**: con el ESP32 **desconectado**, alimenta el buck con
   12 V y gira el potenciómetro hasta medir exactamente **`5.0 V`** a la salida.
   *(En Mini-360, gira con mucha suavidad; suele ser un ajuste sensible).*
2. **Driver TMC2209 / TMC2208** (motor **desconectado**):
   - Verifica el modo `STEP/DIR` (jumper/puente según el módulo).
   - Alimenta **solo** el lado lógico **`VIO` con `3.3 V`** (y `VMOT` si tu placa
     requiere referencia, pero **con el motor desconectado**).
   - Mide `Vref` entre el tornillo metálico del potenciómetro y `GND`.
   - Para **TMC2209 / TMC2208** con `Rsense = 0.11 Ω`:

     ```
     Vref ≈ I_RMS × 1.41
     ```

     | `Vref` medido | Corriente eficaz (`I_RMS`) | Uso recomendado                         |
     | ------------- | -------------------------- | --------------------------------------- |
     | **`0.70 V`**  | `~0.50 A RMS`              | Arranque seguro, estores ligeros/medios |
     | **`0.80 V`**  | `~0.57 A RMS`              | Estores estándar                        |
     | **`0.90 V`**  | `~0.64 A RMS`              | Estores pesados / blackout (NEMA 17 34 mm) |

   - *(Para **A4988** o **DRV8825**, consulta el valor de `Rsense` serigrafiado
     en tu PCB, ya que usan otra relación: A4988 `I_max = Vref / (8 × Rsense)`,
     DRV8825 `I_max = Vref × 2`.)*
3. **Apaga la alimentación** antes de conectar los 4 hilos del motor.
4. Identifica las dos bobinas del NEMA 17 con continuidad en el multímetro: un
   par va a `1A/1B` y el otro a `2A/2B`. **Nunca conectes/desconectes el motor
   con tensión.**

## Paso 2 — Finales de carrera opcionales

Si decides no usar calibración manual y compilas con `-DENDSTOP_SWITCH_NO=1` o
`-DENDSTOP_SWITCH_NC=1`:

- En **ESP32 DevKit v1 / D1 Mini**, `GPIO 34` (`TOP`) y `GPIO 35` (`BOTTOM`) son
  *input-only* **sin pull-up interno**: añade obligatoriamente una **resistencia
  externa de 10 kΩ entre cada GPIO y `3.3 V`** (interruptor NO a `GND`).
- Para NC activo en alto (`ENDSTOP_SWITCH_NC`), usa pull-down/pull-up externa
  según el circuito para evitar pines flotantes.

## Paso 3 — Flashear el firmware

Desde la carpeta `firmware/`:

```bash
cd firmware
# Ejemplo: ESP32 DevKit v1 + TMC2209 (default)
pio run -e esp32dev -t upload
pio run -e esp32dev -t uploadfs   # interfaz web embebida (LittleFS)
pio device monitor -b 115200
```

Para otros perfiles (`esp32dev_28byj48`, `esp32c3_28byj48`, `esp32s3`,
`esp32c3`, `esp32dev_a4988`, `esp32dev_drv8825`, `esp32dev_dc`, `d1_mini_esp32`,
`xiao_c3`), sustituye `-e <entorno>`. Ver tabla completa en
[`docs/configuration.md`](configuration.md).

En el primer arranque verás en el monitor serie (ejemplo en minúsculas):

```
AutoRoller v1.2.0 · arrancando...
  hw        = esp32-devkit / tmc2209 / led=ws2812 / btn=2-button / end=none
[WiFi] Arrancando portal cautivo...
[WiFi] AP="autoroller-a1b2" IP=192.168.4.1
[BLE] anunciando como "AutoRoller-a1b2" (auth=0)
```

> Fíjate en la diferencia exacta de mayúsculas: el **AP WiFi / hostname mDNS**
> por defecto va en minúsculas (`autoroller-xxxx`), mientras que el nombre
> **BLE** usa `AutoRoller-xxxx` (4 hex en minúscula con ceros a la izquierda).

## Paso 4 — Configuración inicial

### Vía A — Bluetooth (recomendada)

1. Abre [`companion/index.html`](../companion/README.md) en Chrome/Edge
   (recomendado servir con `python3 -m http.server -d companion 8080` y entrar
   a `http://localhost:8080`) o usa la app móvil `mobile/`.
2. Pulsa **"Conectar nodo"** y selecciona `AutoRoller-xxxx`.
3. Pulsa **"Buscar redes"**, elige tu red **2.4 GHz**, escribe la contraseña y
   guarda (opcional: hostname, MQTT TLS, NTP, límites, `api_token` y `ble_passkey`).

Detalles en [`docs/ble-provisioning.md`](ble-provisioning.md).

### Vía B — Portal cautivo WiFi

1. Conéctate a la red WiFi `autoroller-xxxx` (abierta por defecto salvo que
   hayas definido `AUTOROLLER_AP_PASSWORD` o `AUTOROLLER_AP_AUTO_PASSWORD` — ver
   [`docs/configuration.md`](configuration.md)).
2. Si no salta el portal automáticamente, abre `http://192.168.4.1`.
3. Configura SSID, contraseña, nombre mDNS (p. ej. `autoroller-salon`), MQTT y
   guarda. El nodo se conectará a tu WiFi y quedará accesible en
   `http://autoroller-salon.local`.

## Paso 5 — Montaje físico (carcasa + tapa plana + guía 360° + doble cola de milano)

1. **Valida tu cadena** con [`calibration_chain_gauge.stl`](../3d-models/stl/calibration_chain_gauge.stl) (4 pocillos con `+0.35 mm` y peines de 6 bolitas) y elige la rueda y guía `shroud_chain*.stl` correctas (ver [`docs/3d-printing.md`](3d-printing.md)).
2. **Montaje izquierdo o derecho**: comprueba por qué lado cae la cadena del estor. Puedes colgar el AutoRoller tanto a la **izquierda** como a la **derecha**; si el sentido queda invertido respecto a las flechas, activa **"Invertir dirección"** (`invert_direction: true`) en software en lugar de recablear bobinas.
3. **Inserta 4 insertos roscados M3 por calor** (**`Ø4.1 × 8.0 mm`**) en las 4 esquinas de `body_*.stl` (pared radial `>= 2.15 mm` en 360°).
4. **Prepara la tapa plana (`cover_*.stl`, `3.6 mm`)**:
   - Inserta [`led_diffuser.stl`](../3d-models/stl/led_diffuser.stl) **desde el interior (cara trasera)** hasta que la lengüeta elástica `Ø5.25 mm` encaje en la ventana frontal `Ø5.2 mm` (la copa colectora `ID 7.45 / OD 9.80 mm` admite **WS2812B 5050**, **5 mm DIP** y **3 mm DIP**).
   - Coloca las **2 tuercas hexagonales M3 (DIN 934)** en los alojamientos cautivos de la cara trasera (`±24.8 mm` para `shroud_chain10`/`shroud_chain3`, o `±27.5 mm` para `shroud_chain6`).
5. **Coloca la electrónica** en la bahía inferior del cuerpo:
   - Placa MCU: ESP32 DevKit, **ESP32-S3 DevKitC-1** (carcasa nativa `body_nema17_34mm_esp32_s3.stl` con ranura dual USB-C `26.0 mm`) o ESP32-C3 SuperMini.
   - Driver: bahía dedicada `StepStick` (`20×24 mm`), `ULN2003` ranurado X+Y, o bahía DC de `25.6 mm` interior (`TB6612`/`DRV8833`/`MX1508`).
   - Buck **Mini-360 o MP1584EN** (cuna dual anidada a `>= 25.9 mm`), condensador `100 µF / 35 V`, fusible `1.5 A`, jack DC de panel `5.5×2.1 mm` (`Ø8.5 mm` o `Ø11.5 mm` DC-022 con `-D 'barrel_jack_d=11.5'`).
   - 2 pulsadores `PBS-110` (`Ø12.5 mm`, a `Z = body_d - 11.0 mm`, librando disipadores TMC2209 de `12 mm` por `+1.8 mm` y ULN2003+JST-XH por `+2.9 mm`).
   - LED de estado bajo la copa de `led_diffuser.stl` (con resistencia `330 Ω` si es WS2812B).
6. **Atornilla el motor a la tapa plana de `3.6 mm` (`cover_*.stl`)** (sin guía integrada: acceso 100 % libre):
   - **NEMA 17**: 4× **`M3 × 8 mm` cabeza avellanada a 90°** (`31.0 × 31.0 mm`, boss `Ø22.8 mm`). *No uses `M3 × 25 mm`*: hacen tope y dañan la rosca de `4.5 mm` del motor.
   - **28BYJ-48**: encaja el motor en el bolsillo trasero rebajado `2.0 mm` (asiento de **`1.6 mm`** → expone **`8.4 mm`** de eje) y fíjalo con **2× `M3 × 8 mm` avellanados a 90°** + 2 tuercas M3 (`±17.5 mm`).
   - **JGA25-370**: encaja la reductora en el bolsillo trasero rebajado `Ø26.0 × 1.8 mm` (asiento de **`1.8 mm`** → expone **`10.2 mm`** de eje) y fíjala con **2–6× `M3 × 8 mm` avellanados a 90°** en el círculo `Ø17.0 mm` (6 taladros `Ø3.4 mm`; comprueba la profundidad roscada de tu reductora).
7. **Desliza el motor en la cuna del cuerpo** (pasando los cables por la ranura centrada de `22 mm` del tabique) y cierra la tapa con **4× `M3 × 8 mm` cabeza avellanada a 90°** (el labio perimetral de `1.4 mm` incluye muesca de alivio para las tuercas M12 de los pulsadores).
8. **Monta la rueda dentada (`bead_wheel_*.stl`)** sobre el eje del motor:
   - Coloca la **tuerca hexagonal M3 (DIN 934) cautiva** en la ranura del collarín.
   - **Ejes cortos (`28BYJ-48` y `JGA25-370`)**: instala la rueda **invertida 180°, con el collarín hacia el motor (*collar-first*)**, apoyando el resalte axial de **`0.8 mm`** contra la tapa (`bead_wheel_4.5mm_dc6mm.stl` añade cajera `Ø7.6 × 0.8 mm` que libra el casquillo de bronce `Ø7.0 × 2.0 mm` del JGA25). Así el prisionero M3 queda a solo **`3.70–3.95 mm`** de la tapa, mordiendo con firmeza el plano del eje.
   - **NEMA 17**: funciona tanto *collar-first* como normal.
   - Alinea el plano del eje (D-flat / doble plano) y aprieta el **prisionero `M3 × 6 mm`** con llave Allen cómodamente (antes de montar la guía).
9. **Coloca la cadena y atornilla la guía circular 360° (`shroud_chain*.stl`)**:
   - Pasa la cadena de bolitas sobre la rueda y desliza la guía (`shroud_chain10.stl`, `shroud_chain6.stl` o `shroud_chain3.stl`).
   - Fíjala desde el frente con **2× `M3 × 8 mm`** (o `M3 × 10 mm`) hacia las tuercas M3 cautivas en la cara trasera de la tapa.
10. **Fija el soporte universal al marco / pared**:
    - **VHB** (`mounting_bracket_vhb.stl`): limpia con alcohol isopropílico, presiona 30 s y **espera 1 hora** (ideal 24 h para máxima adherencia) antes de cargar el módulo.
    - **Tornillos** (`mounting_bracket_screw.stl`): 2× tornillos **`M4` cabeza avellanada 90° (ISO 10642 / DIN 965)** en las ranuras verticales de `14 mm` (`9.4 × 2.8 mm`, permiten tensar la cadena hacia abajo).
    - **Sin taladros ni pegamento** (`mounting_bracket_clamp.stl`): inserta la tuerca M4 cautiva (ranura `7.45 mm` + retén `0.30 mm`), encaja a presión **`clamp_pad.stl`** en la punta del perno **`M4 × 40 mm`** y aprieta sobre marcos de **`6.0–28.5 mm`**.
    - Si necesitas separar la carcasa del marco, añade `wall_spacer_5mm.stl` (centro sólido para máxima superficie VHB).
11. **Cuelga la carcasa** deslizándola por la doble cola de milano hasta el tope inferior (opcional: añade `chain_tensioner.stl` abajo para mantener la tensión y `cable_clip.stl` para sujetar el cable DC).

## Paso 6 — Calibración del recorrido

### Calibración manual (por defecto y recomendada para `chain_puller`)

1. Abre la interfaz web embebida (`http://autoroller-salon.local`), la app móvil
   o `companion/index.html`.
2. Pulsa **▲ Subir** y **■ Parar** justo cuando el estor llegue arriba del
   todo.
3. Pulsa **"Marcar arriba 0%"** (llama a `POST /api/set-here?value=0`).
4. Pulsa **▼ Bajar** y **■ Parar** justo cuando el estor llegue abajo del todo.
5. Pulsa **"Marcar abajo 100%"** (llama a `POST /api/set-max-here`; requiere al
   menos `100` pasos desde `0`).

> Los comandos `POST /api/set-here` y `POST /api/set-max-here` también están
> disponibles en `scripts/control.py` y vía BLE (`set_here` / `set_max_here`).
> Ambos persisten la calibración en NVS.

### Calibración automática (solo endstops físicos o TMC2209 StallGuard4)

Si compilaste con `-DENDSTOP_SWITCH_NO=1`, `-DENDSTOP_SWITCH_NC=1` o
`-DENDSTOP_STALLGUARD=1` (**solo TMC2209**), pulsa **"Auto-calibrar"**
(`POST /api/calibrate`). Tiene *timeout* de seguridad de `90 s` y puede
abortarse con **■ Parar** (`POST /api/stop`).

### Límites de seguridad

Tras calibrar, establece un margen suave en **Motor & Límites** (por ejemplo
`limit_open = 5`, `limit_close = 95`) para que las órdenes `0%`/`100%`, horarios
y escenas nunca fuercen los topes mecánicos de la cadena.

## Paso 7 — Verificación final

- Prueba **Subir / Parar / Bajar** y slider desde la web o app móvil.
- Prueba los **botones físicos**: toque corto (al soltar) sube/baja/para;
  mantener **UP ≥ 800 ms** reactiva BLE; mantener **UP+DOWN ≥ 800 ms** abre el
  portal WiFi (sin borrar NVS).
- Comprueba que puedes tirar manualmente de la cadena con el motor en reposo y
  `hold_torque = false`.
- Si usas MQTT, verifica que aparece automáticamente la entidad `cover` en Home
  Assistant (o suscríbete a `autoroller/<hostname>/state`).
- Apaga y enciende el nodo a mitad de recorrido: debe conservar la posición
  guardada (se persiste al detenerse y cada `15 s` durante el movimiento).
