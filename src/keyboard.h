// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Turns USB keyboard boot reports into Unicode characters for the US or German layout.

#ifndef SRC_KEYBOARD_H_
#define SRC_KEYBOARD_H_

#include <stdint.h>

namespace keyboard {

enum class Layout {
  kUs,
  kDe,
};

// A boot report holds at most 6 keycodes.
constexpr int kMaxKeysPerReport = 6;

// Returns the character for a key with the given modifier bits ('\n' for Enter, '\b' for Backspace), or 0 if
// the key or the modifier combination produces nothing.
char16_t ToChar(Layout layout, uint8_t keycode, uint8_t modifiers);

// Forgets the keys of the previous report. Call when a keyboard is connected.
void Reset();

// Writes the characters of all keys that are newly pressed since the previous report to the start of
// `characters` and returns how many there are; the entries after them are left unchanged. `report` must not
// be null and holds `length` bytes. A report with too many keys held (ErrorRollOver) produces nothing.
int CharactersFromReport(Layout layout, const uint8_t* report, int length, char16_t (&characters)[kMaxKeysPerReport]);

}  // namespace keyboard

#endif  // SRC_KEYBOARD_H_
