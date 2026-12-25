// bead_wheel.scad — Parametric bead-chain sprocket for AutoRoller.
//
// Fully re-engineered for FDM printing (PETG/PLA, 0.4 mm nozzle, 0.2 mm layers):
//   - Exact chordal polygon pitch diameter: pitch_d = pitch / sin(180 / teeth)
//   - Open bead pockets: outer_d = pitch_d + bead_d * 0.72 with radial entry hulls
//   - Auto-scaled flange height: wheel_h = bead_d + clearance + 2 * flange_t
//   - Continuous 360-deg chamfered cord groove via rotate_extrude()
//   - Dedicated axial hub collar above wheel with M3 set-screw bore & drop-in
//     captive M3 hex nut trap aligned perpendicular to shaft flat
//   - Elephant-foot lead-in chamfer (0.6 mm x 45 deg) at Z = 0
//
// Prints flat on build plate at Z = 0 with zero supports.
// Recommended: PETG, 4 perimeters, 50% gyroid infill, 0.2 mm layer height.

use <autoroller_lib.scad>;

/* [Chain Geometry] */
// Bead diameter (mm): 4.5 = #10, 6.0 = #6, 3.0 = micro blind
bead_d    = 4.5;   // [2.5:0.1:8.0]
// Center-to-center bead spacing (mm): 6.0 = #10, 6.1 = EU #10, 9.0 = #6, 4.0 = micro
pitch     = 6.0;   // [3.5:0.1:12.0]
// Number of bead pockets around wheel
teeth     = 12;    // [8:1:24]
// Cord groove minimum width (mm)
groove_w  = 1.8;   // [1.0:0.1:4.0]
// Flange wall thickness above/below each bead pocket (mm)
flange_t  = 2.2;   // [1.6:0.1:4.0]
// Radial bead and shaft clearance (mm)
clearance = 0.25;  // [0.10:0.05:0.50]

/* [Motor Shaft] */
// Shaft profile type
shaft_type  = "d_flat"; // [d_flat:NEMA 17 5mm D-flat, double_flat:28BYJ-48 5mm double-flat, d_flat_6mm:DC gearmotor 6mm D-flat, round:Plain round shaft]
// Nominal round shaft diameter (mm) — auto-adjusted if 0
shaft_d_ovr = 0;        // [0:0.1:10]
// M3 set-screw radial bore diameter (mm)
set_screw_d = 3.2;      // [2.8:0.1:4.0]
// Captive M3 hex nut across-flats width (mm)
nut_af      = 5.7;      // [5.4:0.05:6.2]
// Captive M3 hex nut pocket thickness (mm)
nut_t       = 2.6;      // [2.3:0.05:3.2]

/* [Quality] */
$fn = 96;

// ---- Derived Dimensions --------------------------------------------------
eps      = ar_eps();
shaft_d  = (shaft_d_ovr > 0) ? shaft_d_ovr
         : (shaft_type == "d_flat_6mm") ? 6.0 : 5.0;
flat_d   = (shaft_type == "double_flat") ? 3.0
         : (shaft_type == "d_flat_6mm")  ? 5.5
         :                                 4.5;

dims      = wheel_dims(bead_d, pitch, teeth, shaft_type, shaft_d, clearance, flange_t);
pitch_d   = dims[0];
outer_d   = dims[1];
wheel_h   = dims[2];
collar_h  = dims[3];
collar_od = dims[4];

// ---- Modules -------------------------------------------------------------
module wheel_blank() {
    r_out    = outer_d / 2;
    r_collar = collar_od / 2;
    edge_ch  = 0.4;
    fillet_r = 0.8;

    rotate_extrude(angle = 360, convexity = 10) {
        polygon([
            [0,                  0],
            [r_out - edge_ch,    0],
            [r_out,              edge_ch],
            [r_out,              wheel_h - edge_ch],
            [r_out - edge_ch,    wheel_h],
            [r_collar + fillet_r,wheel_h],
            [r_collar,           wheel_h + fillet_r],
            [r_collar,           wheel_h + collar_h - edge_ch],
            [r_collar - edge_ch, wheel_h + collar_h],
            [0,                  wheel_h + collar_h]
        ]);
    }
}

// Continuous circumferential cord groove opening outward past outer_d/2 + 2
// with 45-degree chamfered upper/lower lips for support-free FDM printing.
module cord_groove_cut() {
    z_c        = wheel_h / 2;
    r_in       = pitch_d / 2 - groove_w / 2;
    r_out_cut  = outer_d / 2 + 2.5;
    half_g     = groove_w / 2;
    // Open out at 45 deg up to bead radius - 0.15 so rim flanges remain thick
    max_half_h = min(wheel_h / 2 - flange_t + 0.15, (bead_d + clearance) / 2);
    delta_h    = max(0.05, max_half_h - half_g);
    r_flare    = min(r_in + delta_h, outer_d / 2);
    lip_ch     = 0.5;

    rotate_extrude(angle = 360, convexity = 10) {
        polygon([
            [r_in,                 z_c - half_g],
            [r_flare,              z_c - max_half_h],
            [outer_d / 2 - lip_ch, z_c - max_half_h],
            [outer_d / 2 + 0.1,    z_c - max_half_h - lip_ch],
            [r_out_cut,            z_c - max_half_h - lip_ch],
            [r_out_cut,            z_c + max_half_h + lip_ch],
            [outer_d / 2 + 0.1,    z_c + max_half_h + lip_ch],
            [outer_d / 2 - lip_ch, z_c + max_half_h],
            [r_flare,              z_c + max_half_h],
            [r_in,                 z_c + half_g]
        ]);
    }
}

// Open radial bead pockets + outward entry tunnel so beads seat and exit cleanly
module bead_pockets_cut() {
    z_c    = wheel_h / 2;
    d_pock = bead_d + clearance;
    r_p    = pitch_d / 2;
    r_exit = outer_d / 2 + 2.5;

    for (i = [0 : teeth - 1]) {
        ang = i * 360 / teeth;
        rotate([0, 0, ang]) {
            // Spherical pocket hull stretched radially outward past wheel rim
            hull() {
                translate([r_p, 0, z_c])
                    sphere(d = d_pock, $fn = 40);
                translate([r_exit, 0, z_c])
                    sphere(d = d_pock, $fn = 40);
            }
        }
    }
}

// Shaft bore with 0.6 mm x 45 deg elephant-foot lead-in chamfer at Z = 0
module shaft_bore_cut() {
    total_h = wheel_h + collar_h;
    ef_ch   = 0.6;

    // Main shaft bore through wheel + collar
    translate([0, 0, -eps])
        linear_extrude(height = total_h + 2 * eps, convexity = 6)
            shaft_bore_2d(shaft_type, shaft_d, flat_d, clearance);

    // Elephant-foot lead-in chamfer at Z = 0
    translate([0, 0, -eps])
        cylinder(h = ef_ch + eps,
                 d1 = shaft_d + clearance + 2 * ef_ch,
                 d2 = shaft_d + clearance);

    // Slight top chamfer on bore for effortless shaft alignment
    translate([0, 0, total_h - 0.4])
        cylinder(h = 0.4 + eps,
                 d1 = shaft_d + clearance,
                 d2 = shaft_d + clearance + 0.8);
}

// Radial M3 set-screw bore + drop-in captive M3 hex nut trap in upper collar,
// oriented along +X to press squarely against the shaft flat!
module set_screw_and_nut_cut() {
    // Keep nut trap inside collar; compact 5.5 mm double_flat collar dips 0.5 mm
    // into solid top flange hub center (well inside bead pocket radius)
    nut_z_bot = (shaft_type == "double_flat") ? (wheel_h - 0.5)
              :                                 (wheel_h + (collar_h - nut_af) / 2);
    nut_z_ctr = nut_z_bot + nut_af / 2;

    // Nut inner face distance from shaft center along +X (safe >= 1.5 mm thread wall)
    nut_x_in  = (shaft_type == "double_flat") ? 3.2
              : (shaft_type == "d_flat_6mm")  ? 4.2
              :                                 3.9;
    nut_x_ctr = nut_x_in + nut_t / 2;

    // M3 set-screw bore entering from +X straight to the shaft bore
    translate([0, 0, nut_z_ctr])
        rotate([0, 90, 0])
            cylinder(h = collar_od / 2 + 2.0, d = set_screw_d, $fn = 40);

    // Slight lead-in chamfer on outer set-screw entry
    translate([collar_od / 2 - 0.5, 0, nut_z_ctr])
        rotate([0, 90, 0])
            cylinder(h = 1.0, d1 = set_screw_d, d2 = set_screw_d + 1.2, $fn = 40);

    // Captive M3 hex nut pocket (flats horizontal so height = nut_af)
    // Open chute extending straight up through top of collar for drop-in insertion!
    hex_r = (nut_af / 2) / cos(30);
    hull() {
        translate([nut_x_ctr, 0, nut_z_ctr])
            rotate([0, 90, 0])
                rotate([0, 0, 30])
                    cylinder(h = nut_t, r = hex_r, center = true, $fn = 6);
        translate([nut_x_ctr, 0, wheel_h + collar_h + eps])
            cube([nut_t, 2 * hex_r, 0.2], center = true);
    }
    // Clean upper drop-in slot extending past top face
    translate([nut_x_ctr, 0, (nut_z_ctr + wheel_h + collar_h + 1.0) / 2])
        cube([nut_t, 2 * hex_r, (wheel_h + collar_h + 1.0) - nut_z_ctr], center = true);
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
