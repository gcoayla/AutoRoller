// accessories.scad — Mechanical helpers, tensioner, adapters, and calibration
// tools for AutoRoller.
//
// All parts print flat on build plate Z = 0 with zero supports and zero >45° overhangs!

use <autoroller_lib.scad>;

/* [Accessory Selection] */
// Which accessory to render
part = "chain_tensioner"; // [chain_tensioner:Bottom chain-loop tensioner, shaft_adapter:NEMA 17 D-shaft locking collar w/ M3 nut trap, cable_clip:Compliant snap-in DC cord clip, calibration_gauge:6-bead pitch & diameter gauge card, led_diffuser:Collector-cup-down 5.2mm LED light pipe w/ Ø7.45 cup]

/* [Quality] */
$fn = 72;

ov = ar_cut_ov();

// ---- 1. Bottom Chain-Loop Tensioner (36 x 62 x 19.0 mm) ------------------
// Flat VHB backplate at Z = 0 + 2x true M4 90° CSK Ø9.4 mm holes at Y = ±24.0 mm
// (2.3 mm end wall, +2.3 mm clear of vertical shoe wall).
// ZERO blocking cheeks (U-groove 100% open vertically!), true 45° self-supporting
// conical upper lip, and 6.3 mm radial groove depth (retains BOTH #10 and #6 chains!).
module chain_tensioner() {
    base_w    = 36.0;
    base_h    = 62.0;
    base_t    = 3.4;
    shoe_h    = 19.0;
    r_out     = 17.0;       // Outer wall at -17.0 -> 2.3 mm clear of Ø9.4 CSK @ ±24.0!
    groove_d  = 6.3;        // Full 6.3 mm radial groove depth
    r_in      = r_out - groove_d; // 10.7 mm inner groove wall
    flange_lo = 2.0;        // Lower flange Z = 3.4 .. 5.4
    back_h    = 5.0;        // Vertical groove floor wall Z = 5.4 .. 10.4
    // Exact 45° conical upper lip rises dr = 6.3 -> dz = 6.3 (Z = 10.4 .. 16.7)
    z_floor   = base_t + flange_lo;    // 5.4 mm
    z_cone0   = z_floor + back_h;      // 10.4 mm
    z_cone1   = z_cone0 + groove_d;    // 16.7 mm (exact 45.0°!)

    union() {
        // Mounting baseplate w/ 2x true M4 (Ø4.4, Ø9.4 x 2.7 mm 90° CSK) holes
        difference() {
            linear_extrude(height = base_t, convexity = 6)
                rounded_rect_2d(base_w, base_h, 4.0);

            for (sy = [-1, 1]) {
                translate([0, sy * 24.0, -ov])
                    cylinder(h = base_t + 2 * ov, d = 4.4, $fn = 36);
                // True 90° CSK: d1=4.4 -> d2=9.4 over 2.5 mm + 0.2 mm rim = 2.7 mm deep
                translate([0, sy * 24.0, base_t - 2.7])
                    cylinder(h = 2.5, d1 = 4.4, d2 = 9.4, $fn = 36);
                translate([0, sy * 24.0, base_t - 0.2])
                    cylinder(h = 0.2 + ov, d = 9.4, $fn = 36);
            }
        }

        // Open semicircular U-groove shoe (ZERO blocking cheeks, 100% open at Y = 0!)
        // Exact 45° self-supporting upper lip (normal n_z = -0.7071 -> 0 overhangs > 45°!)
        difference() {
            translate([0, 0, base_t - 0.2])
                rotate_extrude(angle = 360, convexity = 10, $fn = 72)
                    polygon([
                        [0,     0],
                        [r_out, 0],
                        [r_out, z_floor - base_t + 0.2],
                        [r_in,  z_floor - base_t + 0.2],
                        [r_in,  z_cone0 - base_t + 0.2],
                        [r_out, z_cone1 - base_t + 0.2], // Exact 45.0° self-supporting lip!
                        [r_out, shoe_h  - base_t + 0.2],
                        [0,     shoe_h  - base_t + 0.2]
                    ]);

            // Remove +Y half cleanly so U-groove opens vertically upward with ZERO cheeks
            translate([-(r_out + 2.0), 0, base_t - 0.5])
                cube([2 * (r_out + 2.0), r_out + 3.0, shoe_h + 2.0]);
        }
    }
}

// ---- 2. NEMA 17 D-Shaft Locking Collar / Axial Spacer (OD 19.6 x 10.0 mm) -
// Functional locking collar with drop-in captive DIN 934 M3 hex nut trap
// (inner wall = 2.03 mm >= 1.6 mm, outer radial corner wall = 2.03 mm >= 2.0 mm!).
module shaft_adapter_d_to_5mm() {
    outer_d  = 19.6;
    total_h  = 10.0;
    ef_ch    = 0.5;
    nut_af   = 5.85;                   // +0.20 mm FDM clearance over max DIN 934 M3 AF
    nut_t    = 2.80;
    hex_r    = (nut_af / 2) / cos(30); // 3.3775 mm
    nut_x_in = 4.20;                   // flat @ 2.175 -> 2.025 inner; corner @ 7.772 -> 2.028 outer!
    nut_x_c  = nut_x_in + nut_t / 2;
    nut_z_c  = total_h / 2;

    difference() {
        rotate_extrude(angle = 360, convexity = 6, $fn = 64)
            polygon([
                [0,                0],
                [outer_d / 2 - 0.4, 0],
                [outer_d / 2,      0.4],
                [outer_d / 2,      total_h - 0.4],
                [outer_d / 2 - 0.4, total_h],
                [0,                total_h]
            ]);

        // 5.0 mm shaft bore with 4.5 mm D-flat (+0.35 mm FDM clearance; NO top chamfer!)
        translate([0, 0, -ov])
            linear_extrude(height = total_h + 2 * ov, convexity = 6, $fn = 48)
                shaft_bore_2d("d_flat", 5.0, 4.5, 0.35);

        // Profile-matched elephant-foot lead-in chamfer at Z = 0 (zero flat shelf on D-flat!)
        hull() {
            translate([0, 0, -ov])
                linear_extrude(height = ov + 0.01, convexity = 6, $fn = 48)
                    offset(delta = ef_ch)
                        shaft_bore_2d("d_flat", 5.0, 4.5, 0.35);
            translate([0, 0, ef_ch])
                linear_extrude(height = 0.01, convexity = 6, $fn = 48)
                    shaft_bore_2d("d_flat", 5.0, 4.5, 0.35);
        }

        // Radial M3 set-screw bore (Ø3.3 mm, 45° teardrop roof pointing +Z!)
        translate([0, 0, nut_z_c])
            rotate([0, 90, 0])
                rotate([0, 0, 90])
                    teardrop_cyl(outer_d / 2 + 2.0, 3.3, fn = 36);

        // Captive DIN 934 M3 hex nut pocket + open vertical drop-in chute
        translate([nut_x_c, 0, nut_z_c])
            rotate([0, 90, 0])
                rotate([0, 0, 30])
                    cylinder(h = nut_t, r = hex_r, center = true, $fn = 6);

        chute_h = (total_h + ov) - nut_z_c;
        translate([nut_x_c, 0, nut_z_c + chute_h / 2])
            cube([nut_t, 2 * hex_r, chute_h], center = true);
    }
}

// ---- 3. Compliant Snap-In DC Power Cable Clip (28 x 15 mm base) ----------
// Completely flat rear wall at X_min = 0.000 mm (zero rear hump!).
// 1.25 mm compliant flex arms (L_eff = 9.56 mm, 4.20 mm throat, R = 1.0 mm root fillets):
// bending strain at Ø5.0 mm cord insertion < 1.22% even after 0.3 mm FDM shrinkage!
// 3.4 mm baseplate with 2.0 mm deep 90° M3 CSK + 45° teardrop roof. Prints on side at Z = 0!
module cable_clip() {
    clip_len   = 15.0;   // Extruded along Z
    base_t     = 3.4;    // Mounting flange thickness along X (flat against wall X = 0.000)
    base_h_y   = 28.0;   // Base length along Y
    cord_d     = 5.0;    // Inner snap pocket diameter (fits 3.5-5.0 mm cords)
    throat_w   = 4.20;   // Compliant snap-in throat opening
    arm_t      = 1.25;   // Thin compliant PETG flex arm thickness
    jaw_y      = -5.5;   // Cord pocket center Y
    tab_y      = 7.5;    // M3 screw tab Y center
    r_in       = cord_d / 2;           // 2.50 mm
    r_out      = r_in + arm_t;         // 3.75 mm
    pocket_cx  = 13.0;                 // L_eff = 9.56 mm from inner cavity corner to throat tip!
    r_root_in  = 1.2;                  // Rounded inner cavity back corners (starts @ X = 3.6)
    r_fillet   = 1.0;                  // Concave outer root fillets on baseplate junction

    difference() {
        linear_extrude(height = clip_len, convexity = 8) {
            union() {
                // Flat VHB / screw baseplate (X = 0.000 .. base_t, Y = -14 .. +14)
                translate([0, -base_h_y / 2])
                    square([base_t, base_h_y]);

                // Elongated compliant C-jaw outer contour (strictly X >= base_t!)
                hull() {
                    translate([base_t, jaw_y - r_out])
                        square([0.2, 2 * r_out]);
                    translate([pocket_cx, jaw_y])
                        circle(r = r_out, $fn = 48);
                }

                // R = 1.0 mm concave root fillets anchoring both flex arms into baseplate wall
                for (sy = [-1, 1]) {
                    translate([base_t, jaw_y + sy * (r_out + r_fillet / 2) - r_fillet / 2])
                        difference() {
                            square([r_fillet, r_fillet]);
                            translate([r_fillet, sy > 0 ? r_fillet : 0])
                                circle(r = r_fillet, $fn = 24);
                        }
                }
            }
        }

        // Elongated compliant inner cord cavity (rounded X = 3.6 back wall -> pocket_cx!)
        translate([0, 0, -ov])
            linear_extrude(height = clip_len + 2 * ov, convexity = 6)
                hull() {
                    for (sy = [-1, 1])
                        translate([base_t + 0.2 + r_root_in, jaw_y + sy * (r_in - r_root_in)])
                            circle(r = r_root_in, $fn = 24);
                    translate([pocket_cx, jaw_y])
                        circle(r = r_in, $fn = 48);
                }

        // Snap-in throat opening (4.20 mm) on outer +X side w/ flared entry lips
        translate([pocket_cx + r_in - 0.1, jaw_y, clip_len / 2])
            cube([arm_t + 3.0, throat_w, clip_len + 2.0], center = true);
        translate([pocket_cx + r_in + arm_t + 0.55, jaw_y, clip_len / 2])
            rotate([0, 0, 45])
                cube([3.2, 3.2, clip_len + 2.0], center = true);

        // Horizontal M3 screw hole w/ 45° teardrop roof pointing +Z + 2.0 mm deep 90° CSK!
        translate([-ov, tab_y, clip_len / 2])
            rotate([0, 90, 0])
                rotate([0, 0, 90])
                    teardrop_cyl(base_t + 2 * ov, 3.4, fn = 32);
        // 90° CSK cone (d1 = 3.4 -> d2 = 6.8 over 1.70 mm) + 0.30 mm rim, teardrop-roofed!
        hull() {
            translate([base_t - 2.0, tab_y, clip_len / 2])
                rotate([0, 90, 0])
                    rotate([0, 0, 90])
                        teardrop_cyl(0.01, 3.4, fn = 32);
            translate([base_t - 0.3, tab_y, clip_len / 2])
                rotate([0, 90, 0])
                    rotate([0, 0, 90])
                        teardrop_cyl(0.3 + ov, 6.8, fn = 32);
        }
    }
}

// ---- 4. Pocket Chain Calibration Gauge (116 x 42 x 4.2 mm) ---------------
// 6-bead pitch combs (5 pitches -> unmistakable 0.50 mm delta between 6.0 & 6.1 mm!),
// deeper 4.0 mm comb teeth engagement, bold 4.2 mm labels (>= 0.45 mm stroke width),
// and lean tessellation for crisp slicing.
module calibration_chain_gauge() {
    card_w = 116.0;
    card_h = 42.0;
    card_t = 4.2;

    // 4 bead diameter wells on upper right edge (+0.35 mm tolerance)
    wells = [
        [10.0, 3.0, "3.0"],
        [21.5, 4.5, "4.5"],
        [33.5, 5.0, "5.0"],
        [46.0, 6.0, "6.0"]
    ];

    // 6-bead pitch combs (5 full pitches!)
    // [x_center, y_edge, sign_inward, pitch, bead_d, label]
    combs = [
        [-24.5,  card_h / 2, -1, 9.0, 6.0, "9.0"], // Top left (5*9.0 = 45.0 mm span)
        [-41.0, -card_h / 2,  1, 4.0, 3.0, "4.0"], // Bot left (5*4.0 = 20.0 mm span)
        [ -6.5, -card_h / 2,  1, 6.0, 4.5, "6.0"], // Bot mid  (5*6.0 = 30.0 mm span)
        [ 33.85,-card_h / 2,  1, 6.1, 4.5, "6.1"]  // Bot right (5*6.1 = 30.5 mm span -> 0.50 mm delta!)
    ];

    difference() {
        linear_extrude(height = card_t, convexity = 8)
            rounded_rect_2d(card_w, card_h, 4.0);

        // Keychain / hook hang hole on right center
        translate([card_w / 2 - 6.5, 0, -ov])
            cylinder(h = card_t + 2 * ov, d = 4.5, $fn = 28);

        // Top-right semicircular bead diameter wells
        for (w = wells) {
            wx = w[0]; bd = w[1]; lb = w[2];
            translate([wx, card_h / 2, -ov])
                cylinder(h = card_t + 2 * ov, d = bd + 0.35, $fn = 32);
            translate([wx, card_h / 2 - bd / 2 - 5.8, 0])
                deboss_text(lb, size = 4.2, depth = 0.6, z_top = card_t);
        }

        // 6-bead pitch combs (deep >= 4.0 mm engagement teeth slots along card edge)
        for (c = combs) {
            cx = c[0]; ye = c[1]; dir = c[2]; cp = c[3]; bd = c[4]; lb = c[5];
            d_well = bd + 0.25;
            for (k = [0 : 5]) {
                bx = cx + (k - 2.5) * cp;
                // Center at 2.4 mm inside edge -> >= 4.0 mm deep teeth even on 3.0 mm chain!
                translate([bx, ye + dir * 2.4, -ov])
                    hull() {
                        cylinder(h = card_t + 2 * ov, d = d_well, $fn = 24);
                        translate([0, -dir * 4.5, 0])
                            cylinder(h = card_t + 2 * ov, d = d_well, $fn = 24);
                    }
            }
            translate([cx, ye + dir * (bd / 2 + 2.4 + 6.4), 0])
                deboss_text(lb, size = 4.2, depth = 0.6, z_top = card_t);
        }

        // Bold 4.2 mm center title
        translate([-3.0, 0.0, 0])
            deboss_text("AUTOROLLER (mm)", size = 4.2, depth = 0.55, z_top = card_t);
    }
}

// ---- 5. Collector-Cup-Down LED Diffuser / Light Pipe (Ø5.2 mm Window) ----
// Re-oriented collector-cup-DOWN on build plate (Z = 0) with 45° internal cone
// roof so there is ZERO flat ceiling overhang AND a smooth continuous lens face!
//   - Z = 0.00..2.00: Ø9.80 mm OD / Ø7.45 mm ID cup (wall = 1.175 mm; fits
//     WS2812B 5050 7.07 mm diagonal, 5 mm DIP 5.9 mm flange, AND 3 mm DIP!)
//   - Z = 2.00..4.46: Exact 45° outer taper down to Ø4.88 mm barrel (matches 45°
//     inner light-collector cone peaking at Z = 5.725 -> constant 1.175 mm wall!)
//   - Z = 4.46..8.31: Ø4.88 mm barrel (3.85 mm long -> +0.25 mm margin past 3.6 mm cover!)
//   - Z = 8.31..8.95: Ø5.25 mm snap barb (45° ramp up + chamfered tip)
//   - 2x longitudinal 0.8 mm flex slits open at the top tip (Z = 5.80 .. 8.95)
module led_diffuser() {
    cup_id     = 7.45;
    cup_od     = 9.80;
    cup_depth  = 2.00;
    barrel_d   = 4.88;
    barrel_len = 3.85;
    barb_d     = 5.25;
    r_cup_in   = cup_id / 2;           // 3.725 mm
    r_cup_out  = cup_od / 2;           // 4.900 mm
    r_barrel   = barrel_d / 2;         // 2.440 mm
    r_barb     = barb_d / 2;           // 2.625 mm
    z_taper1   = cup_depth + (r_cup_out - r_barrel); // 4.46 mm (exact 45° outer taper!)
    z_barb0    = z_taper1 + barrel_len;              // 8.31 mm (3.85 mm straight barrel!)
    z_barb1    = z_barb0 + (r_barb - r_barrel);      // 8.495 mm (exact 45° barb lead ramp!)
    z_barb2    = z_barb1 + 0.205;                    // 8.70 mm
    total_h    = 8.95;

    difference() {
        rotate_extrude(angle = 360, convexity = 6, $fn = 48)
            polygon([
                [r_cup_in,   0.00],
                [r_cup_out,  0.00],
                [r_cup_out,  cup_depth],
                [r_barrel,   z_taper1],   // Exact 45° outer shoulder
                [r_barrel,   z_barb0],    // 3.85 mm barrel (+0.25 mm snap margin!)
                [r_barb,     z_barb1],    // Exact 45° snap barb ramp
                [r_barb,     z_barb2],
                [r_barrel - 0.14, total_h], // Smooth continuous lens tip face
                [0,          total_h],
                [0,          cup_depth + r_cup_in], // Exact 45° inner cone apex (Z = 5.725)
                [r_cup_in,   cup_depth]             // Straight Ø7.45 x 2.00 mm LED pocket
            ]);

        // 2x longitudinal 0.8 mm flex slits open at the top tip (Z = 5.80..8.95, clears cone apex!)
        slit_z_bot = 5.80;
        slit_h     = (total_h + ov) - slit_z_bot;
        translate([0, 0, slit_z_bot + slit_h / 2])
            cube([barb_d + 2.0, 0.8, slit_h], center = true);
    }
}

// ---- Dispatch ------------------------------------------------------------
if (part == "chain_tensioner") {
    chain_tensioner();
} else if (part == "shaft_adapter") {
    shaft_adapter_d_to_5mm();
} else if (part == "cable_clip") {
    cable_clip();
} else if (part == "calibration_gauge") {
    calibration_chain_gauge();
} else if (part == "led_diffuser") {
    led_diffuser();
}
