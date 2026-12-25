# Modelos 3D — Suite Paramétrica AutoRoller

Esta carpeta contiene la suite completa re-ingenierizada de modelos **OpenSCAD paramétricos** (`.scad`) y **33 archivos `.stl` pre-renderizados y auditados** en [`stl/`](stl/) listos para imprimir en FDM **sin soportes**.

Todas las piezas comparten una biblioteca común ([`autoroller_lib.scad`](autoroller_lib.scad)) que garantiza tolerancias FDM exactas, compatibilidad dimensional entre carcasas, tapas, guías de cadena independientes y soportes de montaje rápido, cero colisiones internas y acople positivo incluso en motores de eje corto (`28BYJ-48` y `DC JGA25-370`).

---

## ⚙️ Especificaciones generales de impresión (FDM)

- **Orientación**: todas las piezas vienen orientadas **planas sobre la cama (`Z = 0`)** y diseñadas para imprimirse **sin soportes** (`0.00 mm²` de voladizos `> 50°` en **todas las 7 tapas**, tensor, difusor LED, clip de cable, collarín de eje, capuchón `clamp_pad`, C-clamp, soportes y galga; techos tipo lágrima a `45°` en bolsillos de bolitas, perforaciones de pulsadores/jack/M3/M4 y ranuras internas).
- **Material recomendado**: **PETG** (estabilidad térmica frente a radiación solar y drivers StepStick). Usar PETG translúcido/blanco para [`led_diffuser.stl`](stl/led_diffuser.stl).
- **Boquilla / capa**: `0.4 mm` nozzle · `0.2 mm` altura de capa.
- **Perímetros**: `4` perímetros (crítico en ruedas dentadas, collarín y sargento C-clamp).
- **Relleno (infill)**:
  - Ruedas dentadas (`bead_wheel_*.stl`), `chain_tensioner`, `shaft_adapter_d_to_5mm`, `mounting_bracket_clamp`: **50 % giroide**.
  - Carcasas (`body_*`), tapas (`cover_*`), guías (`shroud_*`), soportes planos (`vhb`, `screw`, `wall_spacer_5mm`, `clamp_pad`) y accesorios: **25–30 % giroide**.
- **Tolerancias FDM incorporadas**:
  - Ejes de motor: **`+0.35 mm`** (`shaft_clr`). Bolsillos de cadena: **`+0.25 mm`** (`bead_clr`).
  - Cola de milano universal: **`0.30 mm` perpendicular exacta** (`0.42 mm` en X a `45°`), **`0.55 mm` de holgura de techo** para compensar *bridging* de PETG y chaflán anti *elephant-foot* de **`0.5 mm`** en `Z = 0`.
  - Alojamientos de PCB con pestañas estrechas de **`0.7 mm`** que libran completamente las filas de pines (`±12.7 mm` en DevKit/S3, `±7.62 mm` en C3, `±6.35 mm` en StepStick).

---

## 🔩 Arquitectura modular y ensamblaje

### 1. Sistema universal de anclaje rápido (doble cola de milano)
Todas las carcasas (`body_*.stl`) integran en su pared trasera de `5.6 mm` **dos ranuras hembra en cola de milano a 45°** de `3.5 mm` de profundidad (con `2.1 mm` de respaldo macizo, `42 mm` de recorrido, separación `22 mm` y alivio de `0.5 mm` en `Z = 0`). Todos los soportes (`mounting_bracket_*.stl`) comparten los **dos rieles macho idénticos** (`2.95 mm` de altura, tope inferior de `2.2 mm`, chaflán de entrada de `1.4 mm × 45°`). En los soportes planos (`vhb` y `screw`), los rieles arrancan en **`Y = -37.6 mm`** para que el tope quede enrasado con el borde inferior (`Y = -40.0 mm`) sin cola sobrante.

### 2. Arquitectura de guía de cadena en dos piezas (tapa plana + `shroud_*`)
La guía circular anti-descarrilamiento (`chain_shroud.scad`) se separa de la tapa frontal (`chain_driver_cover.scad`) para ofrecer:
- **Acceso 100 % libre** a todos los tornillos del motor y al prisionero de la rueda durante el montaje.
- **Pista circular 360° ininterrumpida** (cero agujeros de tornillo atravesando el paso de la cadena), con **`>= 1.1 mm` de holgura radial** respecto a las bolitas (`shroud_id = pitch_d + bead_d + 2.2 mm`), embudos inferiores abocinados con pared mínima de **`2.22 mm`** y ventana frontal central `Ø22.0 mm` para inspección y giro manual.
- Fijación con **2× `M3 × 10 mm`** desde el frente hacia las tuercas M3 cautivas en la cara trasera de la tapa (**`±24.8 mm`** en `chain10`/`eu61`/`chain3` — la tuerca `X_in = 21.95 mm` libra la placa metálica NEMA 17 de `42.3 mm` por **`+0.80 mm`** y el vástago por `+2.15 mm` — y **`±27.5 mm`** en `chain6`).

### 3. Flujo de ensamblaje
1. Inserta **4 insertos roscados M3 por calor** (`Ø4.1 × 8.0 mm`) en las 4 esquinas del cuerpo (`body_*.stl`, pared radial `>= 2.15 mm` en 360°).
2. Inserta el difusor [`led_diffuser.stl`](stl/led_diffuser.stl) (impreso **con la copa colectora hacia abajo** en `Z = 0`, cero techo plano!) **desde el interior de la tapa** hasta que la lengüeta elástica `Ø5.25 mm` encaje en la ventana frontal `Ø5.2 mm` (`+0.25 mm` de margen axial tras `3.6 mm` de tapa; copa `Ø7.45 mm` ID / `Ø9.80 mm` OD apta para **WS2812B 5050** diagonal `7.07 mm`, **5 mm DIP** brida `5.9 mm` y **3 mm DIP**). La ventana se sitúa en `(body_w/2 - 15.0, -body_h/2 + 12.0)` librando el boss BR por **`+2.55 mm`** y las rejillas por **`+4.10 mm`**.
3. Instala la electrónica en la bahía inferior (plataforma inferior despejada con USB a `Z_bot = 7.8 mm`, ranura dual USB-C de `26.0 mm` en S3 y jack DC-022 desplazado `-1.8 mm` librando el boss BR en las 7 carcasas; cuna dual anidada para `Mini-360` **y** `MP1584EN` a `>= 25.9 mm` del borde inferior; bahía dedicada para portador `StepStick` `20×24 mm` con rampa a `45°` o driver DC `TB6612`/`DRV8833`/`MX1508` de `25.6 mm` de ancho interior; cuna para condensador `100 µF / 35 V` con ranura `-Y` abierta en S3; 2 pulsadores `PBS-110` `Ø12.5 mm` a **`Z = body_d - 11.0 mm`**, librando disipadores TMC2209 de `12 mm` por **`+1.8 mm`**, ULN2003+JST-XH por **`+2.9 mm`**, el borde superior por `2.0 mm` y el labio de la tapa por **`+0.94 mm`**).
4. Atornilla el motor a la **tapa plana de `3.6 mm` (`cover_*.stl`)**:
   - **NEMA 17**: 4× `M3 × 8 mm` avellanados a 90° (`31.0 × 31.0 mm`, boss `Ø22.8 mm`).
   - **28BYJ-48**: bolsillo trasero rebajado `2.0 mm` (asiento de **`1.6 mm`** → expone **`8.4 mm`** de eje), 2× `M3 × 8 mm` avellanados (`Ø6.2 × 1.35 mm`, **`0.25 mm`** de land cilíndrico) + tuercas M3 (`±17.5 mm`).
   - **JGA25-370**: bolsillo trasero rebajado `Ø26.0 × 1.8 mm` (asiento de **`1.8 mm`** → expone **`10.2 mm`** de eje), 6× taladros `Ø3.4 mm` en círculo `Ø17.0 mm` avellanados (`Ø6.2 × 1.35 mm`, **`0.45 mm`** de land cilíndrico).
5. Desliza el motor dentro del cuerpo y cierra la tapa con **4× `M3 × 8 mm` cabeza avellanada a 90°** (`Ø6.8 × 1.70 mm`, **`0.00 mm²`** de voladizo en las 7 tapas; el labio perimetral de `1.4 mm` incluye muesca de alivio para las tuercas M12 de los pulsadores).
6. **Montaje de la rueda dentada (compatible con ejes cortos)**: instala [`bead_wheel_*.stl`](stl/) **con el collarín hacia el motor (*collar-first*)** apoyando el resalte axial de **`0.8 mm`** contra la tapa (en `bead_wheel_4.5mm_dc6mm.stl` incluye cajera `Ø7.6 × 0.8 mm` que libra el casquillo de bronce `Ø7.0 × 2.0 mm` del JGA25); así el prisionero M3 + tuerca DIN 934 cautiva quedan a solo **`3.70–3.95 mm`** de la tapa. En NEMA 17 funciona *collar-first* o normal.
7. Coloca la cadena sobre la rueda y atornilla la guía circular [`shroud_chain*.stl`](stl/) con 2× `M3 × 10 mm`.

---

## 📦 Catálogo completo de archivos STL (33 piezas verificadas)

Todas las medidas y volúmenes proceden directamente de [`verify_stls.py`](verify_stls.py) (`trimesh` + *ray-casting* exacto en `numpy`: *watertight*, 0 aristas no-manifold, volumen positivo, 1 componente conectado, `Zmin = 0.000 mm` y **8 auditorías mecánicas/DFM** aprobadas).

### 1. Ruedas dentadas de cadena (`bead_wheel.scad` → `stl/`)

Garganta de cordón con chaflán a **`45°` desde `r_in + 0.20 mm`** (reduce el techo plano ecuatorial de `26–88 mm²` a solo `4.11–7.85 mm²`, una tira radial de `0.20 mm` = media boquilla de `0.4 mm`, preservando dientes divisores sólidos completos), bolsillos con techo tipo lágrima a `45°`, collarín ampliado (`>= 2.07 mm` de pared radial en esquinas de tuerca M3 DIN 934 cautiva), resalte axial de `0.8 mm` (cajera `Ø7.6 × 0.8 mm` en `dc6mm`) y sin chaflán superior del eje. *(Se retiró `bead_wheel_6mm_28byj48.stl` por par insuficiente del 28BYJ-48 con cadena #6).*

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Dientes / Pared tuerca / Diente sólido (`r_p` · `r_in+0.2`) | Eje compatible |
| --- | ---: | ---: | --- | --- |
| [`stl/bead_wheel_4.5mm_nema17.stl`](stl/bead_wheel_4.5mm_nema17.stl) | `26.4 × 26.4 × 16.9` | 5.76 | #10 (`4.5 / 6.0`), 12T · `2.07 mm` · `5.95` · `7.35 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_4.5mm_eu61_nema17.stl`](stl/bead_wheel_4.5mm_eu61_nema17.stl) | `26.8 × 26.8 × 16.9` | 5.90 | EU #10 (`4.5 / 6.1`), 12T · `2.07 mm` · `5.95` · `7.35 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_6mm_nema17.stl`](stl/bead_wheel_6mm_nema17.stl) | `39.1 × 39.1 × 18.4` | 11.99 | #6 (`6.0 / 9.0`), 12T · `2.07 mm` · `6.65` · `8.45 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_3mm_nema17.stl`](stl/bead_wheel_3mm_nema17.stl) | `27.7 × 27.7 × 15.4` | 5.90 | Fina (`3.0 / 4.0`), 20T · `2.07 mm` · `5.43` · `6.33 mm` | NEMA 17 D-flat (`5 / 4.5 mm`) |
| [`stl/bead_wheel_4.5mm_28byj48.stl`](stl/bead_wheel_4.5mm_28byj48.stl) | `26.4 × 26.4 × 15.8` | 5.28 | #10 (`4.5 / 6.0`), 12T · `2.12 mm` · `5.95` · `7.35 mm` | 28BYJ-48 doble plano (`5 / 3.0 mm`) |
| [`stl/bead_wheel_4.5mm_dc6mm.stl`](stl/bead_wheel_4.5mm_dc6mm.stl) | `26.4 × 26.4 × 16.9` | 5.69 | #10 (`4.5 / 6.0`), 12T · `2.12 mm` · `5.95` · `7.35 mm` | DC JGA25-370 D-flat (`6 / 5.5 mm`, cajera `Ø7.6×0.8`) |

### 2. Cuerpos de carcasa (`chain_driver_body.scad` → `stl/`)

Incluyen 4× torretas M3 (`OD 8.4 mm`, taladro `Ø4.1 × 8.0 mm` 100 % abierto 360°), paso de cables centrado de `22 mm` a `45°`, escotadura lateral JST-PH ampliada a **`17.0 mm`** (`Z = 7.0..28.0 mm` en NEMA 17), USB con borde inferior **`Z_bot = 7.8 mm`** (`26.0 mm` dual USB-C en S3), jack DC `Ø8.5/11.5 mm` desplazado `-1.8 mm`, cuna dual buck elevada (`+25.9 mm`), bahía DC de `25.6 mm` interior (`1.2 mm` de pared), lengüeta StepStick a `45°` (`0.00 mm²` voladizo), 2× pulsadores `Ø12.5 mm` a **`Z = body_d - 11.0 mm`** y sin agujero LED lateral duplicado.

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Motor compatible | Electrónica / Drivers |
| --- | ---: | ---: | --- | --- |
| [`stl/body_nema17_34mm_esp32_devkit.stl`](stl/body_nema17_34mm_esp32_devkit.stl) | `68.0 × 128.8 × 51.6` | 124.02 | NEMA 17 (23–34 mm) | ESP32 DevKit + StepStick bay + Dual Buck + 100 µF |
| [`stl/body_nema17_40mm_esp32_devkit.stl`](stl/body_nema17_40mm_esp32_devkit.stl) | `68.0 × 128.8 × 55.6` | 130.93 | NEMA 17 (40–42 mm) | ESP32 DevKit + StepStick bay + Dual Buck + 100 µF |
| [`stl/body_nema17_34mm_esp32_s3.stl`](stl/body_nema17_34mm_esp32_s3.stl) | `68.0 × 136.8 × 51.6` | 129.38 | NEMA 17 (23–34 mm) | ESP32-S3 DevKitC-1 (dual USB-C `26 mm`) + StepStick + Dual Buck |
| [`stl/body_nema17_34mm_esp32_c3.stl`](stl/body_nema17_34mm_esp32_c3.stl) | `66.0 × 116.8 × 51.6` | 112.00 | NEMA 17 (23–34 mm) | ESP32-C3 SuperMini + StepStick bay + Dual Buck + 100 µF |
| [`stl/body_28byj48_esp32_c3.stl`](stl/body_28byj48_esp32_c3.stl) | `62.0 × 130.8 × 47.6` | 100.48 | 28BYJ-48 | ESP32-C3 SuperMini + ULN2003 ranurado X+Y |
| [`stl/body_28byj48_esp32_devkit.stl`](stl/body_28byj48_esp32_devkit.stl) | `82.0 × 130.8 × 47.6` | 123.43 | 28BYJ-48 | ESP32 DevKit + ULN2003 ranurado X+Y |
| [`stl/body_dc_jga25_esp32_devkit.stl`](stl/body_dc_jga25_esp32_devkit.stl) | `70.0 × 118.8 × 71.6` | 139.43 | DC JGA25-370 (56 mm) | ESP32 DevKit + bay DC (`25.6 mm`: `TB6612`/`DRV8833`/`MX1508`) + Dual Buck |

### 3. Tapas frontales planas (`chain_driver_cover.scad` → `stl/`)

Placa frontal plana de `3.6 mm` + labio de alineación de `1.4 mm` (`Z = 5.0 mm` total, muesca de alivio para tuercas M12 de los pulsadores), **4× avellanados reales a `90°` (`Ø6.8 × 1.70 mm`, `0.00 mm²` voladizo en las 7 tapas)**, 2× alojamientos traseros para tuercas M3 cautivas (`±24.8 mm` / `±27.5 mm`) y rejillas de ventilación **`+4.10 mm` separadas** de la copa `Ø9.80 mm` del difusor LED (`(body_w/2 - 15.0, -body_h/2 + 12.0)`, `+2.55 mm` del boss BR).

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Carcasa pareja | Guía / Cadena |
| --- | ---: | ---: | --- | --- |
| [`stl/cover_nema17_devkit_chain10.stl`](stl/cover_nema17_devkit_chain10.stl) | `68.0 × 128.8 × 5.0` | 28.05 | `body_nema17_{34,40}mm_esp32_devkit` | `shroud_chain10` / `shroud_chain3` (`±24.8`) |
| [`stl/cover_nema17_devkit_chain6.stl`](stl/cover_nema17_devkit_chain6.stl) | `68.0 × 128.8 × 5.0` | 28.02 | `body_nema17_{34,40}mm_esp32_devkit` | `shroud_chain6` (`±27.5`) |
| [`stl/cover_nema17_s3_chain10.stl`](stl/cover_nema17_s3_chain10.stl) | `68.0 × 136.8 × 5.0` | 29.43 | `body_nema17_34mm_esp32_s3` | `shroud_chain10` / `shroud_chain3` (`±24.8`) |
| [`stl/cover_nema17_c3_chain10.stl`](stl/cover_nema17_c3_chain10.stl) | `66.0 × 116.8 × 5.0` | 24.50 | `body_nema17_34mm_esp32_c3` | `shroud_chain10` / `shroud_chain3` (`±24.8`) |
| [`stl/cover_28byj48_c3_chain10.stl`](stl/cover_28byj48_c3_chain10.stl) | `62.0 × 130.8 × 5.0` | 25.23 | `body_28byj48_esp32_c3` | `shroud_chain10` (`±24.8`) |
| [`stl/cover_28byj48_devkit_chain10.stl`](stl/cover_28byj48_devkit_chain10.stl) | `82.0 × 130.8 × 5.0` | 34.86 | `body_28byj48_esp32_devkit` | `shroud_chain10` (`±24.8`) |
| [`stl/cover_dc_jga25_devkit_chain10.stl`](stl/cover_dc_jga25_devkit_chain10.stl) | `70.0 × 118.8 × 5.0` | 26.91 | `body_dc_jga25_esp32_devkit` | `shroud_chain10` (`±24.8`) |

### 4. Guías circulares atornillables (`chain_shroud.scad` → `stl/`)

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| [`stl/shroud_chain10.stl`](stl/shroud_chain10.stl) | `59.6 × 39.6 × 20.3` | 10.05 | Pista 360° #10 / EU #10 (`ID = 29.88 mm`, `1.10 mm` holgura radial, `±24.8`) |
| [`stl/shroud_chain6.stl`](stl/shroud_chain6.stl) | `65.0 × 52.7 × 21.8` | 13.14 | Pista 360° #6 (`ID = 42.97 mm`, `1.10 mm` holgura radial, `±27.5`) |
| [`stl/shroud_chain3.stl`](stl/shroud_chain3.stl) | `59.6 × 40.5 × 18.8` | 9.51 | Pista 360° fina 3 mm / 20T (`ID = 30.77 mm`, `1.10 mm` holgura radial, `±24.8`) |

### 5. Soportes universales y protector de sargento (`mounting_brackets.scad` → `stl/`)

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| [`stl/mounting_bracket_vhb.stl`](stl/mounting_bracket_vhb.stl) | `50.0 × 80.0 × 6.9` | 18.09 | Placa 3M VHB enrasada (`y_start = -37.6 mm`, tope a ras de `Y = -40.0`) |
| [`stl/mounting_bracket_screw.stl`](stl/mounting_bracket_screw.stl) | `68.0 × 80.0 × 8.1` | 29.23 | Montaje con 2 ranuras M4 **solo avellanado `90°` ISO 10642 / DIN 965** (`9.4 × 2.8 mm`, `y_start = -37.6 mm`) |
| [`stl/mounting_bracket_clamp.stl`](stl/mounting_bracket_clamp.stl) | `39.4 × 55.0 × 44.0` | 43.37 | Sargento **`6.0–28.5 mm`** (`jaw_gap = 35.0 mm`, **`M4 × 40 mm`** + `clamp_pad`, ranura `7.45 mm` + retén `0.30 mm`) |
| [`stl/wall_spacer_5mm.stl`](stl/wall_spacer_5mm.stl) | `68.0 × 80.0 × 5.0` | 26.36 | Suplemento `5.0 mm` con centro sólido (máxima área VHB) y ranuras M4 compatibles |
| [`stl/clamp_pad.stl`](stl/clamp_pad.stl) | `12.0 × 12.0 × 6.2` | 0.37 | Capuchón protector (`collar_od = 7.6`, `bore_d = 3.95`, ranuras hasta `Z = 2.2 mm`) |

### 6. Accesorios y calibración (`accessories.scad` → `stl/`)

| Archivo STL | Dimensiones (X × Y × Z mm) | Vol (cm³) | Descripción |
| --- | ---: | ---: | --- |
| [`stl/chain_tensioner.stl`](stl/chain_tensioner.stl) | `36.0 × 62.0 × 19.0` | 12.08 | Tensor sin mejillas, labio `45.0°`, canal **`6.3 mm`** (`r_out = 17.0`), 2× M4 CSK `Ø9.4` @ `±24.0 mm` |
| [`stl/shaft_adapter_d_to_5mm.stl`](stl/shaft_adapter_d_to_5mm.stl) | `19.6 × 19.6 × 10.0` | 2.61 | Collarín NEMA 17 D-flat (`5/4.5 mm`), `teardrop_cyl`, chaflán EF a perfil, tuerca M3 (`5.85 × 2.80 mm`, pared `2.03 mm`) |
| [`stl/cable_clip.stl`](stl/cable_clip.stl) | `16.1 × 28.0 × 15.0` | 1.85 | Clip flexible con trasera plana **`X_min = 0.000`** (`1.25 mm`, `L_eff = 9.56 mm`, garganta `4.20 mm`, `R = 1.0`, `< 1.22 %` deformación PETG, base `3.4 mm` M3 CSK lágrima `45°`) |
| [`stl/calibration_chain_gauge.stl`](stl/calibration_chain_gauge.stl) | `116.0 × 42.0 × 4.2` | 17.97 | Galga con 4 pocillos (`3.0/4.5/5.0/6.0 mm`, holgura **`+0.35 mm`**) y peines de **6 bolitas** (`4.0/6.0/6.1/9.0 mm`, Bold `4.2 mm`) |
| [`stl/led_diffuser.stl`](stl/led_diffuser.stl) | `9.8 × 9.8 × 8.9` | 0.19 | Difusor **copa hacia abajo (`Z = 0`)**, `ID = 7.45 / OD = 9.80 mm` (`2.0 mm` + cono `45°`), barril `Ø4.88 × 3.85 mm`, retén `Ø5.25 mm`, 2 ranuras `0.8 mm` (`0.00 mm²` voladizo) |

---

## 🛠️ Personalización en OpenSCAD y verificación automática

```bash
# 1. Limpiar y regenerar TODOS los 33 STLs (falla si OpenSCAD emite warnings/errores)
bash 3d-models/build_stls.sh

# 2. Ejecutar integridad de malla + las 8 auditorías mecánicas/colisión/DFM/cinemática
python3 3d-models/verify_stls.py
```

### Ejemplos de variantes personalizadas por CLI

```bash
# Rueda custom para cadena 5.0 mm / 7.0 mm pitch en NEMA 17
openscad -o custom_wheel.stl \
    -D 'bead_d=5.0' -D 'pitch=7.0' -D 'teeth=14' -D 'groove_w=2.0' \
    -D 'shaft_type="d_flat"' 3d-models/bead_wheel.scad

# Carcasa NEMA 17 de 34 mm con jack DC-022 de Ø11.5 mm
openscad -o custom_body.stl \
    -D 'motor_type="nema17"' -D 'motor_len=46' -D 'mcu_type="esp32_devkit"' \
    -D 'barrel_jack_d=11.5' 3d-models/chain_driver_body.scad

# Tapa NEMA 17 + ESP32-S3 para cadena fina 3 mm
openscad -o custom_cover.stl \
    -D 'motor_type="nema17"' -D 'mcu_type="esp32_s3"' -D 'chain_preset="chain3"' \
    3d-models/chain_driver_cover.scad
```

---

## 🌐 Modelos abiertos de referencia (alternativas comunitarias)

- [**Minimalistic Motorized Roller Blinds — NEMA 17**](https://www.printables.com/model/465889-minimalistic-motorized-roller-blinds-nema-17-stepp) (Lush, Printables)
- [**SmartBlinds Pro**](https://www.printables.com/model/1529757-smartblinds-pro-automate-your-roller-blinds) (fluetke, Printables)
- [**AM43 Variable Drive Pulleys**](https://www.printables.com/model/492121-am43-blind-motor-variable-drive-pulleys-for-beaded) (Printables)
- [**Automatic Smart Roller Blinds Mod**](https://www.printables.com/model/1107892-automatic-smart-roller-blinds-mod) · [**Smart IKEA Roller Blinds**](https://www.printables.com/model/291966-smart-ikea-roller-blinds) · [**Motorized Roller Blinds (Leroy Merlin)**](https://www.thingiverse.com/thing:4093205)
