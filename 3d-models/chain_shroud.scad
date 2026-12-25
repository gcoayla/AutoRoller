// chain_shroud.scad — Two-piece bolt-on unbroken 360° chain-retention shroud.
//
// Decouples chain retention from the motor mounting bulkhead so:
//   - Motor screws and wheel set screw are 100% unobstructed during assembly!
//   - Circular chain track is 100% unbroken 360° (ZERO screw holes cutting track!)
//   - Exact radial bead clearance >= 1.1 mm on every chain preset:
//       shroud_id = pitch_d + bead_d + 2.2 mm
//   - Clean flared bottom chain entry/exit funnels with >= 2.0 mm wall thickness
//     all the way to the bottom edge (ZERO knife-edges!).
//   - Central Ø22.0 mm open front hub window for wheel/shaft inspection & hand spin.
//   - 2x full-height M3 mounting ears at (±shroud_mount_x, 0) with deep SHCS
//     counterbores (bolt from front with M3 x 8/10 mm into cover rear hex nuts).
//
// Prints flat on its front cap (Z = 0) with 100% vertical walls and ZERO overhangs!

use <autoroller_lib.scad>;

/* [Shroud Preset] */
// Chain preset (chain10 fits #10 & EU #10 6.1 mm, chain6 fits #6, chain3 fits 3 mm)
chain_preset = "chain10"; // [chain10:#10 4.5mm / 6.0mm (12T), chain6:#6 6.0mm / 9.0mm (12T), chain3:Micro 3.0mm / 4.0mm (20T)]
// Wall thickness around circular track (mm)
shroud_wall  = 2.6;       // [2.2:0.2:4.0]
// Front cap thickness (mm)
cap_t        = 2.4;       // [2.0:0.2:3.6]

/* [Quality] */
$fn = 72;

// ---- Derived Dimensions --------------------------------------------------
ov         = ar_cut_ov();
wdims      = chain_wheel_od(chain_preset, "nema17");
pitch_d    = wdims[0];
wheel_tot  = wdims[6]; // Tallest wheel variant (d_flat / d_flat_6mm) + 0.8 mm standoff
bead_d     = chain_bead_d(chain_preset);

shroud_id  = chain_shroud_id(chain_preset, "nema17");
shroud_od  = shroud_id + 2 * shroud_wall;
r_in       = shroud_id / 2;
r_out      = shroud_od / 2;
cav_h      = wheel_tot + 1.0;       // Axial clearance past outer wheel face
total_h    = cap_t + cav_h;

mount_x    = shroud_mount_x(chain_preset); // ±24.8 (chain10/chain3), ±27.5 (chain6)
ear_r      = 5.0;                          // >= 1.9 mm wall outside Ø6.2 SHCS bore
ear_seat_t = 3.6;                          // Solid clamping flange against cover

slot_w     = bead_d + 2.4;                 // Tangent chain passage width
fun_flare  = 1.6;                          // Extra mouth flare per side at bottom edge
fun_drop   = r_out + 4.5;                  // Distance from shaft center to bottom mouth (-Y)
fun_len    = 6.0;                          // Vertical taper length of bottom funnel
bot_in_hw  = pitch_d / 2 + slot_w / 2 + fun_flare;
bot_out_hw = bot_in_hw + 2.0;              // Exact >= 2.0 mm solid wall at bottom edge!
hub_win_d  = 22.0;                         // Open front hub inspection window

// ---- 2D Outer Silhouette (circle + flared funnel + 2x M3 ear bosses) -----
module shroud_outer_2d() {
    union() {
        circle(r = r_out, $fn = 72);

        // Smooth flared bottom funnel outer skirt (always >= 2.0 mm thick)
        hull() {
            translate([-r_out, -(r_out - fun_len)])
                square([2 * r_out, 0.2]);
            translate([-bot_out_hw, -fun_drop])
                square([2 * bot_out_hw, 0.2]);
        }
        // Straight band joining circle equator smoothly into funnel start
        translate([-r_out, -(r_out - fun_len)])
            square([2 * r_out, r_out - fun_len]);

        // 2x tangential M3 mounting ears at (±mount_x, 0)
        for (sx = [-1, 1]) {
            hull() {
                translate([sx * mount_x, 0])
                    circle(r = ear_r, $fn = 40);
                translate([sx * (r_out - 2.0), 0])
                    circle(r = ear_r, $fn = 40);
            }
        }
    }
}

// ---- 2D Inner Chain Cavity (unbroken 360° arc + flared bottom drop) ------
module shroud_cavity_2d() {
    union() {
        circle(r = r_in, $fn = 72);

        // Straight drop to taper start (open center lets both strands drop freely)
        translate([-r_in, -(r_out - fun_len)])
            square([2 * r_in, r_out - fun_len]);

        // Clean trapezoidal bottom entry/exit funnel (extends past -fun_drop)
        hull() {
            translate([-r_in, -(r_out - fun_len)])
                square([2 * r_in, 0.2]);
            translate([-bot_in_hw, -fun_drop - 1.5])
                square([2 * bot_in_hw, 0.2]);
        }
    }
}

// ---- Final Assembly ------------------------------------------------------
module chain_shroud() {
    difference() {
        // 1. Solid outer shell extruded cleanly from Z = 0 to total_h (0° overhangs!)
        linear_extrude(height = total_h, convexity = 10)
            shroud_outer_2d();

        // 2. Unbroken circular track & flared bottom chain cavity (leaves cap_t floor)
        translate([0, 0, cap_t])
            linear_extrude(height = cav_h + ov, convexity = 10)
                shroud_cavity_2d();

        // 3. Central Ø22.0 mm front hub window (inspect wheel / spin by hand)
        translate([0, 0, -ov])
            cylinder(h = cap_t + 2 * ov, d = hub_win_d, $fn = 64);

        // 4. 2x M3 mounting ear thru-holes + support-free 45° conical seat counterbores from Z = 0
        for (sx = [-1, 1]) {
            translate([sx * mount_x, 0, -ov])
                cylinder(h = total_h + 2 * ov, d = 3.4, $fn = 32);
            // Deep access channel stopping 1.4 mm below ear seat for 45° self-supporting cone
            translate([sx * mount_x, 0, -ov])
                cylinder(h = (total_h - ear_seat_t - 1.4) + ov, d = 6.2, $fn = 36);
            // True 90° (45° overhang) conical transition — ZERO floating overhang!
            translate([sx * mount_x, 0, total_h - ear_seat_t - 1.4])
                cylinder(h = 1.4, d1 = 6.2, d2 = 3.4, $fn = 36);
        }

        // 5. Subtle top-inner rim bevel at cover mating edge (gentle lead-in for beads)
        translate([0, 0, total_h - 0.5])
            cylinder(h = 0.5 + ov, d1 = shroud_id, d2 = shroud_id + 1.0, $fn = 72);
    }
}

chain_shroud();
