// =====================================================================
// IR Remote Security Lock
// Box + hinged lid + servo latch tower + sliding bolt
//
// Made for makerspace FDM printers (Bambu Lab P1S / X1C,
// 256 x 256 x 256 mm, also fits the Raise3D Pro3 Plus). PLA, 0.4 mm nozzle.
// Every part prints with NO supports in the orientation it is exported in.
//
// Export one part at a time:
//   openscad -D 'PART="box"'   -o box.stl   ir_lock.scad
//   PART = "box" | "lid" | "tower" | "bolt" | "assembly" (preview only)
//
// Hardware: 2x M3x30 bolt + nut (hinge pins), 2x M3x12 + nut (tower to
// front wall), SG90/MG90S servo + its screws, 1x M2x8 screw + nut (pin on
// the servo horn), 4x M2.5/M3 self-tapping screws for the perfboard.
// =====================================================================

PART = "assembly";
$fn = 48;

// ---------------- MEASURE THESE ON YOUR PARTS ----------------
// Servo (SG90 defaults, MG90S is the same size)
servo_L        = 22.8;   // body length
servo_W        = 12.2;   // body width
servo_shaft_end= 5.9;    // shaft center to the near end of the body
servo_tab_hole = 27.8;   // distance between the two tab screw holes
horn_top_above_shelf = 13.0; // top of tabs -> top of the horn (with horn on)
pin_radius     = 14.0;   // horn hole you put the M2 pin in (from shaft center)

// OLED 0.96" SSD1306
oled_win_w = 25;  oled_win_h = 14;   // window, a bit smaller than the glass

// PIC board: Viva 5.4, measured from a tape-measure photo: 100 x 100 mm,
// 4 corner holes about 3.2 mm across, 5 mm in from each edge.
// Board sits with its DC jack against the front wall (left end, there's a hole
// for the plug) and its ICSP header edge facing the latch side (+x).
pcb_x = 100; pcb_y = 100; pcb_hole_inset = 5; pcb_hole_d = 2.5;  // 2.5 = M3 self-tapping
standoff_h = 6;
pcb_x0 = 2.4 + 1.5;   // board edge nearest the left wall
pcb_y0 = 2.4 + 12;    // board edge nearest the front wall: 12 mm gap for the OLED/LED/IR parts
jack_from_end = 17.5; // board's DC jack: centre, measured from the board's left end (x)
jack_h = 6.5;         // jack centre above the board's top face
usb_from_end = 40.5;  // ATmega USB module's micro-USB socket centre, from the board's left end (x)

// MPLAB Snap (PG164100), 35 mm wide, plugged into the board's ICSP header and
// lying flat, sticking out past the board edge toward the right wall.
snap_w = 35; snap_out = 57;   // width, how far it sticks out past the board edge (incl. USB socket)
snap_yc_on_board = 80.7;      // Snap centre line, measured along that board edge from the front corner
snap_z0 = 2.4 + standoff_h;   // underside of the Snap (level with the board's underside)
stack_h = 15;                 // board + parts and Snap: treated as one 15 mm tall block 

dc_hole_d  = 12;     // hole for the plug into the board's own DC jack
led_d      = 5.2;    // 5 mm LEDs
ir_d       = 6.5;    // IR receiver dome
clr        = 0.3;    // clearance for sliding fits
// --------------------------------------------------------------

// Box
// Hidden floor: ALL the electronics, the latch tower included, live under a
// drop-in floor panel. Only the lid's long catch comes down through a slot in
// the floor to reach the bolt, so everything above the floor is clean storage.
lift = 0;                     // tower stands on the box floor
tower_dy = 20;                // tower is set back from the front wall, so the long
                              // catch has room to swing forward as the lid opens
ty = 2.4 + tower_dy;          // y of the tower's back plate (it screws to a mount wall there)
deck_t = 3;                   // floor panel thickness
deck_z0 = 52.5;               // underside of the floor panel (tower top is at 51)
deck_top = deck_z0 + deck_t;
slot_y0 = 16;                 // catch slot in the floor: front edge (covers the catch's swing)
W = 177; D = 118; H = 105;   // outside size
t = 2.4;                      // wall + floor
lid_t = 3;                    // lid plate
lip_h = 4; lip_t = 1.6; lip_clr = 0.4;

// Hinge
hk_r = 4; hk_len = 8; hk_gap = 0.6; pin_d = 3.4;
hinge_y = D + 5;               // pin axis
hinge_z = H + lid_t - hk_r;    // knuckle tops flush with the lid top
hinge_xs = [32, W - 32];

// Latch tower (placed against the inside of the front wall)
X0 = 107;                      // tower left edge, box coords (right of the board)
Lt = 56;                       // tower length (x)
bp_t = 6;                      // back plate thickness
yb0 = ty + bp_t + 0.4;         // bolt front face (y)
bolt_w = 12; bolt_h = 5.8; bolt_L = 40;
zb0 = 43.2 + lift;             // bolt bottom (z)
fl_t = 1.6;                    // channel floor/roof
travel = 2 * pin_radius * sin(45);           // ~19.8 mm for 90 deg swing
ys = yb0 + bolt_w/2 + 0.85 * pin_radius;     // servo shaft y
xs = X0 + Lt/2;                              // servo shaft x
shelf_top = zb0 - fl_t - 0.6 - horn_top_above_shelf - (0.2);
shelf_t = 2.5;
shelf_y1 = ys - servo_shaft_end + servo_L + 8;  // shelf back edge
// pin y range (horn pointing at the wall, +-45 deg)
pin_y_min = ys - pin_radius;  pin_y_max = ys - pin_radius * cos(45);

// Catch on the lid
catch_x0 = X0 + Lt + 1.5;  catch_xt = 5;
catch_y0 = yb0 - 3.3;   catch_y1 = yb0 + bolt_w + 4.5;
catch_z0 = 38 + lift;
tip_locked = catch_x0 + catch_xt + 3;          // bolt tip when locked
bolt_rear_locked = tip_locked - bolt_L;
slot_x = (xs + travel/2) - bolt_rear_locked;   // slot pos from bolt rear

// ======================= BOX =======================
module box() {
    difference() {
        union() {
            difference() {
                cube([W, D, H]);
                translate([t, t, t]) cube([W - 2*t, D - 2*t, H]);
            }
            // perfboard standoffs
            for (p = pcb_holes()) translate([p[0], p[1], 0])
                cylinder(d = 6.5, h = t + standoff_h);
            snap_rest();
            deck_supports();
            // hinge knuckles (outer pair of each hinge)
            for (c = hinge_xs) for (s = [-1, 1])
                translate([c + s*(hk_len/2 + hk_gap + hk_len/2) - hk_len/2, 0, 0])
                    box_knuckle();
        }
        // standoff screw holes
        for (p = pcb_holes()) translate([p[0], p[1], t]) cylinder(d = pcb_hole_d, h = 10);
        // hinge pin holes
        for (c = hinge_xs) translate([c - 20, hinge_y, hinge_z])
            rotate([0, 90, 0]) cylinder(d = pin_d, h = 40);
        // ---- front wall ----
        // all under the hidden floor, in the 12 mm gap in front of the board
        oled_cx = 78; oled_cz = 25;
        translate([oled_cx - oled_win_w/2, -1, oled_cz - oled_win_h/2])
            cube([oled_win_w, t + 2, oled_win_h]);
        for (x = [100, 120])                          // green / red LED
            translate([x, -1, oled_cz]) rotate([-90, 0, 0]) cylinder(d = led_d, h = t + 2);
        translate([140, -1, oled_cz]) rotate([-90, 0, 0]) cylinder(d = ir_d, h = t + 2);
        // plug for the board's own DC jack
        translate([pcb_x0 + jack_from_end, -1, t + standoff_h + 1.6 + jack_h])
            rotate([-90, 0, 0]) cylinder(d = dc_hole_d, h = t + 2);
        // slot for the ATmega's micro-USB cable (USB module on the board's front edge)
        hull() for (dz = [0, 6]) translate([pcb_x0 + usb_from_end, -1, snap_z0 + 3.5 + dz])
            rotate([-90, 0, 0]) translate([-7 + 4, 0, 0]) hull() { cylinder(r = 4, h = t + 2); translate([6, 0, 0]) cylinder(r = 4, h = t + 2); }
        // ---- right wall: Snap USB hole, plug the cable in with the lid closed ----
        translate([W - t - 1, snap_yc - 8, snap_z0 - 1]) cube([t + 2, 16, stack_h + 2]);
        // spare wire slot (servo/IR/buzzer wires to the outside if needed)
        translate([W - t - 1, 60, t + 2]) cube([t + 2, 12, 7]);
    }
}

function pcb_holes() = let(x0 = pcb_x0, y0 = pcb_y0) [
    [x0 + pcb_hole_inset,         y0 + pcb_hole_inset],
    [x0 + pcb_x - pcb_hole_inset, y0 + pcb_hole_inset],
    [x0 + pcb_hole_inset,         y0 + pcb_y - pcb_hole_inset],
    [x0 + pcb_x - pcb_hole_inset, y0 + pcb_y - pcb_hole_inset]];

// ---- Snap rest: a pad under the Snap's far end, with side guides ----
snap_yc = pcb_y0 + snap_yc_on_board;     // Snap centre line (y)
snap_x1 = pcb_x0 + pcb_x + snap_out;     // Snap's far (USB) end
module snap_rest() {
    translate([snap_x1 - 14, snap_yc - snap_w/2, t - 0.01]) cube([12, snap_w, snap_z0 - t]);
    for (s = [-1, 1])
        translate([snap_x1 - 14, snap_yc + s*(snap_w/2 + 0.6) - (s < 0 ? 2 : 0), t - 0.01])
            cube([12, 2, snap_z0 - t + 4]);
}

// ---- hidden floor: supports printed into the box, and the panel itself ----
module ledge(p, len, dir) {   // 3 mm ledge with a 45 degree underside, p = start on the wall
    // dir 0: on left wall (+x), 1: right wall (-x), 2: back wall (-y), 3: front wall (+y)
    a = [0, 180, 270, 90][dir];
    translate(p) rotate([0, 0, a]) hull() {
        translate([0, 0, deck_z0 - 1]) cube([3, len, 1]);
        translate([0, 0, deck_z0 - 4]) cube([0.01, len, 1]);
    }
}
module deck_supports() {
    ledge([t, t, 0], D - 2*t, 0);                 // left wall
    ledge([W - t, D - t, 0], D - 2*t - 50, 1);    // right wall (stops short of the catch)
    ledge([t, D - t, 0], W - 2*t, 2);             // back wall
    ledge([X0 + Lt - 4, t, 0], X0 + Lt - 4 - t, 3);   // front wall (stops short of the catch)
    // mount wall for the latch tower, tied to the front wall by 2 ribs
    difference() {
        union() {
            translate([X0, ty - 2.4, t - 0.01]) cube([Lt, 2.4, 32]);
            for (x = [X0, X0 + Lt - 2.4]) translate([x, t - 0.01, t - 0.01]) cube([2.4, tower_dy - 2.39, 32]);
        }
        for (x = tower_bolt_xs()) translate([x, ty - 3.4, 15]) rotate([-90, 0, 0]) cylinder(d = 3.4, h = 4.4);
    }
}
module deck() {
    difference() {
        translate([t + 0.4, t + 0.4, deck_z0]) cube([W - 2*t - 0.8, D - 2*t - 0.8, deck_t]);
        // slot the lid's catch comes down through (long, because the catch swings forward)
        translate([catch_x0 - 1.5, slot_y0, deck_z0 - 1]) cube([catch_xt + 3, catch_y1 + 1.5 - slot_y0, deck_t + 2]);
        // finger holes to lift it out
        for (x = [40, W - 60]) translate([x, D - 25, deck_z0 - 1]) cylinder(d = 22, h = deck_t + 2);
    }
}
module print_deck() { translate([-t, -t, -deck_z0]) deck(); }

function tower_bolt_xs() = [X0 + 8, X0 + Lt - 8];

module box_knuckle() {
    // disc on the pin axis, hulled down to the back wall at 45 deg
    hull() {
        translate([0, hinge_y, hinge_z]) rotate([0, 90, 0]) cylinder(r = hk_r, h = hk_len);
        translate([0, D - 0.01, hinge_z - hk_r - (hinge_y - D)])
            cube([hk_len, 0.01, (hinge_y - D) + 2]);
    }
}

// ======================= LID (assembled position) =======================
module lid() {
    iw = W - 2*t - 2*lip_clr; id = D - 2*t - 2*lip_clr;
    difference() {
        union() {
            translate([0, 0, H]) cube([W, D, lid_t]);
            // lip that drops inside the walls
            translate([t + lip_clr, t + lip_clr, H - lip_h])
                difference() {
                    cube([iw, id, lip_h]);
                    translate([lip_t, lip_t, -1]) cube([iw - 2*lip_t, id - 2*lip_t, lip_h + 2]);
                }
            // middle knuckle of each hinge
            for (c = hinge_xs) hull() {
                translate([c - hk_len/2, hinge_y, hinge_z]) rotate([0, 90, 0])
                    cylinder(r = hk_r, h = hk_len);
                translate([c - hk_len/2, D - 0.01, H]) cube([hk_len, 0.01, lid_t]);  // stays above the back wall
            }
            // catch tab for the bolt
            translate([catch_x0, catch_y0, catch_z0])
                cube([catch_xt, catch_y1 - catch_y0, H - catch_z0 + 0.01]);
            // gusset at the root of the long catch
            hull() {
                translate([catch_x0, catch_y1 - 0.01, H - 30]) cube([catch_xt, 0.01, 30]);
                translate([catch_x0, catch_y1, H - 0.5]) cube([catch_xt, 18, 0.5]);
            }
            // finger tab on the front edge
            translate([W/2 - 15, -6, H]) cube([30, 6.01, lid_t]);
        }
        for (c = hinge_xs) translate([c - 20, hinge_y, hinge_z])
            rotate([0, 90, 0]) cylinder(d = pin_d, h = 40);
        // bevel the bottom-front of the catch so it clears the front wall as the lid swings up
        translate([catch_x0 - 1, 0, 0]) rotate([90, 0, 90]) linear_extrude(catch_xt + 2)
            polygon([[catch_y0 - 1, catch_z0 - 1], [catch_y0 + 2.6, catch_z0 - 1],
                     [catch_y0 + 2.5, catch_z0], [catch_y0, catch_z0 + 9], [catch_y0 - 1, catch_z0 + 9]]);
        // bolt hole in the catch (bolt + 0.5 each side)
        translate([catch_x0 - 1, yb0 - 0.5, zb0 - 0.5])
            cube([catch_xt + 2, bolt_w + 1, bolt_h + 1]);
    }
}

// ======================= LATCH TOWER (assembled position) =======================
module tower() {
    y_chan_front = yb0 + bolt_w + 0.4;       // channel front wall inner face
    z_floor = zb0 - 0.2 - fl_t;               // floor bottom
    z_roof  = zb0 + bolt_h + 0.4;             // roof bottom
    // window over the pin sweep
    win_x0 = xs - travel/2 - 2.5; win_x1 = xs + travel/2 + 2.5;
    win_y0 = pin_y_min - 1.5; win_y1 = pin_y_max + 1.5;
    sx0 = xs - servo_W/2 - clr; sy0 = ys - servo_shaft_end - clr;

    difference() {
        union() {
            // back plate (glued / bolted to the front wall)
            translate([X0, ty, t + lift]) cube([Lt, bp_t, z_roof + fl_t - t - lift]);
            // two side walls from the floor to the channel
            for (x = [X0, X0 + Lt - 3])
                translate([x, ty, t + lift]) cube([3, shelf_y1 - ty, z_floor + fl_t - t - lift]);
            // servo shelf
            translate([X0, ty, shelf_top - shelf_t]) cube([Lt, shelf_y1 - ty, shelf_t]);
            // channel floor, front wall, roof
            translate([X0, ty + bp_t, z_floor]) cube([Lt, y_chan_front + 2 - (ty + bp_t), fl_t]);
            translate([X0, y_chan_front, z_floor]) cube([Lt, 2, z_roof + fl_t - z_floor]);
            translate([X0, ty + bp_t, z_roof]) cube([Lt, y_chan_front + 2 - (ty + bp_t), fl_t]);
        }
        // servo body cutout + tab screw holes
        translate([sx0, sy0, shelf_top - shelf_t - 1]) cube([servo_W + 2*clr, servo_L + 2*clr, shelf_t + 2]);
        sc = ys - servo_shaft_end + servo_L/2;
        for (s = [-1, 1]) translate([xs, sc + s*servo_tab_hole/2, shelf_top - 10])
            cylinder(d = 1.8, h = 11);
        // pin sweep windows in floor and roof
        translate([win_x0, win_y0, z_floor - 1]) cube([win_x1 - win_x0, win_y1 - win_y0, fl_t + 2]);
        translate([win_x0, win_y0, z_roof - 1]) cube([win_x1 - win_x0, win_y1 - win_y0, fl_t + 2]);
        // M3 holes through the back plate (line up with the front wall)
        for (x = tower_bolt_xs()) translate([x, ty - 1, 15 + lift]) rotate([-90, 0, 0])
            cylinder(d = 3.4, h = bp_t + 2);
        // servo wire notch in the shelf
        translate([xs - 3, ys - servo_shaft_end + servo_L, shelf_top - shelf_t - 1]) cube([6, 6, shelf_t + 2]);
    }
}

// ======================= BOLT (assembled, locked position) =======================
module bolt() {
    translate([bolt_rear_locked, yb0, zb0]) difference() {
        hull() {   // chamfered tip
            cube([bolt_L - 1.5, bolt_w, bolt_h]);
            translate([bolt_L - 1.5, 1, 1]) cube([1.5, bolt_w - 2, bolt_h - 2]);
        }
        // slot for the horn pin (runs across the bolt)
        translate([slot_x - 1.3, (pin_y_min - 1.3) - yb0, -1])
            cube([2.6, (pin_y_max - pin_y_min) + 2.6, bolt_h + 2]);
    }
}

// ======================= print orientation =======================
module print_box()   { box(); }
// Lid prints top face down. Use a 180 deg ROTATION, not mirror(): a mirrored lid
// comes out left/right swapped, so its catch lands over the board instead of the
// bolt (that's what happened to the first lid print, fixed in v6).
module print_lid()   { translate([0, D, H + lid_t]) rotate([180, 0, 0]) lid(); }
module print_tower() { rotate([90, 0, 0]) translate([-X0, -ty, -lift]) tower(); }   // back plate on bed
module print_bolt()  { translate([-bolt_rear_locked, -yb0, -zb0]) bolt(); }

module servo_ghost() {
    sc_y = ys - servo_shaft_end;
    color("royalblue", 0.6) {
        translate([xs - servo_W/2, sc_y, shelf_top - 16]) cube([servo_W, servo_L, 16 + 4.5]);
        translate([xs - servo_W/2, sc_y - 4.75, shelf_top]) cube([servo_W, servo_L + 9.5, 2.5]);
        translate([xs, ys, shelf_top]) cylinder(d = 5, h = horn_top_above_shelf);
        hull() {   // horn at the locked angle
            translate([xs, ys, shelf_top + horn_top_above_shelf - 1.5]) cylinder(d = 7, h = 1.5);
            translate([xs + pin_radius*sin(45), ys - pin_radius*cos(45), shelf_top + horn_top_above_shelf - 1.5])
                cylinder(d = 4, h = 1.5);
        }
        translate([xs + pin_radius*sin(45), ys - pin_radius*cos(45), shelf_top + horn_top_above_shelf])
            cylinder(d = 2, h = 6.5);
    }
}

if (PART == "box")   print_box();
if (PART == "lid")   print_lid();
if (PART == "tower") print_tower();
if (PART == "bolt")  print_bolt();
if (PART == "deck")  print_deck();
if (PART == "assembly") {
    color("lightgray") box();
    color("orange", 0.8) lid();
    color("seagreen") tower();
    color("crimson") bolt();
    servo_ghost();
}
