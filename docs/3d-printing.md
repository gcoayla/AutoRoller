# Piezas a imprimir en 3D

AutoRoller usa el **mecanismo de tirador de cadena de bolitas**: un módulo
compacto que cuelga junto a tu estor mediante doble cola de milano, aloja el
motor y la electrónica, y mueve la cadena con una rueda dentada. **No desmontas
nada de la cortina.**

Toda la suite paramétrica re-ingenierizada está en [`3d-models/`](../3d-models/README.md):
**6 archivos OpenSCAD principales** (más la librería compartida
[`autoroller_lib.scad`](../3d-models/autoroller_lib.scad)) y **33 archivos
`.stl` pre-renderizados y auditados** (`trimesh` + *ray-casting* en `numpy`) en
[`3d-models/stl/`](../3d-models/stl/).

## Arquitectura modular (tapa plana + guía atornillable en dos piezas)

```
       ┌────────────────────────┐
       │  Bracket universal     │ ←── VHB / tornillos M4 CSK 90° / C-clamp (M4×40 + clamp_pad)
       │ (mounting_bracket_*)   │     (opcional: wall_spacer_5mm.stl)
       └─────────┬──────────────┘
                 │ doble cola de milano (42 mm recorrido, sep. 22 mm, respaldos 5.6 mm)
       ┌─────────┴──────────────┐
       │   Cuerpo (body_*.stl)  │ ←── 4× insertos M3 térmicos (Ø4.1×8.0 mm, esquinas)
       │  • Bahía electrónica   │     ESP32 / S3 / C3 + driver + Mini-360/MP1584EN + jack Ø8.5/11.5
       │  • Cuna abierta motor  │     2× pulsadores PBS-110 Ø12.5 + ranura JST-PH 17 mm
       └─────────┬──────────────┘
                 │ 4× M3×8 avellanados 90° (cierra tapa)
       ┌─────────┴──────────────┐
       │   Tapa (cover_*.stl)   │ ←── Placa frontal plana 3.6 mm (+ labio 1.4 mm):
       │  • Motor (M3×8 CSK 90°)│     NEMA 17 / 28BYJ-48 / JGA25-370 (acceso 100 % libre)
       │  • Difusor LED trasero │ ←── led_diffuser.stl (copa Ø7.45/9.80 mm en ventana Ø5.2 mm)
       │  • 2× tuercas M3 caut. │     ±24.8 mm (#10/#3) o ±27.5 mm (#6)
       │  • Rueda dentada       │ ←── bead_wheel_*.stl (tuerca M3 + prisionero; collar-first en ejes cortos)
       └─────────┬──────────────┘
                 │ 2× M3×8 (o M3×10) desde el frente
       ┌─────────┴──────────────┐
       │  Guía (shroud_*.stl)   │ ←── Pista circular 360° ininterrumpida (>= 1.10 mm holgura)
       │  • Ventana hub Ø22.0   │     embudos inferiores abocinados (pared >= 2.22 mm)
       └─────────┬──────────────┘
                 │ embudos tangentes inferiores
              cadena de bolitas del estor (bucle)
                 │
                 ▼ (opcional: chain_tensioner.stl)
```

Separar la guía circular (`shroud_chain*.stl`) de la tapa plana (`cover_*.stl`)
garantiza **acceso 100 % libre** a los tornillos del motor y al prisionero de la
rueda durante el montaje, y una **pista circular 360° ininterrumpida** sin
taladros atravesando el recorrido de la cadena.

## Parámetros generales de impresión (FDM)

- **Orientación**: las **33 piezas** vienen apoyadas planas en **`Z = 0`** y
  diseñadas para imprimirse **sin soportes** (`0.00 mm²` de voladizos `> 50°` en
  las 7 tapas, las 3 guías `shroud_*`, tensor, difusor LED, clip de cable,
  collarín de eje, `clamp_pad`, C-clamp, soportes y galga; techos tipo lágrima a
  `45°` en bolsillos de bolitas, perforaciones y ranuras internas).
- **Material**: **PETG** recomendado (estabilidad térmica frente a radiación
  solar junto a la ventana y calor del driver). Usar PETG translúcido/blanco
  para [`led_diffuser.stl`](../3d-models/stl/led_diffuser.stl).
- **Boquilla / capa**: `0.4 mm` · `0.2 mm` de altura de capa.
- **Perímetros**: `4` perímetros (esencial en ruedas dentadas, collarín y
  sargento C-clamp).
- **Relleno (infill)**:
  - **50 % giroide**: `bead_wheel_*.stl`, `chain_tensioner.stl`,
    `shaft_adapter_d_to_5mm.stl`, `mounting_bracket_clamp.stl`.
  - **25–30 % giroide**: `body_*.stl`, `cover_*.stl`, `shroud_*.stl`, brackets
    planos (`vhb`, `screw`, `wall_spacer_5mm`, `clamp_pad`) y accesorios.
- **Tolerancias FDM incorporadas**:
  - Ejes de motor: **`+0.35 mm`** (`shaft_clr`). Bolsillos de cadena:
    **`+0.25 mm`** (`bead_clr`).
  - Cola de milano universal: **`0.30 mm` perpendicular exacta** (`0.42 mm` en X
    a `45°`), **`0.55 mm` de holgura de techo** (`2.95 mm` riel en ranura de
    `3.5 mm`) para compensar *bridging* de PETG y chaflán anti *elephant-foot* de
    **`0.5 mm`** en `Z = 0`.
  - Alojamientos de PCB con pestañas estrechas de **`0.7 mm`** que libran las
    filas de pines (`±12.7 mm` en DevKit/S3, `±7.62 mm` en C3, `±6.35 mm` en
    StepStick).

## Archivos paramétricos (`.scad`) y scripts de verificación

| Archivo | Contenido |
| --- | --- |
| [`3d-models/autoroller_lib.scad`](../3d-models/autoroller_lib.scad) | Constantes compartidas, calculadora dimensional y módulos de cola de milano |
| [`3d-models/bead_wheel.scad`](../3d-models/bead_wheel.scad) | Ruedas dentadas con dientes sólidos completos, garganta a `45°`, tuerca M3 cautiva y resalte axial de `0.8 mm` |
| [`3d-models/chain_driver_body.scad`](../3d-models/chain_driver_body.scad) | Cuerpos de carcasa (`5.6 mm` trasero) con doble cola de milano, tabique ventilado, bahías PCB/driver y soporte nativo ESP32-S3 |
| [`3d-models/chain_driver_cover.scad`](../3d-models/chain_driver_cover.scad) | Tapas frontales planas (`3.6 mm` + labio `1.4 mm`), bolsillos rebajados `28BYJ-48`/`JGA25`, avellanados 90° y tuercas M3 cautivas |
| [`3d-models/chain_shroud.scad`](../3d-models/chain_shroud.scad) | Guías circulares 360° ininterrumpidas atornillables con embudos inferiores y ventana hub `Ø22.0 mm` |
| [`3d-models/mounting_brackets.scad`](../3d-models/mounting_brackets.scad) | Soportes universales VHB, tornillo M4 CSK 90°, sargento C-clamp (`6.0–28.5 mm`), separador `5 mm` y `clamp_pad` |
| [`3d-models/accessories.scad`](../3d-models/accessories.scad) | Tensor, adaptador de eje, clip de cable, galga de cadena y difusor LED de copa trasera |
| [`3d-models/build_stls.sh`](../3d-models/build_stls.sh) | Limpia y regenera los **33 STLs** fallando ante cualquier warning o error de OpenSCAD |
| [`3d-models/verify_stls.py`](../3d-models/verify_stls.py) | Audita integridad de malla (`trimesh`) + **8 auditorías mecánicas/colisión/DFM/cinemática** |

## Catálogo completo de los 33 STLs (`3d-models/stl/`)

Todas las medidas y volúmenes provienen directamente de
[`verify_stls.py`](../3d-models/verify_stls.py).

### 1. Ruedas dentadas (`bead_wheel.scad` — 6 archivos)

Garganta de cordón con chaflán a **`45°` desde `r_in + 0.20 mm`** (preserva
dientes divisores sólidos completos), bolsillos tipo lágrima a `45°`, collarín
ampliado (`>= 2.07 mm` de pared radial en esquinas de tuerca M3 DIN 934 cautiva)
y **resalte axial de `0.8 mm`** en la cara del collarín para montaje
*collar-first* en ejes cortos. *(Se retiró `bead_wheel_6mm_28byj48.stl` por par
insuficiente del 28BYJ-48 con cadena #6).*

| Archivo STL | Dimensiones (mm) | Vol (cm³) | Cadena / Dientes / Pared tuerca | Eje compatible |
| --- | ---: | ---: | --- | --- |
| `bead_wheel_4.5mm_nema17.stl` | `26.4 × 26.4 × 16.9` | 5.76 | ANSI #10 (`4.5 / 6.0`), 12T · `2.07 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_4.5mm_eu61_nema17.stl` | `26.8 × 26.8 × 16.9` | 5.90 | ANSI #10 EU (`4.5 / 6.1`), 12T · `2.07 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_6mm_nema17.stl` | `39.1 × 39.1 × 18.4` | 11.99 | EU 6 mm / #13 (`6.0 / 9.0`), 12T · `2.07 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_3mm_nema17.stl` | `27.7 × 27.7 × 15.4` | 5.90 | ANSI #6 fina (`3.0 / 4.0`), 20T · `2.07 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_4.5mm_28byj48.stl` | `26.4 × 26.4 × 15.8` | 5.28 | ANSI #10 (`4.5 / 6.0`), 12T · `2.12 mm` | 28BYJ-48 doble plano (`5 / 3.0 mm`) |
| `bead_wheel_4.5mm_dc6mm.stl` | `26.4 × 26.4 × 16.9` | 5.69 | ANSI #10 (`4.5 / 6.0`), 12T · `2.12 mm` | DC JGA25-370 D-flat (`6 / 5.5 mm`, cajera `Ø7.6×0.8 mm`) |

### 2. Cuerpos de carcasa (`chain_driver_body.scad` — 7 archivos)

Pared trasera de `5.6 mm` con doble ranura hembra de cola de milano (`3.5 mm`
de profundidad, `2.1 mm` respaldo macizo, `42 mm` recorrido, alivio `0.5 mm` en
`Z = 0`), **4× torretas M3 (`OD 8.4 mm`, taladro `Ø4.1 × 8.0 mm` 100 % abierto
360°)**, paso de cables centrado de `22 mm` a `45°`, escotadura lateral JST-PH
de **`17.0 mm`** (`Z = 7.0..28.0 mm` en NEMA 17), USB con `Z_bot = 7.8 mm`
(ranura dual USB-C de **`26.0 mm`** en ESP32-S3), jack DC **`Ø8.5 mm`** (o
`Ø11.5 mm` DC-022 por CLI) desplazado `-1.8 mm`, cuna dual buck anidada
(`Mini-360` **y** `MP1584EN` a `>= 25.9 mm`), bahía dedicada `StepStick`
(`20×24 mm`) o DC (`25.6 mm` interior: `TB6612`/`DRV8833`/`MX1508`), cuna para
`100 µF / 35 V`, 2× pulsadores `PBS-110` **`Ø12.5 mm`** a `Z = body_d - 11.0 mm`
y **sin agujero LED lateral duplicado** (el LED va en la tapa frontal).

| Archivo STL | Dimensiones (mm) | Vol (cm³) | Motor compatible | Electrónica / Drivers |
| --- | ---: | ---: | --- | --- |
| `body_nema17_34mm_esp32_devkit.stl` | `68.0 × 128.8 × 51.6` | 124.02 | NEMA 17 (23–34 mm) | ESP32 DevKit + StepStick bay + Dual Buck + 100 µF |
| `body_nema17_40mm_esp32_devkit.stl` | `68.0 × 128.8 × 55.6` | 130.93 | NEMA 17 (40–42 mm) | ESP32 DevKit + StepStick bay + Dual Buck + 100 µF |
| `body_nema17_34mm_esp32_s3.stl` | `68.0 × 136.8 × 51.6` | 129.38 | NEMA 17 (23–34 mm) | **ESP32-S3 DevKitC-1** (dual USB-C `26.0 mm`) + StepStick + Dual Buck |
| `body_nema17_34mm_esp32_c3.stl` | `66.0 × 116.8 × 51.6` | 112.00 | NEMA 17 (23–34 mm) | ESP32-C3 SuperMini + StepStick bay + Dual Buck + 100 µF |
| `body_28byj48_esp32_c3.stl` | `62.0 × 130.8 × 47.6` | 100.48 | 28BYJ-48 | ESP32-C3 SuperMini + ULN2003 ranurado X+Y |
| `body_28byj48_esp32_devkit.stl` | `82.0 × 130.8 × 47.6` | 123.43 | 28BYJ-48 | ESP32 DevKit + ULN2003 ranurado X+Y |
| `body_dc_jga25_esp32_devkit.stl` | `70.0 × 118.8 × 71.6` | 139.43 | DC JGA25-370 (56 mm) | ESP32 DevKit + bahía DC (`25.6 mm`: `TB6612`/`DRV8833`/`MX1508`) + Dual Buck |

### 3. Tapas frontales planas (`chain_driver_cover.scad` — 7 archivos)

Placa frontal plana de **`3.6 mm`** + labio perimetral de alineación de
`1.4 mm` (`5.0 mm` total, con muesca de alivio para las tuercas M12 de los
pulsadores), **4× avellanados reales a `90°` (`Ø6.8 × 1.70 mm`, `0.00 mm²` de
voladizo)** para el cierre, **bolsillos traseros rebajados** en motores de eje
corto (`28BYJ-48`: `2.0 mm` → asiento **`1.6 mm`**, expone `8.4 mm` de eje;
`JGA25-370`: `Ø26.0 × 1.8 mm` → asiento **`1.8 mm`**, expone `10.2 mm` de eje),
2× alojamientos traseros para tuercas M3 cautivas (`±24.8 mm` / `±27.5 mm`),
ventana LED frontal **`Ø5.2 mm`** en `(body_w/2 - 15.0, -body_h/2 + 12.0)` y
rejillas separadas `+4.10 mm` de la copa del difusor.

| Archivo STL | Dimensiones (mm) | Vol (cm³) | Cuerpo pareja | Guía compatible (sep. tornillos) |
| --- | ---: | ---: | --- | --- |
| `cover_nema17_devkit_chain10.stl` | `68.0 × 128.8 × 5.0` | 28.05 | `body_nema17_{34,40}mm_esp32_devkit` | `shroud_chain10` / `shroud_chain3` (`±24.8 mm`) |
| `cover_nema17_devkit_chain6.stl` | `68.0 × 128.8 × 5.0` | 28.02 | `body_nema17_{34,40}mm_esp32_devkit` | `shroud_chain6` (`±27.5 mm`)* |
| `cover_nema17_s3_chain10.stl` | `68.0 × 136.8 × 5.0` | 29.43 | `body_nema17_34mm_esp32_s3` | `shroud_chain10` / `shroud_chain3` (`±24.8 mm`) |
| `cover_nema17_c3_chain10.stl` | `66.0 × 116.8 × 5.0` | 24.50 | `body_nema17_34mm_esp32_c3` | `shroud_chain10` / `shroud_chain3` (`±24.8 mm`) |
| `cover_28byj48_c3_chain10.stl` | `62.0 × 130.8 × 5.0` | 25.23 | `body_28byj48_esp32_c3` | `shroud_chain10` (`±24.8 mm`) |
| `cover_28byj48_devkit_chain10.stl` | `82.0 × 130.8 × 5.0` | 34.86 | `body_28byj48_esp32_devkit` | `shroud_chain10` (`±24.8 mm`) |
| `cover_dc_jga25_devkit_chain10.stl` | `70.0 × 118.8 × 5.0` | 26.91 | `body_dc_jga25_esp32_devkit` | `shroud_chain10` (`±24.8 mm`) |

> \*`chain6` en `cover_nema17_devkit_chain6.stl` y `shroud_chain6.stl` indica la
> rueda de **bolita de `6.0 mm` / paso `9.0 mm`** (EU 6 mm / ANSI #13).

### 4. Guías circulares atornillables (`chain_shroud.scad` — 3 archivos)

Pista circular 360° ininterrumpida, holgura radial `>= 1.10 mm` respecto a las
bolitas, embudos inferiores con pared mínima de **`2.22 mm`** y ventana frontal
`Ø22.0 mm` para inspección y giro manual. Se atornillan **después** de fijar el
motor y apretar el prisionero de la rueda.

| Archivo STL | Dimensiones (mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| `shroud_chain10.stl` | `59.6 × 39.6 × 20.3` | 10.05 | Pista 360° #10 / EU #10 (`ID = 29.88 mm`, `1.10 mm` holgura radial, `±24.8 mm`) |
| `shroud_chain6.stl` | `65.0 × 52.7 × 21.8` | 13.14 | Pista 360° #6 / EU 6 mm (`ID = 42.97 mm`, `1.10 mm` holgura radial, `±27.5 mm`) |
| `shroud_chain3.stl` | `59.6 × 40.5 × 18.8` | 9.51 | Pista 360° fina 3 mm / 20T (`ID = 30.77 mm`, `1.10 mm` holgura radial, `±24.8 mm`) |

### 5. Soportes universales y protector de sargento (`mounting_brackets.scad` — 5 archivos)

| Archivo STL | Dimensiones (mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| `mounting_bracket_vhb.stl` | `50.0 × 80.0 × 6.9` | 18.09 | Placa plana para cinta 3M VHB enrasada (`y_start = -37.6 mm`, tope a ras de `Y = -40.0 mm`) |
| `mounting_bracket_screw.stl` | `68.0 × 80.0 × 8.1` | 29.23 | 2 ranuras verticales M4 (`14 mm`) **solo avellanado `90°` ISO 10642 / DIN 965** (`9.4 × 2.8 mm`, `y_start = -37.6 mm`) |
| `mounting_bracket_clamp.stl` | `39.4 × 55.0 × 44.0` | 43.37 | Sargento C-clamp **`6.0–28.5 mm`** (`jaw_gap = 35.0 mm`, **`M4 × 40 mm`** + `clamp_pad`, ranura tuerca `7.45 mm` + retén `0.30 mm`) |
| `wall_spacer_5mm.stl` | `68.0 × 80.0 × 5.0` | 26.36 | Suplemento `5.0 mm` con centro sólido (máxima área VHB) y ranuras M4 compatibles |
| `clamp_pad.stl` | `12.0 × 12.0 × 6.2` | 0.37 | Capuchón protector a presión para perno M4 (`collar_od = 7.6 mm`, `bore_d = 3.95 mm`, ranuras flexibles hasta `Z = 2.2 mm`) |

### 6. Accesorios y calibración (`accessories.scad` — 5 archivos)

| Archivo STL | Dimensiones (mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| `chain_tensioner.stl` | `36.0 × 62.0 × 19.0` | 12.08 | Tensor inferior sin mejillas, labio `45.0°`, canal `6.3 mm` (`r_out = 17.0 mm`), 2× M4 CSK `Ø9.4 mm` @ `±24.0 mm` |
| `shaft_adapter_d_to_5mm.stl` | `19.6 × 19.6 × 10.0` | 2.61 | Collarín NEMA 17 D-flat (`5 / 4.5 mm`), `teardrop_cyl`, chaflán EF a perfil, tuerca M3 (`5.85 × 2.80 mm`, pared `2.03 mm`) |
| `cable_clip.stl` | `16.1 × 28.0 × 15.0` | 1.85 | Clip flexible con trasera plana (`X_min = 0.000`, espesor `1.25 mm`, `L_eff = 9.56 mm`, garganta `4.20 mm`, base `3.4 mm` M3 CSK lágrima `45°`) |
| `calibration_chain_gauge.stl` | `116.0 × 42.0 × 4.2` | 17.97 | Galga con 4 pocillos (`3.0 / 4.5 / 5.0 / 6.0 mm`, holgura `+0.35 mm`) y peines de **6 bolitas** (`4.0 / 6.0 / 6.1 / 9.0 mm`, Bold `4.2 mm`) |
| `led_diffuser.stl` | `9.8 × 9.8 × 8.9` | 0.19 | Difusor **copa hacia abajo (`Z = 0`), inserción trasera**; copa `ID = 7.45 / OD = 9.80 mm` (apta para **WS2812B 5050**, **5 mm DIP** y **3 mm DIP**), barril `Ø4.88 × 3.85 mm`, retén `Ø5.25 mm`, 2 ranuras `0.8 mm` |

## Tornillería resumida (estandarizada a `M3 × 8 mm` CSK 90°)

| Tornillo / Pieza | Cant. | Uso |
| --- | --- | --- |
| **`M3 × 8 mm` avellanados 90°** | 4 | Motor NEMA 17 a la tapa plana (`3.6 mm`, `31.0 × 31.0 mm`; ¡NO `M3 × 25 mm`!) |
| **`M3 × 8 mm` avellanados 90°** | 2 | Motor `28BYJ-48` (+ 2 tuercas M3 en `±17.5 mm`, bolsillo asiento `1.6 mm`) |
| **`M3 × 8 mm` avellanados 90°** | 2–6 | Motor `DC JGA25-370` (6 taladros `Ø3.4 mm` en círculo `Ø17.0 mm`, asiento `1.8 mm`) |
| **`M3 × 8 mm` avellanados 90°** | 4 | Cierre de tapa frontal `cover_*.stl` a cuerpo (`Ø6.8 × 1.70 mm`, `0.00 mm²` voladizo) |
| **`M3 × 8 mm`** (o `M3 × 10 mm`) + **tuerca M3** | 2 | Fijación de guía circular `shroud_chain*.stl` a las tuercas cautivas traseras de la tapa |
| Insertos térmicos M3 (**`Ø4.1 × 8.0 mm`**) | 4 | Esquinas de `body_*.stl` (pared radial `>= 2.15 mm` en 360°) |
| Tuerca hexagonal M3 (DIN 934, cautiva) | 1 | Alojamiento del collarín axial de `bead_wheel_*.stl` |
| Prisionero `M3 × 6 mm` | 1 | Fijación de la rueda al eje (montar **collar-first** en `28BYJ-48` y `JGA25-370`) |
| Tornillos pared **`M4` avellanados 90°** | 2 | Solo con `mounting_bracket_screw.stl` (**ISO 10642 / DIN 965**, ranura `9.4 × 2.8 mm`) |
| Perno **`M4 × 40 mm`** + tuerca M4 + `clamp_pad.stl` | 1 | Solo con `mounting_bracket_clamp.stl` (marcos de **`6.0–28.5 mm`**) |

## Flujo de regeneración y verificación

```bash
# Limpiar y regenerar los 33 STLs (falla ante cualquier warning/error de OpenSCAD)
bash 3d-models/build_stls.sh

# Auditar integridad de malla + las 8 auditorías mecánicas/colisión/DFM/cinemática
python3 3d-models/verify_stls.py
```

Para cadenas especiales (ej. `5.0 mm` / `7.0 mm` pitch), imprime primero
`calibration_chain_gauge.stl`, ajusta las variables en OpenSCAD Customizer o vía
CLI `-D`, e imprime únicamente tu rueda de prueba. Ejemplos en
[`3d-models/README.md`](../3d-models/README.md).
