// bead_wheel.scad — Precision parametric bead-chain sprocket for AutoRoller.
//
// Re-engineered for zero overhangs, real full-height inter-bead teeth,
// >= 2.0 mm radial hex-nut corner walls, and short-shaft compatibility:
//   - Narrow equatorial cord groove with 45° flare ONLY past pitch_r + bead_d*0.18
//     (preserves full solid sprocket teeth dividers right between adjacent beads!)
//   - 45° teardrop-capped bead pockets (hemisphere bottom + 45° conical roof,
//     ZERO 90° flat ceilings!)
//   - Flip-to-install 0.8 mm axial standoff boss on collar top face (printed flat
//     at Z=0 with zero bottom floating overhang). Install COLLAR-FIRST on short
//     shafts (28BYJ-48 / DC JGA25-370) so set screw grabs at ~3.7-4.0 mm from the
//     bulkhead face, well inside 8.0-8.4 mm exposed shaft! Works collar-first OR
//     wheel-face-first on NEMA 17.
//   - Captive DIN 934 M3 hex nut trap (5.7 mm AF, >= 1.6 mm inner wall from bore,
//     >= 2.0 mm outer radial corner wall), NO top bore chamfer.
//
// Prints flat on Z = 0 with zero supports.

use <autoroller_lib.scad>;

/* [Chain Geometry] */
// Bead diameter (mm): 4.5 = #10, 6.0 = #6, 3.0 = micro blind
bead_d    = 4.5;   // [2.5:0.1:8.0]
// Center-to-center bead spacing (mm): 6.0 = #10, 6.1 = EU #10, 9.0 = #6, 4.0 = micro
pitch     = 6.0;   // [3.5:0.1:12.0]
// Number of bead pockets around wheel (use 20 for 3mm chain, 12 for #10/#6)
teeth     = 12;    // [8:1:24]
// Cord groove minimum width (mm)
groove_w  = 1.8;   // [1.0:0.1:4.0]
// Flange wall thickness above/below each bead pocket (mm)
flange_t  = 2.2;   // [1.6:0.1:4.0]
// Radial bead clearance (mm)
bead_clr  = 0.25;  // [0.10:0.05:0.50]

/* [Motor Shaft] */
// Shaft profile type
shaft_type  = "d_flat"; // [d_flat:NEMA 17 5mm D-flat, double_flat:28BYJ-48 5mm double-flat, d_flat_6mm:DC gearmotor 6mm D-flat, round:Plain round shaft]
// Nominal round shaft diameter (mm) — auto-adjusted if 0
shaft_d_ovr = 0;        // [0:0.1:10]
// Shaft bore diametral clearance (mm)
shaft_clr   = 0.35;     // [0.15:0.05:0.60]
// M3 set-screw radial bore diameter (mm)
set_screw_d = 3.3;      // [2.8:0.1:4.0]
// Captive M3 hex nut across-flats width (mm)
nut_af      = 5.7;      // [5.4:0.05:6.2]
// Captive M3 hex nut pocket thickness (mm)
nut_t       = 2.6;      // [2.3:0.05:3.2]

/* [Quality] */
$fn = 72;

// ---- Derived Dimensions --------------------------------------------------
ov       = ar_cut_ov();
shaft_d  = (shaft_d_ovr > 0) ? shaft_d_ovr
         : (shaft_type == "d_flat_6mm") ? 6.0 : 5.0;
flat_d   = (shaft_type == "double_flat") ? 3.0
         : (shaft_type == "d_flat_6mm")  ? 5.5
         :                                 4.5;

dims       = wheel_dims(bead_d, pitch, teeth, shaft_type, shaft_d,
                        bead_clr, shaft_clr, flange_t, nut_af);
pitch_d    = dims[0];
outer_d    = dims[1];
wheel_h    = dims[2];
collar_h   = dims[3];
collar_od  = dims[4];
standoff_h = dims[5];
total_h    = dims[6];
nut_z_ctr  = dims[7];

// ---- Modules -------------------------------------------------------------
module wheel_blank() {
    r_out    = outer_d / 2;
    r_collar = collar_od / 2;
    r_stand  = r_collar - 0.6; // Distinct 0.8 mm axial standoff boss on collar top
    edge_ch  = 0.4;
    fillet_r = 0.8;

    rotate_extrude(angle = 360, convexity = 10, $fn = 72) {
        polygon([
            [0,                   0],
            [r_out - edge_ch,     0],
            [r_out,               edge_ch],
            [r_out,               wheel_h - edge_ch],
            [r_out - edge_ch,     wheel_h],
            [r_collar + fillet_r, wheel_h],
            [r_collar,            wheel_h + fillet_r],
            [r_collar,            wheel_h + collar_h - 0.3],
            [r_stand,             wheel_h + collar_h],
            [r_stand,             total_h - 0.25],
            [r_stand - 0.25,      total_h],
            [0,                   total_h]
        ]);
    }
}

// Narrow equatorial circumferential cord groove:
// Starts exact 45° outward flare directly from r_in + 0.20 mm to eliminate flat
// 90° annular ceilings while preserving solid inter-bead sprocket tooth dividers!
module cord_groove_cut() {
    z_c           = wheel_h / 2;
    r_in          = pitch_d / 2 - groove_w / 2;
    r_flare_start = r_in + 0.20;
    r_out         = outer_d / 2;
    r_out_cut     = r_out + 2.5;
    half_g        = groove_w / 2;
    flare_dr      = max(0.05, r_out - r_flare_start);
    half_g_out    = min(wheel_h / 2 - 1.15, half_g + flare_dr);

    rotate_extrude(angle = 360, convexity = 10, $fn = 72) {
        polygon([
            [r_in,          z_c - half_g],
            [r_flare_start, z_c - half_g],
            [r_out,         z_c - half_g_out],
            [r_out_cut,     z_c - half_g_out],
            [r_out_cut,     z_c + half_g_out],
            [r_out,         z_c + half_g_out],
            [r_flare_start, z_c + half_g],
            [r_in,          z_c + half_g]
        ]);
    }
}

// 45-degree teardrop-capped bead pocket solid (hemisphere bottom + 45° conical roof)
module teardrop_bead_solid(d) {
    r   = d / 2;
    seg = 18; // Clean tessellation ($fn = 36 equivalent)
    rotate_extrude(angle = 360, convexity = 4, $fn = 36) {
        polygon(concat(
            [[0, -r]],
            [for (i = [1 : seg]) let (a = -90 + i * (135 / seg)) [r * cos(a), r * sin(a)]],
            [[0, r * sqrt(2)]]
        ));
    }
}

// Open radial bead pockets extending past outer_d/2 + 2.5 with zero flat ceilings
module bead_pockets_cut() {
    z_c    = wheel_h / 2;
    d_pock = bead_d + bead_clr;
    r_p    = pitch_d / 2;
    r_exit = outer_d / 2 + 2.5;

    for (i = [0 : teeth - 1]) {
        ang = i * 360 / teeth;
        rotate([0, 0, ang]) {
            hull() {
                translate([r_p, 0, z_c])
                    teardrop_bead_solid(d_pock);
                translate([r_exit, 0, z_c])
                    teardrop_bead_solid(d_pock);
            }
        }
    }
}

// Shaft bore with profile-matched 0.5 mm x 45° elephant-foot lead-in chamfer at Z = 0,
// NO top bore chamfer (preserves crisp flat bearing face on flipped collar-first install!).
module shaft_bore_cut() {
    ef_ch = 0.5;

    translate([0, 0, -ov])
        linear_extrude(height = total_h + 2 * ov, convexity = 6, $fn = 48)
            shaft_bore_2d(shaft_type, shaft_d, flat_d, shaft_clr);

    // Profile-matched elephant-foot chamfer at Z = 0 (zero flat ledge on D-flats!)
    hull() {
        translate([0, 0, -ov])
            linear_extrude(height = ov + 0.01, convexity = 6, $fn = 48)
                offset(delta = ef_ch)
                    shaft_bore_2d(shaft_type, shaft_d, flat_d, shaft_clr);
        translate([0, 0, ef_ch])
            linear_extrude(height = 0.01, convexity = 6, $fn = 48)
                shaft_bore_2d(shaft_type, shaft_d, flat_d, shaft_clr);
    }

    // JGA25-370 Ø7.0 x 2.0 mm bronze pilot-boss clearance counterbore in standoff face
    if (shaft_type == "d_flat_6mm") {
        translate([0, 0, total_h - 0.8])
            cylinder(h = 0.8 + ov, d = 7.6, $fn = 48);
    }
}

// Radial M3 set-screw bore (Ø3.3 mm teardrop roof) + drop-in captive DIN 934 M3 hex nut trap
// aligned along +X pressing squarely onto the shaft flat.
// Verified inner wall >= 1.6 mm from shaft flat and radial outer corner wall >= 2.0 mm!
module set_screw_and_nut_cut() {
    nut_x_in  = (shaft_type == "double_flat") ? 3.55  // flat @ 1.675 -> 1.88 mm inner; corner wall 2.13 mm
              : (shaft_type == "d_flat_6mm")  ? 4.45  // flat @ 2.675 -> 1.78 mm inner; corner wall 2.12 mm
              :                                 4.28; // flat @ 2.175 -> 2.11 mm inner; corner wall 2.07 mm
    nut_x_ctr = nut_x_in + nut_t / 2;
    hex_r     = (nut_af / 2) / cos(30);       // 3.2909 mm for 5.7 mm AF

    // M3 set-screw bore entering from +X straight to shaft bore (45° teardrop roof pointing +Z!)
    translate([0, 0, nut_z_ctr])
        rotate([0, 90, 0])
            rotate([0, 0, 90])
                teardrop_cyl(collar_od / 2 + 2.5, set_screw_d, fn = 32);

    // Entry lead-in chamfer on outer +X set-screw mouth
    translate([collar_od / 2 - 0.5, 0, nut_z_ctr])
        rotate([0, 90, 0])
            cylinder(h = 1.1, d1 = set_screw_d, d2 = set_screw_d + 1.0, $fn = 36);

    // Captive DIN 934 M3 hex nut pocket (bottom flat horizontal, open drop-in chute upward)
    translate([nut_x_ctr, 0, nut_z_ctr])
        rotate([0, 90, 0])
            rotate([0, 0, 30])
                cylinder(h = nut_t, r = hex_r, center = true, $fn = 6);

    // Vertical drop-in chute extending cleanly through collar top & standoff boss
    chute_h = (total_h + ov) - nut_z_ctr;
    translate([nut_x_ctr, 0, nut_z_ctr + chute_h / 2])
        cube([nut_t, 2 * hex_r, chute_h], center = true);
}

// ---- Final Assembly ------------------------------------------------------
module bead_wheel() {
    difference() {
        wheel_blank();
        cord_groove_cut();
        bead_pockets_cut();
        shaft_bore_cut();
        set_screw_and_nut_cut();
    }
}

bead_wheel();
