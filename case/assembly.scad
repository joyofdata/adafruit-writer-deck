// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// The closed case with all parts in place, for checking the fit. Not for printing: export box.scad, bottom_lid.scad
// and top_lid.scad instead.
//
// The electronics are shown in transparent grey (% modifier): Feather, screws and nuts, display, switch, the space
// for the battery plug (assumed), the battery standing on its long edge, and the fuel gauge lying above the board.
// The battery is loose: it stands to the right of the plug, behind the board, so it is out of the way of the bottom
// lid's back hooks when they bend inward. Its leads come out of a short end, which faces the plug.
// Use "explode" in the Customizer to pull the lids away from the box.

include <case_common.scad>
use <box.scad>
use <bottom_lid.scad>
use <top_lid.scad>

/* [View] */
explode = 0;  // mm
show_box = true;
show_bottom_lid = true;
show_top_lid = true;
show_electronics = true;

/* [Loose parts] */
battery_size = [41, 9, 30];   // x, y, z: 803040 LiPo standing on its long edge
gauge_size = [25.4, 20.3, 6.4];  // MAX17048 breakout with connectors
gauge_z = 16;                 // above the USB-A socket

if (show_box) {
  color("SteelBlue") box();
  if (show_electronics) % box_dummies();
}

if (show_bottom_lid) translate([0, 0, -wall_thickness - explode]) {
    color("SeaGreen") bottom_lid();
    if (show_electronics) % bottom_lid_dummies();
  }

// The top lid is drawn from the inside in top_lid.scad; here it is turned over (180 degrees about y).
if (show_top_lid) translate([inner_length, 0, inner_height + wall_thickness + explode]) rotate([0, 180, 0]) {
    color("Goldenrod") top_lid();
    if (show_electronics) % top_lid_dummies();
  }

if (show_electronics) {
  // Against the lid's right fence, and behind the board's back posts (they reach 1.5 mm past the board's edge).
  battery_x = inner_length - fit_clearance - fence_width - battery_size.x;
  % translate([battery_x, board_front_y + feather_width + 2, 0]) cube(battery_size);
  % translate([board_x + 5, board_front_y + 1, gauge_z]) cube(gauge_size);
}
