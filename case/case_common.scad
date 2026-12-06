// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Settings and parts shared by all case files. Every other .scad file in this folder includes this file, so a number
// changed here changes all parts at once and they keep fitting each other. This file draws nothing by itself.
//
// The case has three printed parts: the box (four walls, open at top and bottom), the bottom lid (holds the
// Feather) and the top lid (holds the display). Each lid has four snap hooks, two on the front side and two on the
// back side. To close the case, push the lid straight on: the slope on each hook's nose meets the wall's edge and
// bends the hook inward, until the nose clicks into its square hole in the wall. To open it, push the two noses on
// one side inward with the thumbs and let that side of the lid drop; the lid then turns about its other edge, which
// pulls the other two noses out of their holes. Pushing all four noses in at once works too.
//
// Assembly coordinates in mm (used for everything that concerns the box):
//   x = 0 .. inner_length: left (USB-C) to right (USB-A) wall, inner faces
//   y = 0 .. inner_depth:  front to back wall, inner faces
//   z = 0 .. inner_height: inner face of the bottom lid to inner face of the top lid
// Lid coordinates: like assembly coordinates, but the lid's outside surface is at z = 0 and its inner face at
// z = wall_thickness (print orientation, outside on the print bed). In the assembly the top lid is turned over.
//
// OpenSCAD's Customizer only shows the settings of the file that is open, so change these settings here, in the
// editor.

/* [Case] */
wall_thickness = 2;  // walls and lids
inner_length = 60;   // x
inner_depth = 45;    // y
inner_height = 40;   // z
// Play between parts that fit into each other (lid fence and hooks inside the box walls, noses in their holes).
fit_clearance = 0.2;

/* [Lid fence] */
// Rim on the inner side of each lid that fits inside the box walls and centres the lid.
fence_width = 1;
fence_height = 1;

/* [Snap hooks (two on the front and two on the back of each lid)] */
// Distance of each hook's middle from the case's centre line (x). The two lids' hooks overlap in height, so they sit
// at different places: the bottom lid's between the board's posts, the top lid's beside the battery.
bottom_snap_x = 12;
top_snap_x = 24;
snap_width = 7;  // x
// y. Closing bends each hook inward by 1.8 mm, opening by about 2 mm. With 1 mm thickness and 15 mm length that
// stretches the plastic by about 1.3 %; PETG takes that, also across the printed layers.
snap_thickness = 1;
snap_length = 15;       // from the lid's inner face to the nose's underside: the part that bends
snap_hole = 7;          // square hole in the wall (x and z), big enough to push the nose in with a thumb
snap_nose_depth = 2;    // how far the nose reaches out, into the hole; the top of the nose is a 45 degree slope
snap_slit = 0.5;        // gap in the fence on each side of the hook
// Play between the nose's underside and the hole's lower edge. While a lid swings open (see above), the far noses
// dip by up to 0.13 mm on their way out of the holes; 0.1 mm play would catch them.
snap_latch_gap = 0.2;

/* [Feather (Adafruit 5723, measured from Adafruit's CAD model)] */
feather_length = 50.8;  // x
feather_width = 22.86;  // y
feather_thickness = 1.57;
feather_hole_diameter = 2.5;
// Mounting hole centres, from the board's front left corner (USB-C end).
feather_holes = [[2.54, 2.54], [48.26, 2.54], [2.54, 20.32], [48.26, 20.32]];
usb_c_overhang = 1.18;  // how far the USB-C socket reaches past the board edge
usb_a_overhang = 3.48;  // how far the USB-A socket reaches past the board edge
// Middle of each socket's opening: y from the board's front edge, z above the board's underside.
usb_c_middle = [11.43, 2.67];
usb_a_middle = [11.41, 5.03];

/* [Board position] */
board_lift = 6;  // from the bottom lid's inner face to the board's underside (soldered pins need 2 mm)
// From the front wall's inner face to the board's front edge: keeps the front hooks clear of the board and its
// posts, and leaves room for the battery in front of the back hooks.
board_front_y = 3.2;

/* [USB openings in the side walls] */
usb_c_hole = [15, 10];  // y, z; centred on the socket
usb_a_hole = [20, 10];

/* [Hidden] */
eps = 0.01;  // small overlap so that touching parts merge cleanly
$fn = 48;

// Both sockets end the same distance behind the inner wall faces.
board_x = (inner_length - (usb_c_overhang + feather_length + usb_a_overhang)) / 2 + usb_c_overhang;
snap_nose_size = snap_hole - 2 * fit_clearance;  // width and height of the nose

// Lid without the parts that differ between the two lids: plate, fence, snap hooks. snap_x is the distance of each
// hook from the centre line (bottom_snap_x or top_snap_x). Lid coordinates.
module lid_base(snap_x) {
  translate([-wall_thickness, -wall_thickness, 0])
    cube([inner_length + 2 * wall_thickness, inner_depth + 2 * wall_thickness, wall_thickness]);
  translate([0, 0, wall_thickness]) {
    fence(snap_x);
    for (side = [-1, 1]) {
      translate([inner_length / 2 + side * snap_x, inner_depth - fit_clearance, 0]) snap_hook();
      translate([inner_length / 2 + side * snap_x, fit_clearance, 0]) mirror([0, 1, 0]) snap_hook();
    }
  }
}

// Rim just inside the box walls, with a gap around each snap hook so the hook can bend.
module fence(snap_x) {
  outer = [inner_length - 2 * fit_clearance, inner_depth - 2 * fit_clearance];
  gap = snap_width + 2 * snap_slit;
  difference() {
    translate([fit_clearance, fit_clearance, -eps]) cube([outer.x, outer.y, fence_height + eps]);
    translate([fit_clearance + fence_width, fit_clearance + fence_width, -1])
      cube([outer.x - 2 * fence_width, outer.y - 2 * fence_width, fence_height + 2]);
    for (side = [-1, 1], y = [-1, inner_depth - fence_width - 1])
      translate([inner_length / 2 + side * snap_x - gap / 2, y, -1]) cube([gap, fence_width + 2, fence_height + 2]);
  }
}

// Snap hook for the back wall, standing on the lid's inner face (z = 0) with its outer face at y = 0, centred on
// x = 0 (the front hooks are mirrored). The nose's flat underside holds the lid; the 45 degree slope on its top meets
// the wall's lower edge first and pushes the hook inward while the lid is pushed on.
module snap_hook() {
  nose_top = snap_length + snap_nose_size;
  translate([-snap_width / 2, -snap_thickness, -eps]) cube([snap_width, snap_thickness, nose_top + eps]);
  // The nose's profile is drawn with u = outward (+y) and v = z, then turned so it runs along x.
  rotate([90, 0, 90]) linear_extrude(height = snap_nose_size, center = true) polygon([
    [-eps, snap_length],
    [snap_nose_depth, snap_length],
    [snap_nose_depth, nose_top - snap_nose_depth],
    [-eps, nose_top],
  ]);
}

// Square holes in the front and back walls for both lids' snap hooks. Assembly coordinates; subtracted from the box.
module snap_holes() {
  bottom = snap_length - snap_latch_gap;  // a bottom-lid nose rests on this edge when the lid is pulled
  for (side = [-1, 1], y = [-wall_thickness - 1, inner_depth - 1]) {
    translate([inner_length / 2 + side * bottom_snap_x - snap_hole / 2, y, bottom])
      cube([snap_hole, wall_thickness + 2, snap_hole]);
    // The top lid's holes: the same distance from the top.
    translate([inner_length / 2 + side * top_snap_x - snap_hole / 2, y, inner_height - bottom - snap_hole])
      cube([snap_hole, wall_thickness + 2, snap_hole]);
  }
}
