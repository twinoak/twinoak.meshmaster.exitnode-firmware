// This board's settings, seen and set from meshmaster.dk (task p1.25-78, src/settings/Reported.h).
//
// No test here has NVS, a radio or a server, so the provider's one store is a map, its clock is a
// variable and its two hooks push into lists: *what `onSettingChanged` did* is held by what the
// map held at the moment the hook was called, which is the whole of *stored, then in force at
// once*. The report's bytes are written with the library's own writer, so what is checked is the
// JSON that would go on the wire and not a description of it, and the shape is held against
// meshmaster.dk's `tests/fixtures/contracts/SettingDescription.json` - the fixture whose one key
// carries every field of the shape, so that a parser meets each.
//
// The key table is the thing under test as much as the provider is: the three classes of
// `KeyClass`, the four keys the console keeps for ever, and that **a key cannot be added without a
// class**, which is one `EXPECT` over all thirty-five rows.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <agent/ConfigReply.h>
#include <agent/Envelopes.h>
#include <agent/Log.h>
#include <agent/TextOut.h>

#include "../support/FakePlatform.h"
#include "console/Parser.h"
#include "observer/Board.h"
#include "settings/Keys.h"
#include "settings/Reported.h"

namespace {

using mm::KeyClass;
using mm::KeyDef;
using mm::SettingDescription;
using mm::SettingsAskKeys;
using mm::SettingsReply;
using mm::SettingsReport;
using mm::SettingsResult;
using mm::settings::Reported;

// The four the console keeps for ever (Thomas, 3 December): WiFi, the server's address and the
// token. They are kept by not being reported, so this list is a test's and not the firmware's.
const char* const kConsolesOwn[] = {"wifi.ssid", "wifi.pass", "meshmaster.url", "meshmaster.token"};

// A value no real setting could be, so that finding it anywhere is finding the ask's own bytes.
const char* const kMarked = "SECRET-cafebabe-9f3a";

// -- the fakes ---------------------------------------------------------------------------------

class MapStore final : public mm::settings::ValueStore {
 public:
  size_t get(const KeyDef& key, char* out, size_t cap) override {
    if (cap == 0) return 0;
    out[0] = '\0';
    const auto it = values.find(key.name);
    if (it == values.end()) return 0;
    std::snprintf(out, cap, "%s", it->second.c_str());
    return std::strlen(out);
  }
  bool isSet(const KeyDef& key) override { return values.count(key.name) != 0; }
  bool put(const KeyDef& key, const char* value) override {
    if (!refuse.empty() && refuse == key.name) return false;
    values[key.name] = value == nullptr ? "" : value;
    return true;
  }
  bool forget(const KeyDef& key) override {
    values.erase(key.name);
    return true;
  }

  std::map<std::string, std::string> values;
  std::string refuse;  // the one key this store will not take, for the store-refused path
};

struct Board;
Board* g_board = nullptr;
uint32_t g_now = 0;

uint32_t nowSeconds() { return g_now; }

// Every `onSettingChanged` the provider made, with what the store held at that moment: *stored,
// then in force*, which is the order the console's own `set` does it in.
std::vector<std::pair<std::string, std::string>> g_changed;

void noteChanged(const KeyDef& key);

void originFallback(const KeyDef& key, char* out, size_t cap) {
  if (cap == 0) return;
  out[0] = '\0';
  // The one key whose fallback the table cannot say (src/observer/Observer.cpp).
  if (std::strcmp(key.name, "mqtt.origin") == 0) std::snprintf(out, cap, "MeshMaster-abcd");
}

struct Board {
  MapStore store;
  Reported reported;

  void begin() {
    g_board = this;
    g_changed.clear();
    Reported::Seams seams;
    seams.store = &store;
    seams.epoch = &nowSeconds;
    seams.applied = &noteChanged;
    seams.runningFallback = &originFallback;
    reported.begin(seams);
  }

  std::string held(const char* name) const {
    const auto it = store.values.find(name);
    return it == store.values.end() ? std::string() : it->second;
  }
};

void noteChanged(const KeyDef& key) {
  g_changed.emplace_back(key.name, g_board == nullptr ? std::string() : g_board->held(key.name));
}

class Lines final : public mm::TextOut {
 public:
  void write(const char* text, size_t len) override { all.append(text, len); }
  std::string all;
};

// -- the ask, as the library hands one over ----------------------------------------------------

using Keys = std::vector<std::pair<std::string, const char*>>;  // nullptr: the key carries no value

// The store the parser copies an ask into. Static, because it is 2.2 kB and no test wants that on
// a stack.
SettingsAskKeys g_keys;

void fill(const Keys& set) {
  g_keys.wipe();
  for (const auto& one : set) {
    const int i = g_keys.count;
    g_keys.keyAt[i] = g_keys.textLen;
    std::memcpy(&g_keys.text[g_keys.textLen], one.first.c_str(), one.first.size() + 1);
    g_keys.textLen = static_cast<uint16_t>(g_keys.textLen + one.first.size() + 1);
    if (one.second == nullptr) {
      g_keys.valueAt[i] = SettingsAskKeys::kNoValue;
    } else {
      const size_t n = std::strlen(one.second);
      g_keys.valueAt[i] = g_keys.textLen;
      std::memcpy(&g_keys.text[g_keys.textLen], one.second, n + 1);
      g_keys.textLen = static_cast<uint16_t>(g_keys.textLen + n + 1);
    }
    g_keys.count++;
  }
}

// A reply that carries an ask, handed over as the loop hands one over - from inside the heartbeat.
void askFor(Board& b, long long id, const Keys& set, bool truncated = false) {
  fill(set);
  SettingsReply reply;
  reply.report = false;
  reply.hasAsk = true;
  reply.ask.id = id;
  reply.ask.keys = &g_keys;
  reply.ask.count = g_keys.count;
  reply.ask.truncated = truncated;
  b.reported.onSettingsReply(reply);
}

void wantsAReport(Board& b) {
  SettingsReply reply;
  reply.report = true;
  b.reported.onSettingsReply(reply);
}

std::string reportBytes(Board& b) {
  SettingsReport report;
  if (!b.reported.reportToPost(report)) return std::string();
  static char body[mm::settings::kSettingsBodyCap];
  const size_t n = mm::writeSettingsReport(report, body, sizeof body);
  return std::string(body, n);
}

std::string resultBytes(Board& b, long long& id) {
  SettingsResult result;
  id = 0;
  if (!b.reported.resultToPost(id, result)) return std::string();
  char body[640];
  const size_t n = mm::writeSettingsResult(result, body, sizeof body);
  return std::string(body, n);
}

bool holds(const std::string& text, const std::string& needle) { return text.find(needle) != std::string::npos; }

// The object of one key of a report, from `{"key":"<name>"` to the `}` that closes it.
std::string keyObject(const std::string& report, const char* name) {
  const std::string head = std::string("{\"key\":\"") + name + "\",";
  const size_t at = report.find(head);
  if (at == std::string::npos) return std::string();
  const size_t end = report.find('}', at);
  return report.substr(at, end == std::string::npos ? std::string::npos : end + 1 - at);
}

}  // namespace

// ---- the table's three classes (deliverable 1) -----------------------------------------------

TEST(TheTable, NoKeyCanBeAddedWithoutAClass) {
  // A row written without its last word reads as `KeyClass::None`, and a key with no class would
  // be a key nobody decided about. There is no such row, and this is the test that says so.
  for (const KeyDef& k : mm::kKeys) {
    EXPECT_NE(static_cast<int>(KeyClass::None), static_cast<int>(k.cls)) << k.name << " has no class";
  }
  EXPECT_EQ(35, mm::kKeyCount);
}

TEST(TheTable, TheFourTheConsoleKeepsAreItsOwnAndNoOtherKeyIs) {
  for (const char* name : kConsolesOwn) {
    const KeyDef* key = mm::findKey(name);
    ASSERT_NE(nullptr, key) << name;
    EXPECT_EQ(static_cast<int>(KeyClass::Console), static_cast<int>(key->cls)) << name;
    EXPECT_FALSE(mm::isReported(*key)) << name << " is reported, so the server could set it";
  }
  int consoles = 0;
  for (const KeyDef& k : mm::kKeys) {
    if (k.cls == KeyClass::Console) consoles++;
  }
  EXPECT_EQ(4, consoles) << "exactly the four of Thomas's sentence are the console's own";
}

TEST(TheTable, EverySecretThatIsNotTheConsolesOwnIsTheSecretClass) {
  for (const KeyDef& k : mm::kKeys) {
    if (!mm::isSecret(k)) {
      EXPECT_NE(static_cast<int>(KeyClass::Secret), static_cast<int>(k.cls)) << k.name;
      continue;
    }
    const bool consolesOwn = k.cls == KeyClass::Console;
    EXPECT_TRUE(consolesOwn || k.cls == KeyClass::Secret) << k.name << " is a secret of no class of secrets";
    if (!consolesOwn) {
      EXPECT_STREQ("secret", mm::contractKind(k)) << k.name;
    }
  }
}

TEST(TheTable, TheKindsAreTheContractsSixAndNothingElse) {
  for (const KeyDef& k : mm::kKeys) {
    const std::string kind = mm::contractKind(k);
    EXPECT_TRUE(kind == "text" || kind == "secret" || kind == "integer" || kind == "decimal" || kind == "onOff" ||
                kind == "choice")
        << k.name << " reports the kind " << kind;
    // Which fields a kind carries is the contract's table: the two lengths for text and a secret,
    // the two numbers for a number, and neither for the two closed lists.
    EXPECT_EQ(kind == "text" || kind == "secret", mm::keyHasLengths(k)) << k.name;
    EXPECT_EQ(kind == "integer" || kind == "decimal", mm::keyHasRange(k)) << k.name;
    int choices = 0;
    const char* const* words = mm::keyChoices(k, choices);
    EXPECT_EQ(kind == "choice", words != nullptr) << k.name;
    EXPECT_EQ(kind == "choice", choices > 0) << k.name;
    EXPECT_LE(choices, 12) << k.name << ": the contract takes twelve choices at most";
    for (int i = 0; i < choices; i++) {
      EXPECT_LE(std::strlen(words[i]), 32u) << k.name << ": a choice is 32 characters at most";
      // Every word is one the console's own check takes, so the page offers nothing the board
      // would refuse.
      char why[160];
      EXPECT_TRUE(mm::validateValue(k, words[i], why, sizeof why)) << k.name << " " << words[i] << ": " << why;
    }
  }
}

TEST(TheTable, EveryHelpLineAndNameFitsWhatTheServerKeeps) {
  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* k = mm::reportedKeyAt(i);
    ASSERT_NE(nullptr, k);
    EXPECT_LE(std::strlen(k->name), mm::kMaxSettingKeyLen) << k->name;
    EXPECT_LE(std::strlen(k->help), 160u) << k->name << ": a help line is one line of 160 characters";
  }
}

TEST(TheTable, ABoundIsTheShortestDecimalThatReadsBackAsTheSameFloat) {
  // static_cast<double>(7.8f) is 7.800000190734863, and a `min` of that would have the page refuse
  // 7.8 - which this console takes. radio.bw is the one key in the table it bites.
  EXPECT_EQ(7.8, mm::reportedNumber(7.8f));
  EXPECT_EQ(150.0, mm::reportedNumber(150.0f));
  EXPECT_EQ(-9.0, mm::reportedNumber(-9.0f));
  EXPECT_EQ(86400.0, mm::reportedNumber(86400.0f));
  EXPECT_EQ(869.618, mm::reportedNumber(869.618f));
}

// ---- the report (deliverable 2) ---------------------------------------------------------------

TEST(TheReport, HoldsEveryKeyButTheConsolesFourInTheTablesOrder) {
  Board b;
  b.begin();
  wantsAReport(b);
  const std::string report = reportBytes(b);
  ASSERT_FALSE(report.empty());
  EXPECT_TRUE(holds(report, std::string("{\"revision\":\"") + b.reported.revision() + "\",\"keys\":["));

  size_t at = 0;
  int seen = 0;
  for (const KeyDef& k : mm::kKeys) {
    const std::string head = std::string("{\"key\":\"") + k.name + "\",";
    const size_t found = report.find(head, at);
    if (!mm::isReported(k)) {
      EXPECT_EQ(std::string::npos, report.find(head)) << k.name << " is in the report";
      continue;
    }
    ASSERT_NE(std::string::npos, found) << k.name << " is not in the report, or is out of the table's order";
    at = found + 1;
    seen++;
  }
  EXPECT_EQ(mm::reportedKeyCount(), seen);
  EXPECT_EQ(31, seen) << "the table's 35 keys less the console's four";
  for (const char* name : kConsolesOwn) {
    EXPECT_FALSE(holds(report, std::string("\"") + name + "\"")) << name;
  }
}

TEST(TheReport, EveryValueIsExactlyWhatGetPrints) {
  Board b;
  b.begin();
  b.store.values["display.timeout"] = "600";
  b.store.values["mqtt.iata"] = "AAR";
  b.store.values["lat"] = "56.162939";
  b.store.values["log.level"] = "debug";
  wantsAReport(b);
  const std::string report = reportBytes(b);
  ASSERT_FALSE(report.empty());

  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* k = mm::reportedKeyAt(i);
    ASSERT_NE(nullptr, k);
    char stored[mm::kMaxValueLen + 1];
    b.store.get(*k, stored, sizeof stored);
    const char* value = mm::reportedValue(*k, stored);
    const std::string object = keyObject(report, k->name);
    ASSERT_FALSE(object.empty()) << k->name;
    if (value == nullptr) {
      EXPECT_FALSE(holds(object, "\"value\":")) << k->name << ": an unset key and a secret carry no value";
      continue;
    }
    EXPECT_TRUE(holds(object, std::string("\"value\":\"") + value + "\"")) << object;
    // And it is the same bytes `get <key>` prints after the key's name, which is what *what is
    // reported is what `get` prints* means.
    char printed[mm::kMaxValueLen + 48];
    mm::describeValue(*k, stored, printed, sizeof printed);
    EXPECT_EQ(std::string(k->name) + " " + value, std::string(printed));
  }
  EXPECT_TRUE(holds(report, "\"key\":\"lat\",\"kind\":\"decimal\",\"value\":\"56.162939\""));
}

TEST(TheReport, EachKindCarriesTheFieldsTheContractSaysItDoes) {
  Board b;
  b.begin();
  b.store.values["display.timeout"] = "600";
  b.store.values["mqtt1.password"] = kMarked;
  wantsAReport(b);
  const std::string report = reportBytes(b);

  // The fixture's own three keys, field for field (tests/fixtures/contracts/SettingsReport.json is
  // meshmaster.dk's own serializer's output, and these are the three shapes it holds).
  EXPECT_EQ(
      "{\"key\":\"display.timeout\",\"kind\":\"integer\",\"value\":\"600\",\"fallback\":\"0\",\"help\":\"seconds the "
      "OLED stays lit after a button press, 0..86400; 0 never turns it off, 300 is what this firmware did "
      "before\",\"min\":0,\"max\":86400}",
      keyObject(report, "display.timeout"));
  EXPECT_EQ(
      "{\"key\":\"mqtt1.password\",\"kind\":\"secret\",\"set\":true,\"help\":\"custom: its password; never "
      "printed\",\"minLength\":1,\"maxLength\":63}",
      keyObject(report, "mqtt1.password"));
  EXPECT_EQ(
      "{\"key\":\"log.level\",\"kind\":\"choice\",\"fallback\":\"info\",\"help\":\"error | warn | info | "
      "debug\",\"choices\":[\"error\",\"warn\",\"info\",\"debug\"]}",
      keyObject(report, "log.level"));
  EXPECT_EQ("{\"key\":\"log.frames\",\"kind\":\"onOff\",\"fallback\":\"off\",\"help\":\"on | off: one line per "
            "received frame, header only, never the payload\"}",
            keyObject(report, "log.frames"));
}

TEST(TheReport, NoSecretsValueIsInItAndASecretSaysOnlyWhetherItIsSet) {
  Board b;
  b.begin();
  wantsAReport(b);
  const std::string unset = reportBytes(b);
  EXPECT_TRUE(holds(keyObject(unset, "mqtt1.password"), "\"set\":false"));

  b.store.values["mqtt1.password"] = kMarked;
  b.store.values["mqtt2.password"] = kMarked;
  wantsAReport(b);
  const std::string set = reportBytes(b);
  EXPECT_TRUE(holds(keyObject(set, "mqtt1.password"), "\"set\":true"));
  EXPECT_FALSE(holds(set, kMarked)) << "a secret's value is in the report";
  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* k = mm::reportedKeyAt(i);
    if (!mm::isSecret(*k)) continue;
    EXPECT_FALSE(holds(keyObject(set, k->name), "\"value\":")) << k->name;
  }
}

TEST(TheReport, AKeyWhoseFallbackTheTableCannotSayReportsTheOneItRunsOn) {
  Board b;
  b.begin();
  wantsAReport(b);
  const std::string report = reportBytes(b);
  // mqtt.origin's row says nullptr: the fallback is made from this board's own key.
  EXPECT_EQ(nullptr, mm::findKey("mqtt.origin")->fallback);
  EXPECT_TRUE(holds(keyObject(report, "mqtt.origin"), "\"fallback\":\"MeshMaster-abcd\"")) << keyObject(report, "mqtt.origin");
  // And a key with nothing to add keeps the table's own fallback, or none at all.
  EXPECT_TRUE(holds(keyObject(report, "radio.freq"), "\"fallback\":\"869.618\""));
  EXPECT_FALSE(holds(keyObject(report, "lat"), "\"fallback\":"));
}

TEST(TheReport, TheLargestThisTableCanMakeFitsTheBufferAndTheServerWouldStoreIt) {
  Board b;
  b.begin();
  // Every reported key at the longest value this board would store for it: a text kind's own
  // maxLen, the longest word of a closed list, and for a number the 128 characters the console's
  // own check takes (`mm::kMaxValueLen`) - "00000000008" is a whole number to `validateValue`.
  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* k = mm::reportedKeyAt(i);
    ASSERT_NE(nullptr, k);
    if (mm::isSecret(*k)) continue;  // no value is reported for one, however long it is
    size_t len = mm::kMaxValueLen;
    if (mm::keyHasLengths(*k)) len = k->maxLen;
    int choices = 0;
    if (const char* const* words = mm::keyChoices(*k, choices)) {
      len = 0;
      for (int c = 0; c < choices; c++) len = std::max(len, std::strlen(words[c]));
    }
    if (std::strcmp(mm::contractKind(*k), "onOff") == 0) len = 3;
    b.store.values[k->name] = std::string(len, '8');
  }
  wantsAReport(b);
  const std::string report = reportBytes(b);
  ASSERT_FALSE(report.empty()) << "the largest report this table can make did not fit its buffer";
  EXPECT_LE(report.size(), mm::settings::kSettingsBodyCap) << "the report is " << report.size() << " characters";
  // The buffer is sized from this table and not guessed: within a kilobyte of the largest report.
  EXPECT_LE(mm::settings::kSettingsBodyCap, report.size() + 1024) << "the report is " << report.size();
  // And meshmaster.dk would store it: its bound is 16 384 characters of JSON, and a longer report
  // is a 400 on `keys` with nothing of it kept.
  EXPECT_LT(report.size(), mm::kMaxSettingsReportLen) << "the report is " << report.size();
  EXPECT_LE(mm::reportedKeyCount(), mm::kMaxSettingsKeys);
}

TEST(TheReport, GoesOutWhenTheReplyWantsOneAndNotAgainOnceItIsTaken) {
  Board b;
  b.begin();
  SettingsReport nothing;
  EXPECT_FALSE(b.reported.reportToPost(nothing)) << "a report nobody asked for is not posted";

  wantsAReport(b);
  EXPECT_FALSE(reportBytes(b).empty());
  b.reported.onReportPosted(false, false);
  EXPECT_FALSE(reportBytes(b).empty()) << "a post that did not go through waits for the next heartbeat";
  b.reported.onReportPosted(true, false);
  EXPECT_TRUE(reportBytes(b).empty());

  // The 400 is an answer and not a failure: the same bytes again would earn the same answer.
  wantsAReport(b);
  b.reported.onReportPosted(false, true);
  EXPECT_TRUE(reportBytes(b).empty());
}

// ---- the revision (deliverable 3) -------------------------------------------------------------

TEST(TheRevision, MovesOnAConsoleSetOnAnEraseAndOnAnAskAppliedAndOnNothingElse) {
  Board b;
  b.begin();
  const std::string first = b.reported.revision();
  EXPECT_EQ(8u, first.size());

  // Nothing happened: the same word, however often it is asked for.
  b.reported.changedHere();
  EXPECT_EQ(first, b.reported.revision());

  // A `set` on the console: the store moved, and then the console called the hook.
  b.store.values["display.timeout"] = "300";
  b.reported.changedHere();
  const std::string afterSet = b.reported.revision();
  EXPECT_NE(first, afterSet);

  // An ask applied.
  askFor(b, 7, {{"display.timeout", "600"}});
  b.reported.step();
  const std::string afterAsk = b.reported.revision();
  EXPECT_NE(afterSet, afterAsk);

  // `erase confirm`.
  b.store.values.clear();
  b.reported.changedHere();
  EXPECT_EQ(first, b.reported.revision()) << "a board with nothing stored is at the revision it started at";
}

TEST(TheRevision, IsTheSameAcrossARestart) {
  Board first;
  first.begin();
  first.store.values["display.timeout"] = "600";
  first.store.values["mqtt1.password"] = kMarked;
  first.reported.changedHere();
  const std::string before = first.reported.revision();

  // A restart is a fresh provider over the same store: nothing of the revision is kept anywhere,
  // because it is the report's own hash and not a counter.
  Board after;
  after.store.values = first.store.values;
  after.begin();
  EXPECT_EQ(before, after.reported.revision());
}

TEST(TheRevision, DoesNotMoveWhenASecretIsSetAgainBecauseTheReportDidNotMove) {
  Board b;
  b.begin();
  b.store.values["mqtt1.password"] = "one";
  b.reported.changedHere();
  const std::string set = b.reported.revision();
  askFor(b, 9, {{"mqtt1.password", "another"}});
  b.reported.step();
  EXPECT_EQ(set, b.reported.revision()) << "a secret is reported as *set*, so setting it again changes no report";
  EXPECT_EQ("another", b.held("mqtt1.password"));
}

// ---- an ask is its lines typed (deliverable 4) ------------------------------------------------

TEST(AnAsk, IsNotAppliedInsideTheHeartbeatButByTheLoop) {
  Board b;
  b.begin();
  askFor(b, 12, {{"display.timeout", "600"}});
  // `onSettingsReply` is called from inside the heartbeat, which on this board can be inside a
  // job, and storing a setting writes NVS and then reprograms the radio. So nothing has happened.
  EXPECT_EQ("", b.held("display.timeout"));
  EXPECT_TRUE(g_changed.empty());
  long long id = 0;
  EXPECT_TRUE(resultBytes(b, id).empty()) << "nothing is answered before anything is done";

  b.reported.step();
  EXPECT_EQ("600", b.held("display.timeout"));
  ASSERT_EQ(1u, g_changed.size());
  EXPECT_EQ("display.timeout", g_changed[0].first);
  EXPECT_EQ("600", g_changed[0].second) << "stored first, and then in force: the console's own order";
}

TEST(AnAsk, IsStoredAndNormalisedExactlyAsATypedLineIs) {
  Board b;
  b.begin();
  askFor(b, 13, {{"mqtt.iata", "aar"}, {"lat", "56"}, {"flood.scope", "#dk-aarhus"}});
  b.reported.step();
  // The parser's own `normalizeValue`: an Iata uppercased, a position written as whole
  // microdegrees with six decimals, a region's leading # dropped.
  EXPECT_EQ("AAR", b.held("mqtt.iata"));
  EXPECT_EQ("56.000000", b.held("lat"));
  EXPECT_EQ("dk-aarhus", b.held("flood.scope"));
  // And what the console would have made of the same three lines, to the byte.
  for (const char* line : {"set mqtt.iata aar", "set lat 56", "set flood.scope #dk-aarhus"}) {
    const mm::ParseResult r = mm::parseLine(line);
    ASSERT_TRUE(r.ok) << line << ": " << r.error;
    EXPECT_EQ(b.held(r.command.key->name), std::string(r.command.value));
  }
}

TEST(AnAsk, WithOneBadValueStoresNoneOfItsKeys) {
  Board b;
  b.begin();
  askFor(b, 14, {{"radio.sf", "9"}, {"display.timeout", "99999999"}, {"log.level", "debug"}});
  b.reported.step();
  EXPECT_EQ("", b.held("radio.sf")) << "the first key was checked and not stored";
  EXPECT_EQ("", b.held("display.timeout"));
  EXPECT_EQ("", b.held("log.level"));
  EXPECT_TRUE(g_changed.empty()) << "nothing took effect";

  long long id = 0;
  const std::string result = resultBytes(b, id);
  EXPECT_EQ(14, id);
  // The refusal is that key's own, in the console's own words, and it carries no revision because
  // nothing was stored.
  EXPECT_EQ("{\"outcome\":\"refused\",\"key\":\"display.timeout\",\"reason\":\"display.timeout: out of range, 0..86400\"}",
            result);
  char why[160];
  EXPECT_FALSE(mm::validateValue(*mm::findKey("display.timeout"), "99999999", why, sizeof why));
  EXPECT_TRUE(holds(result, why)) << "the reason is the one the console prints";
}

TEST(AnAsk, NamingOneOfTheConsolesFourIsRefusedAndStoresNothing) {
  for (const char* name : kConsolesOwn) {
    Board b;
    b.begin();
    askFor(b, 15, {{"log.level", "debug"}, {name, "whatever-it-is"}});
    b.reported.step();
    EXPECT_EQ("", b.held("log.level")) << name;
    EXPECT_EQ("", b.held(name)) << name;
    EXPECT_TRUE(b.store.values.empty()) << name;
    long long id = 0;
    const std::string result = resultBytes(b, id);
    EXPECT_TRUE(holds(result, "\"outcome\":\"refused\"")) << result;
    EXPECT_TRUE(holds(result, std::string("\"key\":\"") + name + "\"")) << result;
    EXPECT_TRUE(holds(result, "the console's own")) << result;
    EXPECT_FALSE(holds(result, "whatever-it-is")) << "a refusal quotes no value";
  }
}

TEST(AnAsk, NamingAKeyThisBoardDoesNotHaveIsRefusedAndStoresNothing) {
  Board b;
  b.begin();
  askFor(b, 16, {{"log.level", "debug"}, {"wake.interval", "900"}});
  b.reported.step();
  EXPECT_TRUE(b.store.values.empty());
  long long id = 0;
  const std::string result = resultBytes(b, id);
  EXPECT_TRUE(holds(result, "\"key\":\"wake.interval\"")) << result;
  EXPECT_TRUE(holds(result, "no such key")) << result;
}

// A key this board does not have because of the board it is (task p1.28-81): `display.timeout`
// on a board with no panel. It is left out of the report, so the server is never told of it -
// which is the whole of why it can never be asked for, since meshmaster.dk may set only a key
// the board reported (its D-56) - and an ask that names one all the same is refused by name,
// whether it carries a value or would unset it. Every other key is reported as before.
TEST(TheReport, ABoardWithNoPanelDoesNotReportDisplayTimeoutAndRefusesAnAskForIt) {
  const int withPanel = mm::reportedKeyCount();
  {
    Board b;
    b.begin();
    wantsAReport(b);
    EXPECT_TRUE(holds(reportBytes(b), "\"key\":\"display.timeout\"")) << "a Heltec reports it, as before";
  }

  mm::observer::useBoardProfile(&mm::observer::kThinkNodeM7);
  EXPECT_EQ(withPanel - 1, mm::reportedKeyCount()) << "one key fewer, and only one";
  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* key = mm::reportedKeyAt(i);
    ASSERT_NE(nullptr, key);
    EXPECT_STRNE("display.timeout", key->name);
  }
  {
    Board b;
    b.begin();
    b.store.values["display.timeout"] = "600";  // a value NVS kept from before this board had none
    wantsAReport(b);
    const std::string report = reportBytes(b);
    EXPECT_FALSE(holds(report, "display.timeout")) << report;
    EXPECT_TRUE(holds(report, "\"key\":\"log.level\"")) << "every other key is reported as before";

    askFor(b, 81, {{"display.timeout", "600"}});
    b.reported.step();
    long long id = 0;
    std::string result = resultBytes(b, id);
    EXPECT_EQ(81, id);
    EXPECT_TRUE(holds(result, "\"outcome\":\"refused\"")) << result;
    EXPECT_TRUE(holds(result, "display.timeout: this board has no display panel")) << result;

    askFor(b, 82, {{"display.timeout", nullptr}});
    b.reported.step();
    result = resultBytes(b, id);
    EXPECT_EQ(82, id);
    EXPECT_TRUE(holds(result, "this board has no display panel")) << "an ask that would unset it, too: " << result;
    EXPECT_EQ("600", b.held("display.timeout")) << "and nothing of the store moved";
  }
  mm::observer::useBoardProfile(nullptr);
  EXPECT_EQ(withPanel, mm::reportedKeyCount());
}

TEST(AnAsk, OfTheThreeRadioKeysPutsThemInForceTogether) {
  Board b;
  b.begin();
  askFor(b, 17, {{"radio.freq", "868.0"}, {"radio.bw", "250"}, {"radio.sf", "10"}});
  b.reported.step();
  EXPECT_EQ("868.0", b.held("radio.freq"));
  EXPECT_EQ("250", b.held("radio.bw"));
  EXPECT_EQ("10", b.held("radio.sf"));
  // Three keys, three calls of the console's own hook, in the order the ask named them - and every
  // one of them made after all three were stored would be wrong, so each is made with its own
  // value already in the store.
  ASSERT_EQ(3u, g_changed.size());
  EXPECT_EQ("radio.freq", g_changed[0].first);
  EXPECT_EQ("radio.bw", g_changed[1].first);
  EXPECT_EQ("radio.sf", g_changed[2].first);
  EXPECT_EQ("868.0", g_changed[0].second);
  EXPECT_EQ("250", g_changed[1].second);
  EXPECT_EQ("10", g_changed[2].second);

  long long id = 0;
  const std::string result = resultBytes(b, id);
  EXPECT_EQ(std::string("{\"outcome\":\"applied\",\"revision\":\"") + b.reported.revision() + "\"}", result);
}

TEST(AnAsk, WithNoValueForAKeyUnsetsIt) {
  Board b;
  b.begin();
  b.store.values["display.timeout"] = "600";
  b.reported.changedHere();
  askFor(b, 18, {{"display.timeout", nullptr}});
  b.reported.step();
  EXPECT_EQ(0u, b.store.values.count("display.timeout")) << "an absent value is *unset it*";
  wantsAReport(b);
  const std::string object = keyObject(reportBytes(b), "display.timeout");
  EXPECT_FALSE(holds(object, "\"value\":"));
  EXPECT_TRUE(holds(object, "\"fallback\":\"0\"")) << "and the board runs on the fallback again";
}

TEST(AnAsk, TheSameIdAgainChangesNothing) {
  Board b;
  b.begin();
  askFor(b, 19, {{"log.level", "debug"}});
  b.reported.step();
  EXPECT_EQ("debug", b.held("log.level"));
  g_changed.clear();

  // The server hands over every ask that has not ended, at every heartbeat.
  b.store.values["log.level"] = "info";
  askFor(b, 19, {{"log.level", "debug"}});
  b.reported.step();
  EXPECT_EQ("info", b.held("log.level")) << "the same ask again is nothing new";
  EXPECT_TRUE(g_changed.empty());

  // A different id is a new ask, which the server only makes once the one before it has ended.
  askFor(b, 20, {{"log.level", "warn"}});
  b.reported.step();
  EXPECT_EQ("warn", b.held("log.level"));
}

TEST(AnAsk, LargerThanOneReplyCanCarryIsRefusedWhole) {
  Board b;
  b.begin();
  askFor(b, 21, {{"log.level", "debug"}, {"radio.sf", "9"}}, /*truncated=*/true);
  b.reported.step();
  EXPECT_TRUE(b.store.values.empty()) << "the keys that arrived are not the ask";
  long long id = 0;
  const std::string result = resultBytes(b, id);
  EXPECT_TRUE(holds(result, "\"outcome\":\"refused\"")) << result;
  EXPECT_TRUE(holds(result, "fewer keys")) << result;
  EXPECT_TRUE(holds(result, "\"key\":\"log.level\"")) << result;
}

TEST(AnAsk, AStoreThatRefusesAKeyRefusesTheAsk) {
  Board b;
  b.begin();
  b.store.refuse = "radio.sf";
  askFor(b, 22, {{"log.level", "debug"}, {"radio.sf", "9"}});
  b.reported.step();
  long long id = 0;
  const std::string result = resultBytes(b, id);
  EXPECT_TRUE(holds(result, "\"key\":\"radio.sf\"")) << result;
  EXPECT_TRUE(holds(result, "could not be stored")) << result;
  // A store that refused is not a check that failed, so what went in before it stands - and the
  // report that goes out next says what every key actually holds.
  EXPECT_EQ("debug", b.held("log.level"));
}

// ---- the result, and the heartbeat's member ---------------------------------------------------

TEST(TheResult, IsPostedUntilItIsTakenAndNotAfterTheOne404) {
  Board b;
  b.begin();
  askFor(b, 23, {{"log.level", "debug"}});
  b.reported.step();
  long long id = 0;
  EXPECT_FALSE(resultBytes(b, id).empty());
  b.reported.onSettingsResultPosted(23, false, false);
  EXPECT_FALSE(resultBytes(b, id).empty()) << "a post that did not go through waits for the next heartbeat";
  b.reported.onSettingsResultPosted(23, true, false);
  EXPECT_TRUE(resultBytes(b, id).empty());

  askFor(b, 24, {{"log.level", "warn"}});
  b.reported.step();
  b.reported.onSettingsResultPosted(24, false, true);
  EXPECT_TRUE(resultBytes(b, id).empty()) << "the one 404 is the other way a result stops being posted";
}

TEST(TheHeartbeat, CarriesTheRevisionAlwaysAndTheAsksIdOnlyWhileOneIsInHand) {
  Board b;
  b.begin();
  mm::HeartbeatSettings member;
  ASSERT_TRUE(b.reported.describeSettings(member));
  EXPECT_STREQ(b.reported.revision(), member.revision);
  EXPECT_FALSE(member.hasAsk);

  askFor(b, 25, {{"log.level", "debug"}});
  member = mm::HeartbeatSettings();
  ASSERT_TRUE(b.reported.describeSettings(member));
  EXPECT_TRUE(member.hasAsk) << "taken, and waiting for the loop";
  EXPECT_EQ(25, member.id);

  b.reported.step();
  member = mm::HeartbeatSettings();
  ASSERT_TRUE(b.reported.describeSettings(member));
  EXPECT_TRUE(member.hasAsk) << "answered, and the result has not been taken";
  b.reported.onSettingsResultPosted(25, true, false);
  member = mm::HeartbeatSettings();
  ASSERT_TRUE(b.reported.describeSettings(member));
  EXPECT_FALSE(member.hasAsk);
  EXPECT_FALSE(b.reported.inHand());
}

TEST(TheHeartbeat, WritesNoMemberAtAllWithoutAStore) {
  Reported alone;
  Reported::Seams none;
  alone.begin(none);
  mm::HeartbeatSettings member;
  EXPECT_FALSE(alone.describeSettings(member)) << "and such an exit node is never asked, and asked for no report";
  SettingsReport report;
  EXPECT_FALSE(alone.reportToPost(report));
}

// ---- a secret never travels back, and is in no log line (deliverables 6 and 7) ----------------

TEST(ASecret, IsSetByAnAskAndIsInNoLogLineAndNoReportAndNoResult) {
  fake::LogCapture::the().begin(mm::LogLevel::Debug);
  Board b;
  b.begin();
  askFor(b, 26, {{"mqtt1.password", kMarked}, {"mqtt1.preset", "custom"}});
  b.reported.step();
  EXPECT_EQ(kMarked, b.held("mqtt1.password")) << "it was stored, which is the whole point of write-only";

  long long id = 0;
  const std::string result = resultBytes(b, id);
  wantsAReport(b);
  const std::string report = reportBytes(b);
  Lines status;
  b.reported.report(status);

  const std::string log = fake::LogCapture::the().text();
  EXPECT_FALSE(holds(log, kMarked)) << log;
  EXPECT_FALSE(holds(result, kMarked)) << result;
  EXPECT_FALSE(holds(report, kMarked)) << report;
  EXPECT_FALSE(holds(status.all, kMarked)) << status.all;
  // The log says which keys, by name, which is what a person at the window needs.
  EXPECT_TRUE(holds(log, "mqtt1.password")) << log;
  EXPECT_TRUE(holds(log, "set from meshmaster.dk")) << log;
  mm::logSetSink(nullptr);
}

// ---- what the console shows (deliverable 6) ---------------------------------------------------

TEST(TheConsole, StatusSaysTheRevisionAndWhenSettingsWereLastSetFromTheServerAndWhichKeys) {
  Board b;
  b.begin();
  Lines before;
  b.reported.report(before);
  EXPECT_TRUE(holds(before.all, std::string("revision ") + b.reported.revision())) << before.all;
  EXPECT_TRUE(holds(before.all, "31 keys reported")) << before.all;
  EXPECT_TRUE(holds(before.all, "nothing has been set from meshmaster.dk")) << before.all;

  g_now = 1764763293;  // 2026-12-03 12:01:33 UTC
  askFor(b, 27, {{"display.timeout", "600"}, {"mqtt1.password", kMarked}});
  b.reported.step();
  Lines after;
  b.reported.report(after);
  EXPECT_TRUE(holds(after.all, "at 12:01:33")) << after.all;
  EXPECT_TRUE(holds(after.all, "2 key(s), display.timeout, mqtt1.password")) << after.all;
  EXPECT_FALSE(holds(after.all, kMarked)) << "a secret by its name only";
  EXPECT_TRUE(holds(after.all, "the ask 27 was applied and the result has not been taken yet")) << after.all;

  b.reported.onSettingsResultPosted(27, true, false);
  Lines settled;
  b.reported.report(settled);
  EXPECT_FALSE(holds(settled.all, "has not been taken")) << settled.all;
}

TEST(TheConsole, StatusQuotesTheLastRefusalAsThePageWillShowIt) {
  Board b;
  b.begin();
  askFor(b, 28, {{"radio.sf", "99"}});
  b.reported.step();
  Lines lines;
  b.reported.report(lines);
  EXPECT_TRUE(holds(lines.all, "radio.sf: out of range, 5..12")) << lines.all;
}

// ---- lat and lon, which phase 1.24 added (deliverable 7) --------------------------------------

TEST(ThePosition, IsTwoMoreKeysOfTheTableAndIsSetFromTheServerLikeAnyOther) {
  Board b;
  b.begin();
  const KeyDef* lat = mm::findKey("lat");
  const KeyDef* lon = mm::findKey("lon");
  ASSERT_NE(nullptr, lat);
  ASSERT_NE(nullptr, lon);
  EXPECT_TRUE(mm::isReported(*lat));
  EXPECT_TRUE(mm::isReported(*lon));
  EXPECT_STREQ("decimal", mm::contractKind(*lat));

  askFor(b, 29, {{"lat", "56.162939"}, {"lon", "10.203921"}});
  b.reported.step();
  EXPECT_EQ("56.162939", b.held("lat"));
  EXPECT_EQ("10.203921", b.held("lon"));
  wantsAReport(b);
  const std::string report = reportBytes(b);
  EXPECT_TRUE(holds(keyObject(report, "lat"), "\"min\":-90,\"max\":90")) << keyObject(report, "lat");
  EXPECT_TRUE(holds(keyObject(report, "lon"), "\"min\":-180,\"max\":180")) << keyObject(report, "lon");
}

// ---- the reply buffer an ask of this table needs ----------------------------------------------

TEST(TheReplyBuffer, HoldsTheLongestReplyThisBoardCanBeSent) {
  // meshmaster.dk may carry an ask in a heartbeat's reply, and an ask names keys of this board's
  // own table. A reply that does not fit the buffer is a heartbeat that failed - and an exit node
  // whose heartbeat fails reads as offline over a member the server is free not to send - so the
  // buffer is sized for the longest reply this board can be sent. This is that arithmetic, over
  // the table rather than over a comment.
  size_t ask = std::strlen("{\"id\":9223372036854775807,\"set\":[]}");
  size_t text = 0;
  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* k = mm::reportedKeyAt(i);
    ASSERT_NE(nullptr, k);
    // What meshmaster.dk will accept as a value for this key: the two lengths it was told for a
    // text kind or a secret, a closed list's longest word, and for a number **the contract's own
    // 192** - the server checks that a number is a number within the bounds and not how long its
    // text is (its `WhyItDoesNotFit`).
    size_t value = mm::kMaxSettingValueLen;
    size_t escaped = value;  // a number has no character JSON would escape
    if (mm::keyHasLengths(*k)) {
      value = k->maxLen;
      escaped = 2 * value;  // a quote or a backslash in every character of it
    }
    int choices = 0;
    if (const char* const* words = mm::keyChoices(*k, choices)) {
      value = 0;
      for (int c = 0; c < choices; c++) value = std::max(value, std::strlen(words[c]));
      escaped = value;
    }
    if (std::strcmp(mm::contractKind(*k), "onOff") == 0) value = escaped = 3;
    ask += std::strlen("{\"key\":\"\",\"value\":\"\"},") + std::strlen(k->name) + escaped;
    text += std::strlen(k->name) + 1 + value + 1;
  }
  // The rest of a reply: the server's time, the budget, the poll interval, `jobsWaiting`, an
  // update's ask at its own bounds and the `settings` member around the ask.
  const size_t rest = 512;
  EXPECT_LE(ask + rest, mm::settings::kHeartbeatReplyCap) << "an ask of this table is " << ask << " characters";
  EXPECT_LE(mm::settings::kHeartbeatReplyCap, ask + rest + 2048)
      << "the buffer is guessed rather than sized from the table: an ask is " << ask;
  // And the library carries 2 048 bytes of names and values of one ask
  // (`mm::SettingsAskKeys::kTextCap`), so the longest ask this table can be sent is handed over
  // truncated and refused whole - which is *all of it or none* and is why the figure above is the
  // server's bound and not the library's.
  EXPECT_GT(text, SettingsAskKeys::kTextCap) << "the longest ask fits the library's store after all: " << text;
  // A plausible ask of every key - a real number for a number - fits it with room to spare.
  size_t plausible = 0;
  for (int i = 0; i < mm::reportedKeyCount(); i++) {
    const KeyDef* k = mm::reportedKeyAt(i);
    plausible += std::strlen(k->name) + 1 + (mm::keyHasLengths(*k) ? k->maxLen : 12u) + 1;
  }
  EXPECT_LT(plausible, SettingsAskKeys::kTextCap) << "a plausible ask of every key is " << plausible;
}

// PlatformIO's googletest integration links no gtest_main, so every test file brings its own.
int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
