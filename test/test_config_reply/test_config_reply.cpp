// The config-reply parser round-trips the .NET fixture JSON (tasks/phase-1/01): the same bytes
// MeshMaster.Contracts' tests wrote for HeartbeatReply and, since meshmaster.dk's task p4.3-71,
// for GET /agent/v1/config's AgentConfig are read here into the structs that mirror the records.
// The shapes spec/API.md section 3 gives are checked beside them: a field missing, a timestamp
// that is not one, a member a newer server added.

#include <gtest/gtest.h>

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include <agent/ConfigReply.h>
#include <agent/Iso8601.h>

#ifndef FIXTURES_DIR
#error "FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

std::string readOne(const std::string& dir, const char* name) {
  std::ifstream in(dir + "/" + name, std::ios::binary);
  std::ostringstream all;
  all << in.rdbuf();
  return all.str();
}

std::string readFixture(const char* name) { return readOne(FIXTURES_DIR, name); }

}  // namespace

TEST(HeartbeatReply, TheDotNetFixtureReadsIntoTheStructFieldForField) {
  const std::string json = readFixture("HeartbeatReply.json");
  ASSERT_FALSE(json.empty()) << "tests/fixtures/contracts/HeartbeatReply.json is missing - run tools/sync-fixtures.ps1";

  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_STREQ("2026-09-23T14:00:01Z", r.serverTime);
  EXPECT_EQ(1790172001u, r.serverTimeUnix);
  EXPECT_EQ(2, r.budget.maxTransactionsPerMinute);
  EXPECT_EQ(20, r.budget.minGapSeconds);
  EXPECT_EQ(30, r.pollIntervalS);
  EXPECT_TRUE(r.jobsWaiting);

  // And the fixture is exactly the record: nothing the struct knows is absent from the bytes.
  EXPECT_NE(std::string::npos, json.find("\"serverTime\""));
  EXPECT_NE(std::string::npos, json.find("\"maxTransactionsPerMinute\""));
  EXPECT_NE(std::string::npos, json.find("\"minGapSeconds\""));
  EXPECT_NE(std::string::npos, json.find("\"pollIntervalS\""));
  EXPECT_NE(std::string::npos, json.find("\"jobsWaiting\""));
}

TEST(HeartbeatReply, AMissingFieldIsRefusedByName) {
  const char* json = R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2},"pollIntervalS":30,"jobsWaiting":true})";
  mm::HeartbeatReply r;
  char err[128] = {0};
  EXPECT_FALSE(mm::parseHeartbeatReply(json, std::strlen(json), r, err, sizeof err));
  EXPECT_STREQ("missing or not a whole number: minGapSeconds", err);

  const char* noTime = R"({"budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":true})";
  EXPECT_FALSE(mm::parseHeartbeatReply(noTime, std::strlen(noTime), r, err, sizeof err));
  EXPECT_STREQ("missing: serverTime", err);

  const char* notJson = "<html>502 Bad Gateway</html>";
  EXPECT_FALSE(mm::parseHeartbeatReply(notJson, std::strlen(notJson), r, err, sizeof err));
  EXPECT_EQ(0, std::strncmp("not JSON: ", err, 10)) << err;
}

TEST(HeartbeatReply, AnUnknownMemberIsSkippedLikeTheDotNetSideDoes) {
  const char* json = R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20,"future":1},"pollIntervalS":120,"jobsWaiting":false,"newField":{"a":1}})";
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json, std::strlen(json), r, err, sizeof err)) << err;
  EXPECT_EQ(120, r.pollIntervalS);
  EXPECT_FALSE(r.jobsWaiting);
}

// ---- the ask in the reply (task p1.15-61; meshmaster.dk's task p4.42-244) ---------------------

TEST(UpdateAskReply, TheDotNetFixtureReadsIntoTheStructFieldForField) {
  const std::string json = readFixture("HeartbeatReplyUpdate.json");
  ASSERT_FALSE(json.empty())
      << "tests/fixtures/contracts/HeartbeatReplyUpdate.json is missing - run tools/sync-fixtures.ps1";

  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_STREQ("2026-09-23T14:00:01Z", r.serverTime);
  EXPECT_EQ(30, r.pollIntervalS);
  EXPECT_FALSE(r.jobsWaiting) << "the server hands an exit node no job while an update is out";
  ASSERT_TRUE(r.hasUpdate);
  EXPECT_FALSE(r.updateRefused);
  EXPECT_EQ(17, r.update.id);
  EXPECT_EQ(9, r.update.releaseId);
  EXPECT_STREQ("twinoak-exitnode-firmware", r.update.product);
  EXPECT_STREQ("0.8.0", r.update.version);
  EXPECT_STREQ("/agent/v1/firmware/9", r.update.base);
  EXPECT_STREQ("3b1f0c4e5d6a79880817a6b5c4d3e2f1a0b9c8d7e6f5041322314051607f8e9d", r.update.expectedSha256);
  EXPECT_EQ(1432000u, r.update.size);

  // And the member on its own is a file of its own, which the reply holds verbatim.
  std::string ask = readFixture("UpdateAsk.json");
  while (!ask.empty() && (ask.back() == '\n' || ask.back() == '\r')) ask.pop_back();
  ASSERT_FALSE(ask.empty());
  EXPECT_NE(std::string::npos, json.find(ask)) << "the reply does not hold UpdateAsk.json";
}

// Every other reply, which is nearly all of them: no member, and nothing of this is read.
TEST(UpdateAskReply, AReplyWithNoUpdateHasNoAsk) {
  const std::string json = readFixture("HeartbeatReply.json");
  ASSERT_FALSE(json.empty());
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_FALSE(r.hasUpdate);
  EXPECT_FALSE(r.updateRefused);
  EXPECT_EQ(0, r.update.id);
}

// An `update` object missing a member is **dropped with the reply still taken**: a reply refused
// whole would be a heartbeat that failed, a backoff, and in the end an exit node the server reads
// as offline over a member it is free not to send at all. The ask comes again in the next reply.
TEST(UpdateAskReply, AnUpdateThatIsNotOfTheShapeIsDroppedAndTheReplyIsStillTaken) {
  const char* const kMissingEach[] = {
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"releaseId":9,"product":"p","version":"0.8.0","base":"/b","expectedSha256":"ab","size":10}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"product":"p","version":"0.8.0","base":"/b","expectedSha256":"ab","size":10}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"releaseId":9,"version":"0.8.0","base":"/b","expectedSha256":"ab","size":10}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"releaseId":9,"product":"p","base":"/b","expectedSha256":"ab","size":10}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"releaseId":9,"product":"p","version":"0.8.0","expectedSha256":"ab","size":10}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"releaseId":9,"product":"p","version":"0.8.0","base":"/b","size":10}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"releaseId":9,"product":"p","version":"0.8.0","base":"/b","expectedSha256":"ab"}})",
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":"seventeen","releaseId":9,"product":"p","version":"0.8.0","base":"/b","expectedSha256":"ab","size":10}})",
  };
  for (const char* json : kMissingEach) {
    mm::HeartbeatReply r;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json, std::strlen(json), r, err, sizeof err)) << err << " for " << json;
    EXPECT_FALSE(r.hasUpdate) << json;
    EXPECT_TRUE(r.updateRefused) << json;
    EXPECT_EQ(30, r.pollIntervalS) << "the rest of the reply is still taken";
  }
}

// A member a newer server adds inside the ask is skipped, as every unknown member is.
TEST(UpdateAskReply, AnUnknownMemberInsideTheAskIsSkipped) {
  const char* json =
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":false,"update":{"id":17,"releaseId":9,"product":"p","version":"0.8.0","base":"/b","expectedSha256":"ab","size":10,"notes":"later"}})";
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json, std::strlen(json), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasUpdate);
  EXPECT_EQ(17, r.update.id);
}

// ---- the settings in the reply (task p1.25-77; meshmaster.dk's task p4.52-271) ---------------

namespace {

// A fixture's bytes less the one trailing newline the copied tree gives every file: what nests
// inside another envelope is the line and not the newline.
std::string withoutTheNewline(std::string text) {
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
  return text;
}

// A reply built around a member's own fixture bytes, so that what the parser is held to is the
// file and not a transcription of it: the four envelopes of the copied tree nest, and this is how
// the three inner ones are read here.
std::string replyAround(const std::string& settingsMember) {
  return std::string(
             R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,)"
             R"("minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":true,"settings":)") +
         settingsMember + "}";
}

}  // namespace

TEST(SettingsReplyMember, TheDotNetFixtureReadsIntoTheStructFieldForField) {
  const std::string json = readFixture("HeartbeatReplySettings.json");
  ASSERT_FALSE(json.empty())
      << "tests/fixtures/contracts/HeartbeatReplySettings.json is missing - run tools/sync-fixtures.ps1";

  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_STREQ("2026-09-23T14:00:01Z", r.serverTime);
  EXPECT_EQ(30, r.pollIntervalS);
  EXPECT_TRUE(r.jobsWaiting) << "a settings ask changes neither pollIntervalS nor jobsWaiting";
  ASSERT_TRUE(r.hasSettings);
  EXPECT_FALSE(r.settingsRefused);
  EXPECT_TRUE(r.settings.report);
  ASSERT_TRUE(r.settings.hasAsk);
  EXPECT_EQ(12, r.settings.ask.id);
  EXPECT_FALSE(r.settings.ask.truncated);
  ASSERT_EQ(3, r.settings.ask.count);
  ASSERT_EQ(&store, r.settings.ask.keys);
  EXPECT_STREQ("display.timeout", r.settings.ask.keys->key(0));
  EXPECT_STREQ("600", r.settings.ask.keys->value(0));
  EXPECT_STREQ("mqtt1.password", r.settings.ask.keys->key(1));
  EXPECT_STREQ("mqtt-pw-sample", r.settings.ask.keys->value(1));
  // The third key carries no value, which is **unset it**: a null member is left out by this
  // serializer, so absent is how a null reaches this end.
  EXPECT_STREQ("log.frames", r.settings.ask.keys->key(2));
  EXPECT_EQ(nullptr, r.settings.ask.keys->value(2));
  EXPECT_EQ(nullptr, r.settings.ask.keys->key(3)) << "past the end";

  // And the three inner envelopes are files of their own, which this reply holds verbatim. Each
  // is the whole of its file less the trailing newline every fixture of the copied tree has.
  const std::string member = withoutTheNewline(readFixture("SettingsReply.json"));
  const std::string ask = withoutTheNewline(readFixture("SettingsAsk.json"));
  const std::string value = withoutTheNewline(readFixture("SettingValue.json"));
  ASSERT_FALSE(member.empty());
  ASSERT_FALSE(ask.empty());
  ASSERT_FALSE(value.empty());
  EXPECT_NE(std::string::npos, json.find(member)) << "the reply does not hold SettingsReply.json";
  EXPECT_NE(std::string::npos, member.find(ask)) << "the member does not hold SettingsAsk.json";
  EXPECT_NE(std::string::npos, ask.find(value)) << "the ask does not hold SettingValue.json";
}

// Each of the three inner fixtures read on its own, through a reply built around its bytes: the
// member, the ask inside it, and one key of that ask.
TEST(SettingsReplyMember, EachInnerFixtureIsReadFromItsOwnBytes) {
  const std::string member = withoutTheNewline(readFixture("SettingsReply.json"));
  ASSERT_FALSE(member.empty());
  {
    const std::string json = replyAround(member);
    mm::SettingsAskKeys store;
    mm::HeartbeatReply r;
    r.settingsStore = &store;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
    ASSERT_TRUE(r.hasSettings);
    EXPECT_TRUE(r.settings.report);
    ASSERT_TRUE(r.settings.hasAsk);
    EXPECT_EQ(12, r.settings.ask.id);
    EXPECT_EQ(3, r.settings.ask.count);
  }
  // SettingsAsk.json as the `ask` of a member of this test's own making, and SettingValue.json as
  // the one key of a `set` array: the bytes of each file, read.
  {
    const std::string ask = withoutTheNewline(readFixture("SettingsAsk.json"));
    const std::string value = withoutTheNewline(readFixture("SettingValue.json"));
    ASSERT_FALSE(ask.empty());
    ASSERT_FALSE(value.empty());
    const std::string json = replyAround("{\"report\":false,\"ask\":" + ask + "}");
    mm::SettingsAskKeys store;
    mm::HeartbeatReply r;
    r.settingsStore = &store;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
    ASSERT_TRUE(r.hasSettings);
    EXPECT_FALSE(r.settings.report);
    ASSERT_EQ(3, r.settings.ask.count);
    EXPECT_STREQ("display.timeout", r.settings.ask.keys->key(0));

    const std::string one = replyAround("{\"report\":false,\"ask\":{\"id\":12,\"set\":[" + value + "]}}");
    mm::SettingsAskKeys oneStore;
    mm::HeartbeatReply s;
    s.settingsStore = &oneStore;
    ASSERT_TRUE(mm::parseHeartbeatReply(one.data(), one.size(), s, err, sizeof err)) << err;
    ASSERT_EQ(1, s.settings.ask.count);
    EXPECT_STREQ("display.timeout", s.settings.ask.keys->key(0));
    EXPECT_STREQ("600", s.settings.ask.keys->value(0));
  }
}

// Every other reply, which is nearly all of them: no member, and nothing of this is read. It is
// also **every** reply to a board that writes no `settings` of its own.
TEST(SettingsReplyMember, AReplyWithNoSettingsHasNone) {
  const std::string json = readFixture("HeartbeatReply.json");
  ASSERT_FALSE(json.empty());
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_FALSE(r.hasSettings);
  EXPECT_FALSE(r.settingsRefused);
  EXPECT_EQ(0, store.count);
}

// *Post me a report* on its own, with no ask: the common shape, and the one every first heartbeat
// of a board that writes the member gets.
TEST(SettingsReplyMember, AReportWantedWithNoAskIsTheMemberOnItsOwn) {
  const std::string json = replyAround("{\"report\":true}");
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasSettings);
  EXPECT_TRUE(r.settings.report);
  EXPECT_FALSE(r.settings.hasAsk);
  EXPECT_EQ(0, r.settings.ask.count);
}

// A `settings` object that is not of the shape is **dropped with the reply still taken**, for the
// update's own reason: a reply refused whole would be a heartbeat that failed, a backoff, and in
// the end an exit node the server reads as offline over a member it is free not to send at all.
TEST(SettingsReplyMember, ASettingsThatIsNotOfTheShapeIsDroppedAndTheReplyIsStillTaken) {
  const char* const kBad[] = {
      "{}",                                                     // no `report` at all
      "{\"report\":\"yes\"}",                                     // `report` is not a boolean
      "{\"report\":true,\"ask\":{\"set\":[{\"key\":\"a\"}]}}",        // the ask has no id
      "{\"report\":true,\"ask\":{\"id\":\"twelve\",\"set\":[]}}",     // an id that is not a number
      "{\"report\":true,\"ask\":{\"id\":12}}",                      // no `set` at all
      "{\"report\":true,\"ask\":{\"id\":12,\"set\":[{\"value\":\"6\"}]}}",  // a key with no name
      "{\"report\":true,\"ask\":{\"id\":12,\"set\":[{\"key\":\"a\",\"value\":6}]}}",  // a value that is not text
  };
  for (const char* member : kBad) {
    const std::string json = replyAround(member);
    mm::SettingsAskKeys store;
    mm::HeartbeatReply r;
    r.settingsStore = &store;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err << " for " << member;
    EXPECT_FALSE(r.hasSettings) << member;
    EXPECT_TRUE(r.settingsRefused) << member;
    EXPECT_EQ(30, r.pollIntervalS) << "the rest of the reply is still taken";
    EXPECT_EQ(0, store.count) << "nothing of a refused ask is left in the store: " << member;
  }
}

// An ask with nowhere to put its keys is dropped the same way: a caller that gave the loop no
// store takes no ask, and *post me a report* goes with it rather than arriving half read.
TEST(SettingsReplyMember, AnAskWithNoStoreIsDroppedAndTheReplyIsStillTaken) {
  const std::string json = readFixture("HeartbeatReplySettings.json");
  ASSERT_FALSE(json.empty());
  mm::HeartbeatReply r;  // no settingsStore
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_FALSE(r.hasSettings);
  EXPECT_TRUE(r.settingsRefused);
  EXPECT_EQ(30, r.pollIntervalS);

  // And a member with no ask in it still arrives for such a caller: there is nothing to put
  // anywhere.
  const std::string report = replyAround("{\"report\":true}");
  mm::HeartbeatReply s;
  ASSERT_TRUE(mm::parseHeartbeatReply(report.data(), report.size(), s, err, sizeof err)) << err;
  ASSERT_TRUE(s.hasSettings);
  EXPECT_TRUE(s.settings.report);
}

// An ask larger than the store carries is handed over **truncated** and not shortened in silence:
// *all of it or none* is the contract's rule, so such an ask is one a provider refuses whole, and
// a reader that could not say so would have it applied in part.
TEST(SettingsReplyMember, AnAskLargerThanTheStoreSaysSo) {
  // More keys than the store holds.
  std::string set = "[";
  for (int i = 0; i < mm::kMaxSettingsKeys + 4; i++) {
    if (i > 0) set += ",";
    set += "{\"key\":\"k";
    set += std::to_string(i);
    set += "\"}";
  }
  set += "]";
  {
    const std::string json = replyAround("{\"report\":false,\"ask\":{\"id\":12,\"set\":" + set + "}}");
    mm::SettingsAskKeys store;
    mm::HeartbeatReply r;
    r.settingsStore = &store;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
    ASSERT_TRUE(r.hasSettings);
    ASSERT_TRUE(r.settings.hasAsk);
    EXPECT_TRUE(r.settings.ask.truncated);
    EXPECT_EQ(mm::kMaxSettingsKeys, r.settings.ask.count);
  }
  // And more text than it holds: 48 keys at the contract's longest value are over two kilobytes.
  std::string wide = "[";
  for (int i = 0; i < mm::kMaxSettingsKeys; i++) {
    if (i > 0) wide += ",";
    wide += "{\"key\":\"" + std::string(mm::kMaxSettingKeyLen, 'k') + "\",\"value\":\"" +
            std::string(mm::kMaxSettingValueLen, 'v') + "\"}";
  }
  wide += "]";
  const std::string json = replyAround("{\"report\":false,\"ask\":{\"id\":12,\"set\":" + wide + "}}");
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.settings.hasAsk);
  EXPECT_TRUE(r.settings.ask.truncated);
  EXPECT_LT(r.settings.ask.count, mm::kMaxSettingsKeys);
  EXPECT_GT(r.settings.ask.count, 0);
}

// A name or a value longer than the server's own bound is **cut** rather than refused, as a
// config label is: the server never sends one, and a board that refused the reply over it would
// take itself off the air.
TEST(SettingsReplyMember, ANameOrValueOverTheServersBoundIsCut) {
  const std::string key(mm::kMaxSettingKeyLen + 20, 'k');
  const std::string value(mm::kMaxSettingValueLen + 20, 'v');
  const std::string json =
      replyAround("{\"report\":false,\"ask\":{\"id\":12,\"set\":[{\"key\":\"" + key + "\",\"value\":\"" + value + "\"}]}}");
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_EQ(1, r.settings.ask.count);
  EXPECT_EQ(mm::kMaxSettingKeyLen, std::strlen(r.settings.ask.keys->key(0)));
  EXPECT_EQ(mm::kMaxSettingValueLen, std::strlen(r.settings.ask.keys->value(0)));
}

// A member a newer server adds inside the ask is skipped, as every unknown member is.
TEST(SettingsReplyMember, AnUnknownMemberInsideTheAskIsSkipped) {
  const std::string json =
      replyAround(R"({"report":true,"ask":{"id":12,"set":[{"key":"a","value":"1","note":"later"}],"by":"someone"}})");
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasSettings);
  ASSERT_EQ(1, r.settings.ask.count);
  EXPECT_STREQ("a", r.settings.ask.keys->key(0));
}

// `wipe()` is what takes a secret's value out of the store, and it is a write and not a count
// set to zero: the loop calls it the moment the provider has been handed the ask.
TEST(SettingsReplyMember, WipeLeavesNoValueInTheStore) {
  const char* const kMarked = "s3cr3t-marker-value";
  const std::string json =
      replyAround(std::string(R"({"report":false,"ask":{"id":12,"set":[{"key":"mqtt1.password","value":")") +
                  kMarked + R"("}]}})");
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_EQ(1, r.settings.ask.count);
  EXPECT_STREQ(kMarked, r.settings.ask.keys->value(0));

  store.wipe();
  EXPECT_EQ(0, store.count);
  EXPECT_EQ(nullptr, store.key(0));
  EXPECT_EQ(std::string::npos, std::string(store.text, sizeof store.text).find(kMarked))
      << "the value is still in the store's text after a wipe";
}

// ---------------------------------------------------------------------------------------------
// `console`, the member of task p1.31-88. It reads like `settings`: an object the server may send
// or not, carrying an ask or nothing at all, and one that is not of the shape is dropped with the
// rest of the reply still taken.
// ---------------------------------------------------------------------------------------------

namespace {

// A reply built around the `console` member's own bytes, as replyAround() does for `settings`.
std::string replyAroundConsole(const std::string& consoleMember) {
  return std::string(
             R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,)"
             R"("minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":true,"console":)") +
         consoleMember + "}";
}

}  // namespace

TEST(ConsoleReplyMember, TheFixtureReadsIntoTheStructFieldForField) {
  const std::string json = readFixture("HeartbeatReplyConsole.json");
  ASSERT_FALSE(json.empty()) << "run tools/sync-fixtures.ps1";

  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_STREQ("2026-09-23T14:00:01Z", r.serverTime);
  EXPECT_EQ(15, r.pollIntervalS)
      << "the contract's own interval while an ask is out, which is what the fixture carries";
  EXPECT_TRUE(r.jobsWaiting) << "an ask is no reason to hold back the work that waits";
  ASSERT_TRUE(r.hasConsole);
  EXPECT_FALSE(r.consoleRefused);
  ASSERT_TRUE(r.console.hasAsk);
  EXPECT_EQ(31, r.console.ask.id);
  EXPECT_STREQ("status", r.console.ask.command);
}

// The three fixtures nest: the member's file is what sits under `console` in the reply's
// file, and the ask's file is what sits under `ask` in the member's. The parser is held to the
// files and not to a transcription of them.
TEST(ConsoleReplyMember, TheNestedFixturesAreTheMemberAndItsAsk) {
  const std::string member = withoutTheNewline(readFixture("ConsoleReply.json"));
  const std::string ask = withoutTheNewline(readFixture("ConsoleAsk.json"));
  ASSERT_FALSE(member.empty());
  ASSERT_FALSE(ask.empty());
  EXPECT_NE(std::string::npos, member.find(ask)) << "ConsoleReply.json nests ConsoleAsk.json";

  const std::string reply = withoutTheNewline(readFixture("HeartbeatReplyConsole.json"));
  EXPECT_NE(std::string::npos, reply.find(member))
      << "HeartbeatReplyConsole.json nests ConsoleReply.json";

  const std::string json = replyAroundConsole(member);
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.console.hasAsk);
  EXPECT_EQ(31, r.console.ask.id);
  EXPECT_STREQ("status", r.console.ask.command);
}

TEST(ConsoleReplyMember, AReplyWithNoConsoleHasNone) {
  const std::string json = readFixture("HeartbeatReply.json");
  ASSERT_FALSE(json.empty());
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_FALSE(r.hasConsole);
  EXPECT_FALSE(r.consoleRefused);
  EXPECT_FALSE(r.console.hasAsk);
}

// The member with no ask in it: *I have nothing for you this time*, and the shape every heartbeat
// of a board that writes the list gets back when no one is at the keyboard.
TEST(ConsoleReplyMember, AMemberWithNoAskIsTheServerHavingNothing) {
  const std::string json = replyAroundConsole("{}");
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasConsole);
  EXPECT_FALSE(r.consoleRefused);
  EXPECT_FALSE(r.console.hasAsk);
  EXPECT_EQ(0, r.console.ask.id);
  EXPECT_STREQ("", r.console.ask.command);
}

// A `console` that is not of the shape is **dropped with the reply still taken**, for the reason
// every optional member is: a reply refused whole would be a heartbeat that failed, a backoff, and
// in the end an exit node the server reads as offline over a member it is free not to send at all.
// An unprintable or over-long command is of that kind on purpose: nothing that could not be shown
// in a log line reaches one.
TEST(ConsoleReplyMember, AConsoleThatIsNotOfTheShapeIsDroppedAndTheReplyIsStillTaken) {
  const std::string tooLong(mm::kMaxConsoleCommandLen + 1, 'c');
  const std::string kBad[] = {
      R"({"ask":{"command":"status"}})",                 // the ask has no id
      R"({"ask":{"id":"thirty-one","command":"status"}})",  // an id that is not a number
      R"({"ask":{"id":31}})",                            // no command at all
      R"({"ask":{"id":31,"command":7}})",                // a command that is not text
      R"({"ask":{"id":31,"command":""}})",               // an empty command
      R"({"ask":{"id":31,"command":")" + tooLong + R"("}})",  // one over the bound
      R"({"ask":{"id":31,"command":"sta\tus"}})",        // a control character in it
      R"({"ask":{"id":31,"command":"status\u0007"}})",   // and one at the end of it
  };
  for (const std::string& member : kBad) {
    const std::string json = replyAroundConsole(member);
    mm::HeartbeatReply r;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err))
        << err << " for " << member;
    EXPECT_FALSE(r.hasConsole) << member;
    EXPECT_TRUE(r.consoleRefused) << member;
    EXPECT_FALSE(r.console.hasAsk) << member;
    EXPECT_EQ(30, r.pollIntervalS) << "the rest of the reply is still taken: " << member;
  }
}

// The bound itself is a command the server may send: the longest one of the contract reads whole.
TEST(ConsoleReplyMember, ACommandOfExactlyTheBoundIsTaken) {
  const std::string longest(mm::kMaxConsoleCommandLen, 'c');
  const std::string json = replyAroundConsole(R"({"ask":{"id":31,"command":")" + longest + R"("}})");
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasConsole);
  ASSERT_TRUE(r.console.hasAsk);
  EXPECT_EQ(longest, std::string(r.console.ask.command));
}

// A member a newer server adds inside the ask is skipped, as every unknown member is.
TEST(ConsoleReplyMember, AnUnknownMemberInsideTheAskIsSkipped) {
  const std::string json =
      replyAroundConsole(R"({"ask":{"id":31,"command":"status","by":"someone"},"note":"later"})");
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasConsole);
  ASSERT_TRUE(r.console.hasAsk);
  EXPECT_EQ(31, r.console.ask.id);
  EXPECT_STREQ("status", r.console.ask.command);
}

// `console` and `settings` are read side by side: a reply may carry both, and neither takes the
// other's place.
TEST(ConsoleReplyMember, AReplyMayCarryBothAConsoleAndASettings) {
  const char* const json =
      R"({"serverTime":"2026-09-23T14:00:01Z","budget":{"maxTransactionsPerMinute":2,)"
      R"("minGapSeconds":20},"pollIntervalS":30,"jobsWaiting":true,)"
      R"("settings":{"report":true},"console":{"ask":{"id":31,"command":"mesh"}}})";
  mm::SettingsAskKeys store;
  mm::HeartbeatReply r;
  r.settingsStore = &store;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json, std::strlen(json), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasSettings);
  EXPECT_TRUE(r.settings.report);
  ASSERT_TRUE(r.hasConsole);
  ASSERT_TRUE(r.console.hasAsk);
  EXPECT_STREQ("mesh", r.console.ask.command);
}

// ---- the log followed (task p1.31-89) --------------------------------------------------------

// `follow` is the member's second thing and a **state**: true in every reply while a person is
// following this board's log, absent otherwise, with or without an ask beside it.
TEST(ConsoleReplyFollow, TheFixtureIsTheMemberOfAFollowAndReadsIntoTheStruct) {
  const std::string member = withoutTheNewline(readFixture("ConsoleReplyFollow.json"));
  ASSERT_FALSE(member.empty()) << "run tools/sync-fixtures.ps1";
  const std::string json = replyAroundConsole(member);
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasConsole);
  EXPECT_FALSE(r.consoleRefused);
  EXPECT_TRUE(r.console.follow);
  EXPECT_FALSE(r.console.hasAsk) << "a follow needs no ask beside it";
}

TEST(ConsoleReplyFollow, ItIsReadWithAnAskBesideItAndWithout) {
  const std::string both = replyAroundConsole(R"({"ask":{"id":31,"command":"status"},"follow":true})");
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(both.data(), both.size(), r, err, sizeof err)) << err;
  ASSERT_TRUE(r.hasConsole);
  EXPECT_TRUE(r.console.follow);
  ASSERT_TRUE(r.console.hasAsk);
  EXPECT_EQ(31, r.console.ask.id);

  // And the ask's own member, as task p1.31-88 wrote it, says nothing about a follow.
  const std::string askOnly = replyAroundConsole(R"({"ask":{"id":31,"command":"status"}})");
  mm::HeartbeatReply ask;
  ASSERT_TRUE(mm::parseHeartbeatReply(askOnly.data(), askOnly.size(), ask, err, sizeof err)) << err;
  ASSERT_TRUE(ask.hasConsole);
  EXPECT_FALSE(ask.console.follow) << "no `follow` is nobody following";

  // `false` written out is the same thing said twice, and is read as said.
  const std::string off = replyAroundConsole(R"({"follow":false})");
  mm::HeartbeatReply stopped;
  ASSERT_TRUE(mm::parseHeartbeatReply(off.data(), off.size(), stopped, err, sizeof err)) << err;
  ASSERT_TRUE(stopped.hasConsole);
  EXPECT_FALSE(stopped.console.follow);
}

// A `follow` that is not a boolean is not of the shape: the member is dropped with the reply still
// taken, as a bad ask is, and the loop then leaves a follow exactly as it was rather than ending it
// on a member it could not read.
TEST(ConsoleReplyFollow, AFollowThatIsNotABooleanDropsTheMemberAndTheReplyIsStillTaken) {
  for (const char* bad : {R"({"follow":"yes"})", R"({"follow":1})",
                          R"({"ask":{"id":31,"command":"status"},"follow":"yes"})"}) {
    const std::string json = replyAroundConsole(bad);
    mm::HeartbeatReply r;
    char err[128] = {0};
    ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err << " for " << bad;
    EXPECT_FALSE(r.hasConsole) << bad;
    EXPECT_TRUE(r.consoleRefused) << bad;
    EXPECT_FALSE(r.console.follow) << bad;
    EXPECT_EQ(30, r.pollIntervalS) << "the rest of the reply is still taken: " << bad;
  }
}

// And a bad ask takes the follow down with it: the member says nothing at all, which is not the
// same as saying nobody is following.
TEST(ConsoleReplyFollow, AMemberWhoseAskIsNotOfTheShapeCarriesNoFollowEither) {
  const std::string json = replyAroundConsole(R"({"ask":{"id":31},"follow":true})");
  mm::HeartbeatReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseHeartbeatReply(json.data(), json.size(), r, err, sizeof err)) << err;
  EXPECT_FALSE(r.hasConsole);
  EXPECT_TRUE(r.consoleRefused);
  EXPECT_FALSE(r.console.follow);
}

TEST(AgentConfig, TheConfigAnswerOfApiSection3ReadsIntoTheStruct) {
  // AgentConfig(long AgentId, string Label, string Transport, AgentBudget Budget, int PollIntervalS,
  // DateTime ServerTime), serialised camelCase like every envelope.
  const char* json = R"({"agentId":17,"label":"Window at Grenaa","transport":"onboard","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"serverTime":"2026-09-28T12:03:14.5000000Z"})";
  mm::AgentConfig c;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseAgentConfig(json, std::strlen(json), c, err, sizeof err)) << err;
  EXPECT_EQ(17, c.agentId);
  EXPECT_STREQ("Window at Grenaa", c.label);
  EXPECT_STREQ("onboard", c.transport);
  EXPECT_EQ(2, c.budget.maxTransactionsPerMinute);
  EXPECT_EQ(20, c.budget.minGapSeconds);
  EXPECT_EQ(30, c.pollIntervalS);
  EXPECT_STREQ("2026-09-28T12:03:14.5000000Z", c.serverTime);
  EXPECT_EQ(1790596994u, c.serverTimeUnix);
}

TEST(AgentConfig, TheDotNetFixtureReadsIntoTheStruct) {
  const std::string fixture = readFixture("AgentConfig.json");
  ASSERT_FALSE(fixture.empty())
      << "tests/fixtures/contracts/AgentConfig.json is missing - run tools/sync-fixtures.ps1";
  mm::AgentConfig c;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseAgentConfig(fixture.c_str(), fixture.size(), c, err, sizeof err)) << err;
  EXPECT_EQ(3, c.agentId);
  EXPECT_STREQ("TwinOak Risskov companion", c.label);
  EXPECT_STREQ("onboard", c.transport);
  EXPECT_EQ(2, c.budget.maxTransactionsPerMinute);
  EXPECT_EQ(20, c.budget.minGapSeconds);
  EXPECT_EQ(30, c.pollIntervalS);
  EXPECT_EQ(1790172001u, c.serverTimeUnix);
}

TEST(AgentConfig, AMissingFieldIsRefusedByName) {
  const char* json = R"({"agentId":17,"label":"x","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"serverTime":"2026-09-28T12:03:14Z"})";
  mm::AgentConfig c;
  char err[128] = {0};
  EXPECT_FALSE(mm::parseAgentConfig(json, std::strlen(json), c, err, sizeof err));
  EXPECT_STREQ("missing: transport", err);

  const char* badTime = R"({"agentId":17,"label":"x","transport":"onboard","budget":{"maxTransactionsPerMinute":2,"minGapSeconds":20},"pollIntervalS":30,"serverTime":"yesterday"})";
  EXPECT_FALSE(mm::parseAgentConfig(badTime, std::strlen(badTime), c, err, sizeof err));
  EXPECT_STREQ("serverTime is not a UTC timestamp", err);
}

TEST(Iso8601, ParsesTheServersShapesAndRefusesOthers) {
  uint32_t t = 0;
  EXPECT_TRUE(mm::parseUtc("1970-01-01T00:00:00Z", t));
  EXPECT_EQ(0u, t);
  EXPECT_TRUE(mm::parseUtc("2026-09-23T14:00:01Z", t));
  EXPECT_EQ(1790172001u, t);
  EXPECT_TRUE(mm::parseUtc("2026-09-23T14:00:01.1234567Z", t));
  EXPECT_EQ(1790172001u, t);
  EXPECT_TRUE(mm::parseUtc("2026-09-23T14:00:01+00:00", t));
  EXPECT_EQ(1790172001u, t);
  EXPECT_TRUE(mm::parseUtc("2024-02-29T23:59:59Z", t));
  EXPECT_EQ(1709251199u, t);

  EXPECT_FALSE(mm::parseUtc("2026-09-23 14:00:01Z", t));
  EXPECT_FALSE(mm::parseUtc("2026-09-23T14:00:01", t));
  EXPECT_FALSE(mm::parseUtc("2026-09-23T14:00:01+02:00", t));
  EXPECT_FALSE(mm::parseUtc("2026-13-23T14:00:01Z", t));
  EXPECT_FALSE(mm::parseUtc("2026-02-30T14:00:01Z", t));
  EXPECT_FALSE(mm::parseUtc("2026-09-23T24:00:01Z", t));
  EXPECT_FALSE(mm::parseUtc("2026-09-23T14:00:01.Z", t));
  EXPECT_FALSE(mm::parseUtc("", t));
  EXPECT_FALSE(mm::parseUtc(nullptr, t));
}

TEST(ObservationsReply, TheAnswerToABatchIsHowManyWereTakenAndWhetherItWasSeenBefore) {
  const char* json = R"({"accepted":17,"duplicate":false})";
  mm::ObservationsReply r;
  char err[128] = {0};
  ASSERT_TRUE(mm::parseObservationsReply(json, std::strlen(json), r, err, sizeof err)) << err;
  EXPECT_EQ(17, r.accepted);
  EXPECT_FALSE(r.duplicate);

  const char* again = R"({"accepted":0,"duplicate":true})";
  ASSERT_TRUE(mm::parseObservationsReply(again, std::strlen(again), r, err, sizeof err)) << err;
  EXPECT_EQ(0, r.accepted);
  EXPECT_TRUE(r.duplicate);

  const char* missing = R"({"accepted":0})";
  EXPECT_FALSE(mm::parseObservationsReply(missing, std::strlen(missing), r, err, sizeof err));
  EXPECT_STREQ("missing or not a boolean: duplicate", err);
}

TEST(Iso8601, FormatsRoundTrip) {
  char out[32];
  mm::formatUtc(1790172001u, out, sizeof out);
  EXPECT_STREQ("2026-09-23T14:00:01Z", out);
  mm::formatUtc(0, out, sizeof out);
  EXPECT_STREQ("1970-01-01T00:00:00Z", out);
  mm::formatClock(1790172001u, out, sizeof out);
  EXPECT_STREQ("14:00:01", out);

  for (uint32_t t = 1700000000u; t < 1900000000u; t += 86399u * 7u + 13u) {
    mm::formatUtc(t, out, sizeof out);
    uint32_t back = 0;
    ASSERT_TRUE(mm::parseUtc(out, back)) << out;
    EXPECT_EQ(t, back) << out;
  }
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
