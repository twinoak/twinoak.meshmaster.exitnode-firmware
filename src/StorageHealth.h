// A board that cannot keep what it is told says so, in one line (task p1.30-87).
//
// 0.7.11's image for a ThinkNode M7 could not be provisioned, and what the board printed was
// `error: meshmaster.token could not be stored in NVS` to one command and nothing at all at the
// other end: the one line that said the settings had not opened went to the serial port before the
// log existed, so `dump` did not have it, and `status` said `identity none` without saying why.
// Three different things had gone wrong and the board named none of them.
//
// So the three are collected here, and they are three because each is found somewhere else at
// boot:
//
//   the settings      `SettingsStore::begin()` returned false: NVS did not open, and every `set`
//                     will be refused.
//   the identity      the new key could not be saved to the file system, so this board is somebody
//                     new after every restart - and meshmaster.dk has to be told its key again.
//   the flash itself  the partition table's sector read through the flash driver and read through
//                     the memory map are not the same bytes (src/platform/PartitionTable.h). That
//                     is the fault underneath the other two: the driver is reading at the wrong
//                     clock and hands back bytes that are not on the flash, with no error, while
//                     the code keeps running because it comes through the map.
//
// All three mean the same thing to a person at a window - nothing typed will be kept - so they are
// **one line, at the top of `status`**, naming which of them it was. A board where none of them
// went wrong has no line at all and prints exactly what it printed before. Each of them is also an
// error line in the log where it is found, which is what puts it in `dump`.
//
// Portable and host-tested (test/test_storage_health). Nothing here reads a board.

#pragma once

#include <cstddef>

namespace mm {

class StorageHealth {
 public:
  // The three, as they are found. Each may be called more than once; the line does not grow.
  void settingsCouldNotBeOpened();
  void theIdentityCouldNotBeSaved();
  // `atByte` is the first byte of the table's sector the two ways of reading it disagree about.
  void theDriverDisagreesWithTheMap(size_t atByte);

  // True while any of the three has been reported: `status` prints the line above everything else
  // while it is so, and it never goes away by itself - none of the three can come right without a
  // restart.
  bool cannotStore() const { return causes_ != 0; }

  // The one line, or "" while nothing is wrong.
  const char* line() const { return line_; }

 private:
  void compose();

  enum : unsigned { kSettings = 1u, kIdentity = 2u, kDriver = 4u };

  unsigned causes_ = 0;
  size_t atByte_ = 0;
  char line_[220] = {0};
};

}  // namespace mm
