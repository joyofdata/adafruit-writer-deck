// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

#include "keyboard.h"

#include <string.h>

namespace {

// Modifier bits in byte 0 of a boot report.
constexpr uint8_t kModLeftCtrl = 0x01;
constexpr uint8_t kModLeftShift = 0x02;
constexpr uint8_t kModLeftAlt = 0x04;
constexpr uint8_t kModLeftGui = 0x08;
constexpr uint8_t kModRightCtrl = 0x10;
constexpr uint8_t kModRightShift = 0x20;
constexpr uint8_t kModRightAlt = 0x40;
constexpr uint8_t kModRightGui = 0x80;

constexpr uint8_t kModAnyShift = kModLeftShift | kModRightShift;

// Either Alt counts as AltGr, so left Alt works as well.
constexpr uint8_t kModAnyAlt = kModLeftAlt | kModRightAlt;

// The only modifiers that produce characters. A key pressed with any other modifier (Ctrl, GUI) is ignored.
constexpr uint8_t kModUsed = kModAnyShift | kModAnyAlt;

// One key: its HID keycode and its characters without modifier, with Shift and with AltGr (0 = none).
struct KeyMapping {
  uint8_t keycode;
  char16_t normal;
  char16_t shift;
  char16_t alt_gr;
};

// Letters, digits, then Enter, Backspace, space and punctuation. 0x32 and 0x64 are the extra keys of ISO
// keyboards (next to Enter and next to left Shift).
constexpr KeyMapping kUsLayout[] = {
    {0x04, u'a', u'A', 0},   {0x05, u'b', u'B', 0},   {0x06, u'c', u'C', 0},  {0x07, u'd', u'D', 0},
    {0x08, u'e', u'E', 0},   {0x09, u'f', u'F', 0},   {0x0A, u'g', u'G', 0},  {0x0B, u'h', u'H', 0},
    {0x0C, u'i', u'I', 0},   {0x0D, u'j', u'J', 0},   {0x0E, u'k', u'K', 0},  {0x0F, u'l', u'L', 0},
    {0x10, u'm', u'M', 0},   {0x11, u'n', u'N', 0},   {0x12, u'o', u'O', 0},  {0x13, u'p', u'P', 0},
    {0x14, u'q', u'Q', 0},   {0x15, u'r', u'R', 0},   {0x16, u's', u'S', 0},  {0x17, u't', u'T', 0},
    {0x18, u'u', u'U', 0},   {0x19, u'v', u'V', 0},   {0x1A, u'w', u'W', 0},  {0x1B, u'x', u'X', 0},
    {0x1C, u'y', u'Y', 0},   {0x1D, u'z', u'Z', 0},

    {0x1E, u'1', u'!', 0},   {0x1F, u'2', u'@', 0},   {0x20, u'3', u'#', 0},  {0x21, u'4', u'$', 0},
    {0x22, u'5', u'%', 0},   {0x23, u'6', u'^', 0},   {0x24, u'7', u'&', 0},  {0x25, u'8', u'*', 0},
    {0x26, u'9', u'(', 0},   {0x27, u'0', u')', 0},

    {0x28, u'\n', u'\n', 0}, {0x2A, u'\b', u'\b', 0}, {0x2C, u' ', u' ', 0},  {0x2D, u'-', u'_', 0},
    {0x2E, u'=', u'+', 0},   {0x2F, u'[', u'{', 0},   {0x30, u']', u'}', 0},  {0x31, u'\\', u'|', 0},
    {0x32, u'\\', u'|', 0},  {0x33, u';', u':', 0},   {0x34, u'\'', u'"', 0}, {0x35, u'`', u'~', 0},
    {0x36, u',', u'<', 0},   {0x37, u'.', u'>', 0},   {0x38, u'/', u'?', 0},  {0x64, u'\\', u'|', 0},
};

// Same keys as kUsLayout. Y and Z are swapped (0x1C, 0x1D). Dead keys (^ ´ `) produce the character itself.
constexpr KeyMapping kDeLayout[] = {
    {0x04, u'a', u'A', 0},    {0x05, u'b', u'B', 0},    {0x06, u'c', u'C', 0},    {0x07, u'd', u'D', 0},
    {0x08, u'e', u'E', u'€'}, {0x09, u'f', u'F', 0},    {0x0A, u'g', u'G', 0},    {0x0B, u'h', u'H', 0},
    {0x0C, u'i', u'I', 0},    {0x0D, u'j', u'J', 0},    {0x0E, u'k', u'K', 0},    {0x0F, u'l', u'L', 0},
    {0x10, u'm', u'M', u'µ'}, {0x11, u'n', u'N', 0},    {0x12, u'o', u'O', 0},    {0x13, u'p', u'P', 0},
    {0x14, u'q', u'Q', u'@'}, {0x15, u'r', u'R', 0},    {0x16, u's', u'S', 0},    {0x17, u't', u'T', 0},
    {0x18, u'u', u'U', 0},    {0x19, u'v', u'V', 0},    {0x1A, u'w', u'W', 0},    {0x1B, u'x', u'X', 0},
    {0x1C, u'z', u'Z', 0},    {0x1D, u'y', u'Y', 0},

    {0x1E, u'1', u'!', 0},    {0x1F, u'2', u'"', u'²'}, {0x20, u'3', u'§', u'³'}, {0x21, u'4', u'$', 0},
    {0x22, u'5', u'%', 0},    {0x23, u'6', u'&', 0},    {0x24, u'7', u'/', u'{'}, {0x25, u'8', u'(', u'['},
    {0x26, u'9', u')', u']'}, {0x27, u'0', u'=', u'}'},

    {0x28, u'\n', u'\n', 0},  {0x2A, u'\b', u'\b', 0},  {0x2C, u' ', u' ', 0},    {0x2D, u'ß', u'?', u'\\'},
    {0x2E, u'´', u'`', 0},    {0x2F, u'ü', u'Ü', 0},    {0x30, u'+', u'*', u'~'}, {0x31, u'#', u'\'', 0},
    {0x32, u'#', u'\'', 0},   {0x33, u'ö', u'Ö', 0},    {0x34, u'ä', u'Ä', 0},    {0x35, u'^', u'°', 0},
    {0x36, u',', u';', 0},    {0x37, u'.', u':', 0},    {0x38, u'-', u'_', 0},    {0x64, u'<', u'>', u'|'},
};

constexpr int kUsLayoutSize = sizeof(kUsLayout) / sizeof(kUsLayout[0]);
constexpr int kDeLayoutSize = sizeof(kDeLayout) / sizeof(kDeLayout[0]);

// A boot report has 8 bytes: modifiers, a reserved byte, then up to 6 keycodes.
constexpr int kReportLength = 8;
constexpr int kKeycodesOffset = 2;

// Sent in all keycode positions when more keys are held than the report can hold.
constexpr uint8_t kKeyErrorRollOver = 0x01;

// Keycodes of the previous report. A key counts as newly pressed only if it is not in here, so a key held
// down produces its character once.
uint8_t previous_keycodes[keyboard::kMaxKeysPerReport] = {0};

// Returns true if `keycode` is among the kMaxKeysPerReport keycodes in `keycodes`.
bool ContainsKeycode(const uint8_t keycodes[], uint8_t keycode) {
  for (int i = 0; i < keyboard::kMaxKeysPerReport; i++) {
    if (keycodes[i] == keycode) {
      return true;
    }
  }
  return false;
}

}  // namespace

char16_t keyboard::ToChar(Layout layout, uint8_t keycode, uint8_t modifiers) {
  if (modifiers & ~kModUsed) {
    return 0;
  }

  bool shift = (modifiers & kModAnyShift) != 0;
  bool alt_gr = (modifiers & kModAnyAlt) != 0;

  const KeyMapping* table;
  int table_size;
  if (layout == Layout::kDe) {
    table = kDeLayout;
    table_size = kDeLayoutSize;
  } else if (layout == Layout::kUs) {
    table = kUsLayout;
    table_size = kUsLayoutSize;
  } else {
    return 0;
  }

  for (int i = 0; i < table_size; i++) {
    if (table[i].keycode == keycode) {
      if (alt_gr) {
        return table[i].alt_gr;
      }
      if (shift) {
        return table[i].shift;
      }
      return table[i].normal;
    }
  }

  return 0;
}

void keyboard::Reset() { memset(previous_keycodes, 0, sizeof(previous_keycodes)); }

int keyboard::CharactersFromReport(Layout layout, const uint8_t* report, int length,
                                   char16_t (&characters)[kMaxKeysPerReport]) {
  // An ErrorRollOver report says nothing about which keys are held, so it must not become the previous
  // report either: the next real report is compared with the last real one.
  if (length < kReportLength || report[kKeycodesOffset] == kKeyErrorRollOver) {
    return 0;
  }

  uint8_t modifiers = report[0];
  const uint8_t* keycodes = &report[kKeycodesOffset];

  int count = 0;
  for (int i = 0; i < kMaxKeysPerReport; i++) {
    uint8_t keycode = keycodes[i];
    if (keycode != 0 && !ContainsKeycode(previous_keycodes, keycode)) {
      char16_t c = ToChar(layout, keycode, modifiers);
      if (c != 0) {
        characters[count] = c;
        count++;
      }
    }
  }

  memcpy(previous_keycodes, keycodes, kMaxKeysPerReport);
  return count;
}
