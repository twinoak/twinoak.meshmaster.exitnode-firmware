#include "Advert.h"

#include <cstring>

// rweather/Crypto's SHA-256: the one MeshCore's Packet.cpp hashes a packet with, pinned in
// platformio.ini's [libs] and compiled for the host build by tools/pio/meshcore_private_libs.py
// (src/mesh/TransportScope.cpp takes it the same way).
#include <SHA256.h>

namespace mm {
namespace observer {

namespace {

// mesh::validUtf8PrefixLength, helpers/UTF8Helpers.h at 81dbae59: how many bytes of `text` are
// whole UTF-8 characters within `maxBytes`. AdvertDataBuilder::encodeTo cuts the name with this
// (AdvertDataHelpers.cpp:21), so the cut here has to be the same one - `mqtt.origin` is printable
// ASCII (src/settings/Keys.cpp), where this is a cut between characters by itself, but the rule
// is upstream's and is kept whole rather than assumed away.
size_t validUtf8PrefixLength(const char* text, size_t maxBytes) {
  if (text == nullptr) return 0;
  size_t offset = 0;
  while (text[offset] != '\0') {
    const uint8_t first = static_cast<uint8_t>(text[offset]);
    size_t length = 0;
    if (first <= 0x7F) {
      length = 1;
    } else if (first >= 0xC2 && first <= 0xDF) {
      length = 2;
    } else if (first >= 0xE0 && first <= 0xEF) {
      length = 3;
    } else if (first >= 0xF0 && first <= 0xF4) {
      length = 4;
    } else {
      break;
    }
    if (offset + length > maxBytes) break;
    bool complete = true;
    for (size_t i = 1; i < length; i++) {
      if (text[offset + i] == '\0' || (static_cast<uint8_t>(text[offset + i]) & 0xC0) != 0x80) {
        complete = false;
        break;
      }
    }
    if (!complete) break;
    if (length == 3) {
      const uint8_t second = static_cast<uint8_t>(text[offset + 1]);
      if ((first == 0xE0 && second < 0xA0) || (first == 0xED && second > 0x9F)) break;
    } else if (length == 4) {
      const uint8_t second = static_cast<uint8_t>(text[offset + 1]);
      if ((first == 0xF0 && second < 0x90) || (first == 0xF4 && second > 0x8F)) break;
    }
    offset += length;
  }
  return offset;
}

// int32 little-endian, as AdvertDataBuilder's memcpy of an int32_t writes it on either board
// (both are little-endian, and so is every host this builds on).
void writeInt32(uint8_t* out, int32_t value) {
  const uint32_t bits = static_cast<uint32_t>(value);
  out[0] = static_cast<uint8_t>(bits & 0xFF);
  out[1] = static_cast<uint8_t>((bits >> 8) & 0xFF);
  out[2] = static_cast<uint8_t>((bits >> 16) & 0xFF);
  out[3] = static_cast<uint8_t>((bits >> 24) & 0xFF);
}

void writeUint32(uint8_t* out, uint32_t value) { writeInt32(out, static_cast<int32_t>(value)); }

}  // namespace

size_t advertNameBytes(const char* name) { return validUtf8PrefixLength(name, kAdvertNameCap); }

size_t encodeAdvertData(const AdvertFields& f, uint8_t out[kAdvertDataCap]) {
  // AdvertDataHelpers.cpp:4-29, in its own order: the flags byte, the position, then the name.
  // The two FEAT masks are never set - the builder sets one only for a non-zero extra, and a
  // companion advertises none - so the name begins at nine.
  out[0] = kAdvTypeChat | kAdvLatLonMask;
  size_t i = 1;
  writeInt32(&out[i], f.latMicro);
  i += 4;
  writeInt32(&out[i], f.lonMicro);
  i += 4;
  const size_t nameLen = validUtf8PrefixLength(f.name, kAdvertDataCap - i);
  if (nameLen > 0) {
    out[0] |= kAdvNameMask;
    std::memcpy(&out[i], f.name, nameLen);
    i += nameLen;
  }
  return i;
}

size_t buildAdvert(const AdvertFields& f, Signer& signer, uint8_t* out, size_t cap, uint8_t hash[kHashSize]) {
  if (out == nullptr || hash == nullptr || f.publicKey == nullptr || f.atEpoch == 0) return 0;

  uint8_t appData[kAdvertDataCap];
  const size_t appLen = encodeAdvertData(f, appData);
  const size_t payloadLen = kPublicKeySize + 4 + kSignatureSize + appLen;
  if (cap < 2 + payloadLen) return 0;

  // Mesh.cpp:637-650 (sendFlood) and Packet.cpp:51-63 (writeTo): the header a flood advert goes
  // out with, and a path of no hops at the width this board's floods state (Advert.h).
  out[0] = kAdvertHeader;
  out[1] = kAdvertPathLen;

  // Mesh.cpp:404-438 (createAdvert): the key, the timestamp, the signature's room, the app data.
  uint8_t* payload = out + 2;
  size_t at = 0;
  std::memcpy(&payload[at], f.publicKey, kPublicKeySize);
  at += kPublicKeySize;
  writeUint32(&payload[at], f.atEpoch);
  at += 4;
  uint8_t* signature = &payload[at];
  at += kSignatureSize;
  std::memcpy(&payload[at], appData, appLen);
  at += appLen;

  // The signed message is the key, the timestamp and the app data - the payload without the
  // signature's own bytes (Mesh.cpp:426-436).
  uint8_t message[kPublicKeySize + 4 + kAdvertDataCap];
  std::memcpy(&message[0], f.publicKey, kPublicKeySize);
  writeUint32(&message[kPublicKeySize], f.atEpoch);
  std::memcpy(&message[kPublicKeySize + 4], appData, appLen);
  if (!signer.sign(message, kPublicKeySize + 4 + appLen, signature)) return 0;

  // Packet.cpp:41-50: SHA-256 over the payload type byte, then the payload; the first eight
  // bytes. An advert is not a TRACE, so no path_len goes into it.
  SHA256 sha;
  const uint8_t type = static_cast<uint8_t>((kAdvertHeader >> 2) & 0x0F);
  sha.reset();
  sha.update(&type, 1);
  sha.update(payload, at);
  uint8_t digest[32];
  sha.finalize(digest, sizeof digest);
  std::memcpy(hash, digest, kHashSize);

  return 2 + at;
}

}  // namespace observer
}  // namespace mm
