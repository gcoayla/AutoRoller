// mounting_brackets.scad — Universal quick-release twin-dovetail mounting system.
//
// All brackets share the exact twin male dovetail geometry from autoroller_lib.scad
// and mate with EVERY chain_driver_body variant (0.30 mm sliding flank clearance,
// 0.25 mm roof clearance, bottom stop lip, 45-deg blind-entry lead-in chamfer).
//
// Every variant prints flat on build plate Z = 0 with ZERO supports!

use <autoroller_lib.scad>;

/* [Bracket Selection] */
// Which mounting part to render
variant = "vhb"; // [vhb:3M VHB adhesive plate (56x80mm), screw:Wall screw mount w/ 14mm M4 slots, clamp:Tool-free C-clamp (12-28mm jaw), spacer_5mm:5mm depth alignment shim]

/* [Quality] */
$fn = 64;

eps = ar_eps();

// ---- 1. 3M VHB Adhesive Backplate (56 x 80 mm) ---------------------------
module bracket_vhb() {
    w       = 56.0;
    h       = 80.0;
    plate_t = 4.0;
    cr      = 4.0;
    rail_l  = dt_rail_len();      // 39.7 mm
    y_start = -18.0;              // Stop lip at -20..-18, rails at -18..+21.7

    union() {
        // Flat backplate for 3M VHB tape (chamfered top perimeter for sleek look)
        difference() {
            linear_extrude(height = plate_t, convexity = 6)
                rounded_rect_2d(w, h, cr);

            // Subtle alignment groove lines on front margins for centering tape
            for (sx = [-1, 1])
                translate([sx * 23.0, 0, plate_t])
                    cube([0.8, h - 14, 0.8], center = true);
        }

        // Universal twin male dovetail rails + bottom stop lip
        twin_dovetail_male_rails(y_start = y_start, rail_len = rail_l,
                                 z_base = plate_t, with_stop_lip = true, lip_w = 38.0);
    }
}

// ---- 2. Wall/Frame Screw Mount w/ 2x 14 mm M4 Adjustment Slots -----------
module bracket_screw() {
    w       = 64.0;
    h       = 80.0;
    plate_t = 4.4;
    cr      = 4.0;
    rail_l  = dt_rail_len();
    y_start = -18.0;
    slot_x  = 24.0;               // Clears twin rails (±16.65 mm) with >3 mm margin
    slot_cc = 14.0;               // 14 mm vertical travel for fine chain tensioning

    union() {
        difference() {
            linear_extrude(height = plate_t, convexity = 6)
                rounded_rect_2d(w, h, cr);

            // 2x vertical 14 mm M4 thru-slots with flush countersink pocket
            for (sx = [-1, 1]) {
                // M4 shank slot (4.4 mm wide)
                translate([sx * slot_x, 0, -eps])
                    linear_extrude(height = plate_t + 2 * eps, convexity = 6)
                        slot_y_2d(slot_cc, 4.4);

                // Flush countersunk slot (8.6 mm wide x 2.2 mm deep on front face)
                // Keeps M4 flathead screw heads completely below body backplate (Z=0)!
                translate([sx * slot_x, 0, plate_t - 2.2])
                    linear_extrude(height = 2.2 + eps, convexity = 6)
                        slot_y_2d(slot_cc, 8.6);
            }
        }

        // Universal twin male dovetail rails + bottom stop lip
        twin_dovetail_male_rails(y_start = y_start, rail_len = rail_l,
                                 z_base = plate_t, with_stop_lip = true, lip_w = 38.0);
    }
}

// ---- 3. Tool-Free C-Clamp Bracket (12-28 mm Jaw Opening) -----------------
// Oriented on its side so BOTH the C-profile bending fibers AND the twin
// 45-deg dovetail flanks print continuously & 100% support-free on Z = 0!
// Vertical on window jamb = +Z axis. Jaw clamps horizontally across frame thickness.
module bracket_clamp() {
    clamp_h     = 44.0;   // Total Z height (2 mm stop lip + 39.7 mm rails + 2.3 mm top)
    spine_t     = 6.5;    // Outer spine thickness (-X = -6.5 .. 0)
    jaw_len     = 28.0;   // Jaw reach along +X
    jaw_gap     = 29.0;   // Inner gap Y = 0 .. 29.0 (clamps 12-28 mm w/ M4x25 screw)
    fixed_arm_t = 8.0;    // Top fixed jaw Y = 29 .. 37
    clamp_arm_t = 11.0;   // Bottom threaded clamping arm Y = -11 .. 0
    bolt_x      = 15.0;   // M4 clamping screw axis
    bolt_z      = 22.0;   // Centered vertically along clamp height
    nut_af      = 7.25;   // M4 DIN 934 hex nut across flats (+0.25 clearance)
    nut_t       = 3.6;    // M4 hex nut thickness (+0.4 clearance)

    // C-clamp cross-section in X-Y plane, extruded along Z = 0..clamp_h
    union() {
        difference() {
            linear_extrude(height = clamp_h, convexity = 10)
                polygon([
                    [-spine_t, -clamp_arm_t],
                    [jaw_len,  -clamp_arm_t],
                    [jaw_len,   -1.0],
                    [jaw_len - 1.0, 0.0],
                    [1.2,       0.0],
                    [0.0,       1.2],
                    [0.0,       jaw_gap - 1.2],
                    [1.2,       jaw_gap],
                    [jaw_len - 1.0, jaw_gap],
                    [jaw_len,   jaw_gap + 1.0],
                    [jaw_len,   jaw_gap + fixed_arm_t - 1.5],
                    [jaw_len - 1.5, jaw_gap + fixed_arm_t],
                    [-spine_t,  jaw_gap + fixed_arm_t]
                ]);

            // M4 clamping bolt bore along Y through clamping arm
            translate([bolt_x, -clamp_arm_t - eps, bolt_z])
                rotate([-90, 0, 0])
                    cylinder(h = clamp_arm_t + 2 * eps, d = 4.4, $fn = 40);

            // Captive M4 hex nut trap recessed on the INNER (+Y = 0) jaw face!
            // Tightening bolt drives nut in -Y straight into 7.4 mm solid PETG backing.
            translate([bolt_x, -nut_t / 2 + eps, bolt_z])
                rotate([-90, 0, 0])
                    rotate([0, 0, 30])
                        cylinder(h = nut_t + eps, r = (nut_af / 2) / cos(30),
                                 center = true, $fn = 6);

            // Shallow grip grooves on fixed jaw inner face to prevent slipping on vinyl/wood
            for (gx = [6, 11, 16, 21])
                translate([gx, jaw_gap - 0.1, clamp_h / 2])
                    rotate([0, 0, 45])
                        cube([1.2, 1.2, clamp_h + 1], center = true);
        }

        // Reinforcing outer boss around M4 bolt head seat on bottom face
        // Uses 45-deg lower ramp in -Z so it prints completely support-free!
        difference() {
            hull() {
                translate([bolt_x, -clamp_arm_t - 2.2, bolt_z])
                    rotate([-90, 0, 0])
                        cylinder(h = 2.4, d = 12.0, $fn = 40);
                translate([bolt_x, -clamp_arm_t - 0.1, bolt_z - 2.2])
                    rotate([-90, 0, 0])
                        cylinder(h = 0.2, d = 12.0, $fn = 40);
            }
            translate([bolt_x, -clamp_arm_t - 2.5, bolt_z])
                rotate([-90, 0, 0])
                    cylinder(h = 3.2, d = 4.4, $fn = 40);
        }

        // Universal twin male dovetail rails running vertically along +Z on outer spine (-X)
        // Bottom stop lip rests directly on Z = 0 build plate!
        twin_dovetail_male_rails_z(y_center = jaw_gap / 2,
                                   z_start  = dt_stop_lip_h(),
                                   rail_len = dt_rail_len(),
                                   x_face   = -spine_t,
                                   with_stop_lip = true,
                                   lip_h_y  = 38.0);
    }
}

// ---- 4. 5 mm Wall Depth Alignment Spacer Shim ----------------------------
// Sits behind mounting_bracket_vhb or mounting_bracket_screw to offset wheel
// plane outward by 5.0 mm to align cleanly with the hanging roller blind chain.
module wall_spacer_5mm() {
    w       = 64.0;
    h       = 80.0;
    t       = 5.0;
    cr      = 4.0;
    slot_x  = 24.0;
    slot_cc = 14.0;

    difference() {
        linear_extrude(height = t, convexity = 6)
            rounded_rect_2d(w, h, cr);

        // Matching 2x vertical 14 mm M4 thru-slots for screw-mount compatibility
        for (sx = [-1, 1]) {
            translate([sx * slot_x, 0, -eps])
                linear_extrude(height = t + 2 * eps, convexity = 6)
                    slot_y_2d(slot_cc, 4.4);
        }

        // Lightening / adhesive relief window centered inside (preserves full edge band)
        translate([0, 0, -eps])
            linear_extrude(height = t + 2 * eps, convexity = 6)
                rounded_rect_2d(24.0, 44.0, 3.0);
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
}
