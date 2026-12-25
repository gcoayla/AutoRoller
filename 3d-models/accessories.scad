// accessories.scad — Mechanical helpers, tensioner, adapters, and calibration
// tools for AutoRoller.
//
// All parts print flat on build plate Z = 0 with zero supports!

use <autoroller_lib.scad>;

/* [Accessory Selection] */
// Which accessory to render
part = "chain_tensioner"; // [chain_tensioner:Bottom chain-loop tensioner, shaft_adapter:D-flat to 5mm spacer sleeve, cable_clip:Snap-in DC cord clip, calibration_gauge:Bead & pitch calibration card, led_diffuser:Snap-in 5.2mm LED light pipe]

/* [Quality] */
$fn = 72;

eps = ar_eps();

// ---- 1. Bottom Chain-Loop Tensioner --------------------------------------
// Flat backplate at Z=0 for 3M VHB tape + 2x countersunk M3/M4 screw holes.
// Smooth U-channel curved guide shoe keeps #10 (4.5mm) and #6 (6mm) chains taut.
module chain_tensioner() {
    base_w  = 34.0;
    base_h  = 46.0;
    base_t  = 3.4;
    shoe_h  = 16.0;      // Total Z height
    shoe_r  = 11.5;      // Inner bend radius for smooth bead-chain turning
    chan_w  = 7.4;       // Fits up to 6.0 mm #6 beads cleanly
    chan_d  = 5.6;       // Channel radial depth
    flange  = 2.6;       // Top/bottom retention flange thickness

    union() {
        // Mounting baseplate w/ 2x countersunk screw holes (above & below shoe)
        difference() {
            linear_extrude(height = base_t, convexity = 6)
                rounded_rect_2d(base_w, base_h, 4.0);

            for (sy = [-1, 1]) {
                translate([0, sy * 17.5, -eps])
                    cylinder(h = base_t + 2 * eps, d = 3.6, $fn = 36);
                translate([0, sy * 17.5, base_t - 1.6])
                    cylinder(h = 1.6 + eps, d1 = 3.6, d2 = 6.8, $fn = 36);
            }
        }

        // Smooth curved chain turnaround guide shoe rising from baseplate
        // Semicircular saddle opening upward (+Y) so chain loop wraps around bottom (-Y)
        difference() {
            translate([0, 0, base_t - eps])
                cylinder(h = shoe_h - base_t + eps, d = 2 * shoe_r + 2 * flange, $fn = 72);

            // Cut away upper half (+Y) so chain enters/exits straight upward cleanly
            translate([-(shoe_r + flange + 2), 0, base_t - 1])
                cube([2 * (shoe_r + flange + 2), shoe_r + flange + 4, shoe_h + 2]);

            // Curved U-groove channel around the lower 180-deg arc for beads
            translate([0, 0, base_t + flange + chan_w / 2])
                rotate_extrude(angle = 360, convexity = 10, $fn = 72)
                    polygon([
                        [shoe_r - 1.5,            -chan_w / 2],
                        [shoe_r + flange + 1.5,   -chan_w / 2 - 1.6],
                        [shoe_r + flange + 1.5,    chan_w / 2 + 1.6],
                        [shoe_r - 1.5,             chan_w / 2]
                    ]);
        }

        // Smooth vertical entry guide cheeks connecting flat top of shoe back to baseplate
        for (sx = [-1, 1]) {
            translate([sx * (shoe_r - 0.5), -0.5, base_t - eps])
                difference() {
                    linear_extrude(height = shoe_h - base_t + eps, convexity = 6)
                        translate([sx > 0 ? 0 : -flange - 1.0, 0])
                            square([flange + 1.0, 7.5]);
                    // Bevel top entry face smoothly
                    translate([sx > 0 ? 1.5 : -1.5, 6.7, shoe_h - base_t])
                        rotate([35, 0, 0])
                            cube([flange + 5, 6, 8], center = true);
                }
        }
    }
}

// ---- 2. Precision NEMA 17 D-Flat (4.5 mm) to 5 mm Spacer / Coupler Sleeve -
// Provides a sturdy wheel-standoff spacer sleeve with internal 5 mm D-flat bore,
// flanged base for square seating, and radial M3 clamping bore.
module shaft_adapter_d_to_5mm() {
    flange_d = 12.0;
    flange_h = 2.2;
    body_d   = 9.0;
    total_h  = 12.0;
    ef_ch    = 0.5;

    difference() {
        rotate_extrude(angle = 360, convexity = 6)
            polygon([
                [0,                0],
                [flange_d / 2 - 0.3, 0],
                [flange_d / 2,     0.3],
                [flange_d / 2,     flange_h],
                [body_d / 2 + 0.6, flange_h],
                [body_d / 2,       flange_h + 0.6],
                [body_d / 2,       total_h - 0.4],
                [body_d / 2 - 0.4, total_h],
                [0,                total_h]
            ]);

        // 5.0 mm shaft bore with 4.5 mm D-flat (+ 0.25 mm FDM clearance)
        translate([0, 0, -eps])
            linear_extrude(height = total_h + 2 * eps, convexity = 6)
                shaft_bore_2d("d_flat", 5.0, 4.5, 0.25);

        // Elephant-foot lead-in chamfer at Z = 0
        translate([0, 0, -eps])
            cylinder(h = ef_ch + eps, d1 = 5.25 + 2 * ef_ch, d2 = 5.25, $fn = 48);

        // Radial M3 set-screw clamping hole pressing onto shaft D-flat (+X)
        translate([0, 0, total_h - 4.5])
            rotate([0, 90, 0])
                cylinder(h = body_d / 2 + 1, d = 3.2, $fn = 32);
    }
}

// ---- 3. Snap-In DC Power Cable Clip (3.5 - 5.0 mm Cord) ------------------
// Printed on its side so layer lines wrap continuously around the C-jaw arms
// for maximum PETG flex strength without delamination!
module cable_clip() {
    clip_len   = 14.0;   // Extruded along Z
    base_t     = 2.6;    // Mounting flange thickness along X (flat against wall at X=0)
    base_h_y   = 24.0;   // Total base length along Y (includes screw tab!)
    cord_d     = 4.6;    // Inner snap pocket diameter (fits 3.5-5.0 mm cord)
    throat_w   = 3.1;    // Narrow snap-in opening
    arm_t      = 2.2;    // Flex arm thickness
    jaw_y      = -4.0;   // Cord pocket center Y
    tab_y      = 7.0;    // Screw/VHB tab Y center
    pocket_cx  = base_t + cord_d / 2 + 0.5;

    difference() {
        linear_extrude(height = clip_len, convexity = 8) {
            union() {
                // Flat VHB / screw base plate (X = 0 .. base_t)
                translate([0, -12.0])
                    square([base_t, base_h_y]);

                // Outer C-jaw body around cord pocket
                translate([pocket_cx, jaw_y])
                    circle(d = cord_d + 2 * arm_t, $fn = 48);

                // Solid neck connecting C-jaw to base plate
                translate([base_t - 0.1, jaw_y - (cord_d / 2 + arm_t)])
                    square([cord_d / 2 + 0.6, cord_d + 2 * arm_t]);
            }
        }

        // Inner circular cord channel
        translate([pocket_cx, jaw_y, -eps])
            cylinder(h = clip_len + 2 * eps, d = cord_d, $fn = 48);

        // Snap-in throat opening on outer +X side w/ flared entry lips
        translate([pocket_cx + cord_d / 2 - 0.5, jaw_y, clip_len / 2])
            cube([arm_t + 3.0, throat_w, clip_len + 1], center = true);
        translate([pocket_cx + cord_d / 2 + arm_t + 0.4, jaw_y, clip_len / 2])
            rotate([0, 0, 45])
                cube([3.2, 3.2, clip_len + 1], center = true);

        // Countersunk M3 screw hole through side mounting tab (along X)
        translate([-eps, tab_y, clip_len / 2])
            rotate([0, 90, 0])
                cylinder(h = base_t + 2 * eps, d = 3.5, $fn = 36);
        translate([base_t - 1.3, tab_y, clip_len / 2])
            rotate([0, 90, 0])
                cylinder(h = 1.4, d1 = 3.5, d2 = 6.4, $fn = 36);
    }
}

// ---- 4. Pocket Chain Calibration Gauge -----------------------------------
// Quickly identify any blind bead chain in 10 seconds before printing a wheel!
// Top edge: 4 semicircular bead diameter wells (3.0, 4.5, 5.0, 6.0 mm).
// Bottom edge: 4 three-bead pitch combs (4.0, 6.0, 6.1, 9.0 mm).
module calibration_chain_gauge() {
    card_w = 104.0;
    card_h = 38.0;
    card_t = 4.2;

    wells  = [
        [-32.0, 3.0, "3.0"],
        [-12.0, 4.5, "4.5"],
        [ 10.0, 5.0, "5.0"],
        [ 32.0, 6.0, "6.0"]
    ];

    combs = [
        // [x_center, pitch, bead_d, label]
        [-38.0, 4.0, 3.0, "4.0"],
        [-15.5, 6.0, 4.5, "6.0"],
        [  9.5, 6.1, 4.5, "6.1"],
        [ 35.5, 9.0, 6.0, "9.0"]
    ];

    difference() {
        linear_extrude(height = card_t, convexity = 8)
            rounded_rect_2d(card_w, card_h, 4.0);

        // Keychain / hook hang hole on left center
        translate([-card_w / 2 + 6.0, 0, -eps])
            cylinder(h = card_t + 2 * eps, d = 4.5, $fn = 36);

        // Top edge: semicircular bead diameter wells (+0.2 mm tolerance)
        for (w = wells) {
            wx = w[0];
            bd = w[1];
            lb = w[2];
            translate([wx, card_h / 2, -eps])
                cylinder(h = card_t + 2 * eps, d = bd + 0.2, $fn = 40);
            // Debossed label below well (shallow 0.6 mm — zero floating islands!)
            translate([wx, card_h / 2 - bd / 2 - 5.2, 0])
                deboss_text(lb, size = 3.8, depth = 0.6, z_top = card_t);
        }

        // Bottom edge: 3-tooth pitch combs (error doubles across 3 beads!)
        for (c = combs) {
            cx = c[0];
            cp = c[1];
            bd = c[2];
            lb = c[3];
            for (k = [-1, 0, 1]) {
                translate([cx + k * cp, -card_h / 2, -eps])
                    cylinder(h = card_t + 2 * eps, d = bd + 0.25, $fn = 36);
            }
            translate([cx, -card_h / 2 + bd / 2 + 5.2, 0])
                deboss_text(lb, size = 3.6, depth = 0.6, z_top = card_t);
        }

        // Center subtle title & units deboss
        translate([4.0, 0.2, 0])
            deboss_text("AUTOROLLER CHAIN GAUGE (mm)", size = 3.4, depth = 0.55, z_top = card_t);
    }
}

// ---- 5. Snap-In LED Diffuser / Light Pipe (5.2 mm Window) ----------------
// Prints lens-face down on Z = 0 so the build-plate texture diffuses the LED!
module led_diffuser() {
    bezel_d  = 7.2;
    bezel_h  = 1.0;
    barrel_d = 5.15;     // Snug press-fit into 5.2-5.3 mm cover/body window
    barb_d   = 5.45;     // Retention bump ridge
    total_h  = 5.2;
    core_d   = 3.2;      // Hollow light-well leaving 1.2 mm frosted face at Z=0

    difference() {
        rotate_extrude(angle = 360, convexity = 6)
            polygon([
                [0,                0],
                [bezel_d / 2 - 0.3, 0],
                [bezel_d / 2,      0.3],
                [bezel_d / 2,      bezel_h],
                [barrel_d / 2,     bezel_h],
                [barrel_d / 2,     3.6],
                [barb_d / 2,       4.0],
                [barb_d / 2,       4.3],
                [barrel_d / 2,     4.6],
                [barrel_d / 2 - 0.4, total_h],
                [0,                total_h]
            ]);

        // Hollow internal pocket for 3 mm LED dome or WS2812 light collection
        translate([0, 0, 1.2])
            cylinder(h = total_h - 1.2 + eps, d = core_d, $fn = 40);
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
