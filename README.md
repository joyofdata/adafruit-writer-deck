# Write-ahead Deck

A minimal "writer deck": a USB keyboard connected to an Adafruit Feather RP2040
USB Host, with a small OLED showing what is typed.

The small display is an intentional restriction serving a couple of purposes:

- the device is about writing creatively, not about editing. If you can't edit, then you don't have to worry about it.
- the small display allows for a smaller battery and overall smaller dimensions.
- it's more difficult for bystanders to read what you are writing when you do so in public.


USB drive mode             |  Typing mode
:-------------------------:|:-------------------------:
<img src="usb-drive-mode.jpg" height="300" />    |  <img src="typing-mode.jpg" height="300" />

## Using it

**Writing** (on battery or a power bank, no computer connected): just type.
All printable characters of the main key block work, with Shift and (German
layout) AltGr or left Alt, plus Enter for a new line. Backspace deletes characters, but
only those still visible on the display (at most 10 in a row); older text
stays as it is. The display shows:

```
[last 10 characters]         (√ = newline/Enter, ☺ = no glyph, e.g. €)

#03 1234 +5      87%+
```

- `#03` – session number; the text goes to the file `TEXT0003.TXT`.
  Each power-on starts a new session (the file is only created with the first
  save, so a session without typing leaves no file and its number is reused).
- `1234` – characters saved (counted by reading the file back).
- `+5` – characters typed but not saved yet. Text is saved 2 seconds after
  the last key (or after 100 characters). When it shows `+0`, everything is
  safe and the deck can be switched off.
- `87%` – charge of the LiPo, `87%+` while it is charging (e.g. from a power
  bank; the number stays in place, the `+` takes the space to its right).
  Shown about 5 seconds after switching on; nothing is shown when no
  LiPo is connected. Right after switching on, the value is an estimate from
  the battery voltage and can be a few percent off.
- `ERROR` on the display: something went wrong, the second line says what.
  Typing is off until restart; check before writing on. The deck never tries
  to "repair" anything by itself (see "If the storage is unreadable" below).

**Copying to a computer:** connect the USB-C port to the computer. The display
shows "USB drive" and a drive named `WRITERDECK` appears with all
`TEXTnnnn.TXT` files (UTF-8 text). Copy them, and delete the ones you no longer
need: after unplugging, the deck deletes them as well. Files that are added,
edited or renamed on the drive are ignored (renamed = deleted). If the drive
is reformatted on the computer, nothing is deleted on the deck. Eject the
drive on the computer before unplugging. Unplugging restarts the deck with a
new session.

The file number continues after the highest existing file. If all files are
deleted, numbering starts again at `TEXT0001.TXT`, so don't overwrite older
copies on the computer.

Note for development: while a computer is connected, typing is off, so the
writing part can only be tried on battery.

## Hardware

- Adafruit Feather RP2040 with USB Type A Host
- SSD1306 OLED 128x32, I2C (address 0x3C), via STEMMA QT
- MAX17048 fuel gauge breakout (Adafruit 5580), I2C (address 0x36), via STEMMA QT
- Slide switch (SPDT) for on/off
- LiPo battery and/or a USB power bank on the USB-C port
- USB keyboard, US or German layout

![Wiring: switch on EN/GND, power bank or computer on USB-C, keyboard on USB-A, fuel gauge between LiPo and board,
display chained to the gauge via I2C](wiring-diagram.svg)

**On/off switch:** connect the middle pin of the switch to the Feather's `EN`
pin and one outer pin to `GND`. Switch closed = EN on GND = off. EN switches
off the 3.3 V regulator, so this works both on battery and on a power bank.
A LiPo keeps charging from a power bank while the deck is off.

**Fuel gauge:** it sits in the battery line: LiPo → one JST socket of the
gauge, its other JST socket → Feather `BAT` socket (cable with a JST-PH plug
on both ends). Check the polarity of batteries not bought from Adafruit,
some have the wires swapped. I2C chain: Feather → gauge → OLED (STEMMA QT).
The gauge is powered by the LiPo, so with a power bank alone there is simply
no charge display.

## Case Design

3D-printed case in three parts (box, top lid with the display, bottom lid), designed in OpenSCAD. The sources are in
`case/`.

Assembled                                         | Top lid with display
:------------------------------------------------:|:------------------------------------------------:
<img src="case/photos/top.jpg" height="250" />    | <img src="case/photos/display.jpg" height="250" />
**Board, switch and wiring in the box**           | **Bottom lid with nut pockets**
<img src="case/photos/board.jpg" height="250" />  | <img src="case/photos/bottom.jpg" height="250" />

I'm quite happy with the result. Material is PETG. I'm particularly positvely suprised about how stably the display 
sits in its mount. Same for the main board. Overall just enough space to squeeze everything in. Hooks needed some
filing for proper fit. Nuts and bolts for the main board are standard M2.5 nylon screws/bolts. Screw shaft: 12mm long.
Nuts: 2mm thick and 5mm wide (edge to edge).

Major short comings I'd adjust/change for next version:
* Switch sits too loose in its pocket.
* The 8 flexible hooks of the 2 lids should be shorter. 
* USB-C hole in the case could be smaller.

## Settings

At the top of `adafruit-writer-deck.ino`:

```cpp
constexpr keyboard::Layout kKeyboardLayout = keyboard::Layout::kDe;  // or keyboard::Layout::kUs
constexpr uint8_t kDisplayBrightness = 10;                           // 0 (dimmest) ... 255
```

## Build and upload

Requires [arduino-cli](https://arduino.github.io/arduino-cli/). Board, CPU
speed, USB stack, flash layout and all library versions are defined in
`sketch.yaml`, so no IDE settings are needed. Build output goes to `build/`.
Uploading a new version keeps the stored texts, as long as the `flash=`
setting in `sketch.yaml` stays the same (with a different setting the deck
stops with "ERROR flash layout wrong" instead of touching the texts).

```bash
arduino-cli compile --build-path build
arduino-cli upload --build-path build -p /dev/ttyACM0
arduino-cli monitor -p /dev/ttyACM0     # debug messages, Ctrl+C to quit
```

First upload (or if the board isn't found): hold **BOOT**, press and release
**RESET**, release **BOOT**. The board then shows up as a drive named `RPI-RP2`
(you can also copy `build/adafruit-writer-deck.ino.uf2` onto it by hand).
Find the port with `arduino-cli board list`.

## If the storage is unreadable

`ERROR` / `storage unreadable` means the text area in flash contains data but
is not a readable LittleFS (e.g. power cut during the very first start, or a
future board package that stores files differently). The deck then leaves it
untouched instead of formatting it, so nothing is erased by accident.

To start over, erase the text area by hand. **This deletes all texts on the
deck**, so copy anything you can first. Put the board into bootloader mode
(hold BOOT, press RESET) and run picotool, which comes with the board package:

```bash
~/.arduino15/internal/rp2040_pqt-picotool_*/picotool erase -r 0x105FF000 0x106FF000
```

The range is the first 1 MB of the file area (`_FS_start` in the build).
At the next start the deck finds the area empty and formats it.

See `CLAUDE.md` for design notes and the roadmap.

## License

Copyright (C) 2026 Raffael Vogler

Project home: <https://github.com/joyofdata/adafruit-writer-deck>

adafruit-writer-deck is free software: you can redistribute it and/or modify it under the terms of the GNU General
Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
later version. The full text is in [`LICENSE`](LICENSE).

The libraries and the board package it builds on are not part of this repository (arduino-cli downloads them) and
keep their own licenses (MIT, BSD, LGPL-2.1-or-later).

**Disclaimer:** this project comes without any warranty. The author takes no responsibility for anything that results
from building, using or modifying it, including lost or damaged text and damage to the board, the keyboard, a
computer or anything else. Use it at your own risk. The license's own disclaimer is in sections 15 and 16 of
[`LICENSE`](LICENSE).
