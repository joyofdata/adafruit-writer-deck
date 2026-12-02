// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

#include "display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <Wire.h>
#include <stdio.h>

namespace {

constexpr int kScreenWidth = 128;
constexpr int kScreenHeight = 32;

constexpr uint8_t kOledI2cAddress = 0x3C;

// The built-in font is 6 pixels wide per character at text size 1. Ten characters at size 2 fill the
// width; kEchoX centers them (4 pixels left over on each side).
constexpr int kCharWidth = 6;
constexpr int kEchoTextSize = 2;
constexpr int kEchoCellWidth = kCharWidth * kEchoTextSize;
constexpr int kEchoLength = kScreenWidth / kEchoCellWidth;
constexpr int kEchoX = (kScreenWidth - kEchoLength * kEchoCellWidth) / 2;
constexpr int kStatusY = 24;

// -1: the OLED has no reset pin.
Adafruit_SSD1306 oled(kScreenWidth, kScreenHeight, &Wire, -1);

// The echo line, filled from the left; positions after echo_count are 0.
char16_t echo[kEchoLength] = {0};
int echo_count = 0;

// Returns the position of `c` in the font, which uses the CP437 character set: ASCII is identical, other
// characters must be looked up. Characters without a glyph are shown as a smiley (position 1).
uint8_t FontIndexFor(char16_t c) {
  if (c >= 0x20 && c <= 0x7E) {
    return c;
  }
  switch (c) {
    case u'ä': return 0x84;
    case u'ö': return 0x94;
    case u'ü': return 0x81;
    case u'Ä': return 0x8E;
    case u'Ö': return 0x99;
    case u'Ü': return 0x9A;
    case u'ß': return 0xE1;
    case u'µ': return 0xE6;
    case u'°': return 0xF8;
    case u'²': return 0xFD;
    case u'§': return 0x15;
    case u'\n': return 0xFB;
    default: return 0x01;
  }
}

// Draws one character of the echo line with its left edge at pixel column `x`. A 0 (empty position) draws
// nothing.
void DrawEchoCharacter(int x, char16_t c) {
  if (c == 0) {
    return;
  }
  oled.setTextSize(kEchoTextSize);
  oled.setCursor(x, 0);
  oled.write(FontIndexFor(c));
}

}  // namespace

bool display::Begin(uint8_t brightness) {
  if (!oled.begin(SSD1306_SWITCHCAPVCC, kOledI2cAddress)) {
    return false;
  }

  oled.cp437(true);
  oled.setTextColor(SSD1306_WHITE);

  oled.ssd1306_command(SSD1306_SETCONTRAST);
  oled.ssd1306_command(brightness);
  return true;
}

void display::AddToEcho(char16_t c) {
  if (echo_count < kEchoLength) {
    echo[echo_count] = c;
    echo_count++;
  } else {
    for (int i = 0; i < kEchoLength - 1; i++) {
      echo[i] = echo[i + 1];
    }
    echo[kEchoLength - 1] = c;
  }
}

char16_t display::RemoveFromEcho() {
  if (echo_count == 0) {
    return 0;
  }
  echo_count--;
  char16_t removed = echo[echo_count];
  echo[echo_count] = 0;
  return removed;
}

void display::DrawWriting(int session, int saved, int pending, int battery_percent, bool charging) {
  oled.clearDisplay();
  for (int i = 0; i < kEchoLength; i++) {
    DrawEchoCharacter(kEchoX + i * kEchoCellWidth, echo[i]);
  }
  oled.setTextSize(1);
  oled.setCursor(0, kStatusY);
  oled.printf("#%02d  %d  +%d", session, saved, pending);

  // The charge is right-aligned: it starts its length in characters before the right edge. A space in place of
  // the "+" keeps the number in the same place when charging starts or stops.
  if (battery_percent >= 0) {
    char text[6];  // Longest is "100%+" plus the terminating zero.
    int length = snprintf(text, sizeof(text), "%d%%%s", battery_percent, charging ? "+" : " ");
    oled.setCursor(kScreenWidth - length * kCharWidth, kStatusY);
    oled.print(text);
  }
  oled.display();
}

void display::DrawMessage(const char* title, const char* detail) {
  oled.clearDisplay();
  oled.setTextSize(2);
  oled.setCursor(0, 0);
  oled.print(title);
  oled.setTextSize(1);
  oled.setCursor(0, kStatusY);
  oled.print(detail);
  oled.display();
}
