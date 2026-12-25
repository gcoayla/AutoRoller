// autoroller_lib.scad — Shared parametric constants, dimension calculators,
// and reusable mechanical modules for the AutoRoller 3D-printable suite.
//
// Imported via `use <autoroller_lib.scad>` so each top-level .scad file keeps
// a clean OpenSCAD Customizer panel.

// ---- Shared Tolerances & Wall Thicknesses --------------------------------
function ar_eps()          = 0.05;
function ar_cut_ov()       = 0.8;  // Generous >= 0.5 mm boolean overhang for clean manifolds
function ar_wall()         = 3.0;
function ar_wall_back()    = 5.6;  // Houses 3.5 mm recessed dovetail + 2.1 mm solid backing
function ar_partition_t()  = 2.8;
function ar_corner_r()     = 4.0;
function ar_bulkhead_t()   = 3.6;  // Flat front cover / motor mounting bulkhead thickness

// ---- Universal Twin Dovetail Quick-Release Interface ---------------------
// Shared by ALL chain_driver_body enclosures and ALL mounting_brackets.
// 45-degree self-supporting flanks:
//   Female mouth at Z=0.5 (above 0.5 mm elephant-foot relief): w_m = 6.2 mm
//   Female inner at Z=3.5: w_i = 6.2 + 2*3.5 = 13.2 mm
//   Male base at z_base:   w_m = 6.2 - 2*0.42 = 5.36 mm
//   Male top at z_base+2.95: w_i = 5.36 + 2*2.95 = 11.26 mm
// Exact perpendicular flank clearance = 0.42 * cos(45°) = 0.297 mm (~0.30 mm)
// Exact roof bridge clearance         = 3.50 - 2.95     = 0.55 mm
function dt_spacing()      = 22.0; // Center-to-center distance between twin rails
function dt_mouth_w()      = 6.2;  // Narrow mouth width of female 45-deg flank
function dt_depth()        = 3.5;  // Female slot depth in body rear wall
function dt_inner_w()      = dt_mouth_w() + 2 * dt_depth(); // 13.2 mm
function dt_slot_len()     = 42.0; // Female slot length from bottom edge of body
function dt_clear_xy()     = 0.42; // Horizontal X clearance per flank (0.30 mm perpendicular!)
function dt_rail_h()       = 2.95; // Male rail height (0.55 mm roof clearance for PETG bridges)
function dt_clear_z()      = dt_depth() - dt_rail_h(); // 0.55 mm
function dt_rail_len()     = 39.5; // Male rail length (2.2 + 39.5 = 41.7 <= 42.0 slot)
function dt_stop_lip_h()   = 2.2;  // Solid lower stop lip height/length
function dt_ef_chamfer()   = 0.5;  // Elephant-foot relief along Z=0 female mouth edges

// ---- Standardized M3 Shroud Mounting Span --------------------------------
// Clears NEMA 17 (±15.5, ±15.5), 28BYJ-48 (±17.5, -8), JGA25 (±8.5, 0),
// rear hex nut recesses inside smallest body walls, and shroud OD.
function shroud_mount_x(chain_preset = "chain10") =
    (chain_preset == "chain6") ? 27.5 : 24.8;

// ---- Bead Wheel Dimension Calculator -------------------------------------
// Returns:
//  [0] pitch_d
//  [1] outer_d
//  [2] wheel_h     (bead_d + bead_clr + 2 * flange_t)
//  [3] collar_h    (axial hub collar height excluding top standoff boss)
//  [4] collar_od   (sized for >= 2.0 mm solid radial corner wall outside M3 hex nut)
//  [5] standoff_h  (0.8 mm axial standoff boss on collar top face for flipped install)
//  [6] total_h     (wheel_h + collar_h + standoff_h)
//  [7] nut_z_ctr   (Z center of captive M3 DIN 934 hex nut trap & set screw bore)
function wheel_dims(bead_d = 4.5, pitch = 6.0, teeth = 12,
                    shaft_type = "d_flat", shaft_d = 5.0,
                    bead_clr = 0.25, shaft_clr = 0.35,
                    flange_t = 2.2, nut_af = 5.7) =
    let (
        pitch_d    = pitch / sin(180 / teeth),
        outer_d    = pitch_d + bead_d * 0.72,
        wheel_h    = bead_d + bead_clr + 2 * flange_t,
        collar_h   = (shaft_type == "double_flat") ? 5.8 : 7.0,
        collar_od  = (shaft_type == "double_flat") ? 18.2
                   : (shaft_type == "d_flat_6mm")  ? 19.8
                   :                                 19.4,
        standoff_h = 0.8,
        total_h    = wheel_h + collar_h + standoff_h,
        // Keep nut trap inside collar with set screw only ~3.7-4.0 mm from standoff face
        nut_z_bot  = (shaft_type == "double_flat") ? (wheel_h + 0.05)
                   :                                 (wheel_h + 1.00),
        nut_z_ctr  = nut_z_bot + nut_af / 2
    )
    [pitch_d, outer_d, wheel_h, collar_h, collar_od, standoff_h, total_h, nut_z_ctr];

// Convenience lookup by preset chain name for matching covers & shrouds
function chain_bead_d(chain_preset = "chain10") =
    (chain_preset == "chain6") ? 6.0 :
    (chain_preset == "chain3") ? 3.0 : 4.5;

function chain_pitch(chain_preset = "chain10") =
    (chain_preset == "chain6") ? 9.0 :
    (chain_preset == "chain3") ? 4.0 :
    (chain_preset == "eu61")   ? 6.1 : 6.0;

function chain_teeth(chain_preset = "chain10", motor_type = "nema17") =
    (chain_preset == "chain3") ? 20 : 12;

function chain_wheel_od(chain_preset = "chain10", motor_type = "nema17") =
    let (
        bead_d  = chain_bead_d(chain_preset),
        pitch   = chain_pitch(chain_preset),
        teeth   = chain_teeth(chain_preset, motor_type),
        st      = (motor_type == "28byj48")  ? "double_flat"
                : (motor_type == "dc_jga25") ? "d_flat_6mm"
                :                              "d_flat",
        shaft_d = (motor_type == "dc_jga25") ? 6.0 : 5.0
    )
    wheel_dims(bead_d, pitch, teeth, st, shaft_d);

// Shroud ID computed from bead outer diameter (>= 1.1 mm radial bead clearance)
function chain_shroud_id(chain_preset = "chain10", motor_type = "nema17") =
    let (
        // For eu61 shroud compatibility, base shroud_chain10 on standard 6.0 mm pitch
        // (pitch_d = 23.18 mm -> ID = 29.88 mm, giving 0.91 mm radial clearance on eu61 too)
        preset_eff = (chain_preset == "eu61") ? "chain10" : chain_preset,
        wdims      = chain_wheel_od(preset_eff, motor_type),
        pitch_d    = wdims[0],
        bead_d     = chain_bead_d(preset_eff)
    )
    pitch_d + bead_d + 2.2;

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

        // Motor bay internal Z depth (body_d = wb + m_len)
        m_len   = (motor_len > 0) ? motor_len
                : (motor_type == "nema17")   ? 46.0
                : (motor_type == "28byj48" && mcu_type == "esp32_devkit") ? 42.0
                : (motor_type == "28byj48")  ? 42.0
                :                              66.0,

        // Width depends on motor + MCU + wiring/boss clearance
        body_w  = (motor_type == "nema17"   && mcu_type == "esp32_devkit") ? 68.0
                : (motor_type == "nema17"   && mcu_type == "esp32_s3")     ? 68.0
                : (motor_type == "nema17"   && mcu_type == "esp32_c3")     ? 66.0
                : (motor_type == "nema17"   && mcu_type == "uln2003")      ? 62.0
                : (motor_type == "28byj48"  && mcu_type == "esp32_devkit") ? 82.0
                : (motor_type == "28byj48"  && mcu_type == "esp32_c3")     ? 62.0
                : (motor_type == "28byj48"  && mcu_type == "uln2003")      ? 56.0
                : (motor_type == "dc_jga25" && mcu_type == "esp32_devkit") ? 70.0
                : (motor_type == "dc_jga25" && mcu_type == "esp32_s3")     ? 70.0
                : (motor_type == "dc_jga25" && mcu_type == "esp32_c3")     ? 62.0
                :                                                            68.0,

        // Electronics bay internal height (leaves 18 mm clear bottom wiring apron)
        elec_h  = (motor_type == "28byj48"  && mcu_type == "esp32_c3")     ? 76.0
                : (motor_type == "28byj48"  && mcu_type == "esp32_devkit") ? 76.0
                : (mcu_type == "esp32_s3")                                 ? 82.0
                : (mcu_type == "esp32_devkit")                             ? 74.0
                : (mcu_type == "esp32_c3")                                 ? 62.0
                :                                                            52.0,

        // Motor bay internal height
        motor_h = (motor_type == "nema17")  ? 46.0
                : (motor_type == "28byj48") ? 46.0
                :                             36.0,

        body_h  = wall + elec_h + pt + motor_h + wall,
        body_d  = wb + m_len,
        part_y  = -body_h / 2 + wall + elec_h,

        // Motor center Y (28BYJ-48 has 8 mm shaft offset toward +Y opposite blue wire box)
        motor_cy = (motor_type == "28byj48") ? (part_y + pt + 22.0)
                 :                             (part_y + pt + motor_h / 2),
        shaft_y  = (motor_type == "28byj48") ? (motor_cy + 8.0)
                 :                             motor_cy,

        // Corner M3 heat-set insert bosses (OD 8.4 mm -> 360° >= 2.15 mm radial wall)
        boss_x     = body_w / 2 - 5.4,
        boss_y_top = body_h / 2 - 5.4,
        boss_y_bot = -(body_h / 2 - 5.4)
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

// Self-supporting 45-degree teardrop 2D profile (apex pointing +Y).
// If max_top_y > 0, truncates the peak cleanly to preserve thin rim walls.
module teardrop_2d(d, max_top_y = 0, fn = 36) {
    r = d / 2;
    c = r * sqrt(2) / 2; // 45-deg tangent point
    if (max_top_y > c && max_top_y < r * sqrt(2)) {
        dx = c - (max_top_y - c);
        hull() {
            circle(r = r, $fn = fn);
            polygon([
                [-c,   c],
                [ c,   c],
                [ dx,  max_top_y],
                [-dx,  max_top_y]
            ]);
        }
    } else {
        hull() {
            circle(r = r, $fn = fn);
            polygon([
                [-c, c],
                [ c, c],
                [ 0, r * sqrt(2)]
            ]);
        }
    }
}

// 3D teardrop cylinder centered on Z axis extruded from z=0..h, roof pointing +Y
module teardrop_cyl(h, d, max_top_y = 0, fn = 36) {
    linear_extrude(height = h, convexity = 4)
        teardrop_2d(d, max_top_y, fn);
}

// ---- Universal Twin Dovetail Geometry ------------------------------------
// Female twin dovetail slots cut into the Z=0 rear face of chain_driver_body.
// Includes 0.5 mm elephant-foot relief along Z=0 mouth edges (eliminates knife-edge
// squeeze without widening the 45° mating flank for Z in [0.5, 3.5]).
module twin_dovetail_female_cut(y_bottom, slot_len = 42.0, ov = 0.8) {
    sp  = dt_spacing();
    w_m = dt_mouth_w();
    w_i = dt_inner_w();
    d   = dt_depth();
    ef  = dt_ef_chamfer(); // 0.5 mm mouth relief at Z=0

    for (sx = [-1, 1]) {
        // rotate([-90,0,0]) maps polygon (px, py) -> (X=px, Y=extrude, Z=-py)
        translate([sx * sp / 2, y_bottom - ov, 0])
            rotate([-90, 0, 0])
                linear_extrude(height = slot_len + ov, convexity = 6)
                    polygon([
                        [-(w_m / 2 + ef),  ov],   // Z = -ov (clean bottom cut)
                        [ (w_m / 2 + ef),  ov],
                        [ (w_m / 2 + ef), -ef],   // Z = 0.5 meets 45° flank x = w_m/2 + z
                        [  w_i / 2,       -d],    // Z = 3.5 (exact 45° flank)
                        [ -w_i / 2,       -d],
                        [-(w_m / 2 + ef), -ef]
                    ]);
    }
}

// Male twin dovetail rails lying along Y axis, protruding upward in +Z from z_base.
// NO -eps shift on the rail base polygon: vertical embed strictly below z_base
// keeps exact width w_m = 5.36 mm right at Z = z_base for true 0.30 mm perpendicular
// flank clearance!
module twin_dovetail_male_rails(y_start, rail_len = 39.5, z_base = 4.0,
                                with_stop_lip = true, lip_w = 38.0) {
    sp      = dt_spacing();
    cxy     = dt_clear_xy();
    rh      = dt_rail_h();
    w_m     = dt_mouth_w() - 2 * cxy; // 5.36 mm EXACT at z_base
    w_i     = w_m + 2 * rh;           // 11.26 mm EXACT at z_base + rh (45° flanks)
    lip_h   = dt_stop_lip_h();
    embed   = 0.4;                    // Extends strictly BELOW z_base inside plate
    chamfer = 1.4;

    for (sx = [-1, 1]) {
        translate([sx * sp / 2, y_start, z_base]) {
            difference() {
                rotate([-90, 0, 0])
                    linear_extrude(height = rail_len, convexity = 6)
                        polygon([
                            [-w_m / 2,  embed], // Z = -0.4 (inside plate, no widening!)
                            [ w_m / 2,  embed],
                            [ w_m / 2,  0],     // Z = 0.0 (EXACT w_m = 5.36 mm)
                            [ w_i / 2, -rh],    // Z = +2.95 (exact 45° flank)
                            [-w_i / 2, -rh],
                            [-w_m / 2,  0]
                        ]);
                // 45-deg entry lead-in chamfer at +Y blind-insertion face
                translate([0, rail_len - chamfer, rh + 0.05])
                    rotate([0, 90, 0])
                        linear_extrude(height = w_i + 2.0, center = true)
                            polygon([
                                [-0.6, 0],
                                [chamfer + 0.6, chamfer + 0.6],
                                [-0.6, chamfer + 0.6]
                            ]);
            }
        }
    }

    if (with_stop_lip) {
        // Solid lower stop lip flush with z_base (overlaps rails 0.2 mm, embeds 0.4 mm)
        translate([-lip_w / 2, y_start - lip_h, z_base - embed])
            cube([lip_w, lip_h + 0.2, rh + embed]);
    }
}

// Alternate orientation male twin dovetail rails running along +Z (used on C-clamp
// bracket so C-profile AND dovetail flanks both print 100% support-free on Z=0!).
// Rails protrude toward -X from x_face with vertical embed strictly inside +X.
module twin_dovetail_male_rails_z(y_center, z_start, rail_len = 39.5, x_face = 0.0,
                                  with_stop_lip = true, lip_h_y = 38.0) {
    sp      = dt_spacing();
    cxy     = dt_clear_xy();
    rh      = dt_rail_h();
    w_m     = dt_mouth_w() - 2 * cxy; // 5.36 mm EXACT at x_face
    w_i     = w_m + 2 * rh;           // 11.26 mm EXACT at x_face - rh
    lip_z   = dt_stop_lip_h();
    embed   = 0.4;                    // Extends strictly into +X spine
    chamfer = 1.4;

    for (sy = [-1, 1]) {
        translate([x_face, y_center + sy * sp / 2, z_start]) {
            difference() {
                linear_extrude(height = rail_len, convexity = 6)
                    polygon([
                        [ embed, -w_m / 2],
                        [ embed,  w_m / 2],
                        [ 0,      w_m / 2],   // X = x_face (EXACT w_m = 5.36 mm)
                        [-rh,     w_i / 2],   // X = x_face - 2.95 (exact 45° flank)
                        [-rh,    -w_i / 2],
                        [ 0,     -w_m / 2]
                    ]);
                // 45-deg entry lead-in chamfer at Z = rail_len
                translate([-(rh + 0.05), 0, rail_len - chamfer])
                    rotate([90, 0, 0])
                        linear_extrude(height = w_i + 2.0, center = true)
                            polygon([
                                [0, 0],
                                [chamfer + 0.6, chamfer + 0.6],
                                [-0.6, chamfer + 0.6]
                            ]);
            }
        }
    }

    if (with_stop_lip) {
        // Bottom stop lip resting directly on build plate (z_start - lip_z = 0)
        translate([x_face - rh, y_center - lip_h_y / 2, max(0, z_start - lip_z)])
            cube([rh + embed, lip_h_y, lip_z + 0.2]);
    }
}

// ---- Reusable Shaft Bore Profile -----------------------------------------
// Returns 2D cross-section of shaft bore with clearance (default shaft_clr = 0.35 mm).
module shaft_bore_2d(shaft_type = "d_flat", shaft_d = 5.0, flat_d = 4.5, clearance = 0.35) {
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
module deboss_text(label, size = 4.2, depth = 0.6, z_top = 4.2, font = "Liberation Sans:style=Bold") {
    translate([0, 0, z_top - depth])
        linear_extrude(height = depth + 0.5, convexity = 4)
            text(label, size = size, font = font, halign = "center", valign = "center");
}
