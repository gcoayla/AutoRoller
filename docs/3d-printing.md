# Piezas a imprimir en 3D

AutoRoller usa el **mecanismo de tirador de cadena de bolitas**: un módulo
compacto que cuelga junto a tu estor mediante doble cola de milano, aloja el
motor y la electrónica, y mueve la cadena con una rueda dentada. **No desmontas
nada de la cortina.**

Toda la suite paramétrica está en [`3d-models/`](../3d-models/README.md): **5
archivos OpenSCAD principales** (más la librería compartida
[`autoroller_lib.scad`](../3d-models/autoroller_lib.scad)) y **28 archivos
`.stl` pre-renderizados y verificados con `trimesh`** en
[`3d-models/stl/`](../3d-models/stl/).

## Arquitectura modular

```
       ┌────────────────────────┐
       │  Bracket universal     │ ←── VHB / tornillos M4 / sargento C-clamp
       │ (mounting_bracket_*)   │     (opcional: wall_spacer_5mm.stl)
       └─────────┬──────────────┘
                 │ doble cola de milano (42 mm recorrido, sep. 22 mm)
       ┌─────────┴──────────────┐
       │   Cuerpo (body_*.stl)  │ ←── 4× insertos M3 térmicos (esquinas)
       │  • Bahía electrónica   │     ESP32 / C3 + driver + Mini-360 + jack Ø8.2
       │  • Cuna abierta motor  │     2× pulsadores Ø12.3 + LED Ø5.3
       └─────────┬──────────────┘
                 │ 4× M3×8 (cierra tapa)
       ┌─────────┴──────────────┐
       │   Tapa (cover_*.stl)   │ ←── Placa frontal 3.5 mm integrada:
       │  • Motor (4× M3×8 inv.)│     NEMA 17 / 28BYJ-48 / JGA25-370
       │  • Rueda dentada       │ ←── bead_wheel_*.stl (tuerca M3 cautiva + prisionero)
       │  • Guía circular       │     + puerto superior Allen Ø4.6 mm + led_diffuser.stl
       └─────────┬──────────────┘
                 │ ranuras tangentes inferiores
              cadena de bolitas del estor (bucle)
                 │
                 ▼ (opcional: chain_tensioner.stl)
```

## Parámetros generales de impresión (FDM)

- **Orientación**: las **28 piezas** vienen apoyadas planas en **`Z = 0`** y
  diseñadas para imprimirse **100 % sin soportes**.
- **Material**: **PETG** recomendado (aguanta sol y calor junto a la ventana y
  calor del driver). PLA solo si no recibe sol directo intenso.
- **Boquilla / capa**: `0.4 mm` · `0.2 mm` de altura de capa.
- **Perímetros**: `4` perímetros (esencial en ruedas y C-clamp).
- **Relleno (infill)**:
  - **50 % giroide**: `bead_wheel_*.stl`, `chain_tensioner.stl`,
    `shaft_adapter_d_to_5mm.stl`, `mounting_bracket_clamp.stl`.
  - **25–30 % giroide**: `body_*.stl`, `cover_*.stl`, brackets planos,
    accesorios.
- **Tolerancias ya integradas**: `+0.30–0.40 mm` en alojamientos de PCB,
  `+0.25–0.30 mm` en ejes y cola de milano (`0.30 mm` flanco, `0.25 mm` techo),
  y chaflán `0.6 mm × 45°` anti *elephant-foot* en el eje de las ruedas.

## Archivos paramétricos (`.scad`) y scripts de verificación

| Archivo | Contenido |
| --- | --- |
| [`3d-models/autoroller_lib.scad`](../3d-models/autoroller_lib.scad) | Constantes compartidas, calculadora dimensional y módulos de cola de milano |
| [`3d-models/bead_wheel.scad`](../3d-models/bead_wheel.scad) | Ruedas dentadas de cadena con collarín axial y tuerca M3 cautiva |
| [`3d-models/chain_driver_body.scad`](../3d-models/chain_driver_body.scad) | Cuerpos de carcasa con doble cola de milano, tabique ventilado y cuna de motor |
| [`3d-models/chain_driver_cover.scad`](../3d-models/chain_driver_cover.scad) | Tapas frontales con placa de motor (`3.5 mm`), guía circular y acceso Allen |
| [`3d-models/mounting_brackets.scad`](../3d-models/mounting_brackets.scad) | Soportes universales VHB, tornillo M4, sargento C-clamp y separador 5 mm |
| [`3d-models/accessories.scad`](../3d-models/accessories.scad) | Tensor, adaptador de eje, clip de cable, galga de cadena y difusor LED |
| [`3d-models/build_stls.sh`](../3d-models/build_stls.sh) | Regenera los **28 STLs** fallando si OpenSCAD emite cualquier warning o error |
| [`3d-models/verify_stls.py`](../3d-models/verify_stls.py) | Audita con `trimesh`: malla *watertight*, volumen positivo, 1 componente y `Zmin = 0.000` |

## Catálogo completo de los 28 STLs (`3d-models/stl/`)

### 1. Ruedas dentadas (`bead_wheel.scad` — 7 archivos)

| Archivo STL | Dimensiones (mm) | Cadena / Dientes | Eje compatible |
| --- | ---: | --- | --- |
| `bead_wheel_4.5mm_nema17.stl` | `26.4 × 26.4 × 17.1` | ANSI #10 (`4.5 / 6.0 mm`), 12 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_4.5mm_eu61_nema17.stl` | `26.8 × 26.8 × 17.1` | ANSI #10 EU (`4.5 / 6.1 mm`), 12 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_6mm_nema17.stl` | `39.1 × 39.1 × 18.6` | EU 6 mm / #13 (`6.0 / 9.0 mm`), 12 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_3mm_nema17.stl` | `20.1 × 20.1 × 15.6` | ANSI #6 fina (`3.0 / 4.0 mm`), 14 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| `bead_wheel_4.5mm_28byj48.stl` | `22.7 × 22.7 × 14.6` | ANSI #10 (`4.5 / 6.0 mm`), 10 dientes | 28BYJ-48 doble plano (`5 / 3.0 mm`) |
| `bead_wheel_6mm_28byj48.stl` | `33.4 × 33.4 × 16.1` | EU 6 mm / #13 (`6.0 / 9.0 mm`), 10 dientes | 28BYJ-48 doble plano (`5 / 3.0 mm`) |
| `bead_wheel_4.5mm_dc6mm.stl` | `26.4 × 26.4 × 17.1` | ANSI #10 (`4.5 / 6.0 mm`), 12 dientes | DC JGA25-370 D-flat (`6 / 5.5 mm`) |

### 2. Cuerpos de carcasa (`chain_driver_body.scad` — 6 archivos)

Pared trasera de `5.4 mm` con doble ranura hembra de cola de milano (`42 mm`),
tabique interno ventilado, alojamiento para ESP32 / C3, driver, Mini-360,
condensador `100 µF`, jack DC `Ø8.2 mm`, 2 pulsadores `Ø12.3 mm`, ventana LED
`Ø5.3 mm` y 4 torretas M3 para insertos térmicos.

| Archivo STL | Dimensiones (mm) | Motor | Electrónica |
| --- | ---: | --- | --- |
| `body_nema17_34mm_esp32_devkit.stl` | **`62.0 × 112.0 × 40.4`** | NEMA 17 (23–34 mm) | ESP32 DevKit v1/38p + StepStick + Mini-360 |
| `body_nema17_40mm_esp32_devkit.stl` | `62.0 × 112.0 × 47.4` | NEMA 17 (hasta 40 mm) | ESP32 DevKit v1/38p + StepStick + Mini-360 |
| `body_nema17_34mm_esp32_c3.stl` | `54.0 × 100.0 × 40.4` | NEMA 17 (23–34 mm) | ESP32-C3 SuperMini + StepStick + Mini-360 |
| `body_28byj48_esp32_c3.stl` | `50.0 × 112.8 × 29.4` | 28BYJ-48 | ESP32-C3 SuperMini + ULN2003 |
| `body_28byj48_esp32_devkit.stl` | `78.0 × 109.8 × 29.4` | 28BYJ-48 | ESP32 DevKit v1/38p + ULN2003 |
| `body_dc_jga25_esp32_devkit.stl` | `62.0 × 102.8 × 59.4` | DC JGA25-370 (54 mm) | ESP32 DevKit v1 + TB6612/L298N mini + Mini-360 |

### 3. Tapas frontales con guía de cadena (`chain_driver_cover.scad` — 6 archivos)

| Archivo STL | Dimensiones (mm) | Cuerpo pareja | Cadena / rueda |
| --- | ---: | --- | --- |
| `cover_nema17_devkit_chain10.stl` | `62.0 × 112.0 × 20.6` | `body_nema17_{34,40}mm_esp32_devkit` | ANSI #10 (`4.5 mm`) |
| `cover_nema17_devkit_chain6.stl` | `62.0 × 112.0 × 22.1` | `body_nema17_{34,40}mm_esp32_devkit` | EU 6 mm / #13 (`6.0 mm`)* |
| `cover_nema17_c3_chain10.stl` | `54.0 × 100.0 × 20.6` | `body_nema17_34mm_esp32_c3` | ANSI #10 (`4.5 mm`) |
| `cover_28byj48_c3_chain10.stl` | `50.0 × 112.8 × 18.1` | `body_28byj48_esp32_c3` | ANSI #10 (`4.5 mm`, 10 dientes) |
| `cover_28byj48_devkit_chain10.stl` | `78.0 × 109.8 × 18.1` | `body_28byj48_esp32_devkit` | ANSI #10 (`4.5 mm`, 10 dientes) |
| `cover_dc_jga25_devkit_chain10.stl` | `62.0 × 102.8 × 20.6` | `body_dc_jga25_esp32_devkit` | ANSI #10 (`4.5 mm`, 6 mm D-flat) |

> \*`chain6` en el nombre de `cover_nema17_devkit_chain6.stl` indica la rueda de
> **bolita de 6.0 mm / paso 9.0 mm** (EU 6 mm / ANSI #13).

### 4. Soportes universales de doble cola de milano (`mounting_brackets.scad` — 4 archivos)

| Archivo STL | Dimensiones (mm) | Uso |
| --- | ---: | --- |
| `mounting_bracket_vhb.stl` | `56.0 × 80.0 × 6.9` | Placa plana para cinta 3M VHB 4910 |
| `mounting_bracket_screw.stl` | `64.0 × 80.0 × 7.3` | 2 ranuras verticales M4 de `14 mm` avellanadas (permite tensar) |
| `mounting_bracket_clamp.stl` | `37.4 × 50.2 × 44.0` | Sargento C-clamp sin taladros ni pegamento (mordaza `12–28 mm`, M4×25 + tuerca cautiva) |
| `wall_spacer_5mm.stl` | `64.0 × 80.0 × 5.0` | Separador de alineación de `5.0 mm` compatible con ranuras M4 |

### 5. Accesorios y calibración (`accessories.scad` — 5 archivos)

| Archivo STL | Dimensiones (mm) | Descripción |
| --- | ---: | --- |
| `chain_tensioner.stl` | `34.0 × 46.0 × 16.0` | Tensor inferior de cadena (VHB o 2 tornillos) para bolita 4.5 y 6.0 mm |
| `shaft_adapter_d_to_5mm.stl` | `12.0 × 12.0 × 12.0` | Casquillo espaciador / adaptador D-flat (`5 / 4.5 mm`) |
| `cable_clip.stl` | `9.6 × 24.0 × 14.0` | Clip a presión para cable DC (`3.5–5.0 mm`) |
| `calibration_chain_gauge.stl` | `104.0 × 38.0 × 4.2` | Galga de bolsillo con pocillos (`3.0 / 4.5 / 5.0 / 6.0 mm`) y peines (`4.0 / 6.0 / 6.1 / 9.0 mm`) |
| `led_diffuser.stl` | `7.2 × 7.2 × 5.2` | Difusor a presión para ventana `Ø5.2 mm` (PETG translúcido/blanco) |

## Tornillería resumida

| Tornillo / Pieza | Cant. | Uso |
| --- | --- | --- |
| `M3 × 8 mm` avellanados | 4 | Motor NEMA 17 a la placa frontal (`3.5 mm`) de `cover_*.stl` (¡NO `M3 × 25`!) |
| `M3 × 6 mm` avellanados | 2 | Solo para 28BYJ-48 o DC JGA25-370 a la tapa |
| `M3 × 8 mm` | 4 | Cierre de tapa frontal a cuerpo |
| Insertos térmicos M3 (`Ø4.1 × 6 mm`) | 4 | Esquinas de `body_*.stl` |
| Tuerca hexagonal M3 (cautiva) | 1 | Alojamiento del collarín axial de `bead_wheel_*.stl` |
| Prisionero `M3 × 6 mm` | 1 | Fijación de la rueda al eje (apretable por el puerto `Ø4.6 mm`) |
| Tornillos pared `M4` | 2 | Solo si usas `mounting_bracket_screw.stl` |
| Perno `M4 × 25` + tuerca M4 | 1 | Solo si usas `mounting_bracket_clamp.stl` |

## Flujo de regeneración y verificación

```bash
# Regenerar los 28 STLs (falla ante cualquier warning/error de OpenSCAD)
bash 3d-models/build_stls.sh

# Auditar mallas con trimesh (watertight, volumen, componentes, Z=0)
python3 3d-models/verify_stls.py
```

Para cadenas especiales (ej. `5.0 mm` / `7.0 mm` pitch), imprime primero
`calibration_chain_gauge.stl`, ajusta las variables en OpenSCAD Customizer o vía
CLI `-D`, e imprime únicamente tu rueda de prueba. Ejemplos en
[`3d-models/README.md`](../3d-models/README.md).
