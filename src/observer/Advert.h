// The node's own advert, built here and published to the brokers - and to nothing else (task
// p1.24-76). meshview.dk draws an observer's position from the node record of the same public
// key, and it fills a node record from that node's adverts; an exit node sends none, so it has
// no record and its observer no position. So it makes one of its own and publishes it as a `tx`
// packet message, which is what the observer firmware's `mqtt.tx advert` - its default - does
// with the self-advert its radio has just sent (MQTTBridge.cpp:3651-3671 at d664d89d).
//
// **Nothing of this goes on the air.** There is no packet pool here, no dispatcher and no
// airtime: the bytes are built into the caller's buffer, formatted into a message and forgotten.
// Thomas's choice, 3 December: the brokers only.
//
// The bytes are MeshCore's at this repository's pin (a2921870, companion-v1.19.0), read from the
// source on disk and cited line by line, as src/observer/Frame.h reads a received frame's layout
// and src/mesh/TransportScope.cpp computes a flood scope's code - because everything under
// src/observer/ compiles on a host and is held there by test/test_observer, and MeshCore's own
// `AdvertDataBuilder` and `Mesh::createAdvert` need `Mesh.h`, a packet pool and Arduino:
//
//   the app data   AdvertDataHelpers.cpp:4-29, AdvertDataBuilder::encodeTo
//                    [0]      the advert type, with ADV_LATLON_MASK and ADV_NAME_MASK set
//                             (AdvertDataHelpers.h:7-17)
//                    [1..5)   the latitude as whole microdegrees, int32 little-endian
//                    [5..9)   the longitude, the same
//                    [9..]    the name, as many whole UTF-8 characters as the 32 bytes of
//                             MAX_ADVERT_DATA_SIZE have room for after the above - 23 of them -
//                             cut by mesh::validUtf8PrefixLength (helpers/UTF8Helpers.h)
//   the payload    Mesh.cpp:404-438, Mesh::createAdvert
//                    [0..32)  the node's public key
//                    [32..36) the clock's time, uint32 little-endian - read anew every time, so
//                             the advert's timestamp moves and the site's *last seen* with it
//                    [36..100) the Ed25519 signature over the public key, that timestamp and the
//                             app data - never over the signature's own bytes
//                    [100..]  the app data
//   the frame      Mesh.cpp:637-661 (sendFlood) and Packet.cpp:51-63 (writeTo)
//                    [0]      the header: PAYLOAD_TYPE_ADVERT (4) shifted up two bits, with
//                             ROUTE_TYPE_FLOOD (1) in the low two - 0x11, which is the header a
//                             flood advert is transmitted with and so the one the observer
//                             firmware publishes; `route` in the message is then "F"
//                    [1]      path_len: the width this board's floods go out at and no hops -
//                             setPathHashSizeAndCount(kFloodPathHashSize, 0), which is 0x40 at
//                             the two bytes of meshmaster.dk's D-33 (task p1.27-80). MeshCore's
//                             own default is one byte and was this frame's until that task; the
//                             site reads a node's width off its advert, so an advert of a
//                             two-byte node says two
//                    [2..]    the payload. No transport codes: ROUTE_TYPE_FLOOD carries none
//                             (Packet.h:67), and a self-advert of ours is unscoped
//   the hash       Packet.cpp:41-50, calculatePacketHash: SHA-256 over the payload type byte and
//                  then the payload, the first eight bytes of the digest
//
// The signature goes through the Signer of Token.h, whose board implementation is
// mesh::LocalIdentity::sign and nothing else: the private key never leaves the identity.
//
// Host-portable: no Arduino, no MeshCore, no network. rweather/Crypto's SHA-256 - the one
// MeshCore hashes with - as src/mesh/TransportScope.cpp uses it.

#pragma once

#include <cstddef>
#include <cstdint>

#include <agent/IMesh.h>

#include "Frame.h"
#include "Token.h"

namespace mm {
namespace observer {

constexpr size_t kAdvertDataCap = 32;  // MeshCore.h MAX_ADVERT_DATA_SIZE at a2921870
constexpr size_t kPublicKeySize = 32;  // MeshCore.h PUB_KEY_SIZE

// AdvertDataHelpers.h:7-17. An exit node is a companion on the mesh - it hears adverts and
// forwards nothing (src/mesh/AgentMesh.h) - so it advertises as one.
constexpr uint8_t kAdvTypeChat = 0x01;
constexpr uint8_t kAdvLatLonMask = 0x10;
constexpr uint8_t kAdvNameMask = 0x80;

// Packet.h:8-23: (PAYLOAD_TYPE_ADVERT << PH_TYPE_SHIFT) | ROUTE_TYPE_FLOOD.
constexpr uint8_t kAdvertHeader = 0x11;

// The `path_len` byte of a flood advert of **this** node: no hops, at the width every flood this
// board originates goes out at. Mesh::sendFlood calls setPathHashSizeAndCount(path_hash_size, 0)
// on every packet it floods (Mesh.cpp:637-650 at a2921870) and Packet.h:83 encodes that as
// ((sz - 1) << 6) | n, so the width is the byte's top two bits plus one and the hop count its low
// six. The width is `mm::kFloodPathHashSize` (agent/IMesh.h) - the number AgentMesh floods at,
// never a second literal - which is two by meshmaster.dk's D-33, so this byte is 0x40 and not
// MeshCore's default 0x00. meshview.dk reads a node's width off its advert.
constexpr uint8_t kAdvertPathLen = static_cast<uint8_t>((kFloodPathHashSize - 1) << 6);

// How many bytes of the name an advert that carries a position has room for: the 32 of
// MAX_ADVERT_DATA_SIZE less the flags byte and the two int32 degrees. `mqtt.origin` takes 31
// characters, so a longer name is cut - at a whole character, and docs/observer.md says so.
constexpr size_t kAdvertNameCap = kAdvertDataCap - 1 - 4 - 4;

// The frame: two header bytes, the key, the timestamp, the signature and the app data.
constexpr size_t kAdvertFrameCap = 2 + kPublicKeySize + 4 + kSignatureSize + kAdvertDataCap;

struct AdvertFields {
  const uint8_t* publicKey = nullptr;  // kPublicKeySize bytes of the node's own identity
  const char* name = "";               // mqtt.origin, or its fallback
  int32_t latMicro = 0;                // whole microdegrees, which is what the advert carries
  int32_t lonMicro = 0;
  uint32_t atEpoch = 0;                // the clock's time; 0 is no clock and builds nothing
};

// The app data into `out`: its length (always at least 9 - the flags byte and the position).
size_t encodeAdvertData(const AdvertFields& f, uint8_t out[kAdvertDataCap]);

// The whole frame into `out` and its packet hash into `hash`: the frame's length, or 0 when a
// field is missing, the buffer is too small or the signer refused. `out` is untouched on 0.
size_t buildAdvert(const AdvertFields& f, Signer& signer, uint8_t* out, size_t cap, uint8_t hash[kHashSize]);

// How many bytes of `name` an advert with a position carries: the whole-character cut above.
size_t advertNameBytes(const char* name);

}  // namespace observer
}  // namespace mm
