// adafruit-writer-deck: a minimal writer deck with a USB keyboard, an Adafruit Feather RP2040 USB Host and an OLED.
// https://github.com/joyofdata/adafruit-writer-deck
// Copyright (C) 2026 Raffael Vogler
// SPDX-License-Identifier: GPL-3.0-or-later

#include "storage.h"

#include <Adafruit_SPIFlash.h>
#include <Adafruit_TinyUSB.h>
#include <Arduino.h>
#include <LittleFS.h>
#include <SdFat_Adafruit_Fork.h>
#include <stdio.h>
#include <string.h>

// Start and end of the 2 MB flash area reserved by `flash=` in sketch.yaml; defined by the core's linker
// script.
extern uint8_t _FS_start;
extern uint8_t _FS_end;

namespace {

// The reserved area is split in two halves: LittleFS first, then the FAT drive.
constexpr int kAreaSize = 1024 * 1024;

constexpr uint32_t kSaveIdleMs = 2000;
constexpr int kSaveMaxPending = 100;

// Exists in LittleFS while the FAT drive holds a copy of the texts. Contains the drive's serial number.
constexpr char kDriveReadyMarker[] = "/drive-ready";

// Position of the 32-bit volume serial number in the FAT boot sector.
constexpr int kSerialOffset = 39;

// The master copy of all texts. An own instance because the core's global LittleFS would use the whole
// reserved area. Page size, block size and open-file limit are the same as the core's.
FS text_fs(FSImplPtr(new littlefs_impl::LittleFSImpl(&_FS_start, kAreaSize, 256, 4096, 16)));

// The USB drive. The flash transport takes the position relative to the start of the flash chip, while
// _FS_start is an address in the memory-mapped flash (which starts at XIP_BASE).
Adafruit_FlashTransport_RP2040 drive_transport(reinterpret_cast<uintptr_t>(&_FS_start) - XIP_BASE + kAreaSize,
                                               kAreaSize);
Adafruit_SPIFlash drive_flash(&drive_transport);
FatVolume drive_fat;
Adafruit_USBD_MSC usb_drive;

// "/TEXTnnnn.TXT" with room for any int, so the compiler can see that snprintf never cuts the name off.
constexpr int kFileNameSize = sizeof("/TEXT-2147483648.TXT");

// The current session: its number and file, the characters already in the file and those still in the
// buffer, and the time of the last key (for saving after 2 s without typing).
int session = 0;
char file_name[kFileNameSize];
int saved_chars = 0;
int pending_chars = 0;
uint32_t last_key_ms = 0;

// The reason for the last storage error, or nullptr. Set by Fail(); once set, typing is no longer saved.
const char* error_text = nullptr;

// Number of texts copied to the drive by the last transfer, shown on the display.
int copied_files = 0;

// Typed characters as UTF-8, not saved yet.
constexpr int kBufferSize = 512;
uint8_t buffer[kBufferSize];
int buffer_length = 0;

// Records the error and returns false, so callers can write `return Fail("...");`.
bool Fail(const char* text) {
  error_text = text;
  Serial.printf("Storage error: %s\r\n", text);
  return false;
}

// Writes the name of the session file with the given number, e.g. "/TEXT0007.TXT", into `name`, which has
// room for `size` bytes.
void MakeFileName(char* name, size_t size, int number) { snprintf(name, size, "/TEXT%04d.TXT", number); }

// Returns the highest number among the session files in LittleFS, or 0 if there are none.
int HighestSessionNumber() {
  int highest = 0;
  Dir dir = text_fs.openDir("/");
  while (dir.next()) {
    int number;
    if (sscanf(dir.fileName().c_str(), "TEXT%4d.TXT", &number) == 1 && number > highest) {
      highest = number;
    }
  }
  return highest;
}

// Returns the number of characters in a UTF-8 file, or -1 if it cannot be opened. Every character has
// exactly one byte that does not start with the bits 10 (those are continuation bytes).
int CountCharactersInFile(const char* name) {
  fs::File file = text_fs.open(name, "r");
  if (!file) {
    return -1;
  }
  int count = 0;
  uint8_t chunk[64];
  int n;
  while ((n = file.read(chunk, sizeof(chunk))) > 0) {
    for (int i = 0; i < n; i++) {
      if ((chunk[i] & 0xC0) != 0x80) {
        count++;
      }
    }
  }
  file.close();
  return count;
}

// Appends the buffer to the session file and checks the result by counting the characters in the file.
// The buffer is cleared only after the check, so text is never shown as saved when it is not.
bool SaveNow() {
  if (buffer_length == 0) {
    return true;
  }
  int expected = saved_chars + pending_chars;

  fs::File file = text_fs.open(file_name, "a");
  if (!file) {
    return Fail("cannot open file");
  }
  int written = static_cast<int>(file.write(buffer, buffer_length));
  file.close();
  if (written != buffer_length) {
    return Fail("cannot write file");
  }

  int count = CountCharactersInFile(file_name);
  if (count < 0) {
    return Fail("cannot read file back");
  }
  if (count != expected) {
    return Fail("saved count wrong");
  }
  saved_chars = count;
  buffer_length = 0;
  pending_chars = 0;
  return true;
}

// FAT12 layout of the drive: boot sector, one FAT sector, root directory, then data. 1 MB in 4 KB clusters
// gives 253 data clusters; their FAT entries (1.5 bytes each) fit into one sector.
constexpr int kSectorSize = 512;
constexpr int kDriveSectors = kAreaSize / kSectorSize;
constexpr int kSectorsPerCluster = 8;
constexpr int kRootEntries = 256;
constexpr int kDirectoryEntrySize = 32;
constexpr int kRootSectors = kRootEntries * kDirectoryEntrySize / kSectorSize;

// Stores a 16-bit value with the low byte first, as FAT requires.
void Put16(uint8_t* p, uint16_t value) {
  p[0] = value & 0xFF;
  p[1] = value >> 8;
}

// Writes an empty FAT12 file system with the given volume serial number. Written by hand because SdFat's
// formatter refuses drives smaller than 7 MB.
bool FormatDrive(uint32_t serial) {
  uint8_t sector[kSectorSize];

  memset(sector, 0, sizeof(sector));
  const uint8_t jump[3] = {0xEB, 0x3C, 0x90};
  memcpy(&sector[0], jump, 3);
  memcpy(&sector[3], "WRITRDCK", 8);  // Name of the formatting system.
  Put16(&sector[11], kSectorSize);
  sector[13] = kSectorsPerCluster;
  Put16(&sector[14], 1);  // Reserved sectors: only the boot sector.
  sector[16] = 1;         // Number of FATs.
  Put16(&sector[17], kRootEntries);
  Put16(&sector[19], kDriveSectors);
  sector[21] = 0xF8;       // Media type: fixed disk.
  Put16(&sector[22], 1);   // Sectors per FAT.
  Put16(&sector[24], 32);  // Sectors per track and number of heads: unused on flash, but must be set.
  Put16(&sector[26], 2);
  sector[36] = 0x80;  // Drive number: hard disk.
  sector[38] = 0x29;  // Signature: serial number, label and type follow.
  Put16(&sector[kSerialOffset], serial & 0xFFFF);
  Put16(&sector[kSerialOffset + 2], serial >> 16);
  memcpy(&sector[43], "WRITERDECK ", 11);
  memcpy(&sector[54], "FAT12   ", 8);
  sector[510] = 0x55;
  sector[511] = 0xAA;
  bool ok = drive_flash.writeBlocks(0, sector, 1);

  // The first two FAT entries are reserved: media type, then an end marker.
  memset(sector, 0, sizeof(sector));
  sector[0] = 0xF8;
  sector[1] = 0xFF;
  sector[2] = 0xFF;
  ok = ok && drive_flash.writeBlocks(1, sector, 1);

  // Root directory, starting with the volume label entry (attribute 0x08).
  memset(sector, 0, sizeof(sector));
  memcpy(&sector[0], "WRITERDECK ", 11);
  sector[11] = 0x08;
  for (int i = 0; i < kRootSectors; i++) {
    ok = ok && drive_flash.writeBlocks(2 + i, sector, 1);
    memset(sector, 0, sizeof(sector));
  }

  return ok && drive_flash.syncBlocks();
}

// Copies one text file to the drive. The number of bytes copied must equal the file size.
bool CopyToDrive(const char* name) {
  fs::File in = text_fs.open(name, "r");
  File32 out = drive_fat.open(name, O_WRONLY | O_CREAT | O_TRUNC);
  bool ok = in && out;
  int copied = 0;
  uint8_t chunk[512];
  int n;
  while (ok && (n = in.read(chunk, sizeof(chunk))) > 0) {
    ok = static_cast<int>(out.write(chunk, n)) == n;
    copied += n;
  }
  ok = ok && copied == static_cast<int>(in.size());
  in.close();
  ok = out.close() && ok;
  return ok;
}

// Deletes the texts that were deleted on the computer during the last transfer. Only if the marker's serial
// number matches the drive and the drive mounts; a reformatted or unreadable drive deletes nothing. The
// marker is removed in any case, so an old marker can never act on newer text.
bool ApplyDeletionsFromDrive() {
  fs::File marker = text_fs.open(kDriveReadyMarker, "r");
  if (!marker) {
    return true;
  }
  uint8_t marker_serial[4];
  bool marker_ok = marker.read(marker_serial, 4) == 4;
  marker.close();

  uint8_t sector[kSectorSize];
  bool same_drive =
      marker_ok && drive_flash.readBlocks(0, sector, 1) && memcmp(marker_serial, &sector[kSerialOffset], 4) == 0;

  if (same_drive && drive_fat.begin(&drive_flash)) {
    int highest = HighestSessionNumber();
    for (int number = 1; number <= highest; number++) {
      char name[kFileNameSize];
      MakeFileName(name, sizeof(name), number);
      if (text_fs.exists(name) && !drive_fat.exists(name)) {
        if (text_fs.remove(name)) {
          Serial.printf("Deleted %s (deleted on the computer)\r\n", name);
        }
      }
    }
  } else {
    Serial.println("Drive copy not usable: no files deleted");
  }

  if (!text_fs.remove(kDriveReadyMarker)) {
    return Fail("cannot remove marker");
  }
  return true;
}

// Called by TinyUSB when the computer reads or writes the drive. Sizes are whole sectors.
int32_t DriveRead(uint32_t lba, void* data, uint32_t bufsize) {
  return drive_flash.readBlocks(lba, static_cast<uint8_t*>(data), bufsize / kSectorSize) ? static_cast<int32_t>(bufsize)
                                                                                         : -1;
}

int32_t DriveWrite(uint32_t lba, uint8_t* data, uint32_t bufsize) {
  return drive_flash.writeBlocks(lba, data, bufsize / kSectorSize) ? static_cast<int32_t>(bufsize) : -1;
}

void DriveFlush() { drive_flash.syncBlocks(); }

// True on the very first start: the LittleFS area still reads as erased flash (all bytes 0xFF).
bool IsAreaBlank() {
  const uint8_t* area = &_FS_start;
  for (int i = 0; i < kAreaSize; i++) {
    if (area[i] != 0xFF) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool storage::Begin() {
  if (&_FS_end - &_FS_start != 2 * kAreaSize) {
    return Fail("flash layout wrong");
  }

  drive_flash.begin();
  usb_drive.setID("Adafruit", "Writer Deck", "1.0");
  usb_drive.setReadWriteCallback(DriveRead, DriveWrite, DriveFlush);
  usb_drive.setCapacity(kDriveSectors, kSectorSize);
  usb_drive.setUnitReady(false);
  usb_drive.begin();
  // The computer only notices the new drive interface after reconnecting.
  if (TinyUSBDevice.mounted()) {
    TinyUSBDevice.detach();
    delay(10);
    TinyUSBDevice.attach();
  }

  // Auto-format off: an unreadable LittleFS must never be formatted, only a blank one.
  if (!text_fs.setConfig(LittleFSConfig(false))) {
    return Fail("cannot set up LittleFS");
  }
  if (!text_fs.begin()) {
    if (!IsAreaBlank()) {
      return Fail("storage unreadable");
    }
    Serial.println("First start: formatting LittleFS");
    if (!text_fs.format() || !text_fs.begin()) {
      return Fail("cannot format LittleFS");
    }
  }

  if (!ApplyDeletionsFromDrive()) {
    return false;
  }

  int highest = HighestSessionNumber();
  if (highest >= 9999) {
    return Fail("too many sessions");
  }
  session = highest + 1;
  MakeFileName(file_name, sizeof(file_name), session);
  Serial.printf("Session %d, file %s\r\n", session, file_name);
  return true;
}

namespace {

// Returns the number of bytes (1 to 3) that `c` takes in UTF-8.
int Utf8Length(char16_t c) {
  if (c < 0x80) {
    return 1;
  }
  if (c < 0x800) {
    return 2;
  }
  return 3;
}

}  // namespace

void storage::Add(char16_t c) {
  if (error_text != nullptr || buffer_length + 3 > kBufferSize) {
    return;
  }
  int length = Utf8Length(c);
  if (length == 1) {
    buffer[buffer_length++] = c;
  } else if (length == 2) {
    buffer[buffer_length++] = 0xC0 | (c >> 6);
    buffer[buffer_length++] = 0x80 | (c & 0x3F);
  } else if (length == 3) {
    buffer[buffer_length++] = 0xE0 | (c >> 12);
    buffer[buffer_length++] = 0x80 | ((c >> 6) & 0x3F);
    buffer[buffer_length++] = 0x80 | (c & 0x3F);
  } else {
    Fail("invalid character");
    return;
  }
  pending_chars++;
  last_key_ms = millis();
}

void storage::Backspace(char16_t c) {
  if (error_text != nullptr) {
    return;
  }
  int length = Utf8Length(c);
  last_key_ms = millis();

  if (pending_chars > 0) {
    if (buffer_length >= length) {
      buffer_length -= length;
    }
    pending_chars--;
    return;
  }

  fs::File file = text_fs.open(file_name, "r+");
  if (!file) {
    Fail("cannot open file");
    return;
  }
  int size = static_cast<int>(file.size());
  bool ok = size >= length && file.truncate(size - length);
  file.close();
  if (!ok) {
    Fail("cannot shorten file");
    return;
  }

  int count = CountCharactersInFile(file_name);
  if (count < 0) {
    Fail("cannot read file back");
    return;
  }
  if (count + 1 != saved_chars) {
    Fail("saved count wrong");
    return;
  }
  saved_chars = count;
}

void storage::Task() {
  if (error_text != nullptr || pending_chars == 0) {
    return;
  }
  if (pending_chars >= kSaveMaxPending || millis() - last_key_ms >= kSaveIdleMs) {
    SaveNow();
  }
}

int storage::SessionNumber() { return session; }
int storage::SavedCharCount() { return saved_chars; }
int storage::PendingCharCount() { return pending_chars; }
const char* storage::Error() { return error_text; }
int storage::TransferFileCount() { return copied_files; }

bool storage::TransferBegin() {
  if (!SaveNow()) {
    return false;
  }
  // A new serial number on every transfer: at the next start it shows whether the drive is still the one
  // the marker belongs to.
  uint32_t serial = micros();
  if (!FormatDrive(serial) || !drive_fat.begin(&drive_flash)) {
    return Fail("cannot prepare drive");
  }

  copied_files = 0;
  int highest = HighestSessionNumber();
  for (int number = 1; number <= highest; number++) {
    char name[kFileNameSize];
    MakeFileName(name, sizeof(name), number);
    if (text_fs.exists(name)) {
      if (!CopyToDrive(name)) {
        return Fail("cannot copy to drive");
      }
      copied_files++;
    }
  }
  if (!drive_flash.syncBlocks()) {
    return Fail("cannot prepare drive");
  }

  // Same byte order as in the boot sector, so the two can be compared byte by byte.
  uint8_t serial_bytes[4] = {
      static_cast<uint8_t>(serial & 0xFF),
      static_cast<uint8_t>((serial >> 8) & 0xFF),
      static_cast<uint8_t>((serial >> 16) & 0xFF),
      static_cast<uint8_t>(serial >> 24),
  };
  fs::File marker = text_fs.open(kDriveReadyMarker, "w");
  if (!marker) {
    return Fail("cannot write marker");
  }
  int written = static_cast<int>(marker.write(serial_bytes, 4));
  marker.close();
  if (written != 4) {
    return Fail("cannot write marker");
  }

  usb_drive.setUnitReady(true);
  return true;
}
