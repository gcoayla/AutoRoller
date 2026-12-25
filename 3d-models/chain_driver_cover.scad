// chain_driver_cover.scad — Flat 3.6 mm front bulkhead lid (two-piece shroud architecture).
//
// Prints flat front-face-down at Z = 0 with ZERO integrated shroud blocking screws!
// Bolt on matching chain_shroud.scad (shroud_chain10/6/3.stl) using 2x M3 x 8-10 mm
// screws straight into the standardized captive M3 hex nut recesses on the back face.
//
// Features:
//   - 1.4 mm tall recessed alignment lip around inner bay perimeters (0.35 mm radial
//     clearance inside body walls, cleared around all 4 corner bosses & shroud nuts)
//   - 4x corner M3 thru + Ø6.8 x 1.70 mm 90° flathead CSK (0.00 mm² overhang!)
//   - 100% unobstructed motor mounts with TRUE 90° countersinks:
//       * NEMA 17:    4x Ø3.4 thru + Ø6.8 x 1.70 mm 90° CSK + Ø22.8 pilot bore
//       * 28BYJ-48:   2.0 mm rear recessed can+ear pocket (1.6 mm seat -> 8.4 mm shaft!)
//                     + 2x Ø3.4 @ ±17.5 + Ø6.2 x 1.35 mm CSK (0.25 mm shank land) + Ø9.6 pilot bore
//       * JGA25-370:  Ø26.0 x 1.8 mm rear recessed pocket (1.8 mm seat -> 10.2 mm shaft!)
//                     + 6x Ø3.4 on Ø17.0 PC + Ø6.2 x 1.35 mm CSK (0.45 mm shank land) + Ø7.5 pilot bore
//   - 2x standardized M3 shroud mounts + rear captive M3 hex nut recesses (5.7 mm AF)
//   - Cooling louvers kept >= 4.0 mm clear of Ø9.80 mm LED diffuser cup on ALL covers

use <autoroller_lib.scad>;

/* [Matching Hardware Variant] */
// Motor family (must match body)
motor_type   = "nema17";       // [nema17:NEMA 17 (42mm), 28byj48:28BYJ-48 (28mm geared), dc_jga25:JGA25-370 DC gearmotor]
// MCU / driver bay layout (must match body)
mcu_type     = "esp32_devkit"; // [esp32_devkit:ESP32 DevKit v1/38p, esp32_s3:ESP32-S3 DevKitC-1, esp32_c3:ESP32-C3 SuperMini, uln2003:Standalone ULN2003]
// Chain preset (sets standardized shroud mounting hole spacing)
chain_preset = "chain10";      // [chain10:#10 4.5mm / 6.0mm (shroud ±24.8), eu61:EU #10 4.5mm / 6.1mm (shroud ±24.8), chain6:#6 6.0mm / 9.0mm (shroud ±27.5), chain3:Micro 3.0mm / 4.0mm (shroud ±24.8)]

/* [Quality] */
$fn = 64;

// ---- Shared Geometry & Dimensions ----------------------------------------
ov    = ar_cut_ov();
wall  = ar_wall();
pt    = ar_partition_t();
cr    = ar_corner_r();
pt_t  = ar_bulkhead_t(); // 3.6 mm solid flat cover / bulkhead plate

dims       = enclosure_dims(motor_type, mcu_type, 0);
body_w     = dims[0];
body_h     = dims[1];
elec_h     = dims[3];
motor_h    = dims[4];
part_y     = dims[5];
motor_cy   = dims[6];
shaft_y    = dims[7];
boss_x     = dims[8];
boss_y_top = dims[9];
boss_y_bot = dims[10];

in_w       = body_w - 2 * wall;
y_min      = -body_h / 2;

lip_h      = 1.4;
lip_clr    = 0.35; // Radial clearance inside body cavity walls
lip_t      = 1.6;
smx        = shroud_mount_x(chain_preset); // ±24.8 (chain10/3/eu61), ±27.5 (chain6)
nut_af     = 5.7;
nut_r      = (nut_af / 2) / cos(30);       // 3.291 mm
nut_depth  = 2.4;                          // Leaves 1.2 mm solid clamping wall

// ---- Recessed Alignment Lip Helper ---------------------------------------
module bay_lip_ring(cy, bay_h) {
    ow = in_w - 2 * lip_clr;
    oh = bay_h - 2 * lip_clr;
    ocr = max(0.8, cr - wall - lip_clr);
    iw = ow - 2 * lip_t;
    ih = oh - 2 * lip_t;
    icr = max(0.4, ocr - lip_t);

    linear_extrude(height = lip_h + 0.2, convexity = 8)
        difference() {
            rounded_rect_2d(ow, oh, ocr);
            rounded_rect_2d(iw, ih, icr);
        }
}

// ---- Cover Plate + Alignment Lip + Motor Bulkhead ------------------------
module chain_driver_cover() {
    led_x  = body_w / 2 - 15.0;
    led_y  = -body_h / 2 + 12.0;
    btn_y1 = (motor_type == "28byj48") ? -8.0 : (part_y - 10.0);
    btn_y2 = btn_y1 - 20.0;

    difference() {
        union() {
            // 1. Flat 3.6 mm cover / motor mounting bulkhead plate
            linear_extrude(height = pt_t, convexity = 10)
                rounded_rect_2d(body_w, body_h, cr);

            // 2. 1.4 mm tall recessed alignment lip around BOTH bay inner perimeters
            //    (cleared around 4x corner bosses, motor pocket, shroud nut recesses, and button M12 nuts!)
            difference() {
                union() {
                    translate([0, y_min + wall + elec_h / 2, pt_t - 0.2])
                        bay_lip_ring(0, elec_h);
                    translate([0, part_y + pt + motor_h / 2, pt_t - 0.2])
                        bay_lip_ring(0, motor_h);
                }
                // Clear all 4 corner M3 bosses (boss_od 8.4 + 1.0 clearance = Ø9.4)
                for (sx = [-1, 1], by = [boss_y_bot, boss_y_top])
                    translate([sx * boss_x, by, pt_t - 0.5])
                        cylinder(h = lip_h + 1.5, d = 9.4, $fn = 32);

                // Clear rear M3 shroud captive nut recesses (Ø8.6 keepout)
                for (sx = [-1, 1])
                    translate([sx * smx, shaft_y, pt_t - 0.5])
                        cylinder(h = lip_h + 1.5, d = 8.6, $fn = 32);

                // Clean relief notch clearing body's +X right-wall M12x0.75 button nuts (cover flips 180° around Y -> -X!)
                translate([-in_w / 2 - ov, btn_y2 - 9.0, pt_t - 0.5])
                    cube([lip_clr + lip_t + 0.4 + ov, (btn_y1 + 9.0) - (btn_y2 - 9.0), lip_h + 1.5]);

                // Clear 28BYJ-48 recessed ear pockets in alignment lip
                if (motor_type == "28byj48") {
                    translate([0, motor_cy, pt_t - 0.5])
                        linear_extrude(height = lip_h + 1.5, convexity = 4)
                            hull() {
                                translate([-18.2, 0]) circle(d = 9.0, $fn = 24);
                                translate([ 18.2, 0]) circle(d = 9.0, $fn = 24);
                            }
                }
            }

            // 3. Subtle embossed UP alignment arrow near top inside perimeter (rear face Z=pt_t)
            //    (Front face Z=0 stays 100% flat on build plate!)
            translate([0, body_h / 2 - 4.0, pt_t - 0.1])
                linear_extrude(height = 0.6, convexity = 4)
                    polygon([
                        [-3.6, -1.0],
                        [ 0.0,  1.6],
                        [ 3.6, -1.0],
                        [ 1.8, -1.0],
                        [ 0.0,  0.3],
                        [-1.8, -1.0]
                    ]);
        }

        // ---- Exact Unobstructed Motor Mounting Bulkheads -----------------
        if (motor_type == "nema17") {
            // Ø22.8 mm central pilot boss bore
            translate([0, shaft_y, -ov])
                cylinder(h = pt_t + 2 * ov, d = 22.8, $fn = 64);

            // 31.0 x 31.0 mm 4x M3 mounting holes w/ TRUE 90° countersink at front Z=0
            // d1 = 3.4, d2 = 6.8, h = 1.70 mm -> (6.8 - 3.4) / 2 = 1.70 (exact 90°!)
            for (sx = [-1, 1], sy = [-1, 1]) {
                translate([sx * 15.5, shaft_y + sy * 15.5, -ov])
                    cylinder(h = pt_t + 2 * ov, d = 3.4, $fn = 32);
                translate([sx * 15.5, shaft_y + sy * 15.5, -ov])
                    cylinder(h = 1.70 + ov, d1 = 6.8 + 2 * ov, d2 = 3.4, $fn = 32);
            }
        } else if (motor_type == "28byj48") {
            // Rear 2.0 mm recessed pocket (Ø30.0 can + flush ear recess -> 1.6 mm seat,
            // exposing 8.4 mm of shaft!)
            translate([0, motor_cy, pt_t - 2.0])
                cylinder(h = 2.0 + ov, d = 30.0, $fn = 64);
            translate([0, motor_cy, pt_t - 2.0])
                linear_extrude(height = 2.0 + ov, convexity = 4)
                    hull() {
                        translate([-17.5, 0]) circle(d = 8.4, $fn = 28);
                        translate([ 17.5, 0]) circle(d = 8.4, $fn = 28);
                    }

            // Ø9.6 mm offset pilot boss bore aligned with shaft_y
            translate([0, shaft_y, -ov])
                cylinder(h = pt_t + 2 * ov, d = 9.6, $fn = 40);

            // 35.0 mm ear holes at (±17.5, motor_cy): Ø3.4 thru + Ø6.2 x 1.35 mm CSK (0.25 mm shank land!)
            for (sx = [-1, 1]) {
                translate([sx * 17.5, motor_cy, -ov])
                    cylinder(h = pt_t + 2 * ov, d = 3.4, $fn = 32);
                translate([sx * 17.5, motor_cy, -ov])
                    cylinder(h = 1.35 + ov, d1 = 6.2 + 2 * ov, d2 = 3.4, $fn = 32);
            }
        } else if (motor_type == "dc_jga25") {
            // Rear Ø26.0 x 1.8 mm recessed gearbox pocket (1.8 mm seat -> 10.2 mm shaft!)
            translate([0, shaft_y, pt_t - 1.8])
                cylinder(h = 1.8 + ov, d = 26.0, $fn = 64);

            // Ø7.5 mm central pilot boss bore
            translate([0, shaft_y, -ov])
                cylinder(h = pt_t + 2 * ov, d = 7.5, $fn = 40);

            // 6x Ø3.4 mm holes on Ø17.0 mm pitch circle + Ø6.2 x 1.35 mm CSK (0.45 mm shank land!)
            for (k = [0 : 5]) {
                ang = k * 60;
                hx = 8.5 * cos(ang);
                hy = shaft_y + 8.5 * sin(ang);
                translate([hx, hy, -ov])
                    cylinder(h = pt_t + 2 * ov, d = 3.4, $fn = 28);
                translate([hx, hy, -ov])
                    cylinder(h = 1.35 + ov, d1 = 6.2 + 2 * ov, d2 = 3.4, $fn = 28);
            }
        }

        // ---- 2x Standardized M3 Shroud Mounts + Rear Captive Hex Nut Recess -
        // Flats oriented along X (±2.85 mm X, ±3.29 mm Y) so nuts clear 28byj48+c3 walls!
        for (sx = [-1, 1]) {
            translate([sx * smx, shaft_y, -ov])
                cylinder(h = pt_t + 2 * ov, d = 3.4, $fn = 32);
            // Rear captive DIN 934 M3 hex nut recess (5.7 mm AF x 2.4 mm deep)
            translate([sx * smx, shaft_y, pt_t - nut_depth])
                rotate([0, 0, 30])
                    cylinder(h = nut_depth + ov, r = nut_r, $fn = 6);
        }

        // ---- 4x Corner M3 Screws: Ø3.4 thru + TRUE 90° Flathead CSK (M3 x 8 mm) ---
        // d1 = 3.4, d2 = 6.8, h = 1.70 mm -> (6.8 - 3.4) / 2 = 1.70 (0.00 mm² overhang!)
        for (sx = [-1, 1], by = [boss_y_bot, boss_y_top]) {
            translate([sx * boss_x, by, -ov])
                cylinder(h = pt_t + 2 * ov, d = 3.4, $fn = 32);
            translate([sx * boss_x, by, -ov])
                cylinder(h = 1.70 + ov, d1 = 6.8 + 2 * ov, d2 = 3.4, $fn = 32);
        }

        // ---- Driver Cooling Louvers (>= 4.0 mm clear of Ø9.80 mm LED diffuser cup!) -
        louver_w     = min(body_w - 24.0, 34.0);
        louver_y_top = part_y - 10.0;
        // Cup top edge is led_y + 4.90; louver half-height is 1.2 -> led_y + 10.2 gives +4.10 mm clear!
        louver_y_bot = led_y + 10.2;
        if (louver_y_top >= louver_y_bot) {
            n_louvers = floor((louver_y_top - louver_y_bot) / 6.5);
            for (i = [0 : n_louvers]) {
                ly = louver_y_bot + i * 6.5;
                translate([0, ly, -ov])
                    linear_extrude(height = pt_t + 2 * ov, convexity = 4)
                        hull() {
                            translate([-louver_w / 2, 0]) circle(d = 2.4, $fn = 20);
                            translate([ louver_w / 2, 0]) circle(d = 2.4, $fn = 20);
                        }
            }
        }

        // ---- Front Status LED Light Window (mates w/ led_diffuser.stl) ---
        translate([led_x, led_y, -ov])
            cylinder(h = pt_t + 2 * ov, d = 5.2, $fn = 36);
    }
}

chain_driver_cover();
