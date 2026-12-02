// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

#include "battery.h"

#include <Adafruit_MAX1704X.h>
#include <Arduino.h>
#include <Wire.h>

#include <algorithm>
#include <cmath>

namespace {

// Time between two reads. The first read comes this long after Begin(), which also gives the gauge time for its
// first estimate: the library's begin() resets it.
constexpr uint32_t kReadIntervalMs = 5000;

// Charge rate (percent per hour) above which the LiPo counts as charging. The gauge measures the rate in steps of
// 0.208 %/h, and with an idle or full battery it jitters around 0; this keeps the "+" from flickering.
constexpr float kChargingRateThreshold = 1.0;

Adafruit_MAX17048 gauge;

// False if the gauge did not answer in Begin(). The library must not be used then: its read functions would access
// an I2C device object that it only creates when the gauge is found.
bool gauge_found = false;

// Time of the last read, and the values it gave (returned by Percent() and Charging()).
uint32_t last_read_ms = 0;
int percent = -1;
bool charging = false;

}  // namespace

bool battery::Begin() {
  gauge_found = gauge.begin(&Wire);
  last_read_ms = millis();
  return gauge_found;
}

bool battery::Task() {
  if (!gauge_found || millis() - last_read_ms < kReadIntervalMs) {
    return false;
  }
  last_read_ms = millis();

  int new_percent = -1;
  bool new_charging = false;
  // cellPercent() is NAN if the gauge no longer answers (LiPo unplugged).
  float charge = gauge.cellPercent();
  if (!std::isnan(charge)) {
    // The gauge can report slightly more than 100 %.
    new_percent = std::min(static_cast<int>(std::lround(charge)), 100);
    new_charging = gauge.chargeRate() > kChargingRateThreshold;
  }

  bool changed = new_percent != percent || new_charging != charging;
  percent = new_percent;
  charging = new_charging;
  return changed;
}

int battery::Percent() { return percent; }

bool battery::Charging() { return charging; }
