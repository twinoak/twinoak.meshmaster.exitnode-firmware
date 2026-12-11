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
// Since task p1.25-78 every row also says **who may set it** (`KeyClass` below): the server, the
// server but never read it back, or the console alone. The four the console keeps for ever are
// wifi.ssid, wifi.pass, meshmaster.url and meshmaster.token - WiFi, the server's address and the
// token are no use to set from the server and a mistake in one of them takes the board off the
// air - and they are kept by not being reported at all, because meshmaster.dk keeps no table of
// keys and may set only a key a board has reported (its D-56).
//
// Since task p1.28-81 a row may also name **a piece of hardware the key needs** (`KeyNeeds`).
// `display.timeout` needs a panel, and a board without one - the ThinkNode M7 - does not have
// that key at all: it is in no `get`, no `help` and no report to meshmaster.dk, and `set` refuses
// it in a sentence. That is one property of one row read in four places (`keyOnThisBoard`), and
// not a test at each place a key is listed; whether this board has a panel is the board's
// profile's answer (src/observer/Board.h).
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

// Which of the three classes of key a row is (task p1.25-78; meshmaster.dk's D-56 and its
// docs/dev/exit-node-settings.md). Every row says one, and `None` is what a row that says nothing
// reads as - a mistake and not a class, which test/test_settings_report refuses. The server keeps
// **no table of keys of its own** and may set only what this board reports, so the word below is
// the whole of what decides whether a key can be changed from meshmaster.dk: a key added without
// one would be reported by accident, and that is the one mistake this enum exists to prevent.
enum class KeyClass : uint8_t {
  None = 0,  // no word in the row
  Server,    // reported with its value, and set from the server
  Secret,    // reported as *set* or *not set* and never by value, and set from the server
  Console,   // the console's own: not reported at all, and an ask that names it is refused
};

// What a row needs of the board it runs on (task p1.28-81). Most rows need nothing; a row that
// names hardware is not a key at all on a board without it.
enum class KeyNeeds : uint8_t {
  Nothing = 0,  // every board has this key
  Panel,        // a display panel: `display.timeout` and nothing else today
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
  KeyClass cls;          // who may set it: the server, the server but never read it, or the console
  KeyNeeds needs;        // hardware the key needs; a board without it does not have the key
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

// ---- a key this board does not have (task p1.28-81) -------------------------------------------

// Whether this board has the key at all: true for every row that needs nothing, and for a row
// that names hardware only when the board's profile says the board has it
// (src/observer/Board.h). `get`, `get <key>`, `help`, the report and `set` all read this one
// answer, so a board without a panel has no `display.timeout` in any of them.
bool keyOnThisBoard(const KeyDef& key);

// Why this board does not have the key, as one phrase for a refusal - "this board has no display
// panel" - or nullptr when it does have it.
const char* keyAbsentReason(const KeyDef& key);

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

// ---- what the server is told, and what it may set (task p1.25-78) ----------------------------
//
// The whole of meshmaster.dk's side of this table is the report the board posts: the server keeps
// no table of keys and may set only a key the board reported, so *not reported* is what refuses
// `wifi.ssid`, `wifi.pass`, `meshmaster.url` and `meshmaster.token` - not a list the server keeps.
// The report's shape is that repository's docs/dev/exit-node-settings.md; src/settings/Reported.h
// is this board's provider over it.

// Whether the server is told about this key at all, and therefore whether it may set it. False
// for every KeyClass::Console row and true for the other two. A key this board does not have is
// not reported either, which `reportedKeyCount`/`reportedKeyAt` below is where that happens -
// this answer is about the row's class alone.
bool isReported(const KeyDef& key);

// The contract's kind for a key: `text`, `secret`, `integer`, `decimal`, `onOff` or `choice`, and
// nothing else. Every finer kind of this table - a URL, an email, a hexadecimal key, a region
// name, an MQTT topic - comes across as `text` with its two lengths and its help line, because
// **the board is what validates** and a page that half-knew the rule would refuse what the board
// would have taken.
const char* contractKind(const KeyDef& key);

// A `choice` key's words, in the order a form is to show them, and nullptr with a count of 0 for
// every other kind. The array is static and borrowed.
const char* const* keyChoices(const KeyDef& key, int& count);

// Whether the report carries this key's two lengths (`text` and `secret`) or its two numbers
// (`integer` and `decimal`). Neither for `onOff` and `choice`, whose values are a closed list.
bool keyHasLengths(const KeyDef& key);
bool keyHasRange(const KeyDef& key);

// A bound of the table as the report carries it. `KeyDef`'s two are floats and
// `static_cast<double>(7.8f)` is 7.800000190734863 - a `min` the page would refuse 7.8 against
// while this console takes it - so this is the shortest decimal that reads back as the same float.
double reportedNumber(float v);

// What the server is told the value is: the same bytes `get <key>` prints after the key's name,
// or nullptr for a key that is unset - the board then runs on its fallback - and for every
// secret, always and at every revision. `stored` is nullptr or "" when the key is unset.
const char* reportedValue(const KeyDef& key, const char* stored);

// The reported keys, in the table's own order, which is the order the page shows them in. A key
// this board does not have is not among them (task p1.28-81): the server may set only a key the
// board reported, so leaving it out is the whole of how a board without a panel is never asked
// for `display.timeout`.
int reportedKeyCount();
const KeyDef* reportedKeyAt(int i);

// Whole microdegrees of a Degrees value (`lat`, `lon`): the degrees rounded to the nearest
// microdegree, which is the unit an advert carries them in (src/observer/Advert.h). 0 for an
// unset or unparsable value - a caller asks whether the key is set, not whether it is zero.
// Read at double precision on purpose: a float cannot hold 56.162939 to the microdegree.
int32_t microDegrees(const char* value);

}  // namespace mm
