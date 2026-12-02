// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Writer deck: text typed on a USB keyboard is shown on a small OLED and saved to flash. Connected to a
// computer, the deck shows all texts as a USB drive.
//
// Core 1 runs the USB host for the keyboard and passes the typed characters through the RP2040's
// inter-core FIFO to core 0, which does everything else.

#include <Adafruit_TinyUSB.h>
#include <pio_usb.h>
#include <stdio.h>

#include "src/battery.h"
#include "src/display.h"
#include "src/keyboard.h"
#include "src/storage.h"

namespace {

// User settings: keyboard layout (kDe or kUs) and display brightness (0 = dimmest ... 255).
constexpr keyboard::Layout kKeyboardLayout = keyboard::Layout::kDe;
constexpr uint8_t kDisplayBrightness = 10;

// How long the computer may be gone (unmounted or suspended) in transfer mode before the deck restarts.
constexpr uint32_t kUnpluggedRebootMs = 1000;

// The USB host for the keyboard on the USB-A port. Used only on core 1.
Adafruit_USBH_Host usb_host;

// What loop() does: take keys (writing), offer the USB drive (transfer) or nothing until restart (error).
enum class Mode {
  kWriting,
  kTransfer,
  kError,
};
Mode mode = Mode::kWriting;

// Time the computer was last seen in transfer mode.
uint32_t last_connected_ms = 0;

// True only for a computer: chargers and power banks never mount the USB device.
bool ComputerConnected() { return TinyUSBDevice.mounted() && !TinyUSBDevice.suspended(); }

// Draws the echo line and the status line (session number, saved and pending characters, battery charge).
void ShowWritingScreen() {
  display::DrawWriting(storage::SessionNumber(), storage::SavedCharCount(), storage::PendingCharCount(),
                       battery::Percent(), battery::Charging());
}

// Switches to error mode and shows the storage error on the display. Only call it after a storage error, so
// that storage::Error() is not null.
void EnterErrorMode() {
  mode = Mode::kError;
  display::DrawMessage("ERROR", storage::Error());
}

// Prepares the USB drive and switches to transfer mode, or to error mode if the preparation fails.
void StartTransfer() {
  display::DrawMessage("Preparing", "USB drive ...");
  if (storage::TransferBegin()) {
    mode = Mode::kTransfer;
    last_connected_ms = millis();
    char detail[22];
    snprintf(detail, sizeof(detail), "%d files. Unplug=end", storage::TransferFileCount());
    display::DrawMessage("USB drive", detail);
  } else {
    EnterErrorMode();
  }
}

// One pass of writing mode: takes the typed characters from core 1, lets storage save, updates the display
// when something changed and starts the transfer when a computer is connected.
void WritingStep() {
  bool changed = false;
  uint32_t value;
  while (rp2040.fifo.pop_nb(&value)) {
    char16_t c = static_cast<char16_t>(value);
    if (c == u'\b') {
      char16_t removed = display::RemoveFromEcho();
      if (removed != 0) {
        storage::Backspace(removed);
      }
    } else {
      storage::Add(c);
      display::AddToEcho(c);
    }
    changed = true;
  }

  int pending_before = storage::PendingCharCount();
  storage::Task();
  if (storage::PendingCharCount() != pending_before) {
    changed = true;
  }

  if (battery::Task()) {
    changed = true;
  }

  if (storage::Error() != nullptr) {
    EnterErrorMode();
    return;
  }
  if (changed) {
    ShowWritingScreen();
  }

  if (ComputerConnected()) {
    StartTransfer();
  }
}

// Restarts once the computer is gone, so that writing begins with a new session and the deletions made on
// the drive are applied (see storage::Begin()).
void TransferStep() {
  if (ComputerConnected()) {
    last_connected_ms = millis();
  } else if (millis() - last_connected_ms > kUnpluggedRebootMs) {
    rp2040.reboot();
  }
}

}  // namespace

// Runs once on core 0: starts Serial, the display, the fuel gauge and the storage.
void setup() {
  Serial.begin(115200);

  if (!display::Begin(kDisplayBrightness)) {
    Serial.println("Error: SSD1306 display not found. Check wiring/address.");
    while (true) {
      delay(1000);
    }
  }

  // Not an error: on a power bank without LiPo there is no gauge, and the deck works without the charge.
  if (!battery::Begin()) {
    Serial.println("No fuel gauge found (no LiPo connected?), battery charge not shown.");
  }

  if (storage::Begin()) {
    ShowWritingScreen();
  } else {
    EnterErrorMode();
  }
}

// Runs repeatedly on core 0: does one step of the current mode.
void loop() {
  if (mode == Mode::kWriting) {
    WritingStep();
  } else if (mode == Mode::kTransfer) {
    TransferStep();
  } else if (mode == Mode::kError) {
    // Keys are ignored until the next restart.
  } else {
    mode = Mode::kError;
    display::DrawMessage("ERROR", "invalid mode");
  }
}

// Runs once on core 1: powers the USB-A port and starts the USB host.
void setup1() {
  // PIO USB generates the USB signal in software and needs a CPU clock that is a multiple of 12 MHz
  // (`freq=120` in sketch.yaml).
  uint32_t cpu_hz = rp2040.f_cpu();
  if (cpu_hz % 12000000UL != 0) {
    while (!Serial) {
      delay(10);
    }
    Serial.printf("Error: CPU clock is %lu Hz, PIO USB needs a multiple of 12 MHz.\r\n", cpu_hz);
    while (true) {
      delay(1000);
    }
  }

  // Switches on the 5 V supply of the USB-A port; without it the keyboard gets no power.
  pinMode(PIN_5V_EN, OUTPUT);
  digitalWrite(PIN_5V_EN, HIGH);

  pio_usb_configuration_t pio_config = PIO_USB_DEFAULT_CONFIG;
  pio_config.pin_dp = PIN_USB_HOST_DP;
  usb_host.configure_pio_usb(1, &pio_config);

  usb_host.begin(1);
}

// Runs repeatedly on core 1: lets the USB host handle the keyboard.
void loop1() { usb_host.task(); }

// TinyUSB calls these functions by their C names when a HID device is connected, disconnected or sends a
// report.
extern "C" {

// A HID device was connected. If it is a keyboard, forgets the old key state and asks for its first report.
void tuh_hid_mount_cb(uint8_t dev_addr, uint8_t instance, const uint8_t* /*desc_report*/, uint16_t /*desc_len*/) {
  if (tuh_hid_interface_protocol(dev_addr, instance) != HID_ITF_PROTOCOL_KEYBOARD) {
    return;
  }

  uint16_t vid;
  uint16_t pid;
  tuh_vid_pid_get(dev_addr, &vid, &pid);
  Serial.printf("Keyboard connected (VID %04x, PID %04x)\r\n", vid, pid);

  keyboard::Reset();

  if (!tuh_hid_receive_report(dev_addr, instance)) {
    Serial.println("Error: cannot request keyboard report");
  }
}

// A HID device was disconnected. Only reports it on Serial.
void tuh_hid_umount_cb(uint8_t dev_addr, uint8_t instance) {
  Serial.printf("HID device disconnected (address %d, instance %d)\r\n", dev_addr, instance);
}

// The keyboard sent a report of `len` bytes. Passes the newly pressed characters to core 0 and asks for the
// next report.
void tuh_hid_report_received_cb(uint8_t dev_addr, uint8_t instance, const uint8_t* report, uint16_t len) {
  char16_t characters[keyboard::kMaxKeysPerReport];
  int count = keyboard::CharactersFromReport(kKeyboardLayout, report, len, characters);
  for (int i = 0; i < count; i++) {
    rp2040.fifo.push_nb(static_cast<uint32_t>(characters[i]));
  }

  // TinyUSB delivers one report per request, so the next one has to be requested each time.
  if (!tuh_hid_receive_report(dev_addr, instance)) {
    Serial.println("Error: cannot request keyboard report");
  }
}

}  // extern "C"
