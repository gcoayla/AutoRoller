// chain_driver_body.scad — Parametric zero-collision enclosure body for AutoRoller.
//
// Oriented flat on its rear wall (Z = 0) with zero supports required.
// Re-engineered to eliminate every collision, DFM overhang, and boss-blocking bug:
//   - ALL 4 corner M3 heat-set insert pilot holes (OD 8.4 mm, Ø4.1 x 8.0 mm + 0.5 mm
//     top chamfer) are subtracted in the OUTERMOST difference() so all 4 bores are
//     100% open 360° with >= 2.15 mm solid radial wall everywhere!
//   - Universal twin female dovetail slots (3.5 mm deep, 2.1 mm solid backing,
//     0.5 mm Z=0 elephant-foot relief, exact 0.30 mm perpendicular flank clearance).
//   - Pin-clear 0.7 mm outer-edge PCB shelves (strictly outside ±12.7 / ±7.62 pins).
//   - Bottom 18 mm clear wiring / IO apron (USB + DC barrel jack + wire bends).
//   - Dedicated StepStick carrier bay (20 x 24 mm, 4x M2.5 bosses + retention clips).
//   - Dedicated DC driver bay (24 x 24 mm, slotted M2.5/M3 for TB6612/DRV8833/MX1508).
//   - Nested dual-buck cradle (Mini-360 AND MP1584EN, >= 22 mm above bottom wall).
//   - Proper 100 uF / 35 V cap cradle (ID 8.8 mm, 1.4 mm wall) away from DC jack.
//   - X+Y slotted ULN2003 standoffs (±1.5 mm around 26 x 29 mm, Ø3.0 mm hole).
//   - 45° teardrop / top-chamfered panel cutouts (ZERO drooping horizontal bridges).
//   - NO duplicate side-wall LED hole (status LED lives on the front cover!).
//   - Centered 22 mm partition wire slot with 45° roof.
//   - NEMA 17 JST-PH side notch spanning Z = 7.0 .. 28.0 mm (23/34/40 mm motors).

use <autoroller_lib.scad>;

/* [Hardware Configuration] */
// Motor family
motor_type    = "nema17";       // [nema17:NEMA 17 (42mm), 28byj48:28BYJ-48 (28mm geared), dc_jga25:JGA25-370 DC gearmotor]
// Motor body length override (mm); 0 = auto (46=NEMA17 34mm, 50=NEMA17 40mm, 42=28BYJ-48, 66=JGA25)
motor_len     = 0;              // [0:1:75]
// MCU / driver bay layout
mcu_type      = "esp32_devkit"; // [esp32_devkit:ESP32 DevKit v1/38p, esp32_s3:ESP32-S3 DevKitC-1, esp32_c3:ESP32-C3 SuperMini, uln2003:Standalone ULN2003 board]

/* [Panel Cutouts] */
// DC barrel jack hole diameter (mm): 8.5 = standard M8, 11.5 = DC-022 panel jack
barrel_jack_d = 8.5;            // [8.5, 11.5]
// Momentary tactile button hole diameter (mm)
button_d      = 12.5;           // [10.0:0.1:16.5]

/* [Quality] */
$fn = 56;

// ---- Shared Constants & Dimensions ---------------------------------------
ov    = ar_cut_ov();
wall  = ar_wall();
wb    = ar_wall_back();         // 5.6 mm
pt    = ar_partition_t();       // 2.8 mm
cr    = ar_corner_r();          // 4.0 mm

dims        = enclosure_dims(motor_type, mcu_type, motor_len);
body_w      = dims[0];
body_h      = dims[1];
body_d      = dims[2];
elec_h      = dims[3];
motor_h     = dims[4];
part_y      = dims[5];
motor_cy    = dims[6];
shaft_y     = dims[7];
boss_x      = dims[8];
boss_y_top  = dims[9];
boss_y_bot  = dims[10];

in_w        = body_w - 2 * wall;
y_min       = -body_h / 2;
y_max       =  body_h / 2;
x_max       =  body_w / 2;
x_min       = -body_w / 2;
y_bot_in    = y_min + wall;

// ---- Reusable PCB Cradle & Standoff Helpers ------------------------------
// Pin-clear narrow outer-edge U-rails (ledge_w = 0.7 mm strictly clears ±12.7 mm
// DevKit/S3 and ±7.62 mm C3 pin rows!).
module pcb_edge_cradle(cx, y_bot, pcb_w, pcb_l, elev = 3.5, rail_h = 5.0,
                       rail_t = 1.2, ledge_w = 0.7, open_bot = true, open_top = false) {
    pcb_t = 1.8;
    z0    = wb - 0.3; // Embedded solidly into floor
    for (sx = [-1, 1]) {
        rx = cx + sx * (pcb_w / 2);
        // Outer guide wall
        translate([rx + (sx > 0 ? 0 : -rail_t), y_bot, z0])
            cube([rail_t, pcb_l, elev + rail_h + 0.3]);
        // Narrow pin-clear inner support ledge (0.7 mm)
        translate([rx + (sx > 0 ? -ledge_w : 0), y_bot, z0])
            cube([ledge_w + 0.1, pcb_l, elev + 0.3]);
    }
    if (!open_bot) {
        translate([cx - pcb_w / 2 - rail_t, y_bot - rail_t, z0])
            cube([pcb_w + 2 * rail_t, rail_t + 0.1, elev + pcb_t + 1.0 + 0.3]);
    }
    if (!open_top) {
        translate([cx - pcb_w / 2 - rail_t, y_bot + pcb_l - 0.1, z0])
            cube([pcb_w + 2 * rail_t, rail_t + 0.1, elev + pcb_t + 1.0 + 0.3]);
    }
}

// Nested dual-buck cradle holding BOTH Mini-360 (11.4 x 17.4) AND MP1584EN (17.4 x 22.4)!
// Lower inner cradle (Z <= wb + 2.8) grips Mini-360 snugly; outer elevated ledges
// (elev = 3.0) hold MP1584EN directly above with zero rattle!
module nested_buck_cradle(cx, y_bot) {
    // Outer MP1584EN bay (17.4 x 22.4 mm, elev = 3.0)
    pcb_edge_cradle(cx = cx, y_bot = y_bot, pcb_w = 17.4, pcb_l = 22.4,
                    elev = 3.0, rail_h = 4.2, rail_t = 1.2, ledge_w = 0.7,
                    open_bot = false, open_top = false);
    // Inner nested Mini-360 ribs (11.4 x 17.4 mm, height 2.8 < 3.0 so MP1584 clears cleanly)
    z0 = wb - 0.3;
    for (sx = [-1, 1]) {
        rx = cx + sx * (11.4 / 2);
        translate([rx + (sx > 0 ? 0 : -1.0), y_bot + 2.5, z0])
            cube([1.0, 17.4, 2.8 + 0.3]);
        translate([rx + (sx > 0 ? -0.7 : 0), y_bot + 2.5, z0])
            cube([0.7, 17.4, 1.2 + 0.3]);
    }
    translate([cx - 11.4 / 2 - 1.0, y_bot + 19.9, z0])
        cube([11.4 + 2.0, 1.0, 2.8 + 0.3]);
}

// Dedicated StepStick carrier bay (20 x 24 mm): 4x M2.5 standoff bosses + retention clips
module stepstick_carrier_bay(cx, cy) {
    bay_w = 20.0;
    bay_l = 24.0;
    elev  = 3.5;
    z0    = wb - 0.3;

    // 4x M2.5 standoff bosses on 16.0 x 19.0 mm carrier pattern (clear of ±6.35 pins)
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([cx + sx * 8.0, cy + sy * 9.5, z0]) {
            difference() {
                cylinder(h = elev + 0.3, d = 4.6, $fn = 24);
                translate([0, 0, 0.7])
                    cylinder(h = elev + 0.5, d = 2.3, $fn = 20);
            }
        }
    }

    // Outer edge guide rails w/ snap-in retention nubs hugging 20 x 24 mm carrier
    for (sx = [-1, 1]) {
        rx = cx + sx * (bay_w / 2);
        translate([rx + (sx > 0 ? 0 : -1.0), cy - bay_l / 2, z0])
            cube([1.0, bay_l, elev + 3.4 + 0.3]);
        // Pin-clear narrow outer ledge (0.7 mm strictly outside ±9.3 mm)
        translate([rx + (sx > 0 ? -0.7 : 0), cy - bay_l / 2, z0])
            cube([0.7, bay_l, elev + 0.3]);
        // True 45° self-supporting triangular retention ramp above 1.6 mm PCB (0.00 mm² overhang!)
        translate([rx, cy, wb + elev + 1.6])
            mirror([sx > 0 ? 0 : 1, 0, 0])
                rotate([90, 0, 0])
                    linear_extrude(height = 5.0, center = true, convexity = 2)
                        polygon([
                            [ 0.15, 0.00],
                            [ 0.15, 0.90],
                            [ 0.00, 0.90],
                            [-0.45, 0.45],
                            [ 0.00, 0.00]
                        ]);
    }
    // End stops along Y
    for (sy = [-1, 1]) {
        translate([cx - bay_w / 2 - 1.0, cy + sy * (bay_l / 2) + (sy > 0 ? 0 : -1.0), z0])
            cube([bay_w + 2.0, 1.0, elev + 2.2 + 0.3]);
    }
}

// Dedicated DC driver bay (24 x 24 mm): slotted M2.5/M3 standoffs fitting
// TB6612FNG (20.3x20.3), DRV8833 (18.5x16.0), AND MX1508 (24.7x21.0)!
module dc_driver_bay(cx, cy) {
    elev = 3.5;
    z0   = wb - 0.3;

    // 4x X-slotted M2.5/M3 standoffs (X spans ±6.5 .. ±10.0, Y centered ±7.6)
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([cx + sx * 8.25, cy + sy * 7.6, z0]) {
            difference() {
                hull() {
                    translate([-1.8, -0.8, 0]) cylinder(h = elev + 0.3, d = 4.8, $fn = 22);
                    translate([ 1.8, -0.8, 0]) cylinder(h = elev + 0.3, d = 4.8, $fn = 22);
                    translate([-1.8,  0.8, 0]) cylinder(h = elev + 0.3, d = 4.8, $fn = 22);
                    translate([ 1.8,  0.8, 0]) cylinder(h = elev + 0.3, d = 4.8, $fn = 22);
                }
                // Slotted pilot opening covering TB6612 (±7.6,±7.6), DRV8833 (±7.0,±5.5), MX1508 (±9.8,±8.0)
                translate([0, 0, elev / 2 + 0.8])
                    hull() {
                        translate([-1.7, -0.7, 0]) cylinder(h = elev + 0.5, d = 2.5, center = true, $fn = 18);
                        translate([ 1.7, -0.7, 0]) cylinder(h = elev + 0.5, d = 2.5, center = true, $fn = 18);
                        translate([-1.7,  0.7, 0]) cylinder(h = elev + 0.5, d = 2.5, center = true, $fn = 18);
                        translate([ 1.7,  0.7, 0]) cylinder(h = elev + 0.5, d = 2.5, center = true, $fn = 18);
                    }
            }
        }
    }
    // Outer low alignment corner lips (25.6 mm inner width, 1.2 mm thick — fits MX1508 cleanly!)
    for (sx = [-1, 1]) {
        translate([cx + sx * 12.8 + (sx > 0 ? 0 : -1.2), cy - 11.0, z0])
            cube([1.2, 22.0, elev + 2.0 + 0.3]);
    }
}

// 4x PCB standoffs with X+Y slotted relief (for ULN2003 variants: ±1.5 mm around 26 x 29 mm, Ø3.0 mm hole)
module uln2003_standoffs(cx, cy, hx = 26.0, hy = 29.0, elev = 3.5) {
    slot = 1.5; // ±1.5 mm travel in both X and Y
    od   = 5.8;
    hd   = 3.0;
    z0   = wb - 0.3;
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([cx + sx * hx / 2, cy + sy * hy / 2, z0]) {
            difference() {
                hull() {
                    translate([-slot, -slot, 0]) cylinder(h = elev + 0.3, d = od, $fn = 20);
                    translate([ slot, -slot, 0]) cylinder(h = elev + 0.3, d = od, $fn = 20);
                    translate([-slot,  slot, 0]) cylinder(h = elev + 0.3, d = od, $fn = 20);
                    translate([ slot,  slot, 0]) cylinder(h = elev + 0.3, d = od, $fn = 20);
                }
                translate([0, 0, elev / 2 + 0.8])
                    hull() {
                        translate([-slot, -slot, 0]) cylinder(h = elev + 0.5, d = hd, center = true, $fn = 16);
                        translate([ slot, -slot, 0]) cylinder(h = elev + 0.5, d = hd, center = true, $fn = 16);
                        translate([-slot,  slot, 0]) cylinder(h = elev + 0.5, d = hd, center = true, $fn = 16);
                        translate([ slot,  slot, 0]) cylinder(h = elev + 0.5, d = hd, center = true, $fn = 16);
                    }
            }
        }
    }
}

// 100 uF / 35 V radial electrolytic capacitor cradle (ID = 8.8 mm, wall = 1.4 mm -> OD = 11.6 mm)
module cap_100uf_cradle(cx, cy) {
    id = 8.8;
    wt = 1.4;
    od = id + 2 * wt; // 11.6 mm
    translate([cx, cy, wb - 0.3]) {
        difference() {
            cylinder(h = 4.5 + 0.3, d = od, $fn = 36);
            translate([0, 0, 1.0])
                cylinder(h = 4.5, d = id, $fn = 36);
            // Side lead pass-through slot
            translate([0, -id / 2 - wt - 0.5, 2.8])
                cube([3.2, 4.0, 4.2], center = true);
        }
    }
}

// ---- Motor Bay Internals -------------------------------------------------
module motor_bay_features() {
    if (motor_type == "nema17") {
        cradle_w = 43.2;
        side_gap = (in_w - cradle_w) / 2;

        // Side centering ribs hugging NEMA 17 body (leave JST-PH center clear on -X side!)
        if (side_gap > 0.3) {
            for (dy = [-12, 12]) {
                translate([cradle_w / 2, motor_cy + dy - 4.0, wb - 0.3])
                    cube([side_gap + 0.3, 8.0, body_d - wb - 3.0 + 0.3]);
            }
            // Left (-X) ribs clear center JST-PH zone
            translate([-in_w / 2 - 0.3, motor_cy + 10.5, wb - 0.3])
                cube([side_gap + 0.3, 7.0, body_d - wb - 3.0 + 0.3]);
            translate([-in_w / 2 - 0.3, motor_cy - 17.5, wb - 0.3])
                cube([side_gap + 0.3, 6.0, body_d - wb - 3.0 + 0.3]);
        }

        // Rear motor cradle support ribs (1.0 mm raised seat -> preserves full Z clearance!)
        for (dy = [-14, 0, 14]) {
            translate([-16.0, motor_cy + dy - 1.5, wb - 0.3])
                cube([32.0, 3.0, 1.0 + 0.3]);
        }
    } else if (motor_type == "28byj48") {
        // Cylindrical cradle collar for 28.0 mm motor (28.8 mm ID)
        ring_id = 28.8;
        ring_od = 33.0;
        difference() {
            translate([0, motor_cy, wb - 0.3])
                cylinder(h = 4.2 + 0.3, d = ring_od, $fn = 64);
            translate([0, motor_cy, wb - 0.6])
                cylinder(h = 5.5, d = ring_id, $fn = 64);
            // Cut wire-box pocket pointing DOWN (-Y) straight toward centered partition slot
            translate([0, motor_cy - 14.5, wb + 2.5])
                cube([18.0, 13.0, 7.0], center = true);
        }
    } else if (motor_type == "dc_jga25") {
        // Cylindrical cradle saddle for 25.0 mm JGA25-370 gearmotor (25.8 mm ID)
        ring_id = 25.8;
        ring_od = 30.6;
        difference() {
            translate([0, motor_cy, wb - 0.3])
                cylinder(h = 8.0 + 0.3, d = ring_od, $fn = 56);
            translate([0, motor_cy, wb - 0.6])
                cylinder(h = 9.5, d = ring_id, $fn = 56);
            translate([0, motor_cy - 12.5, wb + 4.0])
                cube([14.0, 10.0, 10.0], center = true);
        }
        // Dual side gusset ribs stabilizing heavy cylindrical gearmotor
        for (sx = [-1, 1]) {
            translate([sx * (ring_od / 2 - 0.5) - (sx > 0 ? 0 : (in_w - ring_od) / 2 + 0.5),
                       motor_cy - 2.0, wb - 0.3])
                cube([(in_w - ring_od) / 2 + 0.5 + 0.3, 4.0, 7.0 + 0.3]);
        }
    }
}

// ---- Electronics Bay Internals (Zero-Collision Verified Layouts) ---------
module electronics_bay_features() {
    if (mcu_type == "esp32_devkit") {
        if (motor_type == "28byj48") {
            // Left: ESP32 DevKit v1/38p (28.4 x 56.0 mm) @ cx = -15.5 (clears BL boss -31.4)
            pcb_edge_cradle(cx = -15.5, y_bot = y_bot_in, pcb_w = 28.4, pcb_l = 56.0,
                            elev = 3.5, rail_h = 4.6, open_bot = true, open_top = false);
            // Right: ULN2003 (32 x 35 mm) @ (19.0, -14.0) — X+Y slotted ±1.5 mm, Ø3.0 mm
            uln2003_standoffs(cx = 19.0, cy = -14.0, hx = 26.0, hy = 29.0, elev = 3.5);
        } else if (motor_type == "dc_jga25") {
            // Left: ESP32 DevKit (28.4 x 56.0) @ cx = -9.5 (clears BL boss -25.4)
            pcb_edge_cradle(cx = -9.5, y_bot = y_bot_in, pcb_w = 28.4, pcb_l = 56.0,
                            elev = 3.5, rail_h = 4.8, open_bot = true, open_top = false);
            // Right bottom: Nested Dual-Buck Cradle (>= 25.9 mm above y_bot_in — clears DC-022 + tabs!)
            nested_buck_cradle(cx = 20.0, y_bot = y_bot_in + 25.9);
            // Right top: Dedicated DC Driver Bay (25.6 mm inner width, TB6612/DRV8833/MX1508)
            dc_driver_bay(cx = 19.0, cy = part_y - 12.5);
            // Above DevKit left of centered wire slot: 100 uF / 35 V cap cradle
            cap_100uf_cradle(cx = -18.5, cy = part_y - 9.0);
        } else {
            // NEMA 17 + ESP32 DevKit:
            // Left: DevKit (28.4 x 56.0) @ cx = -8.5 (rail -23.9 clears BL boss -24.4)
            pcb_edge_cradle(cx = -8.5, y_bot = y_bot_in, pcb_w = 28.4, pcb_l = 56.0,
                            elev = 3.5, rail_h = 4.8, open_bot = true, open_top = false);
            // Right bottom: Nested Dual-Buck Cradle (>= 25.9 mm above y_bot_in — clears DC-022 + tabs!)
            nested_buck_cradle(cx = 19.5, y_bot = y_bot_in + 25.9);
            // Right top: Dedicated StepStick Carrier Bay (20 x 24 mm)
            stepstick_carrier_bay(cx = 19.5, cy = part_y - 12.5);
            // Above DevKit left of centered wire slot: 100 uF / 35 V cap cradle
            cap_100uf_cradle(cx = -18.0, cy = part_y - 9.0);
        }
    } else if (mcu_type == "esp32_s3") {
        // ESP32-S3 DevKitC-1 (28.4 x 69.0 mm) @ cx = -8.5 (clears BL boss -24.4)
        pcb_edge_cradle(cx = -8.5, y_bot = y_bot_in, pcb_w = 28.4, pcb_l = 69.0,
                        elev = 3.5, rail_h = 4.8, open_bot = true, open_top = false);
        // Right bottom: Nested Dual-Buck Cradle (>= 25.9 mm above y_bot_in — clears DC-022 + tabs!)
        nested_buck_cradle(cx = 19.5, y_bot = y_bot_in + 25.9);
        // Right top: StepStick Carrier Bay or DC Driver Bay
        if (motor_type == "dc_jga25") {
            dc_driver_bay(cx = 19.0, cy = part_y - 12.5);
        } else {
            stepstick_carrier_bay(cx = 19.5, cy = part_y - 12.5);
        }
        // Above S3 left of centered wire slot: 100 uF / 35 V cap cradle (shifted +1.5 mm so -Y lead slot is 100% open!)
        cap_100uf_cradle(cx = -18.0, cy = part_y - 5.0);
    } else if (mcu_type == "esp32_c3") {
        if (motor_type == "28byj48") {
            // Bottom-left: ESP32-C3 SuperMini (18.5 x 23.2 mm) @ cx = -7.0 (rail -17.45 clears BL -21.4)
            pcb_edge_cradle(cx = -7.0, y_bot = y_bot_in, pcb_w = 18.5, pcb_l = 23.2,
                            elev = 3.5, rail_h = 4.2, open_bot = true, open_top = false);
            // Upper: ULN2003 (32 x 35 mm) @ (-3.0, -14.0) — X+Y slotted ±1.5 mm, Ø3.0 mm
            uln2003_standoffs(cx = -3.0, cy = -14.0, hx = 26.0, hy = 29.0, elev = 3.5);
        } else {
            // NEMA 17 + ESP32-C3:
            // Bottom-left: ESP32-C3 SuperMini (18.5 x 23.2 mm) @ cx = -9.5 (rail -19.95 clears BL -23.4)
            pcb_edge_cradle(cx = -9.5, y_bot = y_bot_in, pcb_w = 18.5, pcb_l = 23.2,
                            elev = 3.5, rail_h = 4.2, open_bot = true, open_top = false);
            // Top-left: Dedicated StepStick Carrier Bay (20 x 24 mm) @ (-10.5, -12.0)
            stepstick_carrier_bay(cx = -10.5, cy = -12.0);
            // Right bottom: Nested Dual-Buck Cradle (>= 25.9 mm above y_bot_in — clears DC-022 + tabs!)
            nested_buck_cradle(cx = 15.0, y_bot = y_bot_in + 25.9);
            // Right top: 100 uF / 35 V cap cradle
            cap_100uf_cradle(cx = 15.0, cy = part_y - 6.6);
        }
    } else if (mcu_type == "uln2003") {
        uln2003_standoffs(cx = 0.0, cy = y_bot_in + elec_h / 2, hx = 26.0, hy = 29.0, elev = 3.5);
    }
}

// ---- USB & Panel Coordinate Helpers --------------------------------------
function usb_x() =
    (mcu_type == "esp32_devkit" && motor_type == "28byj48") ? -15.5
  : (mcu_type == "esp32_devkit" && motor_type == "dc_jga25") ?  -9.5
  : (mcu_type == "esp32_devkit")                             ?  -8.5
  : (mcu_type == "esp32_s3")                                 ?  -8.5
  : (mcu_type == "esp32_c3"     && motor_type == "28byj48")  ?  -7.0
  : (mcu_type == "esp32_c3")                                 ?  -9.5
  :                                                              0.0;

function jack_x_pos() =
    (mcu_type == "uln2003")                                  ?  0.0
  : (motor_type == "28byj48" && mcu_type == "esp32_devkit")  ? 17.2
  : (motor_type == "28byj48" && mcu_type == "esp32_c3")      ?  8.7
  : (motor_type == "dc_jga25")                               ? 14.7
  : (mcu_type == "esp32_c3")                                 ?  9.7
  :                                                            14.2;

// 45° chamfered rectangular cutout along Y axis (zero drooping horizontal bridges; roof points +Z)
module chamfered_slot_y_cut(w, h, depth, ch = 2.0) {
    rotate([-90, 0, 0])
        rotate([0, 0, 180])
            linear_extrude(height = depth, center = true, convexity = 4)
                polygon([
                    [-w / 2,      -h / 2],
                    [ w / 2,      -h / 2],
                    [ w / 2,       h / 2 - ch],
                    [ w / 2 - ch,  h / 2],
                    [-w / 2 + ch,  h / 2],
                    [-w / 2,       h / 2 - ch]
                ]);
}

// 45° chamfered rectangular cutout along X axis (zero drooping horizontal bridges; roof points +Z)
module chamfered_slot_x_cut(wy, hz, depth, ch = 2.0) {
    rotate([0, 90, 0])
        linear_extrude(height = depth, center = true, convexity = 4)
            polygon([
                [ hz / 2,      -wy / 2],
                [-hz / 2 + ch, -wy / 2],
                [-hz / 2,      -wy / 2 + ch],
                [-hz / 2,       wy / 2 - ch],
                [-hz / 2 + ch,  wy / 2],
                [ hz / 2,       wy / 2]
            ]);
}

// ---- Main Body Assembly --------------------------------------------------
module chain_driver_body() {
    difference() {
        // Outer shell + internal bays + solid corner bosses ALL unioned FIRST
        // so the OUTERMOST difference() guarantees all 4 M3 pilot holes stay 100% open 360°!
        union() {
            difference() {
                // Outer rounded box shell
                linear_extrude(height = body_d, convexity = 10)
                    rounded_rect_2d(body_w, body_h, cr);

                // 1. Hollow electronics bay cavity (bottom half)
                translate([0, y_min + wall + elec_h / 2, wb])
                    linear_extrude(height = body_d - wb + ov, convexity = 8)
                        rounded_rect_2d(in_w, elec_h, max(1.0, cr - wall));

                // 2. Hollow motor bay cavity (top half)
                translate([0, part_y + pt + motor_h / 2, wb])
                    linear_extrude(height = body_d - wb + ov, convexity = 8)
                        rounded_rect_2d(in_w, motor_h, max(1.0, cr - wall));

                // 3. Universal twin female dovetail quick-release slots in Z=0 back wall
                twin_dovetail_female_cut(y_bottom = y_min, slot_len = dt_slot_len(), ov = ov);

                // 4. Centered 22 mm partition wire pass-through slot w/ 45° roof
                translate([0, part_y + pt / 2, wb + 11.5])
                    chamfered_slot_y_cut(22.0, 15.0, pt + 2.4, ch = 4.0);
                // Side vent notches through partition (clear of bosses/walls)
                for (vx = [-18, 18]) {
                    if (abs(vx) < in_w / 2 - 5.5)
                        translate([vx, part_y + pt / 2, wb + 8.0])
                            chamfered_slot_y_cut(6.0, 9.0, pt + 2.4, ch = 2.0);
                }

                // 5. Left-wall JST-PH motor cable notch (NEMA 17): 17.0 mm wide, Z = 7.0 .. 28.0 mm
                if (motor_type == "nema17") {
                    translate([x_min + wall / 2, motor_cy - 2.0, 17.5])
                        chamfered_slot_x_cut(17.0, 21.0, wall + 2.4, ch = 2.5);
                }

                // 6a. Bottom-wall USB cutout (45° top chamfers; Z_bot = 7.8 mm clears 8 mm tall overmolded plugs!)
                if (mcu_type != "uln2003") {
                    usb_w = (mcu_type == "esp32_s3") ? 26.0 : 13.6;
                    usb_h = 8.6;
                    usb_z = 7.8 + usb_h / 2; // Z = 7.8 .. 16.4 (well above dovetail Z=3.5!)
                    translate([usb_x(), y_min + wall / 2, usb_z])
                        chamfered_slot_y_cut(usb_w, usb_h, wall + 2.4, ch = 2.0);
                }

                // 6b. Bottom-wall DC barrel jack (45° teardrop roof pointing +Z + 2.5 mm thinned pocket)
                jx     = jack_x_pos();
                jack_z = wb + 10.5;
                translate([jx, y_min - ov, jack_z])
                    rotate([-90, 0, 0])
                        rotate([0, 0, 180])
                            teardrop_cyl(wall + 2 * ov, barrel_jack_d, fn = 36);
                // Internal flat thinning to 2.5 mm wall for barrel jack nut threads
                translate([jx, y_min + 2.5, jack_z])
                    rotate([-90, 0, 0])
                        cylinder(h = wall + 1.0, d = barrel_jack_d + 6.5, $fn = 36);

                // 7. Right-wall 2x Ø12.5 mm buttons (NO duplicate side-wall LED hole!)
                //    Placed at btn_z = body_d - 11.0 mm on ALL 7 bodies:
                //    Ø18.0 pocket top = body_d - 2.0; M12 nut top = body_d - 2.34 (+0.94 clear of cover lip);
                //    PBS-110 clears 12 mm TMC2209 heatsink (+1.8 mm) & ULN2003+JST-XH (+2.9 mm)!
                btn_z  = body_d - 11.0;
                btn_y1 = (motor_type == "28byj48") ? -8.0 : (part_y - 10.0);
                btn_y2 = btn_y1 - 20.0; // Exact 20.0 mm C-C spacing (zero pocket overlap!)

                for (by = [btn_y1, btn_y2]) {
                    translate([x_max - wall - ov, by, btn_z])
                        rotate([0, 90, 0])
                            rotate([0, 0, 90])
                                teardrop_cyl(wall + 2 * ov, button_d,
                                             max_top_y = button_d / 2, fn = 36);
                    // Thin internal nut pocket to 2.5 mm wall (Ø18.0 -> 2.0 mm solid rib between!)
                    translate([x_max - wall - 0.8, by, btn_z])
                        rotate([0, 90, 0])
                            cylinder(h = (wall - 2.5) + 0.8, d = button_d + 5.5, $fn = 36);
                }

                // 8. Left-wall vertical cooling louvers (45° roof, zero bridge sag)
                elec_vent_z = min(body_d - 10.0, wb + 14.0);
                for (i = [0 : 3]) {
                    vy = y_bot_in + 14.0 + i * 9.0;
                    if (vy < part_y - 5.0)
                        translate([x_min + wall / 2, vy, elec_vent_z])
                            chamfered_slot_x_cut(2.4, 12.0, wall + 2.4, ch = 1.2);
                }
                for (vy = [motor_cy + 10.5, motor_cy + 16.5]) {
                    if (vy < y_max - wall - 4.0)
                        translate([x_min + wall / 2, vy, wb + 12.0])
                            chamfered_slot_x_cut(2.4, 11.0, wall + 2.4, ch = 1.2);
                }
            }

            // Internal motor bay & electronics bay features
            motor_bay_features();
            electronics_bay_features();

            // 4x Corner M3 Heat-Set Insert Bosses (OD = 8.4 mm, anchored cleanly into walls)
            for (sx = [-1, 1], by = [boss_y_bot, boss_y_top]) {
                translate([sx * boss_x, by, wb - 0.3]) {
                    hull() {
                        cylinder(h = body_d - wb + 0.3, d = 8.4, $fn = 36);
                        translate([sx * 2.4, (by > 0 ? 2.4 : -2.4), 0])
                            cylinder(h = body_d - wb + 0.3, d = 4.0, $fn = 20);
                    }
                }
            }
        }

        // ---- OUTERMOST difference(): 4x 360° OPEN M3 Heat-Set Pilot Holes! ----
        // Ø4.1 mm x 8.0 mm deep + 0.5 mm top entry chamfer at Z = body_d.
        // Subtracted AFTER unioning shell, ribs, and bosses so zero wall can ever intrude!
        for (sx = [-1, 1], by = [boss_y_bot, boss_y_top]) {
            translate([sx * boss_x, by, body_d - 8.0])
                cylinder(h = 8.0 + ov, d = 4.1, $fn = 32);
            translate([sx * boss_x, by, body_d - 0.5])
                cylinder(h = 0.5 + ov, d1 = 4.1, d2 = 5.1, $fn = 32);
        }
    }
}

// Clip tiny corner boss anchors strictly inside the rounded outer envelope
module chain_driver_body_clean() {
    intersection() {
        chain_driver_body();
        translate([0, 0, -0.5])
            linear_extrude(height = body_d + 1.0, convexity = 10)
                rounded_rect_2d(body_w, body_h, cr);
    }
}

chain_driver_body_clean();
