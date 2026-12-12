// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Bottom lid of the case: carries the Feather. Export this file as STL to print the bottom lid.
//
// The Feather rests on four posts and is held by four M2.5 nylon screws from above. Each screw goes through the
// board and its post into a DIN 934 nut that sits in a hexagonal pocket on the lid's outside. The posts lift the
// board 6 mm, so the soldered pins under the board stay free and the USB sockets line up with the box's openings.
//
// Screw length: the console (View > Show Console) prints the range when the file is rendered. With the default
// settings it is 9.2 to 9.5 mm: cut a 10 mm nylon screw by about 0.6 mm.
//
// Print orientation: outside face on the print bed, as shown. Lid coordinates (see case_common.scad).
// Everything shown in transparent grey is only a preview (% modifier): it is not part of the exported STL.

include <case_common.scad>

/* [Posts and screws] */
post_diameter = 8;          // leaves 0.9 mm of plastic around the nut pocket
// The nearest header pins are 4 mm from the front holes: just under the board the post is thinner, so their solder
// joints stay free.
post_top_diameter = 5;
post_top_height = 2;
screw_hole_diameter = 2.9;  // M2.5 plus play; printed holes come out a little smaller
nut_width = 5.3;            // across the flats: DIN 934 M2.5 is 5.0, plus play
nut_height = 2;
nut_pocket_depth = 2.4;     // the nut sits 0.4 mm inside, so it does not touch the table

/* [Hidden] */
// From the top of the board (under the screw head) to the lid's outside face.
screw_reach = feather_thickness + board_lift + wall_thickness;
// The screw must reach through the whole nut, but must not stick out of the lid.
echo(str("Screw length: ", screw_reach - (nut_pocket_depth - nut_height), " to ", screw_reach, " mm"));

bottom_lid();
% bottom_lid_dummies();

// The part to print.
module bottom_lid() {
  difference() {
    union() {
      lid_base(bottom_snap_x);
      at_board_holes() translate([0, 0, wall_thickness - eps]) post();
    }
    at_board_holes() {
      translate([0, 0, -1]) cylinder(d = screw_hole_diameter, h = wall_thickness + board_lift + 2);
      // A hexagon's corners are 1 / cos(30) times further out than its flats.
      translate([0, 0, -1]) cylinder(d = nut_width / cos(30), h = nut_pocket_depth + 1, $fn = 6);
    }
  }
}

// Post the board rests on: thick, with a thinner top just under the board.
module post() {
  cylinder(d = post_diameter, h = board_lift - post_top_height + eps);
  cylinder(d = post_top_diameter, h = board_lift + eps);
}

// Places children at each of the Feather's mounting holes, on the lid's outside face.
module at_board_holes() {
  for (hole = feather_holes) translate([board_x + hole.x, board_front_y + hole.y, 0]) children();
}

// Feather, screws, nuts and the space for the battery plug, for checking the fit in the preview.
module bottom_lid_dummies() {
  translate([board_x, board_front_y, wall_thickness + board_lift]) feather_dummy();
  at_board_holes() {
    screw_length = screw_reach - (nut_pocket_depth - nut_height) / 2;
    translate([0, 0, screw_reach - screw_length]) cylinder(d = 2.5, h = screw_length);
    translate([0, 0, screw_reach]) cylinder(d = 4, h = 1.8);
    translate([0, 0, nut_pocket_depth - nut_height]) cylinder(d = 5 / cos(30), h = nut_height, $fn = 6);
  }
}

// Feather with its sockets and connectors as blocks, in the board's own coordinates (origin at the front left corner
// of its underside). Sizes from Adafruit's CAD model.
module feather_dummy() {
  difference() {
    cube([feather_length, feather_width, feather_thickness]);
    for (hole = feather_holes) translate([hole.x, hole.y, -1]) cylinder(d = feather_hole_diameter, h = 4);
  }
  translate([-usb_c_overhang, 6.96, 0.57]) cube([7.9, 8.94, 4.2]);           // USB-C socket
  translate([40.9, 3.46, feather_thickness]) cube([13.38, 15.9, 6.92]);      // USB-A socket
  translate([6.97, 14.85, feather_thickness]) cube([7.9, 7.6, 4.8]);         // battery socket (JST PH)
  translate([30.86, 13.27, feather_thickness]) cube([2.9, 6, 4.3]);          // STEMMA QT socket
  // Battery plug and the bend of its cable behind the board edge (assumed 7 mm).
  translate([7.92, feather_width, feather_thickness]) cube([6, 7, 4.8]);
}
