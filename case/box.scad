// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Box of the case: four walls, open at the top and bottom, closed by the two lids. Export this file as STL to print
// the box.
//
// Openings: USB-C socket (left wall), USB-A socket (right wall), switch lever (left wall, above the USB-C opening),
// four square holes each in the front and back walls for the lids' snap hooks (the bottom lid's two inner ones are
// lower, the top lid's two outer ones higher). The switch holder (switch_holder.scad) stands on the inside of the left
// wall.
//
// Print orientation: standing on its bottom edge, as shown. It must not be turned over: the switch holder's slanted
// parts only print without support when built from this side.
// Assembly coordinates (see case_common.scad). The switch shown in transparent grey is only a preview (% modifier).

include <case_common.scad>
use <switch_holder.scad>

/* [Switch position] */
switch_z = 25.5;  // middle of the lever's travel, above the bottom lid's inner face

/* [Hidden] */
switch_y = board_front_y + usb_c_middle.x;  // directly above the USB-C opening

box();
% box_dummies();

// The part to print.
module box() {
  difference() {
    translate([-wall_thickness, -wall_thickness, 0])
      cube([inner_length + 2 * wall_thickness, inner_depth + 2 * wall_thickness, inner_height]);
    translate([0, 0, -1]) cube([inner_length, inner_depth, inner_height + 2]);
    usb_openings();
    snap_holes();
    on_left_wall() switch_slot();
  }
  on_left_wall() switch_holder();
}

// Openings in the side walls, centred on the Feather's sockets.
module usb_openings() {
  translate([-wall_thickness - 1, board_front_y + usb_c_middle.x - usb_c_hole.x / 2,
             board_lift + usb_c_middle.y - usb_c_hole.y / 2])
    cube([wall_thickness + 2, usb_c_hole.x, usb_c_hole.y]);
  translate([inner_length - 1, board_front_y + usb_a_middle.x - usb_a_hole.x / 2,
             board_lift + usb_a_middle.y - usb_a_hole.y / 2])
    cube([wall_thickness + 2, usb_a_hole.x, usb_a_hole.y]);
}

// Places children (drawn as in switch_holder.scad) at the switch's position on the left wall's inner face.
module on_left_wall() {
  translate([0, switch_y, switch_z]) children();
}

// The switch, for checking the fit in the preview.
module box_dummies() {
  on_left_wall() switch_dummy();
}
