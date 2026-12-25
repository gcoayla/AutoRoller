// chain_driver_body.scad — Parametric modular enclosure body for AutoRoller.
//
// Oriented flat on its rear wall (Z = 0) with zero supports required.
// Supports multiple motor families (NEMA 17, 28BYJ-48, DC JGA25-370), MCU/driver
// combinations (ESP32 DevKit v1/38-pin/D1 Mini, ESP32-C3 SuperMini, ULN2003),
// and embeds the universal twin female dovetail quick-release slots in the back wall.
//
// Assembly note (DFM/DFA): the motor drops straight into its open-front cradle
// from Z = body_depth and bolts directly to the 3.5 mm flat motor bulkhead inside
// chain_driver_cover.scad (zero trapped ship-in-a-bottle assembly, zero supports!).

use <autoroller_lib.scad>;

/* [Hardware Configuration] */
// Motor family
motor_type    = "nema17";       // [nema17:NEMA 17 (42mm), 28byj48:28BYJ-48 (28mm geared), dc_jga25:JGA25-370 DC gearmotor]
// Motor body length override (mm); 0 = auto (35=NEMA17 23/34mm, 42=NEMA17 40mm, 24=28BYJ-48, 54=JGA25)
motor_len     = 0;              // [0:1:65]
// MCU / driver bay layout
mcu_type      = "esp32_devkit"; // [esp32_devkit:ESP32 DevKit v1/38p + StepStick/ULN2003, esp32_c3:ESP32-C3 SuperMini + StepStick/ULN2003, uln2003:Standalone ULN2003 board]

/* [Panel Cutouts] */
// DC barrel jack hole diameter (mm): 8.2 = standard M8, 11.2 = large panel jack
barrel_jack_d = 8.2;            // [8.2, 11.2]
// Momentary tactile button hole diameter (mm)
button_d      = 12.3;           // [10.0:0.1:16.5]
// Side status LED hole diameter (mm)
led_d         = 5.3;            // [3.2:0.1:8.2]

/* [Quality] */
$fn = 56;

// ---- Shared Constants & Dimensions ---------------------------------------
eps   = ar_eps();
wall  = ar_wall();
wb    = ar_wall_back();
pt    = ar_partition_t();
cr    = ar_corner_r();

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

// ---- Reusable PCB Cradle / Standoff Helpers ------------------------------
// Vertical edge-grip U-rails for DevKit / C3 / Mini-360 / StepStick boards.
// Holds PCB edges elevated `elev` mm above floor (z = wb) so solder pins clear!
module pcb_edge_cradle(cx, y_bot, pcb_w, pcb_l, elev = 2.6, rail_h = 5.0,
                       rail_t = 1.4, open_bot = true, open_top = false) {
    pcb_t   = 1.8;
    ledge_w = 1.6;
    z0      = wb - eps;
    for (sx = [-1, 1]) {
        rx = cx + sx * (pcb_w / 2);
        // Outer guide wall
        translate([rx + (sx > 0 ? 0 : -rail_t), y_bot, z0])
            cube([rail_t, pcb_l, elev + rail_h + eps]);
        // Inner support shelf underneath PCB edges
        translate([rx + (sx > 0 ? -ledge_w : 0), y_bot, z0])
            cube([ledge_w + eps, pcb_l, elev + eps]);
    }
    // Optional end-stops keeping PCB from sliding along Y
    if (!open_bot) {
        translate([cx - pcb_w / 2 - rail_t, y_bot - rail_t, z0])
            cube([pcb_w + 2 * rail_t, rail_t + eps, elev + pcb_t + 1.0 + eps]);
    }
    if (!open_top) {
        translate([cx - pcb_w / 2 - rail_t, y_bot + pcb_l - eps, z0])
            cube([pcb_w + 2 * rail_t, rail_t + eps, elev + pcb_t + 1.0 + eps]);
    }
}

// 4x PCB standoffs with pilot holes (optional slotted relief for ULN2003 boards)
module pcb_standoffs(cx, cy, hx, hy, h = 5.0, od = 5.8, hole_d = 2.7, slot_len = 0) {
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([cx + sx * hx / 2, cy + sy * hy / 2, wb - eps]) {
            difference() {
                if (slot_len > 0) {
                    hull() {
                        translate([-slot_len / 2, 0, 0]) cylinder(h = h + eps, d = od, $fn = 28);
                        translate([ slot_len / 2, 0, 0]) cylinder(h = h + eps, d = od, $fn = 28);
                    }
                } else {
                    cylinder(h = h + eps, d = od, $fn = 28);
                }
                if (slot_len > 0) {
                    translate([0, 0, h / 2 + 0.5])
                        cube([slot_len + hole_d, hole_d, h + 1.2], center = true);
                } else {
                    translate([0, 0, 0.8])
                        cylinder(h = h + 1.0, d = hole_d, $fn = 24);
                }
            }
        }
    }
}

// ---- Motor Bay Internals -------------------------------------------------
module motor_bay_features() {
    if (motor_type == "nema17") {
        // 43.2 x 43.2 mm internal cradle centering guides + rear support ribs
        cradle_w = 43.2;
        side_gap = (in_w - cradle_w) / 2;

        // Side centering ribs hugging NEMA 17 body (leave JST-PH notch gap on -X side!)
        if (side_gap > 0.2) {
            // Right (+X) full centering guide ribs (two pads avoid friction)
            for (dy = [-12, 12]) {
                translate([cradle_w / 2, motor_cy + dy - 4.0, wb - eps])
                    cube([side_gap + eps, 8.0, body_d - wb - 3.0 + eps]);
            }
            // Left (-X) centering guide ribs (leave center clear for JST-PH 4-pin plug!)
            for (dy = [13]) {
                translate([-in_w / 2 - eps, motor_cy + dy - 3.5, wb - eps])
                    cube([side_gap + eps, 7.0, body_d - wb - 3.0 + eps]);
            }
            translate([-in_w / 2 - eps, motor_cy - 17.5, wb - eps])
                cube([side_gap + eps, 6.0, body_d - wb - 3.0 + eps]);
        }

        // Rear motor cradle support ribs (1.8 mm raised seat w/ cooling airflow channels)
        for (dy = [-14, 0, 14]) {
            translate([-16.0, motor_cy + dy - 1.5, wb - eps])
                cube([32.0, 3.0, 1.8 + eps]);
        }
    } else if (motor_type == "28byj48") {
        // Cylindrical cradle collar for 28.0 mm motor (28.8 mm ID)
        ring_id = 28.8;
        ring_od = 33.0;
        difference() {
            translate([0, motor_cy, wb - eps])
                cylinder(h = 4.2 + eps, d = ring_od, $fn = 64);
            translate([0, motor_cy, wb - 0.5])
                cylinder(h = 5.5, d = ring_id, $fn = 64);
            // Cut wire-box pocket pointing DOWN (-Y) straight toward partition slot
            translate([0, motor_cy - 14.0, wb + 2.5])
                cube([18.0, 12.0, 7.0], center = true);
        }
        // Ear mounting support ledges spanning 35.0 mm (X = ±17.5 mm)
        for (sx = [-1, 1]) {
            translate([sx * 17.5 - 3.8, motor_cy - 3.5, wb - eps])
                difference() {
                    cube([7.6, 7.0, 3.2 + eps]);
                    translate([3.8, 3.5, 0.8])
                        cylinder(h = 3.5, d = 2.8, $fn = 24);
                }
        }
    } else if (motor_type == "dc_jga25") {
        // Cylindrical cradle saddle for 25.0 mm JGA25-370 gearmotor (25.8 mm ID)
        ring_id = 25.8;
        ring_od = 30.6;
        difference() {
            translate([0, motor_cy, wb - eps])
                cylinder(h = 10.0 + eps, d = ring_od, $fn = 60);
            translate([0, motor_cy, wb - 0.5])
                cylinder(h = 11.5, d = ring_id, $fn = 60);
            // Cooling / motor terminal wire pass-through slot facing -Y
            translate([0, motor_cy - 12.5, wb + 5.0])
                cube([14.0, 10.0, 12.0], center = true);
        }
        // Dual side gusset ribs stabilizing heavy cylindrical gearmotor
        for (sx = [-1, 1]) {
            translate([sx * (ring_od / 2 - 0.5) - (sx > 0 ? 0 : (in_w - ring_od) / 2 + 0.5),
                       motor_cy - 2.0, wb - eps])
                cube([(in_w - ring_od) / 2 + 0.5 + eps, 4.0, 8.0 + eps]);
        }
    }
}

// ---- Electronics Bay Internals -------------------------------------------
module electronics_bay_features() {
    y_bot_in = y_min + wall;

    if (mcu_type == "esp32_devkit") {
        if (motor_type == "28byj48") {
            // Left: ESP32 DevKit v1/38p (28.4 x 56.0 mm); Right: ULN2003 (32 x 35 mm)
            // Centered at -14.5 / +19.0 inside 72 mm interior (X in [-36, +36]):
            // clears BL M3 boss (X <= -30.5) by +0.4 mm rail / +1.8 mm PCB,
            // DevKit right rail (+1.1) clears ULN2003 boss (+2.2) / PCB (+3.0) / slot (+3.7),
            // ULN2003 PCB (+35.0) / boss (+35.8) clear right inner wall (+36.0).
            pcb_edge_cradle(cx = -14.5, y_bot = y_bot_in, pcb_w = 28.4, pcb_l = 56.0,
                            elev = 2.6, rail_h = 4.6, open_bot = true, open_top = false);
            // ULN2003 standoffs (26 x 29 mm hole pattern, slotted for board variants)
            pcb_standoffs(cx = 19.0, cy = y_bot_in + 28.5, hx = 26.0, hy = 29.0,
                          h = 4.6, od = 5.6, hole_d = 2.6, slot_len = 2.0);
        } else {
            // Left: ESP32 DevKit v1/38p/D1 Mini edge-grip cradle (28.4 x 56.0 mm)
            pcb_edge_cradle(cx = -5.8, y_bot = y_bot_in, pcb_w = 28.4, pcb_l = 56.0,
                            elev = 2.6, rail_h = 4.8, open_bot = true, open_top = false);
            // Right bottom: Mini-360 / MP1584 buck cradle (17.5 x 22.5 mm)
            pcb_edge_cradle(cx = 18.9, y_bot = y_bot_in + 10.0, pcb_w = 17.5, pcb_l = 22.5,
                            elev = 2.0, rail_h = 3.8, rail_t = 1.2, open_bot = false, open_top = false);
            // Right top: StepStick TMC2208/2209 (15.6 x 20.8 mm) / TB6612FNG bay w/ standoffs
            pcb_edge_cradle(cx = 19.0, y_bot = y_bot_in + 36.2, pcb_w = 15.6, pcb_l = 20.8,
                            elev = 3.2, rail_h = 4.0, rail_t = 1.2, open_bot = false, open_top = false);
            // 100 uF capacitor zip-tie / resting cradle rib at bottom right
            translate([14.5, y_bot_in + 3.8, wb - eps])
                difference() {
                    cylinder(h = 4.0 + eps, d = 10.0, $fn = 32);
                    translate([0, 0, 1.0])
                        cylinder(h = 4.0, d = 7.2, $fn = 32);
                    translate([-6, 0, 2.5])
                        cube([12, 3.6, 4.0], center = true);
                }
        }
    } else if (mcu_type == "esp32_c3") {
        if (motor_type == "28byj48") {
            // Bottom: ESP32-C3 SuperMini (18.5 x 23.2 mm)
            pcb_edge_cradle(cx = -5.2, y_bot = y_bot_in, pcb_w = 18.5, pcb_l = 23.2,
                            elev = 2.2, rail_h = 4.0, open_bot = true, open_top = false);
            // Upper: ULN2003 rotated (35 x 32 mm -> 29 x 26 mm slotted standoffs)
            pcb_standoffs(cx = 0.0, cy = y_bot_in + 44.0, hx = 29.0, hy = 26.0,
                          h = 4.6, od = 5.6, hole_d = 2.6, slot_len = 2.0);
        } else {
            // Bottom-left: ESP32-C3 SuperMini (18.5 x 23.2 mm)
            pcb_edge_cradle(cx = -7.5, y_bot = y_bot_in, pcb_w = 18.5, pcb_l = 23.2,
                            elev = 2.2, rail_h = 4.2, open_bot = true, open_top = false);
            // Top-left: StepStick (15.6 x 20.8 mm)
            pcb_edge_cradle(cx = -8.7, y_bot = y_bot_in + 26.2, pcb_w = 15.6, pcb_l = 20.8,
                            elev = 3.0, rail_h = 4.0, rail_t = 1.2, open_bot = false, open_top = false);
            // Bottom-right: Mini-360 / MP1584 buck (17.5 x 22.5 mm, clears bottom-right boss)
            pcb_edge_cradle(cx = 13.0, y_bot = y_bot_in + 10.5, pcb_w = 17.5, pcb_l = 22.5,
                            elev = 2.0, rail_h = 3.8, rail_t = 1.2, open_bot = false, open_top = false);
        }
    } else if (mcu_type == "uln2003") {
        // Standalone ULN2003 breakout board (32 x 35 mm -> 26 x 29 mm slotted standoffs)
        pcb_standoffs(cx = 0.0, cy = y_bot_in + elec_h / 2, hx = 26.0, hy = 29.0,
                      h = 4.6, od = 5.8, hole_d = 2.6, slot_len = 2.2);
    }
}

// ---- USB Centerline Helper -----------------------------------------------
function usb_x() =
    (mcu_type == "esp32_devkit" && motor_type == "28byj48") ? -14.5
  : (mcu_type == "esp32_devkit")                            ?  -5.8
  : (mcu_type == "esp32_c3"     && motor_type == "28byj48") ?  -5.2
  : (mcu_type == "esp32_c3")                                ?  -7.5
  :                                                             0.0;

// ---- Main Body -----------------------------------------------------------
module chain_driver_body() {
    difference() {
        union() {
            // Outer rounded box shell
            linear_extrude(height = body_d, convexity = 10)
                rounded_rect_2d(body_w, body_h, cr);
        }

        // 1. Hollow electronics bay cavity (bottom half)
        translate([0, y_min + wall + elec_h / 2, wb])
            linear_extrude(height = body_d - wb + eps, convexity = 8)
                rounded_rect_2d(in_w, elec_h, max(1.0, cr - wall));

        // 2. Hollow motor bay cavity (top half)
        translate([0, part_y + pt + motor_h / 2, wb])
            linear_extrude(height = body_d - wb + eps, convexity = 8)
                rounded_rect_2d(in_w, motor_h, max(1.0, cr - wall));

        // 3. Universal twin female dovetail quick-release slots in Z=0 back wall
        // Open at bottom edge (y_min); closed top stop at y_min + dt_slot_len()
        twin_dovetail_female_cut(y_bottom = y_min, slot_len = dt_slot_len(), eps = eps);

        // 4. Internal partition wire pass-through + venting slots
        translate([-10.0, part_y + pt / 2, wb + 12.0])
            cube([20.0, pt + 2.0, 12.0], center = true);
        // Side vent notches through partition for StepStick heat rise
        for (vx = [-17, 17]) {
            if (abs(vx) < in_w / 2 - 4)
                translate([vx, part_y + pt / 2, wb + 6.0])
                    cube([6.0, pt + 2.0, 8.0], center = true);
        }

        // 5. Left-wall JST-PH motor cable notch (NEMA 17)
        if (motor_type == "nema17") {
            translate([x_min + wall / 2, motor_cy - 3.0, wb + 6.5])
                cube([wall + 2.0, 12.0, 9.0], center = true);
        }

        // 6. Bottom-wall cutouts (safely above Z = 0..3.2 dovetail slots!)
        // 6a. USB port cutout matching MCU centerline
        if (mcu_type != "uln2003") {
            usb_w = (mcu_type == "esp32_c3") ? 10.4 : 12.6;
            usb_h = (mcu_type == "esp32_c3") ?  5.2 :  8.0;
            usb_z = wb + 2.6 + usb_h / 2;
            translate([usb_x(), y_min + wall / 2, usb_z])
                cube([usb_w, wall + 2.0, usb_h], center = true);
        }

        // 6b. DC barrel jack hole + internal thinned 2.5 mm panel-nut pocket
        jack_x = (mcu_type == "uln2003")     ?  0.0
               : (motor_type == "28byj48" && mcu_type == "esp32_devkit") ? 16.5
               : (motor_type == "28byj48" && mcu_type == "esp32_c3")     ? 10.0
               : (mcu_type == "esp32_c3")                                ? 10.5
               :                                                           14.5;
        jack_z = wb + 10.5;
        translate([jack_x, y_min - eps, jack_z])
            rotate([-90, 0, 0])
                cylinder(h = wall + 2.0, d = barrel_jack_d, $fn = 40);
        // Internal flat thinning to 2.5 mm wall for barrel jack nut threads
        translate([jack_x, y_min + 2.5, jack_z])
            rotate([-90, 0, 0])
                cylinder(h = wall + 1.0, d = barrel_jack_d + 6.5, $fn = 40);

        // 7. Right-wall panel cutouts: 2x tactile buttons + status LED
        // Thinned internal nut pockets keep wall = 2.5 mm around every panel nut!
        btn_z  = max(wb + 11.5, body_d - 10.5);
        btn_y1 = (mcu_type == "esp32_c3" && motor_type != "28byj48") ? (part_y - 17.5)
               :                                                       (part_y - 18.0);
        btn_y2 = btn_y1 - 17.5;
        led_y  = (mcu_type == "esp32_c3" && motor_type != "28byj48") ? (part_y - 5.5)
               :                                                       (btn_y2 - 13.0);

        for (by = [btn_y1, btn_y2]) {
            translate([x_max - wall - eps, by, btn_z])
                rotate([0, 90, 0])
                    cylinder(h = wall + 2.0, d = button_d, $fn = 40);
            // Thin internal pocket to 2.5 mm wall for M12 panel nut
            translate([x_max - wall - 0.5, by, btn_z])
                rotate([0, 90, 0])
                    cylinder(h = (wall - 2.5) + 0.5, d = button_d + 5.5, $fn = 40);
        }
        // Status LED hole + internal thinning
        translate([x_max - wall - eps, led_y, btn_z])
            rotate([0, 90, 0])
                cylinder(h = wall + 2.0, d = led_d, $fn = 32);
        translate([x_max - wall - 0.5, led_y, btn_z])
            rotate([0, 90, 0])
                cylinder(h = (wall - 2.5) + 0.5, d = led_d + 5.0, $fn = 32);

        // 8. Left-wall cooling ventilation louvers (electronics bay + motor bay)
        elec_vent_z = min(body_d - 8.0, wb + 14.0);
        for (i = [0 : 3]) {
            vy = y_min + wall + 12.0 + i * 8.0;
            if (vy < part_y - 4.0)
                translate([x_min + wall / 2, vy, elec_vent_z])
                    cube([wall + 2.0, 2.4, 10.0], center = true);
        }
        // Motor bay side vents (kept clear of NEMA 17 JST-PH notch)
        for (vy = [motor_cy + 7.5, motor_cy + 14.0]) {
            if (vy < y_max - wall - 3.0)
                translate([x_min + wall / 2, vy, wb + 11.0])
                    cube([wall + 2.0, 2.4, 10.0], center = true);
        }
    }

    // Add internal motor bay & electronics bay cradles (unioned cleanly after cavity cut!)
    motor_bay_features();
    electronics_bay_features();

    // 4x Corner M3 Heat-Set Insert Bosses (OD 8.0 mm, Ø4.1 mm x 6.0 mm pilot flush w/ rim)
    for (sx = [-1, 1], by = [boss_y_bot, boss_y_top]) {
        translate([sx * boss_x, by, wb - eps]) {
            difference() {
                hull() {
                    cylinder(h = body_d - wb + eps, d = 8.0, $fn = 36);
                    // Anchor boss solidly into adjacent outer enclosure corners
                    translate([sx * 2.0, (by > 0 ? 2.0 : -2.0), 0])
                        cube([3.0, 3.0, body_d - wb + eps], center = false);
                }
                // Pilot hole for M3 heat-set brass insert (Ø4.1 mm x 6.0 mm deep)
                translate([0, 0, (body_d - wb) - 6.0])
                    cylinder(h = 6.2 + eps, d = 4.1, $fn = 32);
            }
        }
    }
}

// Clip tiny corner boss anchor protrusion strictly inside the rounded outer envelope
module chain_driver_body_clean() {
    intersection() {
        chain_driver_body();
        translate([0, 0, -eps])
            linear_extrude(height = body_d + 2 * eps, convexity = 10)
                rounded_rect_2d(body_w, body_h, cr);
    }
}

chain_driver_body_clean();
