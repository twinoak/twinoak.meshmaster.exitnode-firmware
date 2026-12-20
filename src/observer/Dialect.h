// The observer dialect: the two messages an observer publishes, byte for byte as the observer
// firmware writes them - agessaman/MeshCore, branch observer-firmware, at d664d89df66bdacc1319900a2e2d152fa31b9dc9
// (24 October 2026), the firmware observer.gessaman.com flashes and the one meshview.dk and
// meshmapper.net already take. Every field below names the file and line it was read from in
// that tree; a field that is a string there is a string here, a field it leaves out is left out
// here, and the order is the order its ArduinoJson document was filled in, because that is the
// order ArduinoJson serialises.
//
// The packet message (src/helpers/MQTTPayloadBuilder.cpp:259-345, buildPacketMessage; the values
// it is given are from MQTTMessageBuilder.cpp:496-571, buildPacketJSONFromRaw):
//
//   timestamp    "%Y-%m-%dT%H:%M:%S.%06u+00:00" of the wall clock, UTC   MQTTMessageBuilder.cpp:288-307
//   hash         the packet hash as 16 uppercase hex                     MQTTMessageBuilder.cpp:543-547, bytesToHex :606-622
//   origin       the node's name (mqtt.origin, else the node name)       MQTTBridge.cpp:38-47
//   type         "PACKET"                                                 MQTTPayloadBuilder.cpp:300
//   direction    "rx" for a frame the radio received                      MQTTMessageBuilder.cpp:284 (at d664d89d:
//                                                                         buildPacketJSONFromRaw's `is_tx ? "tx" : "rx"`)
//                "tx" for the one message an exit node *sends* to its brokers: the node's own
//                advert (task p1.24-76, Advert.h). It forwards nothing, so there is no other.
//                **A `tx` message carries no SNR, no RSSI and no score at all**: the three are
//                written only when the direction is "rx" (MQTTPayloadBuilder.cpp:159-174 at
//                d664d89d, buildPacketMessage), and the observer firmware hands a transmitted
//                packet 0, 0 and NaN for them anyway (MQTTBridge.cpp:4215, :4413-4415). `route`
//                and `path` are written as for an rx frame, from the frame's own header - a
//                flood advert is route "F" with no path (Advert.h).
//   time         "%H:%M:%S" of the same clock read, UTC                   MQTTMessageBuilder.cpp:521-532
//   date         "%d/%m/%Y" of the same clock read, UTC                   same
//   len          the radio frame's length, as a string                    MQTTMessageBuilder.cpp:558; the string: MQTTPayloadBuilder.cpp:293,304
//   packet_type  the payload type, 0..15, as a string                     MQTTMessageBuilder.cpp:540; :294,305
//   route        "D" for a direct route, "F" for everything else          MQTTMessageBuilder.cpp:541, getRouteTypeString :597-604
//   payload_len  the payload's length, as a string                        MQTTMessageBuilder.cpp:560; :295,307
//   raw          the whole frame as uppercase hex                         MQTTMessageBuilder.cpp:534-537
//   origin_id    the node's public key, 64 uppercase hex                  examples/simple_repeater/MyMesh.cpp:1358-1362
//   SNR          "%.1f" of the radio's SNR; left out when unknown         MQTTPayloadBuilder.cpp:311-317
//   RSSI         "%d" of the radio's RSSI, truncated; left out when unknown   :318-321 (the float arrives through an int parameter)
//   score        "%d" of (int)(score * 1000); left out when unknown       :322-325
//   path         on a direct route with hops: one lowercase hex token     :328-342
//                per hop, hashSize bytes each (at most four)
//
// The status message (MQTTPayloadBuilder.cpp:177-257, buildStatusMessage; the values from
// MQTTBridge.cpp:4035-4106, publishStatus):
//
//   status            "online" (the firmware at this commit writes nothing else: no will is set)   MQTTBridge.cpp:4100
//   timestamp         as above                                                                       MQTTBridge.cpp:4056-4059
//   origin, origin_id as above                                                                       :4040, :4063
//   model             the board's name, MainBoard::getManufacturerName()                             examples/simple_repeater/MyMesh.cpp:1232
//   firmware_version  the firmware's version string                                                  :1229
//                     **This firmware's own since task p1.28-85, not the observer firmware's**: the
//                     MeshCore a stock build of the pin names itself, mm::meshcoreVersion() -
//                     "v1.19.0-a292187" - because that is what the *Firmware* column on these maps
//                     holds for every other observer, and this board's radio firmware is the one it
//                     is built from. The agent's own line stays `status`'s and the boot's.
//   radio             "%.6f,%.1f,%d,%d" of freq (MHz, a float), bw (kHz, a float), sf, cr            MQTTBridge.cpp:4061-4062
//   client_version    "meshcore/" + firmware_version upstream.                                       MQTTBridge.cpp:5117-5123
//                     **This firmware's own since task p1.28-85**: "meshmaster-agent/" + the agent's
//                     version, which is `name/version` as every other client on these maps writes
//                     one, because this firmware's client is the agent and not MeshCore.
//   repeat            "on" | "off"; left out when null. Always "off" here                            MQTTPayloadBuilder.cpp:214-216; MQTTBridge.cpp:4104
//   stats             left out entirely when nothing below is known                                  MQTTPayloadBuilder.cpp:218-254
//     battery_mv, uptime_secs, packets_sent, packets_received, errors, queue_len (each when >= 0),
//     noise_floor (when it is a reading: not -999 and not 0 - src/mesh/Receiver.h), tx_air_secs, rx_air_secs, recv_errors, internal_heap, heap_largest,
//     mqtt_slots_up, mqtt_slots_total (each when >= 0), mqtt_outage_secs (when >= 0),
//     mqtt_connect_failures, mqtt_slots_breaker (each when > 0) - integers, in this order -
//     and then this firmware's own: eth_connects, eth_link_losses, eth_address_losses (each when
//     >= 0, a board with a cable only)
//   reset_reason, last_reboot  this firmware's own, after `repeat`: what the board called its last
//                     reset, and the newest reason in its RTC reboot log (src/Health.h); each left
//                     out when unknown. Strings at the top level, so that `stats` stays integers.
//
// How the two computed numbers are made, read at the MeshCore pin this firmware builds against
// (a2921870, companion-v1.19.0), which is also what the observer branch does:
//
//   hash    SHA-256 over the payload type byte, then - for a TRACE only - the two bytes of
//           path_len (a uint16_t, Packet.h:47), then the payload; the first eight bytes of the
//           digest. mesh::Packet::calculatePacketHash, src/Packet.cpp:41-50. On the board the
//           Packet computes it (AgentMesh::logRx); here it arrives as bytes.
//   score   RadioLibWrapper::packetScoreInt(snr, sf, len), src/helpers/radiolib/RadioLibWrappers.cpp:227-245:
//           0 below the spreading factor's SNR threshold, else min(1, (snr - threshold) / 10 *
//           (1 - len / 256)). The Dispatcher computes it for every received frame
//           (src/Dispatcher.cpp:207) and hands it to logRx; packetScore() below is the same
//           arithmetic for the host, so a fixture can be held to it.
//
// The JSON is written with the library's JsonWriter rather than ArduinoJson. For every string
// these messages can carry - hex, a hostname, a version, a name of printable ASCII (the keys
// refuse anything else) - the two write the same bytes: ArduinoJson escapes the quote, the
// backslash and the five short controls (src/ArduinoJson/Json/EscapeSequence.hpp) and the
// writer does the same, and differs only on the control characters and non-ASCII the settings
// never admit. test/test_observer holds every message to a fixture written from the observer
// firmware's source by hand.
//
// Host-portable: no Arduino, no MeshCore, no network.

#pragma once

#include <cstddef>
#include <cstdint>

#include "Frame.h"

namespace mm {
namespace observer {

// MQTTPayloadBuilder.h:42: the RSSI value that means "no measurement"; SNR and score use NaN.
constexpr int kRssiUnknown = -32768;

// The message buffer a caller needs: the frame as hex (2 * 255), the path as tokens (64 hops of
// "xx", quotes and commas), the fields - comfortably under this.
constexpr size_t kPacketMessageCap = 1280;
constexpr size_t kStatusMessageCap = 1024;  // 768 until reset_reason, last_reboot and the eth_* stats
constexpr size_t kTimestampCap = 40;

struct PacketFields {
  const char* origin = "";
  const char* originId = "";   // the node's public key as 64 uppercase hex
  uint32_t atEpoch = 0;        // the wall clock, UTC seconds
  uint32_t atMicros = 0;       // the same read's microseconds, 0..999999 (clamped)
  const uint8_t* raw = nullptr;
  size_t rawLen = 0;
  const uint8_t* hash = nullptr;  // kHashSize bytes, or nullptr for an all-zero hash
  const char* direction = "rx";   // "rx", or "tx" for the node's own advert; see above
  float snr = 0;               // NaN to leave SNR out; not written at all when direction is "tx"
  float rssi = 0;              // kRssiUnknown to leave RSSI out; the same
  float score = 0;             // NaN to leave score out; the same
};

// The packet message into `out`: its length, or 0 when the frame does not parse or the buffer is
// too small - and then `out` is "" rather than half a message (MQTTPayloadBuilder.cpp:161-173).
size_t formatPacket(const PacketFields& f, char* out, size_t cap);

struct StatusFields {
  const char* status = "online";
  const char* origin = "";
  const char* originId = "";
  const char* model = "";
  const char* firmwareVersion = "";  // mm::meshcoreVersion()
  const char* radio = "";          // formatRadio()
  const char* clientVersion = "";  // formatClientVersion()
  uint32_t atEpoch = 0;
  uint32_t atMicros = 0;
  const char* repeat = "off";      // nullptr leaves the field out
  // The stats, each with the observer firmware's own "unknown" sentinel (MQTTPayloadBuilder.h:58-70).
  int batteryMv = -1;
  int uptimeSecs = -1;
  int packetsSent = -1;
  int packetsReceived = -1;
  int errors = -1;
  int queueLen = -1;
  // -999 is *not measured*; 0 is what MeshCore leaves behind an AGC reset until the sampling has
  // converged again, and is left out of the message too (task p1.18-66, src/mesh/Receiver.h).
  int noiseFloor = -999;
  int txAirSecs = -1;
  int rxAirSecs = -1;
  int recvErrors = -1;
  int internalHeap = -1;
  int heapLargest = -1;
  int mqttSlotsUp = -1;
  int mqttSlotsTotal = -1;
  int mqttOutageSecs = -1;
  int mqttConnectFailures = -1;
  int mqttSlotsBreaker = -1;
  // This firmware's own, after everything above (the observer firmware has none of them):
  int ethConnects = -1;       // stats.eth_connects, when >= 0
  int ethLinkLosses = -1;     // stats.eth_link_losses, when >= 0
  int ethAddressLosses = -1;  // stats.eth_address_losses, when >= 0
  const char* resetReason = nullptr;  // "reset_reason", after "repeat"; nullptr or "" leaves it out
  const char* lastReboot = nullptr;   // "last_reboot", after it; the same
};

size_t formatStatus(const StatusFields& f, char* out, size_t cap);

// The neighbours message (task p1.8-33; MQTTPayloadBuilder.cpp:216-322 at d664d89d, buildNeighborsMessage,
// with the values finishNeighborDiscover in examples/simple_repeater/MyMesh.cpp:2184-2258 gives it):
//
//   timestamp          as above                                              buildNeighborsMessageBase :229
//   origin, origin_id  as above                                              :230-231
//   total_neighbors    the table's count when the cycle began                :233
//   queried_neighbors  scope requests actually sent                          :234
//   truncated          entries were dropped: the cap of kNeighbourCap, or the buffer   :235, :316
//   self               { scopes: the node's own flood regions - "" here, an exit node forwards no
//                        flood - and default_scope: `flood.scope`, or "*" }   :238-240
//   neighbors          [ { pubkey (64 uppercase hex), snr (dB, a number), heard_secs_ago (an integer;
//                        the observer firmware writes null before its clock is set, this one counts on
//                        the uptime clock and always knows), scopes, status } ]   addNeighborsMessageEntry :244-258
//
// The entries are written in the order given, which the sweep makes newest first (Neighbours.h),
// and the list stops before the entry that would not fit `cap`, with `truncated` true - the
// observer firmware's own rule (:311-317), so the head of the list is the useful end.
constexpr size_t kNeighboursMessageCap = 10240;  // MQTTBridge.h:691, NEIGHBORS_JSON_BUFFER_SIZE with PSRAM: the task's 10 KB
constexpr size_t kNeighbourEntryCap = 512;       // one entry: a key, 256 characters of scopes, the rest

struct NeighbourField {
  const char* pubkeyHex = "";   // 64 uppercase hex
  float snr = 0;                // dB
  uint32_t heardSecsAgo = 0;
  const char* scopes = "";
  const char* status = "";      // "responded" | "timeout" | "send_failed"
};

struct NeighboursFields {
  const char* origin = "";
  const char* originId = "";
  uint32_t atEpoch = 0;
  uint32_t atMicros = 0;
  int totalNeighbours = 0;
  int queriedNeighbours = 0;
  const char* selfScopes = "";
  const char* defaultScope = "*";
  const NeighbourField* entries = nullptr;
  int count = 0;
};

// The neighbours message into `out`: its length, or 0 when not even the header fits. `written`
// (optional) is how many entries went in, and `truncated` whether any were left out.
size_t formatNeighbours(const NeighboursFields& f, char* out, size_t cap, int* written = nullptr, bool* truncated = nullptr);

// "%Y-%m-%dT%H:%M:%S.%06u+00:00" of a UTC clock read (MQTTMessageBuilder.cpp:288-307).
void formatTimestamp(uint32_t epoch, uint32_t micros, char* out, size_t cap);

// The status message's radio field: "%.6f,%.1f,%d,%d" (MQTTBridge.cpp:4061-4062). The two
// floats are floats there (NodePrefs::freq and ::bw, src/helpers/CommonCLI.h:32,46 at the pin),
// so 869.618 is written as a float writes it: 869.617981.
void formatRadio(float freqMHz, float bwKHz, int sf, int cr, char* out, size_t cap);

// "meshmaster-agent/<agentVersion>": the status message's client_version and the token's `client`
// claim. This firmware's own text since task p1.28-85 and no longer the observer firmware's
// "meshcore/<firmware_version>" (MQTTBridge.cpp:5117-5123), because the client here is the agent.
// `agentVersion` is meshmaster_agent_version(), the release's "X.Y.Z+<sha7>".
void formatClientVersion(const char* agentVersion, char* out, size_t cap);

// RadioLibWrapper::packetScoreInt at the pin, for the host: the rebroadcast score in 0..1.
float packetScore(float snr, int sf, int packetLen);

// Uppercase hex of `len` bytes into `out`; "" when it does not fit (bytesToHex :606-622).
void hexUpper(const uint8_t* bytes, size_t len, char* out, size_t cap);

}  // namespace observer
}  // namespace mm
