// The serial console's parser, one test per line shape and per refusal (tasks/phase-1/01):
// every key, both secret keys' redaction, a malformed line, an unknown key, a value out of range
// (radio.tx above 22) - and the README's provisioning session replayed line for line, so the
// documented session is the one the console accepts.

#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "console/Parser.h"
#include "mesh/Receiver.h"
#include "observer/Board.h"
#include "settings/Keys.h"

#ifndef PROJECT_DIR
#error "PROJECT_DIR must be defined; platformio.ini's [env:native] does it"
#endif

using mm::kKeyCount;
using mm::kKeys;
using mm::ParseResult;
using mm::parseLine;
using mm::Verb;

namespace {

std::string describe(const mm::KeyDef& key, const char* stored) {
  char out[256];
  mm::describeValue(key, stored, out, sizeof out);
  return out;
}

std::string setReply(const mm::KeyDef& key) {
  char out[64];
  mm::replyForSet(key, out, sizeof out);
  return out;
}

}  // namespace

// ---- the keys -------------------------------------------------------------------------------

TEST(Keys, TheTableHasTheThirtyFiveKeysTheTasksAskFor) {
  // The twelve of phase 1, the receiver's timer (task p1.18-66), the two of the flood scope
  // (task p1.8-32), the node's own position (task p1.24-76), the sixteen of the observer
  // (task p1.7-26) and the two of its neighbour report (task p1.8-33), in `get`'s order.
  const char* expected[] = {"wifi.ssid",      "wifi.pass",      "meshmaster.url",  "meshmaster.token", "radio.freq",
                            "radio.bw",       "radio.sf",       "radio.cr",        "radio.tx",         "agc.reset.interval",
                            "log.level",      "log.frames",     "display.timeout", "flood.scope",      "flood.unscoped",
                            "lat",            "lon",
                            "mqtt.origin",    "mqtt.iata",      "mqtt.owner",      "mqtt.email",       "mqtt.neighbors",
                            "mqtt.neighbors.interval",
                            "mqtt1.preset",   "mqtt1.server",   "mqtt1.audience",  "mqtt1.topic",      "mqtt1.username",
                            "mqtt1.password", "mqtt2.preset",   "mqtt2.server",    "mqtt2.audience",   "mqtt2.topic",
                            "mqtt2.username", "mqtt2.password"};
  ASSERT_EQ(kKeyCount, static_cast<int>(sizeof expected / sizeof expected[0]));
  for (int i = 0; i < kKeyCount; i++) {
    EXPECT_STREQ(expected[i], kKeys[i].name);
    EXPECT_EQ(&kKeys[i], mm::findKey(expected[i]));
  }
}

TEST(Keys, NvsNamesFitTheFifteenCharacterLimitAndAreUnique) {
  for (int i = 0; i < kKeyCount; i++) {
    EXPECT_LE(std::strlen(kKeys[i].nvs), 15u) << kKeys[i].name;
    for (int j = i + 1; j < kKeyCount; j++) EXPECT_STRNE(kKeys[i].nvs, kKeys[j].nvs);
  }
}

TEST(Keys, ExactlyTheFourSecretsAreSecret) {
  int secrets = 0;
  for (const mm::KeyDef& k : kKeys) {
    if (mm::isSecret(k)) secrets++;
  }
  EXPECT_EQ(4, secrets);
  EXPECT_TRUE(mm::isSecret(*mm::findKey("wifi.pass")));
  EXPECT_TRUE(mm::isSecret(*mm::findKey("meshmaster.token")));
  EXPECT_TRUE(mm::isSecret(*mm::findKey("mqtt1.password")));
  EXPECT_TRUE(mm::isSecret(*mm::findKey("mqtt2.password")));
}

TEST(Keys, WifiPwdIsAnotherNameForWifiPass) {
  // The observer firmware's name for the passphrase (task p1.7-26): the same key, so the same
  // redaction - and `get wifi.pwd` says what `get wifi.pass` says.
  EXPECT_EQ(mm::findKey("wifi.pass"), mm::findKey("wifi.pwd"));
  const ParseResult r = parseLine("set wifi.pwd correct horse battery");
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_STREQ("wifi.pass", r.command.key->name);
  EXPECT_STREQ("correct horse battery", r.command.value);
  EXPECT_EQ("ok wifi.pass", setReply(*r.command.key));
  EXPECT_EQ("wifi.pass set", describe(*parseLine("get wifi.pwd").command.key, "x"));
  EXPECT_EQ(nullptr, mm::findKey("wifi.password")) << "only the observer firmware's spelling";
}

TEST(Keys, TimezoneAndBridgeSourceAreAnsweredNotStored) {
  for (const char* line : {"set timezone CEST", "set bridge.source rx", "get timezone", "set timezone", "get bridge.source"}) {
    const ParseResult r = parseLine(line);
    EXPECT_TRUE(r.ok) << line << ": " << r.error;
    EXPECT_EQ(Verb::Note, r.command.verb) << line;
    ASSERT_NE(nullptr, r.command.note) << line;
    EXPECT_EQ(nullptr, r.command.key) << line;
  }
  EXPECT_STREQ("timezone: nothing to set; this firmware keeps UTC from the server or SNTP, and what it publishes is stamped in UTC",
               parseLine("set timezone CEST").command.note);
  EXPECT_STREQ("bridge.source: nothing to set; an exit node publishes what it receives (rx) and forwards nothing",
               parseLine("set bridge.source rx").command.note);
  EXPECT_EQ(Verb::Presets, parseLine("get mqtt.presets").command.verb);
  EXPECT_FALSE(parseLine("set mqtt.presets x").ok) << "the list is read, never set";
  // Task p1.7-27: the two broker slots' state, as one line each.
  EXPECT_TRUE(parseLine("get mqtt.status").ok);
  EXPECT_EQ(Verb::MqttStatus, parseLine("get mqtt.status").command.verb);
  EXPECT_EQ(nullptr, parseLine("get mqtt.status").command.key);
  EXPECT_FALSE(parseLine("set mqtt.status on").ok) << "read, never set";
  EXPECT_FALSE(parseLine("get mqtt.status 1").ok) << "get takes one word";
}

TEST(Keys, EveryKeyAcceptsAValidValueAndSetIsAcceptedForIt) {
  struct Sample {
    const char* key;
    const char* value;
  };
  const Sample samples[] = {
      {"wifi.ssid", "Twinoak"},
      {"wifi.pass", "correct horse battery"},
      {"meshmaster.url", "https://meshmaster.dk"},
      {"meshmaster.token", "mma_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"},
      {"radio.freq", "869.618"},
      {"radio.bw", "62.5"},
      {"radio.sf", "8"},
      {"radio.cr", "8"},
      {"radio.tx", "22"},
      {"agc.reset.interval", "4"},
      {"log.level", "debug"},
      {"log.frames", "on"},
      {"display.timeout", "300"},
      {"flood.scope", "dk-aarhus"},
      {"flood.unscoped", "never"},
      {"lat", "56.162939"},
      {"lon", "10.203921"},
      {"mqtt.origin", "Window at Grenaa"},
      {"mqtt.iata", "AAR"},
      {"mqtt.owner", "0123456789ABCDEF0123456789abcdef0123456789ABCDEF0123456789abcdef"},
      {"mqtt.email", "thomas@example.dk"},
      {"mqtt.neighbors", "off"},
      {"mqtt.neighbors.interval", "48"},
      {"mqtt1.preset", "meshview"},
      {"mqtt1.server", "wss://mqtt.meshview.dk:443/mqtt"},
      {"mqtt1.audience", "mqtt.meshview.dk"},
      {"mqtt1.topic", "meshcore/{iata}/{device}/{type}"},
      {"mqtt1.username", "observer"},
      {"mqtt1.password", "correct horse battery"},
      {"mqtt2.preset", "meshmapper"},
      {"mqtt2.server", "mqtts://broker.example.org:8883"},
      {"mqtt2.audience", "broker.example.org"},
      {"mqtt2.topic", "mine/{device}/{type}"},
      {"mqtt2.username", "observer"},
      {"mqtt2.password", "correct horse battery"},
  };
  ASSERT_EQ(kKeyCount, static_cast<int>(sizeof samples / sizeof samples[0]));
  for (const Sample& s : samples) {
    const std::string line = std::string("set ") + s.key + " " + s.value;
    const ParseResult r = parseLine(line.c_str());
    EXPECT_TRUE(r.ok) << line << ": " << r.error;
    EXPECT_EQ(Verb::Set, r.command.verb) << line;
    ASSERT_NE(nullptr, r.command.key) << line;
    EXPECT_STREQ(s.key, r.command.key->name);
    EXPECT_STREQ(s.value, r.command.value);

    const std::string get = std::string("get ") + s.key;
    const ParseResult g = parseLine(get.c_str());
    EXPECT_TRUE(g.ok) << get << ": " << g.error;
    EXPECT_EQ(Verb::Get, g.command.verb);
    EXPECT_STREQ(s.key, g.command.key->name);
  }
}

// ---- redaction ------------------------------------------------------------------------------

TEST(Redaction, TheWifiPassphraseIsNeverInWhatGetPrints) {
  const mm::KeyDef& key = *mm::findKey("wifi.pass");
  EXPECT_EQ("wifi.pass set", describe(key, "correct horse battery"));
  EXPECT_EQ("wifi.pass unset", describe(key, nullptr));
  EXPECT_EQ("wifi.pass unset", describe(key, ""));
  EXPECT_EQ("ok wifi.pass", setReply(key));
}

TEST(Redaction, TheAgentTokenIsNeverInWhatGetPrints) {
  const mm::KeyDef& key = *mm::findKey("meshmaster.token");
  const char* token = "mma_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx";
  const std::string shown = describe(key, token);
  EXPECT_EQ("meshmaster.token set", shown);
  EXPECT_EQ(std::string::npos, shown.find("mma_"));
  EXPECT_EQ("meshmaster.token unset", describe(key, nullptr));
  EXPECT_EQ("ok meshmaster.token", setReply(key));
}

TEST(Redaction, ANonSecretPrintsItsValueOrItsFallback) {
  EXPECT_EQ("wifi.ssid Twinoak", describe(*mm::findKey("wifi.ssid"), "Twinoak"));
  EXPECT_EQ("wifi.ssid unset", describe(*mm::findKey("wifi.ssid"), nullptr));
  EXPECT_EQ("radio.freq unset (869.618)", describe(*mm::findKey("radio.freq"), nullptr));
  EXPECT_EQ("radio.freq 868.0", describe(*mm::findKey("radio.freq"), "868.0"));
  EXPECT_EQ("log.frames unset (off)", describe(*mm::findKey("log.frames"), ""));
}

// ---- refusals -------------------------------------------------------------------------------

TEST(Refusals, AMalformedLineIsRefusedWithAReason) {
  ParseResult r = parseLine("set");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("set needs a key and a value: set <key> <value>", r.error);

  r = parseLine("set wifi.ssid");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("set wifi.ssid needs a value: set wifi.ssid <value>", r.error);

  r = parseLine("get wifi.ssid extra");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("get takes one key: get <key>", r.error);

  r = parseLine("status now");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("status takes no argument", r.error);

  r = parseLine("frobnicate");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("unknown command: frobnicate (try 'help')", r.error);

  r = parseLine("set wifi.ssid \x01name");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("control characters are not accepted", r.error);

  const std::string tooLong = "set wifi.ssid " + std::string(300, 'a');
  r = parseLine(tooLong.c_str());
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("line too long (200 characters at most)", r.error);
}

TEST(Refusals, AnUnknownKeyIsRefusedOnSetAndOnGet) {
  ParseResult r = parseLine("set wifi.password hunter22");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("unknown key: wifi.password (try 'help')", r.error);

  r = parseLine("get radio.power");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("unknown key: radio.power (try 'help')", r.error);
}

TEST(Refusals, RadioTxAboveTwentyTwoIsOutOfRange) {
  ParseResult r = parseLine("set radio.tx 23");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("radio.tx: out of range, -9..22", r.error);
  EXPECT_EQ(nullptr, r.command.key);
  EXPECT_EQ(Verb::Empty, r.command.verb);

  EXPECT_TRUE(parseLine("set radio.tx 22").ok);
  EXPECT_TRUE(parseLine("set radio.tx -9").ok);
  EXPECT_FALSE(parseLine("set radio.tx -10").ok);
  EXPECT_FALSE(parseLine("set radio.tx 22.5").ok);
  EXPECT_STREQ("radio.tx: not a whole number", parseLine("set radio.tx high").error);
}

TEST(Refusals, TheOtherNumericKeysHoldMeshCoresRanges) {
  EXPECT_STREQ("radio.freq: out of range, 150..2500", parseLine("set radio.freq 100").error);
  EXPECT_STREQ("radio.freq: not a number", parseLine("set radio.freq 869,618").error);
  EXPECT_STREQ("radio.bw: out of range, 7.8..500", parseLine("set radio.bw 1000").error);
  EXPECT_STREQ("radio.sf: out of range, 5..12", parseLine("set radio.sf 13").error);
  EXPECT_STREQ("radio.cr: out of range, 5..8", parseLine("set radio.cr 4").error);
  EXPECT_TRUE(parseLine("set radio.bw 7.8").ok);
  EXPECT_TRUE(parseLine("set radio.sf 12").ok);
}

TEST(Refusals, TheUrlNeedsTheHttpsScheme) {
  EXPECT_STREQ("meshmaster.url: the scheme must be https://", parseLine("set meshmaster.url http://meshmaster.dk").error);
  EXPECT_STREQ("meshmaster.url: the scheme must be https://", parseLine("set meshmaster.url meshmaster.dk").error);
  EXPECT_STREQ("meshmaster.url: https://host[:port][/path], at most 128 characters",
               parseLine("set meshmaster.url https://").error);
  EXPECT_STREQ("meshmaster.url: '?' is not allowed in a URL here", parseLine("set meshmaster.url https://a.dk/?x").error);
  EXPECT_TRUE(parseLine("set meshmaster.url https://meshmaster.dk").ok);
  EXPECT_TRUE(parseLine("set meshmaster.url https://localhost:5001").ok);
  EXPECT_TRUE(parseLine("set meshmaster.url https://meshmaster.dk/").ok);
}

TEST(Refusals, TheTokenHasTheServersShape) {
  EXPECT_STREQ("meshmaster.token: a meshmaster.dk agent token starts with mma_",
               parseLine("set meshmaster.token mmp_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx").error);
  EXPECT_STREQ("meshmaster.token: 12..128 characters", parseLine("set meshmaster.token mma_abc").error);
  EXPECT_STREQ("meshmaster.token: letters, digits, - and _ after mma_",
               parseLine("set meshmaster.token mma_xxxxxxxxxx+xxxxxxxxxx").error);
}

TEST(Refusals, TheWifiValuesAreBounded) {
  EXPECT_STREQ("wifi.pass: 8..63 characters", parseLine("set wifi.pass short").error);
  EXPECT_STREQ("wifi.ssid: 1..32 characters", parseLine("set wifi.ssid 123456789012345678901234567890123").error);
  EXPECT_TRUE(parseLine("set wifi.ssid a b c").ok);
  EXPECT_STREQ("a b c", parseLine("set wifi.ssid a b c").command.value);
}

TEST(Refusals, LogKeysTakeTheirWordsOnly) {
  EXPECT_STREQ("log.level: error | warn | info | debug", parseLine("set log.level verbose").error);
  EXPECT_STREQ("log.frames: on | off", parseLine("set log.frames yes").error);
}

TEST(Refusals, TheObserverKeysHoldTheObserverFirmwaresShapes) {
  // mqtt.iata: three letters, any case typed, uppercase stored (task p1.7-26).
  EXPECT_STREQ("mqtt.iata: three letters, e.g. AAR", parseLine("set mqtt.iata AARH").error);
  EXPECT_STREQ("mqtt.iata: three letters, e.g. AAR", parseLine("set mqtt.iata A1R").error);
  EXPECT_STREQ("AAR", parseLine("set mqtt.iata aar").command.value);
  EXPECT_STREQ("CPH", parseLine("set mqtt.iata Cph").command.value);
  // mqtt.owner: 64 hex digits.
  EXPECT_STREQ("mqtt.owner: a public key is 64 hex digits", parseLine("set mqtt.owner 0123").error);
  EXPECT_STREQ("mqtt.owner: a public key is 64 hex digits",
               parseLine("set mqtt.owner 0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEG").error);
  // mqtt.email: one @, no spaces.
  EXPECT_STREQ("mqtt.email: name@host, at most 63 characters", parseLine("set mqtt.email thomas").error);
  EXPECT_STREQ("mqtt.email: name@host, at most 63 characters", parseLine("set mqtt.email thomas@ example.dk").error);
  EXPECT_TRUE(parseLine("set mqtt.email thomas@example.dk").ok);
  // mqttN.preset: the table's names and the two words, case-sensitive.
  EXPECT_STREQ("mqtt1.preset: none | meshview | meshmapper | custom (get mqtt.presets)", parseLine("set mqtt1.preset analyzer-us").error);
  EXPECT_STREQ("mqtt2.preset: none | meshview | meshmapper | custom (get mqtt.presets)", parseLine("set mqtt2.preset MeshView").error);
  EXPECT_TRUE(parseLine("set mqtt1.preset none").ok);
  EXPECT_TRUE(parseLine("set mqtt2.preset custom").ok);  // the host's profile is the V4's (observer/Board.cpp): two slots
  // mqttN.server: TLS only.
  EXPECT_STREQ("mqtt1.server: the scheme must be wss:// or mqtts:// (TLS is verified; ws:// and mqtt:// are not taken)",
               parseLine("set mqtt1.server ws://192.168.1.50:9001/mqtt").error);
  EXPECT_STREQ("mqtt1.server: the scheme must be wss:// or mqtts:// (TLS is verified; ws:// and mqtt:// are not taken)",
               parseLine("set mqtt1.server mqtt://mqtt.tennmesh.com:1883").error);
  EXPECT_STREQ("mqtt1.server: wss://host[:port][/path] or mqtts://host[:port], at most 63 characters",
               parseLine("set mqtt1.server wss://").error);
  EXPECT_STREQ("mqtt1.server: '?' is not allowed in a URL here", parseLine("set mqtt1.server wss://a.dk/?x").error);
  EXPECT_TRUE(parseLine("set mqtt1.server wss://mqtt.meshview.dk:443/mqtt").ok);
  EXPECT_TRUE(parseLine("set mqtt1.server mqtts://meshrank.net:8883").ok);
  // mqttN.audience: a host name.
  EXPECT_STREQ("mqtt1.audience: a host name, letters, digits, . and -, at most 63 characters",
               parseLine("set mqtt1.audience wss://mqtt.meshview.dk").error);
  EXPECT_STREQ("mqtt1.audience: a host name, letters, digits, . and -, at most 63 characters", parseLine("set mqtt1.audience .dk").error);
  // mqttN.topic: no wildcard, no space.
  EXPECT_STREQ("mqtt1.topic: a topic template of printable characters, no space, + or #, at most 95 characters",
               parseLine("set mqtt1.topic meshcore/+/{device}/#").error);
  EXPECT_STREQ("mqtt1.topic: a topic template of printable characters, no space, + or #, at most 95 characters",
               parseLine("set mqtt1.topic meshcore/{iata} x").error);
  EXPECT_TRUE(parseLine("set mqtt1.topic meshcore/{iata}/{device}/{type}").ok);
  // The sizes are the observer firmware's buffers less the NUL.
  EXPECT_STREQ("mqtt.origin: 1..31 characters", parseLine(("set mqtt.origin " + std::string(32, 'a')).c_str()).error);
  EXPECT_STREQ("mqtt1.username: 1..31 characters", parseLine(("set mqtt1.username " + std::string(32, 'a')).c_str()).error);
  EXPECT_STREQ("mqtt1.password: 1..63 characters", parseLine(("set mqtt1.password " + std::string(64, 'a')).c_str()).error);
}

TEST(Redaction, ASlotPasswordIsNeverInWhatGetPrints) {
  const mm::KeyDef& key = *mm::findKey("mqtt2.password");
  EXPECT_EQ("mqtt2.password set", describe(key, "correct horse battery"));
  EXPECT_EQ("mqtt2.password unset", describe(key, nullptr));
  EXPECT_EQ("ok mqtt2.password", setReply(key));
  EXPECT_EQ("mqtt1.preset unset (none)", describe(*mm::findKey("mqtt1.preset"), ""));
  EXPECT_EQ("mqtt.iata AAR", describe(*mm::findKey("mqtt.iata"), "AAR"));
}

// ---- the other line shapes ------------------------------------------------------------------

TEST(Lines, BlankAndWhitespaceLinesAreNothing) {
  EXPECT_EQ(Verb::Empty, parseLine("").command.verb);
  EXPECT_TRUE(parseLine("").ok);
  EXPECT_EQ(Verb::Empty, parseLine("   \r\n").command.verb);
  EXPECT_EQ(Verb::Empty, parseLine(nullptr).command.verb);
}

TEST(Lines, TheArgumentlessVerbsParseWithATerminalsLineEnding) {
  EXPECT_EQ(Verb::Help, parseLine("help\r\n").command.verb);
  EXPECT_EQ(Verb::Status, parseLine("status\r").command.verb);
  EXPECT_EQ(Verb::Wifi, parseLine("  wifi  ").command.verb);
  EXPECT_EQ(Verb::Reboot, parseLine("reboot\n").command.verb);
  EXPECT_EQ(Verb::GetAll, parseLine("get").command.verb);
  EXPECT_EQ(Verb::Mesh, parseLine("mesh").command.verb);
  EXPECT_EQ(Verb::Server, parseLine("server\r\n").command.verb);
  EXPECT_EQ(Verb::Jobs, parseLine("  jobs ").command.verb);
  EXPECT_EQ(Verb::Sessions, parseLine("sessions\r\n").command.verb);
  // Task 06's three: the counters, why the board restarted, and the log ring.
  EXPECT_EQ(Verb::Errors, parseLine("errors\r\n").command.verb);
  EXPECT_EQ(Verb::Reboots, parseLine("  reboots  ").command.verb);
  EXPECT_EQ(Verb::Dump, parseLine("dump\n").command.verb);
  // `reboots` is not `reboot`, and typing one must never do the other.
  EXPECT_EQ(Verb::Reboot, parseLine("reboot").command.verb);
  EXPECT_EQ(Verb::Reboots, parseLine("reboots").command.verb);

  // Each of them takes no argument, and says so by name rather than "unknown command".
  const char* const withAnArgument[] = {"help x",    "status x",  "mesh x",  "server x",  "jobs x",
                                        "sessions x", "errors x", "reboots x", "dump x",  "wifi x",
                                        "reboot x"};
  for (const char* line : withAnArgument) {
    const ParseResult r = parseLine(line);
    EXPECT_FALSE(r.ok) << line;
    EXPECT_NE(std::string(r.error).find("takes no argument"), std::string::npos) << line << " said: " << r.error;
  }
}

TEST(Lines, EraseNeedsItsConfirmationWord) {
  ParseResult r = parseLine("erase");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("erase forgets every setting; to do it, type: erase confirm", r.error);

  r = parseLine("erase yes");
  EXPECT_FALSE(r.ok);
  EXPECT_STREQ("erase: the word is 'confirm'", r.error);

  r = parseLine("erase confirm");
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(Verb::Erase, r.command.verb);
}

// `update`, `update slot`, `update fetch <id>`, `update apply` and `update back` (tasks p1.15-57,
// p1.15-59, p1.15-60 and p1.16-64). The second erases and writes a sector of flash, the third
// fetches a release off the network and the last two restart the board into another firmware, so
// the grammar is exactly those five shapes: anything else is a refusal that says what to type.
TEST(Lines, UpdateTakesNothingTheWordSlotTheWordApplyTheWordBackOrFetchAndAnId) {
  ParseResult r = parseLine("update");
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(Verb::Update, r.command.verb);
  EXPECT_EQ(Verb::Update, parseLine("  update \r\n").command.verb);

  r = parseLine("update slot");
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(Verb::UpdateSlot, r.command.verb);
  EXPECT_EQ(Verb::UpdateSlot, parseLine("update   slot  ").command.verb) << "the gap between the two words is trimmed";

  r = parseLine("update apply");
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(Verb::UpdateApply, r.command.verb);
  EXPECT_EQ(Verb::UpdateApply, parseLine("  update   apply \r\n").command.verb);

  // `update back` (task p1.16-64): switch to whatever lies in the other slot, on trial like any
  // other. One word, as the three before it are.
  r = parseLine("update back");
  EXPECT_TRUE(r.ok) << r.error;
  EXPECT_EQ(Verb::UpdateBack, r.command.verb);
  EXPECT_EQ(Verb::UpdateBack, parseLine("  update   back \r\n").command.verb);

  for (const char* line : {"update now", "update slots", "update slot now", "update confirm", "update 1",
                           "update applied", "update apply now", "update Apply", "update backwards",
                           "update back now", "update Back", "update backward"}) {
    const ParseResult x = parseLine(line);
    EXPECT_FALSE(x.ok) << line;
    EXPECT_STREQ(
        "update takes no argument, the word 'slot', the word 'apply', the word 'back', or 'fetch <release id>'",
        x.error)
        << line;
  }
  EXPECT_FALSE(parseLine("Update").ok);
}

TEST(Lines, UpdateFetchTakesOneReleaseIdAndNothingElse) {
  ParseResult r = parseLine("update fetch 12");
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_EQ(Verb::UpdateFetch, r.command.verb);
  EXPECT_STREQ("12", r.command.value);

  r = parseLine("update   fetch    7  ");
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_EQ(Verb::UpdateFetch, r.command.verb);
  EXPECT_STREQ("7", r.command.value) << "the gaps are trimmed, as they are for `update slot`";

  EXPECT_STREQ("1234567890", parseLine("update fetch 1234567890").command.value);

  // The id becomes a path this board asks the server for, so nothing but digits ever does.
  for (const char* line : {"update fetch", "update fetch 12 34", "update fetch v0.8.0",
                           "update fetch ../6", "update fetch 7/files", "update fetch -1",
                           "update fetch 12345678901", "update fetch 0", "update fetch 007",
                           "update fetch 7%2e", "update Fetch 7"}) {
    const ParseResult x = parseLine(line);
    EXPECT_FALSE(x.ok) << line;
    EXPECT_NE('\0', x.error[0]) << line;
  }
  EXPECT_STREQ("update fetch takes one release id: update fetch 12", parseLine("update fetch").error);
}

TEST(Lines, VerbsAreCaseSensitiveLikeTheKeys) {
  EXPECT_FALSE(parseLine("SET wifi.ssid x").ok);
  EXPECT_FALSE(parseLine("set Wifi.ssid x").ok);
}

// ---- the README's session -------------------------------------------------------------------

// Every ```console block of README.md, replayed: a "> set" line must be accepted and answered
// with the reply the board gives, a "> get" line answered with what the board prints from the
// values the session has set so far, and every other prompt line must parse. That is what
// "the README's provisioning session is what the console actually accepts, line for line" means.
TEST(Readme, TheProvisioningSessionIsAcceptedLineForLine) {
  std::ifstream in(std::string(PROJECT_DIR) + "/README.md");
  ASSERT_TRUE(in.is_open()) << PROJECT_DIR << "/README.md";

  std::vector<std::string> lines;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(line);
  }

  std::map<std::string, std::string> store;
  int promptLines = 0;
  int blocks = 0;
  for (size_t i = 0; i < lines.size(); i++) {
    if (lines[i] != "```console") continue;
    blocks++;
    size_t j = i + 1;
    for (; j < lines.size() && lines[j] != "```"; j++) {
      const std::string& l = lines[j];
      if (l.rfind(">", 0) != 0) continue;  // a reply line: checked by the prompt line before it
      promptLines++;
      const std::string typed = l.size() > 1 ? l.substr(2) : "";
      const ParseResult r = parseLine(typed.c_str());
      const std::string next = j + 1 < lines.size() ? lines[j + 1] : "";
      if (next.rfind("error: ", 0) == 0) {
        // The README shows a refusal: the parser must refuse, with that exact line.
        EXPECT_FALSE(r.ok) << "README.md line " << (j + 1) << ": '" << l << "' was accepted";
        EXPECT_EQ(next, std::string("error: ") + r.error) << "README.md line " << (j + 2);
        continue;
      }
      EXPECT_TRUE(r.ok) << "README.md line " << (j + 1) << ": '" << l << "' -> " << r.error;
      if (!r.ok) continue;

      if (r.command.verb == Verb::Set) {
        store[r.command.key->name] = r.command.value;
        ASSERT_LT(j + 1, lines.size());
        EXPECT_EQ(setReply(*r.command.key), lines[j + 1]) << "README.md line " << (j + 2);
      } else if (r.command.verb == Verb::Get) {
        const auto it = store.find(r.command.key->name);
        ASSERT_LT(j + 1, lines.size());
        EXPECT_EQ(describe(*r.command.key, it == store.end() ? nullptr : it->second.c_str()), lines[j + 1])
            << "README.md line " << (j + 2);
      } else if (r.command.verb == Verb::GetAll) {
        for (int k = 0; k < kKeyCount; k++) {
          ASSERT_LT(j + 1 + k, lines.size());
          const auto it = store.find(kKeys[k].name);
          EXPECT_EQ(describe(kKeys[k], it == store.end() ? nullptr : it->second.c_str()), lines[j + 1 + k])
              << "README.md line " << (j + 2 + k);
        }
      }
    }
    i = j;
  }
  EXPECT_GE(blocks, 1) << "README.md has no ```console block";
  EXPECT_GE(promptLines, 6) << "the README's session is shorter than a provisioning";
  EXPECT_NE(store.end(), store.find("wifi.ssid")) << "the session never sets wifi.ssid";
  EXPECT_NE(store.end(), store.find("meshmaster.token")) << "the session never sets the token";
}

// PlatformIO's googletest integration links no gtest_main, so every test file brings its own.
// A slot the board has no memory for takes no preset but `none` (tasks p1.8-31 and p1.9-37,
// observer/Board.h). Since the walk of 2 November both boards this repository builds open both
// slots, so neither is refused one; the refusal is shown here through a profile with a single
// slot, as one line with the reason - the same line `get mqtt.status` prints for a slot a board
// will not open. `none` is always taken, so a board that was given a slot 2 can be told to
// forget it.
TEST(Set, ASlotTheBoardHasNoMemoryForTakesNoPresetButNone) {
  static constexpr mm::observer::BoardProfile kOneSlot = {
      "one_slot", 1, false, 19468u, 0, 26404u, "this test's own profile", "this test's own profile", true};
  mm::observer::useBoardProfile(&kOneSlot);
  EXPECT_STREQ("mqtt2.preset: this board has memory for one broker only", parseLine("set mqtt2.preset meshmapper").error);
  EXPECT_STREQ("mqtt2.preset: this board has memory for one broker only", parseLine("set mqtt2.preset custom").error);
  EXPECT_TRUE(parseLine("set mqtt2.preset none").ok);
  EXPECT_TRUE(parseLine("set mqtt1.preset meshmapper").ok) << "slot 1 takes any preset on any board";
  EXPECT_TRUE(parseLine("set mqtt2.server wss://broker.example.net:443/mqtt").ok) << "only the preset is refused";
  mm::observer::useBoardProfile(&mm::observer::kHeltecV3);
  EXPECT_TRUE(parseLine("set mqtt2.preset meshmapper").ok) << "a V3 fits two slots since task p1.9-37";
  EXPECT_TRUE(parseLine("set mqtt2.preset custom").ok);
  mm::observer::useBoardProfile(&mm::observer::kHeltecV4);
  EXPECT_TRUE(parseLine("set mqtt2.preset meshmapper").ok);
  EXPECT_TRUE(parseLine("set mqtt2.preset custom").ok);
  mm::observer::useBoardProfile(nullptr);
  EXPECT_EQ(2, mm::observer::boardProfile().slots) << "the host builds with the V4's profile";
}

// `display.timeout` is not a key on a board with no panel (task p1.28-81): it is in no `get`, no
// `help` and no report, and a `set` or a `get` of it is refused in a sentence that says why. One
// property of one row (KeyNeeds::Panel) read off the board's profile, so the lists have no test
// of their own - and this is both answers of that one rule, the ThinkNode M7's and a Heltec's.
TEST(Keys, ABoardWithNoPanelHasNoDisplayTimeoutAndAHeltecHasItAsBefore) {
  const mm::KeyDef& key = *mm::findKey("display.timeout");
  EXPECT_EQ(mm::KeyNeeds::Panel, key.needs) << "the one row of the table that names a piece of hardware";

  // A Heltec, which is what the host builds as: the key is there, as it always was.
  mm::observer::useBoardProfile(&mm::observer::kHeltecV3);
  EXPECT_TRUE(mm::keyOnThisBoard(key)) << "`get` and `help` list it";
  EXPECT_EQ(nullptr, mm::keyAbsentReason(key));
  EXPECT_TRUE(parseLine("set display.timeout 300").ok);
  EXPECT_TRUE(parseLine("get display.timeout").ok);

  // The ThinkNode M7, which has none.
  mm::observer::useBoardProfile(&mm::observer::kThinkNodeM7);
  EXPECT_FALSE(mm::keyOnThisBoard(key)) << "`get` and `help` leave it out";
  EXPECT_STREQ("this board has no display panel", mm::keyAbsentReason(key));
  EXPECT_STREQ("display.timeout: this board has no display panel", parseLine("set display.timeout 300").error);
  EXPECT_STREQ("display.timeout: this board has no display panel", parseLine("get display.timeout").error);
  EXPECT_STREQ("display.timeout: this board has no display panel", parseLine("set display.timeout 0").error)
      << "no value at all is taken, not even the fallback's";

  // And no other key moved with it: every row that needs nothing is on every board.
  for (int i = 0; i < kKeyCount; i++) {
    if (kKeys[i].needs == mm::KeyNeeds::Nothing) {
      EXPECT_TRUE(mm::keyOnThisBoard(kKeys[i])) << kKeys[i].name;
    } else {
      EXPECT_STREQ("display.timeout", kKeys[i].name) << "the only row that names hardware today";
    }
  }
  EXPECT_TRUE(parseLine("get radio.tx").ok);
  EXPECT_TRUE(parseLine("set log.level debug").ok);

  mm::observer::useBoardProfile(nullptr);
  EXPECT_TRUE(mm::keyOnThisBoard(key)) << "the host builds with a profile that has a panel";
}

// `agc.reset.interval`: how often MeshCore's dispatcher puts the radio's receiver back
// (task p1.18-66, src/mesh/Receiver.h). Whole seconds, 0 never, 4 while the key is unset - and
// the fallback in the table is the number src/mesh/Receiver.h names, so the two cannot drift.
TEST(Set, TheReceiversTimerIsWholeSecondsFromZeroToAnHour) {
  const mm::KeyDef& key = *mm::findKey("agc.reset.interval");
  EXPECT_STREQ("4", key.fallback) << "four seconds, as the standard profile gives the repeaters";
  EXPECT_EQ(std::to_string(mm::kAgcResetDefaultSeconds), std::string(key.fallback))
      << "the table's fallback and src/mesh/Receiver.h's default are one number";
  EXPECT_EQ(static_cast<int>(key.min), mm::kAgcResetMinSeconds);
  EXPECT_EQ(static_cast<int>(key.max), mm::kAgcResetMaxSeconds);
  EXPECT_EQ("agc.reset.interval unset (4)", describe(key, nullptr));
  EXPECT_EQ("agc.reset.interval 0", describe(key, "0"));

  for (const char* good : {"0", "1", "4", "3600"}) {
    const std::string line = std::string("set agc.reset.interval ") + good;
    const ParseResult r = parseLine(line.c_str());
    EXPECT_TRUE(r.ok) << line << ": " << r.error;
    EXPECT_STREQ("agc.reset.interval", r.command.key->name) << line;
  }
  for (const char* bad : {"-1", "3601", "2.5", "4s", "", "four"}) {
    const std::string line = std::string("set agc.reset.interval ") + bad;
    EXPECT_FALSE(parseLine(line.c_str()).ok) << line << " was accepted";
  }
  EXPECT_STREQ("agc.reset.interval: out of range, 0..3600", parseLine("set agc.reset.interval -1").error);
  EXPECT_STREQ("agc.reset.interval: out of range, 0..3600", parseLine("set agc.reset.interval 3601").error);
  EXPECT_STREQ("agc.reset.interval: not a whole number", parseLine("set agc.reset.interval 2.5").error);
}

// `set flood.scope` takes a region name the firmware's own region names allow, `*`, or nothing
// (task p1.8-32; src/mesh/TransportScope.h holds the rule against RegionMap::is_name_char at the
// pin). A leading `#` is accepted and dropped, because that is how MeshCore writes one.
TEST(Set, AFloodScopeIsARegionNameOrNothingAtAll) {
  EXPECT_TRUE(parseLine("set flood.scope dk").ok);
  EXPECT_TRUE(parseLine("set flood.scope dk-aarhus").ok);
  EXPECT_TRUE(parseLine("set flood.scope *").ok);

  const ParseResult hashed = parseLine("set flood.scope #dk");
  ASSERT_TRUE(hashed.ok);
  EXPECT_STREQ("dk", hashed.command.value) << "the # is the key's arithmetic, not the setting's";

  for (const char* bad : {"set flood.scope dk aarhus", "set flood.scope dk.aarhus", "set flood.scope dk+1",
                          "set flood.scope $private", "set flood.scope ##dk"}) {
    const ParseResult r = parseLine(bad);
    EXPECT_FALSE(r.ok) << bad;
    if (!r.ok) {
      EXPECT_EQ(std::string(r.error).rfind("flood.scope: ", 0), 0u) << r.error;
    }
  }
  EXPECT_FALSE(parseLine("set flood.scope aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa").ok) << "thirty-one characters";
  EXPECT_TRUE(parseLine("set flood.scope aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa").ok) << "thirty";

  EXPECT_TRUE(parseLine("set flood.unscoped retry").ok);
  EXPECT_TRUE(parseLine("set flood.unscoped never").ok);
  EXPECT_STREQ("flood.unscoped: retry | never", parseLine("set flood.unscoped off").error);

  EXPECT_EQ(describe(*mm::findKey("flood.scope"), nullptr), "flood.scope unset (dk)");
  EXPECT_EQ(describe(*mm::findKey("flood.unscoped"), nullptr), "flood.unscoped unset (retry)");
  EXPECT_EQ(describe(*mm::findKey("flood.scope"), "*"), "flood.scope *");
}

// The neighbour report's two keys and its command (task p1.8-33): the observer firmware's names,
// its range for the interval, and `discover.scopes` as typed there - with no argument.
TEST(Neighbours, TheTwoKeysTakeTheObserverFirmwaresValuesAndTheCommandTakesNoArgument) {
  EXPECT_TRUE(parseLine("set mqtt.neighbors on").ok);
  EXPECT_TRUE(parseLine("set mqtt.neighbors off").ok);
  EXPECT_FALSE(parseLine("set mqtt.neighbors yes").ok);
  EXPECT_STREQ("mqtt.neighbors: on | off", parseLine("set mqtt.neighbors yes").error);
  EXPECT_EQ("mqtt.neighbors unset (on)", describe(*mm::findKey("mqtt.neighbors"), nullptr)) << "on by default here";
  EXPECT_EQ("mqtt.neighbors.interval unset (24)", describe(*mm::findKey("mqtt.neighbors.interval"), nullptr));
  EXPECT_TRUE(parseLine("set mqtt.neighbors.interval 12").ok);
  EXPECT_TRUE(parseLine("set mqtt.neighbors.interval 336").ok);
  EXPECT_FALSE(parseLine("set mqtt.neighbors.interval 11").ok);
  EXPECT_FALSE(parseLine("set mqtt.neighbors.interval 337").ok);
  EXPECT_STREQ("mqtt.neighbors.interval: out of range, 12..336", parseLine("set mqtt.neighbors.interval 6").error);
  EXPECT_FALSE(parseLine("set mqtt.neighbors.interval daily").ok);

  const ParseResult r = parseLine("discover.scopes");
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(Verb::DiscoverScopes, r.command.verb);
  EXPECT_EQ(Verb::DiscoverScopes, parseLine("  discover.scopes \r\n").command.verb);
  const ParseResult x = parseLine("discover.scopes now");
  EXPECT_FALSE(x.ok);
  EXPECT_STREQ("discover.scopes takes no argument", x.error);
  EXPECT_FALSE(parseLine("discover.neighbors").ok) << "the observer firmware's other command is not here: the sweep does its discovery";
}

// ---- the node's own position (task p1.24-76) --------------------------------------------------

namespace {

// What is stored of a typed value: the parser's own path, validateValue then normalizeValue.
std::string stored(const char* line) {
  const ParseResult r = parseLine(line);
  EXPECT_TRUE(r.ok) << line << ": " << r.error;
  return r.ok ? r.command.value : std::string();
}

}  // namespace

TEST(Position, GetLatPrintsTheSixDecimalsThatWereTyped) {
  // The whole point of keeping whole microdegrees. 56.162939 is eight significant digits, which
  // a 32-bit float cannot hold: the nearest float to it is 56.1629372 and `%.6f` of that is
  // 56.162937, a position two metres north of the one that was typed. Through microdegrees it
  // comes back as it went in.
  EXPECT_EQ("56.162939", stored("set lat 56.162939"));
  EXPECT_EQ("lat 56.162939", describe(*mm::findKey("lat"), "56.162939"));
  EXPECT_EQ("10.203921", stored("set lon 10.203921"));
  EXPECT_EQ("lon 10.203921", describe(*mm::findKey("lon"), "10.203921"));
  EXPECT_EQ(56162939, mm::microDegrees("56.162939"));
  EXPECT_EQ(10203921, mm::microDegrees("10.203921"));
  // What the same value would come back as through a 32-bit float, which is what
  // ValueKind::Float would have made of it: the reason this kind exists at all.
  char viaFloat[32];
  std::snprintf(viaFloat, sizeof viaFloat, "%.6f", static_cast<double>(static_cast<float>(56.162939)));
  EXPECT_STRNE("56.162939", viaFloat) << "a float is not enough for a microdegree";
  EXPECT_STREQ("56.162937", viaFloat);
}

TEST(Position, AValueIsKeptAsWholeMicrodegreesWithItsSixDecimals) {
  EXPECT_EQ("56.000000", stored("set lat 56"));
  EXPECT_EQ("-33.868820", stored("set lat -33.86882"));
  EXPECT_EQ("0.000000", stored("set lon 0"));
  EXPECT_EQ("0.000000", stored("set lon -0.0000004")) << "a tenth of a microdegree rounds to none";
  EXPECT_EQ("10.203922", stored("set lon 10.2039215")) << "a seventh decimal rounds into the sixth";
  EXPECT_EQ("-10.203922", stored("set lon -10.2039215"));
  EXPECT_EQ("90.000000", stored("set lat 90"));
  EXPECT_EQ("-180.000000", stored("set lon -180"));
  EXPECT_EQ(0, mm::microDegrees("")) << "unset is no position, which a caller asks separately";
  EXPECT_EQ(0, mm::microDegrees("north"));
}

TEST(Position, BothKeysAreUnsetByDefaultAndTheirRangesAreTheDegreesOfOne) {
  EXPECT_EQ("lat unset", describe(*mm::findKey("lat"), nullptr)) << "no fallback: an unset position is no position";
  EXPECT_EQ("lon unset", describe(*mm::findKey("lon"), nullptr));
  EXPECT_EQ("lat unset", describe(*mm::findKey("lat"), ""));

  EXPECT_FALSE(parseLine("set lat 91").ok);
  EXPECT_STREQ("lat: out of range, -90..90 degrees", parseLine("set lat 91").error);
  EXPECT_FALSE(parseLine("set lat -90.000001").ok);
  EXPECT_FALSE(parseLine("set lon 181").ok);
  EXPECT_STREQ("lon: out of range, -180..180 degrees", parseLine("set lon 181").error);
  EXPECT_FALSE(parseLine("set lon -180.5").ok);
  EXPECT_TRUE(parseLine("set lat 90").ok);
  EXPECT_TRUE(parseLine("set lat -90").ok);
  EXPECT_TRUE(parseLine("set lon 180").ok);
  EXPECT_TRUE(parseLine("set lon -180").ok);
  // A longitude is not a latitude: 100 is a place on one and nowhere on the other.
  EXPECT_FALSE(parseLine("set lat 100").ok);
  EXPECT_TRUE(parseLine("set lon 100").ok);

  EXPECT_FALSE(parseLine("set lat 56,162939").ok) << "a decimal point, not a comma";
  EXPECT_STREQ("lat: not a number of degrees", parseLine("set lat 56,162939").error);
  EXPECT_FALSE(parseLine("set lat 56.16 N").ok) << "the value is the rest of the line";
  EXPECT_FALSE(parseLine("set lat").ok);
  EXPECT_STREQ("set lat needs a value: set lat <value>", parseLine("set lat").error);
  EXPECT_FALSE(mm::isSecret(*mm::findKey("lat"))) << "a position is published: it is no secret";
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
