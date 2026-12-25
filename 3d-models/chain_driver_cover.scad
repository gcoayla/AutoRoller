// chain_driver_cover.scad — Parametric front cover + tight chain-retention shroud.
//
// Oriented flat on Z = 0 (3.5 mm integrated motor bulkhead plate!) with the
// circular chain-retention shroud extending upward in +Z. Prints 100% support-free!
//
// Matches the EXACT footprint and 4x corner M3 bolt coordinates of every
// chain_driver_body.scad variant via shared enclosure_dims() in autoroller_lib.scad.

use <autoroller_lib.scad>;

/* [Matching Hardware Variant] */
// Motor family (must match body)
motor_type   = "nema17";       // [nema17:NEMA 17 (42mm), 28byj48:28BYJ-48 (28mm geared), dc_jga25:JGA25-370 DC gearmotor]
// MCU / driver bay layout (must match body)
mcu_type     = "esp32_devkit"; // [esp32_devkit:ESP32 DevKit v1/38p, esp32_c3:ESP32-C3 SuperMini, uln2003:Standalone ULN2003]
// Chain preset (sets shroud diameter & tangent slot width)
chain_preset = "chain10";      // [chain10:#10 4.5mm / 6.0mm pitch, eu61:EU #10 4.5mm / 6.1mm pitch, chain6:#6 6.0mm / 9.0mm pitch, chain3:Micro 3.0mm / 4.0mm pitch]

/* [Shroud Tuning] */
// Extra radial clearance between wheel OD and shroud ID (mm total diameter delta)
shroud_clr   = 2.8;            // [2.0:0.2:4.5]
// Shroud wall thickness (mm)
shroud_wall  = 2.6;            // [2.0:0.2:4.0]

/* [Quality] */
$fn = 72;

// ---- Shared Geometry & Dimensions ----------------------------------------
eps   = ar_eps();
cr    = ar_corner_r();
pt_t  = ar_bulkhead_t();       // 3.5 mm solid motor mounting bulkhead!

dims       = enclosure_dims(motor_type, mcu_type, 0);
body_w     = dims[0];
body_h     = dims[1];
part_y     = dims[5];
motor_cy   = dims[6];
shaft_y    = dims[7];
boss_x     = dims[8];
boss_y_top = dims[9];
boss_y_bot = dims[10];

// Matching bead wheel dimensions so shroud hugs wheel tightly without rubbing
wdims      = chain_wheel_od(chain_preset, motor_type);
pitch_d    = wdims[0];
wheel_od   = wdims[1];
wheel_h    = wdims[2];
collar_h   = wdims[3];
bead_d     = chain_bead_d(chain_preset);

shroud_id  = wheel_od + shroud_clr;
shroud_od  = shroud_id + 2 * shroud_wall;
shroud_h   = wheel_h + collar_h;  // Covers full wheel + hub collar
slot_w     = bead_d + 2.5;        // Tangent chain entry/exit channel width

// ---- Cover Plate + Motor Bulkhead + Chain Shroud -------------------------
module chain_driver_cover() {
    difference() {
        union() {
            // 1. Flat cover / 3.5 mm integrated motor mounting bulkhead
            linear_extrude(height = pt_t, convexity = 10)
                rounded_rect_2d(body_w, body_h, cr);

            // 2. Integrated circular chain-retention shroud wrapping bead wheel
            translate([0, shaft_y, pt_t - eps])
                cylinder(h = shroud_h + eps, d = shroud_od, $fn = 84);

            // 3. Tangent straight chain-guide drop cheeks extending slightly below shroud
            guide_bot = shaft_y - shroud_od / 2 - 4.5;
            guide_len = shaft_y - guide_bot;
            translate([-(pitch_d / 2 + slot_w / 2 + shroud_wall), guide_bot, pt_t - eps])
                cube([pitch_d + slot_w + 2 * shroud_wall, guide_len, shroud_h * 0.72 + eps]);

            // 4. Subtle embossed UP alignment chevron above shroud / top rim
            mark_y = min(body_h / 2 - 4.2, shaft_y + shroud_od / 2 + 3.2);
            if (mark_y <= body_h / 2 - 2.6 && mark_y > shaft_y + shroud_od / 2 + 1.0) {
                translate([0, mark_y, pt_t - eps])
                    linear_extrude(height = 0.55 + eps, convexity = 4)
                        polygon([
                            [-4.0, -1.2],
                            [ 0.0,  1.8],
                            [ 4.0, -1.2],
                            [ 2.2, -1.2],
                            [ 0.0,  0.4],
                            [-2.2, -1.2]
                        ]);
            }
        }

        // ---- Hollow interior of circular chain-retention shroud ----------
        translate([0, shaft_y, pt_t])
            cylinder(h = shroud_h + 1.0, d = shroud_id, $fn = 84);

        // ---- Tangent bottom chain entry & exit slots w/ flared lips ------
        guide_bot = shaft_y - shroud_od / 2 - 6.0;
        slot_len  = shaft_y - guide_bot;
        for (sx = [-1, 1]) {
            // Main tangent vertical slot open from wheel pitch circle straight down
            translate([sx * pitch_d / 2, guide_bot + slot_len / 2, pt_t + shroud_h / 2 + 0.1])
                cube([slot_w, slot_len + 0.2, shroud_h + 0.6], center = true);

            // Smooth flared entry chamfer at bottom mouth (widens +2.0 mm each side!)
            translate([sx * pitch_d / 2, shaft_y - shroud_od / 2 - 4.6, pt_t + shroud_h * 0.36])
                rotate([0, 0, 45])
                    cube([slot_w + 1.5, slot_w + 1.5, shroud_h + 1.0], center = true);
        }

        // Relief opening between the two tangent guide rails (saves filament & guides cleanly)
        translate([0, shaft_y - shroud_od / 2 - 2.8, pt_t + shroud_h / 2 + 0.1])
            cube([max(1.0, pitch_d - slot_w - 2 * shroud_wall), 8.0, shroud_h + 0.6], center = true);

        // Slight top-inner entry bevel around open front rim of shroud (easier chain install)
        translate([0, shaft_y, pt_t + shroud_h - 0.6])
            cylinder(h = 0.8 + eps, d1 = shroud_id, d2 = shroud_id + 1.4, $fn = 84);

        // Radial Ø4.5 mm hex-key access hole at wheel collar height (+Y top of shroud)
        // Lets builder tighten M3 set screw straight through shroud with an Allen key!
        translate([0, shaft_y, pt_t + wheel_h + collar_h / 2])
            rotate([-90, 0, 0])
                cylinder(h = shroud_od / 2 + 2.0, d = 4.6, $fn = 36);

        // ---- Exact Motor Mounting Bulkhead Patterns (Z = 0 .. 3.5 mm) ----
        if (motor_type == "nema17") {
            // Ø22.8 mm central pilot boss bore
            translate([0, shaft_y, -eps])
                cylinder(h = pt_t + 2 * eps, d = 22.8, $fn = 64);

            // Exact 31.0 x 31.0 mm 4x M3 mounting holes w/ flush countersink at Z=3.5
            // Keeps M3x8 flathead screws 100% clear even inside chain6 shroud!
            for (sx = [-1, 1], sy = [-1, 1]) {
                translate([sx * 15.5, shaft_y + sy * 15.5, -eps])
                    cylinder(h = pt_t + 2 * eps, d = 3.4, $fn = 32);
                translate([sx * 15.5, shaft_y + sy * 15.5, pt_t - 1.7])
                    cylinder(h = 1.7 + eps, d1 = 3.4, d2 = 6.2, $fn = 32);
                // Vertical screw/hex-driver access channel clearing shroud wall (e.g. chain6 at r=20.95..23.55 mm)
                translate([sx * 15.5, shaft_y + sy * 15.5, pt_t - 0.1])
                    cylinder(h = shroud_h + 1.1, d = 6.4, $fn = 36);
            }
        } else if (motor_type == "28byj48") {
            // Ø9.6 mm offset pilot boss bore aligned with wheel center
            translate([0, shaft_y, -eps])
                cylinder(h = pt_t + 2 * eps, d = 9.6, $fn = 40);

            // 35.0 mm ear mounting holes (2x Ø3.2 mm at X = ±17.5, Y = motor_cy)
            for (sx = [-1, 1]) {
                translate([sx * 17.5, motor_cy, -eps])
                    cylinder(h = pt_t + 2 * eps, d = 3.2, $fn = 32);
                translate([sx * 17.5, motor_cy, pt_t - 1.6])
                    cylinder(h = 1.6 + eps, d1 = 3.2, d2 = 6.0, $fn = 32);
            }
        } else if (motor_type == "dc_jga25") {
            // Ø7.5 mm central pilot boss bore
            translate([0, shaft_y, -eps])
                cylinder(h = pt_t + 2 * eps, d = 7.5, $fn = 40);

            // 17.0 mm M3 faceplate mount holes (flush countersunk beneath wheel!)
            for (sx = [-1, 1]) {
                translate([sx * 8.5, shaft_y, -eps])
                    cylinder(h = pt_t + 2 * eps, d = 3.2, $fn = 32);
                translate([sx * 8.5, shaft_y, pt_t - 1.6])
                    cylinder(h = 1.6 + eps, d1 = 3.2, d2 = 6.0, $fn = 32);
            }
        }

        // ---- 4x Corner M3 Countersunk/Counterbored Cover Mounting Holes --
        for (sx = [-1, 1], by = [boss_y_bot, boss_y_top]) {
            translate([sx * boss_x, by, -eps])
                cylinder(h = pt_t + 2 * eps, d = 3.4, $fn = 32);
            translate([sx * boss_x, by, pt_t - 1.8])
                cylinder(h = 1.8 + eps, d = 6.2, $fn = 32);
        }

        // ---- Driver Cooling Louvers over Electronics Bay -----------------
        louver_w = min(body_w - 22.0, 32.0);
        louver_y_top = part_y - 10.0;
        louver_y_bot = -body_h / 2 + 12.0;
        n_louvers = floor((louver_y_top - louver_y_bot) / 6.5);
        for (i = [0 : n_louvers]) {
            ly = louver_y_bot + i * 6.5;
            // Stay safely clear of tangent chain guide drop region
            if (ly < shaft_y - shroud_od / 2 - 7.5) {
                translate([0, ly, -eps])
                    linear_extrude(height = pt_t + 2 * eps, convexity = 4)
                        hull() {
                            translate([-louver_w / 2, 0]) circle(d = 2.4, $fn = 20);
                            translate([ louver_w / 2, 0]) circle(d = 2.4, $fn = 20);
                        }
            }
        }

        // ---- Front Status LED Light Window (mates w/ led_diffuser.stl) ---
        led_x = body_w / 2 - 11.5;
        led_y = -body_h / 2 + 8.5;
        translate([led_x, led_y, -eps])
            cylinder(h = pt_t + 2 * eps, d = 5.2, $fn = 36);
    }
}

chain_driver_cover();
