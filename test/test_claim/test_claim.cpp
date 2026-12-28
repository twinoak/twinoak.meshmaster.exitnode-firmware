// The claim: `POST /agent/v1/jobs/claim {"max":2}` and what comes back.
//
// What comes back is **tests/fixtures/contracts/ClaimResponse.json**, the envelope
// MeshMaster.Contracts' own round-trip test wrote, whose one job is ClaimedJob.json verbatim
// (the fixtures' README says the nested pair is one object). The recorded reply below is that
// file with two more jobs spliced into its array - the telemetry of the status-and-telemetry
// pair the server schedules in one slot, and a third the server sent anyway - because the three
// things a claim has to honour are `max`, `leaseUntil` and `groupWith`, and `max` needs more
// jobs than the sample carries. Nothing of the envelope itself is written out here any more.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <agent/Iso8601.h>
#include <agent/JobEnvelopes.h>

#ifndef FIXTURES_DIR
#error "FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif
#ifndef AHEAD_FIXTURES_DIR
#error "AHEAD_FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

namespace fs = std::filesystem;

std::string read(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  EXPECT_TRUE(in.good()) << "cannot read " << path;
  std::ostringstream all;
  all << in.rdbuf();
  std::string text = all.str();
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
  return text;
}

std::string fixture(const std::string& name) { return read(fs::path(FIXTURES_DIR) / (name + ".json")); }
// A fixture that waits for meshmaster.dk's side (tests/fixtures/contracts-ahead/README.md).
std::string waiting(const std::string& name) { return read(fs::path(AHEAD_FIXTURES_DIR) / (name + ".json")); }

// The second job of the pair: telemetry for the same repeater, grouped with the first, at class
// `acl` - which is the material these four types ever carry, the granted level and no secret.
const char* kSecondJob =
    "{\"id\":12346,\"type\":\"telemetry\",\"repeater\":{\"id\":17,\"label\":\"Grenaa Chimney #1\","
    "\"publicKey\":\"a1b2\"},\"credentialClass\":\"acl\",\"leaseUntil\":\"2026-09-18T10:02:03Z\","
    "\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},\"payload\":{},\"credential\":{\"acl\":1},"
    "\"path\":{\"hops\":[\"a1\",\"7f\"],\"source\":\"advert\",\"learnedAt\":\"2026-09-18T10:00:00Z\"},"
    "\"idempotencyKey\":\"schedule:17:telemetry:2026-09-18T10:00Z\",\"groupWith\":[12345]}";

// A third job the server sent anyway: a claim asked for two takes two.
const char* kThirdJob =
    "{\"id\":12999,\"type\":\"trace\",\"repeater\":{\"id\":18,\"label\":\"Risskov Water Tower\","
    "\"publicKey\":\"c3d4\"},\"credentialClass\":\"none\",\"leaseUntil\":\"2026-09-18T10:02:03Z\","
    "\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},\"payload\":{}}";

// ClaimResponse.json with the two jobs above spliced in after its own. The file ends in
// `]}` - its jobs array and then the envelope - and that is where they go.
std::string recordedClaim() {
  const std::string response = fixture("ClaimResponse");
  const std::string tail = "]}";
  EXPECT_GT(response.size(), tail.size());
  EXPECT_EQ(response.size() - tail.size(), response.rfind(tail))
      << "ClaimResponse.json no longer ends in its jobs array";
  return response.substr(0, response.size() - tail.size()) + "," + kSecondJob + "," + kThirdJob + tail;
}

uint32_t at(const char* iso) {
  uint32_t epoch = 0;
  EXPECT_TRUE(mm::parseUtc(iso, epoch)) << iso;
  return epoch;
}

TEST(Claim, TheRequestIsTheOneFieldTheServerReads) {
  char out[32];
  const std::size_t len = mm::writeClaimRequest(mm::kClaimMax, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"max\":2}");
}

// The two members after `max` are optional and are left out when there is nothing to say, so the
// body of the first claim of a wake - and of every claim a board that does not sleep makes - is
// `ClaimRequest.json`'s one field, unmoved by task p1.20-69.
TEST(Claim, AClaimThatStatesNothingElseIsTheFixtureStillMaxAlone) {
  char out[64];
  const std::size_t len = mm::writeClaimRequest(4, out, sizeof out, /*transactionsLeft=*/-1);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("ClaimRequest")) << "the copied fixture is {\"max\":4}";
}

// And a wake's later claim states what is left of the transactions its heartbeat proposed, after
// `max` and in that order: the waiting fixture of task p1.20-69, byte for byte.
TEST(Claim, AWakesLaterClaimStatesWhatIsLeftAndIsTheWaitingFixture) {
  char out[64];
  const std::size_t len = mm::writeClaimRequest(mm::kClaimMax, out, sizeof out, /*transactionsLeft=*/17);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("ClaimRequestLeft"));
  EXPECT_EQ(std::string(out, len), "{\"max\":2,\"transactionsLeft\":17}");
}

// Nought is a number and is stated: a wake with nothing left says so rather than saying nothing,
// which is a different thing to the server.
TEST(Claim, NothingLeftIsStatedAsNoughtAndNotLeftOut) {
  char out[64];
  const std::size_t len = mm::writeClaimRequest(1, out, sizeof out, /*transactionsLeft=*/0);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"max\":1,\"transactionsLeft\":0}");
}

// `holding` is the claim's last member and this library writes it in **every** claim: the ids of
// the results this exit node keeps and has not had taken, oldest first. One id is the waiting
// fixture of task p1.20-70, byte for byte.
TEST(Claim, AClaimSaysWhatThisExitNodeHoldsAndIsTheWaitingFixture) {
  char out[mm::kMaxClaimRequestLen];
  const long long held[] = {12345};
  const std::size_t len = mm::writeClaimRequest(mm::kClaimMax, out, sizeof out, /*transactionsLeft=*/-1, held, 1);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("ClaimRequestHolding"));
  EXPECT_EQ(std::string(out, len), "{\"max\":2,\"holding\":[12345]}");
}

// And **nothing held is `[]`, not nothing said**: an empty list tells the server this exit node
// holds no job, where leaving the member out tells it this agent does not say - and only on the
// first does it hand a lease back (meshmaster.dk's task p4.47-254). This is the body of all but
// the rarest claim this firmware makes.
TEST(Claim, NothingHeldIsAnEmptyListAndNotALeftOutMember) {
  char out[mm::kMaxClaimRequestLen];
  const std::size_t len = mm::writeClaimRequest(mm::kClaimMax, out, sizeof out, /*transactionsLeft=*/-1,
                                                /*holding=*/nullptr, /*holdingCount=*/0);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("ClaimRequestHoldingNothing"));
  EXPECT_EQ(std::string(out, len), "{\"max\":2,\"holding\":[]}");

  // A count below 0 is the member left out, which is `ClaimRequest.json` to the byte: the one
  // thing this library never writes, and what a consumer that says nothing writes.
  const std::size_t silent = mm::writeClaimRequest(mm::kClaimMax, out, sizeof out, /*transactionsLeft=*/-1,
                                                   /*holding=*/nullptr, /*holdingCount=*/-1);
  ASSERT_GT(silent, 0u);
  EXPECT_EQ(std::string(out, silent), "{\"max\":2}");
}

// Both members, in the order API §3 gives them: `transactionsLeft` after `max`, `holding` last.
TEST(Claim, BothOptionalMembersGoInTheOrderTheContractGivesThem) {
  char out[mm::kMaxClaimRequestLen];
  const long long held[] = {12345, 12346};
  const std::size_t len = mm::writeClaimRequest(mm::kClaimMax, out, sizeof out, /*transactionsLeft=*/17, held, 2);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"max\":2,\"transactionsLeft\":17,\"holding\":[12345,12346]}");
}

// The buffer the WiFi client gives this call (src/agent/AgentClient.cpp) holds the longest body it
// can write; a request that does not fit is refused whole rather than cut in half.
TEST(Claim, ARequestThatDoesNotFitIsRefusedRatherThanCutInHalf) {
  char out[64];
  EXPECT_EQ(mm::writeClaimRequest(mm::kClaimMax, out, sizeof out, 2147483647), 39u);
  char tiny[16];
  EXPECT_EQ(mm::writeClaimRequest(mm::kClaimMax, tiny, sizeof tiny, 17), 0u);
  // And `kMaxClaimRequestLen` is the bound that makes that unreachable in the client: the longest
  // body there is - both members, every id the result buffer can hold, and the widest integers
  // they can be - fits it with room to spare, so no claim this library can make is ever refused.
  long long full[mm::kClaimHoldingMax];
  for (int i = 0; i < mm::kClaimHoldingMax; i++) full[i] = -9223372036854775807LL - 1;
  char widest[mm::kMaxClaimRequestLen];
  const std::size_t len =
      mm::writeClaimRequest(mm::kClaimMax, widest, sizeof widest, 2147483647, full, mm::kClaimHoldingMax);
  EXPECT_GT(len, 0u) << "the longest claim this library can write does not fit kMaxClaimRequestLen";
  EXPECT_LE(len, mm::kMaxClaimRequestLen);
  // A list longer than the library can hold is cut to the bound rather than overrunning it: the
  // commas are the one after `max` and the seven between eight ids.
  const std::size_t bounded =
      mm::writeClaimRequest(1, widest, sizeof widest, -1, full, mm::kClaimHoldingMax + 4);
  ASSERT_GT(bounded, 0u);
  EXPECT_EQ(std::count(widest, widest + bounded, ','), mm::kClaimHoldingMax);
}

TEST(Claim, TheFixtureResponseIsReadAsItArrives) {
  // The file's own bytes, parsed: one job, the server's clock, and the job inside it is
  // ClaimedJob.json - which is what every test below reads field for field.
  std::string reply = fixture("ClaimResponse");
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  EXPECT_EQ(count, 1);
  EXPECT_EQ(serverTime, at("2026-09-18T10:00:03Z"));
  EXPECT_EQ(jobs[0].id, 12345);
  EXPECT_STREQ(jobs[0].type, "status");
  EXPECT_NE(std::string::npos, fixture("ClaimResponse").find(fixture("ClaimedJob")))
      << "ClaimResponse.json does not hold ClaimedJob.json";
}

TEST(Claim, AClaimOfTwoTakesTwoHoweverManyTheServerSent) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  EXPECT_EQ(count, 2) << "the reply carried three; the claim asked for two";
  EXPECT_EQ(serverTime, at("2026-09-18T10:00:03Z"));
  EXPECT_EQ(jobs[0].id, 12345);
  EXPECT_EQ(jobs[1].id, 12346);
}

TEST(Claim, TheFixtureJobReadsFieldForField) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  ASSERT_GE(count, 1);
  const mm::ClaimedJob& job = jobs[0];
  EXPECT_EQ(job.id, 12345);
  EXPECT_STREQ(job.type, "status");
  EXPECT_EQ(job.repeaterId, 17);
  EXPECT_STREQ(job.repeaterLabel, "Grenaa Chimney #1");
  EXPECT_STREQ(job.repeaterKey, "a1b2");
  EXPECT_EQ(job.credentialClass, mm::CredentialClass::Guest);
  EXPECT_EQ(job.leaseUntil, at("2026-09-18T10:02:03Z"));
  // meshmaster.dk's own numbers since its task p4.32-187, measured on 12 November 2026: about
  // one try with no reply for every try that was answered, and on four of six repeaters the
  // longest answered round trip within half a second of the wait. They are the claim's and not
  // this library's - `ClaimedJob`'s own defaults are still 4 000 and 8 000, for a claim that
  // carries no `timeouts` member at all, which this parser allows and the server never does.
  EXPECT_EQ(job.perHopMs, 8000);
  EXPECT_EQ(job.loginMs, 16000);
  EXPECT_TRUE(job.hasPath);
  ASSERT_EQ(job.pathCount, 2);
  EXPECT_STREQ(job.pathHops[0], "a1");
  EXPECT_STREQ(job.pathHops[1], "7f");
  // And no way home: this server writes `path.home` in no claim yet (meshmaster.dk's task
  // p4.65-297, deliverable 5), so every claim on the air reads exactly as it read before task
  // p1.34-98.
  EXPECT_FALSE(job.hasPathHome);
  EXPECT_EQ(job.pathHomeCount, 0);
  EXPECT_STREQ(job.idempotencyKey, "schedule:17:status:2026-09-18T10:00Z");
  ASSERT_EQ(job.groupCount, 1);
  EXPECT_EQ(job.groupWith[0], 12346);
  // The fixture's credential is a guest password, which no job this firmware runs ever asks for:
  // the four read types run at none, guest or acl, and only the acl level ever travels here.
  EXPECT_FALSE(job.hasAclLevel);
}

TEST(Claim, TheAclLevelIsTheOnlyMaterialTheseTypesCarry) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  ASSERT_EQ(count, 2);
  EXPECT_EQ(jobs[1].credentialClass, mm::CredentialClass::Acl);
  EXPECT_TRUE(jobs[1].hasAclLevel);
  EXPECT_EQ(jobs[1].aclLevel, mm::kPermReadOnly);
}

// The pre-task-60 shape of an acl credential: a flag rather than a level. The level is what the
// restore of a later task needs, so a flag is read as the read-only a grant starts at.
TEST(Claim, TheOlderAclFlagIsReadAsTheLevelAGrantStartsAt) {
  std::string reply =
      "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":7,\"type\":\"status\","
      "\"repeater\":{\"id\":1,\"label\":\"x\",\"publicKey\":\"ab\"},\"credentialClass\":\"acl\","
      "\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},"
      "\"payload\":{},\"credential\":{\"acl\":true}}]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  ASSERT_EQ(count, 1);
  EXPECT_TRUE(jobs[0].hasAclLevel);
  EXPECT_EQ(jobs[0].aclLevel, mm::kPermReadOnly);
}

// `groupWith` is what makes a claimed pair one login: the two jobs of the recorded claim name
// each other, and a job for another repeater is nobody's group.
TEST(Claim, GroupWithNamesTheJobsThatShareALogin) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  ASSERT_EQ(count, 2);
  EXPECT_TRUE(mm::sharesLogin(jobs[0], jobs[1]));
  EXPECT_TRUE(mm::sharesLogin(jobs[1], jobs[0]));
  EXPECT_FALSE(mm::sharesLogin(jobs[0], jobs[0]));
  EXPECT_STREQ(jobs[0].repeaterKey, jobs[1].repeaterKey) << "one repeater, so one session either way";

  mm::ClaimedJob other;
  other.id = 999;
  EXPECT_FALSE(mm::sharesLogin(jobs[0], other));
}

// The lease is a deadline, and the board reads it as one: a claim taken at 10:00:03 with a lease
// to 10:02:03 has two minutes of work in it, and a lease already in the past has none.
TEST(Claim, TheLeaseIsWhatBoundsAJobsWork) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  ASSERT_EQ(count, 2);
  for (int i = 0; i < count; i++) {
    EXPECT_EQ(jobs[i].leaseUntil, at("2026-09-18T10:02:03Z"));
    EXPECT_GT(jobs[i].leaseUntil, serverTime);
    EXPECT_EQ(jobs[i].leaseUntil - serverTime, 120u);
  }
  EXPECT_LT(at("2026-09-18T10:02:03Z"), at("2026-09-18T10:05:00Z")) << "a lease that has run out is in the past";
}

TEST(Claim, AnEmptyClaimIsNotAFailure) {
  std::string reply = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 1;
  uint32_t serverTime = 0;
  char err[96] = {0};
  EXPECT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  EXPECT_EQ(count, 0);
}

TEST(Claim, AReplyThatIsNotAClaimIsRefusedByName) {
  struct Case {
    const char* json;
    const char* says;
  };
  const Case cases[] = {
      {"not json at all", "not JSON"},
      {"{\"jobs\":[]}", "serverTime"},
      {"{\"serverTime\":\"2026-09-18T10:00:03Z\"}", "jobs"},
      {"{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"type\":\"status\"}]}", "id"},
      {"{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":1}]}", "type"},
      {"{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":1,\"type\":\"status\"}]}", "repeater"},
  };
  for (const Case& c : cases) {
    std::string body = c.json;
    mm::ClaimedJob jobs[mm::kClaimMax];
    int count = 0;
    uint32_t serverTime = 0;
    char err[96] = {0};
    EXPECT_FALSE(mm::parseClaimResponse(&body[0], body.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                        sizeof err))
        << c.json;
    EXPECT_NE(std::string(err).find(c.says), std::string::npos) << c.json << " said: " << err;
  }
}

// The claim is atomic and the server decides the class, so a job this firmware cannot run has to
// be recognised after it is claimed rather than before. It is answered `unsupported` at no
// transaction - "this firmware does not have what the job asked for" - which is also the one
// outcome that moves nothing in the server's reachability, and a transaction that never happened
// must teach the router nothing (EXIT-NODES §3).
TEST(Claim, AJobThisFirmwareCannotRunIsRecognisedBeforeAnythingIsSent) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err,
                                     sizeof err))
      << err;
  ASSERT_EQ(count, 2);

  char why[200] = {0};
  // The fixture's job is guest class with a guest password (task 04): a repeater nobody has
  // associated, read with its guest password, which the claim carries.
  EXPECT_TRUE(mm::canRun(jobs[0], why, sizeof why)) << why;
  EXPECT_TRUE(jobs[0].credential.hasGuestPassword);

  // The acl-class telemetry beside it is exactly what this firmware does.
  EXPECT_TRUE(mm::canRun(jobs[1], why, sizeof why));
  EXPECT_STREQ(why, "");

  // The class table of JobTypes.CredentialClasses: a status at admin runs, a trace at anything
  // but none does not, the three password types at admin alone.
  mm::ClaimedJob admin = jobs[1];
  admin.credentialClass = mm::CredentialClass::Admin;
  EXPECT_TRUE(mm::canRun(admin, why, sizeof why)) << why;
  mm::ClaimedJob aclTrace = jobs[1];
  std::snprintf(aclTrace.type, sizeof aclTrace.type, "trace");
  EXPECT_FALSE(mm::canRun(aclTrace, why, sizeof why));
  for (const char* type : {"discover", "acl.set", "config.read"}) {
    mm::ClaimedJob job = jobs[1];
    std::snprintf(job.type, sizeof job.type, "%s", type);
    EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << type << " at acl";
    job.credentialClass = mm::CredentialClass::Admin;
    EXPECT_TRUE(mm::canRun(job, why, sizeof why)) << type << " at admin: " << why;
  }

  mm::ClaimedJob unknown = jobs[1];
  std::snprintf(unknown.type, sizeof unknown.type, "config.write");
  EXPECT_FALSE(mm::canRun(unknown, why, sizeof why));
  EXPECT_NE(std::string(why).find("no handler"), std::string::npos) << why;

  mm::ClaimedJob keyless = jobs[1];
  keyless.repeaterKey[0] = 0;
  EXPECT_FALSE(mm::canRun(keyless, why, sizeof why));
  EXPECT_NE(std::string(why).find("public key"), std::string::npos) << why;
}

// The three types any login is answered, at every class the server may send them at - and
// `neighbours` is one of them since task p1.2-10. The firmware this project pins checks no
// permission at all on REQ_TYPE_GET_NEIGHBOURS (examples/simple_repeater/MyMesh.cpp:276 at
// a2921870, against :262's `sender->isAdmin()` for the access list), and meshmaster.dk's task
// p4.7-94 now sends the job at class `guest` for a pair made at the guest door - which this
// board answered `unsupported` before, where the Pi agent answered the list
// (EXIT-NODES §7's table, "the binary neighbours request answers any login at d9296435").
TEST(Claim, TheReadsRunAtGuestAclAndAdmin) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  char why[200] = {0};
  for (const char* type : {"status", "telemetry", "neighbours"}) {
    mm::ClaimedJob job = jobs[1];
    std::snprintf(job.type, sizeof job.type, "%s", type);
    // The guest-class job is a pair with no grant: jobs[1] carries `{"acl": true}`, and a guest
    // login from a key that holds a grant is refused whatever its type (task p4.1-60, below).
    job.hasAclLevel = false;
    job.aclLevel = 0;
    for (mm::CredentialClass c : {mm::CredentialClass::Guest, mm::CredentialClass::Acl, mm::CredentialClass::Admin}) {
      job.credentialClass = c;
      EXPECT_TRUE(mm::canRun(job, why, sizeof why)) << type << " at " << mm::credentialClassName(c) << ": " << why;
    }
    // And `none` is not one of them: these three need a login, and class none carries none.
    job.credentialClass = mm::CredentialClass::None;
    EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << type << " at none";
    EXPECT_NE(std::string(why).find("class none"), std::string::npos) << why;
  }

  // The grant rule still stands over the new class: a guest `neighbours` through a pair that
  // holds a grant on the repeater is refused here, because the login would demote the entry.
  mm::ClaimedJob granted = jobs[1];
  std::snprintf(granted.type, sizeof granted.type, "neighbours");
  granted.credentialClass = mm::CredentialClass::Guest;
  ASSERT_TRUE(granted.hasAclLevel) << "the fixture's acl-class job carries a grant";
  EXPECT_FALSE(mm::canRun(granted, why, sizeof why));
  EXPECT_NE(std::string(why).find("grant"), std::string::npos) << why;

  // `config.read` at guest is refused as it always was: the admin password, and nothing less.
  mm::ClaimedJob read = jobs[1];
  std::snprintf(read.type, sizeof read.type, "config.read");
  read.hasAclLevel = false;
  read.credentialClass = mm::CredentialClass::Guest;
  EXPECT_FALSE(mm::canRun(read, why, sizeof why));
  EXPECT_NE(std::string(why).find("class guest"), std::string::npos) << why;
}

// `discover` at the guest door (task p1.4-14). The server sends the pairing step of a guest pair
// at class `guest` since its task p4.7-94 (`JobTypes.CredentialClasses`: `Discover => [Guest,
// Admin]`), because a guest login teaches the path like any other and a repeater whose owner never
// set a guest password answers a blank one at guest; this board answered `unsupported` where the
// .NET agent logged in, which ended meshmaster.dk's association 9 `failed` on 11 October 2026
// before anything went on the air. `acl` and `none` stay refused, and so does everything else
// this firmware answers to admin alone.
TEST(Claim, DiscoverRunsAtGuestAndAtAdminAndAtNothingElse) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  char why[200] = {0};

  mm::ClaimedJob job = jobs[1];
  std::snprintf(job.type, sizeof job.type, "discover");
  // The guest door makes no grant, so the claim carries no `acl` level for such a pair.
  job.hasAclLevel = false;
  job.aclLevel = 0;
  for (mm::CredentialClass c : {mm::CredentialClass::Guest, mm::CredentialClass::Admin}) {
    job.credentialClass = c;
    EXPECT_TRUE(mm::canRun(job, why, sizeof why)) << "discover at " << mm::credentialClassName(c) << ": " << why;
  }
  for (mm::CredentialClass c : {mm::CredentialClass::Acl, mm::CredentialClass::None}) {
    job.credentialClass = c;
    EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << "discover at " << mm::credentialClassName(c);
    EXPECT_NE(std::string(why).find("cannot run at class"), std::string::npos) << why;
  }

  // The grant rule stands over the new class as it does over `neighbours`: a guest login from a
  // key that holds a grant would demote the entry, so a claim carrying both is refused here.
  job.credentialClass = mm::CredentialClass::Guest;
  job.hasAclLevel = true;
  job.aclLevel = 1;
  EXPECT_FALSE(mm::canRun(job, why, sizeof why));
  EXPECT_NE(std::string(why).find("grant"), std::string::npos) << why;

  // And the two reads beside it in task 04 are untouched: the admin password, and nothing less.
  for (const char* type : {"acl.set", "config.read"}) {
    mm::ClaimedJob other = jobs[1];
    std::snprintf(other.type, sizeof other.type, "%s", type);
    other.hasAclLevel = false;
    other.credentialClass = mm::CredentialClass::Guest;
    EXPECT_FALSE(mm::canRun(other, why, sizeof why)) << type << " at guest";
    EXPECT_NE(std::string(why).find("class guest"), std::string::npos) << why;
  }
}

// What the server actually sends for a pair the guest door made at its empty form: a job at class
// `guest` with **no `credential` object at all** (`AgentProtocol`: "the job goes out with none and
// the agent logs in blank"). It parses to no password, no `acl` level - so the grant rule above
// cannot trip on it - and it runs.
TEST(Claim, AGuestJobTheServerSentWithNoCredentialAtAllIsRunnable) {
  std::string reply =
      "{\"serverTime\":\"2026-10-11T18:30:00Z\",\"jobs\":[{\"id\":9001,\"type\":\"discover\","
      "\"repeater\":{\"id\":10,\"label\":\"Foreign repeater\",\"publicKey\":\"a1b2\"},"
      "\"credentialClass\":\"guest\",\"leaseUntil\":\"2026-10-11T18:40:00Z\","
      "\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},\"payload\":{}}]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 1);
  EXPECT_EQ(jobs[0].credentialClass, mm::CredentialClass::Guest);
  EXPECT_FALSE(jobs[0].credential.hasGuestPassword) << "the claim carried no credential object";
  EXPECT_FALSE(jobs[0].credential.hasAdminPassword);
  EXPECT_FALSE(jobs[0].hasAclLevel) << "the guest door makes no grant, so there is none to demote";
  EXPECT_STREQ(jobs[0].credentialCandidate, "") << "no candidate, so the rotation probe stays out of it";
  char why[200] = {0};
  EXPECT_TRUE(mm::canRun(jobs[0], why, sizeof why)) << why;
}

// Every type of API §3, in JobTypes.All's order - which is the order AgentHeartbeat.json carries
// them, so test_envelopes holds the heartbeat's bytes to the fixture with this very list.
// `route.flood` is the fourteenth and is **last**, which is where a type the server adds goes
// (task p1.29-86): the thirteen before it keep the places they had, so a server reading an older
// board's heartbeat reads the same list it always read.
TEST(Claim, TheFourteenTypesAreTheOnesThisFirmwareAdvertisesInTheFixturesOrder) {
  ASSERT_EQ(mm::kJobTypeCount, 14);
  const char* expected[] = {"status",   "telemetry",      "neighbours", "config.read",  "config.apply", "cli",
                            "trace",    "discover",       "advert.request", "clock.sync", "password.set",
                            "acl.set",  "reboot",         "route.flood"};
  for (int i = 0; i < mm::kJobTypeCount; i++) {
    EXPECT_STREQ(mm::kJobTypes[i], expected[i]) << i;
    EXPECT_TRUE(mm::isKnownJobType(mm::kJobTypes[i]));
  }
  EXPECT_FALSE(mm::isKnownJobType("config.write"));
  EXPECT_FALSE(mm::isKnownJobType(nullptr));
}


// ---------------------------------------------------------------------------------------------
// The firmware level in a claim (task p1.36-103; meshmaster.dk's task p4.66-301)

// **ClaimedJobFirmwareLevel.json**, read with the firmware's own
// parser: the `none` claim with `,"firmwareLevel":2` before its closing brace, which is the
// contract's own line about the bytes. `ClaimedJobLoginNone.json` beside it - the same claim without
// the member - is what a server that knows no level sends, and it must read as *nothing is known*.
TEST(Claim, TheFirmwareLevelOfTheFixtureIsReadAndAbsentIsNothingKnown) {
  const std::string head = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[";
  std::string reply = head + fixture("ClaimedJobFirmwareLevel") + "," + fixture("ClaimedJobLoginNone") + "]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);

  EXPECT_TRUE(jobs[0].loginNone) << "the level travels beside the word, and the fixture carries both";
  EXPECT_TRUE(jobs[0].hasFirmwareLevel);
  EXPECT_EQ(jobs[0].firmwareLevel, 2);
  EXPECT_TRUE(jobs[0].hasAclLevel) << "and the rest of the claim is the claim it was";
  EXPECT_EQ(jobs[0].aclLevel, 3);

  EXPECT_TRUE(jobs[1].loginNone);
  EXPECT_FALSE(jobs[1].hasFirmwareLevel) << "no member at all is nothing known about the level";
  EXPECT_EQ(jobs[1].firmwareLevel, 0);
}

// Anything that is not a number is read as absent, which is what every claim said before the
// member existed: a word, a null, a `true`, and a number no `FIRMWARE_VER_LEVEL` can be.
TEST(Claim, AFirmwareLevelThatIsNotAByteIsReadAsAbsent) {
  const std::string head = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[";
  const std::string common =
      ",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"acl\","
      "\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},"
      "\"payload\":{},\"credential\":{\"acl\":3},\"login\":\"none\",\"firmwareLevel\":";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  for (const char* value : {"\"2\"", "null", "true", "-1", "256", "1000000"}) {
    std::string one = head + "{\"id\":44,\"type\":\"cli\"" + common + value + "}]}";
    ASSERT_TRUE(mm::parseClaimResponse(&one[0], one.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
        << value << ": " << err;
    ASSERT_EQ(count, 1) << value;
    EXPECT_FALSE(jobs[0].hasFirmwareLevel) << value << " is not a level";
    EXPECT_TRUE(jobs[0].loginNone) << value << ": and the rest of the claim is still read";
  }
  // The levels a login reply can really carry are read, 0 among them: 0 is *this repeater does not
  // reflect the prefix*, which is a thing to be told and not the absence of being told it.
  for (const char* value : {"0", "1", "2", "255"}) {
    std::string one = head + "{\"id\":45,\"type\":\"cli\"" + common + value + "}]}";
    ASSERT_TRUE(mm::parseClaimResponse(&one[0], one.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
        << value << ": " << err;
    ASSERT_EQ(count, 1) << value;
    EXPECT_TRUE(jobs[0].hasFirmwareLevel) << value;
    EXPECT_EQ(std::to_string(jobs[0].firmwareLevel), value);
  }
}

// ---------------------------------------------------------------------------------------------
// route.flood (task p1.29-86; meshmaster.dk's task p4.58-282)

// The payload is **RouteFloodPayload.json**: one optional member, a region's name for this one flood. Read here with the
// firmware's own parser, with the scope and without it.
TEST(Claim, TheRouteFloodPayloadsScopeIsReadAndAbsentIsNoScopeAtAll) {
  const std::string head = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[";
  const std::string common =
      ",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"guest\","
      "\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},\"payload\":";

  std::string reply = head + "{\"id\":40,\"type\":\"route.flood\"" + common + fixture("RouteFloodPayload") + "}," +
                      "{\"id\":41,\"type\":\"route.flood\"" + common + "{}}]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);

  EXPECT_TRUE(jobs[0].hasFloodScope);
  EXPECT_STREQ(jobs[0].floodScope, "dk-jylland");
  EXPECT_FALSE(jobs[1].hasFloodScope) << "no `scope` member at all is the exit node's own scope";
  EXPECT_STREQ(jobs[1].floodScope, "");

  // A name no region has is **kept** and refused at the mesh, not dropped here: dropping it would
  // make "a scope this board cannot send in" look like "no scope was named", and the flood would
  // go out in this board's own and be reported `ok`.
  for (const char* named : {"*", "", "$private", "dk nowhere"}) {
    std::string one = head + "{\"id\":42,\"type\":\"route.flood\"" + common + "{\"scope\":\"" + named + "\"}}]}";
    ASSERT_TRUE(mm::parseClaimResponse(&one[0], one.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
        << err;
    ASSERT_EQ(count, 1);
    EXPECT_TRUE(jobs[0].hasFloodScope) << named;
    EXPECT_STREQ(jobs[0].floodScope, named);
  }
}

// Its class is `acl` or `guest` and nothing else (the contract): `admin` would put the admin
// password on the air to measure a route and rewrite this key's entry to admin doing it, and
// `none` has no login to make.
TEST(Claim, ARouteFloodRunsAtAclAndAtGuestAndAtNeitherOfTheOtherTwo) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  char why[200] = {0};

  mm::ClaimedJob job = jobs[1];  // the acl-class job of the pair, with its granted level
  std::snprintf(job.type, sizeof job.type, "%s", "route.flood");
  EXPECT_TRUE(mm::canRun(job, why, sizeof why)) << "at acl: " << why;
  job.credentialClass = mm::CredentialClass::Guest;
  job.hasAclLevel = false;  // the guest door makes no grant, and a guest login with one is refused
  EXPECT_TRUE(mm::canRun(job, why, sizeof why)) << "at guest: " << why;
  job.credentialClass = mm::CredentialClass::Admin;
  EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << "at admin";
  EXPECT_NE(std::string(why).find("route.flood"), std::string::npos) << why;
  job.credentialClass = mm::CredentialClass::None;
  EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << "at none";
}

// The six writes run at admin and at nothing less (JobTypes.CredentialClasses).
TEST(Claim, TheWritesRunAtAdminAlone) {
  std::string reply = recordedClaim();
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  char why[200] = {0};
  for (const char* type : {"config.apply", "cli", "advert.request", "clock.sync", "password.set", "reboot"}) {
    mm::ClaimedJob job = jobs[1];
    std::snprintf(job.type, sizeof job.type, "%s", type);
    EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << type << " at acl";
    job.credentialClass = mm::CredentialClass::Guest;
    EXPECT_FALSE(mm::canRun(job, why, sizeof why)) << type << " at guest";
    job.credentialClass = mm::CredentialClass::Admin;
    EXPECT_TRUE(mm::canRun(job, why, sizeof why)) << type << " at admin: " << why;
  }
}

// The writes' payloads (task 05), each the contract fixture: ConfigApplyPayload.json's plan,
// CliPayload.json's command, AdvertRequestPayload.json's flood, PasswordSetPayload.json's field
// - and the new password beside the login material in the credential, never in the payload.
TEST(Claim, TheWritesPayloadsAreRead) {
  const std::string head = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[";
  const std::string common =
      ",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"admin\","
      "\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},\"payload\":";

  std::string reply = head + "{\"id\":30,\"type\":\"config.apply\"" + common + fixture("ConfigApplyPayload") +
                      ",\"credential\":{\"adminPassword\":\"hunter2\",\"acl\":1}}," + "{\"id\":31,\"type\":\"cli\"" + common +
                      fixture("CliPayload") + ",\"credential\":{\"adminPassword\":\"hunter2\"}}]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);

  const mm::ConfigApplyPlan& plan = jobs[0].apply;
  EXPECT_FALSE(plan.refused) << plan.refusedWhy;
  ASSERT_EQ(plan.commandCount, 2);
  EXPECT_STREQ(plan.commands[0].key, "advert.interval");
  EXPECT_STREQ(plan.commands[0].command, "set advert.interval 240");
  EXPECT_EQ(plan.commands[0].lineCount, 0) << "a plain set: one line, expecting OK";
  EXPECT_STREQ(plan.commands[1].key, "repeat");
  EXPECT_STREQ(plan.commands[1].command, "set repeat on");
  EXPECT_STREQ(plan.planHash, "3f2a9c0d1e4b5a6f7c8d9e0f1a2b3c4d");
  EXPECT_TRUE(jobs[0].hasAclLevel) << "the granted level rides beside the admin password";

  EXPECT_TRUE(jobs[1].hasCliCommand);
  EXPECT_STREQ(jobs[1].cliCommand, "neighbors");
  EXPECT_FALSE(jobs[1].cliCommandTooLong);
  EXPECT_FALSE(jobs[1].apply.refused) << "a job that is not an apply carries no plan and refuses nothing";

  // An apply's regions entry: its lines, with what each expects and the one that escapes.
  std::string regions =
      head + "{\"id\":32,\"type\":\"config.apply\"" + common +
      "{\"commands\":[{\"key\":\"regions\",\"command\":\"region load\",\"lines\":[{\"line\":\"region load\",\"expect\":null,"
      "\"escape\":false},{\"line\":\" dk F\",\"expect\":null,\"escape\":false},{\"line\":\" \",\"expect\":\"OK - loaded\","
      "\"escape\":true},{\"line\":\"region default dk\",\"expect\":\"default scope is now\"},{\"line\":\"region save\","
      "\"expect\":\"OK\"}]}],\"planHash\":\"abc\"}" +
      ",\"credential\":{\"adminPassword\":\"hunter2\"}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&regions[0], regions.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 1);
  ASSERT_EQ(jobs[0].apply.commandCount, 1);
  ASSERT_EQ(jobs[0].apply.commands[0].lineCount, 5);
  EXPECT_STREQ(jobs[0].apply.lineText(0), "region load");
  EXPECT_EQ(jobs[0].apply.lineExpect(0), nullptr);
  EXPECT_STREQ(jobs[0].apply.lineText(2), " ");
  EXPECT_STREQ(jobs[0].apply.lineExpect(2), "OK - loaded");
  EXPECT_TRUE(jobs[0].apply.lines[2].escape);
  EXPECT_STREQ(jobs[0].apply.lineExpect(3), "default scope is now");
  EXPECT_FALSE(jobs[0].apply.lines[3].escape);

  // advert.request's flood (true when absent), password.set's field and the new password, and
  // the candidate word of an unverified credential.
  std::string small = head + "{\"id\":33,\"type\":\"advert.request\"" + common + fixture("AdvertRequestPayload") +
                      ",\"credential\":{\"adminPassword\":\"hunter2\"}}," + "{\"id\":34,\"type\":\"password.set\"" + common +
                      fixture("PasswordSetPayload") +
                      ",\"credential\":{\"adminPassword\":\"hunter2\",\"newPassword\":\"Rotated-1\",\"candidate\":\"new\"}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&small[0], small.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);
  EXPECT_TRUE(jobs[0].advertFlood);
  EXPECT_EQ(jobs[1].passwordField, mm::PasswordField::Admin);
  EXPECT_STREQ(mm::passwordFieldName(jobs[1].passwordField), "adminPassword");
  EXPECT_TRUE(jobs[1].credential.hasNewPassword);
  EXPECT_STREQ(jobs[1].credential.newPassword, "Rotated-1");
  EXPECT_FALSE(jobs[1].credential.newPasswordCut);
  EXPECT_STREQ(jobs[1].credentialCandidate, "new");
  EXPECT_STREQ(jobs[0].credentialCandidate, "");

  std::string zerohop = head + "{\"id\":35,\"type\":\"advert.request\"" + common + "{\"flood\":false}" +
                        ",\"credential\":{\"adminPassword\":\"hunter2\"}}," + "{\"id\":36,\"type\":\"password.set\"" + common +
                        "{\"field\":\"guestPassword\"},\"credential\":{\"adminPassword\":\"hunter2\",\"newPassword\":\"sixteen-chars-xx\"}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&zerohop[0], zerohop.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  EXPECT_FALSE(jobs[0].advertFlood);
  EXPECT_EQ(jobs[1].passwordField, mm::PasswordField::Guest);
  EXPECT_TRUE(jobs[1].credential.newPasswordCut) << "sixteen bytes: the firmware keeps fifteen, and the runner refuses to send it";

  // A plan this firmware cannot hold is refused by name, inside the job: the claim still parses.
  std::string big = head + "{\"id\":37,\"type\":\"config.apply\"" + common + "{\"commands\":[";
  for (int i = 0; i <= mm::kMaxApplyCommands; i++) {
    big += std::string(i > 0 ? "," : "") + "{\"key\":\"k" + std::to_string(i) + "\",\"command\":\"set k 1\"}";
  }
  big += "]},\"credential\":{\"adminPassword\":\"hunter2\"}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&big[0], big.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err)) << err;
  EXPECT_TRUE(jobs[0].apply.refused);
  EXPECT_NE(std::string(jobs[0].apply.refusedWhy).find("more than"), std::string::npos) << jobs[0].apply.refusedWhy;

  std::string none = head + "{\"id\":38,\"type\":\"config.apply\"" + common + "{}" + ",\"credential\":{\"adminPassword\":\"hunter2\"}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&none[0], none.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err)) << err;
  EXPECT_TRUE(jobs[0].apply.refused);
  EXPECT_NE(std::string(jobs[0].apply.refusedWhy).find("no plan"), std::string::npos);
}

// The two payloads that say something (task 04): a config.read's keys and an acl.set's entry.
// The samples are the contract fixtures, ConfigReadPayload.json and AclSetPayload.json.
TEST(Claim, TheConfigReadAndAclSetPayloadsAreRead) {
  std::string reply = std::string("{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[") +
                      "{\"id\":20,\"type\":\"config.read\",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},"
                      "\"credentialClass\":\"admin\",\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,"
                      "\"loginMs\":8000},\"payload\":" +
                      fixture("ConfigReadPayload") + ",\"credential\":{\"adminPassword\":\"hunter2\",\"acl\":1}}," +
                      "{\"id\":21,\"type\":\"acl.set\",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},"
                      "\"credentialClass\":\"admin\",\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,"
                      "\"loginMs\":8000},\"payload\":" +
                      fixture("AclSetPayload") + ",\"credential\":{\"adminPassword\":\"hunter2\"}}]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);

  EXPECT_TRUE(jobs[0].hasConfigKeys);
  ASSERT_EQ(jobs[0].configKeyCount, 3);
  EXPECT_STREQ(jobs[0].configKeys[0], "name");
  EXPECT_STREQ(jobs[0].configKeys[1], "advert.interval");
  EXPECT_STREQ(jobs[0].configKeys[2], "flood.max");
  EXPECT_TRUE(jobs[0].hasAclLevel);
  EXPECT_EQ(jobs[0].aclLevel, 1) << "the granted level travels beside the admin password (task 60)";
  EXPECT_FALSE(jobs[0].hasAclSet);

  EXPECT_TRUE(jobs[1].hasAclSet);
  EXPECT_STREQ(jobs[1].aclSetKey, "a1b2c3d4e5f60718");
  EXPECT_EQ(jobs[1].aclSetLevel, 1);
  EXPECT_FALSE(jobs[1].hasConfigKeys) << "an empty or absent list is the default list";

  // An empty `keys` is the default list too, and a key list past the table is refused by name.
  std::string empty =
      "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":22,\"type\":\"config.read\",\"repeater\":{\"id\":17,"
      "\"label\":\"x\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"admin\",\"leaseUntil\":\"2026-09-18T10:02:03Z\","
      "\"payload\":{\"keys\":[]}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&empty[0], empty.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  EXPECT_FALSE(jobs[0].hasConfigKeys);
  // The cap is 32 since task p1.3-12: meshmaster.dk's task p4.9-102 makes the daily read carry
  // every key the Configuration tab shows, about twenty-six on a V3 at v1.17, and twenty refused
  // it. At the cap the claim parses whole; one past it is refused by name, which is the sentence
  // the server reads.
  const auto claimOfKeys = [](long long id, int keys) {
    std::string text =
        "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":" + std::to_string(id) +
        ",\"type\":\"config.read\",\"repeater\":{\"id\":17,"
        "\"label\":\"x\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"admin\",\"leaseUntil\":\"2026-09-18T10:02:03Z\","
        "\"payload\":{\"keys\":[";
    for (int i = 0; i < keys; i++) text += std::string(i > 0 ? "," : "") + "\"k" + std::to_string(i) + "\"";
    return text + "]}}]}";
  };

  ASSERT_EQ(mm::kMaxConfigKeys, 32);
  std::string atTheCap = claimOfKeys(23, mm::kMaxConfigKeys);
  ASSERT_TRUE(
      mm::parseClaimResponse(&atTheCap[0], atTheCap.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 1);
  EXPECT_TRUE(jobs[0].hasConfigKeys);
  EXPECT_EQ(jobs[0].configKeyCount, mm::kMaxConfigKeys);
  EXPECT_STREQ(jobs[0].configKeys[0], "k0");
  EXPECT_STREQ(jobs[0].configKeys[mm::kMaxConfigKeys - 1], "k31");

  std::string tooMany = claimOfKeys(24, mm::kMaxConfigKeys + 1);
  EXPECT_FALSE(
      mm::parseClaimResponse(&tooMany[0], tooMany.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err));
  EXPECT_STREQ(err, "a config.read asks for more keys than this firmware can read in one job");
}

// JobCredential.json is the one sample no real claim ever sends: all five fields at once,
// where a claim carries the material of one credential class (the fixtures' README says so). It
// is here as a **shape** - every field's spelling and type, which is where a hand-written parser
// goes wrong - and not as a plausible message, so what it is held to is that each field is read
// into the place that field has, and nothing is read into the wrong one.
TEST(Claim, TheCredentialFixtureIsAShapeAndEveryFieldOfItIsRead) {
  std::string reply =
      std::string("{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":24,\"type\":\"password.set\","
                  "\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},"
                  "\"credentialClass\":\"admin\",\"leaseUntil\":\"2026-09-18T10:02:03Z\","
                  "\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},\"payload\":") +
      fixture("PasswordSetPayload") + ",\"credential\":" + fixture("JobCredential") + "}]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 1);
  const mm::ClaimedJob& job = jobs[0];

  // The three passwords, each in its own buffer, whole: the sample's values are fifteen
  // characters and fewer since meshmaster.dk's task p4.15-131, which is all a repeater keeps
  // (`RepeaterPassword.MaxLength` there, `char password[16]` in its firmware), so nothing of a
  // claim the server can really send is cut. **The cut path has its own long passwords** and
  // not this fixture: `sixteen-chars-xx` above and in test_credentials, because a sample that
  // was cut was an example of the lock-out p4.15-131 closed rather than of the shape - and this
  // end still cuts one that arrives and says so (Credentials.h, LoginSequence.cpp's noteCut).
  EXPECT_TRUE(job.credential.hasGuestPassword);
  EXPECT_STREQ(job.credential.guestPassword, "guest-pw-sample");
  EXPECT_FALSE(job.credential.guestPasswordCut);
  EXPECT_TRUE(job.credential.hasAdminPassword);
  EXPECT_STREQ(job.credential.adminPassword, "admin-pw-sample");
  EXPECT_FALSE(job.credential.adminPasswordCut);
  EXPECT_TRUE(job.credential.hasNewPassword);
  EXPECT_STREQ(job.credential.newPassword, "new-pw-sample");
  EXPECT_FALSE(job.credential.newPasswordCut);
  EXPECT_EQ(std::strlen(job.credential.guestPassword), mm::kMaxPasswordLen)
      << "the longest of the three is exactly what a repeater keeps";

  // The granted level and the candidate word beside them.
  EXPECT_TRUE(job.hasAclLevel);
  EXPECT_EQ(job.aclLevel, 1);
  EXPECT_STREQ(job.credentialCandidate, "new");

  // And the payload names the field only - the value it sets travels in the credential above.
  EXPECT_EQ(job.passwordField, mm::PasswordField::Admin);
}

// StatusPayload.Version (meshmaster.dk's task p4.3-68). The payload is the only place the claim
// says it, and absent is "read it": tests/fixtures/contracts/StatusPayload.json is `{}` for that
// reason, and so is ClaimedJob.json's payload. What the firmware then does with the field is
// readsOwnerInfo(), which test_job_results holds to both answers.
TEST(Claim, TheStatusPayloadsVersionIsReadAndAbsentMeansReadIt) {
  std::string reply = fixture("ClaimResponse");
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 1);
  EXPECT_TRUE(jobs[0].statusVersion) << "the fixture's payload is {} - an older server, and that means read it";

  std::string quiet =
      std::string("{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":25,\"type\":\"status\","
                  "\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},"
                  "\"credentialClass\":\"acl\",\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"payload\":") +
      fixture("StatusPayload") +
      ",\"credential\":{\"acl\":1}},"
      "{\"id\":26,\"type\":\"status\",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},"
      "\"credentialClass\":\"acl\",\"leaseUntil\":\"2026-09-18T10:02:03Z\","
      "\"payload\":{\"version\":false},\"credential\":{\"acl\":1}}]}";
  ASSERT_TRUE(mm::parseClaimResponse(&quiet[0], quiet.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);
  EXPECT_TRUE(jobs[0].statusVersion);
  EXPECT_FALSE(jobs[1].statusVersion);
}

// ---------------------------------------------------------------------------------------------
// A read that asks no `ver` and no `board` (task p1.39-107; meshmaster.dk's task p4.74-337)

// **ClaimedJobConfigReadNoFacts.json**, the fixture that waits, read with the firmware's own
// parser: one key, and `facts` false. `ClaimedJob.json` beside it is a claim that has never heard
// of the member, and it reads as the read every claim was.
TEST(Claim, TheNoFactsFixtureIsReadAsOneKeyAndNoFacts) {
  const std::string head = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[";
  std::string reply = head + waiting("ClaimedJobConfigReadNoFacts") + "," + fixture("ClaimedJob") + "]}";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  ASSERT_TRUE(mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
      << err;
  ASSERT_EQ(count, 2);

  EXPECT_STREQ(jobs[0].type, "config.read");
  EXPECT_TRUE(jobs[0].hasConfigKeys);
  ASSERT_EQ(jobs[0].configKeyCount, 1);
  EXPECT_STREQ(jobs[0].configKeys[0], "name");
  EXPECT_FALSE(jobs[0].configFacts) << "the payload says facts false";
  EXPECT_EQ(jobs[0].id, 12345) << "and the rest of the claim is the claim it was";

  EXPECT_TRUE(jobs[1].configFacts) << "a claim that says nothing is the read with ver and board";
}

// Only a `false` is read. No member, `true`, and everything that is not a boolean are the read
// that asks both lines - which is what an agent that does not know the member does - and a
// `false` in the payload of another type is read by nobody.
TEST(Claim, OnlyAFalseInAConfigReadsPayloadTurnsTheFactsOff) {
  const std::string head = "{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":44,\"type\":\"";
  const std::string common =
      "\",\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"admin\","
      "\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":4000,\"loginMs\":8000},"
      "\"credential\":{\"adminPassword\":\"hunter2\"},\"payload\":";
  mm::ClaimedJob jobs[mm::kClaimMax];
  int count = 0;
  uint32_t serverTime = 0;
  char err[96] = {0};
  const auto parse = [&](const char* type, const char* payload) {
    std::string one = head + type + common + payload + "}]}";
    EXPECT_TRUE(mm::parseClaimResponse(&one[0], one.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
        << payload << ": " << err;
    EXPECT_EQ(count, 1) << payload;
  };
  for (const char* payload :
       {"{\"keys\":[\"name\"]}", "{\"keys\":[\"name\"],\"facts\":true}", "{\"keys\":[\"name\"],\"facts\":null}",
        "{\"keys\":[\"name\"],\"facts\":\"false\"}", "{\"keys\":[\"name\"],\"facts\":0}",
        "{\"keys\":[\"name\"],\"facts\":{}}", "{}"}) {
    parse("config.read", payload);
    EXPECT_TRUE(jobs[0].configFacts) << payload << " is not a false";
  }
  parse("config.read", "{\"facts\":false,\"keys\":[\"name\"]}");
  EXPECT_FALSE(jobs[0].configFacts) << "wherever the member stands in the payload";
  EXPECT_EQ(jobs[0].configKeyCount, 1);
  parse("config.read", "{\"facts\":false}");
  EXPECT_FALSE(jobs[0].configFacts) << "and with no list of its own";
  EXPECT_FALSE(jobs[0].hasConfigKeys);

  parse("status", "{\"facts\":false}");
  EXPECT_TRUE(jobs[0].configFacts) << "a status's payload is not a config.read's";
}

}  // namespace

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
