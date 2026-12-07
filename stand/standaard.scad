// Table stand for the ESP32-2432S024R (2.4" CYD), landscape, leaning back.
// The board hangs on four pins through its mounting holes and rests against
// the standoffs by its own weight: no screws. The middle of the back stays open
// (BOOT/RST at the top edge), the bottom edge floats above the table (CN1, P3, SD).
// Measured from photos with a ruler: check hole spacing with the fit test first.
//
// Print: standing on its feet as exported, no supports. The pins point 20 degrees up:
// their underside sags a little, which the 0.6 mm play absorbs.

/* [Board] */
board_l   = 74.5;   // printed circuit board, long side
board_h   = 43.5;   // short side
pcb_t     = 1.6;
hole_dx   = 67.8;   // hole centre spacing, long side
hole_dy   = 36.5;   // short side
hole_d    = 3.1;

/* [Stand] */
angle     = 20;     // leaning back from vertical
lift      = 14;     // bottom edge of the board above the table
standoff  = 8;      // clearance behind the board (tallest part on the back ~6 mm)
pad_d     = 5;      // standoff diameter
pad_shift = 0.8;    // standoffs shifted toward the board corner (CN1 sits close to one hole)
pin_d     = 2.5;    // pin through the hole (0.6 mm play)
pin_len   = 2.8;    // through the 1.6 mm board, 1.2 mm sticking out
bar_w     = 9;      // width of each upright
bar_t     = 4;      // thickness of each upright
foot_back = 30;     // feet reach this far behind the bottom edge
foot_t    = 4;
r         = 1.5;    // edge rounding

part = "standaard"; // [standaard, pastest]
$fn = 40;

hx = [(board_l - hole_dx) / 2, (board_l + hole_dx) / 2];
hy = [(board_h - hole_dy) / 2, (board_h + hole_dy) / 2];

// rounded box from corner a to corner b
module rbox(a, b) {
  hull() for (x = [a[0] + r, b[0] - r], y = [a[1] + r, b[1] - r], z = [a[2] + r, b[2] - r])
    translate([x, y, z]) sphere(r);
}

// Board frame: x along the board, y up the board, z out of the front; back of PCB at z = 0.
module standoffs() {
  for (i = [0, 1], j = [0, 1]) {
    c = [hx[i], hy[j]];
    d = [i ? pad_shift : -pad_shift, j ? pad_shift : -pad_shift];
    // the slanted underside makes the standoff printable upright
    hull() {
      translate([c[0] + d[0], c[1] + d[1], -0.01]) cylinder(d = pad_d, h = 0.01);
      translate([c[0] + d[0], c[1] + d[1] - standoff, -standoff - 0.5]) cylinder(d = pad_d, h = 0.01);
      translate([c[0] + d[0], c[1] + d[1], -standoff - 0.5]) cylinder(d = pad_d, h = 0.01);
    }
    translate([c[0], c[1], -0.02]) cylinder(d = pin_d, h = pin_len);
    translate([c[0], c[1], pin_len - 0.02]) cylinder(d1 = pin_d, d2 = pin_d - 0.8, h = 0.4);  // lead-in
  }
}
module bar(i) {
  x = hx[i];
  rbox([x - bar_w / 2, -10, -standoff - bar_t], [x + bar_w / 2, board_h + 2, -standoff + 0.5]);
}
// board frame -> world: z up, board faces -y, tilted back by angle, bottom edge at height lift
module place() { translate([0, 0, lift]) rotate([90 - angle, 0, 0]) children(); }

// footprint on the table under one upright
module foot(i) {
  x = hx[i];
  rbox([x - bar_w / 2, -20, 0], [x + bar_w / 2, foot_back, foot_t]);
}

// everything except the standoffs stays behind this plane, clear of the board and its connectors
module behind() { place() translate([-100, -200, -300]) cube([300, 500, 300 - standoff + 0.5]); }

module stand() {
  intersection() {
    union() {
      for (i = [0, 1]) hull() { place() bar(i); foot(i); }   // two cheeks
      // a sloping wall from behind the bottom edge down to the table joins the cheeks
      hull() for (i = [0, 1]) {
        x = hx[i];
        place() rbox([x - bar_w / 2, -10, -standoff - bar_t], [x + bar_w / 2, 4, -standoff + 0.5]);
        rbox([x - bar_w / 2, -20, 0], [x + bar_w / 2, foot_back, foot_t]);   // flat on the table
      }
    }
    behind();
    translate([-100, -100, 0]) cube([300, 300, 200]);   // nothing below the table
  }
  place() standoffs();
}

// flat plate with the four pins: print in 10 minutes and check the hole spacing
module fit_test() {
  difference() {
    rbox([hx[0] - 5, hy[0] - 5, 0], [hx[1] + 5, hy[1] + 5, 2]);
    translate([hx[0] + 6, hy[0] + 6, -1]) cube([hx[1] - hx[0] - 12, hy[1] - hy[0] - 12, 4]);
  }
  for (i = [0, 1], j = [0, 1]) translate([hx[i], hy[j], 1.9]) {
    cylinder(d = pin_d, h = pin_len + 0.1);
    translate([0, 0, pin_len]) cylinder(d1 = pin_d, d2 = pin_d - 0.8, h = 0.4);
  }
}

if (part == "standaard") stand(); else if (part == "pastest") fit_test();
