// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Holder for the 0.91" 128x32 OLED (Adafruit 4440). top_lid.scad uses its modules; opened on its own, this file shows
// a test piece: the holder in a piece of case wall.
//
// The display is pushed in from the inside of the case, glass first. Four pins go through the board's corner holes
// and keep it from moving sideways; the standoffs under them keep the glass just off the wall. A spring bar on each
// long side bends outward while the board is pushed in and then hooks over the board's back side.
//
// The spring bars are held at both ends instead of standing on the wall like the switch holder's arms: an arm
// standing on the wall could only be about 3 mm long (the board's back is that close to the wall) and would break
// when bent. A bar held at both ends is 20 mm long, so the same 0.5 mm of bending stretches the plastic far less.
//
// Coordinates in mm: x = long side of the board, y = short side, z = through the wall.
// z = 0 is the outside surface of the case, z grows towards the inside. Everything is centred on the board.
// OpenSCAD looks from the inside (the board's back): from there the flex cable is on the left (x = 0 end) and the
// STEMMA QT connector on the right. Seen from the outside it is the other way round.
//
// The display shown in transparent grey is only a preview (% modifier): it is not part of the exported STL.

include <case_common.scad>

/* [Display board (Adafruit 4440, measured from Adafruit's CAD model)] */
pcb_length = 33.02;  // x
pcb_width = 21.59;   // y
pcb_thickness = 1.6;
hole_diameter = 2.5;
hole_inset = 2.54;  // hole centres from the board edges; also the corner radius
// Glass and the part that shows text (active area), measured from the board's corner at the flex cable end.
glass_x = 2.26;
glass_y = 5.10;
glass_length = 30;
glass_width = 11.5;
// From the board's front face to the glass's front face. CAD model: 0.96, datasheet: 1.45. Measure board + glass
// and subtract 1.6; a too large value only leaves a bigger gap, a too small one presses the glass against the wall.
glass_height = 1.5;
active_x = 7.77;
active_y = 8.91;
active_length = 22.38;
active_width = 5.58;

/* [Test piece] */
wall_length = 45;  // the wall thickness is wall_thickness from case_common.scad
wall_width = 35;

/* [Window] */
// The window is this much larger than the active area on each side. Above 1 it shows the glass's edge.
window_margin = 0.5;
// On the outside surface the window is this much larger again on each side, so the wall does not hide the
// outer pixels when looking at an angle.
window_bevel = 1.0;

/* [Holder] */
glass_gap = 0.2;          // between glass and wall, so the glass is never pressed
clearance = 0.2;          // play between the board's long edges and the spring bars
standoff_diameter = 4.0;  // must stay clear of the glass (0.45 mm with 4.0)
pin_diameter = 2.2;       // the holes are 2.5
pin_chamfer = 0.4;        // pointed tip so the board finds the pins
bar_thickness = 1.2;      // 3 lines of a 0.4 mm nozzle
bar_span = 20;            // free length of the bar between its posts
bar_gap = 1.0;            // under the bar, so it can bend and does not fuse to the wall while printing
post_length = 2;          // x
post_thickness = 2.4;     // y
hook_width = 6;           // x
hook_depth = 0.5;         // how far the hook reaches over the board's back side
hook_flat = 0.3;          // height of the hook's straight part
hook_ramp = 1.0;          // height of the slope that pushes the bar outward while the board is pushed in
latch_gap = 0.1;          // play between the board's back side and the hook

/* [Hidden] */
pcb_front_z = wall_thickness + glass_gap + glass_height;
pcb_back_z = pcb_front_z + pcb_thickness;
hook_z = pcb_back_z + latch_gap;  // underside of the hook
bar_top_z = hook_z + hook_flat + hook_ramp;
hook_reach = clearance + hook_depth;  // from the bar's inner face to the hook's tip
hole_positions = [
  [hole_inset, hole_inset],
  [pcb_length - hole_inset, hole_inset],
  [hole_inset, pcb_width - hole_inset],
  [pcb_length - hole_inset, pcb_width - hole_inset],
];

test_piece();
% display_dummy();

// Centre of the active area (the part that shows text), relative to the board's centre. top_lid.scad uses it to
// centre the text on the lid.
function active_area_centre() = [active_x + active_length / 2 - pcb_length / 2,
                                 active_y + active_width / 2 - pcb_width / 2];

// Wall piece with window, standoffs, pins and spring bars, for a test print.
module test_piece() {
  difference() {
    translate([-wall_length / 2, -wall_width / 2, 0]) cube([wall_length, wall_width, wall_thickness]);
    display_window();
  }
  display_mount();
}

// Standoffs with pins and the two spring bars, standing on the wall's inner face.
module display_mount() {
  from_board_corner() for (p = hole_positions) translate(p) standoff_with_pin();
  spring_bar();
  mirror([0, 1, 0]) spring_bar();
}

// Places children in the board's own coordinates (origin at the corner at the flex cable end), as measured.
module from_board_corner() {
  translate([-pcb_length / 2, -pcb_width / 2, 0]) children();
}

// Opening in the wall over the active area; wider on the outside (bevel). Subtracted from the wall.
module display_window() {
  length = active_length + 2 * window_margin;
  width = active_width + 2 * window_margin;
  from_board_corner() translate([active_x + active_length / 2, active_y + active_width / 2, 0]) hull() {
    translate([0, 0, wall_thickness + 0.5]) cube([length, width, 1], center = true);
    translate([0, 0, -0.5]) cube([length + 2 * window_bevel, width + 2 * window_bevel, 1], center = true);
  }
}

// Standoff the board rests on, with a pin that goes through the board's hole.
module standoff_with_pin() {
  translate([0, 0, wall_thickness - eps]) cylinder(d = standoff_diameter, h = pcb_front_z - wall_thickness + eps);
  translate([0, 0, pcb_front_z - eps]) cylinder(d = pin_diameter, h = pcb_thickness - pin_chamfer + eps);
  translate([0, 0, pcb_back_z - pin_chamfer])
    cylinder(d1 = pin_diameter, d2 = pin_diameter - 2 * pin_chamfer, h = pin_chamfer);
}

// Spring bar on the -y side: held by a post at each end, with a gap under it, and a hook in the middle. The hook's
// flat underside holds the board; the slope above it pushes the bar outward when the board is pushed in.
module spring_bar() {
  inner_y = -pcb_width / 2 - clearance;
  translate([-bar_span / 2 - eps, inner_y - bar_thickness, wall_thickness + bar_gap])
    cube([bar_span + 2 * eps, bar_thickness, bar_top_z - wall_thickness - bar_gap]);
  for (side = [-1, 1]) {
    translate([side * (bar_span + post_length) / 2 - post_length / 2, inner_y - post_thickness, wall_thickness - eps])
      cube([post_length, post_thickness, bar_top_z - wall_thickness + eps]);
  }
  // The profile is drawn with u = towards the board (+y) and v = z, then turned so it runs along x.
  translate([0, inner_y, 0]) rotate([90, 0, 90]) linear_extrude(height = hook_width, center = true) polygon([
    [-bar_thickness, hook_z],
    [hook_reach, hook_z],
    [hook_reach, hook_z + hook_flat],
    [0, bar_top_z],
    [-bar_thickness, bar_top_z],
  ]);
}

// The display in its final position, for checking the fit in the preview. Flex cable and STEMMA QT connector sizes
// are from Adafruit's CAD model and only shown here; the connector's plug and cable need room beyond the board edge.
module display_dummy() {
  from_board_corner() {
    translate([0, 0, pcb_front_z]) difference() {
      hull() for (p = hole_positions) translate(p) cylinder(r = hole_inset, h = pcb_thickness);
      for (p = hole_positions) translate(p) translate([0, 0, -1]) cylinder(d = hole_diameter, h = pcb_thickness + 2);
    }
    translate([glass_x, glass_y, pcb_front_z - glass_height]) cube([glass_length, glass_width, glass_height]);
    // Flex cable wrapping around the board edge at x = 0.
    translate([-1.06, 5.75, pcb_front_z - 0.39]) cube([1.06, 8, pcb_thickness + 0.55]);
    // STEMMA QT connector on the back side.
    translate([27.88, 8.05, pcb_back_z]) cube([4.95, 6, 2.96]);
  }
}
