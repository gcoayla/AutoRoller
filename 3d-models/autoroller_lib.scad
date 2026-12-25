// autoroller_lib.scad — Shared parametric constants, dimension calculators,
// and reusable mechanical modules for the AutoRoller 3D-printable suite.
//
// Imported via `use <autoroller_lib.scad>` so each top-level .scad file keeps
// a clean OpenSCAD Customizer panel.

// ---- Shared Tolerances & Dovetail Interface ------------------------------
function ar_eps()          = 0.05;
function ar_wall()         = 3.0;
function ar_wall_back()    = 5.4;  // Houses 3.2 mm recessed dovetail + 2.2 mm backing
function ar_partition_t()  = 2.8;
function ar_corner_r()     = 4.0;
function ar_bulkhead_t()   = 3.5;  // Motor faceplate thickness (M3x8 -> 4.5 mm NEMA 17)

// Universal twin dovetail quick-release rail dimensions (shared by ALL bodies & brackets)
function dt_spacing()      = 22.0; // Center-to-center distance between twin rails
function dt_mouth_w()      = 6.0;  // Narrow mouth width at Z=0 on body (female)
function dt_depth()        = 3.2;  // Female slot depth in body rear wall
function dt_inner_w()      = dt_mouth_w() + 2 * dt_depth(); // 12.4 mm (exact 45-deg self-supporting!)
function dt_slot_len()     = 42.0; // Female slot length from bottom edge of body
function dt_clear_xy()     = 0.30; // Sliding clearance per flank
function dt_clear_z()      = 0.25; // Top clearance inside slot roof
function dt_rail_h()       = dt_depth() - dt_clear_z(); // 2.95 mm male rail height
function dt_rail_len()     = 39.7; // Male rail length (leaves 2.0 mm stop lip + 0.3 mm top clearance)
function dt_stop_lip_h()   = 2.0;

// ---- Bead Wheel Dimension Calculator -------------------------------------
// Returns [pitch_d, outer_d, wheel_h, collar_h, collar_od]
function wheel_dims(bead_d = 4.5, pitch = 6.0, teeth = 12,
                    shaft_type = "d_flat", shaft_d = 5.0,
                    clearance = 0.25, flange_t = 2.2) =
    let (
        pitch_d   = pitch / sin(180 / teeth),
        outer_d   = pitch_d + bead_d * 0.72,
        wheel_h   = bead_d + clearance + 2 * flange_t,
        collar_h  = (shaft_type == "double_flat") ? 5.5 : 8.0,
        collar_od = (shaft_type == "double_flat") ? max(shaft_d + 10.5, 15.5)
                  : (shaft_type == "d_flat_6mm")  ? max(shaft_d + 11.5, 17.0)
                  :                                 max(shaft_d + 11.0, 16.5)
    )
    [pitch_d, outer_d, wheel_h, collar_h, collar_od];

// Convenience lookup by preset chain name for matching covers
function chain_wheel_od(chain_preset = "chain10", motor_type = "nema17") =
    let (
        bead_d = (chain_preset == "chain6")  ? 6.0
               : (chain_preset == "chain3")  ? 3.0
               :                               4.5,
        pitch  = (chain_preset == "chain6")  ? 9.0
               : (chain_preset == "chain3")  ? 4.0
               : (chain_preset == "eu61")    ? 6.1
               :                               6.0,
        teeth  = (motor_type == "28byj48")   ? 10
               : (chain_preset == "chain3")  ? 14
               :                               12,
        st     = (motor_type == "28byj48")   ? "double_flat"
               : (motor_type == "dc_jga25")  ? "d_flat_6mm"
               :                               "d_flat"
    )
    wheel_dims(bead_d, pitch, teeth, st);

function chain_bead_d(chain_preset = "chain10") =
    (chain_preset == "chain6") ? 6.0 :
    (chain_preset == "chain3") ? 3.0 : 4.5;

// ---- Unified Enclosure Dimension Calculator ------------------------------
// Coordinates:
//   X centered at 0
//   Y centered at 0 (motor bay in +Y, electronics bay in -Y)
//   Z = 0 at body rear face (build plate), Z = body_depth at mating rim
//
// Returns:
//  [0]  body_w
//  [1]  body_h
//  [2]  body_depth
//  [3]  elec_bay_h
//  [4]  motor_bay_h
//  [5]  part_y         (bottom Y of internal partition)
//  [6]  motor_cy       (Y center of motor cylinder / mounting axis)
//  [7]  shaft_y        (Y center of output shaft / bead wheel)
//  [8]  boss_x         (abs X of 4x corner M3 heat-set bosses)
//  [9]  boss_y_top     (Y of top corner bosses)
//  [10] boss_y_bot     (Y of bottom corner bosses)
function enclosure_dims(motor_type = "nema17", mcu_type = "esp32_devkit", motor_len = 0) =
    let (
        wall    = ar_wall(),
        wb      = ar_wall_back(),
        pt      = ar_partition_t(),

        // Motor default length
        m_len   = (motor_len > 0) ? motor_len
                : (motor_type == "nema17")   ? 35.0
                : (motor_type == "28byj48")  ? 24.0
                :                              54.0,

        // Width depends on motor + MCU side-by-side footprint
        body_w  = (motor_type == "nema17"   && mcu_type == "esp32_devkit") ? 62.0
                : (motor_type == "nema17"   && mcu_type == "esp32_c3")     ? 54.0
                : (motor_type == "nema17"   && mcu_type == "uln2003")      ? 54.0
                : (motor_type == "28byj48"  && mcu_type == "esp32_devkit") ? 78.0
                : (motor_type == "28byj48"  && mcu_type == "esp32_c3")     ? 50.0
                : (motor_type == "28byj48"  && mcu_type == "uln2003")      ? 50.0
                : (motor_type == "dc_jga25" && mcu_type == "esp32_devkit") ? 62.0
                : (motor_type == "dc_jga25" && mcu_type == "esp32_c3")     ? 54.0
                :                                                            62.0,

        // Electronics bay internal height
        elec_h  = (motor_type == "28byj48"  && mcu_type == "esp32_c3")     ? 62.0
                : (motor_type == "28byj48"  && mcu_type == "esp32_devkit") ? 59.0
                : (mcu_type == "esp32_devkit")                             ? 60.0
                : (mcu_type == "esp32_c3")                                 ? 48.0
                :                                                            42.0,

        // Motor bay internal height
        motor_h = (motor_type == "nema17")  ? 43.2
                : (motor_type == "28byj48") ? 42.0
                :                             34.0,

        body_h  = wall + elec_h + pt + motor_h + wall,
        body_d  = wb + m_len,
        part_y  = -body_h / 2 + wall + elec_h,

        // Motor center Y (28BYJ-48 has 8 mm shaft offset toward +Y opposite wire box)
        motor_cy = (motor_type == "28byj48") ? (part_y + pt + 17.5)
                 :                             (part_y + pt + motor_h / 2),
        shaft_y  = (motor_type == "28byj48") ? (motor_cy + 8.0)
                 :                             motor_cy,

        boss_x     = body_w / 2 - 4.5,
        boss_y_top = body_h / 2 - 4.5,
        boss_y_bot = -body_h / 2 + 4.5
    )
    [body_w, body_h, body_d, elec_h, motor_h, part_y, motor_cy, shaft_y, boss_x, boss_y_top, boss_y_bot];

// ---- 2D Helpers ----------------------------------------------------------
module rounded_rect_2d(w, h, r) {
    cr = min(r, min(w, h) / 2 - 0.01);
    offset(r = cr)
        square([w - 2 * cr, h - 2 * cr], center = true);
}

// Stadium / slot shape along Y axis (center-to-center travel = len_cc, width = d)
module slot_y_2d(len_cc, d) {
    hull() {
        translate([0, -len_cc / 2]) circle(d = d);
        translate([0,  len_cc / 2]) circle(d = d);
    }
}

// ---- Universal Twin Dovetail Geometry ------------------------------------
// Female twin dovetail slots cut into the Z=0 rear face of chain_driver_body.
// Opens at y_bottom (passes straight out Y < y_bottom); closed stop at y_bottom + slot_len.
module twin_dovetail_female_cut(y_bottom, slot_len = 42.0, eps = 0.05) {
    sp      = dt_spacing();
    w_m     = dt_mouth_w();
    w_i     = dt_inner_w();
    d       = dt_depth();

    for (sx = [-1, 1]) {
        translate([sx * sp / 2, y_bottom - eps, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = slot_len + eps, convexity = 6)
                    polygon([
                        [-w_m / 2,  eps],
                        [ w_m / 2,  eps],
                        [ w_i / 2, -d],
                        [-w_i / 2, -d]
                    ]);
    }
}

// Male twin dovetail rails lying along Y axis, protruding upward in +Z from z_base.
// Includes 45-deg entry lead-in at +Y end and optional stop lip at -Y end.
// Built vertically support-free when plate lies flat on Z=0.
module twin_dovetail_male_rails(y_start, rail_len = 39.7, z_base = 4.0,
                                with_stop_lip = true, lip_w = 38.0, eps = 0.05) {
    sp      = dt_spacing();
    cxy     = dt_clear_xy();
    rh      = dt_rail_h();
    w_m     = dt_mouth_w() - 2 * cxy;       // 5.4 mm at z_base
    w_i     = w_m + 2 * rh;                  // 11.3 mm at z_base + rh (parallel 45-deg flanks)
    lip_h   = dt_stop_lip_h();
    chamfer = 1.4;

    for (sx = [-1, 1]) {
        translate([sx * sp / 2, y_start, z_base]) {
            difference() {
                translate([0, -eps, -eps])
                    rotate([-90, 0, 0])
                        linear_extrude(height = rail_len + eps, convexity = 6)
                            polygon([
                                [-w_m / 2,  eps],
                                [ w_m / 2,  eps],
                                [ w_i / 2, -(rh + eps)],
                                [-w_i / 2, -(rh + eps)]
                            ]);
                // 45-deg entry chamfer at top (+Y) face for easy blind insertion
                translate([0, rail_len - chamfer, rh + eps])
                    rotate([0, 90, 0])
                        linear_extrude(height = w_i + 2, center = true)
                            polygon([
                                [-0.5, 0],
                                [chamfer + 0.5, chamfer + 0.5],
                                [-0.5, chamfer + 0.5]
                            ]);
            }
        }
    }

    if (with_stop_lip) {
        // Solid lower stop lip flush with z_base (no overhang when printed flat)
        translate([-lip_w / 2, y_start - lip_h, z_base - eps])
            cube([lip_w, lip_h + 0.2, rh + eps]);
    }
}

// Alternate orientation male twin dovetail rails running along +Z (used on C-clamp
// bracket so C-profile AND dovetail flanks both print 100% support-free on Z=0!).
// Rails protrude toward -X from x_face.
module twin_dovetail_male_rails_z(y_center, z_start, rail_len = 39.7, x_face = 0.0,
                                  with_stop_lip = true, lip_h_y = 38.0, eps = 0.05) {
    sp      = dt_spacing();
    cxy     = dt_clear_xy();
    rh      = dt_rail_h();
    w_m     = dt_mouth_w() - 2 * cxy;       // 5.4 mm
    w_i     = w_m + 2 * rh;                  // 11.3 mm
    lip_z   = dt_stop_lip_h();
    chamfer = 1.4;

    for (sy = [-1, 1]) {
        translate([x_face, y_center + sy * sp / 2, z_start]) {
            difference() {
                translate([eps, 0, -eps])
                    linear_extrude(height = rail_len + eps, convexity = 6)
                        polygon([
                            [0,         -w_m / 2],
                            [0,          w_m / 2],
                            [-(rh + eps), w_i / 2],
                            [-(rh + eps),-w_i / 2]
                        ]);
                // 45-deg entry lead-in at Z = rail_len
                translate([-(rh + eps), 0, rail_len - chamfer])
                    rotate([90, 0, 0])
                        linear_extrude(height = w_i + 2, center = true)
                            polygon([
                                [0, 0],
                                [chamfer + 0.5, chamfer + 0.5],
                                [-0.5, chamfer + 0.5]
                            ]);
            }
        }
    }

    if (with_stop_lip) {
        // Bottom stop lip resting directly on build plate (z_start - lip_z = 0)
        translate([x_face - rh, y_center - lip_h_y / 2, max(0, z_start - lip_z)])
            cube([rh + eps, lip_h_y, lip_z + 0.2]);
    }
}

// ---- Reusable Shaft Bore Profile -----------------------------------------
// Returns 2D cross-section of shaft bore with clearance.
module shaft_bore_2d(shaft_type = "d_flat", shaft_d = 5.0, flat_d = 4.5, clearance = 0.25) {
    d_eff = shaft_d + clearance;
    r_eff = d_eff / 2;
    if (shaft_type == "d_flat" || shaft_type == "d_flat_6mm") {
        // Flat is positioned on +X side so radial set screw presses directly against flat
        f_dist = (flat_d - shaft_d / 2) + clearance / 2;
        intersection() {
            circle(d = d_eff);
            translate([-r_eff - 1, -r_eff - 1])
                square([r_eff + 1 + f_dist, d_eff + 2]);
        }
    } else if (shaft_type == "double_flat") {
        // Symmetric flats on +X and -X sides (28BYJ-48: 5.0 mm OD, 3.0 mm across flats)
        half_f = flat_d / 2 + clearance / 2;
        intersection() {
            circle(d = d_eff);
            square([2 * half_f, d_eff + 2], center = true);
        }
    } else {
        circle(d = d_eff);
    }
}

// ---- Debossed Label Helper (never pierces through!) ----------------------
module deboss_text(label, size = 3.5, depth = 0.6, z_top = 4.2, font = "Liberation Sans:style=Bold") {
    translate([0, 0, z_top - depth])
        linear_extrude(height = depth + 0.1, convexity = 4)
            text(label, size = size, font = font, halign = "center", valign = "center");
}
