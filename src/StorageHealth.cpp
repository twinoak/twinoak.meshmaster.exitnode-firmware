#include "StorageHealth.h"

#include <cstdio>

namespace mm {

namespace {

// What each of the three is called in the line, in the order a boot meets them.
const char* phrase(unsigned cause) {
  switch (cause) {
    case 1u:
      return "NVS could not be opened";
    case 2u:
      return "the identity could not be saved";
    default:
      break;
  }
  return "";
}

}  // namespace

void StorageHealth::settingsCouldNotBeOpened() {
  causes_ |= kSettings;
  compose();
}

void StorageHealth::theIdentityCouldNotBeSaved() {
  causes_ |= kIdentity;
  compose();
}

void StorageHealth::theDriverDisagreesWithTheMap(size_t atByte) {
  // The first byte reported wins: a second call is the same fault seen again, and a later byte
  // says nothing more than the first one did.
  if ((causes_ & kDriver) == 0) atByte_ = atByte;
  causes_ |= kDriver;
  compose();
}

void StorageHealth::compose() {
  if (causes_ == 0) {
    line_[0] = '\0';
    return;
  }
  char causes[160];
  size_t at = 0;
  causes[0] = '\0';
  for (unsigned bit = kSettings; bit <= kIdentity; bit <<= 1) {
    if ((causes_ & bit) == 0) continue;
    const int n = std::snprintf(causes + at, sizeof causes - at, "%s%s", at == 0 ? "" : "; ", phrase(bit));
    if (n > 0) at += static_cast<size_t>(n);
    if (at >= sizeof causes) {
      at = sizeof causes - 1;
      break;
    }
  }
  if ((causes_ & kDriver) != 0) {
    // Its own words, because it is the fault and not a symptom: two ways of reading the one sector
    // both this board and the bootloader read, disagreeing (task p1.30-87, deliverable 6).
    std::snprintf(causes + at, sizeof causes - at,
                  "%sthe flash driver and the memory map disagree at byte 0x%03X of the table's sector",
                  at == 0 ? "" : "; ", static_cast<unsigned>(atByte_));
  }
  std::snprintf(line_, sizeof line_, "cannot store: %s - nothing you type will be kept", causes);
}

}  // namespace mm
