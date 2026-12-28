// The contract is the .NET agent's (tasks/phase-1/02): what this firmware POSTs to
// /agent/v1/heartbeat and /agent/v1/observations is held against
// tests/fixtures/contracts/AgentHeartbeat.json, AgentHeartbeatNoWake.json and
// ObservationBatch.json **byte for byte**, for the inputs MeshMaster.Contracts' own round-trip
// tests wrote those fixtures from. A difference is a bug in the firmware, not a second dialect.
//
// Four heartbeat fixtures, because the record has four shapes an exit node really sends: the
// one that proposes a check-in interval and a wake cap, the one that proposes neither - which is
// what this board sends - and, since meshmaster.dk's task p4.17-140 and this repository's task
// p1.7-28, the one that also carries the `observer` object, which is what this board sends once
// a slot of the community's MQTT maps is configured on its console (D-46). The fourth is the
// `flood` object of meshmaster.dk's task p4.20-151 and this repository's task p1.8-32 (D-47),
// which every board that has a flood scope sends. The second is a file of meshmaster.dk's since
// its task p4.15-131; before it, this suite held that shape by cutting the first file's bytes
// (task p1.6-24).
//
// ObservationBatch had no fixture until meshmaster.dk's task p4.3-71 wrote one, and this test
// held the batch to the record in src/MeshMaster.Contracts/Envelopes.cs instead. The file is
// here now and the inline expectation is gone: what is left inline is the cases the sample does
// not carry - a direct neighbour, an empty batch, a name from a stranger and a position with six
// decimals west of Greenwich.

#include <gtest/gtest.h>

#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <agent/AgentLoop.h>
#include <agent/Envelopes.h>
#include <agent/JobEnvelopes.h>
#include <agent/ServerPolicy.h>
#include "version.h"

#ifndef FIXTURES_DIR
#error "FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

std::string readOne(const std::string& dir, const char* name) {
  std::ifstream in(dir + "/" + name, std::ios::binary);
  std::ostringstream all;
  all << in.rdbuf();
  std::string text = all.str();
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
  return text;
}

std::string readFixture(const char* name) { return readOne(FIXTURES_DIR, name); }

// The fourteen types of API §3, in the order MeshMaster.Contracts' JobTypes.All gives them -
// which is the order the fixture carries. Since task 05 that is the firmware's own list,
// kJobTypes: the heartbeat advertises every type, and this test holds the bytes it sends to the
// fixture. When meshmaster.dk adds a job type the fixture moves, and so must the list.
const char* const* const kAllJobTypes = mm::kJobTypes;

// **The firmware is one type ahead of the copied fixtures** (task p1.29-86). `route.flood` is in
// this firmware's list and in no heartbeat fixture: meshmaster.dk's task p4.58-282 landed the job
// type and its payload, and left the heartbeat samples at thirteen types on purpose (the fixtures'
// README there; read at `9282960`, task p1.39-106). A copied fixture is **never edited here** - its
// SHA-256 is in MANIFEST.txt and CI checks it - so the expectation is the fixture's own bytes with
// the one type appended to that array and **nothing else touched**: every other byte of every
// heartbeat is still held to the contract. The day those samples carry the fourteenth type, this
// helper goes and the comparison is the file again.
//
// A heartbeat fixture whose `jobTypes` is empty - `AgentHeartbeatNoKey.json`, the unit with no
// radio identity - has no list to add to and comes back unchanged.
std::string heartbeatFixture(const char* name) {
  std::string text = readFixture(name);
  const std::string last = "\"reboot\"]";
  const size_t at = text.find(last);
  if (at == std::string::npos) return text;
  return text.replace(at, last.size(), "\"reboot\",\"route.flood\"]");
}

std::string heartbeatJson(const mm::Heartbeat& hb) {
  char out[2048];
  const size_t n = mm::writeHeartbeat(hb, out, sizeof out);
  EXPECT_GT(n, 0u);
  EXPECT_EQ(n, std::strlen(out));
  return std::string(out, n);
}

}  // namespace

// ---- the heartbeat, against the .NET bytes ---------------------------------------------------

// The sample MeshMaster.Contracts' ContractsTests builds the fixture from, field for field. Since
// meshmaster.dk's task p4.14-120 that sample is an agent that **proposes** its own check-in
// interval and a cap for its wake (EXIT-NODES §6), so the two optional fields are set here; the
// test below holds the other half, which is this firmware's: an agent that proposes neither
// writes the fixture's bytes without them.
mm::Heartbeat theFixturesSample(const mm::ErrorCounter* errors, int errorCount) {
  mm::Heartbeat hb;
  hb.agentVersion = "0.3.1";
  hb.transport = "onboard";
  hb.at = 1790172000u;  // 2026-09-23T14:00:00Z
  hb.companionPublicKey = "a1b2";
  hb.companionFirmware = "v1.17.1";
  hb.hasRadio = true;
  hb.radio = {869.618, 62.5, 8, 8};
  hb.hasJobTypes = true;
  hb.jobTypes = kAllJobTypes;
  hb.jobTypeCount = mm::kJobTypeCount;
  hb.hasBudget = true;
  hb.budget.maxTransactionsPerMinute = 2;  // AgentBudget.Default
  hb.budget.minGapSeconds = 20;
  hb.companionConnected = true;
  hb.queueDepth = 0;
  hb.errors = errors;
  hb.errorCount = errorCount;
  hb.board = "heltec_v3";
  return hb;
}

TEST(Heartbeat, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(fixture.empty()) << "tests/fixtures/contracts/AgentHeartbeat.json is missing - run tools/sync-fixtures.ps1";

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;

  EXPECT_EQ(fixture, heartbeatJson(hb));
}

// The Heltec proposes nothing: it runs `AgentLoop::loop()` with WiFi up and is back in thirty
// seconds, so neither field is written and its heartbeat is byte for byte what it was before
// meshmaster.dk's task p4.14-120 - which is that task's own promise ("an agent that sends
// neither is byte-for-byte as before") held from this end. Until task p1.6-24 the expectation
// was `AgentHeartbeat.json` **cut** at `,\"nextCheckInS\":`, which was anchored to the record's
// field order and would have said nothing if that order moved; meshmaster.dk's task p4.15-131
// wrote the absent shape as a file of its own, so the expectation is now a whole fixture and
// no test here cuts one.
TEST(Heartbeat, AnAgentThatProposesNothingWritesTheOtherHeartbeatFixture) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty())
      << "tests/fixtures/contracts/AgentHeartbeatNoWake.json is missing - run tools/sync-fixtures.ps1";

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  const mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_FALSE(hb.hasNextCheckInS) << "the default is to propose nothing";
  EXPECT_FALSE(hb.hasMaxTransactionsThisWake);
  EXPECT_EQ(noWake, heartbeatJson(hb));

  // And the two files are the one sample: the same heartbeat, with and without the two wake
  // fields. Held here so that a change to either in meshmaster.dk fails this test rather than
  // quietly leaving the two tests measuring two different agents.
  const std::string withWake = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(withWake.empty());
  ASSERT_FALSE(noWake.empty());
  EXPECT_EQ(noWake.substr(0, noWake.size() - 1), withWake.substr(0, noWake.size() - 1))
      << "the two heartbeat fixtures are no longer the same sample";
  EXPECT_EQ(withWake.substr(noWake.size() - 1), ",\"nextCheckInS\":3600,\"maxTransactionsThisWake\":12}")
      << "the two wake fields are not what AgentHeartbeat.json adds to it";
}

// One without the other: both are optional members on their own, and a proposal with no cap is
// what a unit on a full battery sends.
TEST(Heartbeat, EitherOfTheTwoWakeFieldsGoesOnItsOwn) {
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 900;
  const std::string interval = heartbeatJson(hb);
  EXPECT_NE(interval.find("\"board\":\"heltec_v3\",\"nextCheckInS\":900}"), std::string::npos) << interval;
  EXPECT_EQ(interval.find("maxTransactionsThisWake"), std::string::npos) << interval;

  hb.hasNextCheckInS = false;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 6;
  const std::string cap = heartbeatJson(hb);
  EXPECT_NE(cap.find("\"board\":\"heltec_v3\",\"maxTransactionsThisWake\":6}"), std::string::npos) << cap;
  EXPECT_EQ(cap.find("nextCheckInS"), std::string::npos) << cap;
}

// ---- the observer (task p1.7-28; meshmaster.dk's D-46 and its task p4.17-140) -----------------

// The two slots of the fixture's own sample, as the provider of an exit node that is also an
// observer fills them: slot 1 connected, slot 2 backing off with the broker's reason.
const char kSlot2LastError[] = "the broker refused the sign-in";

std::array<mm::HeartbeatObserverSlot, 2> theFixturesSlots() {
  std::array<mm::HeartbeatObserverSlot, 2> slots{};
  slots[0].slot = 1;
  slots[0].preset = "meshview";
  slots[0].host = "wss://mqtt.meshview.dk:443/mqtt";
  slots[0].state = "connected";
  slots[0].since = 1790171882u;  // 2026-09-23T13:58:02Z
  slots[0].published = 1420;
  slots[0].dropped = 3;
  slots[1].slot = 2;
  slots[1].preset = "meshmapper";
  slots[1].host = "wss://mqtt.meshmapper.net:443/mqtt";
  slots[1].state = "backing-off";
  slots[1].since = 1790171981u;  // 2026-09-23T13:59:41Z
  slots[1].published = 980;
  slots[1].dropped = 17;
  slots[1].lastError = kSlot2LastError;
  return slots;
}

TEST(Observer, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = heartbeatFixture("AgentHeartbeatObserver.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/AgentHeartbeatObserver.json is missing - run tools/sync-fixtures.ps1";

  const std::array<mm::HeartbeatObserverSlot, 2> slots = theFixturesSlots();
  mm::HeartbeatObserver observer;
  observer.iata = "AAR";
  observer.hasSlots = true;
  observer.slots = slots.data();
  observer.slotCount = static_cast<int>(slots.size());

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  hb.observer = &observer;

  EXPECT_EQ(fixture, heartbeatJson(hb));

  // And the fixtures are one sample: the observer file is AgentHeartbeat.json with the object
  // appended, which is what the fixtures' own README says the nested pairs are. Held here so
  // that a change to either in meshmaster.dk fails this test rather than quietly leaving the
  // two tests measuring two different agents.
  const std::string withWake = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(withWake.empty());
  EXPECT_EQ(withWake.substr(0, withWake.size() - 1), fixture.substr(0, withWake.size() - 1))
      << "AgentHeartbeatObserver.json is no longer AgentHeartbeat.json plus the observer";

  // The object on its own and the second of its slots are files of their own, and the heartbeat
  // holds both verbatim: the slot is inside the observer and the observer is inside the
  // heartbeat (tests/fixtures/contracts/README.md).
  const std::string object = readFixture("AgentObserver.json");
  const std::string slot = readFixture("AgentObserverSlot.json");
  ASSERT_FALSE(object.empty());
  ASSERT_FALSE(slot.empty());
  EXPECT_NE(std::string::npos, fixture.find(object)) << "the heartbeat does not hold AgentObserver.json";
  EXPECT_NE(std::string::npos, object.find(slot)) << "AgentObserver.json does not hold AgentObserverSlot.json";
}

// The one that matters for every exit node that is not an observer, which is all of them until
// an owner types a preset: **no provider, no member, and the body does not move by a byte**.
TEST(Observer, AnAgentWithNoObserverWritesTheHeartbeatItWroteBefore) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty());

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  const mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_EQ(nullptr, hb.observer) << "the default is to carry no observer";
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(noWake, json);
  EXPECT_EQ(std::string::npos, json.find("observer"));
}

// ---- the flood scope (task p1.8-32; meshmaster.dk's D-47 and its task p4.20-151) --------------

// `AgentHeartbeatFlood.json` is AgentHeartbeat.json with the `flood` object appended, as the
// observer file is with its own: the same sample, carrying the scope, whether the unscoped retry
// is on, and the three counts of flooded transactions.
TEST(Flood, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = heartbeatFixture("AgentHeartbeatFlood.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/AgentHeartbeatFlood.json is missing - run tools/sync-fixtures.ps1";

  mm::HeartbeatFlood flood;
  flood.scope = "dk";
  flood.unscopedRetry = true;
  flood.answeredScoped = 41;
  flood.answeredUnscoped = 3;
  flood.unanswered = 2;

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  hb.flood = &flood;

  EXPECT_EQ(fixture, heartbeatJson(hb));

  // The same sample, and the object on its own is a file of its own which the heartbeat holds
  // verbatim (tests/fixtures/contracts/README.md).
  const std::string withWake = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(withWake.empty());
  EXPECT_EQ(withWake.substr(0, withWake.size() - 1), fixture.substr(0, withWake.size() - 1))
      << "AgentHeartbeatFlood.json is no longer AgentHeartbeat.json plus the flood object";
  const std::string object = readFixture("AgentFlood.json");
  ASSERT_FALSE(object.empty());
  EXPECT_NE(std::string::npos, fixture.find(object)) << "the heartbeat does not hold AgentFlood.json";
}

// The one that matters for every exit node built before the field existed: **no scope reported,
// no member, and the body does not move by a byte**.
TEST(Flood, AnAgentThatSaysNothingAboutScopeWritesTheHeartbeatItWroteBefore) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty());

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  const mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_EQ(nullptr, hb.flood) << "the default is to carry no flood object";
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(noWake, json);
  // The member, not the word: since task p1.29-86 the job types advertise `route.flood`, so the
  // six letters are in every heartbeat this firmware writes and the object's key is what says
  // whether a flood record went out.
  EXPECT_EQ(std::string::npos, json.find("\"flood\":"));
}

// `scope` is the one optional member: null is *the companion's own*, which on the wire is the
// absence of the member inside an object that is present. The bool and the three counts are the
// record's non-nullable members and are written whatever they are.
TEST(Flood, ANullScopeIsTheAbsenceOfTheMemberAndNotAnEmptyString) {
  mm::HeartbeatFlood flood;  // scope nullptr, retry off, every count 0
  mm::Heartbeat hb;
  hb.agentVersion = "v";
  hb.at = 0;
  hb.hasJobTypes = false;
  hb.hasBudget = false;
  hb.flood = &flood;
  const std::string json = heartbeatJson(hb);
  EXPECT_NE(std::string::npos,
            json.find("\"flood\":{\"unscopedRetry\":false,\"answeredScoped\":0,\"answeredUnscoped\":0,"
                      "\"unanswered\":0}}"))
      << json;
  // `unscopedRetry` holds the letters of "scope", so the member and not the word.
  EXPECT_EQ(std::string::npos, json.find("\"scope\""));

  flood.scope = "*";
  const std::string unscoped = heartbeatJson(hb);
  EXPECT_NE(std::string::npos, unscoped.find("\"flood\":{\"scope\":\"*\",\"unscopedRetry\":false")) << unscoped;
}

// A slot that is off names neither preset nor broker and has no clock behind it, so four of the
// eight members are absent - and `published` and `dropped` are not, because the record's are a
// non-nullable `long` and System.Text.Json writes a zero.
TEST(Observer, ASlotThatIsOffCarriesItsStateAndItsTwoCountsAndNothingElse) {
  mm::HeartbeatObserverSlot slots[1];
  slots[0].slot = 2;
  slots[0].state = "off";
  mm::HeartbeatObserver observer;
  observer.hasSlots = true;
  observer.slots = slots;
  observer.slotCount = 1;

  mm::Heartbeat hb;
  hb.agentVersion = "v";
  hb.at = 0;
  hb.hasJobTypes = false;
  hb.hasBudget = false;
  hb.observer = &observer;
  const std::string json = heartbeatJson(hb);
  EXPECT_NE(std::string::npos,
            json.find("\"observer\":{\"slots\":[{\"slot\":2,\"state\":\"off\",\"published\":0,\"dropped\":0}]}}"))
      << json;
  EXPECT_EQ(std::string::npos, json.find("preset"));
  EXPECT_EQ(std::string::npos, json.find("host"));
  EXPECT_EQ(std::string::npos, json.find("since"));
  EXPECT_EQ(std::string::npos, json.find("lastError"));
  EXPECT_EQ(std::string::npos, json.find("iata"));
}

// `slots` absent is not `slots: []`, the distinction every optional list in this file keeps: a
// region and no slot array is a legal object, and so is an empty array.
TEST(Observer, AnEmptySlotListIsNotTheSameAsNoSlotList) {
  mm::HeartbeatObserver observer;
  observer.iata = "CPH";
  mm::Heartbeat hb;
  hb.agentVersion = "v";
  hb.at = 0;
  hb.hasJobTypes = false;
  hb.hasBudget = false;
  hb.observer = &observer;
  EXPECT_NE(std::string::npos, heartbeatJson(hb).find("\"observer\":{\"iata\":\"CPH\"}}"));

  observer.hasSlots = true;
  observer.slotCount = 0;
  EXPECT_NE(std::string::npos, heartbeatJson(hb).find("\"observer\":{\"iata\":\"CPH\",\"slots\":[]}}"));
}

// A broker's refusal is text from somebody else's server, and it goes through the same escaper
// every other string of this writer does - the rail of task p1.7-25, held on the newest field.
TEST(Observer, ABrokersReasonIsEscapedAndNeverBreaksTheBody) {
  mm::HeartbeatObserverSlot slots[1];
  slots[0].slot = 1;
  slots[0].state = "backing-off";
  slots[0].lastError = "it said \"no\"\t\xff";
  mm::HeartbeatObserver observer;
  observer.hasSlots = true;
  observer.slots = slots;
  observer.slotCount = 1;
  mm::Heartbeat hb;
  hb.agentVersion = "v";
  hb.at = 0;
  hb.hasJobTypes = false;
  hb.hasBudget = false;
  hb.observer = &observer;
  EXPECT_NE(std::string::npos, heartbeatJson(hb).find("\"lastError\":\"it said \\\"no\\\"\\t\\uFFFD\""));
}

// The observer's own slot states, as this firmware spells them and as the server's
// `AgentObserverStates` holds them. The contract is the fixture; this is the other half of it -
// the two state words that file carries, so that a state renamed on this board without a word
// to meshmaster.dk fails here rather than on a page.
TEST(Observer, TheFixturesStateWordsAreTheOnesThisFirmwareWrites) {
  const std::string fixture = heartbeatFixture("AgentHeartbeatObserver.json");
  ASSERT_FALSE(fixture.empty());
  for (const char* state : {"connected", "backing-off"}) {
    EXPECT_NE(std::string::npos, fixture.find(std::string("\"state\":\"") + state + "\""))
        << "the fixture no longer carries the state word " << state;
  }
  const mm::HeartbeatObserverSlot slot;
  EXPECT_STREQ("off", slot.state) << "the default is the word a slot that is not configured carries";
}

TEST(Heartbeat, WhatThisFirmwareActuallySendsHasNoJobTypesAndFourCounters) {
  const mm::ErrorCounter errors[] = {
      {"overheard", 41}, {"wifiReconnects", 2}, {"httpFailures", 0}, {"observationsDropped", 7}};
  mm::Heartbeat hb;
  hb.agentVersion = "0.0.0-dev";
  hb.at = 1790172000u;
  hb.companionPublicKey = "7f3a9c02e1b44d9a0f6c2b7d8e9a1c3f5d7b9e0a2c4e6f8a0b1c2d3e4f5a6b7c";
  hb.companionFirmware = "companion-v1.17.1";
  hb.hasRadio = true;
  hb.radio = {869.618, 62.5, 8, 8};
  hb.hasJobTypes = true;
  hb.jobTypeCount = 0;  // nothing can be claimed until task 03
  hb.budget.maxTransactionsPerMinute = 2;
  hb.budget.minGapSeconds = 20;
  hb.companionConnected = true;
  hb.errors = errors;
  hb.errorCount = 4;
  hb.board = "heltec_v3";

  EXPECT_EQ(
      "{\"agentVersion\":\"0.0.0-dev\",\"transport\":\"onboard\",\"at\":\"2026-09-23T14:00:00Z\","
      "\"companionPublicKey\":\"7f3a9c02e1b44d9a0f6c2b7d8e9a1c3f5d7b9e0a2c4e6f8a0b1c2d3e4f5a6b7c\","
      "\"companionFirmware\":\"companion-v1.17.1\",\"radio\":{\"freqMHz\":869.618,\"bwKHz\":62.5,\"sf\":8,\"cr\":8},"
      "\"jobTypes\":[],\"budget\":{\"maxTransactionsPerMinute\":2,\"minGapSeconds\":20},"
      "\"companionConnected\":true,\"queueDepth\":0,"
      "\"errors\":{\"overheard\":41,\"wifiReconnects\":2,\"httpFailures\":0,\"observationsDropped\":7},"
      "\"board\":\"heltec_v3\"}",
      heartbeatJson(hb));
}

// **The two counters of task p1.32-94, and the heartbeat without them.** The library keeps six
// counters itself (`mm::kHeartbeatCounters`); a consumer that keeps more hands them over through
// `IExtraCounters` and the loop writes them after the six, inside the same `errors` object. The
// acceptance criterion is the first half of this case: a consumer that gives none sends the
// heartbeat it sent before, **byte for byte** - which is held here by building the body both
// ways and comparing the two strings with nothing but the two members between them.
TEST(Heartbeat, TheObserversTwoCountersGoAfterTheSixAndAConsumerWithNoneSendsWhatItAlwaysSent) {
  EXPECT_EQ(6, mm::kHeartbeatCounters);
  const mm::ErrorCounter six[] = {{"overheard", 41},          {"wifiReconnects", 2}, {"httpFailures", 0},
                                  {"observationsDropped", 7}, {"resultsDropped", 0}, {"reboots", 1}};
  mm::Heartbeat hb;
  hb.agentVersion = "0.0.0-dev";
  hb.at = 1790172000u;
  hb.budget.maxTransactionsPerMinute = 2;
  hb.budget.minGapSeconds = 20;
  hb.board = "heltec_v3";
  hb.errors = six;
  hb.errorCount = mm::kHeartbeatCounters;
  const std::string without = heartbeatJson(hb);
  const char* const sixJson =
      "\"errors\":{\"overheard\":41,\"wifiReconnects\":2,\"httpFailures\":0,\"observationsDropped\":7,"
      "\"resultsDropped\":0,\"reboots\":1}";
  ASSERT_NE(std::string::npos, without.find(sixJson)) << without;

  mm::ErrorCounter eight[mm::kHeartbeatCounters + mm::kExtraCounterCap] = {};
  for (int i = 0; i < mm::kHeartbeatCounters; i++) eight[i] = six[i];
  eight[6] = {"observerGaveWay", 2};
  eight[7] = {"observerErrors", 11};
  hb.errors = eight;
  hb.errorCount = mm::kHeartbeatCounters + 2;
  const std::string with = heartbeatJson(hb);

  // The same body, with the two members at the end of `errors` and nothing else moved.
  std::string expected = without;
  expected.replace(expected.find(sixJson), std::strlen(sixJson),
                   "\"errors\":{\"overheard\":41,\"wifiReconnects\":2,\"httpFailures\":0,\"observationsDropped\":7,"
                   "\"resultsDropped\":0,\"reboots\":1,\"observerGaveWay\":2,\"observerErrors\":11}");
  EXPECT_EQ(expected, with);
}

TEST(Heartbeat, ANullFieldIsLeftOutAndAnEmptyArrayIsNot) {
  mm::Heartbeat hb;
  hb.agentVersion = "0.0.0-dev";
  hb.at = 1790172000u;
  hb.budget.maxTransactionsPerMinute = 2;
  hb.budget.minGapSeconds = 20;
  // No identity yet: no companion key, no firmware, no radio block, no board, no counters.
  hb.board = nullptr;
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(std::string::npos, json.find("companionPublicKey"));
  EXPECT_EQ(std::string::npos, json.find("companionFirmware"));
  EXPECT_EQ(std::string::npos, json.find("\"radio\""));
  EXPECT_EQ(std::string::npos, json.find("\"errors\""));
  EXPECT_EQ(std::string::npos, json.find("\"board\""));
  EXPECT_NE(std::string::npos, json.find("\"jobTypes\":[]"));
  EXPECT_NE(std::string::npos, json.find("\"companionConnected\":false"));
}

TEST(Heartbeat, TheFirmwareStringIsTheTwoFieldsTheHeartbeatSends) {
  // `status` prints "meshmaster-agent <agentVersion> on MeshCore <companionFirmware>", and the
  // heartbeat sends the two halves: the bench reads one and the server's page shows the other.
  const std::string composed =
      std::string("meshmaster-agent ") + meshmaster_agent_version() + " on MeshCore " + mm::meshcoreTag();
  EXPECT_EQ(composed, std::string(mm::firmwareString()));
}

// A consumer says what it is (task p1.6-23). The unit of D-45 is transport `native`, and the
// fixture with that one word changed is what it sends; nothing else of the body moves with the
// word. Anchored on the fixture, as the two tests above are.
TEST(Heartbeat, AConsumerThatSaysNativeWritesTheFixtureWithThatOneWordChanged) {
  const std::string fixture = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(fixture.empty());
  const std::string theirs = "\"transport\":\"onboard\"";
  const size_t at = fixture.find(theirs);
  ASSERT_NE(at, std::string::npos) << "the fixture no longer says onboard: " << fixture;
  const std::string asNative = fixture.substr(0, at) + "\"transport\":\"native\"" + fixture.substr(at + theirs.size());

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.transport = "native";
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  EXPECT_EQ(asNative, heartbeatJson(hb));
}

// The word a consumer that says nothing sends is the one the contract fixtures carry - read out
// of every fixture that has a `transport` member, so that the default is held to meshmaster.dk's
// own bytes and not to a word typed here. Two words are in those files since the sync of task
// p1.7-28: `onboard` (AgentHeartbeat.json, AgentConfig.json) and `native`
// (AgentHeartbeatNoKey.json, the Walter's unit-with-no-radio-identity sample). The whole of the
// server's vocabulary is a file of its own now - AgentTransportList.json, `transports`, which
// this test does not read because it is a list and not a message - and the library still holds
// no copy of it and validates nothing: a word the server does not know is its to refuse.
TEST(Heartbeat, TheDefaultTransportIsTheWordTheContractFixturesCarry) {
  std::set<std::string> words;
  for (const auto& entry : std::filesystem::directory_iterator(FIXTURES_DIR)) {
    if (entry.path().extension() != ".json") continue;
    const std::string text = readFixture(entry.path().filename().string().c_str());
    const std::string key = "\"transport\":\"";
    for (size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + 1)) {
      const size_t from = at + key.size();
      const size_t to = text.find('"', from);
      if (to != std::string::npos) words.insert(text.substr(from, to - from));
    }
  }
  ASSERT_FALSE(words.empty()) << "no contract fixture carries a transport member any more";

  const mm::HeartbeatIdentity identity;  // as a consumer that fills nothing of it leaves it
  EXPECT_EQ(1u, words.count(identity.transport)) << "the identity's default is not a fixture's word: " << identity.transport;
  const mm::Heartbeat hb;
  EXPECT_EQ(1u, words.count(hb.transport)) << "the envelope's default is not a fixture's word: " << hb.transport;
  EXPECT_STREQ(identity.transport, hb.transport) << "the two defaults are one word";
}

TEST(Heartbeat, ABodyThatDoesNotFitIsRefusedRatherThanCut) {
  mm::Heartbeat hb;
  hb.agentVersion = "0.0.0-dev";
  hb.at = 1790172000u;
  char tiny[32];
  EXPECT_EQ(0u, mm::writeHeartbeat(hb, tiny, sizeof tiny));
}

// ---- the numbers ------------------------------------------------------------------------------

TEST(Numbers, ADoubleIsTheShortestDecimalThatReadsBackAsItself) {
  mm::Heartbeat hb;
  hb.agentVersion = "v";
  hb.at = 0;
  hb.hasBudget = false;
  hb.hasJobTypes = false;
  hb.hasRadio = true;
  hb.radio = {869.618, 62.5, 12, 5};
  EXPECT_NE(std::string::npos, heartbeatJson(hb).find("\"freqMHz\":869.618,\"bwKHz\":62.5,\"sf\":12,\"cr\":5"));

  hb.radio = {433.0, 250.0, 7, 8};
  EXPECT_NE(std::string::npos, heartbeatJson(hb).find("\"freqMHz\":433,\"bwKHz\":250"));
}

// ---- the observation batch ---------------------------------------------------------------------

TEST(Observations, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = readFixture("ObservationBatch.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/ObservationBatch.json is missing - run tools/sync-fixtures.ps1";

  // The sample MeshMaster.Contracts' ContractsTests builds the fixture from, field for field.
  const char* hops[] = {"a1", "7f"};
  mm::ObservationItem item;
  item.at = 1789725492u;  // 2026-09-18T09:58:12Z
  item.kind = "advert";
  item.publicKey = "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90";
  item.hasPath = true;
  item.path = hops;
  item.pathCount = 2;
  item.hasHops = true;
  item.hops = 2;
  item.hasSnr = true;
  item.snr = 6.25;
  item.hasRssi = true;
  item.rssi = -97;
  item.hasFields = true;
  item.fields.name = "Grenaa Chimney #1";
  item.fields.hasPosition = true;
  item.fields.latE6 = 56410000;
  item.fields.lonE6 = 10880000;
  item.fields.role = "repeater";
  item.fields.hasFlags = true;
  item.fields.flags = 3;

  char out[1024];
  const size_t n = mm::writeObservationBatch("e7c2", &item, 1, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(fixture, std::string(out, n));

  // The batch holds exactly the advert of Observation.json - the fixtures' own README says the
  // nested pair is one object - so the item written above is that file's bytes too.
  const std::string one = readFixture("Observation.json");
  ASSERT_FALSE(one.empty());
  EXPECT_NE(std::string::npos, fixture.find(one)) << "ObservationBatch.json does not hold Observation.json";
}

TEST(Observations, APositionIsThePlainDecimalOfTheAdvertsMicrodegrees) {
  // The fixture's own position is two decimals and north-east of Greenwich; an advert can carry
  // six and a western longitude, and neither goes through a double on the way out.
  mm::ObservationItem item;
  item.at = 1790172000u;
  item.publicKey = "a1b2c3d4";
  item.hasFields = true;
  item.fields.hasPosition = true;
  item.fields.latE6 = 56416666;
  item.fields.lonE6 = -10876500;
  char out[256];
  const size_t n = mm::writeObservationBatch("obs-1", &item, 1, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_NE(std::string::npos, std::string(out, n).find("\"lat\":56.416666,\"lon\":-10.8765"));
}

TEST(Observations, ADirectNeighbourHasAnEmptyPathAndZeroHops) {
  mm::ObservationItem item;
  item.at = 1790172000u;
  item.publicKey = "a1";
  item.hasPath = true;
  item.pathCount = 0;
  item.hasHops = true;
  item.hops = 0;
  char out[256];
  const size_t n = mm::writeObservationBatch("obs-1", &item, 1, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_NE(std::string::npos, std::string(out, n).find("\"path\":[],\"hops\":0"));
  EXPECT_EQ(std::string::npos, std::string(out, n).find("\"fields\""));
  EXPECT_EQ(std::string::npos, std::string(out, n).find("\"snr\""));
}

TEST(Observations, AnEmptyBatchIsStillAWellFormedBody) {
  char out[64];
  const size_t n = mm::writeObservationBatch("obs-1", nullptr, 0, out, sizeof out);
  EXPECT_EQ("{\"clientId\":\"obs-1\",\"items\":[]}", std::string(out, n));
}

TEST(Observations, ANameFromAStrangerIsEscapedAndNeverBreaksTheBody) {
  mm::ObservationItem item;
  item.at = 0;
  item.publicKey = "a1";
  item.hasFields = true;
  item.fields.name = "he said \"hi\" \\ back";
  char out[256];
  const size_t n = mm::writeObservationBatch("obs-1", &item, 1, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_NE(std::string::npos,
            std::string(out, n).find("\"name\":\"he said \\\"hi\\\" \\\\ back\""));
}

// ---- the update (task p1.15-61; meshmaster.dk's task p4.42-244) -------------------------------

// The member's own line: the table word, and the ask in hand with the newest step of its
// journal.
TEST(Update, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = heartbeatFixture("AgentHeartbeatUpdate.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/AgentHeartbeatUpdate.json is missing - run tools/sync-fixtures.ps1";
  const std::string member = readFixture("HeartbeatUpdate.json");
  ASSERT_FALSE(member.empty());

  mm::HeartbeatUpdate update;
  update.table = "one";
  update.hasAsk = true;
  update.id = 17;
  update.step = "proving";

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  hb.update = &update;

  EXPECT_EQ(fixture, heartbeatJson(hb));

  // And the two files are one sample, as the observer's pair are: the update file is
  // AgentHeartbeat.json with the member appended, and the member on its own is a file of its own
  // that the heartbeat holds verbatim.
  const std::string withWake = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(withWake.empty());
  EXPECT_EQ(withWake.substr(0, withWake.size() - 1), fixture.substr(0, withWake.size() - 1))
      << "AgentHeartbeatUpdate.json is no longer AgentHeartbeat.json plus the update";
  EXPECT_NE(std::string::npos, fixture.find(member)) << "the heartbeat does not hold HeartbeatUpdate.json";
}

// The one that matters for every consumer that cannot be updated from the server - the Walter,
// and this firmware built with no release key: **no provider, no member, and the body does not
// move by a byte**.
TEST(Update, AnAgentWithNoUpdateWritesTheHeartbeatItWroteBefore) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty());
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  const mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_EQ(nullptr, hb.update) << "the default is to carry no update";
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(noWake, json);
  EXPECT_EQ(std::string::npos, json.find("update"));
}

// No ask in hand is the usual state of a board that can be updated: the table word alone, and
// neither `id` nor `step`.
TEST(Update, WithNoAskInHandTheMemberIsTheTableWordAlone) {
  mm::HeartbeatUpdate update;
  update.table = "two";
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.update = &update;
  const std::string json = heartbeatJson(hb);
  EXPECT_NE(std::string::npos, json.find("\"update\":{\"table\":\"two\"}}")) << json;
  EXPECT_EQ(std::string::npos, json.find("\"id\""));
  EXPECT_EQ(std::string::npos, json.find("\"step\""));
}

// The member is the heartbeat's **last**, after the observer and the flood scope: a board that is
// an observer with a scope and an update in hand writes all three, in the record's order.
TEST(Update, TheMemberIsTheLastOfTheHeartbeat) {
  const std::array<mm::HeartbeatObserverSlot, 2> slots = theFixturesSlots();
  mm::HeartbeatObserver observer;
  observer.iata = "AAR";
  observer.hasSlots = true;
  observer.slots = slots.data();
  observer.slotCount = static_cast<int>(slots.size());
  mm::HeartbeatFlood flood;
  flood.scope = "dk";
  mm::HeartbeatUpdate update;
  update.table = "two";
  update.hasAsk = true;
  update.id = 42;
  update.step = "fetching";

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.observer = &observer;
  hb.flood = &flood;
  hb.update = &update;
  const std::string json = heartbeatJson(hb);
  const size_t at_observer = json.find("\"observer\":");
  const size_t at_flood = json.find("\"flood\":");
  const size_t at_update = json.find("\"update\":");
  ASSERT_NE(std::string::npos, at_observer);
  ASSERT_NE(std::string::npos, at_flood);
  ASSERT_NE(std::string::npos, at_update);
  EXPECT_LT(at_observer, at_flood);
  EXPECT_LT(at_flood, at_update);
  EXPECT_NE(std::string::npos, json.find("\"update\":{\"table\":\"two\",\"id\":42,\"step\":\"fetching\"}}")) << json;
}

// ---- the result (task p1.15-61) --------------------------------------------------------------

// The journal as the writer reads one: a vector, because a test keeps its entries as values and
// the board keeps them as one text (src/update/Ask.h).
class Entries final : public mm::UpdateJournal {
 public:
  struct Line {
    uint32_t at;
    std::string step;
    std::string note;
  };
  std::vector<Line> lines;
  int count() const override { return static_cast<int>(lines.size()); }
  bool at(int i, uint32_t& when, const char*& step, const char*& note) const override {
    if (i < 0 || static_cast<size_t>(i) >= lines.size()) return false;
    when = lines[static_cast<size_t>(i)].at;
    step = lines[static_cast<size_t>(i)].step.c_str();
    note = lines[static_cast<size_t>(i)].note.empty() ? nullptr : lines[static_cast<size_t>(i)].note.c_str();
    return true;
  }
};

// The sample the contract's line carries: every field the shape has, so a parser meets each.
TEST(UpdateResultBytes, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = readFixture("UpdateResult.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/UpdateResult.json is missing - run tools/sync-fixtures.ps1";

  Entries journal;
  journal.lines.push_back({1795165200u, "check", "table one, 0.7.2 running"});          // 09:00:00
  journal.lines.push_back({1795165201u, "adding-slot", ""});                            // 09:00:01
  journal.lines.push_back({1795165240u, "fetching", "0.8.0, 1432000 bytes"});           // 09:00:40
  journal.lines.push_back({1795165270u, "switching", ""});                              // 09:01:10
  journal.lines.push_back({1795165290u, "proving", "mesh up, wifi up"});                // 09:01:30
  journal.lines.push_back({1795165890u, "rolling-back", "no heartbeat answered in 10 min"});
  journal.lines.push_back({1795165910u, "restored", "0.7.2 running"});

  mm::UpdateResult result;
  result.outcome = "rolledBack";
  result.fromVersion = "0.7.2";
  result.toVersion = "0.7.2";
  result.refusal = "check";
  result.hasCheck = true;
  result.check = 4;
  result.journal = &journal;

  char out[2048];
  const size_t n = mm::writeUpdateResult(result, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(n, std::strlen(out));
  EXPECT_EQ(fixture, std::string(out, n));

  // And each of its journal entries is `FirmwareJournalEntry`'s shape, which is a file of its
  // own: the one of the fixture tree carries an `at`, a `step` and a `note`, and this writer's
  // entries are the same three members in the same order.
  const std::string entry = readFixture("FirmwareJournalEntry.json");
  ASSERT_FALSE(entry.empty());
  EXPECT_EQ(0u, entry.find("{\"at\":"));
  EXPECT_NE(std::string::npos, std::string(out, n).find("{\"at\":\"2026-11-20T09:01:30Z\",\"step\":\"proving\",\"note\":\"mesh up, wifi up\"}"));
}

// A commit says nothing about a refusal, and an empty journal is an empty array and not an absent
// member: the record's list is not nullable.
TEST(UpdateResultBytes, ACommitLeavesTheRefusalAndTheCheckOutAndKeepsAnEmptyArray) {
  mm::UpdateResult result;
  result.outcome = "committed";
  result.fromVersion = "0.7.2+4a4e791";
  result.toVersion = "0.8.0+1a2b3c4";
  char out[512];
  const size_t n = mm::writeUpdateResult(result, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(std::string("{\"outcome\":\"committed\",\"fromVersion\":\"0.7.2+4a4e791\","
                        "\"toVersion\":\"0.8.0+1a2b3c4\",\"journal\":[]}"),
            std::string(out, n));
}

// A note that is there and one that is not: an empty note is left out of the object, which is
// what `{"at":...,"step":"adding-slot"}` is in the sample.
TEST(UpdateResultBytes, AnEmptyNoteIsLeftOutOfTheEntry) {
  Entries journal;
  journal.lines.push_back({1795165201u, "adding-slot", ""});
  mm::UpdateResult result;
  result.outcome = "stuck";
  result.fromVersion = "a";
  result.toVersion = "a";
  result.journal = &journal;
  char out[512];
  const size_t n = mm::writeUpdateResult(result, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_NE(std::string::npos,
            std::string(out, n).find("\"journal\":[{\"at\":\"2026-11-20T09:00:01Z\",\"step\":\"adding-slot\"}]"))
      << std::string(out, n);
}

// A body that does not fit is 0 and not a half-written one, which is the rule every writer here
// lives by: the caller drops the oldest entries and asks again (src/update/Ask.h).
TEST(UpdateResultBytes, ABodyThatDoesNotFitIsZero) {
  Entries journal;
  for (int i = 0; i < 40; i++) journal.lines.push_back({1795165200u, "proving", std::string(90, 'x')});
  mm::UpdateResult result;
  result.outcome = "rolledBack";
  result.fromVersion = "0.7.2";
  result.toVersion = "0.7.2";
  result.journal = &journal;
  char out[256];
  EXPECT_EQ(0u, mm::writeUpdateResult(result, out, sizeof out));
  char room[8192];
  EXPECT_GT(mm::writeUpdateResult(result, room, sizeof room), 0u);
}

// ---- what a name is allowed to be ---------------------------------------------------------------

TEST(Names, TheNameIsCutAtTheLastByteThatIsStillUtf8) {
  // Plain ASCII, whole and then bounded.
  EXPECT_EQ(5u, mm::validUtf8PrefixLength("hello", 32));
  EXPECT_EQ(3u, mm::validUtf8PrefixLength("hello", 3));

  // "Grenå" is six bytes: the å is two, and a bound of five must not cut it in half.
  const char* danish = "Gren\xc3\xa5";
  EXPECT_EQ(6u, mm::validUtf8PrefixLength(danish, 32));
  EXPECT_EQ(4u, mm::validUtf8PrefixLength(danish, 5));

  // A lone continuation byte, an overlong encoding and a surrogate are not UTF-8.
  EXPECT_EQ(0u, mm::validUtf8PrefixLength("\x80zz", 32));
  EXPECT_EQ(0u, mm::validUtf8PrefixLength("\xc0\xaf", 32));
  EXPECT_EQ(0u, mm::validUtf8PrefixLength("\xed\xa0\x80", 32));

  // A control character ends it: a name is one line or it is nothing.
  EXPECT_EQ(2u, mm::validUtf8PrefixLength("ab\ncd", 32));
  EXPECT_EQ(0u, mm::validUtf8PrefixLength(nullptr, 32));
}

// ---------------------------------------------------------------------------------------------
// Which statuses are the server's verdict on a result's body (task p1.22-72)
//
// One result meshmaster.dk turned away for what it said sat oldest in a unit's buffer on
// 24 November 2026 and held three hours of a repeater's readings behind it, because the library
// could not tell *refused* from *not reached*. `mm::resultIsTheServersVerdict` is where that is
// decided, once, for every consumer of this library.

TEST(AResultsVerdict, EachStatusThatIsAVerdictOnTheBodyAndEachThatIsNot) {
  // A verdict: the server answered, and its answer is about these bytes. The same body at every
  // wake for ever would be refused again, so the result is dropped.
  for (int status : {400, 404, 409, 410, 413, 422}) {
    EXPECT_TRUE(mm::resultIsTheServersVerdict(status)) << "http " << status << " is the server's verdict on the body";
  }
  // Not a verdict: the token, a pause of this exit node, a clock, a rate limit, a server that is
  // unwell. Each says nothing about the body, and the result is kept and posted again.
  for (int status : {401, 403, 408, 429}) {
    EXPECT_FALSE(mm::resultIsTheServersVerdict(status)) << "http " << status << " says nothing about the body";
  }
  for (int status = 500; status <= 599; status++) {
    EXPECT_FALSE(mm::resultIsTheServersVerdict(status)) << "http " << status << ": a 5xx is the server, not the body";
  }
  // A call that came back with nothing, and the statuses of a result the server took: neither is
  // a refusal.
  EXPECT_FALSE(mm::resultIsTheServersVerdict(0)) << "no answer came back at all";
  for (int status : {200, 202, 204, 304}) EXPECT_FALSE(mm::resultIsTheServersVerdict(status));
  // And everything else: a status no server of ours has sent keeps the result, because keeping is
  // what this library has always done and a dropped result cannot be got back.
  for (int status : {402, 405, 411, 412, 415, 418, 421, 423, 428, 431, 451}) {
    EXPECT_FALSE(mm::resultIsTheServersVerdict(status)) << "http " << status << " is not on the list";
  }
}

TEST(AResultsVerdict, TheListIsActionForsDiscardListAndOneStatusLess) {
  // The two questions are near neighbours and are not the same question. `actionFor`'s `Discard`
  // asks *retry this call now, or back off?*; this asks *is this body finished?*. **403** is the
  // one status where they part: an exit node its owner paused is handed nothing and should neither
  // retry in the same breath nor back off - and its results are perfectly good and go out the
  // moment the owner unpauses. Held here so that neither list can move without the other being
  // read.
  int verdicts = 0;
  int discards = 0;
  for (int status = 400; status <= 599; status++) {
    const bool verdict = mm::resultIsTheServersVerdict(status);
    const bool discard = mm::actionFor(true, status, 0) == mm::ServerAction::Discard;
    if (verdict) verdicts++;
    if (discard) discards++;
    if (status == 403) {
      EXPECT_TRUE(discard) << "a pause is not a call worth repeating now";
      EXPECT_FALSE(verdict) << "a pause is not an answer about a body";
      continue;
    }
    EXPECT_EQ(verdict, discard) << "http " << status << ": the two lists have parted somewhere other than 403";
  }
  EXPECT_EQ(verdicts, 6) << "400, 404, 409, 410, 413 and 422";
  EXPECT_EQ(discards, verdicts + 1) << "the same, and 403";
}

// ---- the settings (task p1.25-77; meshmaster.dk's task p4.52-271) -----------------------------

namespace {

// The keys of the report the fixture `SettingsReport.json` was written from: three, one per shape
// the contract has - the first with **every** field of a `SettingDescription` in it (which no real
// key carries), then a `secret` that says only whether it is set, then a `choice` with its words.
class TheFixturesKeys : public mm::SettingsKeys {
 public:
  int count() const override { return 3; }

  bool at(int i, mm::SettingDescription& out) const override {
    switch (i) {
      case 0:
        out.key = "display.timeout";
        out.kind = "integer";
        out.value = "600";
        out.hasSet = true;
        out.set = true;
        out.fallback = "0";
        out.help = "seconds the OLED stays lit after a button press, 0..86400; 0 never turns it off";
        out.hasMin = true;
        out.min = 0;
        out.hasMax = true;
        out.max = 86400;
        out.hasMinLength = true;
        out.minLength = 1;
        out.hasMaxLength = true;
        out.maxLength = 5;
        out.choices = kOnOff;
        out.choiceCount = 2;
        return true;
      case 1:
        out.key = "mqtt1.password";
        out.kind = "secret";
        out.hasSet = true;
        out.set = true;
        out.help = "custom: its password; never printed";
        out.hasMinLength = true;
        out.minLength = 1;
        out.hasMaxLength = true;
        out.maxLength = 63;
        return true;
      case 2:
        out.key = "log.level";
        out.kind = "choice";
        out.value = "info";
        out.fallback = "info";
        out.help = "error | warn | info | debug";
        out.choices = kLevels;
        out.choiceCount = 4;
        return true;
      default:
        return false;
    }
  }

 private:
  static const char* const kOnOff[2];
  static const char* const kLevels[4];
};

const char* const TheFixturesKeys::kOnOff[2] = {"on", "off"};
const char* const TheFixturesKeys::kLevels[4] = {"error", "warn", "info", "debug"};

std::string reportJson(const mm::SettingsReport& report, size_t cap = 4096) {
  std::vector<char> out(cap, '\0');
  const size_t n = mm::writeSettingsReport(report, out.data(), out.size());
  EXPECT_GT(n, 0u);
  return std::string(out.data(), n);
}

std::string resultJson(const mm::SettingsResult& result) {
  char out[512];
  const size_t n = mm::writeSettingsResult(result, out, sizeof out);
  EXPECT_GT(n, 0u);
  EXPECT_EQ(n, std::strlen(out));
  return std::string(out, n);
}

std::string repeated(char c, size_t n) { return std::string(n, c); }

// 48 keys, every field of every one of them present and at the contract's bound: the largest
// report this writer can make, which is what deliverable 4's figure is measured from.
class TheLargestReport : public mm::SettingsKeys {
 public:
  TheLargestReport() {
    key_ = repeated('k', mm::kMaxSettingKeyLen);
    value_ = repeated('v', mm::kMaxSettingValueLen);
    fallback_ = repeated('f', mm::kMaxSettingValueLen);
    help_ = repeated('h', 160);
    for (int i = 0; i < 12; i++) choiceText_.push_back(repeated('c', 32));
    for (int i = 0; i < 12; i++) choices_.push_back(choiceText_[static_cast<size_t>(i)].c_str());
  }

  int count() const override { return mm::kMaxSettingsKeys; }

  bool at(int i, mm::SettingDescription& out) const override {
    if (i >= mm::kMaxSettingsKeys) return false;
    out.key = key_.c_str();
    out.kind = "integer";  // seven characters, as `decimal` is: the longest of the six words
    out.value = value_.c_str();
    out.hasSet = true;
    out.set = true;
    out.fallback = fallback_.c_str();
    out.help = help_.c_str();
    out.hasMin = true;
    out.min = -9007199254740991.0;  // the longest a double is written as without an exponent
    out.hasMax = true;
    out.max = 9007199254740991.0;
    out.hasMinLength = true;
    out.minLength = 2147483647;
    out.hasMaxLength = true;
    out.maxLength = 2147483647;
    out.choices = choices_.data();
    out.choiceCount = 12;
    return true;
  }

 private:
  std::string key_;
  std::string value_;
  std::string fallback_;
  std::string help_;
  std::vector<std::string> choiceText_;
  std::vector<const char*> choices_;
};

}  // namespace

// The member's own line: the revision of what this board would report, and the ask in hand.
TEST(Settings, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = heartbeatFixture("AgentHeartbeatSettings.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/AgentHeartbeatSettings.json is missing - run tools/sync-fixtures.ps1";
  const std::string member = readFixture("HeartbeatSettings.json");
  ASSERT_FALSE(member.empty());

  mm::HeartbeatSettings settings;
  settings.revision = "7";
  settings.hasAsk = true;
  settings.id = 12;

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  hb.settings = &settings;

  EXPECT_EQ(fixture, heartbeatJson(hb));

  // The two files are one sample, as the update's pair are: the settings file is
  // AgentHeartbeat.json with the member appended, and the member on its own is a file of its own
  // that the heartbeat holds verbatim.
  const std::string withWake = heartbeatFixture("AgentHeartbeat.json");
  ASSERT_FALSE(withWake.empty());
  EXPECT_EQ(withWake.substr(0, withWake.size() - 1), fixture.substr(0, withWake.size() - 1))
      << "AgentHeartbeatSettings.json is no longer AgentHeartbeat.json plus the settings";
  EXPECT_NE(std::string::npos, fixture.find(member)) << "the heartbeat does not hold HeartbeatSettings.json";
}

// The one that matters for every consumer whose settings are its console's - every one that gives
// the loop no provider: **no provider, no member, and the body does not move by a byte**. It is
// also what makes a board safe from being asked at all: the server never asks one that writes no
// member.
TEST(Settings, AnAgentWithNoSettingsWritesTheHeartbeatItWroteBefore) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty());
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  const mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_EQ(nullptr, hb.settings) << "the default is to carry no settings";
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(noWake, json);
  EXPECT_EQ(std::string::npos, json.find("settings"));
}

// No ask in hand is the usual state of a board that can be set from the server: the revision
// alone, and no `id`.
TEST(Settings, WithNoAskInHandTheMemberIsTheRevisionAlone) {
  mm::HeartbeatSettings settings;
  settings.revision = "a9f31c";
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.settings = &settings;
  const std::string json = heartbeatJson(hb);
  EXPECT_NE(std::string::npos, json.find("\"settings\":{\"revision\":\"a9f31c\"}}")) << json;
  EXPECT_EQ(std::string::npos, json.find("\"id\""));
}

// The member is the heartbeat's **last**, after the update: a board that is an observer with a
// scope, an update in hand and settings of its own writes all four, in the record's order.
TEST(Settings, TheMemberIsTheLastOfTheHeartbeat) {
  mm::HeartbeatFlood flood;
  flood.scope = "dk";
  mm::HeartbeatUpdate update;
  update.table = "two";
  mm::HeartbeatSettings settings;
  settings.revision = "7";

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.flood = &flood;
  hb.update = &update;
  hb.settings = &settings;
  const std::string json = heartbeatJson(hb);
  const size_t atFlood = json.find("\"flood\"");
  const size_t atUpdate = json.find("\"update\"");
  const size_t atSettings = json.find("\"settings\"");
  ASSERT_NE(std::string::npos, atFlood);
  ASSERT_NE(std::string::npos, atUpdate);
  ASSERT_NE(std::string::npos, atSettings);
  EXPECT_LT(atFlood, atUpdate);
  EXPECT_LT(atUpdate, atSettings);
  EXPECT_EQ(json.size() - 1, json.rfind('}'));
  EXPECT_NE(std::string::npos, json.find("\"settings\":{\"revision\":\"7\"}}"));
}

// The report, from the three keys the .NET fixture was written from, and `SettingDescription.json`
// - the first key, with every field of the shape in it - held verbatim inside it.
TEST(SettingsReportBytes, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = readFixture("SettingsReport.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/SettingsReport.json is missing - run tools/sync-fixtures.ps1";
  const std::string one = readFixture("SettingDescription.json");
  ASSERT_FALSE(one.empty());

  TheFixturesKeys keys;
  mm::SettingsReport report;
  report.revision = "7";
  report.keys = &keys;
  const std::string json = reportJson(report);
  EXPECT_EQ(fixture, json);
  EXPECT_NE(std::string::npos, json.find(one)) << "the report does not hold SettingDescription.json verbatim";
}

TEST(SettingsReportBytes, AConsumerWithNothingToReportWritesAnEmptyArrayAndNotAnAbsentMember) {
  mm::SettingsReport report;
  report.revision = "7";
  EXPECT_EQ("{\"revision\":\"7\",\"keys\":[]}", reportJson(report, 64));
}

// Deliverable 4: the largest report this writer can make, pinned. It is **over the contract's own
// bound** - 16 384 characters of JSON, which the server refuses by name - so the figure is what
// says a provider sizes its table and not its buffer: the per-field bounds alone allow a report no
// server will store.
TEST(SettingsReportBytes, TheLargestReportTheWriterCanMakeIsPinned) {
  TheLargestReport keys;
  mm::SettingsReport report;
  const std::string revision = repeated('r', 32);
  report.revision = revision.c_str();
  report.keys = &keys;

  std::vector<char> out(131072, '\0');
  const size_t n = mm::writeSettingsReport(report, out.data(), out.size());
  EXPECT_EQ(57992u, n) << "48 keys with every field at its bound";
  EXPECT_GT(n, mm::kMaxSettingsReportLen)
      << "the per-field bounds no longer allow a report over the one the server stores; say so in "
         "the task's report, because a consumer could then size its buffer from them";

  // And the same report into the buffer a consumer would size from the contract: **0**, as every
  // writer of this library answers a body that did not fit, which is what tells the provider its
  // table is too long for the room it gave.
  std::vector<char> room(mm::kMaxSettingsReportLen + 1, '\0');
  EXPECT_EQ(0u, mm::writeSettingsReport(report, room.data(), room.size()));
}

// The result, byte for byte, from the sample the fixture was written from: a refusal, with every
// field of the shape in it.
TEST(SettingsResultBytes, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = readFixture("SettingsResult.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/SettingsResult.json is missing - run tools/sync-fixtures.ps1";
  mm::SettingsResult result;
  result.outcome = "refused";
  result.revision = "7";
  result.key = "display.timeout";
  result.reason = "0..86400";
  EXPECT_EQ(fixture, resultJson(result));
}

// The two shapes a real result has: an `applied` carries the revision and neither the key nor the
// reason, and a `refused` carries those two and no revision, because nothing was stored.
TEST(SettingsResultBytes, TheTwoRealShapesLeaveOutWhatTheyDoNotCarry) {
  mm::SettingsResult applied;
  applied.outcome = "applied";
  applied.revision = "8";
  EXPECT_EQ("{\"outcome\":\"applied\",\"revision\":\"8\"}", resultJson(applied));

  mm::SettingsResult refused;
  refused.outcome = "refused";
  refused.key = "log.level";
  refused.reason = "error | warn | info | debug";
  EXPECT_EQ("{\"outcome\":\"refused\",\"key\":\"log.level\",\"reason\":\"error | warn | info | debug\"}",
            resultJson(refused));
}

// ---- the console (task p1.31-88) -------------------------------------------------------------
//
// What this board answers when MeshMaster asks what its console would print. The fixtures
// are meshmaster.dk's task p4.63-291's.

// The member's own line: the list of commands, as the board's console spells them and in the order
// to offer them.
TEST(Console, TheSameInputMakesTheDotNetFixtureByteForByte) {
  std::string fixture = readFixture("AgentHeartbeatConsole.json");
  ASSERT_FALSE(fixture.empty()) << "run tools/sync-fixtures.ps1";
  // The same one type ahead as every other heartbeat here: the fixture is
  // `AgentHeartbeat.json` with the member appended, whose `jobTypes` is meshmaster.dk's thirteen.
  {
    const std::string last = "\"reboot\"]";
    const size_t at = fixture.find(last);
    ASSERT_NE(at, std::string::npos);
    fixture = fixture.replace(at, last.size(), "\"reboot\",\"route.flood\"]");
  }
  const std::string member = readFixture("HeartbeatConsole.json");
  ASSERT_FALSE(member.empty());

  const char* const commands[] = {"status",  "mesh",   "server", "jobs", "sessions",        "errors",
                                  "reboots", "dump",   "update", "get",  "get mqtt.status", "reboot"};
  mm::HeartbeatConsole console;
  console.commands = commands;
  console.commandCount = static_cast<int>(sizeof commands / sizeof commands[0]);

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  hb.console = &console;

  EXPECT_EQ(fixture, heartbeatJson(hb));
  EXPECT_NE(std::string::npos, fixture.find(member)) << "the heartbeat does not hold HeartbeatConsole.json";
}

// The one that matters for every consumer whose console is its cable's - every one that gives the
// loop no provider: **no provider, no member, and the body does not move by a byte**. It is also
// what makes a board safe from being asked at all: the server never asks one that writes no member.
TEST(Console, AnAgentWithNoConsoleWritesTheHeartbeatItWroteBefore) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty());
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  const mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_EQ(nullptr, hb.console) << "the default is to carry no console";
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(noWake, json);
  EXPECT_EQ(std::string::npos, json.find("console"));
}

// The member is the heartbeat's **last**, after the settings: a board that is an observer with a
// scope, an update in hand, settings of its own and a console it answers for writes all five, in
// the record's order.
TEST(Console, TheMemberIsTheLastOfTheHeartbeat) {
  mm::HeartbeatFlood flood;
  flood.scope = "dk";
  mm::HeartbeatUpdate update;
  update.table = "two";
  mm::HeartbeatSettings settings;
  settings.revision = "7";
  const char* const commands[] = {"status"};
  mm::HeartbeatConsole console;
  console.commands = commands;
  console.commandCount = 1;

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.flood = &flood;
  hb.update = &update;
  hb.settings = &settings;
  hb.console = &console;
  const std::string json = heartbeatJson(hb);
  const size_t atUpdate = json.find("\"update\"");
  const size_t atSettings = json.find("\"settings\"");
  const size_t atConsole = json.find("\"console\"");
  ASSERT_NE(std::string::npos, atUpdate);
  ASSERT_NE(std::string::npos, atSettings);
  ASSERT_NE(std::string::npos, atConsole);
  EXPECT_LT(atUpdate, atSettings);
  EXPECT_LT(atSettings, atConsole);
  EXPECT_EQ(json.size() - 1, json.rfind('}'));
  EXPECT_NE(std::string::npos, json.find("\"console\":{\"commands\":[\"status\"]}}"));
}

// A provider with nothing to offer writes an empty array and not an absent member, as an empty
// `jobTypes` does: the record's list is not nullable.
TEST(Console, AProviderWithNoCommandsWritesAnEmptyArray) {
  mm::HeartbeatConsole console;
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.console = &console;
  EXPECT_NE(std::string::npos, heartbeatJson(hb).find("\"console\":{\"commands\":[]}}"));
}

namespace {

std::string consoleResultJson(const mm::ConsoleResult& result, size_t cap = 4096) {
  std::vector<char> out(cap, '\0');
  const size_t n = mm::writeConsoleResult(result, out.data(), out.size());
  return n == 0 ? std::string() : std::string(out.data(), n);
}

}  // namespace

// The result, byte for byte, from the sample the fixture was written from: two lines of a
// `status`, with the line endings the port would have printed.
TEST(ConsoleResultBytes, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = readFixture("ConsoleResult.json");
  ASSERT_FALSE(fixture.empty()) << "run tools/sync-fixtures.ps1";
  const char output[] = "firmware  0.7.14\r\nboard     heltec_v3\r\n";
  mm::ConsoleResult result;
  result.at = 1797442812u;  // 2026-12-16T17:40:12Z
  result.output = output;
  result.outputLen = sizeof output - 1;
  result.cut = false;
  EXPECT_EQ(fixture, consoleResultJson(result));
}

// Every member is written, as the record's three non-nullable members are: an empty output is `""`
// and not an absent member, and `cut` is written whichever it is.
TEST(ConsoleResultBytes, EveryMemberIsWrittenWhateverItIs) {
  mm::ConsoleResult empty;
  empty.at = 1797442812u;
  EXPECT_EQ("{\"at\":\"2026-12-16T17:40:12Z\",\"output\":\"\",\"cut\":false}", consoleResultJson(empty));

  const char output[] = "dump\r\n";
  mm::ConsoleResult cut;
  cut.at = 1797442812u;
  cut.output = output;
  cut.outputLen = sizeof output - 1;
  cut.cut = true;
  EXPECT_EQ("{\"at\":\"2026-12-16T17:40:12Z\",\"output\":\"dump\\r\\n\",\"cut\":true}", consoleResultJson(cut));
}

// Output is bounded by its length and not by a NUL: a report is lines, and a caller that sends the
// first of a longer capture hands in the length it is sending.
TEST(ConsoleResultBytes, TheOutputIsBoundedByItsLengthAndNotByATerminator) {
  const char output[] = "keep this\r\nand not this\r\n";
  mm::ConsoleResult result;
  result.at = 1797442812u;
  result.output = output;
  result.outputLen = 11;  // "keep this\r\n"
  EXPECT_EQ("{\"at\":\"2026-12-16T17:40:12Z\",\"output\":\"keep this\\r\\n\",\"cut\":false}",
            consoleResultJson(result));
}

// A report is whatever this firmware printed and goes through the one escaping rule it has, as a
// repeater's name does: it is shown on a page and must never break the body. The contract's ceiling
// is 8 192 bytes of output and a body that will not fit is 0, which is what tells a board to send
// less of it and say `cut`.
TEST(ConsoleResultBytes, TheOutputIsEscapedAndABodyThatWillNotFitIsZero) {
  const char output[] = "he typed \"x\" \\ and a tab\t";
  mm::ConsoleResult result;
  result.at = 1797442812u;
  result.output = output;
  result.outputLen = sizeof output - 1;
  EXPECT_NE(std::string::npos,
            consoleResultJson(result).find("\"output\":\"he typed \\\"x\\\" \\\\ and a tab\\t\""));

  mm::ConsoleResult nothing;
  nothing.at = 1797442812u;
  const size_t structure = consoleResultJson(nothing).size();

  const std::string ceiling(mm::kMaxConsoleOutputLen, 'x');
  mm::ConsoleResult largest;
  largest.at = 1797442812u;
  largest.output = ceiling.c_str();
  largest.outputLen = ceiling.size();
  EXPECT_EQ(mm::kMaxConsoleOutputLen + structure, consoleResultJson(largest, 16384).size())
      << "the structure around the contract's largest output is " << structure << " bytes";
  EXPECT_EQ("", consoleResultJson(largest, mm::kMaxConsoleOutputLen))
      << "a body that will not fit is 0, which is what tells a board to send less of it";
}

// A reason is whatever the provider wrote and goes through the one escaping rule this firmware
// has, as a repeater's name does: it is printed on a page and must never break the body.
TEST(SettingsResultBytes, AReasonIsEscapedAndNeverBreaksTheBody) {
  mm::SettingsResult result;
  result.outcome = "refused";
  result.key = "mqtt1.host";
  result.reason = "he typed \"x\" \\ and a tab\t";
  EXPECT_NE(std::string::npos, resultJson(result).find("\"reason\":\"he typed \\\"x\\\" \\\\ and a tab\\t\""));
}

// ---- the log followed (task p1.31-89) --------------------------------------------------------
//
// The `log` field of that member, and the body of one post. The fixtures
// are meshmaster.dk's task p4.63-293's.

// `log` says this build can have its log followed, and a build that cannot writes no such field:
// the member is then byte for byte the member of task p1.31-88.
TEST(ConsoleLogMember, TheFieldIsWrittenOnlyByABuildThatCanFollowItsLog) {
  const std::string fixture = readFixture("HeartbeatConsoleLog.json");
  ASSERT_FALSE(fixture.empty()) << "run tools/sync-fixtures.ps1";
  const char* const commands[] = {"status",  "mesh",   "server", "jobs", "sessions",        "errors",
                                  "reboots", "dump",   "update", "get",  "get mqtt.status", "reboot"};

  mm::HeartbeatConsole console;
  console.commands = commands;
  console.commandCount = static_cast<int>(sizeof commands / sizeof commands[0]);
  console.log = true;
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.console = &console;
  // The member is the heartbeat's last, so the whole of it is what the body ends with.
  const std::string with = heartbeatJson(hb);
  EXPECT_NE(with.find("\"console\":" + fixture + "}"), std::string::npos) << with;

  // And the member without it is `HeartbeatConsole.json` itself, which is the file task p1.31-88
  // wrote: a build that cannot be followed writes what it wrote before, byte for byte.
  console.log = false;
  const std::string without = heartbeatJson(hb);
  const std::string plain = readFixture("HeartbeatConsole.json");
  ASSERT_FALSE(plain.empty());
  EXPECT_NE(without.find("\"console\":" + plain + "}"), std::string::npos) << without;
  EXPECT_EQ(without.find("\"log\""), std::string::npos) << without;
}

namespace {

std::string consoleLogJson(const mm::ConsoleLog& log, size_t cap = 8192) {
  std::vector<char> out(cap, '\0');
  const size_t n = mm::writeConsoleLog(log, out.data(), out.size());
  return n == 0 ? std::string() : std::string(out.data(), n);
}

}  // namespace

// One post, byte for byte, from the sample the fixture was written from: two lines of a
// log at debug, with the line endings the port printed.
TEST(ConsoleLogBytes, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const std::string fixture = readFixture("ConsoleLog.json");
  ASSERT_FALSE(fixture.empty()) << "run tools/sync-fixtures.ps1";
  const char text[] = "[17:39:58] D sample line one\r\n[17:40:01] I sample line two\r\n";
  mm::ConsoleLog log;
  log.at = 1797442812u;  // 2026-12-16T17:40:12Z
  log.run = 2863311530u;
  log.first = 1841;
  log.lost = 12;
  log.text = text;
  log.textLen = sizeof text - 1;
  EXPECT_EQ(fixture, consoleLogJson(log));
}

// Every member is written, as the record's five are: a `run` that fills the top bit is a positive
// number and not a negative one, an empty text is `""`, and a `lost` of 0 is written.
TEST(ConsoleLogBytes, EveryMemberIsWrittenWhateverItIs) {
  mm::ConsoleLog empty;
  empty.at = 1797442812u;
  empty.run = 0xFFFFFFFFu;
  empty.first = 1;
  EXPECT_EQ("{\"at\":\"2026-12-16T17:40:12Z\",\"run\":4294967295,\"first\":1,\"lost\":0,\"text\":\"\"}",
            consoleLogJson(empty));
}

// The text is bounded by its length and not by a NUL - a log is lines - and it goes through the one
// escaping rule this firmware has, so a control character in a line cannot break the body. The
// contract's ceiling is 8 192 bytes of text and a body that will not fit is 0, which is what tells
// a board to send fewer lines.
TEST(ConsoleLogBytes, TheTextIsBoundedByItsLengthAndEscapedAndABodyThatWillNotFitIsZero) {
  const char text[] = "keep this\r\nand not this\r\n";
  mm::ConsoleLog log;
  log.at = 1797442812u;
  log.run = 1;
  log.first = 1;
  log.text = text;
  log.textLen = 11;  // "keep this" and the CR LF that ends it
  EXPECT_NE(consoleLogJson(log).find("\"text\":\"keep this\\r\\n\""), std::string::npos) << consoleLogJson(log);

  const char odd[] = "he typed \"x\" \\ and a tab\t";
  log.text = odd;
  log.textLen = sizeof odd - 1;
  EXPECT_NE(consoleLogJson(log).find("\"text\":\"he typed \\\"x\\\" \\\\ and a tab\\t\""), std::string::npos);

  const std::string ceiling(mm::kMaxConsoleLogTextLen, 'x');
  log.text = ceiling.c_str();
  log.textLen = ceiling.size();
  EXPECT_FALSE(consoleLogJson(log, 16384).empty());
  EXPECT_EQ("", consoleLogJson(log, mm::kMaxConsoleLogTextLen))
      << "a body that will not fit is 0, which is what tells a board to send fewer lines";
}

// ---- a job on the access list (task p1.33-97) ------------------------------------------------

// The heartbeat's member, byte for byte against the fixture: `true` and **last of all**,
// after the console. The fixture is meshmaster.dk's thirteen job types, so the one type this
// firmware has that the samples do not is put back the way every heartbeat test here does it.
TEST(AccessList, TheSameInputMakesTheDotNetFixtureByteForByte) {
  std::string fixture = readFixture("AgentHeartbeatAccessList.json");
  ASSERT_FALSE(fixture.empty()) << "run tools/sync-fixtures.ps1";
  {
    const std::string last = "\"reboot\"]";
    const size_t at = fixture.find(last);
    ASSERT_NE(at, std::string::npos);
    fixture = fixture.replace(at, last.size(), "\"reboot\",\"route.flood\"]");
  }
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.hasNextCheckInS = true;
  hb.nextCheckInS = 3600;
  hb.hasMaxTransactionsThisWake = true;
  hb.maxTransactionsThisWake = 12;
  hb.accessList = true;
  EXPECT_EQ(fixture, heartbeatJson(hb));
}

// `true` or nothing at all, never `false`: one shape on the wire, and an exit node that says
// nothing writes the heartbeat it wrote before this member existed - byte for byte.
TEST(AccessList, AnAgentThatSaysNothingWritesTheHeartbeatItWroteBefore) {
  const std::string noWake = heartbeatFixture("AgentHeartbeatNoWake.json");
  ASSERT_FALSE(noWake.empty());
  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  EXPECT_FALSE(hb.accessList) << "the default is to say nothing";
  const std::string json = heartbeatJson(hb);
  EXPECT_EQ(noWake, json);
  EXPECT_EQ(std::string::npos, json.find("accessList"));
}

// And it is the heartbeat's **last** member, after the console: a board that is an observer with a
// scope, an update in hand, settings of its own, a console it answers for and an access list it
// can run a job on writes all six, in the record's order.
TEST(AccessList, TheMemberIsTheLastOfTheHeartbeat) {
  mm::HeartbeatFlood flood;
  flood.scope = "dk";
  mm::HeartbeatUpdate update;
  update.table = "two";
  mm::HeartbeatSettings settings;
  settings.revision = "7";
  const char* const commands[] = {"status"};
  mm::HeartbeatConsole console;
  console.commands = commands;
  console.commandCount = 1;

  const mm::ErrorCounter errors[] = {{"uplink", 0}};
  mm::Heartbeat hb = theFixturesSample(errors, 1);
  hb.flood = &flood;
  hb.update = &update;
  hb.settings = &settings;
  hb.console = &console;
  hb.accessList = true;
  const std::string json = heartbeatJson(hb);
  const size_t atConsole = json.find("\"console\"");
  const size_t atAccessList = json.find("\"accessList\"");
  ASSERT_NE(std::string::npos, atConsole);
  ASSERT_NE(std::string::npos, atAccessList);
  EXPECT_LT(atConsole, atAccessList);
  EXPECT_NE(std::string::npos, json.find("\"accessList\":true}"));
  EXPECT_EQ(json.size() - 1, json.rfind('}'));
}

// The level each type needs on the repeater's own access list, which is the server's
// `AccessListJobs.LevelNeeded` read off `MyMesh` at the pin: the three reads need any entry, the
// console lines need admin, and the four that are never sent without a login need nothing because
// they are never asked. `clock.sync` and `acl.set` joined the console lines in task p1.36-102:
// each of them **is** a console line, and a job that makes no login now reads the repeater's clock
// off its first console reply rather than off a login's answer.
TEST(AccessList, TheLevelEachTypeNeedsIsTheServersTable) {
  for (const char* type : {"status", "telemetry", "neighbours"}) {
    EXPECT_EQ(mm::kPermReadOnly, mm::levelNeededOnTheEntry(type)) << type;
  }
  for (const char* type :
       {"config.read", "config.apply", "cli", "advert.request", "reboot", "clock.sync", "acl.set"}) {
    EXPECT_EQ(mm::kPermAdmin, mm::levelNeededOnTheEntry(type)) << type;
  }
  for (const char* type : {"password.set", "discover", "route.flood", "trace"}) {
    EXPECT_EQ(0u, mm::levelNeededOnTheEntry(type)) << type;
  }
  EXPECT_EQ(0u, mm::levelNeededOnTheEntry("a.type.nobody.has"));
  EXPECT_EQ(0u, mm::levelNeededOnTheEntry(nullptr));
}

// The claim's member, and the level beside it: `none` is read, any other word is read as absent,
// and the word alone is not enough - the level the claim carries has to meet what the type needs.
TEST(AccessList, TheClaimsWordIsReadAndTheLevelBesideItIsWeighed) {
  const auto claim = [](const char* type, const char* word, bool hasLevel, int level) {
    mm::ClaimedJob job;
    std::snprintf(job.type, sizeof job.type, "%s", type);
    job.loginNone = word != nullptr && std::strcmp(word, "none") == 0;
    job.hasAclLevel = hasLevel;
    job.aclLevel = level;
    return job;
  };
  const std::string own(64, 'a');

  // A claim that said nothing is every claim before this task.
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("status", nullptr, true, 3)));
  // A `status` at any level an entry can be granted at.
  EXPECT_TRUE(mm::entryMeetsTheNeed(claim("status", "none", true, 1)));
  EXPECT_TRUE(mm::entryMeetsTheNeed(claim("telemetry", "none", true, 2)));
  EXPECT_TRUE(mm::entryMeetsTheNeed(claim("neighbours", "none", true, 3)));
  // A console line at admin, and at nothing below it.
  EXPECT_TRUE(mm::entryMeetsTheNeed(claim("cli", "none", true, 3)));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("cli", "none", true, 2)));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("config.apply", "none", true, 1)));
  // A level of 0 is *this key should hold nothing* and meets nothing at all, and a claim with no
  // level meets nothing either.
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("status", "none", true, 0)));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("status", "none", false, 3)));
  // A type that is never sent without a login, whatever the claim says.
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("password.set", "none", true, 3)));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("discover", "none", true, 3)));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("route.flood", "none", true, 3)));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("trace", "none", true, 3)));

  // **`clock.sync` is a console line and may be claimed with the word** (task p1.36-102), at admin
  // and at nothing below it.
  EXPECT_TRUE(mm::entryMeetsTheNeed(claim("clock.sync", "none", true, 3), own.c_str()));
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("clock.sync", "none", true, 2), own.c_str()));

  // **And an `acl.set`, but only the removal of this exit node's own key.** The payload is part of
  // the question here and nowhere else: any other key is somebody else's grant or revoke, and our
  // own at a level above 0 is the one line that cannot be asked twice.
  const auto aclSet = [&claim](const char* key, int level) {
    mm::ClaimedJob job = claim("acl.set", "none", true, 3);
    job.hasAclSet = true;
    std::snprintf(job.aclSetKey, sizeof job.aclSetKey, "%s", key);
    job.aclSetLevel = level;
    return job;
  };
  EXPECT_TRUE(mm::entryMeetsTheNeed(aclSet(own.c_str(), 0), own.c_str()));
  EXPECT_TRUE(mm::entryMeetsTheNeed(aclSet(std::string(64, 'A').c_str(), 0), own.c_str()))
      << "the key is hex and the comparison is case-folded";
  EXPECT_FALSE(mm::entryMeetsTheNeed(aclSet(own.c_str(), 1), own.c_str())) << "our own key, raised rather than removed";
  EXPECT_FALSE(mm::entryMeetsTheNeed(aclSet(std::string(64, 'b').c_str(), 0), own.c_str())) << "somebody else's key";
  EXPECT_FALSE(mm::entryMeetsTheNeed(claim("acl.set", "none", true, 3), own.c_str())) << "no payload at all";
  // A caller that knows no key of its own cannot judge that clause, and every `acl.set` is refused
  // the word - which is where it was before this task.
  EXPECT_FALSE(mm::entryMeetsTheNeed(aclSet(own.c_str(), 0)));
}

// The result's member, last of all and after `regionLoad`: the two words, and nothing at all for
// a job that logged in as before - which is every result of every exit node until one says
// `accessList`.
TEST(AccessList, TheResultsWordIsLastAndAbsentFromAJobThatLoggedIn) {
  mm::JobReport r;
  r.clientId = "e7c8";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = 1790000000u;
  r.finishedAt = 1790000004u;
  r.transactions = 1;

  char out[1024];
  size_t n = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_EQ(std::string::npos, std::string(out, n).find("\"login\""));

  r.login = mm::kJobLoginNone;
  n = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(n, 0u);
  EXPECT_NE(std::string::npos, std::string(out, n).find(",\"login\":\"none\"}"));

  // After `regionLoad`, which was the last member before this task. The word here is the one this
  // firmware stopped writing in task p1.36-102 and the server still reads from an older agent, so
  // what is pinned is its bytes and its place and no longer a job of this build.
  r.login = mm::kJobLoginAfterSilence;
  r.regionLoad.closed(1, true, 7);
  n = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(n, 0u);
  const std::string json(out, n);
  const size_t atRegion = json.find("\"regionLoad\"");
  const size_t atLogin = json.find("\"login\"");
  ASSERT_NE(std::string::npos, atRegion);
  ASSERT_NE(std::string::npos, atLogin);
  EXPECT_LT(atRegion, atLogin);
  EXPECT_NE(std::string::npos, json.find(",\"login\":\"afterSilence\"}"));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
