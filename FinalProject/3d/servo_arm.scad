// =====================================================================
// IR Remote Security Lock
// Servo arm (horn) for the Miuzei MG90S, drives the sliding bolt.
//
// The MG90S output spline is 20 teeth, about 4.8 mm across (the SG90 is
// 21 teeth plastic, so SG90 horns do not fit well). This arm presses onto
// the spline and is held by the servo's own center screw (M2).
//
// The plate has 4 arms. Pick the one that fits:
//   1 small hole on the arm = tight bore
//   2 holes                 = medium bore
//   3 holes                 = loose bore
//   arm with a hole at the tip instead of a pin = medium bore, use an
//   M2x12 screw from underneath as the pin (strongest option)
// Best fit: pushes on by hand or with light pliers pressure and does not wobble.
//
// Pin sits 14 mm from the shaft, same as pin_radius in ir_lock.scad, so
// 90 degrees of servo travel moves the bolt about 19.8 mm.
// Prints flat, bore side down, no supports.
//
//   openscad -o IRLock_servo_arm.stl servo_arm.scad
// =====================================================================

$fn = 40;

hub_r      = 4.0;    // hub outer radius (8 mm hub)
top        = 4.2;    // arm thickness = hub height
bore_depth = 3.0;    // how far the spline goes in
ctr_hole_r = 1.15;   // center M2 screw clearance
arm_r      = 14.0;   // shaft center to pin center (pin_radius in ir_lock.scad)
tip_r      = 2.75;
pin_r      = 1.15;   // 2.3 mm pin, bolt slot is 2.6 wide
pin_h      = 9.5;    // pin height above the arm top
fil_r      = 1.5;    // collar at the pin root
fil_h      = 0.8;
screw_r    = 0.85;   // 1.7 mm hole, M2 screw self taps
mark_r     = 0.6;

// spline bore: 20 valleys (rv) where the shaft teeth go, 20 printed teeth (rt)
module spline_bore(fit) {
    rv = 2.45 + fit; rt = 2.25 + fit;
    polygon([for (i = [0 : 39]) let(r = (i % 2 == 0) ? rv : rt)
        [r * cos(i * 9), r * sin(i * 9)]]);
}

module arm(fit = 0, pin = true, marks = 2) {
    difference() {
        hull() {
            cylinder(r = hub_r, h = top);
            translate([0, -arm_r, 0]) cylinder(r = tip_r, h = top);
        }
        translate([0, 0, -1]) linear_extrude(bore_depth + 1) spline_bore(fit);
        translate([0, 0, -1]) cylinder(r = ctr_hole_r, h = top + 2);
        for (k = [0 : marks - 1]) translate([0, -6 - 2 * k, -1]) cylinder(r = mark_r, h = top + 2, $fn = 16);
        if (!pin) translate([0, -arm_r, -1]) cylinder(r = screw_r, h = top + 2, $fn = 24);
    }
    if (pin) translate([0, -arm_r, top]) {
        cylinder(r = fil_r, h = fil_h, $fn = 24);
        cylinder(r = pin_r, h = pin_h - 0.3, $fn = 24);
        translate([0, 0, pin_h - 0.3]) cylinder(r1 = pin_r, r2 = pin_r - 0.3, h = 0.3, $fn = 24);
    }
}

// plate: tight, medium, loose (printed pin), medium (screw pin)
fits = [[-0.05, true, 1], [0, true, 2], [0.06, true, 3], [0, false, 2]];
for (k = [0 : 3]) translate([(k - 1.5) * 25, 5, 0]) arm(fits[k][0], fits[k][1], fits[k][2]);
