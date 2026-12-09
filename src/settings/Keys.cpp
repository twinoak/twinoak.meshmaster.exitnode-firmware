#include "Keys.h"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "mesh/Receiver.h"
#include "mesh/TransportScope.h"
#include "observer/Board.h"
#include "observer/Presets.h"

namespace mm {

// The transmit power a board starts at, which is the one setting whose fallback is the board's
// and not the channel's. A Heltec V3 drives its antenna from the SX1262 alone, so its 22 dBm is
// 22 dBm at the socket; a Heltec V4 has an external PA that is on for every transmission
// (MeshCore's variants/heltec_v4/LoRaFEMControl.cpp, setTxModeEnable), and upstream's own note
// beside `LORA_TX_POWER=10` in variants/heltec_v4/platformio.ini reads "if it is configured as
// 10 here, the final output will be 22 dbm". So the V4 environment defines this as 10 and a
// board out of the box is legal on both. The *range* is the same on both - MeshCore's own
// -9..MAX_LORA_TX_POWER, and MAX_LORA_TX_POWER is 22 for each - so only the fallback moves.
//
// The ThinkNode M7 (task p1.28-81) therefore defines nothing: upstream's `[ThinkNode_M7]` says
// `LORA_TX_POWER=22`, which is the 22 below, and its LR1110 drives the antenna with no PA of its
// own. The range is right for that chip as well: RadioLib's LR1110::checkOutputPower takes
// -9..22 for the high-power PA and -17..14 for the low-power one, and it picks the high one
// above 14 dBm (RadioLib 7.8.0, src/modules/LR11x0/LR1110.cpp:110-145), so every value -9..22
// this console takes is a value that chip accepts.
#ifndef MESHMASTER_TX_DBM_DEFAULT
#define MESHMASTER_TX_DBM_DEFAULT "22"
#endif

// The Danish MeshCore channel is the fallback for the radio: 869.618 MHz, 62.5 kHz, SF 8, CR 8,
// which is what the field repeaters run and what the heartbeat fixture carries
// (tests/fixtures/contracts/AgentHeartbeat.json). The bench sets them like it sets a repeater's.
// The ranges are MeshCore's own (examples/companion_radio/MyMesh.cpp, begin(): 150..2500 MHz,
// 7.8..500 kHz, SF 5..12, CR 5..8, -9..MAX_LORA_TX_POWER dBm, which is 22 on the Heltec V3).
const KeyDef kKeys[kKeyCount] = {
    {"wifi.ssid", "wifi_ssid", ValueKind::Text, nullptr, 0, 0, 1, 32, "the network to join", KeyClass::Console, KeyNeeds::Nothing},
    {"wifi.pass", "wifi_pass", ValueKind::Secret, nullptr, 0, 0, 8, 63, "its WPA passphrase, 8..63 characters; never printed", KeyClass::Console, KeyNeeds::Nothing},
    {"meshmaster.url", "mm_url", ValueKind::Url, "https://meshmaster.dk", 0, 0, 9, kMaxValueLen, "the server; https:// required; unset means https://meshmaster.dk", KeyClass::Console, KeyNeeds::Nothing},
    {"meshmaster.token", "mm_token", ValueKind::Token, nullptr, 0, 0, 12, kMaxValueLen, "the agent token from /exit-nodes/new; never printed", KeyClass::Console, KeyNeeds::Nothing},
    {"radio.freq", "radio_freq", ValueKind::Float, "869.618", 150.0f, 2500.0f, 0, 0, "MHz", KeyClass::Server, KeyNeeds::Nothing},
    {"radio.bw", "radio_bw", ValueKind::Float, "62.5", 7.8f, 500.0f, 0, 0, "kHz", KeyClass::Server, KeyNeeds::Nothing},
    {"radio.sf", "radio_sf", ValueKind::Int, "8", 5, 12, 0, 0, "spreading factor, 5..12", KeyClass::Server, KeyNeeds::Nothing},
    {"radio.cr", "radio_cr", ValueKind::Int, "8", 5, 8, 0, 0, "coding rate, 5..8", KeyClass::Server, KeyNeeds::Nothing},
    {"radio.tx", "radio_tx", ValueKind::Int, MESHMASTER_TX_DBM_DEFAULT, -9, 22, 0, 0, "transmit power in dBm, -9..22", KeyClass::Server, KeyNeeds::Nothing},
    // How often MeshCore's dispatcher puts the radio's receiver back (task p1.18-66,
    // src/mesh/Receiver.h). The name is the repeaters' own for the same setting, the four seconds
    // are what the standard profile gives them, and the fallback below is the number
    // kAgcResetDefaultSeconds names - test/test_console_parser holds the two together.
    {"agc.reset.interval", "agc_reset_int", ValueKind::Int, "4", kAgcResetMinSeconds, kAgcResetMaxSeconds, 0, 0,
     "seconds between resets of the radio's receiver, 0..3600; 0 never resets it", KeyClass::Server, KeyNeeds::Nothing},
    {"log.level", "log_level", ValueKind::Level, "info", 0, 0, 0, 0, "error | warn | info | debug", KeyClass::Server, KeyNeeds::Nothing},
    {"log.frames", "log_frames", ValueKind::OnOff, "off", 0, 0, 0, 0, "on | off: one line per received frame, header only, never the payload", KeyClass::Server, KeyNeeds::Nothing},
    // The one row that names a piece of hardware (task p1.28-81): a board with no panel has no
    // such key, in `get`, in `help`, in the report and in `set` alike. `keyOnThisBoard` below is
    // the whole of that rule and src/observer/Board.h is what answers it.
    {"display.timeout", "disp_timeout", ValueKind::Int, "0", 0, 86400, 0, 0, "seconds the OLED stays lit after a button press, 0..86400; 0 never turns it off, 300 is what this firmware did before", KeyClass::Server, KeyNeeds::Panel},
    // The flood scope (task p1.8-32; meshmaster.dk's D-47). The default is the Danish standard's
    // region, which every repeater that follows it holds with flood allowed; `*` is what an
    // installation outside that standard sets. A leading `#` is accepted and dropped
    // (normalizeValue), because that is how MeshCore writes a hashtag region's name.
    {"flood.scope", "flood_scope", ValueKind::Region, "dk", 0, 0, 1, kRegionNameCap, "the region every flood carries: a region name (dk, dk-aarhus) or * for no scope at all", KeyClass::Server, KeyNeeds::Nothing},
    {"flood.unscoped", "flood_unscop", ValueKind::Retry, "retry", 0, 0, 0, 0, "retry | never: whether the second flood of a transaction drops the scope, while unscoped floods are still forwarded", KeyClass::Server, KeyNeeds::Nothing},
    // The node's own position (task p1.24-76). The names are the observer firmware's and
    // MeshCore's own CLI's; the ranges are the degrees of a latitude and a longitude. Kept as
    // whole microdegrees, which is what an advert carries (src/observer/Advert.h), and printed
    // back with its six decimals. Unset by default, and an exit node with either one unset
    // publishes no advert at all.
    {"lat", "lat", ValueKind::Degrees, nullptr, -90.0f, 90.0f, 0, 0,
     "the node's latitude in degrees, -90..90, to six decimals; with lon it is published in the node's advert to its brokers", KeyClass::Server, KeyNeeds::Nothing},
    {"lon", "lon", ValueKind::Degrees, nullptr, -180.0f, 180.0f, 0, 0,
     "the node's longitude in degrees, -180..180, to six decimals; with lat it is published in the node's advert to its brokers", KeyClass::Server, KeyNeeds::Nothing},
    // The observer (task p1.7-26, src/observer/): the names are the observer firmware's, the sizes
    // its MQTTPrefs buffers' (MQTTPrefsStorage.h:68-95 at d664d89d: origin 32, iata 8, owner 65,
    // email 64, host 64, username 32, password 64, topic 96, audience 64), less one for the NUL.
    // mqtt.origin falls back to "MeshMaster-" and the key's first four characters, which the
    // table cannot say because it depends on the identity (src/observer/Observer.cpp).
    {"mqtt.origin", "mqtt_origin", ValueKind::Text, nullptr, 0, 0, 1, 31, "the observer's name in what it publishes; unset is MeshMaster-<first four of the key>", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt.iata", "mqtt_iata", ValueKind::Iata, nullptr, 0, 0, 3, 3, "three letters, the region the brokers file this node under: AAL, AAR, BLL, ODE, CPH or RNN in Denmark", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt.owner", "mqtt_owner", ValueKind::Hex64, nullptr, 0, 0, 64, 64, "the owner's public key, 64 hex digits, named in the sign-in token", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt.email", "mqtt_email", ValueKind::Email, nullptr, 0, 0, 3, 63, "the owner's email, named in the sign-in token", KeyClass::Server, KeyNeeds::Nothing},
    // The neighbour report (task p1.8-33, src/observer/Neighbours.h), under the observer firmware's
    // two names (MQTT_IMPLEMENTATION.md, "CLI Commands": mqtt.neighbors off by default there,
    // mqtt.neighbors.interval 12..336 hours, default 24). On by default here: an exit node's
    // observer is already opt-in slot by slot, and the report is why one is on.
    {"mqtt.neighbors", "mqtt_nbrs", ValueKind::OnOff, "on", 0, 0, 0, 0, "on | off: the repeaters heard at zero hops and their scopes, published every mqtt.neighbors.interval hours", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt.neighbors.interval", "mqtt_nbrs_h", ValueKind::Int, "24", 12, 336, 0, 0, "hours between neighbour reports, 12..336", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt1.preset", "mqtt1_preset", ValueKind::Preset, "none", 0, 0, 4, 10, "none | meshview | meshmapper | custom (get mqtt.presets)", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt1.server", "mqtt1_server", ValueKind::BrokerUrl, nullptr, 0, 0, 9, 63, "custom: wss://host:port/path or mqtts://host:port", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt1.audience", "mqtt1_audience", ValueKind::Host, nullptr, 0, 0, 1, 63, "custom: the broker's name in the token; set means token sign-in", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt1.topic", "mqtt1_topic", ValueKind::Topic, nullptr, 0, 0, 1, 95, "custom: a template with {iata} {device} {type}; unset is meshcore/{iata}/{device}/{type}", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt1.username", "mqtt1_user", ValueKind::Text, nullptr, 0, 0, 1, 31, "custom: for a broker that wants a username instead of a token", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt1.password", "mqtt1_pass", ValueKind::Secret, nullptr, 0, 0, 1, 63, "custom: its password; never printed", KeyClass::Secret, KeyNeeds::Nothing},
    {"mqtt2.preset", "mqtt2_preset", ValueKind::Preset, "none", 0, 0, 4, 10, "the second slot, as mqtt1.preset", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt2.server", "mqtt2_server", ValueKind::BrokerUrl, nullptr, 0, 0, 9, 63, "as mqtt1.server", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt2.audience", "mqtt2_audience", ValueKind::Host, nullptr, 0, 0, 1, 63, "as mqtt1.audience", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt2.topic", "mqtt2_topic", ValueKind::Topic, nullptr, 0, 0, 1, 95, "as mqtt1.topic", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt2.username", "mqtt2_user", ValueKind::Text, nullptr, 0, 0, 1, 31, "as mqtt1.username", KeyClass::Server, KeyNeeds::Nothing},
    {"mqtt2.password", "mqtt2_pass", ValueKind::Secret, nullptr, 0, 0, 1, 63, "as mqtt1.password; never printed", KeyClass::Secret, KeyNeeds::Nothing},
};

const KeyDef* findKey(const char* name) {
  if (name == nullptr) return nullptr;
  // The observer firmware's name for the passphrase (CommonCLI_Observer.cpp:444-448 at d664d89d):
  // the same key, so it is redacted on echo and in `get` exactly as wifi.pass is.
  if (std::strcmp(name, "wifi.pwd") == 0) name = "wifi.pass";
  for (const KeyDef& k : kKeys) {
    if (std::strcmp(k.name, name) == 0) return &k;
  }
  return nullptr;
}

const char* explainKey(const char* name) {
  if (name == nullptr) return nullptr;
  // The Danish observer guide's two lines this firmware has nothing to store for: its clock is
  // UTC from the server or SNTP and what it publishes is stamped in UTC, as the observer
  // firmware's is whatever its timezone says (MQTT_IMPLEMENTATION.md, "Timezone": "Published
  // timestamps are always UTC"); and an exit node publishes what it receives and forwards
  // nothing, so there is no source to choose (its bridge.source is rx|tx for other bridges).
  if (std::strcmp(name, "timezone") == 0) {
    return "timezone: nothing to set; this firmware keeps UTC from the server or SNTP, and what it publishes is stamped in UTC";
  }
  if (std::strcmp(name, "bridge.source") == 0) {
    return "bridge.source: nothing to set; an exit node publishes what it receives (rx) and forwards nothing";
  }
  return nullptr;
}

bool isSecret(const KeyDef& key) { return key.kind == ValueKind::Secret || key.kind == ValueKind::Token; }

// ---- a key this board does not have (task p1.28-81) -------------------------------------------

bool keyOnThisBoard(const KeyDef& key) {
  switch (key.needs) {
    case KeyNeeds::Panel:
      return observer::boardProfile().panel;
    case KeyNeeds::Nothing:
      break;
  }
  return true;
}

const char* keyAbsentReason(const KeyDef& key) {
  if (keyOnThisBoard(key)) return nullptr;
  // One phrase, said the same way wherever the key is asked for: the console's refusal of a
  // `set` or a `get`, and the refusal of an ask from meshmaster.dk that names it.
  return "this board has no display panel";
}

// ---- what the server is told, and what it may set (task p1.25-78) ----------------------------

bool isReported(const KeyDef& key) { return key.cls == KeyClass::Server || key.cls == KeyClass::Secret; }

const char* contractKind(const KeyDef& key) {
  // meshmaster.dk's docs/dev/exit-node-settings.md, "The kinds": a short closed list a form can be
  // made from, and a board's finer kinds come across as `text` with a length and a help line.
  // The words are the two ends' vocabulary and are written here once, on this side of the seam -
  // the library has no copy of them on purpose (task p1.25-77).
  switch (key.kind) {
    case ValueKind::Secret:
    case ValueKind::Token:
      return "secret";
    case ValueKind::Float:
    case ValueKind::Degrees:
      return "decimal";
    case ValueKind::Int:
      return "integer";
    case ValueKind::OnOff:
      return "onOff";
    case ValueKind::Level:
    case ValueKind::Preset:
    case ValueKind::Retry:
      return "choice";
    case ValueKind::Text:
    case ValueKind::Url:
    case ValueKind::Iata:
    case ValueKind::Hex64:
    case ValueKind::Email:
    case ValueKind::Host:
    case ValueKind::BrokerUrl:
    case ValueKind::Topic:
    case ValueKind::Region:
      return "text";
  }
  return "text";
}

const char* const* keyChoices(const KeyDef& key, int& count) {
  // The words each of the three closed lists takes, in the order the console's own help prints
  // them, and each one is what `validateValue` accepts and nothing more.
  static const char* const kLevels[] = {"error", "warn", "info", "debug"};
  static const char* const kRetries[] = {"retry", "never"};
  // The presets are the observer's table plus the two names that are not rows (observer/Presets.h),
  // built once so that a slot's choices move with that table rather than with a copy of it.
  static const char* kPresetWords[observer::kPresetCount + 2] = {nullptr};
  count = 0;
  switch (key.kind) {
    case ValueKind::Level:
      count = static_cast<int>(sizeof kLevels / sizeof kLevels[0]);
      return kLevels;
    case ValueKind::Retry:
      count = static_cast<int>(sizeof kRetries / sizeof kRetries[0]);
      return kRetries;
    case ValueKind::Preset:
      if (kPresetWords[0] == nullptr) {
        kPresetWords[0] = observer::kPresetNone;
        for (int i = 0; i < observer::kPresetCount; i++) kPresetWords[1 + i] = observer::kPresets[i].name;
        kPresetWords[observer::kPresetCount + 1] = observer::kPresetCustom;
      }
      count = observer::kPresetCount + 2;
      return kPresetWords;
    default:
      return nullptr;
  }
}

bool keyHasLengths(const KeyDef& key) {
  const char* kind = contractKind(key);
  return std::strcmp(kind, "text") == 0 || std::strcmp(kind, "secret") == 0;
}

bool keyHasRange(const KeyDef& key) {
  const char* kind = contractKind(key);
  return std::strcmp(kind, "integer") == 0 || std::strcmp(kind, "decimal") == 0;
}

double reportedNumber(float v) {
  char buf[32];
  // The shortest decimal that reads back as the same float: a float's round trip needs nine
  // significant digits at most, and 7.8f is "7.8" at two rather than 7.80000019073486 at fifteen.
  for (int digits = 1; digits <= 9; digits++) {
    std::snprintf(buf, sizeof buf, "%.*g", digits, static_cast<double>(v));
    if (std::strtof(buf, nullptr) == v) break;
  }
  return std::strtod(buf, nullptr);
}

const char* reportedValue(const KeyDef& key, const char* stored) {
  // A secret is write-only at every revision (the contract's §6), and an unset key has no value
  // at all - the board runs on its fallback, which the report carries instead.
  if (isSecret(key)) return nullptr;
  if (stored == nullptr || stored[0] == '\0') return nullptr;
  return stored;
}

// A key the report carries: reported by its class, and on this board at all (task p1.28-81).
// The server may set only a key the board reported, so a board with no panel leaving
// `display.timeout` out here is the whole of why it is never asked for one.
namespace {
bool inTheReport(const KeyDef& key) { return isReported(key) && keyOnThisBoard(key); }
}  // namespace

int reportedKeyCount() {
  int n = 0;
  for (const KeyDef& k : kKeys) {
    if (inTheReport(k)) n++;
  }
  return n;
}

const KeyDef* reportedKeyAt(int i) {
  if (i < 0) return nullptr;
  int n = 0;
  for (const KeyDef& k : kKeys) {
    if (!inTheReport(k)) continue;
    if (n == i) return &k;
    n++;
  }
  return nullptr;
}

namespace {

void say(char* err, size_t cap, const char* text) {
  if (err == nullptr || cap == 0) return;
  std::snprintf(err, cap, "%s", text);
}

bool allPrintableAscii(const char* s) {
  for (; *s; s++) {
    const unsigned char c = static_cast<unsigned char>(*s);
    if (c < 0x20 || c > 0x7e) return false;
  }
  return true;
}

// A decimal number at double precision: what a Degrees value is read with, because a float
// cannot hold 56.162939 to the microdegree (56.162939f is 56.1629372 back).
bool parseDouble(const char* s, double& out) {
  if (s == nullptr || *s == '\0') return false;
  char* end = nullptr;
  errno = 0;
  const double v = std::strtod(s, &end);
  if (errno != 0 || end == s || *end != '\0' || std::isnan(v) || std::isinf(v)) return false;
  out = v;
  return true;
}

bool parseFloat(const char* s, float& out) {
  if (*s == '\0') return false;
  char* end = nullptr;
  errno = 0;
  const double v = std::strtod(s, &end);
  if (errno != 0 || end == s || *end != '\0' || std::isnan(v) || std::isinf(v)) return false;
  out = static_cast<float>(v);
  return true;
}

bool parseInt(const char* s, long& out) {
  if (*s == '\0') return false;
  char* end = nullptr;
  errno = 0;
  const long v = std::strtol(s, &end, 10);
  if (errno != 0 || end == s || *end != '\0') return false;
  out = v;
  return true;
}

bool isUrlChar(char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == ':' || c == '/' || c == '_';
}

bool isBase64UrlChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_'; }

bool isHostChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-'; }

bool isHexChar(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

bool isLetter(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }

}  // namespace

bool validateValue(const KeyDef& key, const char* value, char* err, size_t errCap) {
  if (value == nullptr) value = "";
  const size_t len = std::strlen(value);
  char msg[160];

  // Before the value is looked at: a key this board does not have takes no value at all
  // (task p1.28-81). One sentence, and the same one the console says to a `get` and the ask from
  // meshmaster.dk gets back.
  if (const char* absent = keyAbsentReason(key)) {
    std::snprintf(msg, sizeof msg, "%s: %s", key.name, absent);
    say(err, errCap, msg);
    return false;
  }

  if (len > kMaxValueLen) {
    std::snprintf(msg, sizeof msg, "%s: longer than %u characters", key.name, static_cast<unsigned>(kMaxValueLen));
    say(err, errCap, msg);
    return false;
  }

  switch (key.kind) {
    case ValueKind::Text:
    case ValueKind::Secret:
      if (len < key.minLen || len > key.maxLen) {
        std::snprintf(msg, sizeof msg, "%s: %u..%u characters", key.name, key.minLen, key.maxLen);
        say(err, errCap, msg);
        return false;
      }
      if (!allPrintableAscii(value)) {
        std::snprintf(msg, sizeof msg, "%s: printable ASCII only", key.name);
        say(err, errCap, msg);
        return false;
      }
      return true;

    case ValueKind::Url: {
      static const char kScheme[] = "https://";
      const size_t schemeLen = sizeof kScheme - 1;
      if (std::strncmp(value, kScheme, schemeLen) != 0) {
        std::snprintf(msg, sizeof msg, "%s: the scheme must be https://", key.name);
        say(err, errCap, msg);
        return false;
      }
      if (len < key.minLen || len > key.maxLen || value[schemeLen] == '\0' || value[schemeLen] == '/') {
        std::snprintf(msg, sizeof msg, "%s: https://host[:port][/path], at most %u characters", key.name, key.maxLen);
        say(err, errCap, msg);
        return false;
      }
      for (const char* p = value; *p; p++) {
        if (!isUrlChar(*p)) {
          std::snprintf(msg, sizeof msg, "%s: '%c' is not allowed in a URL here", key.name, *p);
          say(err, errCap, msg);
          return false;
        }
      }
      return true;
    }

    case ValueKind::Token: {
      static const char kPrefix[] = "mma_";
      const size_t prefixLen = sizeof kPrefix - 1;
      if (std::strncmp(value, kPrefix, prefixLen) != 0) {
        std::snprintf(msg, sizeof msg, "%s: a meshmaster.dk agent token starts with mma_", key.name);
        say(err, errCap, msg);
        return false;
      }
      if (len < key.minLen || len > key.maxLen) {
        std::snprintf(msg, sizeof msg, "%s: %u..%u characters", key.name, key.minLen, key.maxLen);
        say(err, errCap, msg);
        return false;
      }
      for (const char* p = value + prefixLen; *p; p++) {
        if (!isBase64UrlChar(*p)) {
          std::snprintf(msg, sizeof msg, "%s: letters, digits, - and _ after mma_", key.name);
          say(err, errCap, msg);
          return false;
        }
      }
      return true;
    }

    case ValueKind::Float: {
      float v = 0;
      if (!parseFloat(value, v)) {
        std::snprintf(msg, sizeof msg, "%s: not a number", key.name);
        say(err, errCap, msg);
        return false;
      }
      if (v < key.min || v > key.max) {
        std::snprintf(msg, sizeof msg, "%s: out of range, %g..%g", key.name, static_cast<double>(key.min),
                      static_cast<double>(key.max));
        say(err, errCap, msg);
        return false;
      }
      return true;
    }

    case ValueKind::Int: {
      long v = 0;
      if (!parseInt(value, v)) {
        std::snprintf(msg, sizeof msg, "%s: not a whole number", key.name);
        say(err, errCap, msg);
        return false;
      }
      if (v < static_cast<long>(key.min) || v > static_cast<long>(key.max)) {
        std::snprintf(msg, sizeof msg, "%s: out of range, %ld..%ld", key.name, static_cast<long>(key.min),
                      static_cast<long>(key.max));
        say(err, errCap, msg);
        return false;
      }
      return true;
    }

    case ValueKind::Level:
      if (std::strcmp(value, "error") == 0 || std::strcmp(value, "warn") == 0 || std::strcmp(value, "info") == 0 ||
          std::strcmp(value, "debug") == 0) {
        return true;
      }
      std::snprintf(msg, sizeof msg, "%s: error | warn | info | debug", key.name);
      say(err, errCap, msg);
      return false;

    case ValueKind::OnOff:
      if (std::strcmp(value, "on") == 0 || std::strcmp(value, "off") == 0) return true;
      std::snprintf(msg, sizeof msg, "%s: on | off", key.name);
      say(err, errCap, msg);
      return false;

    case ValueKind::Iata:
      // The observer firmware takes three letters or digits (MQTTObserverValidation.h:15-24 at
      // d664d89d); the task asks for letters, which every code in its help is. Any case typed,
      // uppercase stored (normalizeValue).
      if (len == 3 && isLetter(value[0]) && isLetter(value[1]) && isLetter(value[2])) return true;
      std::snprintf(msg, sizeof msg, "%s: three letters, e.g. AAR", key.name);
      say(err, errCap, msg);
      return false;

    case ValueKind::Hex64: {
      // MQTTObserverValidation.h:27-36: exactly 64 hex characters, any case.
      bool hex = len == 64;
      for (const char* p = value; hex && *p; p++) hex = isHexChar(*p);
      if (hex) return true;
      std::snprintf(msg, sizeof msg, "%s: a public key is 64 hex digits", key.name);
      say(err, errCap, msg);
      return false;
    }

    case ValueKind::Email: {
      const char* at = std::strchr(value, '@');
      if (len >= key.minLen && len <= key.maxLen && allPrintableAscii(value) && std::strchr(value, ' ') == nullptr &&
          at != nullptr && at != value && at[1] != '\0' && std::strchr(at + 1, '@') == nullptr) {
        return true;
      }
      std::snprintf(msg, sizeof msg, "%s: name@host, at most %u characters", key.name, key.maxLen);
      say(err, errCap, msg);
      return false;
    }

    case ValueKind::Host: {
      // The observer firmware's own shape for a host name (MQTTObserverValidation.h:40-53).
      bool ok = len >= key.minLen && len <= key.maxLen && value[0] != '.' && value[len - 1] != '.';
      for (const char* p = value; ok && *p; p++) ok = isHostChar(*p);
      if (ok) return true;
      std::snprintf(msg, sizeof msg, "%s: a host name, letters, digits, . and -, at most %u characters", key.name, key.maxLen);
      say(err, errCap, msg);
      return false;
    }

    case ValueKind::BrokerUrl: {
      // The two TLS schemes the observer firmware speaks (MQTT_IMPLEMENTATION.md, "Broker
      // Presets": wss:// is WebSocket over TLS, mqtts:// is MQTT over TLS). Its ws:// and mqtt://
      // are not taken: TLS is verified on every connection this firmware makes (README.md).
      static const char kWss[] = "wss://";
      static const char kMqtts[] = "mqtts://";
      size_t schemeLen = 0;
      if (std::strncmp(value, kWss, sizeof kWss - 1) == 0) schemeLen = sizeof kWss - 1;
      if (std::strncmp(value, kMqtts, sizeof kMqtts - 1) == 0) schemeLen = sizeof kMqtts - 1;
      if (schemeLen == 0) {
        std::snprintf(msg, sizeof msg, "%s: the scheme must be wss:// or mqtts:// (TLS is verified; ws:// and mqtt:// are not taken)",
                      key.name);
        say(err, errCap, msg);
        return false;
      }
      if (len > key.maxLen || value[schemeLen] == '\0' || value[schemeLen] == '/' || value[schemeLen] == ':') {
        std::snprintf(msg, sizeof msg, "%s: wss://host[:port][/path] or mqtts://host[:port], at most %u characters", key.name,
                      key.maxLen);
        say(err, errCap, msg);
        return false;
      }
      for (const char* p = value; *p; p++) {
        if (!isUrlChar(*p)) {
          std::snprintf(msg, sizeof msg, "%s: '%c' is not allowed in a URL here", key.name, *p);
          say(err, errCap, msg);
          return false;
        }
      }
      return true;
    }

    case ValueKind::Topic: {
      // An MQTT topic a publisher may use: no wildcard (+, #), no space, printable ASCII, and the
      // observer firmware's 95 characters. The placeholders are src/observer/Topics.h's.
      bool ok = len >= key.minLen && len <= key.maxLen && allPrintableAscii(value);
      for (const char* p = value; ok && *p; p++) ok = *p != ' ' && *p != '+' && *p != '#';
      if (ok) return true;
      std::snprintf(msg, sizeof msg, "%s: a topic template of printable characters, no space, + or #, at most %u characters",
                    key.name, key.maxLen);
      say(err, errCap, msg);
      return false;
    }

    case ValueKind::Preset: {
      if (!observer::isPresetName(value)) {
        std::snprintf(msg, sizeof msg, "%s: none | meshview | meshmapper | custom (get mqtt.presets)", key.name);
        say(err, errCap, msg);
        return false;
      }
      // A slot this board has no memory for (observer/Board.h; since task p1.9-37 both boards
      // open both slots, so this refuses nothing they are given) takes no preset but `none`, and
      // says why in one line (task p1.8-31).
      const int slot = (std::strncmp(key.name, "mqtt", 4) == 0 && std::isdigit(static_cast<unsigned char>(key.name[4])) != 0 &&
                        key.name[5] == '.')
                           ? key.name[4] - '1'
                           : -1;
      if (slot >= 0 && std::strcmp(value, observer::kPresetNone) != 0) {
        if (const char* why = observer::slotRefusal(slot, observer::boardProfile())) {
          std::snprintf(msg, sizeof msg, "%s: %s", key.name, why);
          say(err, errCap, msg);
          return false;
        }
      }
      return true;
    }

    case ValueKind::Region:
      // The firmware's own region-name characters (RegionMap::is_name_char at the pin), thirty
      // of them at most, with `*` for *no scope at all* and a leading `#` accepted and dropped.
      // A private region (`$name`) is refused: its key is in the node's own keystore and cannot
      // be derived, and this setting takes names and never keys (src/mesh/TransportScope.h).
      if (isFloodScopeValue(value)) return true;
      std::snprintf(msg, sizeof msg,
                    "%s: a region name of at most %u characters (letters, digits and -; a leading # is dropped) or * "
                    "for no scope; a private region ($name) is not taken",
                    key.name, static_cast<unsigned>(kRegionNameCap));
      say(err, errCap, msg);
      return false;

    case ValueKind::Retry:
      if (std::strcmp(value, "retry") == 0 || std::strcmp(value, "never") == 0) return true;
      std::snprintf(msg, sizeof msg, "%s: retry | never", key.name);
      say(err, errCap, msg);
      return false;

    case ValueKind::Degrees: {
      double v = 0;
      if (!parseDouble(value, v)) {
        std::snprintf(msg, sizeof msg, "%s: not a number of degrees", key.name);
        say(err, errCap, msg);
        return false;
      }
      if (v < static_cast<double>(key.min) || v > static_cast<double>(key.max)) {
        std::snprintf(msg, sizeof msg, "%s: out of range, %g..%g degrees", key.name, static_cast<double>(key.min),
                      static_cast<double>(key.max));
        say(err, errCap, msg);
        return false;
      }
      return true;
    }
  }
  say(err, errCap, "unknown value kind");
  return false;
}

void normalizeValue(const KeyDef& key, char* value) {
  if (value == nullptr) return;
  // A position is kept as whole microdegrees - the unit an advert carries - and written back with
  // its six decimals, so that what is stored, what `get lat` prints and what is published are one
  // number. `set lat 56` is kept as 56.000000, and a seventh decimal is rounded into the sixth.
  if (key.kind == ValueKind::Degrees) {
    const int32_t micro = microDegrees(value);
    const uint32_t magnitude = micro < 0 ? static_cast<uint32_t>(-static_cast<int64_t>(micro)) : static_cast<uint32_t>(micro);
    std::snprintf(value, kMaxValueLen + 1, "%s%lu.%06lu", micro < 0 ? "-" : "",
                  static_cast<unsigned long>(magnitude / 1000000u), static_cast<unsigned long>(magnitude % 1000000u));
    return;
  }
  // A region typed with the `#` MeshCore writes it with is stored without one: the key is made
  // from `#` and the name, so the `#` is the arithmetic's and not the setting's.
  if (key.kind == ValueKind::Region) {
    const char* bare = floodScopeBareName(value);
    if (bare != value) std::memmove(value, bare, std::strlen(bare) + 1);
    return;
  }
  if (key.kind != ValueKind::Iata) return;
  for (char* p = value; *p; p++) *p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
}

void describeValue(const KeyDef& key, const char* stored, char* out, size_t cap) {
  const bool unset = (stored == nullptr || stored[0] == '\0');
  if (isSecret(key)) {
    std::snprintf(out, cap, "%s %s", key.name, unset ? "unset" : "set");
    return;
  }
  if (unset) {
    if (key.fallback != nullptr) {
      std::snprintf(out, cap, "%s unset (%s)", key.name, key.fallback);
    } else {
      std::snprintf(out, cap, "%s unset", key.name);
    }
    return;
  }
  std::snprintf(out, cap, "%s %s", key.name, stored);
}

void replyForSet(const KeyDef& key, char* out, size_t cap) { std::snprintf(out, cap, "ok %s", key.name); }

float numericValue(const char* value) {
  float v = 0;
  if (value != nullptr && parseFloat(value, v)) return v;
  return 0;
}

double numericValueDouble(const char* value) {
  if (value == nullptr || *value == 0) return 0;
  char* end = nullptr;
  errno = 0;
  const double v = std::strtod(value, &end);
  if (errno != 0 || end == value || *end != 0 || std::isnan(v) || std::isinf(v)) return 0;
  return v;
}

int32_t microDegrees(const char* value) {
  double v = 0;
  if (!parseDouble(value, v)) return 0;
  // Rounded, not truncated: strtod("56.162939") is a hair under 56.162939, so 56162938.999999 is
  // what a million of it comes to, and a truncation would publish 56.162938. MeshCore's own
  // AdvertDataBuilder truncates - `_lat(lat * 1E6)` into an int32_t, AdvertDataHelpers.h:30 - and
  // is the reason the degrees are turned into microdegrees here, once, and carried as integers.
  const double micro = v * 1000000.0;
  return static_cast<int32_t>(micro < 0 ? -std::floor(-micro + 0.5) : std::floor(micro + 0.5));
}

}  // namespace mm
