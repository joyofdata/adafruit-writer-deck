// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Top lid of the case: carries the display. Export this file as STL to print the top lid.
//
// The display holder (window, standoffs with pins, spring bars) comes from display_holder.scad. The text area is
// centred on the lid. Seen from outside, with the case's front facing you, the display's flex cable is on the right
// (USB-A side) and the text is upright.
//
// Print orientation: outside face on the print bed, as shown. Lid coordinates (see case_common.scad): OpenSCAD looks
// at the inside here, so left and right are swapped compared to the view from outside.
// Everything shown in transparent grey is only a preview (% modifier): it is not part of the exported STL.

include <case_common.scad>
use <display_holder.scad>

/* [Display position] */
// Centre of the text area, seen from outside: x from the left (USB-C) wall's inner face, y from the front wall's.
display_centre = [30, 22.5];

top_lid();
% top_lid_dummies();

// The part to print.
module top_lid() {
  difference() {
    lid_base(top_snap_x);
    place_display() display_window();
  }
  place_display() display_mount();
}

// Places children (drawn centred on the display board, as in display_holder.scad) so that the text area is at
// display_centre. x is mirrored because this lid is drawn from the inside.
module place_display() {
  translate([inner_length - display_centre.x - active_area_centre().x, display_centre.y - active_area_centre().y, 0])
    children();
}

// The display, for checking the fit in the preview.
module top_lid_dummies() {
  place_display() display_dummy();
}
