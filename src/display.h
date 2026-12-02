// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Draws on the 128x32 SSD1306 OLED: the echo line (the last characters typed), the status line and
// full-screen messages.

#ifndef SRC_DISPLAY_H_
#define SRC_DISPLAY_H_

#include <stdint.h>

namespace display {

// Starts the OLED and sets its contrast (0-255). Returns false if the display does not answer on I2C.
bool Begin(uint8_t brightness);

// Puts a character into the next free position of the echo line; a full line scrolls left by one.
void AddToEcho(char16_t c);

// Removes the last character from the echo line and returns it, or returns 0 if the line is empty.
char16_t RemoveFromEcho();

// Shows the echo line and the status line "#session  saved  +pending", with the battery charge on the right
// ("87% ", "87%+" while charging). A battery_percent of -1 (unknown) shows no charge.
void DrawWriting(int session, int saved, int pending, int battery_percent, bool charging);

// Shows a title in large text and a detail line below it. Neither pointer may be null.
void DrawMessage(const char* title, const char* detail);

}  // namespace display

#endif  // SRC_DISPLAY_H_
