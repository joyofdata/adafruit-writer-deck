// adafruit-writer-deck
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Holder for the on/off slide switch (mini slide switch, 3 pins, SPDT), standing upright on the inside of a vertical
// wall. box.scad uses its modules; opened on its own, this file shows a test piece: the holder in a 20 x 20 mm piece
// of wall.
//
// The switch is pushed in from the inside of the case, lever first, until its top side rests on the wall. The lever
// slides up and down in a slot and sticks out 1 mm. Two flexible arms on the long sides bend outward while the
// switch is pushed in and snap over the long edges of its bottom side (the pins sit near the short ends, away from
// the hooks). A shelf below and a stop above keep the switch from moving up and down.
//
// The wall is printed standing, so everything that sticks out of it must be built up from below. Anything whose
// underside is steeper than 45 degrees would be printed in mid-air:
// - The arms are slanted by 45 degrees (they rise away from the wall), so each layer rests on the one below.
//   The arm still bends sideways, along the printed layers, which is the strong direction.
// - The shelf below the switch has a 45 degree wedge under it.
// - The stop above the switch is a bridge between two guides; their lower edges run parallel to the arms, 0.8 mm
//   above them, so they never fuse with the arms.
//
// Coordinates in mm: x = through the wall, x = 0 is the wall's inner face, x grows towards the inside of the case.
// y = along the wall, horizontal. z = up (print direction). Everything is centred on the switch.
//
// The switch shown in transparent grey is only a preview (% modifier): it is not part of the exported STL.

include <case_common.scad>

/* [Switch (measured)] */
switch_length = 9;  // z
switch_width = 4;   // y
switch_height = 4;  // x, top side (lever) to bottom side (pins)
lever_length = 3;   // how far the lever sticks out of the top side
lever_size = 1.5;   // cross-section of the lever
lever_sweep = 4;    // z, from the lever's outer edge in one end position to its outer edge in the other

/* [Test piece] */
test_wall_width = 20;   // y; the wall thickness is wall_thickness from case_common.scad
test_wall_height = 20;  // z

/* [Holder] */
clearance = 0.2;        // play per side between switch and holder; FDM prints are about +-0.2 mm
slot_length = 5;        // z, opening for the lever: lever_sweep + 0.5 mm per end
slot_width = 2;         // y, lever_size + 0.25 mm per side
arm_thickness = 0.8;    // y, 2 lines of a 0.4 mm nozzle; thin so the arm bends instead of breaking
arm_width = 5;          // z, measured vertically
hook_depth = 0.4;       // how far the hook reaches over the bottom side of the switch
hook_flat = 0.3;        // length of the hook's straight part
hook_ramp = 1.0;        // length of the slope that pushes the arm outward while the switch slides in
latch_gap = 0.1;        // play between the switch's bottom side and the hook
stop_thickness = 1.2;   // shelf and top stop
stop_width = 3.2;       // y, shelf only: narrower than the switch, so it stays clear of the arms
guide_gap = 0.8;        // vertical gap between an arm and the guide above it

/* [Hidden] */
pocket_width = switch_width + 2 * clearance;
pocket_length = switch_length + 2 * clearance;
hook_x = switch_height + latch_gap;  // the hook's flat face
arm_tip_x = hook_x + hook_flat + hook_ramp;
hook_reach = clearance + hook_depth;  // from the arm's inner face to the hook's tip
// Lower edge of an arm at the wall. The 45 degree slant lifts the arm by its distance from the wall; this value
// centres the hook's flat face on the switch.
arm_bottom = -hook_x - arm_width / 2;
guide_bottom = arm_bottom + arm_width + guide_gap;  // lower edge of a guide at the wall

test_piece();
% switch_dummy();

// Wall piece with slot and holder, for a test print. It is printed standing, like the box.
module test_piece() {
  difference() {
    translate([-wall_thickness, -test_wall_width / 2, -test_wall_height * 0.6])
      cube([wall_thickness, test_wall_width, test_wall_height]);
    switch_slot();
  }
  switch_holder();
}

// Opening for the lever, through the wall. Subtracted from the wall.
module switch_slot() {
  translate([-wall_thickness - 1, -slot_width / 2, -slot_length / 2])
    cube([wall_thickness + 2, slot_width, slot_length]);
}

// Arms, shelf, top stop and guides, standing on the wall's inner face.
module switch_holder() {
  for (side = [0, 1]) mirror([0, side, 0]) {
      arm();
      guide();
    }
  shelf();
  top_stop();
}

// Flexible arm on the -y side, with a hook at its free end. The hook's flat face holds the switch; the slope next
// to it pushes the arm outward when the switch is pushed in. The multmatrix adds x to z: the 45 degree slant.
module arm() {
  multmatrix([[1, 0, 0, 0], [0, 1, 0, 0], [1, 0, 1, 0]]) translate([0, -pocket_width / 2, arm_bottom])
    linear_extrude(height = arm_width) polygon([
      [-eps, -arm_thickness],
      [-eps, 0],
      [hook_x, 0],
      [hook_x, hook_reach],
      [hook_x + hook_flat, hook_reach],
      [arm_tip_x, 0],
      [arm_tip_x, -arm_thickness],
    ]);
}

// Guide on the -y side above the arm: keeps the switch from moving sideways and carries the top stop. Its lower edge
// is parallel to the arm's upper edge. The profile is drawn in x and z, then turned so it extends along -y.
module guide() {
  translate([0, -pocket_width / 2, 0]) rotate([90, 0, 0]) linear_extrude(height = arm_thickness) polygon([
    [-eps, guide_bottom],
    [switch_height, guide_bottom + switch_height],
    [switch_height, pocket_length / 2 + eps],
    [-eps, pocket_length / 2 + eps],
  ]);
}

// Shelf under the switch's lower end, with a 45 degree wedge under it.
module shelf() {
  top = -pocket_length / 2;
  hull() {
    translate([-eps, -stop_width / 2, top - stop_thickness]) cube([switch_height + eps, stop_width, stop_thickness]);
    translate([-eps, -stop_width / 2, top - stop_thickness - switch_height]) cube([eps, stop_width, eps]);
  }
}

// Stop above the switch's upper end, bridged between the two guides.
module top_stop() {
  width = pocket_width + 2 * arm_thickness;
  translate([-eps, -width / 2, pocket_length / 2]) cube([switch_height + eps, width, stop_thickness]);
}

// The switch in its final position, for checking the fit in the preview. Lever shown in its upper position.
module switch_dummy() {
  translate([0, -switch_width / 2, -switch_length / 2]) cube([switch_height, switch_width, switch_length]);
  translate([-lever_length, -lever_size / 2, lever_sweep / 2 - lever_size])
    cube([lever_length, lever_size, lever_size]);
}
