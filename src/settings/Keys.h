// The settings a board takes over its serial console, as one table.
//
// This file is host-portable: no Arduino, no NVS. It is what the console parser validates
// against, what the store reads and writes by, and what `get` prints from - so that the
// native tests (test/test_console_parser) cover the same rules the board applies. The NVS
// side is src/settings/Store.h, which is board-only.
//
// Four keys are secrets: wifi.pass, meshmaster.token, mqtt1.password and mqtt2.password. They
// are typed once, kept in NVS, and printed by no command - `get` says "set" or "unset" for them
// and never the value (README.md, "Rails that hold in every task").
//
// Since task p1.18-66 it holds `agc.reset.interval`: how often the dispatcher puts the radio's
// receiver back, in whole seconds, 0 being never. The name is the repeaters' own for the same
// setting, and what it means is src/mesh/Receiver.h.
//
// Since task p1.24-76 it holds `lat` and `lon`, the node's own position, under the names the
// observer firmware and MeshCore's own CLI give them. They are kept as **whole microdegrees** -
// what an advert carries - and not as a 32-bit float, so that a position typed to six decimals
// is the position published and the position `get lat` prints. `microDegrees` below is that
// reading, and what it is for is src/observer/Advert.h.
//
// Since task p1.8-32 it holds the two flood-scope keys, `flood.scope` and `flood.unscoped`
// (meshmaster.dk's D-47): what region every flood of this board carries, and whether a flooded
// transaction's second try drops it. The names are this firmware's own - the .NET agent's two
// settings of the same decision are `floodScope` and `floodUnscoped` in its config file - and
// what they mean is src/mesh/TransportScope.h.
//
// Since task p1.7-26 the table also holds the observer's keys, under the names the observer
// firmware (agessaman/MeshCore, observer-firmware) gives them where it has one: mqtt.iata,
// mqtt.owner, mqtt.email, mqtt.origin and two slots of mqttN.preset, .server, .audience, .topic,
// .username, .password. `wifi.pwd` is that firmware's name for wifi.pass and is accepted as
// another name of it (findKey). What the keys mean is src/observer/Config.h.

#pragma once

#include <cstddef>
#include <cstdint>

namespace mm {

enum class ValueKind : uint8_t {
  Text,    // free text, bounded
  Secret,  // free text, bounded, never printed
  Url,     // https://host[:port][/path], bounded
  Token,   // a meshmaster.dk agent token: "mma_" and base64url, never printed
  Float,   // a decimal number within [min, max]
  Int,     // an integer within [min, max]
  Level,   // error | warn | info | debug
  OnOff,   // on | off
  Iata,    // three letters A-Z, any case typed, stored uppercase (the observer firmware's mqtt.iata)
  Hex64,   // 64 hex digits, any case: a public key (mqtt.owner)
  Email,   // one @ with something on both sides, no spaces, bounded (mqtt.email)
  Host,    // a host name: letters, digits, . and -, bounded (mqttN.audience)
  BrokerUrl,  // wss://host[:port][/path] or mqtts://host[:port] - TLS only, bounded (mqttN.server)
  Topic,   // an MQTT topic template: printable ASCII, no space, no + or # wildcard, bounded (mqttN.topic)
  Preset,  // none | meshview | meshmapper | custom (src/observer/Presets.h)
  Region,  // a flood scope: a region name the firmware's region names allow, or `*` (src/mesh/TransportScope.h)
  Retry,   // retry | never: whether a flooded transaction's second try drops the scope
  Degrees, // a position in decimal degrees within [min, max], kept as whole microdegrees (lat, lon)
};

struct KeyDef {
  const char* name;      // what the console calls it, e.g. "wifi.ssid"
  const char* nvs;       // the NVS key (15 characters at most - NVS's limit, not ours)
  ValueKind kind;
  const char* fallback;  // what the board uses while the key is unset; nullptr = nothing
  float min;             // numeric range, Float and Int only
  float max;
  uint16_t minLen;       // text length limits, Text/Secret/Url/Token only
  uint16_t maxLen;
  const char* help;      // one line for `help`
};

// The longest value any key accepts, and the buffer size a caller needs for one.
constexpr size_t kMaxValueLen = 128;

constexpr int kKeyCount = 35;
extern const KeyDef kKeys[kKeyCount];

// The key called `name`, or nullptr. Exact, case-sensitive match - and one alias: `wifi.pwd`, the
// observer firmware's name for the WPA passphrase, finds wifi.pass.
const KeyDef* findKey(const char* name);

// A name the observer firmware has a setting for and this firmware answers with one line
// instead (`timezone`, `bridge.source`): that line, or nullptr for any other name.
const char* explainKey(const char* name);

// True for the keys whose value is never printed.
bool isSecret(const KeyDef& key);

// Validate `value` for `key`. On refusal, `err` (errCap bytes) gets one line saying why.
bool validateValue(const KeyDef& key, const char* value, char* err, size_t errCap);

// What is stored of a value that passed validateValue: the same bytes, except an Iata, which is
// stored uppercase as the observer firmware stores it (CommonCLI_Observer.cpp:335-337), and a
// Degrees, which is rewritten as whole microdegrees with six decimals and so may grow (`56`
// becomes `56.000000`). `value` is therefore a buffer of kMaxValueLen + 1 bytes, which is what
// the parser's Command carries.
void normalizeValue(const KeyDef& key, char* value);

// What `get <key>` prints: "<key> <value>", or for a secret "<key> set" / "<key> unset", or for
// an unset non-secret "<key> unset (<fallback>)". `stored` is nullptr or "" when the key is unset.
void describeValue(const KeyDef& key, const char* stored, char* out, size_t cap);

// What `set <key> <value>` answers on success: "ok <key>" - the value is never echoed back,
// which is what makes the reply the same for a secret and for anything else.
void replyForSet(const KeyDef& key, char* out, size_t cap);

// The parsed numeric value of a Float/Int key (the value has passed validateValue).
float numericValue(const char* value);

// The same at double precision, which is what the heartbeat's radio block needs: the record's
// fields are doubles on the .NET side, and 869.618 carried through a float is 869.617981.
double numericValueDouble(const char* value);

// Whole microdegrees of a Degrees value (`lat`, `lon`): the degrees rounded to the nearest
// microdegree, which is the unit an advert carries them in (src/observer/Advert.h). 0 for an
// unset or unparsable value - a caller asks whether the key is set, not whether it is zero.
// Read at double precision on purpose: a float cannot hold 56.162939 to the microdegree.
int32_t microDegrees(const char* value);

}  // namespace mm
