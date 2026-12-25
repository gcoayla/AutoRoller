# Modelos 3D — Suite Paramétrica AutoRoller

Esta carpeta contiene la suite completa de modelos **OpenSCAD paramétricos** (`.scad`) y **28 archivos `.stl` pre-renderizados y verificados con `trimesh`** en [`stl/`](stl/) listos para imprimir en FDM sin soportes.

Todas las piezas comparten una biblioteca común ([`autoroller_lib.scad`](autoroller_lib.scad)) que garantiza compatibilidad dimensional exacta entre carcasas, tapas, ruedas dentadas y soportes de montaje rápido.

---

## ⚙️ Especificaciones generales de impresión (FDM)

- **Orientación**: todas las piezas vienen orientadas **planas sobre la cama (`Z = 0`)** y diseñadas para imprimirse **sin soportes**.
- **Material recomendado**: **PETG** (resiste mejor la radiación solar junto a la ventana y el calor del driver). PLA válido si no recibe sol directo intenso.
- **Boquilla / capa**: `0.4 mm` nozzle · `0.2 mm` altura de capa.
- **Perímetros**: `4` perímetros (especialmente crítico en ruedas dentadas y el sargento C-clamp).
- **Relleno (infill)**:
  - Ruedas dentadas (`bead_wheel_*.stl`), `chain_tensioner`, `shaft_adapter`, `mounting_bracket_clamp`: **50 % giroide**.
  - Carcasas (`body_*`), tapas (`cover_*`), soportes planos (`vhb`, `screw`, `wall_spacer`), accesorios: **25–30 % giroide**.
- **Tolerancias FDM incorporadas**: `+0.30–0.40 mm` en ranuras/alojamientos de PCB, `+0.25–0.30 mm` en ejes/tornillos/cola de milano, chaflán de `0.6 mm × 45°` anti *elephant-foot* en la entrada del eje de cada rueda.

---

## 🔩 Arquitectura modular y montaje

### Sistema universal de anclaje rápido (doble cola de milano)
Todas las carcasas (`body_*.stl`) integran en su pared trasera (`Z = 0 .. 3.2 mm`, con `2.2 mm` de respaldo macizo) **dos ranuras hembra en cola de milano a 45°** abiertas por abajo y cerradas por arriba (`42 mm` de recorrido, separación `22 mm`). Todos los soportes (`mounting_bracket_*.stl`) comparten los **dos rieles macho idénticos** con:
- Holgura deslizante exacta de **`0.30 mm` por flanco** y **`0.25 mm` en el techo**.
- **Tope inferior** de `2.0 mm` y chaflán de entrada a 45° para colgar/descolgar el módulo a ciegas en segundos.
- Impresión plana en `Z = 0` **sin soportes** (en el C-clamp, tanto el arco como los rieles se extruyen en vertical sobre la cama para máxima resistencia a flexión).

### Flujo de ensamblaje (carcasa + tapa + motor + rueda)
Para garantizar impresión **100 % sin soportes** y evitar encerrar el motor dentro de una caja cerrada:
1. Inserta **4 insertos roscados M3 por calor** (`Ø4.1 × 6 mm`) en las 4 esquinas del cuerpo (`body_*.stl`).
2. Coloca la electrónica en la bahía inferior (ESP32, StepStick/ULN2003, Mini-360, jack DC, 2 pulsadores de 12 mm y LED lateral opcional).
3. Atornilla el motor a la **placa frontal de `3.5 mm` integrada en la tapa (`cover_*.stl`)**:
   - **NEMA 17**: 4× `M3 × 8 mm` avellanados (patrón exacto `31.0 × 31.0 mm`, boss `Ø22.8 mm`). Quedan enrasados incluso dentro de la cubierta de cadena #6.
   - **28BYJ-48**: 2× `M3 × 6 mm` avellanados (orejas a `35.0 mm`, boss desplazado `Ø9.6 mm`).
   - **JGA25-370**: 2× `M3 × 6 mm` avellanados (patrón `17.0 mm`, boss `Ø7.5 mm`).
4. Desliza el motor dentro de la cuna abierta del cuerpo y cierra la tapa con 4× `M3 × 8 mm`.
5. Encaja la rueda dentada (`bead_wheel_*.stl`) en el eje del motor, coloca la tuerca **M3 cautiva** en la ranura superior del collarín y aprieta el prisionero M3 a través del agujero superior de `Ø4.6 mm` de la guía circular.
6. Introduce la cadena de bolitas por las ranuras tangentes inferiores y cuelga el AutoRoller en el soporte de ventana.

---

## 📦 Catálogo completo de archivos STL (28 piezas verificadas)

Todas las dimensiones proceden directamente de [`verify_stls.py`](verify_stls.py) (`trimesh`: *watertight*, volumen positivo, 1 único componente conectado y `Zmin = 0.000 mm`).

### 1. Ruedas dentadas de cadena (`bead_wheel.scad` → `stl/`)

Incluyen diámetro primitivo cordal exacto (`pitch / sin(180° / teeth)`), bolsillos abiertos radialmente (`outer_d = pitch_d + 0.72 * bead_d`), garganta continua de cordón a 45° (`rotate_extrude`), altura autoescalada con bridas fuertes de `2.2 mm`, y collarín axial dedicado con prisionero M3 + tuerca hexagonal cautiva.

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Cadena / Dientes | Eje compatible |
| --- | ---: | ---: | --- | --- |
| [`stl/bead_wheel_4.5mm_nema17.stl`](stl/bead_wheel_4.5mm_nema17.stl) | `26.4 × 26.4 × 17.1` | 5.27 | #10 (`4.5 / 6.0 mm`), 12 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_4.5mm_eu61_nema17.stl`](stl/bead_wheel_4.5mm_eu61_nema17.stl) | `26.8 × 26.8 × 17.1` | 5.40 | EU #10 (`4.5 / 6.1 mm`), 12 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_6mm_nema17.stl`](stl/bead_wheel_6mm_nema17.stl) | `39.1 × 39.1 × 18.6` | 11.51 | #6 (`6.0 / 9.0 mm`), 12 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_3mm_nema17.stl`](stl/bead_wheel_3mm_nema17.stl) | `20.1 × 20.1 × 15.6` | 3.33 | Fina (`3.0 / 4.0 mm`), 14 dientes | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_4.5mm_28byj48.stl`](stl/bead_wheel_4.5mm_28byj48.stl) | `22.7 × 22.7 × 14.6` | 3.55 | #10 (`4.5 / 6.0 mm`), 10 dientes | 28BYJ-48 doble plano (`5 / 3.0 mm`) |
| [`stl/bead_wheel_6mm_28byj48.stl`](stl/bead_wheel_6mm_28byj48.stl) | `33.4 × 33.4 × 16.1` | 7.94 | #6 (`6.0 / 9.0 mm`), 10 dientes | 28BYJ-48 doble plano (`5 / 3.0 mm`) |
| [`stl/bead_wheel_4.5mm_dc6mm.stl`](stl/bead_wheel_4.5mm_dc6mm.stl) | `26.4 × 26.4 × 17.1` | 5.33 | #10 (`4.5 / 6.0 mm`), 12 dientes | DC JGA25-370 D-flat (`6 / 5.5 mm`) |

### 2. Cuerpos de carcasa (`chain_driver_body.scad` → `stl/`)

Incluyen pared trasera de `5.4 mm` con doble cola de milano, tabique interno ventilado con paso de cables, cunas/soportes según hoja de datos (DevKit 30/38 pines y D1 Mini, ESP32-C3 SuperMini, StepStick, Mini-360/MP1584, espacio para condensador 100 µF, ULN2003 con orejas ranuradas `26 × 29 mm`), 2× pulsadores `Ø12.3 mm`, jack DC `Ø8.2 mm` (pared interna rebajada a `2.5 mm`), LED `Ø5.3 mm` y 4× torretas M3 para insertos por calor.

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Motor compatible | Electrónica / Drivers |
| --- | ---: | ---: | --- | --- |
| [`stl/body_nema17_34mm_esp32_devkit.stl`](stl/body_nema17_34mm_esp32_devkit.stl) | `62.0 × 112.0 × 40.4` | 85.36 | NEMA 17 (23–34 mm) | ESP32 DevKit v1/38p + StepStick + Mini-360 |
| [`stl/body_nema17_40mm_esp32_devkit.stl`](stl/body_nema17_40mm_esp32_devkit.stl) | `62.0 × 112.0 × 47.4` | 95.45 | NEMA 17 (hasta 40 mm) | ESP32 DevKit v1/38p + StepStick + Mini-360 |
| [`stl/body_nema17_34mm_esp32_c3.stl`](stl/body_nema17_34mm_esp32_c3.stl) | `54.0 × 100.0 × 40.4` | 67.37 | NEMA 17 (23–34 mm) | ESP32-C3 SuperMini + StepStick + Mini-360 |
| [`stl/body_28byj48_esp32_c3.stl`](stl/body_28byj48_esp32_c3.stl) | `50.0 × 112.8 × 29.4` | 54.84 | 28BYJ-48 | ESP32-C3 SuperMini + ULN2003 |
| [`stl/body_28byj48_esp32_devkit.stl`](stl/body_28byj48_esp32_devkit.stl) | `78.0 × 109.8 × 29.4` | 77.10 | 28BYJ-48 | ESP32 DevKit v1/38p + ULN2003 |
| [`stl/body_dc_jga25_esp32_devkit.stl`](stl/body_dc_jga25_esp32_devkit.stl) | `62.0 × 102.8 × 59.4` | 99.74 | DC JGA25-370 (54 mm) | ESP32 DevKit v1 + TB6612/L298N mini + Mini-360 |

### 3. Tapas frontales con guía de cadena (`chain_driver_cover.scad` → `stl/`)

Integran la placa de montaje de motor de `3.5 mm`, la guía circular anti-descarrilamiento (`ID = wheel_od + 2.8 mm`), ranuras tangentes inferiores abocinadas, puerto superior `Ø4.6 mm` para llave Allen del prisionero, rejillas de ventilación, ventana `Ø5.2 mm` para [`led_diffuser.stl`](stl/led_diffuser.stl) y marca direccional en relieve.

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Carcasa pareja | Rueda / Cadena |
| --- | ---: | ---: | --- | --- |
| [`stl/cover_nema17_devkit_chain10.stl`](stl/cover_nema17_devkit_chain10.stl) | `62.0 × 112.0 × 20.6` | 23.95 | `body_nema17_{34,40}mm_esp32_devkit` | #10 (`4.5 mm`) |
| [`stl/cover_nema17_devkit_chain6.stl`](stl/cover_nema17_devkit_chain6.stl) | `62.0 × 112.0 × 22.1` | 25.90 | `body_nema17_{34,40}mm_esp32_devkit` | #6 (`6.0 mm`) |
| [`stl/cover_nema17_c3_chain10.stl`](stl/cover_nema17_c3_chain10.stl) | `54.0 × 100.0 × 20.6` | 19.12 | `body_nema17_34mm_esp32_c3` | #10 (`4.5 mm`) |
| [`stl/cover_28byj48_c3_chain10.stl`](stl/cover_28byj48_c3_chain10.stl) | `50.0 × 112.8 × 18.1` | 20.18 | `body_28byj48_esp32_c3` | #10 (`4.5 mm`, 10 dientes) |
| [`stl/cover_28byj48_devkit_chain10.stl`](stl/cover_28byj48_devkit_chain10.stl) | `78.0 × 109.8 × 18.1` | 30.18 | `body_28byj48_esp32_devkit` | #10 (`4.5 mm`, 10 dientes) |
| [`stl/cover_dc_jga25_devkit_chain10.stl`](stl/cover_dc_jga25_devkit_chain10.stl) | `62.0 × 102.8 × 20.6` | 23.70 | `body_dc_jga25_esp32_devkit` | #10 (`4.5 mm`, 6 mm D-flat) |

### 4. Soportes universales de montaje rápido (`mounting_brackets.scad` → `stl/`)

Compatibles con **todas** las carcasas `body_*.stl`.

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| [`stl/mounting_bracket_vhb.stl`](stl/mounting_bracket_vhb.stl) | `56.0 × 80.0 × 6.9` | 20.03 | Placa plana para cinta 3M VHB + cola de milano doble + tope inferior |
| [`stl/mounting_bracket_screw.stl`](stl/mounting_bracket_screw.stl) | `64.0 × 80.0 × 7.3` | 23.55 | Montaje con tornillos y 2 ranuras verticales M4 de `14 mm` avellanadas (ajuste de tensión) |
| [`stl/mounting_bracket_clamp.stl`](stl/mounting_bracket_clamp.stl) | `37.4 × 50.2 × 44.0` | 39.16 | Sargento sin taladros ni pegamento (mordaza `12–28 mm`, perno M4×25 + tuerca cautiva) |
| [`stl/wall_spacer_5mm.stl`](stl/wall_spacer_5mm.stl) | `64.0 × 80.0 × 5.0` | 19.52 | Suplemento de alineación de `5.0 mm` (con ranuras M4 compatibles) |

### 5. Accesorios y calibración (`accessories.scad` → `stl/`)

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| [`stl/chain_tensioner.stl`](stl/chain_tensioner.stl) | `34.0 × 46.0 × 16.0` | 8.33 | Tensor inferior de cadena (VHB o 2 tornillos) con guía curva en U para #10 y #6 |
| [`stl/shaft_adapter_d_to_5mm.stl`](stl/shaft_adapter_d_to_5mm.stl) | `12.0 × 12.0 × 12.0` | 0.60 | Casquillo espaciador / adaptador D-flat (`5 / 4.5 mm`) con brida base y paso M3 |
| [`stl/cable_clip.stl`](stl/cable_clip.stl) | `9.6 × 24.0 × 14.0` | 1.30 | Clip a presión para cable DC (`3.5–5.0 mm`), impreso de lado para máxima flexibilidad |
| [`stl/calibration_chain_gauge.stl`](stl/calibration_chain_gauge.stl) | `104.0 × 38.0 × 4.2` | 15.74 | Galga de bolsillo con pocillos (`3.0 / 4.5 / 5.0 / 6.0 mm`) y peines de paso de 3 bolitas (`4.0 / 6.0 / 6.1 / 9.0 mm`) |
| [`stl/led_diffuser.stl`](stl/led_diffuser.stl) | `7.2 × 7.2 × 5.2` | 0.09 | Difusor / guía de luz a presión para ventana `Ø5.2 mm` (imprimir en PETG translúcido/blanco) |

---

## 🛠️ Personalización en OpenSCAD y regeneración automática

Todos los archivos `.scad` incluyen bloques `/* [Sección] */` compatibles con el **Customizer** de OpenSCAD GUI, y también pueden exportarse desde terminal:

```bash
# 1. Regenerar TODOS los 28 STLs (falla si OpenSCAD emite warnings o errores)
bash 3d-models/build_stls.sh

# 2. Auditar malla, watertightness, volumen, Z=0, componentes y dimensiones
python3 3d-models/verify_stls.py
```

### Ejemplos de variantes personalizadas por CLI

```bash
# Rueda custom para cadena 5.0 mm / 7.0 mm pitch en NEMA 17
openscad -o custom_wheel.stl \
    -D 'bead_d=5.0' -D 'pitch=7.0' -D 'teeth=12' -D 'groove_w=2.0' \
    -D 'shaft_type="d_flat"' 3d-models/bead_wheel.scad

# Carcasa NEMA 17 de 34 mm con jack DC grande de Ø11.2 mm
openscad -o custom_body.stl \
    -D 'motor_type="nema17"' -D 'motor_len=35' -D 'mcu_type="esp32_devkit"' \
    -D 'barrel_jack_d=11.2' 3d-models/chain_driver_body.scad

# Tapa NEMA 17 + ESP32-C3 para cadena EU 6.1 mm
openscad -o custom_cover.stl \
    -D 'motor_type="nema17"' -D 'mcu_type="esp32_c3"' -D 'chain_preset="eu61"' \
    3d-models/chain_driver_cover.scad
```

### Ajuste rápido de cadena
1. Imprime primero [`stl/calibration_chain_gauge.stl`](stl/calibration_chain_gauge.stl) (~10 min) para identificar diámetro y paso exactos (`6.0 mm` vs `6.1 mm` se nota de inmediato en los peines de 3 bolitas).
2. Imprime únicamente tu rueda (`stl/bead_wheel_*.stl`) y pruébala a mano con tu cadena.
3. Si entra dura, sube `clearance` de `0.25` a `0.35`. Si patina o roza el cordón, ajusta `groove_w` (`±0.2 mm`).

---

## 🌐 Modelos abiertos de referencia (alternativas comunitarias)

Si prefieres explorar diseños externos de la comunidad:

- [**Minimalistic Motorized Roller Blinds — NEMA 17**](https://www.printables.com/model/465889-minimalistic-motorized-roller-blinds-nema-17-stepp) (Lush, Printables) — NEMA 17 + TMC2209, cadena EU 4.5 / 6.1 mm.
- [**SmartBlinds Pro**](https://www.printables.com/model/1529757-smartblinds-pro-automate-your-roller-blinds) (fluetke, Printables) — 28BYJ-48 + LOLIN C3 Mini.
- [**AM43 Variable Drive Pulleys**](https://www.printables.com/model/492121-am43-blind-motor-variable-drive-pulleys-for-beaded) (Printables) — colección de poleas para cadenas variadas.
- [**Automatic Smart Roller Blinds Mod**](https://www.printables.com/model/1107892-automatic-smart-roller-blinds-mod) · [**Smart IKEA Roller Blinds**](https://www.printables.com/model/291966-smart-ikea-roller-blinds) · [**Motorized Roller Blinds (Leroy Merlin)**](https://www.thingiverse.com/thing:4093205).
