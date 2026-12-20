// The observer dialect (tasks/phase-1.7/26): the packet and status formatters held to fixtures
// written by hand from the observer firmware's source, byte for byte; the topics to the template;
// the sign-in token to a signature MeshCore's own ed25519 verifies, and its header and claims
// decoded back to the fixture's JSON; the Danish guide's lines fed to the console parser and
// resolved into the two slots they mean; and a grep that nothing in src/observer/ opens a socket.
//
// The fixtures are test/test_observer/fixtures/*.fixture: '#' lines of citations, then key=value
// lines, the last of them `expected=` with the message as the observer firmware would publish
// it. Nothing here needs a board, a radio or a network.

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <SHA256.h>    // rweather/Crypto, as src/observer/Advert.cpp takes it
#include <ed_25519.h>  // MeshCore's lib/ed25519 at the pin, compiled into this build by tools/pio/meshcore_private_libs.py

#include "console/Parser.h"
#include "observer/Advert.h"
#include "observer/Config.h"
#include "observer/Dialect.h"
#include "observer/Frame.h"
#include "observer/Neighbours.h"
#include "observer/Presets.h"
#include "observer/Token.h"
#include "observer/Topics.h"
#include "settings/Keys.h"
#include "version.h"

#ifndef PROJECT_DIR
#error "PROJECT_DIR must be defined; platformio.ini's [env:native] does it"
#endif

using namespace mm::observer;

namespace {

namespace fs = std::filesystem;

const std::string kFixtures = std::string(PROJECT_DIR) + "/test/test_observer/fixtures/";

std::map<std::string, std::string> readFixture(const std::string& name) {
  std::ifstream in(kFixtures + name + ".fixture");
  EXPECT_TRUE(in.is_open()) << kFixtures << name;
  std::map<std::string, std::string> kv;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    kv[line.substr(0, eq)] = line.substr(eq + 1);
  }
  return kv;
}

std::vector<uint8_t> fromHex(const std::string& hex) {
  std::vector<uint8_t> out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
  return out;
}

// A fixed identity for the token tests: MeshCore's keypair from a seed, as LocalIdentity(RNG*)
// makes one (src/Identity.cpp:61-65 at the pin) - the seed here is a constant, so the keys are
// the same in every run. Nothing of the private key reaches a token (held below).
struct FixedIdentity : public Signer {
  uint8_t pub[32];
  uint8_t prv[64];
  FixedIdentity() {
    uint8_t seed[32];
    for (int i = 0; i < 32; i++) seed[i] = static_cast<uint8_t>(0x5A ^ (i * 7));
    ed25519_create_keypair(pub, prv, seed);
  }
  bool sign(const uint8_t* msg, size_t len, uint8_t sig[kSignatureSize]) override {
    ed25519_sign(sig, msg, len, pub, prv);
    return true;
  }
  std::string pubHex() const {
    char hex[65];
    hexUpper(pub, 32, hex, sizeof hex);
    return hex;
  }
  std::string prvHex() const {
    char hex[129];
    hexUpper(prv, 64, hex, sizeof hex);
    return hex;
  }
};

std::vector<std::string> split(const std::string& s, char c) {
  std::vector<std::string> parts;
  size_t start = 0;
  for (;;) {
    const size_t at = s.find(c, start);
    parts.push_back(s.substr(start, at == std::string::npos ? std::string::npos : at - start));
    if (at == std::string::npos) break;
    start = at + 1;
  }
  return parts;
}

std::string decode(const std::string& b64) {
  std::vector<uint8_t> out(b64.size());
  const size_t n = base64UrlDecode(b64.c_str(), b64.size(), out.data(), out.size());
  return std::string(reinterpret_cast<const char*>(out.data()), n);
}

// The Danish guide of tasks/phase-1.7/README.md, line for line, with the two placeholders filled
// (an IATA code and a 64-hex owner key) as a person would fill them.
const char* const kDanishGuide[] = {
    "set timezone CEST",
    "set bridge.source rx",
    "reboot",
    "set wifi.ssid navn_ssid",
    "set wifi.pwd password",
    "reboot",
    "set mqtt.iata AAR",
    "set mqtt.owner 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
    "set mqtt1.preset custom",
    "set mqtt1.server wss://mqtt.meshview.dk:443/mqtt",
    "set mqtt1.audience mqtt.meshview.dk",
    "set mqtt1.topic meshcore/{iata}/{device}/{type}",
    "set mqtt2.preset meshmapper",
    "reboot",
};

}  // namespace

// ---- the packet message ---------------------------------------------------------------------

class PacketFixture : public ::testing::TestWithParam<const char*> {};

TEST_P(PacketFixture, TheFormatterWritesTheObserverFirmwaresBytes) {
  const auto kv = readFixture(GetParam());
  ASSERT_FALSE(kv.empty());
  const std::vector<uint8_t> raw = fromHex(kv.at("raw"));
  const std::vector<uint8_t> hash = fromHex(kv.at("hash"));
  ASSERT_EQ(kHashSize, hash.size());

  const int sf = std::stoi(kv.at("sf"));
  const float snr = std::stof(kv.at("snr"));
  const float score = packetScore(snr, sf, static_cast<int>(raw.size()));
  // A `tx` fixture carries no score: the message leaves the three radio numbers out, so there is
  // nothing for the formula to be held to (packet-tx-advert.fixture).
  if (kv.count("score1000") != 0) {
    EXPECT_EQ(std::stoi(kv.at("score1000")), static_cast<int>(score * 1000)) << "the score formula";
  }

  // "rx" unless the fixture says otherwise (task p1.24-76).
  const std::string direction = kv.count("direction") != 0 ? kv.at("direction") : std::string("rx");

  PacketFields f;
  f.direction = direction.c_str();
  f.origin = kv.at("origin").c_str();
  f.originId = kv.at("originId").c_str();
  f.atEpoch = static_cast<uint32_t>(std::stoul(kv.at("epoch")));
  f.atMicros = static_cast<uint32_t>(std::stoul(kv.at("micros")));
  f.raw = raw.data();
  f.rawLen = raw.size();
  f.hash = hash.data();
  f.snr = snr;
  f.rssi = std::stof(kv.at("rssi"));
  f.score = score;

  char out[kPacketMessageCap];
  const size_t n = formatPacket(f, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(kv.at("expected"), std::string(out, n));
  EXPECT_EQ(n, std::strlen(out));
}

INSTANTIATE_TEST_SUITE_P(Fixtures, PacketFixture,
                         ::testing::Values("packet-flood-advert", "packet-direct-txt", "packet-transport-direct-trace",
                                           "packet-transport-flood-req", "packet-tx-advert"));

TEST(Packet, ATxMessageCarriesNoSnrNoRssiAndNoScoreEvenWhenTheyAreKnown) {
  // MQTTPayloadBuilder.cpp:159-174 at d664d89d: the three are written inside
  // `if (direction && strcmp(direction, "rx") == 0)` and nowhere else. The fixture is given a
  // real SNR, a real RSSI and a real score, and its expected message has none of the three; this
  // says the same thing of the field names, so that a reordering cannot hide it.
  const auto kv = readFixture("packet-tx-advert");
  const std::vector<uint8_t> raw = fromHex(kv.at("raw"));
  const std::vector<uint8_t> hash = fromHex(kv.at("hash"));
  PacketFields f;
  f.direction = "tx";
  f.origin = kv.at("origin").c_str();
  f.originId = kv.at("originId").c_str();
  f.atEpoch = static_cast<uint32_t>(std::stoul(kv.at("epoch")));
  f.atMicros = static_cast<uint32_t>(std::stoul(kv.at("micros")));
  f.raw = raw.data();
  f.rawLen = raw.size();
  f.hash = hash.data();
  f.snr = std::stof(kv.at("snr"));
  f.rssi = std::stof(kv.at("rssi"));
  f.score = 1.0f;
  char out[kPacketMessageCap];
  ASSERT_GT(formatPacket(f, out, sizeof out), 0u);
  const std::string text(out);
  EXPECT_EQ(kv.at("expected"), text);
  EXPECT_EQ(std::string::npos, text.find("SNR"));
  EXPECT_EQ(std::string::npos, text.find("RSSI"));
  EXPECT_EQ(std::string::npos, text.find("score"));
  EXPECT_NE(std::string::npos, text.find("\"direction\":\"tx\""));
  // The same frame as an rx message is the message it always was: the direction is the only
  // thing that moves, and the three numbers come back with it.
  f.direction = "rx";
  ASSERT_GT(formatPacket(f, out, sizeof out), 0u);
  const std::string asRx(out);
  EXPECT_NE(std::string::npos, asRx.find("\"SNR\":\"9.5\""));
  EXPECT_NE(std::string::npos, asRx.find("\"RSSI\":\"-84\""));
  EXPECT_NE(std::string::npos, asRx.find("\"score\":\"1000\""));
  EXPECT_NE(std::string::npos, asRx.find("\"direction\":\"rx\""));
}

TEST(Packet, TheThreeRadioNumbersAreLeftOutWhenUnknownAndNothingElseMoves) {
  // MQTTPayloadBuilder.cpp:311-326: NaN SNR, the RSSI sentinel and NaN score each drop their field.
  const auto kv = readFixture("packet-flood-advert");
  const std::vector<uint8_t> raw = fromHex(kv.at("raw"));
  const std::vector<uint8_t> hash = fromHex(kv.at("hash"));
  PacketFields f;
  f.origin = kv.at("origin").c_str();
  f.originId = kv.at("originId").c_str();
  f.atEpoch = static_cast<uint32_t>(std::stoul(kv.at("epoch")));
  f.atMicros = static_cast<uint32_t>(std::stoul(kv.at("micros")));
  f.raw = raw.data();
  f.rawLen = raw.size();
  f.hash = hash.data();
  f.snr = NAN;
  f.rssi = static_cast<float>(kRssiUnknown);
  f.score = NAN;
  char out[kPacketMessageCap];
  ASSERT_GT(formatPacket(f, out, sizeof out), 0u);
  const std::string expected = kv.at("expected");
  const std::string tail = ",\"SNR\":\"9.5\",\"RSSI\":\"-84\",\"score\":\"1000\"}";
  ASSERT_EQ(expected.size() - tail.size(), expected.rfind(tail));
  EXPECT_EQ(expected.substr(0, expected.size() - tail.size()) + "}", std::string(out));
}

TEST(Packet, ABufferTooSmallGivesNothingNotHalfAMessage) {
  const auto kv = readFixture("packet-direct-txt");
  const std::vector<uint8_t> raw = fromHex(kv.at("raw"));
  PacketFields f;
  f.raw = raw.data();
  f.rawLen = raw.size();
  char out[200];
  EXPECT_EQ(0u, formatPacket(f, out, sizeof out));
  EXPECT_STREQ("", out);
}

TEST(Packet, AFrameMeshCoreWouldRefuseIsNoMessage) {
  PacketFields f;
  char out[kPacketMessageCap];
  const uint8_t pathMode3[] = {0x0A, 0xC1, 0x01, 0x02, 0x03, 0x04, 0x05};  // hash size 4: reserved
  f.raw = pathMode3;
  f.rawLen = sizeof pathMode3;
  EXPECT_EQ(0u, formatPacket(f, out, sizeof out));
  const uint8_t tooShort[] = {0x0A, 0x43, 0xAA};  // claims six path bytes, has one
  f.raw = tooShort;
  f.rawLen = sizeof tooShort;
  EXPECT_EQ(0u, formatPacket(f, out, sizeof out));
  const uint8_t noPayload[] = {0x11, 0x00};
  f.raw = noPayload;
  f.rawLen = sizeof noPayload;
  EXPECT_EQ(0u, formatPacket(f, out, sizeof out));
  std::vector<uint8_t> tooLong(2 + 185, 0x00);
  tooLong[0] = 0x11;
  f.raw = tooLong.data();
  f.rawLen = tooLong.size();
  EXPECT_EQ(0u, formatPacket(f, out, sizeof out));
  f.rawLen = 2 + 184;  // MAX_PACKET_PAYLOAD exactly is fine
  EXPECT_GT(formatPacket(f, out, sizeof out), 0u);
}

TEST(Frame, TheLayoutIsReadAsPacketReadFromReadsIt) {
  Frame fr;
  const uint8_t transportDirect[] = {0x27, 0x12, 0x34, 0x56, 0x78, 0x02, 0x5A, 0x5B, 0x01, 0x02, 0x03};
  ASSERT_TRUE(parseFrame(transportDirect, sizeof transportDirect, fr));
  EXPECT_EQ(9, fr.payloadType());
  EXPECT_TRUE(fr.routeDirect());
  EXPECT_TRUE(fr.hasTransportCodes());
  EXPECT_EQ(1, fr.hashSize());
  EXPECT_EQ(2, fr.hopCount());
  EXPECT_EQ(transportDirect + 6, fr.path);
  EXPECT_EQ(3, fr.payloadLen);
  EXPECT_EQ(transportDirect + 8, fr.payload);

  const uint8_t version2[] = {0x91, 0x00, 0x01};  // PAYLOAD_VER above 1: Dispatcher.cpp:152
  EXPECT_FALSE(parseFrame(version2, sizeof version2, fr));
}

TEST(Score, IsMeshCoresPacketScoreIntAtThePin) {
  // RadioLibWrappers.cpp:224-242: SF 8's threshold is -10 dB; (snr + 10) / 10 * (1 - len / 256), clamped.
  EXPECT_FLOAT_EQ(0.0f, packetScore(-10.5f, 8, 40));
  EXPECT_FLOAT_EQ(0.0f, packetScore(0.0f, 6, 40));  // below SF 7: 0 (:231)
  EXPECT_FLOAT_EQ(1.0f, packetScore(9.5f, 8, 32));
  EXPECT_NEAR(0.578906f, packetScore(-3.5f, 8, 28), 1e-6f);
  EXPECT_NEAR((5.0 + 7.5) / 10.0 * (1 - 100 / 256.0), packetScore(5.0f, 7, 100), 1e-6);
  EXPECT_NEAR(0.1 * (1 - 10 / 256.0), packetScore(-19.0f, 12, 10), 1e-6) << "SF 12 is the last row, threshold -20";
  EXPECT_FLOAT_EQ(0.0f, packetScore(-20.5f, 12, 10));
  EXPECT_FLOAT_EQ(0.0f, packetScore(0.0f, 13, 10)) << "past the table";
}

// ---- the status message ---------------------------------------------------------------------

class StatusFixture : public ::testing::TestWithParam<const char*> {};

TEST_P(StatusFixture, TheFormatterWritesTheObserverFirmwaresBytes) {
  const auto kv = readFixture(GetParam());
  ASSERT_FALSE(kv.empty());
  char radio[48];
  char client[128];
  formatRadio(std::stof(kv.at("freq")), std::stof(kv.at("bw")), std::stoi(kv.at("sf")), std::stoi(kv.at("cr")), radio, sizeof radio);
  formatClientVersion(kv.at("agentVersion").c_str(), client, sizeof client);
  StatusFields f;
  f.origin = kv.at("origin").c_str();
  f.originId = kv.at("originId").c_str();
  f.model = kv.at("model").c_str();
  f.firmwareVersion = kv.at("firmwareVersion").c_str();
  f.radio = radio;
  f.clientVersion = client;
  f.atEpoch = static_cast<uint32_t>(std::stoul(kv.at("epoch")));
  f.atMicros = static_cast<uint32_t>(std::stoul(kv.at("micros")));
  auto stat = [&](const char* name, int& field) {
    const auto it = kv.find(name);
    if (it != kv.end()) field = std::stoi(it->second);
  };
  stat("batteryMv", f.batteryMv);
  stat("uptimeSecs", f.uptimeSecs);
  stat("packetsSent", f.packetsSent);
  stat("packetsReceived", f.packetsReceived);
  stat("errors", f.errors);
  stat("queueLen", f.queueLen);
  stat("noiseFloor", f.noiseFloor);
  stat("txAirSecs", f.txAirSecs);
  stat("rxAirSecs", f.rxAirSecs);
  stat("recvErrors", f.recvErrors);
  stat("internalHeap", f.internalHeap);
  stat("heapLargest", f.heapLargest);
  stat("mqttSlotsUp", f.mqttSlotsUp);
  stat("mqttSlotsTotal", f.mqttSlotsTotal);
  stat("mqttConnectFailures", f.mqttConnectFailures);
  stat("mqttSlotsBreaker", f.mqttSlotsBreaker);
  char out[kStatusMessageCap];
  const size_t n = formatStatus(f, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(kv.at("expected"), std::string(out, n));
}

INSTANTIATE_TEST_SUITE_P(Fixtures, StatusFixture, ::testing::Values("status-online-stats", "status-online-bare"));

TEST(Status, TheTimestampIsUtcWithSixDigitsAndAnExplicitOffset) {
  char out[kTimestampCap];
  formatTimestamp(1793016000, 123456, out, sizeof out);
  EXPECT_STREQ("2026-10-26T12:00:00.123456+00:00", out);
  formatTimestamp(1793016000, 5, out, sizeof out);
  EXPECT_STREQ("2026-10-26T12:00:00.000005+00:00", out);
  formatTimestamp(1793016000, 7000000, out, sizeof out);  // clamped: MQTTMessageBuilder.cpp:296-297
  EXPECT_STREQ("2026-10-26T12:00:00.999999+00:00", out);
  formatTimestamp(0, 0, out, sizeof out);
  EXPECT_STREQ("1970-01-01T00:00:00.000000+00:00", out);
}

// A noise floor of 0 is not a level: MeshCore leaves it there after an AGC reset until the
// sampling has converged again (task p1.18-66, src/mesh/Receiver.h). It is left out of `stats`
// exactly as an unmeasured one is - and a board with nothing else to say publishes no `stats` at
// all for it, rather than an empty object. A real floor is carried as it always was.
TEST(Status, AFloorBeingMeasuredIsNoReading) {
  StatusFields f;
  f.noiseFloor = 0;
  char out[kStatusMessageCap];
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  EXPECT_EQ(std::string::npos, std::string(out).find("noise_floor")) << out;
  EXPECT_EQ(std::string::npos, std::string(out).find("stats")) << out;

  f.noiseFloor = -109;
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  EXPECT_NE(std::string(out).find("\"stats\":{\"noise_floor\":-109}"), std::string::npos) << out;

  // -999 is *nothing measured at all*, and was left out before this task as it is after it.
  f.noiseFloor = -999;
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  EXPECT_EQ(std::string::npos, std::string(out).find("noise_floor")) << out;

  // The one figure beside it goes out whatever the floor is: a 0 takes nothing else down.
  f.noiseFloor = 0;
  f.uptimeSecs = 41;
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  EXPECT_NE(std::string(out).find("\"stats\":{\"uptime_secs\":41}"), std::string::npos) << out;
}

TEST(Status, RepeatLeftOutWhenNullAndOfflineIsAString) {
  StatusFields f;
  f.status = "offline";
  f.repeat = nullptr;
  char out[kStatusMessageCap];
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  const std::string s(out);
  EXPECT_EQ(0u, s.find("{\"status\":\"offline\",\"timestamp\":\"1970-01-01T00:00:00.000000+00:00\",\"origin\":\"\",\"origin_id\":\"\",\"model\":\"\",\"firmware_version\":\"\",\"radio\":\"\",\"client_version\":\"\"}"));
  EXPECT_EQ(std::string::npos, s.find("repeat"));
  EXPECT_EQ(std::string::npos, s.find("stats"));
}

// `recv_errors` is the radio's own count of frames it received and dropped since boot (CRC and
// header errors among them; RadioLibWrapper::getPacketsRecvErrors at the pin). A known count goes
// out - a 0 as well, which is a radio that has dropped nothing and not an unknown one - in the
// observer firmware's place for it, between rx_air_secs and internal_heap
// (MQTTPayloadBuilder.cpp:82-85); -1 leaves it out and moves nothing else.
TEST(Status, TheRadiosReceiveErrorsGoOutWhenKnownInTheirPlace) {
  StatusFields f;
  f.uptimeSecs = 26817;
  f.noiseFloor = -113;
  f.txAirSecs = 201;
  f.rxAirSecs = 2113;
  f.internalHeap = 47980;
  f.heapLargest = 24564;
  f.mqttSlotsUp = 2;
  f.mqttSlotsTotal = 2;
  char out[kStatusMessageCap];

  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  const std::string without(out);
  EXPECT_EQ(std::string::npos, without.find("recv_errors")) << without;

  f.recvErrors = 288;
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  const std::string with(out);
  EXPECT_NE(std::string::npos,
            with.find("\"stats\":{\"uptime_secs\":26817,\"noise_floor\":-113,\"tx_air_secs\":201,\"rx_air_secs\":2113,"
                      "\"recv_errors\":288,\"internal_heap\":47980,\"heap_largest\":24564,\"mqtt_slots_up\":2,"
                      "\"mqtt_slots_total\":2}"))
      << with;
  // The one member is the only difference: everything before and after it is byte for byte the
  // message a board without the count sends.
  const std::string member = "\"recv_errors\":288,";
  const size_t at = with.find(member);
  ASSERT_NE(std::string::npos, at);
  EXPECT_EQ(without, with.substr(0, at) + with.substr(at + member.size()));

  f.recvErrors = 0;
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  EXPECT_NE(std::string::npos, std::string(out).find("\"rx_air_secs\":2113,\"recv_errors\":0,\"internal_heap\""))
      << out;

  // A board with nothing else to say still publishes `stats` for the count alone.
  StatusFields only;
  only.recvErrors = 7;
  ASSERT_GT(formatStatus(only, out, sizeof out), 0u);
  EXPECT_NE(std::string::npos, std::string(out).find("\"stats\":{\"recv_errors\":7}")) << out;

  // The largest count an int holds goes out as itself (main.cpp caps the uint32_t there).
  only.recvErrors = 2147483647;
  ASSERT_GT(formatStatus(only, out, sizeof out), 0u);
  EXPECT_NE(std::string::npos, std::string(out).find("\"stats\":{\"recv_errors\":2147483647}")) << out;
}

// The cable's counts and why the board last started (the M7's LAN dropouts): this firmware's own,
// after everything the observer firmware writes. Left out entirely when unknown, so a board
// without a cable - and a host with nothing to say - sends the message it sent before, byte for
// byte; the reasons are strings at the top level, after `repeat`, so `stats` stays integers.
TEST(Status, TheCableCountsAndTheResetReasonGoOutOnlyWhenKnown) {
  StatusFields f;
  f.uptimeSecs = 16;
  f.recvErrors = 1;
  f.mqttSlotsUp = 2;
  f.mqttSlotsTotal = 2;
  char out[kStatusMessageCap];
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  const std::string without(out);
  for (const char* k : {"eth_", "reset_reason", "last_reboot"}) EXPECT_EQ(std::string::npos, without.find(k)) << k;

  f.ethConnects = 3;
  f.ethLinkLosses = 1;
  f.ethAddressLosses = 0;
  f.resetReason = "Software reset";
  f.lastReboot = "mqtt: all 2 slots down 10 min, cable up, wifi down";
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  const std::string with(out);
  EXPECT_NE(std::string::npos, with.find("\"repeat\":\"off\",\"reset_reason\":\"Software reset\","
                                         "\"last_reboot\":\"mqtt: all 2 slots down 10 min, cable up, wifi down\",\"stats\""))
      << with;
  EXPECT_NE(std::string::npos, with.find("\"mqtt_slots_total\":2,\"eth_connects\":3,\"eth_link_losses\":1,"
                                         "\"eth_address_losses\":0}"))
      << with;

  // An empty reason is no reason.
  f.resetReason = "";
  f.lastReboot = nullptr;
  ASSERT_GT(formatStatus(f, out, sizeof out), 0u);
  EXPECT_EQ(std::string::npos, std::string(out).find("reset_reason")) << out;
}

// The longest status this firmware can write still fits: every field at its widest, a 63-character
// reboot reason and the cable's three counts at the largest an int holds.
TEST(Status, TheWidestStatusFitsItsBuffer) {
  StatusFields f;
  const std::string origin(31, 'O');
  const std::string key(64, 'A');
  const std::string why(63, 'w');
  f.origin = origin.c_str();
  f.originId = key.c_str();
  f.model = "Elecrow ThinkNode M7";
  f.firmwareVersion = "v1.19.0-a292187";
  f.radio = "869.617981,62.5,12,8";
  f.clientVersion = "meshmaster-agent/0.7.99+abcdef0-dirty";
  f.resetReason = "Software reset via esp_restart";
  f.lastReboot = why.c_str();
  f.batteryMv = 4200;
  f.uptimeSecs = 2147483647;
  f.packetsSent = 2147483647;
  f.packetsReceived = 2147483647;
  f.errors = 2147483647;
  f.queueLen = 2147483647;
  f.noiseFloor = -120;
  f.txAirSecs = 2147483647;
  f.rxAirSecs = 2147483647;
  f.recvErrors = 2147483647;
  f.internalHeap = 2147483647;
  f.heapLargest = 2147483647;
  f.mqttSlotsUp = 2;
  f.mqttSlotsTotal = 2;
  f.mqttOutageSecs = 2147483647;
  f.mqttConnectFailures = 2147483647;
  f.mqttSlotsBreaker = 2;
  f.ethConnects = 2147483647;
  f.ethLinkLosses = 2147483647;
  f.ethAddressLosses = 2147483647;
  char out[kStatusMessageCap];
  EXPECT_GT(formatStatus(f, out, sizeof out), 0u);
}

// The count is the status message's alone: a packet message is the observer firmware's bytes as
// it always was (PacketFixture above holds every fixture to them), and none of them names it or
// grows a `stats`.
TEST(Packet, ThePacketMessageCarriesNoReceiveErrorCount) {
  for (const char* name : {"packet-flood-advert", "packet-direct-txt", "packet-transport-direct-trace",
                           "packet-transport-flood-req", "packet-tx-advert"}) {
    const auto kv = readFixture(name);
    ASSERT_FALSE(kv.empty()) << name;
    const std::vector<uint8_t> raw = fromHex(kv.at("raw"));
    const std::vector<uint8_t> hash = fromHex(kv.at("hash"));
    const std::string direction = kv.count("direction") != 0 ? kv.at("direction") : std::string("rx");
    const float snr = std::stof(kv.at("snr"));
    PacketFields f;
    f.direction = direction.c_str();
    f.origin = kv.at("origin").c_str();
    f.originId = kv.at("originId").c_str();
    f.atEpoch = static_cast<uint32_t>(std::stoul(kv.at("epoch")));
    f.atMicros = static_cast<uint32_t>(std::stoul(kv.at("micros")));
    f.raw = raw.data();
    f.rawLen = raw.size();
    f.hash = hash.data();
    f.snr = snr;
    f.rssi = std::stof(kv.at("rssi"));
    f.score = packetScore(snr, std::stoi(kv.at("sf")), static_cast<int>(raw.size()));
    char out[kPacketMessageCap];
    const size_t n = formatPacket(f, out, sizeof out);
    ASSERT_GT(n, 0u) << name;
    const std::string text(out, n);
    EXPECT_EQ(kv.at("expected"), text) << name;
    EXPECT_EQ(std::string::npos, text.find("recv_errors")) << name;
    EXPECT_EQ(std::string::npos, text.find("stats")) << name;
  }
}

// ---- the topics -----------------------------------------------------------------------------

TEST(Topics, TheDefaultLayoutNeedsAUsableCodeAndADevice) {
  char out[kTopicCap];
  const char* device = "7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C";
  ASSERT_TRUE(buildTopic(nullptr, "AAR", device, MessageType::Packets, out, sizeof out));
  EXPECT_STREQ("meshcore/AAR/7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C/packets", out);
  ASSERT_TRUE(buildTopic("", "CPH", device, MessageType::Status, out, sizeof out));
  EXPECT_STREQ("meshcore/CPH/7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C/status", out);
  EXPECT_FALSE(buildTopic(nullptr, "", device, MessageType::Status, out, sizeof out));
  EXPECT_FALSE(buildTopic(nullptr, "XXX", device, MessageType::Status, out, sizeof out)) << "the guide's placeholder";
  EXPECT_FALSE(buildTopic(nullptr, "AARH", device, MessageType::Status, out, sizeof out));
  EXPECT_FALSE(buildTopic(nullptr, "AAR", "", MessageType::Status, out, sizeof out));
  EXPECT_STREQ("", out);
}

TEST(Topics, ACustomTemplateSubstitutesTheThreePlaceholdersAndCopiesTheRest) {
  char out[kTopicCap];
  ASSERT_TRUE(buildTopic("meshcore/{iata}/{device}/{type}", "ODE", "ABCD", MessageType::Packets, out, sizeof out));
  EXPECT_STREQ("meshcore/ODE/ABCD/packets", out);
  ASSERT_TRUE(buildTopic("mine/{type}/{device}", "", "ABCD", MessageType::Status, out, sizeof out));
  EXPECT_STREQ("mine/status/ABCD", out) << "a template that needs no code";
  ASSERT_TRUE(buildTopic("x/{token}/{type}", "AAR", "ABCD", MessageType::Status, out, sizeof out));
  EXPECT_STREQ("x/{token}/status", out) << "an unknown placeholder is copied through (MQTTTopicTemplate.h:13)";
  char tiny[12];
  EXPECT_FALSE(buildTopic("meshcore/{iata}/{device}/{type}", "AAR", "ABCD", MessageType::Status, tiny, sizeof tiny));
  EXPECT_FALSE(buildTopic("{iata}", "", "ABCD", MessageType::Status, out, sizeof out)) << "an empty result is no topic";
}

// ---- the two version strings ----------------------------------------------------------------

// Task p1.28-85. On meshview.dk's observers page the *Firmware* column is the radio's firmware
// and the *Client* column is a `name/version`; every other observer fills them that way. This
// firmware is two things - the MeshCore it is built from, and the agent on top of it - so the
// status message says the one in `firmware_version` and the other in `client_version`, and the
// token's `client` claim is the second of them.

TEST(Versions, TheFirmwareIsTheMeshCoreAStockBuildOfThePinNamesItself) {
  char out[48];
  // MeshCore's build.sh: "${FIRMWARE_VERSION}-${COMMIT_HASH}", the tag's version part and
  // `git rev-parse --short HEAD`. companion-v1.18.0 at 81dbae59... is "v1.18.0-81dbae5".
  mm::formatMeshcoreVersion("companion-v1.18.0", "81dbae592ffad40b4212bc0b37e82b38da08f4bc", out, sizeof out);
  EXPECT_STREQ("v1.18.0-81dbae5", out);
  mm::formatMeshcoreVersion("companion-v1.19.0", "f19733e4a1b2c3d4e5f60718293a4b5c6d7e8f90", out, sizeof out);
  EXPECT_STREQ("v1.19.0-f19733e", out) << "a bump moves it and nobody types it";
  // Seven of the pin and no more, and a tag that arrives without the prefix is carried whole.
  mm::formatMeshcoreVersion("v1.18.0", "81dbae592ffad40b4212bc0b37e82b38da08f4bc", out, sizeof out);
  EXPECT_STREQ("v1.18.0-81dbae5", out);
  // Nothing crashes on a buffer that cannot hold it, or on the defines' own fallbacks.
  char tiny[4];
  mm::formatMeshcoreVersion("companion-v1.18.0", "81dbae5", tiny, sizeof tiny);
  EXPECT_STREQ("v1.", tiny);
  mm::formatMeshcoreVersion(nullptr, nullptr, out, sizeof out);
  EXPECT_STREQ("-", out);
}

TEST(Versions, TheFirmwareFollowsTheTwoDefinesOfThePin) {
  const std::string tag(mm::meshcoreTag());
  const std::string pin(mm::meshcorePin());
  ASSERT_GE(pin.size(), 7u);
  const std::string bare = tag.compare(0, 10, "companion-") == 0 ? tag.substr(10) : tag;
  EXPECT_EQ(bare + "-" + pin.substr(0, 7), std::string(mm::meshcoreVersion()))
      << "platformio.ini's [meshcore] tag and pin, and nothing typed by hand";
  // It is not the agent's line, which `status` and the boot still say.
  EXPECT_STRNE(mm::firmwareString(), mm::meshcoreVersion());
}

TEST(Versions, TheClientIsTheAgentWrittenAsNameSlashVersion) {
  char out[96];
  formatClientVersion("0.7.10+542d862", out, sizeof out);
  EXPECT_STREQ("meshmaster-agent/0.7.10+542d862", out) << "a slash, as every other client there writes it";
  // The board's own: src/version.cpp's one string, which a release bakes in as "X.Y.Z+<sha7>".
  formatClientVersion(meshmaster_agent_version(), out, sizeof out);
  EXPECT_EQ(std::string("meshmaster-agent/") + meshmaster_agent_version(), std::string(out));
  EXPECT_EQ(std::string::npos, std::string(out).find("meshcore/")) << "no longer the observer firmware's text";
  formatClientVersion(nullptr, out, sizeof out);
  EXPECT_STREQ("meshmaster-agent/", out);
}

// ---- the token ------------------------------------------------------------------------------

TEST(Token, TheHeaderAndTheClaimsAreTheFixturesBytesAndTheSignatureVerifies) {
  const auto kv = readFixture("token");
  ASSERT_FALSE(kv.empty());
  FixedIdentity id;
  TokenClaims c;
  c.publicKeyHex = kv.at("publicKeyHex").c_str();
  c.audience = "mqtt.meshview.dk";
  c.issuedAt = static_cast<uint32_t>(std::stoul(kv.at("iat")));
  c.expiresIn = tokenLifetime(0, 0);
  c.owner = kv.at("owner").c_str();
  c.client = kv.at("client").c_str();
  c.email = kv.at("email").c_str();
  char token[kTokenCap];
  ASSERT_TRUE(makeToken(c, id, token, sizeof token));

  const std::vector<std::string> parts = split(token, '.');
  ASSERT_EQ(3u, parts.size());
  EXPECT_EQ(kv.at("headerB64"), parts[0]);
  EXPECT_EQ(kv.at("claims1B64"), parts[1]);
  EXPECT_EQ(kv.at("header"), decode(parts[0]));
  EXPECT_EQ(kv.at("claims1"), decode(parts[1]));

  // JWTHelper.cpp:91-96: the signature is 64 bytes as 128 uppercase hex, over "<header>.<claims>".
  ASSERT_EQ(128u, parts[2].size());
  for (char ch : parts[2]) EXPECT_TRUE((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F')) << parts[2];
  const std::vector<uint8_t> sig = fromHex(parts[2]);
  const std::string signed_ = parts[0] + "." + parts[1];
  EXPECT_EQ(1, ed25519_verify(sig.data(), reinterpret_cast<const unsigned char*>(signed_.data()), signed_.size(), id.pub));
  const std::string tampered = parts[0] + "." + kv.at("claims2B64");
  EXPECT_EQ(0, ed25519_verify(sig.data(), reinterpret_cast<const unsigned char*>(tampered.data()), tampered.size(), id.pub));
  uint8_t otherPub[32];
  uint8_t otherPrv[64];
  uint8_t seed[32] = {1};
  ed25519_create_keypair(otherPub, otherPrv, seed);
  EXPECT_EQ(0, ed25519_verify(sig.data(), reinterpret_cast<const unsigned char*>(signed_.data()), signed_.size(), otherPub));

  // The private key is in no part of the token, in any case.
  const std::string whole(token);
  std::string lower(whole);
  for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  std::string prv = id.prvHex();
  for (char& ch : prv) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  EXPECT_EQ(std::string::npos, lower.find(prv.substr(0, 16)));
  EXPECT_EQ(std::string::npos, lower.find(prv.substr(prv.size() - 16)));
}

TEST(Token, TheOptionalClaimsAreLeftOutWhenUnsetAndTheSecondSlotExpiresEarlier) {
  const auto kv = readFixture("token");
  FixedIdentity id;
  TokenClaims c;
  c.publicKeyHex = "7f3a9c02e1b44d9a0f6c2b7d8e9a1c3f5d7b9e0a2c4e6f8a0b1c2d3e4f5a6b7c";  // lowercase in, uppercase claim
  c.audience = "mqtt.meshmapper.net";
  c.issuedAt = static_cast<uint32_t>(std::stoul(kv.at("iat")));
  c.expiresIn = tokenLifetime(0, 1);
  c.owner = "";
  char token[kTokenCap];
  ASSERT_TRUE(makeToken(c, id, token, sizeof token));
  const std::vector<std::string> parts = split(token, '.');
  ASSERT_EQ(3u, parts.size());
  EXPECT_EQ(kv.at("claims2B64"), parts[1]);
  EXPECT_EQ(kv.at("claims2"), decode(parts[1]));
}

TEST(Token, TheUsernameLifetimeAndRenewalAreTheObserverFirmwares) {
  char user[kUsernameCap];
  usernameFor("7f3a9c02e1b44d9a0f6c2b7d8e9a1c3f5d7b9e0a2c4e6f8a0b1c2d3e4f5a6b7c", user, sizeof user);
  EXPECT_STREQ("v1_7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C", user);

  EXPECT_EQ(86400u, tokenLifetime(0, 0));
  EXPECT_EQ(86100u, tokenLifetime(0, 1));
  EXPECT_EQ(3300u, tokenLifetime(3300, 0));
  EXPECT_EQ(3300u - 165u, tokenLifetime(3300, 1));
  EXPECT_EQ(300u, renewalBuffer(86400));
  EXPECT_EQ(60u, renewalBuffer(300));
  EXPECT_EQ(100u, renewalBuffer(1000));

  const uint32_t exp = 1793016000u + 86400u;
  EXPECT_FALSE(tokenNeedsRenewal(true, 1793016000u, exp, 300));
  EXPECT_FALSE(tokenNeedsRenewal(true, exp - 301, exp, 300));
  EXPECT_TRUE(tokenNeedsRenewal(true, exp - 300, exp, 300));
  EXPECT_TRUE(tokenNeedsRenewal(true, exp, exp, 300));
  EXPECT_TRUE(tokenNeedsRenewal(true, 1793016000u, 12345, 300)) << "an expiry from before the clock was set";
  EXPECT_TRUE(tokenNeedsRenewal(false, 100, 0, 300)) << "no clock, no token yet";
  EXPECT_FALSE(tokenNeedsRenewal(false, 100, exp, 300)) << "no clock, but a token: keep it until there is one";
}

TEST(Token, NoAudienceNoToken) {
  FixedIdentity id;
  TokenClaims c;
  c.publicKeyHex = "AB";
  c.audience = "";
  char token[kTokenCap];
  EXPECT_FALSE(makeToken(c, id, token, sizeof token));
  EXPECT_STREQ("", token);
  c.audience = "x";
  char small[80];
  EXPECT_FALSE(makeToken(c, id, small, sizeof small));
  EXPECT_STREQ("", small);
}

TEST(Token, Base64UrlRoundTripsEveryLength) {
  for (size_t len = 0; len < 64; len++) {
    std::vector<uint8_t> in(len);
    for (size_t i = 0; i < len; i++) in[i] = static_cast<uint8_t>(i * 37 + len);
    char enc[128];
    const size_t n = base64Url(in.data(), len, enc, sizeof enc);
    EXPECT_EQ((len / 3) * 4 + (len % 3 == 0 ? 0 : len % 3 + 1), n);
    EXPECT_EQ(std::string::npos, std::string(enc).find('='));
    EXPECT_EQ(std::string::npos, std::string(enc).find('+'));
    EXPECT_EQ(std::string::npos, std::string(enc).find('/'));
    std::vector<uint8_t> back(64);
    EXPECT_EQ(len, base64UrlDecode(enc, n, back.data(), back.size()));
    EXPECT_TRUE(std::equal(in.begin(), in.end(), back.begin()));
  }
  const uint8_t bytes[] = {0xFB, 0xFF, 0xBF};  // the two characters that differ from plain base64
  char enc[8];
  base64Url(bytes, 3, enc, sizeof enc);
  EXPECT_STREQ("-_-_", enc);
}

// ---- the presets and the settings -----------------------------------------------------------

TEST(Presets, TheTwoRowsAndTheTwoWords) {
  const Preset* mm = findPreset("meshmapper");
  ASSERT_NE(nullptr, mm);
  EXPECT_STREQ("wss://mqtt.meshmapper.net:443/mqtt", mm->serverUrl);
  EXPECT_STREQ("mqtt.meshmapper.net", mm->audience);
  EXPECT_EQ(Auth::Jwt, mm->auth);
  EXPECT_EQ(0u, mm->tokenLifetime);
  EXPECT_TRUE(mm->allowRetain);
  EXPECT_EQ(55, mm->keepalive);

  const Preset* mv = findPreset("meshview");
  ASSERT_NE(nullptr, mv);
  EXPECT_STREQ("wss://mqtt.meshview.dk:443/mqtt", mv->serverUrl);
  EXPECT_STREQ("mqtt.meshview.dk", mv->audience);
  EXPECT_EQ(Auth::Jwt, mv->auth);
  EXPECT_FALSE(mv->allowRetain);
  EXPECT_EQ(0, mv->keepalive);

  EXPECT_EQ(nullptr, findPreset("custom"));
  EXPECT_EQ(nullptr, findPreset("none"));
  EXPECT_EQ(nullptr, findPreset("analyzer-us"));
  EXPECT_TRUE(isPresetName("custom"));
  EXPECT_TRUE(isPresetName("none"));
  EXPECT_TRUE(isPresetName("meshview"));
  EXPECT_FALSE(isPresetName("Meshview"));
  EXPECT_FALSE(isPresetName(""));

  // No row carries a password: the table has no field for one.
  for (const Preset& p : kPresets) EXPECT_NE(Auth::UserPass, p.auth) << p.name;
}

TEST(Presets, TheListForTheConsoleNamesEveryRowAndTheTwoWords) {
  std::vector<std::string> lines;
  describePresets([](void* ctx, const char* text) { static_cast<std::vector<std::string>*>(ctx)->push_back(text); }, &lines);
  ASSERT_GE(lines.size(), 4u);
  EXPECT_NE(std::string::npos, lines[0].find("meshview"));
  EXPECT_NE(std::string::npos, lines[0].find("wss://mqtt.meshview.dk:443/mqtt"));
  EXPECT_NE(std::string::npos, lines[1].find("meshmapper"));
  EXPECT_NE(std::string::npos, lines[1].find("keepalive 55 s"));
  EXPECT_NE(std::string::npos, lines[2].find("custom"));
  EXPECT_NE(std::string::npos, lines.back().find("none"));
}

TEST(Settings, TheDanishGuideTypedInOrderEndsInTwoValidSlots) {
  std::map<std::string, std::string> store;
  int notes = 0;
  int reboots = 0;
  for (const char* line : kDanishGuide) {
    const mm::ParseResult r = mm::parseLine(line);
    EXPECT_TRUE(r.ok) << line << ": " << r.error;
    if (!r.ok) continue;
    switch (r.command.verb) {
      case mm::Verb::Set:
        store[r.command.key->name] = r.command.value;
        break;
      case mm::Verb::Note:
        notes++;
        EXPECT_NE(nullptr, r.command.note) << line;
        break;
      case mm::Verb::Reboot:
        reboots++;
        break;
      default:
        ADD_FAILURE() << line << " parsed as something else";
    }
  }
  EXPECT_EQ(2, notes) << "timezone and bridge.source are answered, not stored";
  EXPECT_EQ(3, reboots);
  EXPECT_EQ("navn_ssid", store["wifi.ssid"]);
  EXPECT_EQ("password", store["wifi.pass"]) << "wifi.pwd is wifi.pass";
  EXPECT_EQ(store.end(), store.find("wifi.pwd"));
  EXPECT_EQ("AAR", store["mqtt.iata"]);
  EXPECT_EQ("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", store["mqtt.owner"]);

  ObserverSettings s;
  s.iata = store["mqtt.iata"].c_str();
  s.owner = store["mqtt.owner"].c_str();
  s.slot[0].preset = store["mqtt1.preset"].c_str();
  s.slot[0].server = store["mqtt1.server"].c_str();
  s.slot[0].audience = store["mqtt1.audience"].c_str();
  s.slot[0].topic = store["mqtt1.topic"].c_str();
  s.slot[1].preset = store["mqtt2.preset"].c_str();

  const ResolvedSlot one = resolveSlot(s.slot[0]);
  EXPECT_TRUE(one.active) << one.why;
  EXPECT_STREQ("custom", one.name);
  EXPECT_STREQ("wss://mqtt.meshview.dk:443/mqtt", one.serverUrl);
  EXPECT_EQ(Auth::Jwt, one.auth);
  EXPECT_STREQ("mqtt.meshview.dk", one.audience);
  EXPECT_STREQ("meshcore/{iata}/{device}/{type}", one.topic);

  const ResolvedSlot two = resolveSlot(s.slot[1]);
  EXPECT_TRUE(two.active) << two.why;
  EXPECT_STREQ("meshmapper", two.name);
  EXPECT_STREQ("wss://mqtt.meshmapper.net:443/mqtt", two.serverUrl);
  EXPECT_EQ(Auth::Jwt, two.auth);
  EXPECT_EQ(nullptr, two.topic);
  EXPECT_TRUE(two.allowRetain);

  char why[64];
  EXPECT_TRUE(observerEnabled(s, why, sizeof why)) << why;

  // And both slots publish to the topics the guide means.
  char topic[kTopicCap];
  const char* device = "7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C";
  ASSERT_TRUE(buildTopic(one.topic, s.iata, device, MessageType::Packets, topic, sizeof topic));
  EXPECT_STREQ("meshcore/AAR/7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C/packets", topic);
  ASSERT_TRUE(buildTopic(two.topic, s.iata, device, MessageType::Status, topic, sizeof topic));
  EXPECT_STREQ("meshcore/AAR/7F3A9C02E1B44D9A0F6C2B7D8E9A1C3F5D7B9E0A2C4E6F8A0B1C2D3E4F5A6B7C/status", topic);
}

TEST(Settings, TheMeshviewPresetIsTheGuidesFourCustomLines) {
  SlotSettings custom;
  custom.preset = "custom";
  custom.server = "wss://mqtt.meshview.dk:443/mqtt";
  custom.audience = "mqtt.meshview.dk";
  custom.topic = "meshcore/{iata}/{device}/{type}";
  SlotSettings preset;
  preset.preset = "meshview";
  const ResolvedSlot a = resolveSlot(custom);
  const ResolvedSlot b = resolveSlot(preset);
  ASSERT_TRUE(a.active);
  ASSERT_TRUE(b.active);
  EXPECT_STREQ(a.serverUrl, b.serverUrl);
  EXPECT_STREQ(a.audience, b.audience);
  EXPECT_EQ(a.auth, b.auth);
  EXPECT_EQ(a.tokenLifetime, b.tokenLifetime);
  EXPECT_EQ(a.allowRetain, b.allowRetain);
  EXPECT_EQ(a.keepalive, b.keepalive);
  char topicA[kTopicCap];
  char topicB[kTopicCap];
  ASSERT_TRUE(buildTopic(a.topic, "AAR", "ABCD", MessageType::Packets, topicA, sizeof topicA));
  ASSERT_TRUE(buildTopic(b.topic, "AAR", "ABCD", MessageType::Packets, topicB, sizeof topicB));
  EXPECT_STREQ(topicA, topicB);
}

TEST(Settings, ASlotThatCannotConnectSaysWhatIsMissing) {
  SlotSettings s;
  EXPECT_FALSE(resolveSlot(s).active);
  EXPECT_STREQ("preset is none", resolveSlot(s).why);
  s.preset = "custom";
  EXPECT_STREQ("custom needs mqttN.server", resolveSlot(s).why);
  s.server = "wss://broker.example:443/mqtt";
  EXPECT_STREQ("custom needs mqttN.audience, or mqttN.username and mqttN.password", resolveSlot(s).why);
  s.username = "user";
  EXPECT_FALSE(resolveSlot(s).active);
  s.password = "pass";
  const ResolvedSlot r = resolveSlot(s);
  EXPECT_TRUE(r.active);
  EXPECT_EQ(Auth::UserPass, r.auth);
  EXPECT_STREQ("user", r.username);
  EXPECT_STREQ("pass", r.password);
  EXPECT_FALSE(r.allowRetain);
  s.audience = "broker.example";
  EXPECT_EQ(Auth::Jwt, resolveSlot(s).auth) << "an audience wins over a username (MQTTBridge.cpp:2948-2954)";

  ObserverSettings all;
  char why[64];
  EXPECT_FALSE(observerEnabled(all, why, sizeof why));
  EXPECT_STREQ("no slot configured (set mqtt1.preset ...)", why);
  all.slot[1].preset = "meshmapper";
  EXPECT_FALSE(observerEnabled(all, why, sizeof why));
  EXPECT_STREQ("mqtt.iata is unset", why);
  all.iata = "XXX";
  EXPECT_FALSE(observerEnabled(all, why, sizeof why));
  EXPECT_STREQ("mqtt.iata is not a usable code", why);
  all.iata = "RNN";
  EXPECT_TRUE(observerEnabled(all, why, sizeof why));
  // A custom slot whose own template has no {iata} needs no code.
  ObserverSettings own;
  own.slot[0].preset = "custom";
  own.slot[0].server = "wss://b.example:443/";
  own.slot[0].audience = "b.example";
  own.slot[0].topic = "mine/{device}/{type}";
  EXPECT_TRUE(observerEnabled(own, why, sizeof why)) << why;
}

// ---- the neighbours message (task p1.8-33) --------------------------------------------------

namespace {

// Two neighbours as MQTT_IMPLEMENTATION.md's sample has them (fixtures/neighbours.fixture).
struct SampleReport {
  NeighbourField entries[2];
  NeighboursFields fields;
  SampleReport() {
    entries[0].pubkeyHex = "0011223344556677001122334455667700112233445566770011223344556677";
    entries[0].snr = 39 / 4.0f;  // 9.75, as a quarter-dB value divided as the firmware divides it
    entries[0].heardSecsAgo = 42;
    entries[0].scopes = "DEN,APRS";
    entries[0].status = "responded";
    entries[1].pubkeyHex = "8899AABBCCDDEEFF8899AABBCCDDEEFF8899AABBCCDDEEFF8899AABBCCDDEEFF";
    entries[1].snr = 50 / 4.0f;  // 12.5
    entries[1].heardSecsAgo = 7;
    entries[1].scopes = "DEN";
    entries[1].status = "timeout";
    fields.origin = "MeshCore-HOWL";
    fields.originId = "A1B2C3D4E5F67890A1B2C3D4E5F67890A1B2C3D4E5F67890A1B2C3D4E5F67890";
    fields.atEpoch = 1704110400;  // 2024-01-01T12:00:00Z
    fields.atMicros = 0;
    fields.totalNeighbours = 2;
    fields.queriedNeighbours = 2;
    fields.selfScopes = "";
    fields.defaultScope = "dk";
    fields.entries = entries;
    fields.count = 2;
  }
};

}  // namespace

TEST(Neighbours, TheFormatterWritesTheObserverFirmwaresBytes) {
  const auto kv = readFixture("neighbours");
  ASSERT_NE(kv.end(), kv.find("expected"));
  SampleReport s;
  char out[kNeighboursMessageCap];
  int written = -1;
  bool truncated = true;
  const size_t n = formatNeighbours(s.fields, out, sizeof out, &written, &truncated);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(kv.at("expected"), std::string(out, n));
  EXPECT_EQ(n, std::strlen(out));
  EXPECT_EQ(2, written);
  EXPECT_FALSE(truncated);
}

TEST(Neighbours, TwentyLongScopedNeighboursStayUnderTenKilobytesAndAreNotTruncated) {
  // The worst case the table can produce: every entry with the consumer's whole 256 characters
  // of scopes - more than a reply can carry (a payload is 184 bytes), so the real worst case is
  // smaller than this one.
  std::string scopes(256, 'x');
  for (size_t i = 7; i < scopes.size(); i += 8) scopes[i] = ',';
  std::vector<std::string> keys;
  std::vector<NeighbourField> entries;
  for (int i = 0; i < 20; i++) {
    char key[65];
    std::snprintf(key, sizeof key, "%02X", i);
    std::string k;
    for (int j = 0; j < 32; j++) k += key;
    keys.push_back(k);
  }
  for (int i = 0; i < 20; i++) {
    NeighbourField f;
    f.pubkeyHex = keys[i].c_str();
    f.snr = -2.75f;
    f.heardSecsAgo = 86399;
    f.scopes = scopes.c_str();
    f.status = "responded";
    entries.push_back(f);
  }
  SampleReport s;
  s.fields.entries = entries.data();
  s.fields.count = 20;
  s.fields.totalNeighbours = 20;
  s.fields.queriedNeighbours = 20;
  s.fields.origin = "a thirty-one character origin x";
  char out[kNeighboursMessageCap];
  int written = 0;
  bool truncated = true;
  const size_t n = formatNeighbours(s.fields, out, sizeof out, &written, &truncated);
  ASSERT_GT(n, 0u);
  EXPECT_LT(n, 10240u);
  EXPECT_EQ(20, written);
  EXPECT_FALSE(truncated);
  EXPECT_NE(std::string::npos, std::string(out).find("\"truncated\":false"));
  EXPECT_NE(std::string::npos, std::string(out).find("\"snr\":-2.75,"));
}

TEST(Neighbours, ABufferTooSmallForThemAllCutsTheTailAndSaysTruncated) {
  // The observer firmware's rule (MQTTPayloadBuilder.cpp:311-317): the entries that fit, in the
  // order given, and `truncated` true - which keeps its place in the field order.
  SampleReport s;
  char out[kNeighboursMessageCap];
  size_t whole = formatNeighbours(s.fields, out, sizeof out);
  ASSERT_GT(whole, 0u);
  // Room for the header and the first entry, not the second.
  int written = 0;
  bool truncated = false;
  const size_t n = formatNeighbours(s.fields, out, whole - 20, &written, &truncated);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(1, written);
  EXPECT_TRUE(truncated);
  const std::string text(out, n);
  EXPECT_NE(std::string::npos, text.find("\"truncated\":true,\"self\""));
  EXPECT_NE(std::string::npos, text.find("0011223344556677"));
  EXPECT_EQ(std::string::npos, text.find("8899AABBCCDDEEFF"));
  EXPECT_EQ('}', text.back());
  EXPECT_NE(std::string::npos, text.find("}]}"));
  // Not even the header: nothing, not half a message.
  EXPECT_EQ(0u, formatNeighbours(s.fields, out, 100, &written, &truncated));
  EXPECT_STREQ("", out);
}

TEST(Neighbours, CoreScopesGuardWouldTakeIt) {
  // Kpa-clawbot/CoreScope, cmd/ingestor: handleNeighborsReport reads `self.scopes`, and each
  // neighbour's pubkey (64 hex, lowercased there), scopes (clamped to 256) and status (only
  // `responded` carries scope evidence); neighbors_guard.go drops a timestamp more than five
  // minutes ahead, parsed as RFC 3339 - which "+00:00" is. What this holds is what this end can
  // hold: the shapes.
  SampleReport s;
  char out[kNeighboursMessageCap];
  ASSERT_GT(formatNeighbours(s.fields, out, sizeof out), 0u);
  const std::string text(out);
  for (const char* key : {"0011223344556677001122334455667700112233445566770011223344556677",
                          "8899AABBCCDDEEFF8899AABBCCDDEEFF8899AABBCCDDEEFF8899AABBCCDDEEFF"}) {
    EXPECT_EQ(64u, std::strlen(key));
    for (const char* p = key; *p; p++) EXPECT_TRUE((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'F')) << *p;
    EXPECT_NE(std::string::npos, text.find(std::string("\"pubkey\":\"") + key + "\""));
  }
  // RFC 3339 with a numeric offset: date, 'T', time, fraction, "+00:00".
  const size_t at = text.find("\"timestamp\":\"");
  ASSERT_NE(std::string::npos, at);
  const std::string ts = text.substr(at + 13, 32);
  EXPECT_EQ(32u, ts.size());
  EXPECT_EQ('T', ts[10]);
  EXPECT_EQ('.', ts[19]);
  EXPECT_EQ("+00:00", ts.substr(26));
  EXPECT_LE(kScopesCap, 256u);
  EXPECT_NE(std::string::npos, text.find("\"self\":{\"scopes\":\"\",\"default_scope\":\"dk\"}"));
}

// ---- the node's own advert (task p1.24-76) ---------------------------------------------------

namespace {

// The advert read back, as MeshCore's AdvertDataParser and Packet::readFrom read it
// (AdvertDataHelpers.cpp:39-69, Packet.cpp:65-85 at a2921870) - written here rather than called,
// because this is the host and the assertions are about the bytes src/observer/Advert.cpp wrote.
struct ReadAdvert {
  uint8_t header = 0;
  uint8_t pathLen = 0xFF;
  uint8_t flags = 0;
  uint8_t type = 0;
  bool hasLatLon = false;
  bool hasName = false;
  int32_t latMicro = 0;
  int32_t lonMicro = 0;
  uint32_t epoch = 0;
  std::string name;
  std::vector<uint8_t> pubKey;
  std::vector<uint8_t> signature;
  std::vector<uint8_t> signedMessage;  // the key, the timestamp and the app data
  size_t payloadLen = 0;

  static int32_t int32At(const uint8_t* p) {
    return static_cast<int32_t>(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                                (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24));
  }

  explicit ReadAdvert(const uint8_t* raw, size_t len) {
    if (len < 2 + kPublicKeySize + 4 + kSignatureSize + 1) return;
    header = raw[0];
    pathLen = raw[1];
    const uint8_t* payload = raw + 2;
    payloadLen = len - 2;
    pubKey.assign(payload, payload + kPublicKeySize);
    epoch = static_cast<uint32_t>(int32At(payload + kPublicKeySize));
    signature.assign(payload + kPublicKeySize + 4, payload + kPublicKeySize + 4 + kSignatureSize);
    const uint8_t* app = payload + kPublicKeySize + 4 + kSignatureSize;
    const size_t appLen = payloadLen - (kPublicKeySize + 4 + kSignatureSize);
    flags = app[0];
    type = flags & 0x0F;
    hasLatLon = (flags & kAdvLatLonMask) != 0;
    hasName = (flags & kAdvNameMask) != 0;
    size_t at = 1;
    if (hasLatLon) {
      latMicro = int32At(app + at);
      at += 4;
      lonMicro = int32At(app + at);
      at += 4;
    }
    if (hasName && appLen > at) name.assign(reinterpret_cast<const char*>(app + at), appLen - at);
    signedMessage.assign(payload, payload + kPublicKeySize + 4);
    signedMessage.insert(signedMessage.end(), app, app + appLen);
  }
};

// A position typed on the console, through the key table, as the board reads it: the text is
// validated and normalised exactly as `set lat` does it, so the microdegrees under test are the
// microdegrees a board would hold (src/settings/Keys.cpp).
int32_t typedDegrees(const char* key, const char* typed) {
  const mm::KeyDef* def = mm::findKey(key);
  EXPECT_NE(nullptr, def) << key;
  char err[160] = {0};
  EXPECT_TRUE(mm::validateValue(*def, typed, err, sizeof err)) << typed << ": " << err;
  char value[mm::kMaxValueLen + 1];
  std::snprintf(value, sizeof value, "%s", typed);
  mm::normalizeValue(*def, value);
  return mm::microDegrees(value);
}

}  // namespace

TEST(Advert, TheBytesAreTheAdvertMeshCoreWouldHaveBuilt) {
  FixedIdentity id;
  AdvertFields f;
  f.publicKey = id.pub;
  f.name = "MeshMaster-7F3A";
  f.latMicro = typedDegrees("lat", "56.162939");
  f.lonMicro = typedDegrees("lon", "10.203921");
  f.atEpoch = 1793016000;
  uint8_t raw[kAdvertFrameCap];
  uint8_t hash[kHashSize];
  const size_t len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);

  const ReadAdvert a(raw, len);
  // Mesh.cpp:637-650 and Packet.h:8-23: a flood advert's header, and a path of no hops at this
  // board's own width (the test below).
  EXPECT_EQ(0x11, a.header) << "PAYLOAD_TYPE_ADVERT << 2 | ROUTE_TYPE_FLOOD";
  EXPECT_EQ(kAdvertPathLen, a.pathLen) << "the floods' own hash width, no hops";
  // AdvertDataHelpers.h:7-17: a companion, with a position and a name.
  EXPECT_EQ(kAdvTypeChat, a.type);
  EXPECT_TRUE(a.hasLatLon);
  EXPECT_TRUE(a.hasName);
  EXPECT_EQ("MeshMaster-7F3A", a.name);
  EXPECT_EQ(1793016000u, a.epoch);
  // To the microdegree: 56.162939 is 56162939 and not 56162938, which is what a truncation of
  // 56.162939 * 1E6 gives (AdvertDataHelpers.h:30, and src/settings/Keys.cpp's microDegrees).
  EXPECT_EQ(56162939, a.latMicro);
  EXPECT_EQ(10203921, a.lonMicro);
  // The frame the message reports: an advert carrying a 15-byte name is 126 bytes.
  EXPECT_EQ(2u + kPublicKeySize + 4u + kSignatureSize + 1u + 8u + 15u, len);
  EXPECT_EQ(std::vector<uint8_t>(id.pub, id.pub + 32), a.pubKey);
}

// Task p1.27-80. The second byte of a frame says how wide its path's hashes are, and meshview.dk
// reads a node's width off its advert: task p1.24-76 wrote 0x00 - no hops at MeshCore's default
// width of one - and the site listed the first exit node with a position as a one-byte node. Every
// flood this board originates goes out at `mm::kFloodPathHashSize`, two bytes, by meshmaster.dk's
// D-33, so the advert states that same number and takes it from that same constant.
TEST(Advert, ThePathLenIsTheFloodsOwnHashWidthConstantAndNoHops) {
  // The width the advert states is the width AgentMesh floods at, whatever that constant becomes:
  // src/observer/Advert.h's kAdvertPathLen is built from it and from nothing else.
  EXPECT_EQ(2, mm::kFloodPathHashSize) << "meshmaster.dk's D-33: two bytes or more, never one";
  EXPECT_EQ(0x40, kAdvertPathLen) << "Packet.h:83, setPathHashSizeAndCount(2, 0): ((2 - 1) << 6) | 0";

  FixedIdentity id;
  AdvertFields f;
  f.publicKey = id.pub;
  f.name = "MeshMaster-7F3A";
  f.latMicro = 56162939;
  f.lonMicro = 10203921;
  f.atEpoch = 1793016000;
  uint8_t raw[kAdvertFrameCap];
  uint8_t hash[kHashSize];
  const size_t len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);

  // Read back as MeshCore's own Packet::readFrom reads a frame (src/observer/Frame.cpp is that
  // port): the width in the byte's top two bits, the hop count in its low six.
  Frame parsed;
  ASSERT_TRUE(parseFrame(raw, len, parsed));
  EXPECT_EQ(kAdvertPathLen, parsed.pathLen);
  EXPECT_EQ(mm::kFloodPathHashSize, parsed.hashSize()) << "the width this board's floods state";
  EXPECT_EQ(0, parsed.hopCount()) << "an advert of this node's has travelled no hops";
  EXPECT_EQ(kRouteFlood, parsed.routeType());

  // A path of no hops is no bytes at either width, so the frame is the same length it was before
  // the width moved - and the packet hash is untouched, because calculatePacketHash takes
  // path_len in only for a TRACE (Packet.cpp:41-50). Both of those are what the fixture asserts.
  EXPECT_EQ(2u + kPublicKeySize + 4u + kSignatureSize + 1u + 8u + 15u, len);
  SHA256 sha;
  const uint8_t type = 0x04;  // PAYLOAD_TYPE_ADVERT
  sha.update(&type, 1);
  sha.update(raw + 2, len - 2);
  uint8_t digest[32];
  sha.finalize(digest, sizeof digest);
  EXPECT_EQ(std::vector<uint8_t>(digest, digest + kHashSize), std::vector<uint8_t>(hash, hash + kHashSize));
}

TEST(Advert, TheSignatureIsTheNodesOwnAndVerifiesWithItsPublicKey) {
  FixedIdentity id;
  AdvertFields f;
  f.publicKey = id.pub;
  f.name = "Window at Grenaa";
  f.latMicro = typedDegrees("lat", "56.162939");
  f.lonMicro = typedDegrees("lon", "10.203921");
  f.atEpoch = 1793016000;
  uint8_t raw[kAdvertFrameCap];
  uint8_t hash[kHashSize];
  const size_t len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);
  const ReadAdvert a(raw, len);
  // Mesh.cpp:426-436: over the key, the timestamp and the app data - never over the signature's
  // own bytes. Verified with MeshCore's own ed25519, the one a repeater verifies an advert with.
  EXPECT_EQ(1, ed25519_verify(a.signature.data(), a.signedMessage.data(), a.signedMessage.size(), id.pub));
  // A byte of the message changed, and it does not verify: the test above is testing something.
  std::vector<uint8_t> tampered = a.signedMessage;
  tampered[kPublicKeySize + 4 + 1] ^= 0x01;  // the first byte of the latitude
  EXPECT_EQ(0, ed25519_verify(a.signature.data(), tampered.data(), tampered.size(), id.pub));
  // Nothing of the private key is in the frame.
  const std::string frame(reinterpret_cast<const char*>(raw), len);
  EXPECT_EQ(std::string::npos, frame.find(std::string(reinterpret_cast<const char*>(id.prv), 32)));
}

TEST(Advert, ThePacketHashIsMeshCoresOwnOverTheTypeByteAndThePayload) {
  // Packet.cpp:41-50: SHA-256 over the payload type byte, then the payload; the first eight
  // bytes. The message's `hash` is that, as 16 uppercase hex (packet-tx-advert.fixture).
  FixedIdentity id;
  AdvertFields f;
  f.publicKey = id.pub;
  f.name = "MeshMaster-7F3A";
  f.latMicro = 56162939;
  f.lonMicro = 10203921;
  f.atEpoch = 1793016000;
  uint8_t raw[kAdvertFrameCap];
  uint8_t hash[kHashSize];
  const size_t len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);
  SHA256 sha;
  const uint8_t type = 0x04;  // PAYLOAD_TYPE_ADVERT
  sha.update(&type, 1);
  sha.update(raw + 2, len - 2);
  uint8_t digest[32];
  sha.finalize(digest, sizeof digest);
  EXPECT_EQ(std::vector<uint8_t>(digest, digest + kHashSize), std::vector<uint8_t>(hash, hash + kHashSize));
}

TEST(Advert, APositionIsCarriedToTheMicrodegreeAtTheFourLimitsAndBelowZero) {
  struct Case {
    const char* lat;
    const char* lon;
    int32_t latMicro;
    int32_t lonMicro;
  };
  const Case cases[] = {
      {"56.162939", "10.203921", 56162939, 10203921},    // the exit node on the windowsill
      {"-33.868820", "-151.209290", -33868820, -151209290},  // a negative pair
      {"90", "180", 90000000, 180000000},                // the four limits
      {"-90", "-180", -90000000, -180000000},
      {"0", "0", 0, 0},
  };
  FixedIdentity id;
  for (const Case& c : cases) {
    AdvertFields f;
    f.publicKey = id.pub;
    f.name = "N";
    f.latMicro = typedDegrees("lat", c.lat);
    f.lonMicro = typedDegrees("lon", c.lon);
    f.atEpoch = 1793016000;
    uint8_t raw[kAdvertFrameCap];
    uint8_t hash[kHashSize];
    const size_t len = buildAdvert(f, id, raw, sizeof raw, hash);
    ASSERT_GT(len, 0u) << c.lat;
    const ReadAdvert a(raw, len);
    EXPECT_EQ(c.latMicro, a.latMicro) << c.lat;
    EXPECT_EQ(c.lonMicro, a.lonMicro) << c.lon;
    EXPECT_EQ(1, ed25519_verify(a.signature.data(), a.signedMessage.data(), a.signedMessage.size(), id.pub))
        << c.lat;
  }
}

TEST(Advert, ANameTooLongForAnAdvertWithAPositionIsCutAtAWholeCharacter) {
  // MAX_ADVERT_DATA_SIZE is 32 and the flags byte and the two degrees take nine of them, so a
  // name has 23 bytes - where mqtt.origin takes 31 (src/settings/Keys.cpp). The cut is
  // mesh::validUtf8PrefixLength's (AdvertDataHelpers.cpp:21), so it never splits a character.
  EXPECT_EQ(23u, kAdvertNameCap);
  FixedIdentity id;
  AdvertFields f;
  f.publicKey = id.pub;
  f.latMicro = 56162939;
  f.lonMicro = 10203921;
  f.atEpoch = 1793016000;
  uint8_t raw[kAdvertFrameCap];
  uint8_t hash[kHashSize];

  const char* const thirtyOne = "Grenaa windowsill at the top of";  // what mqtt.origin allows
  ASSERT_EQ(31u, std::strlen(thirtyOne));
  f.name = thirtyOne;
  size_t len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);
  EXPECT_EQ("Grenaa windowsill at th", ReadAdvert(raw, len).name) << "23 bytes of ASCII: all 23 fit";
  EXPECT_EQ(23u, advertNameBytes(thirtyOne));

  // A name whose 23rd byte would be the first half of a two-byte character: the whole character
  // goes, and 22 bytes are carried rather than a byte that is not a character.
  const std::string straddling = std::string(22, 'a') + "\xC3\xB8" + "bb";
  f.name = straddling.c_str();
  len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);
  const std::string cut = ReadAdvert(raw, len).name;
  EXPECT_EQ(std::string(22, 'a'), cut);
  EXPECT_EQ(22u, advertNameBytes(straddling.c_str()));
  EXPECT_EQ(straddling.substr(0, cut.size()), cut);

  // An empty name: ADV_NAME_MASK is not set and the advert is the position alone.
  f.name = "";
  len = buildAdvert(f, id, raw, sizeof raw, hash);
  ASSERT_GT(len, 0u);
  const ReadAdvert bare(raw, len);
  EXPECT_FALSE(bare.hasName);
  EXPECT_TRUE(bare.hasLatLon);
  EXPECT_EQ(2u + kPublicKeySize + 4u + kSignatureSize + 9u, len);
}

TEST(Advert, ItIsBuiltAnewEachTimeSoItsTimestampMoves) {
  FixedIdentity id;
  AdvertFields f;
  f.publicKey = id.pub;
  f.name = "MeshMaster-7F3A";
  f.latMicro = 56162939;
  f.lonMicro = 10203921;
  f.atEpoch = 1793016000;
  uint8_t first[kAdvertFrameCap];
  uint8_t second[kAdvertFrameCap];
  uint8_t hash[kHashSize];
  const size_t a = buildAdvert(f, id, first, sizeof first, hash);
  f.atEpoch = 1793016000 + 12 * 60 * 60;
  const size_t b = buildAdvert(f, id, second, sizeof second, hash);
  ASSERT_EQ(a, b);
  EXPECT_NE(0, std::memcmp(first, second, a)) << "the timestamp, and so the signature, moved";
  EXPECT_EQ(1793016000u + 12u * 60u * 60u, ReadAdvert(second, b).epoch);
}

TEST(Advert, NothingIsBuiltWithoutAKeyAClockOrRoom) {
  FixedIdentity id;
  AdvertFields f;
  f.name = "MeshMaster-7F3A";
  f.latMicro = 56162939;
  f.lonMicro = 10203921;
  f.atEpoch = 1793016000;
  uint8_t raw[kAdvertFrameCap];
  uint8_t hash[kHashSize];
  EXPECT_EQ(0u, buildAdvert(f, id, raw, sizeof raw, hash)) << "no public key";
  f.publicKey = id.pub;
  f.atEpoch = 0;
  EXPECT_EQ(0u, buildAdvert(f, id, raw, sizeof raw, hash)) << "no clock: an advert carries a timestamp";
  f.atEpoch = 1793016000;
  EXPECT_EQ(0u, buildAdvert(f, id, raw, 64, hash)) << "a buffer too small";
  EXPECT_GT(buildAdvert(f, id, raw, sizeof raw, hash), 0u);
}

TEST(Advert, NothingInTheObserverCanHandAPacketToTheRadio) {
  // Thomas's choice of 3 December: the brokers only, never on the air. The advert is built into a
  // buffer and handed to a Client::publish, and there is no other way out of src/observer/ - as a
  // grep for MeshCore's sending primitives and the airtime gate's own send, so that a line added
  // by mistake fails here before it reaches a board. (The neighbour sweep *does* put a request on
  // the air, and does it through NeighbourLink, which is the mesh's own seam - not one of these.)
  const char* const forbidden[] = {"sendFlood",   "sendDirect",      "sendZeroHop", "createAdvert",
                                   "obtainNewPacket", "releasePacket", "sendPacket",  "dispatch("};
  const fs::path dir = fs::path(PROJECT_DIR) / "src" / "observer";
  int files = 0;
  for (const auto& item : fs::directory_iterator(dir)) {
    if (!item.is_regular_file()) continue;
    files++;
    std::ifstream in(item.path());
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
      n++;
      // A citation of upstream's own function in a comment is how this file says where its bytes
      // come from; it is the call that is forbidden, so only code lines are read.
      const size_t code = line.find_first_not_of(" \t");
      if (code != std::string::npos && line.compare(code, 2, "//") == 0) continue;
      for (const char* word : forbidden) {
        EXPECT_EQ(std::string::npos, line.find(word)) << item.path().filename().string() << ":" << n << " names " << word;
      }
    }
  }
  EXPECT_GE(files, 18);
}

// ---- the rails ------------------------------------------------------------------------------

TEST(Rails, NothingInTheObserverOpensASocketOrKnowsTheNetwork) {
  // The connection's state machine is here (Connection.h, task 27) and its network client is not:
  // the board's esp-mqtt adapter is src/net/MqttClient.cpp, behind an interface, so no file of
  // src/observer/ may name a client, a socket or the WiFi - as a grep, so that a line added by
  // mistake fails here before it builds, and so that test/test_connection's fake is the only
  // other thing that has ever implemented the interface.
  const char* const forbidden[] = {"WiFiClient", "WiFi.h", "mqtt_client", "esp_mqtt", "socket(", "lwip/", "esp_tls", "HTTPClient",
                                   "PubSubClient", "Psychic", "connect("};
  const fs::path dir = fs::path(PROJECT_DIR) / "src" / "observer";
  int files = 0;
  for (const auto& item : fs::directory_iterator(dir)) {
    if (!item.is_regular_file()) continue;
    files++;
    std::ifstream in(item.path());
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
      n++;
      for (const char* word : forbidden) {
        EXPECT_EQ(std::string::npos, line.find(word)) << item.path().filename().string() << ":" << n << " names " << word;
      }
    }
  }
  EXPECT_GE(files, 16);
}

TEST(Rails, NothingInTheObserverWritesAPayloadToTheLog) {
  // The raw bytes and the payload are formatted into a message buffer and nowhere else: no
  // LOG_ call and no Serial in src/observer/ at all, so there is no line that could carry them.
  // The connections (Connection.cpp, task 27) report through one callback the board points at
  // the log, and test/test_connection reads the ring back after a run to hold that those lines
  // are counts and reasons; Observer.cpp's logf("%s", line) is that callback's board end.
  const fs::path dir = fs::path(PROJECT_DIR) / "src" / "observer";
  for (const auto& item : fs::directory_iterator(dir)) {
    if (!item.is_regular_file()) continue;
    std::ifstream in(item.path());
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
      n++;
      EXPECT_EQ(std::string::npos, line.find("LOG_")) << item.path().filename().string() << ":" << n;
      EXPECT_EQ(std::string::npos, line.find("Serial.")) << item.path().filename().string() << ":" << n;
      // A printf that is not an snprintf into a buffer: nothing here prints.
      for (size_t at = line.find("printf("); at != std::string::npos; at = line.find("printf(", at + 1)) {
        EXPECT_TRUE(at > 0 && line[at - 1] == 'n') << item.path().filename().string() << ":" << n << " prints";
      }
    }
  }
}

// **What `status` says when a board holds one slot of two** (task p1.32-94, deliverable 4), and
// **the two counters the heartbeat carries beside the library's own six** (deliverable 6). Both
// are src/observer/Observer.cpp's, which no host build compiles - it is the board's end of the
// seam, with Preferences and MeshCore in it - so the words are held here as a grep, the way the
// state words of a slot are held in test/test_connection. The behaviour behind them is tested:
// test/test_connection drives the slot that waits and the two counters' arithmetic.
TEST(Rails, TheObserverSaysOneOfTwoWaitingForHeapAndCarriesTheTwoCounters) {
  std::ifstream in(fs::path(PROJECT_DIR) / "src" / "observer" / "Observer.cpp", std::ios::binary);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  ASSERT_FALSE(text.empty()) << "src/observer/Observer.cpp could not be read";

  // `status`: 1 of 2 slot(s) connected, 1 waiting for heap (not an error).
  EXPECT_NE(std::string::npos, text.find("%d of %d slot(s) connected%s (get mqtt.status)"))
      << "the count of connected slots, with room for what is waiting";
  EXPECT_NE(std::string::npos, text.find(", %d waiting for heap (not an error)"))
      << "a board that holds one slot is not a board with a fault";
  EXPECT_NE(std::string::npos, text.find("observer::SlotState::WaitingForHeap"))
      << "and it is the state that is counted, not a guess from the number of slots";

  // The heartbeat's two counters, by the names meshmaster.dk shows them under, from the
  // connections' own sums over every slot.
  EXPECT_NE(std::string::npos, text.find("\"observerGaveWay\""));
  EXPECT_NE(std::string::npos, text.find("\"observerErrors\""));
  EXPECT_NE(std::string::npos, text.find("link_.heapYields()"));
  EXPECT_NE(std::string::npos, text.find("link_.transportErrors()"));
}

// **The board's end of `recv_errors`** (src/main.cpp and src/observer/Observer.cpp, which no host
// build compiles): the count is MeshCore's own, read from the radio, capped where an int ends, and
// handed to the status message and to nothing else - the packet path does not name it.
TEST(Rails, TheStatusCarriesTheRadiosReceiveErrorsAndThePacketPathDoesNot) {
  auto read = [](const char* rel) {
    std::ifstream in(fs::path(PROJECT_DIR) / rel, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  };
  const std::string mainCpp = read("src/main.cpp");
  const std::string observerCpp = read("src/observer/Observer.cpp");
  ASSERT_FALSE(mainCpp.empty());
  ASSERT_FALSE(observerCpp.empty());

  EXPECT_NE(std::string::npos, mainCpp.find("radio_driver.getPacketsRecvErrors()"));
  EXPECT_NE(std::string::npos, mainCpp.find("s.recvErrors = recvErrors > 0x7FFFFFFFu ? 0x7FFFFFFF"));

  const size_t status = observerCpp.find("size_t Observer::formatStatus(");
  ASSERT_NE(std::string::npos, status);
  const size_t statusEnd = observerCpp.find("\n}\n", status);
  ASSERT_NE(std::string::npos, statusEnd);
  const size_t copy = observerCpp.find("f.recvErrors = s.recvErrors;");
  EXPECT_TRUE(copy != std::string::npos && copy > status && copy < statusEnd)
      << "the count is copied into the status fields, inside formatStatus";
  int mentions = 0;
  for (size_t at = observerCpp.find("recvErrors"); at != std::string::npos; at = observerCpp.find("recvErrors", at + 1)) mentions++;
  EXPECT_EQ(2, mentions) << "and Observer.cpp names it nowhere else - not on the way to a packet message";
}

// PlatformIO's googletest integration links no gtest_main, so every test file brings its own.
int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
