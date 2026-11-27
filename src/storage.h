// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

// Saves the typed text power-safely to LittleFS (one file per session) and offers all texts to a computer
// as a USB drive.

#ifndef SRC_STORAGE_H_
#define SRC_STORAGE_H_

namespace storage {

// Checks the flash layout, sets up the USB drive, mounts LittleFS (formats it only if the area is blank),
// deletes texts that were deleted on the computer during the last transfer and starts a new session file.
// Returns false on any storage error; Error() then has the reason.
bool Begin();

// Adds a character to the unsaved buffer; Task() saves it later.
void Add(char16_t c);

// Removes `c`, the last character typed: from the buffer if it is not saved yet, otherwise from the end of
// the session file.
void Backspace(char16_t c);

// Saves the buffer after 2 s without typing or when 100 characters are pending. Call from loop().
void Task();

// Number of the current session file (TEXTnnnn.TXT).
int SessionNumber();

// Characters in the session file, counted by reading the file back.
int SavedCharCount();

// Characters typed but not saved yet.
int PendingCharCount();

// The reason for the last storage error, or nullptr if there was none. After an error, Add(), Backspace()
// and Task() do nothing.
const char* Error();

// Saves, formats the USB drive, copies all texts to it and makes it visible to the computer. Returns false
// on any storage error.
bool TransferBegin();

// Number of texts copied by TransferBegin().
int TransferFileCount();

}  // namespace storage

#endif  // SRC_STORAGE_H_
