# Selección de hardware

Esta guía recoge todas las combinaciones de hardware soportadas en **AutoRoller
v1.2.0** para motorizar un estor mediante **tirador de cadena de bolitas**
(mecanismo no invasivo). El módulo cuelga junto a la cortina, una rueda dentada
engrana la cadena y al girar el motor sube o baja el estor como si tirases tú.

> Es el mismo principio que dispositivos comerciales como **SwitchBot Curtain**,
> **Aqara Roller Shade Driver E1** o **Soma Smart Shades**, pero abierto,
> reparable y sin nube.

## Matriz multi-hardware soportada

Todo el mapeo se selecciona en tiempo de compilación en
[`firmware/src/hardware_profiles.h`](../firmware/src/hardware_profiles.h) y
mediante los entornos de [`firmware/platformio.ini`](../firmware/platformio.ini):

| Subsistema           | Recomendado                                      | Alternativas soportadas                                                                 |
| -------------------- | ------------------------------------------------ | --------------------------------------------------------------------------------------- |
| **MCU / Placa**      | **ESP32-WROOM-32 DevKit v1 (30/38 pines)**       | ESP32-S3 DevKitC-1, ESP32-C3 SuperMini / DevKitM-1, Wemos D1 Mini ESP32, Seeed XIAO ESP32-C3 |
| **Motor**            | **NEMA 17 corto (34 mm, ~1.0 A)**                | NEMA 17 23 mm (estores ligeros) / 40 mm, **28BYJ-48** (5 V/12 V), **DC con reductora** (JGA25-370 / JGY370 6 mm D-shaft) |
| **Driver de motor**  | **TMC2209** (silencioso + StallGuard4 real)      | **TMC2208** (silencioso, *sin* StallGuard), A4988, DRV8825, ULN2003 (28BYJ-48), TB6612FNG / DRV8833 / L298N (DC) |
| **LED de estado**    | **WS2812B / NeoPixel** (+ resistencia 330 Ω)     | LED único 3/5 mm PWM (`LED_TYPE_SINGLE`), RGB PWM 3 pines (`LED_TYPE_RGB_PWM`), headless (`LED_TYPE_NONE`) |
| **Botones**          | **2 botones** UP/DOWN (`BUTTON_MODE_2`)          | 3 botones (+ STOP, `BUTTON_MODE_3`), 1 botón ciclo (`BUTTON_MODE_1`), ninguno (`BUTTON_MODE_NONE`) |
| **Endstops / Topes** | **Manual** (`ENDSTOP_NONE`, por defecto)         | Microswitch o Hall NO (`ENDSTOP_SWITCH_NO`), NC (`ENDSTOP_SWITCH_NC`), TMC2209 StallGuard4 (`ENDSTOP_STALLGUARD`) |
| **Fuente**           | **12 V / 1–2 A** (barril 5.5×2.1 mm, CE/UL)      | **5 V / 2 A exclusivamente** para 28BYJ-48 + ULN2003                                    |
| **Conversor lógica** | **Buck Mini-360 / MP1584EN / LM2596** (12 → 5 V) | Ninguno si usas 5 V directos con 28BYJ-48 + ULN2003                                     |
| **Sujeción**         | **3M VHB** sobre bracket doble cola de milano    | Bracket atornillable M4 o sargento C-clamp sin taladros                                 |

---

## Cadenas de bolitas estándar

Antes de imprimir la rueda o comprar nada, mide tu cadena con un calibre o
imprime la galga de bolsillo [`calibration_chain_gauge.stl`](../3d-models/stl/calibration_chain_gauge.stl)
(~10 min): distingue de inmediato entre paso de `6.0 mm` y `6.1 mm`.

| Denominación comercial | Ø bolita    | Paso (centro a centro) | Uso habitual                                   | STL de rueda / tapa / guía                          |
| ---------------------- | ----------- | ---------------------- | ---------------------------------------------- | --------------------------------------------------- |
| **ANSI #6** (fina)     | 3.0–3.2 mm  | ~4.0 mm                | Microestores, venecianas ligeras               | `bead_wheel_3mm_nema17.stl` (20T) + `cover_*_chain10.stl` + `shroud_chain3.stl` |
| **ANSI #10** (estándar)| 4.5 mm      | 6.0 mm (US/estándar)   | Mayoría de estores domésticos                  | `bead_wheel_4.5mm_*.stl` (12T) + `cover_*_chain10.stl` + `shroud_chain10.stl`   |
| **ANSI #10 EU (IKEA)** | 4.5 mm      | 6.1 mm                 | Estores europeos / IKEA / Leroy Merlin         | `bead_wheel_4.5mm_eu61_nema17.stl` (12T) + `cover_*_chain10.stl` + `shroud_chain10.stl` |
| **EU 6 mm / ANSI #13** | 6.0 mm      | 9.0 mm                 | Estores grandes, blackout pesados, comerciales | `bead_wheel_6mm_nema17.stl` (12T) + `cover_nema17_devkit_chain6.stl` + `shroud_chain6.stl`* |

> **\*Nota sobre los nombres de archivo STL**: en la suite 3D de 33 piezas, el
> sufijo `chain10` corresponde a cadena de bolita `4.5 mm` (ANSI #10; la tapa
> `*_chain10.stl` comparte espaciado `±24.8 mm` con `shroud_chain3.stl`),
> mientras que el sufijo histórico `chain6` de `cover_nema17_devkit_chain6.stl`
> y `shroud_chain6.stl` se refiere a la **cadena de bolita de `6.0 mm` / paso
> `9.0 mm` (EU 6 mm / ANSI #13, espaciado `±27.5 mm`)**. Se retiró
> `bead_wheel_6mm_28byj48.stl` por par insuficiente del 28BYJ-48 con cadena #6.

---

## Comparativa de motores y cálculo real de par

### 1. NEMA 17 bipolar (recomendado)

- **Longitudes habituales**: `23 mm` (ligero), **`34 mm` (recomendado para >10 N o blackout)** y `40 mm` (máximo par dentro de la carcasa estándar `body_nema17_40mm_esp32_devkit.stl`).
- **Cálculo real de tracción**: el par útil en la cadena es `F = τ / r`, donde `r` es el radio primitivo de la rueda.
  - Con un NEMA 17 típico de **0.30 Nm (30 Ncm)** y una rueda de referencia de **`r = 0.015 m` (15 mm)**:
    `0.30 Nm / 0.015 m = 20 N` (~2.0 kgf de tracción teórica a la cadena).
  - Con las ruedas reales de 12 dientes de `3d-models/`:
    - Cadena #10 (`pitch_d = 23.2 mm`, `r ≈ 0.0116 m`): `0.30 / 0.0116 ≈ 26 N`.
    - Cadena EU 6 mm / #13 (`pitch_d = 34.8 mm`, `r ≈ 0.0174 m`): `0.30 / 0.0174 ≈ 17 N`.
  - Un estor enrollable estándar suele requerir `5–10 N`; un blackout grande o con roce puede superar `10–15 N`. Por eso para **>10 N o blackout** se recomienda **NEMA 17 de 34 mm** (y recuerda que al bajar corriente con TMC2209/2208 por debajo de la nominal del motor, el par efectivo baja proporcionalmente).
- **Eje**: `5 mm` con plano D-flat (`4.5 mm`), encaje directo en `bead_wheel_*_nema17.stl`.
- **Tornillería frontal**: 4× **`M3 × 8 mm` avellanados a 90°** (tapa plana de `3.6 mm`; los agujeros roscados de un NEMA 17 suelen tener solo `4.5 mm` de profundidad útil; ver [`docs/installation.md`](installation.md)).

### 2. 28BYJ-48 (opción compacta y económica)

- Motor paso a paso unipolar con reductora interna **~1:63.68395** → **`~4076` medios pasos por vuelta** (`DEFAULT_STEPS_PER_REV = 4076`).
- Soportado de forma nativa en v1.2.0 con driver **ULN2003** (`esp32dev_28byj48` y `esp32c3_28byj48`).
- Disponible en versión **5 V** (ideal para alimentar todo con una única fuente **5 V / 2 A**) o **12 V**.
- **Montaje mecánico**: la tapa `cover_28byj48_*.stl` incluye un bolsillo trasero rebajado `2.0 mm` (asiento de **`1.6 mm`** → expone **`8.4 mm`** de eje) con **2× `M3 × 8 mm` avellanados a 90°** + tuercas M3 (`±17.5 mm`). Instala `bead_wheel_4.5mm_28byj48.stl` **con el collarín hacia el motor (*collar-first*, invertida 180°)** para que el prisionero M3 agarre a `3.70 mm` de la tapa.
- **Pros**: muy barato (~3–4 € motor + ULN2003), compacto, buena retención por la reductora incluso con `hold_torque = false`.
- **Contras**: más lento, sin StallGuard, ligeramente más audible que un TMC2209 y par limitado para estores pesados/blackout (no apto para cadena #6 / `6.0 mm`).

### 3. Motor DC con reductora (JGA25-370 / JGY370)

- Soportado en v1.2.0 mediante el backend `MOTOR_DRIVER_DC_HBRIDGE` (`esp32dev_dc`).
- Compatible con eje **D-shaft de `6 mm`** usando `bead_wheel_4.5mm_dc6mm.stl` (cajera `Ø7.6 × 0.8 mm` que libra el casquillo de bronce `Ø7.0 × 2.0 mm`, montaje ***collar-first***) y carcasa `body_dc_jga25_esp32_devkit.stl` (bahía DC de `25.6 mm` interior para `TB6612`/`DRV8833`/`MX1508`).
- La tapa `cover_dc_jga25_devkit_chain10.stl` integra bolsillo trasero `Ø26.0 × 1.8 mm` (asiento **`1.8 mm`** → expone **`10.2 mm`** de eje) y 6× taladros `Ø3.4 mm` en círculo `Ø17.0 mm` avellanados para **`M3 × 8 mm` a 90°**.
- Opcionalmente admite encoder incremental (`-DDC_USE_ENCODER=1` con `PIN_DC_ENC_A` / `PIN_DC_ENC_B`); sin encoder estima posición virtual proporcional al ciclo útil PWM (requiere calibración manual más frecuente).

---

## Comparativa de drivers de motor

| Driver         | Tipo motor    | Silencio (StealthChop) | StallGuard real (`DIAG`) | Microstepping (firmware)         | Notas clave                                                                 |
| -------------- | ------------- | ---------------------- | ------------------------ | -------------------------------- | --------------------------------------------------------------------------- |
| **TMC2209**    | NEMA 17       | ✅ Muy silencioso      | ✅ **StallGuard4**       | 1/16 (`MS1=H, MS2=H`)            | **Recomendado**. Mejor eficiencia térmica, menor caída, `DIAG` nativo       |
| **TMC2208**    | NEMA 17       | ✅ Muy silencioso      | ❌ **NO tiene**          | 1/16 (`MS1=H, MS2=H`)            | Silencioso, pero **no soporta StallGuard** ni detección de atasco por `DIAG`|
| **A4988**      | NEMA 17       | ❌ Ruidoso (chopper)   | ❌ No                    | 1/16 (`MS1=H, MS2=H, MS3=H`)     | Económico; no recomendado para dormitorios                                  |
| **DRV8825**    | NEMA 17       | ❌ Ruidoso             | ❌ No                    | Hasta 1/32 hw; fw usa 1/16 (`L,L,H`) | Soporta algo más de corriente; verificar `Vref` (fórmula distinta, `Rsense` propio) |
| **ULN2003**    | 28BYJ-48      | ⚠️ Moderado (engranaje)| ❌ No                    | Secuencia 8 medios pasos         | Económico; suele venir en pack con el motor                                 |
| **TB6612FNG**  | DC reductora  | ✅ PWM 20 kHz          | ❌ No                    | PWM 8 bits                       | **Recomendado para DC**: MOSFETs, baja pérdida y poco calor                 |
| **DRV8833**    | DC reductora  | ✅ PWM 20 kHz          | ❌ No                    | PWM 8 bits                       | Buena alternativa compacta MOSFET (hasta ~10.8 V máx.; vigila la tensión)   |
| **L298N**      | DC reductora  | ⚠️ PWM 20 kHz          | ❌ No                    | PWM 8 bits                       | Compatible pero **menos eficiente** (caída ~2 V y bastante calor)           |

> **Corrección importante sobre TMC2208**: documentación antigua atribuía
> StallGuard al TMC2208 v3.0. **El TMC2208 carece de StallGuard** y el firmware
> fija `HAS_STALLGUARD = 0` para él. Si deseas detección de tope sin finales de
> carrera, **usa TMC2209** (pin `DIAG`) con `-DENDSTOP_STALLGUARD=1`.
>
> En **ESP32-C3** y **Seeed XIAO ESP32-C3**, los pines `PIN_MS1`/`MS2`/`MS3` son
> `-1` para ahorrar GPIO: fija el microstepping con los jumpers/puentes de la
> propia placa del driver (`MS1=H, MS2=H` para 1/16 en TMC2209/2208).

---

## LEDs de estado, botones y finales de carrera

### LED de estado (`status_led.h`)

- **`LED_TYPE_WS2812`** (por defecto): 1× WS2812B / NeoPixel (`LED_COUNT` configurable). Añade una **resistencia de 330 Ω en serie** en la línea `DATA` (y en el ESP32-S3 DevKitC-1 coincide con el LED RGB integrado en `GPIO 48`).
- **`LED_TYPE_SINGLE`**: LED estándar de 3 mm o 5 mm (con su resistencia limitadora en serie de 220–330 Ω) regulado por PWM LEDC.
- **`LED_TYPE_RGB_PWM`**: LED RGB de 3 pines (cátodo común, o ánodo común con `-DLED_RGB_ACTIVE_LOW=1`). Sobrescribe `-DPIN_LED_R=... -DPIN_LED_G=... -DPIN_LED_B=...`.
- **`LED_TYPE_NONE`**: modo *headless* sin LED.
- **Difusor frontal (`led_diffuser.stl`)**: copa colectora de **inserción trasera** (`ID 7.45 / OD 9.80 mm`) compatible indistintamente con **WS2812B 5050**, **LED 5 mm DIP** y **LED 3 mm DIP**.
- **Brillo en runtime (`led_brightness`)**: ajustable de `0` a `255` desde la web, BLE o `/api/config`. **`0` = modo noche** (apaga el LED por completo).

### Botones físicos (`buttons.cpp`)

Todos los botones usan lógica activa en bajo (`BUTTON_ACTIVE_LOW = 1`) con
antirrebote de `30 ms` y actúan **al soltar** el botón (las pulsaciones mantenidas
durante el arranque se ignoran):

- **`BUTTON_MODE_2`** (por defecto, UP + DOWN): toque corto mueve/detiene; mantener **UP ≥ 800 ms** reactiva BLE; mantener **UP+DOWN ≥ 800 ms** fuerza el portal cautivo WiFi (sin borrar NVS).
- **`BUTTON_MODE_3`** (UP + DOWN + STOP): igual, con botón dedicado de parada.
- **`BUTTON_MODE_1`**: un solo botón alterna subir / parar / bajar; mantener ≥ 800 ms reactiva BLE.
- **`BUTTON_MODE_NONE`**: sin botones físicos.

### Finales de carrera / calibración (`motor_controller.cpp`)

- **`ENDSTOP_NONE`** (por defecto para `chain_puller`): sin sensores externos; calibración manual rápida (**Marcar arriba 0%** y **Marcar abajo 100%**).
- **`ENDSTOP_SWITCH_NO`**: microswitches o sensores Hall normalmente abiertos (a GND, activos en bajo). **¡Atención en ESP32 clásico!** `GPIO 34` y `GPIO 35` son *input-only* **sin resistencias pull-up internas**: debes añadir **pull-ups externas de 10 kΩ a 3.3 V**.
- **`ENDSTOP_SWITCH_NC`**: interruptores normalmente cerrados (activos en alto). Añade también pull-downs/pull-ups externas de 10 kΩ según tu cableado en `GPIO 34`/`35`.
- **`ENDSTOP_STALLGUARD`**: solo con **TMC2209** (`PIN_DIAG` conectado, `blanking = 150 ms`). Ten en cuenta que en un `chain_puller` de baja fricción la cadena puede patinar antes de disparar StallGuard; en esos casos la calibración manual + límites de seguridad sigue siendo la opción más fiable.

---

## Alimentación segura (adiós AMS1117)

- **Para NEMA 17 / motor DC (12 V)**: usa una fuente **12 V / 1–2 A** con certificación CE/UL y un **conversor buck conmutado** (**Mini-360**, **MP1584EN** o **LM2596**) ajustado a **5.0 V** antes de conectarlo al pin `VIN`/`5V` del ESP32.
  - **NO uses un regulador lineal `AMS1117` (12 V → 5 V)**: a 12 V con picos WiFi/BLE (~250–400 mA), disipa `(12 - 5) × 0.35 ≈ 2.45 W` en un encapsulado SOT-223 sin disipador → **sobrecalentamiento y fallo térmico inmediato**.
  - **Lógica `VIO` de TMC2209/TMC2208/DRV8825**: aliméntala a **3.3 V** (pin `3V3` del ESP32), **NO a 5 V**, para proteger los GPIO del ESP32.
  - Coloca un **condensador electrolítico de 100 µF / 25–35 V** pegado entre `VMOT` y `GND` del driver.
  - Coloca un **fusible de 1.5 A (5×20 mm)** en serie a la entrada de +12 V, **antes** de repartir al buck y al driver.
- **Fuente de 5 V / 2 A**: resérvala **exclusivamente para montajes con `28BYJ-48` (5 V) + `ULN2003`**. No intentes mover un NEMA 17 con 5 V salvo diseños especiales de muy baja tensión.

---

## Pinouts verificados por placa (`hardware_profiles.h`)

Todos los mapeos evitan pines de Flash/PSRAM, *strapping pins* problemáticos y
pines USB nativos (`19`/`20` en S3).

| Función           | DevKit v1 (`esp32dev`) | Wemos D1 Mini (`d1_mini_esp32`) | ESP32-S3 (`esp32s3`) | ESP32-C3 (`esp32c3`) | Seeed XIAO C3 (`xiao_c3`) |
| ----------------- | ---------------------- | ------------------------------- | -------------------- | -------------------- | ------------------------- |
| `STEP` / `ULN_IN1` / `DC_IN1` | GPIO 26 | GPIO 26 | GPIO 4  | GPIO 4  | GPIO 4  |
| `DIR` / `ULN_IN2` / `DC_IN2`  | GPIO 27 | GPIO 27 | GPIO 5  | GPIO 5  | GPIO 5  |
| `EN` / `ULN_IN3` / `DC_PWM`   | GPIO 14 | GPIO 14 | GPIO 6  | GPIO 6  | GPIO 6  |
| `MS1` / `ULN_IN4`             | GPIO 25 | GPIO 25 | GPIO 7  | `-1` (`ULN_IN4`: GPIO 20) | `-1` (`ULN_IN4`: GPIO 21) |
| `MS2`                         | GPIO 33 | GPIO 33 | GPIO 15 | `-1`    | `-1`    |
| `MS3`                         | GPIO 32 | GPIO 32 | GPIO 16 | `-1`    | `-1`    |
| `ENDSTOP_TOP` / `DC_ENC_A`    | GPIO 34* | GPIO 34* | GPIO 17 | GPIO 7  | GPIO 7  |
| `ENDSTOP_BOTTOM` / `DC_ENC_B` | GPIO 35* | GPIO 35* | GPIO 18 | GPIO 10 | GPIO 10 |
| `DIAG` (TMC2209)              | GPIO 36* | GPIO 36* | GPIO 3  | GPIO 20 | `-1`    |
| `BUTTON_UP`                   | GPIO 18 | GPIO 18 | GPIO 8  | GPIO 0  | GPIO 2  |
| `BUTTON_DOWN`                 | GPIO 19 | GPIO 19 | GPIO 9  | GPIO 1  | GPIO 3  |
| `BUTTON_STOP` (solo 3-btn)    | GPIO 17 | GPIO 17 | GPIO 10 | GPIO 21 | `-1`    |
| `LED_STATUS`                  | GPIO 23 | GPIO 23 | GPIO 48 | GPIO 3  | GPIO 20 |
| `I2C_SDA` / `I2C_SCL`         | 21 / 22 | 21 / 22 | 41 / 42 | 2 / `-1`| 6 / 7   |
| Núcleo tarea motor            | Core 1  | Core 1  | Core 1  | Core 0  | Core 0  |

> **\*GPIOs 34, 35 y 36 en ESP32 clásico (DevKit v1 / D1 Mini)** son **solo de
> entrada (*input-only*) y NO tienen resistencias internas pull-up ni
> pull-down**. Si conectas finales de carrera NO/NC o un encoder óptico/Hall a
> GPIO 34/35, añade **resistencias externas de 10 kΩ** a 3.3 V (o GND si es NC
> activo en alto). Para `DIAG` del TMC2209 (salida push-pull activa alta), el
> pin funciona en modo `INPUT` directo.
>
> **Nota en ESP32-C3 / XIAO C3**: `ULN_IN4` usa `GPIO 20` (ESP32-C3) / `GPIO 21`
> (XIAO C3) para no colisionar con `ENDSTOP_TOP` (`GPIO 7`). En `MOTOR_DRIVER_DC_HBRIDGE`
> con `DC_USE_ENCODER=1`, reasigna `PIN_DC_ENC_A`/`PIN_DC_ENC_B` si activas además
> finales de carrera (el preprocesador valida conflictos en compilación). En
> `xiao_c3`, `GPIO 6`/`7` también son los pines I²C por defecto si usas un
> sensor externo futuro.

---

## Lista de la compra (BOM) por presupuesto

### Opción A — Económica (28BYJ-48 + ULN2003, ~12–16 €)

Ideal para estores ligeros o medianos poco pesados (< ~1.5–2 kg) y presupuestos ajustados.

- 1× **ESP32-C3 SuperMini** o **ESP32 DevKit v1** (~3–5 €)
- 1× **Pack motor 28BYJ-48 (5 V) + placa driver ULN2003** (~3–4 €)
- 1× **Fuente 5 V / 2 A** con conector barril **5.5×2.1 mm** (CE/UL) (~3–5 €)
- 1× **Jack barril de panel 5.5×2.1 mm** (`Ø8.5 mm`, o `Ø11.5 mm` DC-022 con `-D 'barrel_jack_d=11.5'`)
- 1× **Portafusible 5×20 mm + fusible 1.5 A**
- 2× **Pulsador momentáneo PBS-110 12 mm** (alojamiento `Ø12.5 mm`, subir / bajar)
- 1× **LED WS2812B** + **resistencia 330 Ω** (o LED 3/5 mm DIP + 220–330 Ω; todos encajan en la copa de `led_diffuser.stl`)
- Cable **AWG22–26**, conectores Dupont hembra 2.54 mm
- Tornillería: 2× **`M3 × 8 mm` avellanados a 90°** + 2 tuercas M3 (motor), 4× **`M3 × 8 mm` avellanados a 90°** (tapa), 2× **`M3 × 8 mm`** (o `M3 × 10 mm`) + 2 tuercas M3 (guía `shroud_chain10.stl`), 4× insertos térmicos M3 (**`Ø4.1 × 8.0 mm`**), 1× tuerca hexagonal M3 DIN 934 + 1× prisionero `M3 × 6 mm` (rueda), 2× tornillos `M4` avellanados 90° (ISO 10642 / DIN 965, si usas `mounting_bracket_screw.stl`) o cinta **3M VHB** o perno **`M4 × 40 mm`** + tuerca M4 (`mounting_bracket_clamp.stl` + `clamp_pad.stl`)
- Piezas impresas: `body_28byj48_*.stl`, `cover_28byj48_*.stl`, `shroud_chain10.stl`, `bead_wheel_4.5mm_28byj48.stl`, soporte `mounting_bracket_*.stl` (+ `clamp_pad.stl` si usas C-clamp), `led_diffuser.stl`, `calibration_chain_gauge.stl`

### Opción B — Estándar / Silenciosa (NEMA 17 + TMC2209, ~25–35 €)

Recomendada para dormitorios, uso diario intensivo y estores medianos/pesados (blackout).

- 1× **ESP32-WROOM-32 DevKit v1 (30/38 pines)** (o **ESP32-S3 DevKitC-1** con carcasa nativa `body_nema17_34mm_esp32_s3.stl`, ESP32-C3 / D1 Mini) (~5–7 €)
- 1× **Motor NEMA 17 corto (34 mm, ~1.0 A, ~0.30 Nm)** (o 23 mm para estores ligeros) (~9–13 €)
- 1× **Driver TMC2209** con disipador (~4–6 €) — *evita TMC2208 si quieres StallGuard*
- 1× **Fuente 12 V / 1–2 A** con conector barril **5.5×2.1 mm** (CE/UL) (~5–7 €)
- 1× **Conversor buck Mini-360 o MP1584EN** (cuna dual anidada en la carcasa; ajustado a 5.0 V) (~1–2 €)
- 1× **Condensador electrolítico 100 µF / 25–35 V** (baja ESR)
- 1× **Fusible de 1.5 A (5×20 mm) + portafusible en línea**
- 1× **Jack barril de panel 5.5×2.1 mm** (`Ø8.5 mm` en la carcasa, o `Ø11.5 mm` DC-022 con `-D 'barrel_jack_d=11.5'`)
- 2× **Pulsador momentáneo PBS-110 12 mm** (alojamiento `Ø12.5 mm`, subir / bajar)
- 1× **LED WS2812B 5050** + **resistencia 330 Ω** (o LED 3/5 mm DIP + 220–330 Ω; todos encajan en `led_diffuser.stl`)
- **Cable AWG22–26** (potencia / motor y señal), regleta o placa perforada, conectores Dupont hembra 2.54 mm
- **Tornillería completa (estandarizada a `M3 × 8 mm` CSK 90°)**:
  - 4× **`M3 × 8 mm` avellanados a 90°** (motor NEMA 17 a la tapa plana de `3.6 mm`)
  - 4× **`M3 × 8 mm` avellanados a 90°** (tapa al cuerpo)
  - 2× **`M3 × 8 mm`** (o `M3 × 10 mm`) + 2× **tuercas hexagonales M3 DIN 934** (guía circular `shroud_chain*.stl` a la tapa)
  - 4× **insertos roscados M3 por calor** (**`Ø4.1 × 8.0 mm`**)
  - 1× **tuerca hexagonal M3 DIN 934** (cautiva en collarín) + 1× **prisionero `M3 × 6 mm`** (rueda al eje)
  - 2× **tornillos `M4` avellanados 90°** (ISO 10642 / DIN 965) para pared/marco (con `mounting_bracket_screw.stl`) **o** cinta **3M VHB 4910** (`mounting_bracket_vhb.stl`) **o** 1× **`M4 × 40 mm`** + tuerca M4 (`mounting_bracket_clamp.stl` + `clamp_pad.stl`, marcos `6.0–28.5 mm`)
- **Extras opcionales**: 2× microswitches/Hall + 2× resistencias **10 kΩ** (si activas `ENDSTOP_SWITCH_NO`/`NC` en GPIO 34/35).
- Piezas impresas: `body_nema17_*.stl`, `cover_nema17_*.stl`, `shroud_chain*.stl`, `bead_wheel_*_nema17.stl`, soporte `mounting_bracket_*.stl` (+ `clamp_pad.stl` si usas C-clamp), `calibration_chain_gauge.stl`, `chain_tensioner.stl`, `led_diffuser.stl`.

---

## Selección rápida según el tipo de cortina

| Tipo de cortina (cadena de bolitas)          | Motor                | Driver              | Notas                                                |
| -------------------------------------------- | -------------------- | ------------------- | ---------------------------------------------------- |
| Estor ligero (≤ 1.5–2 kg) y bajo presupuesto | 28BYJ-48 (5 V)       | ULN2003             | Fuente 5 V/2 A; entorno `esp32dev_28byj48` o `esp32c3_28byj48` |
| Estor ligero/medio en dormitorio             | NEMA 17 23–34 mm     | **TMC2209**         | Silencioso con StealthChop; `Vref` inicial `0.7 V`   |
| Estor pesado / blackout (> 10 N)             | **NEMA 17 34–40 mm** | **TMC2209**         | `Vref` `0.8–0.9 V` (~0.57–0.64 A RMS); vigila calor  |
| Persiana veneciana / vertical con cadena fina| NEMA 17 23–34 mm     | TMC2209             | Cadena ANSI #6 (3.0 mm / 4 mm) → `bead_wheel_3mm`    |
| Cortina pesada con motor DC 12 V             | JGA25-370 (6 mm D)   | TB6612FNG / DRV8833 | Entorno `esp32dev_dc`; opcional encoder              |

## Seguridad eléctrica

- Usa siempre una fuente con **certificación CE/UL** y conector aislado.
- **Nunca conectes ni desconectes el motor** del driver con la fuente de 12 V encendida (destruye la etapa de salida del TMC/A4988/DRV8825).
- Instala el **fusible de 1.5 A en serie** a la entrada de +12 V, **antes** de la bifurcación hacia el buck y el driver.
- Alimenta el pin **`VIO`** del driver con **3.3 V** (nunca 5 V) y coloca el **condensador 100 µF / 25–35 V** junto a `VMOT`–`GND`.
- Nunca manejes tensión de red (230 V / 110 V) dentro de una carcasa impresa en 3D.
