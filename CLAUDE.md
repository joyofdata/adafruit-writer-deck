# CLAUDE.md

Guidance for Claude Code when working in this repository.

## Project

A minimal "writer deck": USB keyboard → Adafruit Feather RP2040 USB Host → small
OLED. Built in iterations; see Roadmap. The owner is new to Arduino, C/C++ and
Claude Code, and reviews every change to understand it.

### Hardware
- Adafruit Feather RP2040 with USB Type A Host (board ID `adafruit_feather_usb_host`)
  - USB-A host port is bit-banged via PIO (`Pico PIO USB`): D+ = `PIN_USB_HOST_DP` (GPIO 16),
    D- = GPIO 17; port power switched by `PIN_5V_EN` (GPIO 18) – must be set HIGH or the
    keyboard gets no power at all.
  - USB-C port = USB device to the computer (Serial for debug output).
- SSD1306 OLED 128x32 monochrome, I2C address `0x3C`, on `Wire` (SDA GPIO 2, SCL GPIO 3).
- MAX17048 fuel gauge breakout (Adafruit 5580), I2C address `0x36`, on the same STEMMA QT chain (Feather → gauge →
  OLED). It sits in the battery line (LiPo → gauge JST → gauge JST → Feather BAT) and is powered by the LiPo: without
  a LiPo (power bank only) it does not answer. All three setups occur: LiPo only, power bank + LiPo, power bank only.
- On/off switch: slide switch between `EN` and GND (closed = off). EN disables the 3.3 V regulator, so it works on
  battery and on a power bank; the LiPo keeps charging while off. No code involved.
- USB keyboard, US or German layout (selected in code). It has no backlight (only a Caps Lock LED).

## Build / upload

All board settings and pinned versions are in `sketch.yaml` (default profile `feather`).
Never rely on Arduino IDE menu settings. Build output goes to `build/` (git-ignored).

```bash
uvx clang-format@23.1.5 -i adafruit-writer-deck.ino src/*.h src/*.cc   # format (Claude, before compiling)
uvx cpplint@2.0.2 --recursive --quiet adafruit-writer-deck.ino src     # Google style check; prints nothing if OK
arduino-cli compile --build-path build                    # Claude runs this to verify changes
arduino-cli compile --build-path build --warnings all     # check for warnings in our own code
arduino-cli upload --build-path build -p /dev/ttyACM0     # owner does this
arduino-cli monitor -p /dev/ttyACM0                       # owner reads Serial output
```

- `upload` must get the same `--build-path build`, otherwise it uploads a stale binary from
  `~/.cache/arduino/sketches/<hash>/`.
- After renaming or deleting a source file, delete `build/sketch/`: arduino-cli keeps the old copy there and
  still compiles it.
- clang-format and cpplint run via `uvx` (from `uv`) with pinned versions; settings in `.clang-format` and
  `CPPLINT.cfg`.
- Core: Earle Philhower `rp2040:rp2040` 6.3.0. Profile builds use arduino-cli's isolated
  copy in `~/.arduino15/internal/`, not the IDE-installed one.
- `Pico PIO USB` must be ≥ 0.7.3: with 0.7.2, full-speed devices (e.g. the owner's CHERRY
  wireless dongle, 046a:0115) never finished enumeration; low-speed wired keyboards worked.
  The dongle's interface 0 is a plain boot keyboard, so no extra keyboard code was needed.
- Required options: `freq=120` (PIO USB needs a multiple of 12 MHz) and
  `usbstack=tinyusb` (Adafruit TinyUSB provides the host stack). TinyUSB is bundled with the core.
- Warnings from TinyUSB headers (`-Wmissing-field-initializers` in `cdc_host.h`) are
  upstream and can be ignored; our own files should compile warning-free.
- `src/keyboard.cc` is plain C++ and can be tested on the PC with `g++` and a small test
  program (no hardware needed). The FAT12 formatter in `src/storage.cc` can be checked the
  same way: write its sectors into a 1 MB image and run `fsck.fat -n` / `mdir -i` on it.
- First upload: BOOT + RESET to enter the bootloader. Serial port needs the user in `dialout`.
- Claude cannot see the hardware: compile to verify, then ask the owner to upload and report
  what the display / Serial monitor shows.

## Architecture (current)

Files:
- `adafruit-writer-deck.ino` – user settings (`kKeyboardLayout`, `kDisplayBrightness` 0–255 =
  SSD1306 contrast), USB host, TinyUSB HID callbacks, modes (`loop()` only dispatches to one function per mode).
- `src/display.h` / `src/display.cc` – SSD1306, echo line, writing and message screens, `FontIndexFor()`.
- `src/keyboard.h` / `src/keyboard.cc` – keycode + modifiers → Unicode character (`char16_t`), and newly pressed
  keys from a boot report (`CharactersFromReport`, state reset on keyboard mount with `Reset()`).
- `src/storage.h` / `src/storage.cc` – LittleFS master copy, FAT drive, USB mass storage.
- `src/battery.h` / `src/battery.cc` – LiPo charge from the MAX17048 (Adafruit MAX1704X library), read every 5 s.
- `TODO.md` – ideas for later iterations.
- `LICENSE` – GPL-3.0 text (see Working agreements).
- Further splitting into files only when the owner asks for it.
- The `.ino` keeps only includes, user settings, `setup`/`loop`, `setup1`/`loop1`, the TinyUSB callbacks and the mode
  management (owner's decision). Constants that only give a number a name live in the file that uses them.
- Each module puts its public functions and types in a C++ namespace named after it (`keyboard::ToChar`,
  `storage::Add`); no name prefixes. Everything file-internal (helpers, variables, constants, types) goes in an
  unnamed namespace `namespace { … }` (Core Guidelines SF.22), also in the `.ino`; no `static` at file level.

Runtime:
- Core 1 (`setup1`/`loop1`): TinyUSB host on PIO USB. Callbacks `tuh_hid_mount_cb`,
  `tuh_hid_umount_cb`, `tuh_hid_report_received_cb` run here.
- Core 0 (`setup`/`loop`): storage, display, fuel gauge, USB drive (TinyUSB device side). OLED and gauge share
  `Wire`, so only core 0 may use I2C.
- Handoff: core 1 pushes characters (`char16_t` in a `uint32_t`) with `rp2040.fifo.push_nb()`,
  core 0 reads with `pop_nb()`. Only core 0 touches the display and the file systems.
- Modes (`loop()`): Writing → Transfer when a computer mounts the USB device
  (`TinyUSBDevice.mounted() && !suspended()`; chargers/power banks never mount) → reboot when
  unmounted/suspended > 1 s. Error mode on any storage error: keys ignored until restart.

Storage (`src/storage.cc`):
- `sketch.yaml` reserves 2 MB (`flash=8388608_2097152`): first 1 MB LittleFS (own
  `LittleFSImpl` instance, the core's global `LittleFS` is never begun), second 1 MB FAT via
  `Adafruit_FlashTransport_RP2040(offset, size)` + Adafruit_SPIFlash + SdFat (Adafruit fork).
- Rule for all storage code: an ambiguous result must never lead to deleting/formatting or to
  showing text as saved – stop with an error instead (no automatic repair).
- `storage::Begin()` checks `_FS_end - _FS_start == 2 MB` first ("flash layout wrong").
  LittleFS auto-format is OFF (`LittleFSConfig(false)`); it is formatted only if the whole
  area reads 0xFF (first start), otherwise "storage unreadable" (recovery: picotool erase,
  see README).
- LittleFS = power-safe master copy. One file per session `/TEXTnnnn.TXT`, UTF-8, Enter = `\n`.
  Next number = highest existing + 1 (1 if none); no stored counter (owner's decision).
  ≥ 9999 → "too many sessions". Status line shows `#%02d`.
- Buffer in RAM; save after 2 s idle or 100 pending characters (open "a", write, close).
  Saved count = characters counted by reading the file back; it must equal saved + pending
  (backspace: saved − 1), otherwise "saved count wrong". Buffer is cleared only after the check.
- Backspace (`storage::Backspace`): removes the character from the buffer if unsaved, otherwise
  `truncate()`s the file by its UTF-8 length (cheap in LittleFS) and recounts. Displayed text
  is saved as usual – owner decided against holding the echo window back from saving.
- Transfer: save, format the FAT area with a new 32-bit serial (`micros()`; own FAT12
  formatter: SdFat's `FatFormatter` refuses < 7 MB; 256 root entries, 4 KB clusters → 253),
  copy all text files (byte count must equal the source size), write marker `/drive-ready`
  containing the serial (boot-sector byte order) to LittleFS, set MSC unit ready.
- At every start, before writing: if the marker exists, its serial matches the FAT boot sector
  and the FAT mounts, delete LittleFS text files missing from the FAT (= deleted on the
  computer); then remove the marker (failure → error, so an old marker can never act on new
  text). Files the computer creates or edits are ignored. Reformatted/unreadable FAT → nothing
  deleted.
- Flash writes pause core 1 (`rp2040.idleOtherCore()` in LittleFS and SPIFlash).
- While connected to a computer the deck is in transfer mode, so writing can only be tested on
  battery (no Serial monitor then).
- Keyboard uses HID boot protocol (TinyUSB default): 8-byte report, byte 0 modifiers,
  bytes 2–7 keycodes. A key is "newly pressed" if it is in the current report but not the
  previous one.

Keyboard rules (`src/keyboard.cc`):
- One table per layout (`kUsLayout`, `kDeLayout`), one row per key: normal / Shift / AltGr.
- Shift = either Shift. AltGr = either Alt (German layout; the US table has no AltGr characters).
- Modifier whitelist (`kModUsed`): any modifier other than Shift/Alt held → key ignored.
- Uncovered key combinations (e.g. AltGr+Shift) get no code of their own. Whatever the lookup returns is fine as
  long as it is sane: a character from a subset of the held keys, or 0.
- Covered: printable characters of the main key block (incl. space), Enter (`\n`) and
  Backspace (`\b`). Ignored: numpad (incl. numpad Enter), arrows, Delete, Tab, Esc, F-keys,
  Caps Lock (no effect on letters).
- Backspace deletes only characters still on the echo line (max. 10 in a row). The line is
  left-aligned: Backspace empties positions from the right, the remaining characters stay in
  place, new characters fill the next free position; only a full line scrolls left. Older text
  is never changed.
- Dead keys (^ ´ ` on German keyboards) produce the character itself, no accent combining.
- Reports with keycode 0x01 (HID ErrorRollOver, too many keys held) are skipped entirely and
  do not replace `previous_keycodes`.

Display:
- Adafruit GFX built-in font = CP437 glyph set; `oled.cp437(true)` (in `display::Begin()`) is required.
- `FontIndexFor()` maps Unicode → font position (ASCII 1:1; ä ö ü Ä Ö Ü ß µ ° ² § mapped).
- Characters without a glyph (€, ³, ´) are shown as ☺ (CP437 0x01); Enter as √ (CP437 0xFB).
  No hand-drawn glyphs.
- Layout: echo line = last 10 characters at text size 2 (rows 0–15, spans the width), empty gap
  (rows 16–23), status line at size 1 (row 24): `#session  saved  +pending`. The owner wants
  only a few characters visible.
- Status line holds 21 characters (6 px each). Battery charge right-aligned, writing mode only: `87% `, `87%+` while
  charging (charge rate > 1 %/h); the space keeps the number in place when charging starts or stops. Nothing without
  gauge. No low-battery warning (owner's decision). Overlap with the left part (≥ 100,000 saved characters) is not
  handled.
- Fuel gauge: the library's `begin()` resets the gauge at every power-on, so the charge is re-estimated from the
  battery voltage (owner accepted this over own register code, 2026-12-02). If `begin()` failed, the library's read
  functions must not be called (they would use an object it never created).
- Adafruit_SSD1306 already switches I2C to 400 kHz during `display()`.

## Case (3D print, `case/`)

OpenSCAD 2021.01 (`openscad` CLI). Three printed parts from a German print shop; nothing printed yet (untested).
STL files are git-ignored. Claude exports them into the scratchpad when verification needs them, into `case/stl/` only
when the owner asks.
- `case_common.scad` – shared settings (inner 60 x 45 x 40 mm, walls/lids 2 mm, board position, fence, hooks) and
  the shared lid parts; included by every other file. Never redefine its variable names in another file:
  OpenSCAD evaluates a reassigned variable where it was first defined (`include`), which gives `undef`.
- `box.scad`, `bottom_lid.scad` (Feather on 6 mm posts, Ø8 with a Ø5 top 2 mm for nearby solder joints, M2.5 nylon
  screws, DIN 934 nuts in hex pockets; screw 9.2–9.5 mm), `top_lid.scad` (display) – one STL each, in print
  orientation. `assembly.scad` – preview only.
- `switch_holder.scad`, `display_holder.scad` – holder modules used by the box / top lid, plus test pieces.
- Lids (owner's design, 2026-12-06): 4 snap hooks each, 2 front + 2 back (arm 7 x 1 x 15 mm, nose 2 mm deep with a
  45° slope on top), clicking into plain 7 x 7 mm holes. Pushed straight on; opened by pushing the 2 noses of one
  side in with the thumbs, then the lid turns about its other edge and the far hooks come free (simulated). Tilting
  a lid in does not work with hooks this tall: the far hooks swing out behind the wall. The two lids' hooks overlap
  in height, so they sit at different x (bottom lid 30 ± 12, top lid 30 ± 24). Switch vertical on the left wall
  above USB-C.
- Print orientation: box standing on its bottom edge (never turned over: the switch holder's 45° parts need it),
  lids outside face down, no supports, PETG. Accepted exception: the hook noses' flat undersides are 2 mm
  overhangs.
- Battery (803040, 41 x 30 x 9) stands loose on its long edge behind the board, right of its plug, against the lid's
  right fence (owner's decision, 2026-12-06): centred, the bottom lid's bent back hooks would hit it. Gauge loose
  above the board.

```bash
# export STLs, only when the owner asks
cd case && for f in box bottom_lid top_lid; do openscad -o stl/$f.stl $f.scad; done
```

Verification (Claude): render without warnings; collision check of the assembly against Adafruit's STEP models
(`Adafruit_CAD_Parts` on GitHub) with build123d + trimesh/manifold3d; overhang check (down-facing faces > 45° must
be bridges); hooks: a lid pulled 0.3 mm must catch at all 4 hooks, a lid turned open about one edge (other side's
hooks pressed in) must not catch, and the bent arms (2 mm at the nose) must stay clear of board, battery and
screws.

## Working agreements

- **Keep the code as simple as possible.** Implement what the current iteration needs; no
  speculative abstractions or "future-proofing".
  - A special case that costs a single line or setting (e.g. one extra table row) is fine.
  - A special case that makes the code significantly more complex is not: ask first whether it
    is relevant at all – it may be something the owner simply did not think to rule out.
- **Writing text and retrieving it via USB never happen at the same time.** Do not design
  for concurrent writing + retrieval. If something seems to require it, ask the owner first.
- When requirements are unclear, ask instead of assuming.
- **Readability first.** Prefer the most readable solution; give up readability only for a significant efficiency
  gain, i.e. one with a practical effect on this device (noticeable delay while typing or on the display, RAM or
  flash running out, extra flash wear), not micro-optimisations. Whichever solution is chosen, write it as readably
  as possible.
- **Follow established Arduino and C++ best practices.** Reference standards, in this order of precedence:
  1. The rules in this file (owner's decisions, e.g. simplicity) override everything below.
  2. Google C++ Style Guide, for all C++ incl. naming, comments and formatting (owner's decision, 2026-11-27):
     https://google.github.io/styleguide/cppguide.html
     Enforced as far as possible by clang-format (`BasedOnStyle: Google`) and cpplint (Google's own checker).
  3. C++ Core Guidelines (Stroustrup, Sutter), for everything the Google guide does not cover:
     https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines
  Cite the rule (e.g. Google "Integer Types", Core Guidelines `Enum.5`) when a change is based on it.
- **Exceptions to the Google guide** (owner's decisions):
  - Line length 120 instead of 80.
  - Global objects with destructors are allowed (Arduino library objects like `oled`, `text_fs`, `usb_host`):
    a microcontroller program never exits, so Google's reason (destruction order at exit) does not apply.
  - Names required by Arduino, libraries or the linker stay as they are: `setup`/`loop`/`setup1`/`loop1`,
    `tuh_hid_*_cb`, library methods (`oled.begin()`), `_FS_start`. The `.ino` is named after the folder.
  - `.cc` files include their own header without the `src/` directory: the Arduino build does not put the sketch
    folder on the include path (cpplint `build/include_subdir` is off).
- **License: GPL-3.0-or-later** (owner's decision, 2026-11-27). `LICENSE` is the unmodified text from the FSF – never
  edit it. Every source file (`.ino`, `src/*.h`, `src/*.cc`) starts with a 4-line header (project line,
  `https://github.com/joyofdata/adafruit-writer-deck`, `Copyright (C) 2026 Raffael Vogler`,
  `SPDX-License-Identifier: GPL-3.0-or-later`), then a blank line, then the file comment; new files get the same
  header. Owner chose this short form over GNU's long notice. cpplint `legal/copyright` checks for it. Upstream licenses (MIT, BSD, LGPL-2.1-or-later core) are
  all compatible; a new dependency must be GPL-3.0-compatible (not GPL-2.0-only), ask the owner otherwise.
- **Integer types** (Google "Integer Types"): counts, sizes and indexes are `int`. Unsigned types only for bytes, bit
  patterns, keycodes, values passed to or from hardware/libraries, and `millis()` timing (relies on wrap-around).
- **Handle every option explicitly.** Each valid value gets its own `if` / `else if` (or `case`); the final `else`
  (or `default`) means "invalid value" and is treated as an error, never as "the remaining option".
- Do not spend code on unspecified edge cases; a sane default result is enough.
- **Comments as the Google guide asks** (owner's decision, 2026-11-27; replaces the earlier no-comments rule): file
  comment in each header and the `.ino`, a comment above each function declaration in a header, comments for globals
  and for tricky code. No comments that only repeat the code.
- Explanations for the owner go into the chat, aimed at a beginner in C++ and Arduino: explain *why*, name
  hardware-specific reasons, avoid unexplained jargon.
- Line length: max. 120 characters (code, Markdown) for new and changed lines. Existing
  shorter-wrapped text is left as is, not reflowed. clang-format enforces it for code.
- Do not assign homework or leave `TODO(human)` sections; implement features completely.
- Verify every change before reporting it done: clang-format, cpplint (no output), then
  `arduino-cli compile --build-path build --warnings all` (no warnings from our own files).
- Git: commit directly to `master`, no feature branches. Commit only when the owner asks.

## Roadmap

1. ~~Modifier keys / full printable character set (US, DE)~~ – done in iteration 2.
2. ~~Better use of the display space~~ – iteration 3 (echo line + status line).
3. ~~Storage of written text~~ – iteration 3 (LittleFS).
4. ~~Retrieval via the USB-C port~~ – iteration 3 (USB drive, automatic transfer mode).
5. ~~On/off switch and battery charge (MAX17048)~~ – iteration 4.

Further ideas: see `TODO.md`.
