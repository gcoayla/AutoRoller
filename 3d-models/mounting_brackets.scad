// mounting_brackets.scad — Universal quick-release twin-dovetail mounting system.
//
// All brackets share the exact twin male dovetail geometry from autoroller_lib.scad:
//   - 0.30 mm exact perpendicular sliding flank clearance (0.42 mm X)
//   - 0.55 mm roof bridge clearance (2.95 mm rail in 3.50 mm slot)
//   - 2.2 mm bottom stop lip, 1.4 mm x 45° blind-entry lead-in chamfer
//   - Flush bottom margin (y_start = -37.6 mm -> stop lip flush w/ Y = -40.0 edge!)
//
// Every variant prints flat on build plate Z = 0 with ZERO supports!

use <autoroller_lib.scad>;

/* [Bracket Selection] */
// Which mounting part to render
variant = "vhb"; // [vhb:3M VHB adhesive plate (50x80mm), screw:Wall screw mount w/ true 90° M4 V-CSK slots, clamp:Tool-free C-clamp (6.0-28.5mm jaw), spacer_5mm:Solid-center 5mm depth alignment shim, clamp_pad:Snap-on protective M4 bolt tip cap]

/* [Quality] */
$fn = 64;

ov = ar_cut_ov();

// ---- 1. 3M VHB Adhesive Backplate (50 x 80 mm) ---------------------------
// Flush behind ALL enclosure bodies (smallest body is 56 mm wide -> zero overhang!)
module bracket_vhb() {
    w       = 50.0;
    h       = 80.0;
    plate_t = 4.0;
    cr      = 4.0;
    rail_l  = dt_rail_len();  // 39.5 mm
    y_start = -37.6;          // Stop lip at -39.8..-37.6 (flush w/ Y = -40.0 bottom edge!)

    union() {
        difference() {
            linear_extrude(height = plate_t, convexity = 6)
                rounded_rect_2d(w, h, cr);

            // Subtle alignment groove lines on top margins
            for (sx = [-1, 1])
                translate([sx * 21.0, 0, plate_t])
                    cube([0.8, h - 14.0, 0.8], center = true);
        }

        twin_dovetail_male_rails(y_start = y_start, rail_len = rail_l,
                                 z_base = plate_t, with_stop_lip = true, lip_w = 38.0);
    }
}

// ---- 2. Wall/Frame Screw Mount w/ True 90° V-CSK M4 Slots (68 x 80 mm) ---
// 9.4 mm wide x 2.8 mm deep 90° V-countersunk slots seat 90° flathead M4 CSK
// screws ONLY (ISO 10642 / DIN 965) flush below Z = plate_t and clear Ø10 mm bits!
module bracket_screw() {
    w       = 68.0;
    h       = 80.0;
    plate_t = 5.2;
    cr      = 4.0;
    rail_l  = dt_rail_len();
    y_start = -37.6;
    slot_x  = 25.5;           // Inner CSK edge 20.8 mm clears stop lip (±19.0) & rails (±16.63)
    slot_cc = 14.0;           // 14 mm vertical travel for fine chain tensioning

    union() {
        difference() {
            linear_extrude(height = plate_t, convexity = 6)
                rounded_rect_2d(w, h, cr);

            for (sx = [-1, 1]) {
                // M4 shank thru-slot (4.4 mm wide)
                translate([sx * slot_x, 0, -ov])
                    linear_extrude(height = plate_t + 2 * ov, convexity = 6)
                        slot_y_2d(slot_cc, 4.4);

                // True 90° V-countersunk taper: 4.4 mm @ Z = 2.4 -> 9.4 mm @ Z = 4.9 (2.5 mm tall)
                hull() {
                    for (sy = [-1, 1])
                        translate([sx * slot_x, sy * slot_cc / 2, plate_t - 2.8])
                            cylinder(h = 2.5, d1 = 4.4, d2 = 9.4, $fn = 36);
                }
                // Upper 0.3 mm vertical rim pocket (total CSK depth = 2.8 mm @ 9.4 mm wide)
                translate([sx * slot_x, 0, plate_t - 0.3])
                    linear_extrude(height = 0.3 + ov, convexity = 6)
                        slot_y_2d(slot_cc, 9.4);
            }
        }

        twin_dovetail_male_rails(y_start = y_start, rail_len = rail_l,
                                 z_base = plate_t, with_stop_lip = true, lip_w = 38.0);
    }
}

// ---- 3. Tool-Free C-Clamp Bracket (6.0 - 28.5 mm w/ M4 x 40 mm + clamp_pad) -
// Side-insertion captive M4 hex nut slot with 2.0 mm front retention wall +
// 0.30 mm snap-retention bump + 45° teardrop nut ceiling + 45° teardrop M4 bolt bore.
// Prints on its side on Z = 0 with 100% continuous bending fibers & ZERO overhangs!
module bracket_clamp() {
    clamp_h     = 44.0;   // 2.2 mm stop lip + 39.5 mm rails + 2.3 mm top
    spine_t     = 6.5;    // Outer spine (-X = -6.5 .. 0)
    jaw_len     = 30.0;   // Jaw reach along +X
    jaw_gap     = 35.0;   // Inner gap Y = 0 .. 35.0 (M4 x 40 mm + pad clamps 6.0-28.5 mm!)
    fixed_arm_t = 8.0;    // Top fixed jaw Y = 35 .. 43
    clamp_arm_t = 12.0;   // Bottom arm Y = -12 .. 0 (2.0 wall + 3.6 nut + 6.4 solid backing)
    bolt_x      = 16.0;   // M4 clamping bolt axis
    bolt_z      = 22.0;   // Centered along clamp Z height
    nut_af      = 7.45;   // DIN 934 M4 hex nut across flats (+0.45 clearance w/ 0.30 mm bump)
    nut_t       = 3.6;    // M4 hex nut thickness (+0.4 clearance)
    nut_r       = (nut_af / 2) / cos(30); // 4.301 mm across corners
    front_wall  = 2.0;    // Solid retention wall preventing nut from ever falling out!
    nut_y_top   = -front_wall;            // -2.0
    nut_y_bot   = -(front_wall + nut_t);  // -5.6
    nut_y_ctr   = (nut_y_top + nut_y_bot) / 2;

    union() {
        difference() {
            // Smooth 2 mm filleted C-profile (outer convex + inner concave corners) extruded along +Z
            linear_extrude(height = clamp_h, convexity = 10)
                offset(r = 2.0, $fn = 24)
                    offset(delta = -2.0)
                        offset(r = -2.0, $fn = 24)
                            offset(delta = 2.0)
                                polygon([
                                    [-spine_t, -clamp_arm_t],
                                    [jaw_len,  -clamp_arm_t],
                                    [jaw_len,   0.0],
                                    [0.0,       0.0],
                                    [0.0,       jaw_gap],
                                    [jaw_len,   jaw_gap],
                                    [jaw_len,   jaw_gap + fixed_arm_t],
                                    [-spine_t,  jaw_gap + fixed_arm_t]
                                ]);

            // M4 clamping bolt bore along Y with 45° teardrop roof pointing +Z
            translate([bolt_x, -clamp_arm_t - ov, bolt_z])
                rotate([-90, 0, 0])
                    rotate([0, 0, 180])
                        teardrop_cyl(clamp_arm_t + 2 * ov, 4.4, fn = 36);

            // Side-insertion captive M4 hex nut slot open from +X outer jaw face
            // (retains 2.0 mm solid front wall along Y = -2.0..0.0 and 6.4 mm solid
            // outer backing along Y = -12.0..-5.6, with 45° self-supporting teardrop roof!)
            slot_x_start = bolt_x - nut_r;
            slot_len_x   = (jaw_len + ov) - slot_x_start;
            translate([slot_x_start, 0, bolt_z])
                rotate([0, 90, 0])
                    linear_extrude(height = slot_len_x, convexity = 4)
                        polygon([
                            [ nut_af / 2,         nut_y_bot], // Z = bolt_z - nut_af/2 (flat bottom)
                            [ nut_af / 2,         nut_y_top],
                            [-nut_af / 2,         nut_y_top], // Z = bolt_z + nut_af/2 (45° roof starts)
                            [-(nut_af / 2 + nut_t / 2), nut_y_ctr], // Exact 45° apex in Y-Z plane!
                            [-nut_af / 2,         nut_y_bot]
                        ]);

            // Shallow 45° V-grip grooves on fixed jaw inner face (zero overhang)
            for (gx = [6, 11, 16, 21])
                translate([gx, jaw_gap - 0.1, clamp_h / 2])
                    rotate([0, 0, 45])
                        cube([1.2, 1.2, clamp_h + 2.0], center = true);
        }

        // 0.30 mm snap-retention bump on bottom floor of nut slot near +X open end (0° overhang!)
        translate([jaw_len - 3.2, nut_y_ctr, bolt_z - nut_af / 2])
            rotate([90, 0, 0])
                linear_extrude(height = nut_t + 0.4, center = true, convexity = 2)
                    polygon([
                        [-0.75, -0.30],
                        [ 0.75, -0.30],
                        [ 0.75,  0.00],
                        [ 0.00,  0.30],
                        [-0.75,  0.00]
                    ]);

        // Universal twin male dovetail rails running vertically along +Z on outer spine (-X)
        twin_dovetail_male_rails_z(y_center = jaw_gap / 2,
                                   z_start  = dt_stop_lip_h(),
                                   rail_len = dt_rail_len(),
                                   x_face   = -spine_t,
                                   with_stop_lip = true,
                                   lip_h_y  = 38.0);
    }
}

// ---- 4. Solid-Center 5 mm Wall Depth Alignment Spacer Shim (68 x 80 mm) --
// Matches mounting_bracket_screw M4 slots; solid center preserves 100% VHB area!
module wall_spacer_5mm() {
    w       = 68.0;
    h       = 80.0;
    t       = 5.0;
    cr      = 4.0;
    slot_x  = 25.5;
    slot_cc = 14.0;

    difference() {
        linear_extrude(height = t, convexity = 6)
            rounded_rect_2d(w, h, cr);

        for (sx = [-1, 1]) {
            translate([sx * slot_x, 0, -ov])
                linear_extrude(height = t + 2 * ov, convexity = 6)
                    slot_y_2d(slot_cc, 4.4);
        }
    }
}

// ---- 5. Snap-On Protective Clamp Pad for M4 Bolt Tip ---------------------
// Protects vinyl/aluminum/wood window frames from M4 clamping bolt mars.
// Prints flat on protective pad face (Z = 0) with zero supports!
module clamp_pad() {
    pad_d    = 12.0;
    pad_h    = 2.2;
    collar_d = 7.6;   // 1.825 mm wall thickness
    total_h  = 6.2;
    bore_d   = 3.95;  // Snug interference grip over M4 bolt threads

    difference() {
        rotate_extrude(angle = 360, convexity = 6, $fn = 48)
            polygon([
                [0,                0],
                [pad_d / 2 - 0.3,  0],
                [pad_d / 2,        0.3],
                [pad_d / 2,        pad_h],
                [collar_d / 2 + 0.4, pad_h],
                [collar_d / 2,     pad_h + 0.4],
                [collar_d / 2,     total_h - 0.3],
                [collar_d / 2 - 0.3, total_h],
                [0,                total_h]
            ]);

        // Press-fit socket for M4 bolt tip + lead-in chamfer
        translate([0, 0, pad_h])
            cylinder(h = (total_h - pad_h) + ov, d = bore_d, $fn = 36);
        translate([0, 0, total_h - 0.5])
            cylinder(h = 0.5 + ov, d1 = bore_d, d2 = bore_d + 1.0, $fn = 36);

        // 2x longitudinal flex slits running right down to Z = 2.2 mm pad floor
        slit_h = (total_h + ov) - pad_h;
        translate([0, 0, pad_h + slit_h / 2])
            cube([collar_d + 2.0, 0.8, slit_h], center = true);
    }
}

// ---- Dispatch ------------------------------------------------------------
if (variant == "vhb") {
    bracket_vhb();
} else if (variant == "screw") {
    bracket_screw();
} else if (variant == "clamp") {
    bracket_clamp();
} else if (variant == "spacer_5mm") {
    wall_spacer_5mm();
} else if (variant == "clamp_pad") {
    clamp_pad();
}
