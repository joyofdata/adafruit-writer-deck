// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Reads the charge of the LiPo from the MAX17048 fuel gauge on I2C. The gauge sits in the battery line and is
// powered by the LiPo, so without a LiPo (power bank only) there is no gauge and the charge is unknown.

#ifndef SRC_BATTERY_H_
#define SRC_BATTERY_H_

namespace battery {

// Starts the fuel gauge on Wire (call after display::Begin()). Returns false if it does not answer, i.e. no LiPo is
// connected; the deck works as usual then, only without the charge.
bool Begin();

// Reads the gauge every 5 s. Returns true if Percent() or Charging() changed. Call from loop().
bool Task();

// Charge of the LiPo in percent (0-100), or -1 if unknown (no gauge, or not read yet).
int Percent();

// True while the LiPo is being charged (e.g. from a power bank).
bool Charging();

}  // namespace battery

#endif  // SRC_BATTERY_H_
