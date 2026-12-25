#!/usr/bin/env bash
# build_stls.sh — Regenerate all 33 precision-engineered AutoRoller STL files into stl/.
#
# Cleans any obsolete STLs from stl/, invokes OpenSCAD CLI in binstl format, and
# fails immediately if any render exits non-zero or emits WARNING/ERROR/DEPRECATED.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${SCRIPT_DIR}/stl"
mkdir -p "${OUT_DIR}"

# Prune obsolete STLs (e.g., removed bead_wheel_6mm_28byj48.stl) so stl/ matches exact suite
rm -f "${OUT_DIR}"/*.stl

OPENSCAD_BIN="${OPENSCAD_BIN:-openscad}"
LOG_TMP="$(mktemp)"
trap 'rm -f "${LOG_TMP}"' EXIT

TOTAL=33
COUNT=0
WARNINGS=0

render() {
    local out_name="$1"
    local scad_file="$2"
    shift 2

    COUNT=$((COUNT + 1))
    printf "[%2d/%2d] Rendering %-38s ... " "${COUNT}" "${TOTAL}" "${out_name}"

    if ! "${OPENSCAD_BIN}" --export-format binstl -o "${OUT_DIR}/${out_name}" "$@" "${SCRIPT_DIR}/${scad_file}" >"${LOG_TMP}" 2>&1; then
        echo "FAILED"
        cat "${LOG_TMP}"
        exit 1
    fi

    if grep -Eiq "(WARNING|ERROR|DEPRECATED)" "${LOG_TMP}"; then
        echo "WARN"
        cat "${LOG_TMP}"
        WARNINGS=$((WARNINGS + 1))
    else
        echo "OK"
    fi
}

# ---- 1. Bead Wheels (6 variants; 6mm_28byj48 pruned — insufficient torque) ---
render "bead_wheel_4.5mm_nema17.stl"      "bead_wheel.scad" -D 'bead_d=4.5' -D 'pitch=6.0' -D 'teeth=12' -D 'groove_w=1.8' -D 'shaft_type="d_flat"'
render "bead_wheel_4.5mm_eu61_nema17.stl" "bead_wheel.scad" -D 'bead_d=4.5' -D 'pitch=6.1' -D 'teeth=12' -D 'groove_w=1.8' -D 'shaft_type="d_flat"'
render "bead_wheel_6mm_nema17.stl"        "bead_wheel.scad" -D 'bead_d=6.0' -D 'pitch=9.0' -D 'teeth=12' -D 'groove_w=2.2' -D 'shaft_type="d_flat"'
render "bead_wheel_3mm_nema17.stl"        "bead_wheel.scad" -D 'bead_d=3.0' -D 'pitch=4.0' -D 'teeth=20' -D 'groove_w=1.3' -D 'shaft_type="d_flat"'
render "bead_wheel_4.5mm_28byj48.stl"     "bead_wheel.scad" -D 'bead_d=4.5' -D 'pitch=6.0' -D 'teeth=12' -D 'groove_w=1.8' -D 'shaft_type="double_flat"'
render "bead_wheel_4.5mm_dc6mm.stl"       "bead_wheel.scad" -D 'bead_d=4.5' -D 'pitch=6.0' -D 'teeth=12' -D 'groove_w=1.8' -D 'shaft_type="d_flat_6mm"'

# ---- 2. Enclosure Bodies (7 variants, incl. ESP32-S3 DevKitC-1) ------------
render "body_nema17_34mm_esp32_devkit.stl" "chain_driver_body.scad" -D 'motor_type="nema17"'   -D 'motor_len=46' -D 'mcu_type="esp32_devkit"'
render "body_nema17_40mm_esp32_devkit.stl" "chain_driver_body.scad" -D 'motor_type="nema17"'   -D 'motor_len=50' -D 'mcu_type="esp32_devkit"'
render "body_nema17_34mm_esp32_s3.stl"     "chain_driver_body.scad" -D 'motor_type="nema17"'   -D 'motor_len=46' -D 'mcu_type="esp32_s3"'
render "body_nema17_34mm_esp32_c3.stl"     "chain_driver_body.scad" -D 'motor_type="nema17"'   -D 'motor_len=46' -D 'mcu_type="esp32_c3"'
render "body_28byj48_esp32_c3.stl"         "chain_driver_body.scad" -D 'motor_type="28byj48"'  -D 'motor_len=42' -D 'mcu_type="esp32_c3"'
render "body_28byj48_esp32_devkit.stl"     "chain_driver_body.scad" -D 'motor_type="28byj48"'  -D 'motor_len=42' -D 'mcu_type="esp32_devkit"'
render "body_dc_jga25_esp32_devkit.stl"    "chain_driver_body.scad" -D 'motor_type="dc_jga25"' -D 'motor_len=66' -D 'mcu_type="esp32_devkit"'

# ---- 3. Flat Front Covers / Bulkhead Lids (7 variants) ---------------------
render "cover_nema17_devkit_chain10.stl"   "chain_driver_cover.scad" -D 'motor_type="nema17"'   -D 'mcu_type="esp32_devkit"' -D 'chain_preset="chain10"'
render "cover_nema17_devkit_chain6.stl"    "chain_driver_cover.scad" -D 'motor_type="nema17"'   -D 'mcu_type="esp32_devkit"' -D 'chain_preset="chain6"'
render "cover_nema17_s3_chain10.stl"       "chain_driver_cover.scad" -D 'motor_type="nema17"'   -D 'mcu_type="esp32_s3"'     -D 'chain_preset="chain10"'
render "cover_nema17_c3_chain10.stl"       "chain_driver_cover.scad" -D 'motor_type="nema17"'   -D 'mcu_type="esp32_c3"'     -D 'chain_preset="chain10"'
render "cover_28byj48_c3_chain10.stl"      "chain_driver_cover.scad" -D 'motor_type="28byj48"'  -D 'mcu_type="esp32_c3"'     -D 'chain_preset="chain10"'
render "cover_28byj48_devkit_chain10.stl"  "chain_driver_cover.scad" -D 'motor_type="28byj48"'  -D 'mcu_type="esp32_devkit"' -D 'chain_preset="chain10"'
render "cover_dc_jga25_devkit_chain10.stl" "chain_driver_cover.scad" -D 'motor_type="dc_jga25"' -D 'mcu_type="esp32_devkit"' -D 'chain_preset="chain10"'

# ---- 4. Separate Unbroken 360° Chain-Retention Shrouds (3 variants) --------
render "shroud_chain10.stl" "chain_shroud.scad" -D 'chain_preset="chain10"'
render "shroud_chain6.stl"  "chain_shroud.scad" -D 'chain_preset="chain6"'
render "shroud_chain3.stl"  "chain_shroud.scad" -D 'chain_preset="chain3"'

# ---- 5. Universal Twin-Dovetail Mounting Brackets & Clamp Pad (5 variants) -
render "mounting_bracket_vhb.stl"   "mounting_brackets.scad" -D 'variant="vhb"'
render "mounting_bracket_screw.stl" "mounting_brackets.scad" -D 'variant="screw"'
render "mounting_bracket_clamp.stl" "mounting_brackets.scad" -D 'variant="clamp"'
render "wall_spacer_5mm.stl"        "mounting_brackets.scad" -D 'variant="spacer_5mm"'
render "clamp_pad.stl"              "mounting_brackets.scad" -D 'variant="clamp_pad"'

# ---- 6. Accessories & Calibration (5 variants) -----------------------------
render "chain_tensioner.stl"         "accessories.scad" -D 'part="chain_tensioner"'
render "shaft_adapter_d_to_5mm.stl"  "accessories.scad" -D 'part="shaft_adapter"'
render "cable_clip.stl"              "accessories.scad" -D 'part="cable_clip"'
render "calibration_chain_gauge.stl" "accessories.scad" -D 'part="calibration_gauge"'
render "led_diffuser.stl"            "accessories.scad" -D 'part="led_diffuser"'

echo ""
echo "Rendered ${COUNT} STL files into ${OUT_DIR} (${WARNINGS} with warnings)."
if [ "${WARNINGS}" -gt 0 ]; then
    echo "ERROR: One or more OpenSCAD renders emitted warnings!"
    exit 1
fi
