// The contract is the .NET agent's: what this firmware POSTs to /agent/v1/jobs/{id}/result is
// held against tests/fixtures/contracts **byte for byte**, for the samples MeshMaster.Contracts'
// own round-trip tests wrote those fixtures from. A difference is a bug in the firmware, not a
// second dialect.
//
// Two checks per record, and they are not the same one: the fixture says the *shape* - the field
// order, the camelCase, the nulls left out, the numbers as System.Text.Json writes them - and
// the second test says the *values*, built from the transcribed repeater bytes of
// tests/fixtures/companion and compared with what MeshMaster.Agent.Tests asserts for them.

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <agent/Airtime.h>
#include <agent/Iso8601.h>
#include <agent/JobEnvelopes.h>
#include <agent/JobResults.h>
#include <agent/JobRunner.h>
#include <agent/ResultBuffer.h>

#ifndef FIXTURES_DIR
#error "FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif
#ifndef COMPANION_DIR
#error "COMPANION_DIR must be defined; platformio.ini's [env:native] does it"
#endif
#ifndef AHEAD_FIXTURES_DIR
#error "AHEAD_FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

namespace fs = std::filesystem;

std::string readFixture(const fs::path& dir, const std::string& name) {
  std::ifstream in(dir / (name + ".json"), std::ios::binary);
  EXPECT_TRUE(in.good()) << "no such contract fixture: " << name;
  std::ostringstream all;
  all << in.rdbuf();
  std::string text = all.str();
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
  return text;
}

std::string fixture(const std::string& name) { return readFixture(fs::path(FIXTURES_DIR), name); }
// A fixture that waits for meshmaster.dk's side (tests/fixtures/contracts-ahead/README.md).
std::string waiting(const std::string& name) { return readFixture(fs::path(AHEAD_FIXTURES_DIR), name); }

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::vector<uint8_t> companion(const std::string& name, std::size_t skip) {
  std::ifstream in(fs::path(COMPANION_DIR) / (name + ".hex"));
  EXPECT_TRUE(in.good()) << "no such companion fixture: " << name;
  std::string line;
  std::string hex;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    for (char c : line) {
      if (hexDigit(c) >= 0) hex.push_back(c);
    }
  }
  std::vector<uint8_t> bytes;
  for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
    bytes.push_back(static_cast<uint8_t>((hexDigit(hex[i]) << 4) | hexDigit(hex[i + 1])));
  }
  EXPECT_GE(bytes.size(), skip);
  return {bytes.begin() + static_cast<long>(skip), bytes.end()};
}

uint32_t at(const char* iso) {
  uint32_t epoch = 0;
  EXPECT_TRUE(mm::parseUtc(iso, epoch)) << iso;
  return epoch;
}

// The StatusResult sample of ContractsTests, as a reading plus the two error counters it
// carries: `txFail` is not a counter this firmware has ever seen, and that is the point - the
// errors of a status result are an open key space on both ends.
mm::StatusReading contractSample() {
  mm::StatusReading s;
  s.batteryMv = 4012;
  s.noiseFloorDbm = -112;
  s.lastRssi = -97;
  s.lastSnr = 6.25;
  s.uptimeS = 864000;
  s.txQueueLen = 0;
  s.packetsRecv = 12345;
  s.packetsSent = 6789;
  s.recvFlood = 900;
  s.recvDirect = 11445;
  s.sentFlood = 12;
  s.sentDirect = 6777;
  s.airtimeS = 1234;
  s.floodDups = 3;
  s.directDups = 0;
  return s;
}

const char* kSampleStatusJson =
    "{\"batteryMv\":4012,\"noiseFloorDbm\":-112,\"lastRssi\":-97,\"lastSnr\":6.25,\"uptimeS\":864000,"
    "\"txQueueLen\":0,\"packets\":{\"recv\":12345,\"sent\":6789,\"recvFlood\":900,\"recvDirect\":11445,"
    "\"sentFlood\":12,\"sentDirect\":6777},\"airtimeS\":1234,\"dups\":{\"flood\":3,\"direct\":0},"
    "\"errors\":{\"eventsFull\":0,\"txFail\":2},\"firmware\":\"v1.17.1\",\"nodeName\":\"Grenaa Chimney #1\","
    "\"ownerInfo\":\"TwinOak\"}";

// The owner-info reply as the firmware's `sprintf` leaves it, parsed by the one parser the board
// uses (agent/ReplyCodec.h): what the result writer is handed is never built by hand here.
mm::OwnerInfoReply ownerInfo(const std::string& text) {
  mm::OwnerInfoReply owner;
  EXPECT_TRUE(mm::parseOwnerInfo(reinterpret_cast<const uint8_t*>(text.data()), text.size(), owner)) << text;
  return owner;
}

// ------------------------------------------------------------------ the shapes

TEST(StatusResult, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const mm::StatusReading s = contractSample();
  const mm::ErrorCounter errors[] = {{"eventsFull", 0}, {"txFail", 2}};
  const mm::OwnerInfoReply owner = ownerInfo("v1.17.1\nGrenaa Chimney #1\nTwinOak");
  char out[768];
  const std::size_t len = mm::writeStatusResult(s, errors, 2, &owner, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("StatusResult"));
  EXPECT_EQ(std::string(out, len), std::string(kSampleStatusJson));
}

TEST(TelemetryResult, TheSameInputMakesTheDotNetFixtureByteForByte) {
  mm::LppReading readings[2];
  readings[0].channel = 3;
  std::snprintf(readings[0].type, sizeof readings[0].type, "voltage");
  readings[0].value = 4.012;
  readings[0].unit = "V";
  readings[1].channel = 4;
  std::snprintf(readings[1].type, sizeof readings[1].type, "temperature");
  readings[1].value = -1.5;
  readings[1].unit = "C";

  char out[512];
  const std::size_t len = mm::writeTelemetryResult(readings, 2, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("TelemetryResult"));
}

// The two neighbours of `NeighboursResult.json` and a repeater that says it has seventeen:
// `NeighboursResultTotal.json`, which is the same record with the count the firmware now writes
// (task p1.15-56, meshmaster.dk's task 239 deliverable 1). `NeighboursResult.json` itself is
// untouched and is what a listing of an exit node that does not write the count yet still looks
// like.
TEST(NeighboursResult, TheSameInputAndTheRepeatersOwnCountMakeTheDotNetFixtureByteForByte) {
  mm::Neighbour n[2];
  std::snprintf(n[0].prefix, sizeof n[0].prefix, "a1");
  n[0].lastHeardS = 42;
  n[0].snr = 7.25;
  std::snprintf(n[1].prefix, sizeof n[1].prefix, "7f");
  n[1].lastHeardS = 3600;
  n[1].snr = -2.5;

  char out[512];
  const std::size_t len = mm::writeNeighboursResult(n, 2, 17, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("NeighboursResultTotal"));
  // The copied fixture is the same record without the count, and it is not edited here: the two
  // neighbours and their order are the same bytes up to where it ends.
  const std::string whole = fixture("NeighboursResult");
  EXPECT_EQ(std::string(out, len).rfind(whole.substr(0, whole.size() - 1), 0), 0u);
}

// An empty list is `total` 0 beside it, and never a result with no count at all: *this repeater
// has no neighbours* is a reading, and the server stores it as one.
TEST(NeighboursResult, ARepeaterWithNoNeighboursIsAnEmptyListAndACountOfNought) {
  char out[64];
  const std::size_t len = mm::writeNeighboursResult(nullptr, 0, 0, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"neighbours\":[],\"total\":0}");
}

// **Room** (task p1.15-56): the largest result this firmware can write - `kMaxNeighbours`
// entries at the eight-byte prefix, each with the widest `lastHeardS` and SNR a page can carry,
// and the repeater's own count after them - fits the runner's data buffer with room to spare.
// The result goes into `JobRunner::kDataCap` and nowhere else, so that is the figure.
TEST(NeighboursResult, AFullListAndTheCountFitTheResultBuffer) {
  std::vector<mm::Neighbour> all(mm::kMaxNeighbours);
  for (int i = 0; i < mm::kMaxNeighbours; i++) {
    std::snprintf(all[static_cast<std::size_t>(i)].prefix, sizeof all[0].prefix, "%016x", 0xFFFFFF00u + i);
    all[static_cast<std::size_t>(i)].lastHeardS = 2147483647;  // the widest an i32 heard-ago is
    all[static_cast<std::size_t>(i)].snr = -32.0;              // the widest an i8 quarter-dB is
  }
  char out[mm::JobRunner::kDataCap];
  const std::size_t len = mm::writeNeighboursResult(all.data(), mm::kMaxNeighbours, 60, out, sizeof out);
  ASSERT_GT(len, 0u) << "a full neighbour list does not fit the result buffer";
  EXPECT_LT(len, sizeof out);
  EXPECT_NE(std::string(out, len).find("\"total\":60"), std::string::npos);
}

TEST(TraceResult, TheSameInputMakesTheDotNetFixtureByteForByte) {
  mm::TraceHop hops[2];
  std::snprintf(hops[0].prefix, sizeof hops[0].prefix, "a1");
  hops[0].hasSnr = true;
  hops[0].snr = 7.25;
  std::snprintf(hops[1].prefix, sizeof hops[1].prefix, "7f");
  hops[1].hasSnr = true;
  hops[1].snr = -2.5;

  char out[512];
  const std::size_t len = mm::writeTraceResult(hops, 2, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("TraceResult"));
}

TEST(JobResultReport, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const char* path[] = {"a1", "7f"};
  mm::JobReport r;
  r.clientId = "e7c1";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 4210;
  r.transactions = 2;
  r.data = kSampleStatusJson;
  r.log = "login ok (session reused); status req 1 try; 4.2 s";

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("JobResultReport"));
}

// **The three members of a job's paths**, byte for byte (task p1.34-99; meshmaster.dk's task
// p4.65-297): `pathHome` and `pathHomeFrom`, the way back the job told and where its hops came
// from, and `air`, what it sent through a hop and what came back. All three are **absent by
// contract** - every result written before this task is byte for byte what it was, which the test
// above is - so the sample they live on is a file of its own, as `JobResultReportAtGuest.json` is
// for `loggedInAs`. They are the envelope's **last** members, after the log and after every
// optional one, because that is where `JobResultReport`'s own parameter order ends.
TEST(JobResultReport, ThePathsOfAJobMakeTheFixtureByteForByte) {
  const char* path[] = {"a1", "7f"};
  const char* home[] = {"6933"};
  mm::JobReport r;
  r.clientId = "e7ca";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 4210;
  r.transactions = 2;
  r.data = kSampleStatusJson;
  r.log =
      "login (guest) try 1: ok; way back 6933 (flood), 1435 ms to clear; status req 1 try (direct via 6933, relayed); "
      "4.2 s";
  r.hasPathHome = true;
  r.pathHome = home;
  r.pathHomeCount = 1;
  r.pathHomeFrom = "flood";
  r.air.sent = 12;
  r.air.relayHeard = 10;
  r.air.asked = 7;
  r.air.answered = 1;

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("JobResultReportPaths"));

  // And `air` is nested **verbatim**: `JobAir.json` is the member as a record of its own, the way
  // `RegionLoadReport.json` is, and the result carries those bytes and not a second rendering of
  // the same four numbers.
  EXPECT_NE(std::string(out, len).find("\"air\":" + fixture("JobAir")), std::string::npos)
      << std::string(out, len);
}

// **The level a login's answer carried**, byte for byte (task p1.37-104; meshmaster.dk's task
// p4.66-301). `firmwareLevel` is the envelope's **last** member - after `air`, which is where
// `JobResultReport`'s own parameter order ends - and it is **absent by contract**, so the sample it
// lives on is `JobResultReport.json` with the member appended and that file is byte for byte what
// it was (`TheSameInputMakesTheDotNetFixtureByteForByte`, above, is the same input).
TEST(JobResultReport, TheFirmwareLevelOfALoginMakesTheFixtureByteForByte) {
  const char* path[] = {"a1", "7f"};
  mm::JobReport r;
  r.clientId = "e7c1";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 4210;
  r.transactions = 2;
  r.data = kSampleStatusJson;
  r.log = "login ok (session reused); status req 1 try; 4.2 s";
  r.hasFirmwareLevel = true;
  r.firmwareLevel = 2;

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("JobResultReportFirmwareLevel"));
}

// **Absent is absent**, and the flag is the whole of it: a report that carries no level writes the
// ok fixture unchanged, whatever `firmwareLevel` happens to hold - which is what makes every
// result of every job that made no login of its own byte for byte the result it was.
TEST(JobResultReport, AReportWithNoLevelWritesTheOkFixtureWhateverTheByteHolds) {
  const char* path[] = {"a1", "7f"};
  mm::JobReport r;
  r.clientId = "e7c1";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 4210;
  r.transactions = 2;
  r.data = kSampleStatusJson;
  r.log = "login ok (session reused); status req 1 try; 4.2 s";
  r.firmwareLevel = 2;  // and `hasFirmwareLevel` left false

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("JobResultReport"));
}

// **A level of 0 is a level**, and the one every written-from-a-line fixture would hide: a
// repeater that names 0 has told us it reflects no prefix, which is a different thing from a
// repeater that named nothing. 255 is the other end, and it is what the envelope's bound is
// counted from.
TEST(JobResultReport, LevelZeroIsWrittenAndSoIsTwoHundredAndFiftyFive) {
  mm::JobReport r;
  r.clientId = "e7c1";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.transactions = 1;
  r.hasFirmwareLevel = true;

  char out[512];
  r.firmwareLevel = 0;
  std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_NE(std::string(out, len).find(",\"firmwareLevel\":0}"), std::string::npos) << std::string(out, len);

  r.firmwareLevel = 255;
  len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_NE(std::string(out, len).find(",\"firmwareLevel\":255}"), std::string::npos) << std::string(out, len);
}

// **A job that told no way back carries none of the three**, and one that told a way back of no
// hops carries the pair with an empty array: the two members are stored together or not at all
// (the contract), so `pathHomeFrom` is never written without `pathHome` beside it. `air` is its
// own question - a job can tell a way back along hops nobody listened for - and is absent until
// something was sent through a hop.
TEST(JobResultReport, TheTwoMembersAreWrittenTogetherOrNotAtAllAndTheAirIsItsOwnQuestion) {
  mm::JobReport r;
  r.clientId = "e7c1";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.transactions = 1;
  r.log = "a job that told no way back";

  char out[1024];
  std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  for (const char* member : {"pathHome", "pathHomeFrom", "air"}) {
    EXPECT_EQ(std::string(out, len).find(std::string("\"") + member + "\":"), std::string::npos)
        << member << " is written for a job that told no way back: " << std::string(out, len);
  }

  // A way back of no hops - a direct neighbour's empty path - is a way back all the same.
  r.hasPathHome = true;
  r.pathHome = nullptr;
  r.pathHomeCount = 0;
  r.pathHomeFrom = "reversed";
  len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_NE(std::string(out, len).find("\"pathHome\":[],\"pathHomeFrom\":\"reversed\""), std::string::npos)
      << std::string(out, len);
  EXPECT_EQ(std::string(out, len).find("\"air\":"), std::string::npos)
      << "nothing was sent through a hop: " << std::string(out, len);

  // And `air` on its own, with no way back told at all: the two questions are not one.
  r.hasPathHome = false;
  r.pathHomeFrom = nullptr;
  r.air.sent = 3;
  r.air.relayHeard = 3;
  r.air.asked = 2;
  r.air.answered = 2;
  len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len).find("\"pathHome\""), std::string::npos) << std::string(out, len);
  EXPECT_NE(std::string(out, len).find("\"air\":{\"sent\":3,\"relayHeard\":3,\"asked\":2,\"answered\":2}"),
            std::string::npos)
      << std::string(out, len);
}

// **A read a guest login served**, byte for byte (meshmaster.dk's task p4.30-180): the
// `neighbours` of an `acl`-class job whose login was answered at guest, which ran all the same
// and reports `ok` with the data and the tier. `loggedInAs` is the envelope's **last** member, as
// `JobResultReport`'s own parameter order has it, and it is the one member
// `JobResultReport.json` never carries - which is why `JobResultReportAtGuest.json` is a file of
// its own, the way `JobResultReportFailed.json` is for `failedAt`.
TEST(JobResultReport, AReadAGuestLoginServedCarriesTheTierAndMakesTheFixtureByteForByte) {
  // The `data` of this fixture is a listing **as it was written before the repeater's own count
  // was in it** (task p1.15-56): a `NeighboursResult` with no `total`, which is what
  // meshmaster.dk calls an *unsaid* listing and what every exit node sent until this release. It
  // is the fixture's bytes and not this firmware's writer, because what this test is for is the
  // **envelope** - `loggedInAs` last, after the log - and the envelope has not moved.
  const char* data = "{\"neighbours\":[{\"prefix\":\"a1b2c3d4e5f60718\",\"lastHeardS\":342,\"snr\":7.25}]}";

  const char* path[] = {"a1", "7f"};
  mm::JobReport r;
  r.clientId = "e7c3";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-11-10T13:02:00Z");
  r.finishedAt = at("2026-11-10T13:02:06Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 5600;
  r.transactions = 2;
  r.data = data;
  r.log =
      "login (acl) try 1: ok; logged in as guest, below the read-only this job asked for; neighbours page at 0";
  r.loggedInAs = "guest";

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("JobResultReportAtGuest"));
}

// **The clock a login showed**, byte for byte (meshmaster.dk's task p4.37-210): the two numbers
// are the last members of the envelope, after `loggedInAs`, as `JobResultReport`'s own parameter
// order has them - and `JobResultReportWithClock.json` is a file of its own for the same reason
// `JobResultReportAtGuest.json` is, because `JobResultReport.json` carries neither.
TEST(JobResultReport, TheClockALoginShowedIsTheLastTwoMembersAndMakesTheFixtureByteForByte) {
  const char* path[] = {"a1", "7f"};
  mm::JobReport r;
  r.clientId = "e7c4";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 4210;
  r.transactions = 2;
  r.data = kSampleStatusJson;
  r.log = "login (guest) try 1: ok; the repeater's clock is 90 s ahead of ours; status req 1 try; 4.2 s";
  r.hasClock = true;
  r.repeaterClockS = 1763038890;
  r.agentClockS = 1763038800;

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("JobResultReportWithClock"));
}

// **Together or not at all** (API §3: one of them alone is a 400 on `repeaterClockS`). One flag
// writes both, so a `JobReport` whose numbers were filled in but whose flag was not sends
// neither - there is no way through this writer to send half the pair.
TEST(JobResultReport, TheTwoClockNumbersTravelTogetherOrNotAtAll) {
  mm::JobReport r;
  r.clientId = "12-abc";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.transactions = 1;
  r.repeaterClockS = 1763038890;
  r.agentClockS = 1763038800;

  char out[256];
  std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len).find("ClockS"), std::string::npos) << std::string(out, len);

  r.hasClock = true;
  len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_NE(std::string(out, len).find("\"repeaterClockS\":1763038890,\"agentClockS\":1763038800}"), std::string::npos)
      << std::string(out, len);
}

// The whole range four bytes hold, which is the range the server accepts (API §3: a number
// outside 0..4294967295 is a 400). A repeater that has not been told the time since it was
// powered up answers with a small number, and the top of the range is a `uint32_t` that must not
// come out negative.
TEST(JobResultReport, TheClockNumbersCarryTheWholeRangeFourBytesHold) {
  mm::JobReport r;
  r.clientId = "12-abc";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.transactions = 1;
  r.hasClock = true;
  r.repeaterClockS = 4294967295u;
  r.agentClockS = 0;

  char out[256];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_NE(std::string(out, len).find("\"repeaterClockS\":4294967295,\"agentClockS\":0}"), std::string::npos)
      << std::string(out, len);
}

// Which jobs that is, and only those: `GuestIsEnough.Covers` on the server and in the .NET
// agent, `mm::guestIsEnough` here, so that what one runs and the other reads cannot drift.
TEST(JobResultReport, TheRuleIsTheClassTheTypeAndTheTier) {
  // The two types a guest login is answered whole (`handleRequest` checks no permission for
  // either), at class acl, answered guest.
  EXPECT_TRUE(mm::guestIsEnough("status", mm::CredentialClass::Acl, mm::kPermGuest));
  EXPECT_TRUE(mm::guestIsEnough("neighbours", mm::CredentialClass::Acl, mm::kPermGuest));
  // `telemetry` is answered to a guest login too, but masked to the base channels, so it is not
  // served *whole* and stays refused. So does everything else.
  EXPECT_FALSE(mm::guestIsEnough("telemetry", mm::CredentialClass::Acl, mm::kPermGuest));
  EXPECT_FALSE(mm::guestIsEnough("config.read", mm::CredentialClass::Acl, mm::kPermGuest));
  EXPECT_FALSE(mm::guestIsEnough("discover", mm::CredentialClass::Acl, mm::kPermGuest));
  // Every class but acl is judged as before: at guest and none a guest answer is not below the
  // class at all, and at admin nothing less than admin will do.
  EXPECT_FALSE(mm::guestIsEnough("status", mm::CredentialClass::Guest, mm::kPermGuest));
  EXPECT_FALSE(mm::guestIsEnough("status", mm::CredentialClass::Admin, mm::kPermGuest));
  EXPECT_FALSE(mm::guestIsEnough("status", mm::CredentialClass::None, mm::kPermGuest));
  // And only a tier *below* read-only, which on stock firmware is guest and nothing else. A
  // read-only answer satisfies class acl and never reaches this rule.
  EXPECT_FALSE(mm::guestIsEnough("status", mm::CredentialClass::Acl, mm::kPermReadOnly));
  EXPECT_FALSE(mm::guestIsEnough("status", mm::CredentialClass::Acl, mm::kPermReadWrite));
  EXPECT_FALSE(mm::guestIsEnough("status", mm::CredentialClass::Acl, mm::kPermAdmin));
  EXPECT_FALSE(mm::guestIsEnough(nullptr, mm::CredentialClass::Acl, mm::kPermGuest));
  // The role is read out of the permission byte, whose other bits are not the role.
  EXPECT_TRUE(mm::guestIsEnough("status", mm::CredentialClass::Acl,
                                static_cast<uint8_t>(mm::kPermGuest | ~mm::kPermRoleMask)));
  // What a guest login serves whole, as a predicate of its own.
  EXPECT_TRUE(mm::servedWholeAtGuest("status"));
  EXPECT_TRUE(mm::servedWholeAtGuest("neighbours"));
  EXPECT_FALSE(mm::servedWholeAtGuest("telemetry"));
  EXPECT_FALSE(mm::servedWholeAtGuest(nullptr));
}

// DiscoverResult(PathInfo? Path, string? LoggedInAs), byte for byte (task 04).
TEST(DiscoverResult, TheSameInputMakesTheDotNetFixtureByteForByte) {
  const char* hops[] = {"a1", "7f"};
  char out[256];
  const std::size_t len =
      mm::writeDiscoverResult(true, hops, 2, false, nullptr, 0, mm::kPathSourceLogin, at("2026-09-18T10:12:00Z"),
                              "admin", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("DiscoverResult"));
}

TEST(DiscoverResult, NoPathAndNoLoginIsAnEmptyObject) {
  char out[128];
  std::size_t len = mm::writeDiscoverResult(false, nullptr, 0, false, nullptr, 0, nullptr, 0, nullptr, out,
                                           sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{}");

  // A refused login still teaches a path, and then there is no tier to report; a direct
  // neighbour is a path of no hops.
  len = mm::writeDiscoverResult(true, nullptr, 0, false, nullptr, 0, mm::kPathSourceDiscovery,
                                at("2026-09-18T10:12:00Z"), nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"path\":{\"hops\":[],\"source\":\"discovery\",\"learnedAt\":\"2026-09-18T10:12:00Z\"}}");
}

// **`path.home`, last of the record** (task p1.34-98; meshmaster.dk's task p4.65-297). `PathInfo`
// declares `Home` as a property after its three positional parameters, which is where a C# record
// puts one, so the member is written after `hops`, `source` and `learnedAt` and not beside `hops`.
// `hasHome` false leaves it out - every reply that did not come flooded - and an **empty** array
// is a reply heard with no hop between, which is a way home and not the absence of one.
//
// The sample is `DiscoverResultHome.json`, which is the server's own **named second sample** and
// not `DiscoverResult.json` with the member appended: the hops, the clock and the tier are all its
// own.
TEST(DiscoverResult, TheWayHomeIsLastOfTheRecordAndAbsentWhereNoFloodProvedOne) {
  const char* hops[] = {"6933", "89b8"};
  const char* home[] = {"89b8", "6933"};
  char out[256];
  std::size_t len = mm::writeDiscoverResult(true, hops, 2, true, home, 2, mm::kPathSourceLogin,
                                            at("2026-12-17T14:08:00Z"), "admin", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("DiscoverResultHome"));

  // The same reply heard with no hop between.
  len = mm::writeDiscoverResult(true, hops, 2, true, nullptr, 0, nullptr, 0, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"path\":{\"hops\":[\"6933\",\"89b8\"],\"home\":[]}}");

  // And a reply that did not come flooded: the member is absent, which is what every result of
  // this firmware carried before this task.
  len = mm::writeDiscoverResult(true, hops, 2, false, home, 2, nullptr, 0, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"path\":{\"hops\":[\"6933\",\"89b8\"]}}");
}

// AclSetResult(string PublicKey, int Level, bool Confirmed, string? Reply), byte for byte.
TEST(AclSetResult, TheSameInputMakesTheDotNetFixtureByteForByte) {
  char out[256];
  const std::size_t len = mm::writeAclSetResult("a1b2c3d4e5f60718", 1, true, "permission set", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("AclSetResult"));
}

TEST(AclSetResult, SilenceLeavesTheReplyOut) {
  char out[128];
  const std::size_t len = mm::writeAclSetResult("a1b2c3d4e5f60718", 0, false, nullptr, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"publicKey\":\"a1b2c3d4e5f60718\",\"level\":0,\"confirmed\":false}");
}

TEST(JobResultReport, TheOutcomesAreTheEnumsCamelCaseNames) {
  EXPECT_STREQ(mm::outcomeName(mm::Outcome::Ok), "ok");
  EXPECT_STREQ(mm::outcomeName(mm::Outcome::Failed), "failed");
  EXPECT_STREQ(mm::outcomeName(mm::Outcome::Unreachable), "unreachable");
  EXPECT_STREQ(mm::outcomeName(mm::Outcome::Unauthorized), "unauthorized");
  EXPECT_STREQ(mm::outcomeName(mm::Outcome::Unsupported), "unsupported");
  EXPECT_STREQ(mm::outcomeName(mm::Outcome::Timeout), "timeout");
}

TEST(JobResultReport, AReportWithNothingToSayLeavesEveryOptionalFieldOut) {
  mm::JobReport r;
  r.clientId = "12-abc";
  r.outcome = mm::Outcome::Unreachable;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.transactions = 2;

  char out[256];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len),
            "{\"clientId\":\"12-abc\",\"outcome\":\"unreachable\",\"startedAt\":\"2026-09-18T10:00:05Z\","
            "\"finishedAt\":\"2026-09-18T10:00:09Z\",\"transactions\":2}");
}

TEST(JobResultReport, ALogIsBoundedAtFourThousandCharacters) {
  const std::string log(6000, 'x');
  mm::JobReport r;
  r.clientId = "1-a";
  r.outcome = mm::Outcome::Ok;
  r.log = log.c_str();

  std::vector<char> out(8192);
  const std::size_t len = mm::writeJobResult(r, out.data(), out.size());
  ASSERT_GT(len, 0u);
  const std::string body(out.data(), len);
  const std::size_t quoted = body.find("\"log\":\"");
  ASSERT_NE(quoted, std::string::npos);
  EXPECT_EQ(body.size() - quoted - 7 - 2, mm::kMaxJobLogChars);
}

TEST(JobResultReport, ABodyThatDoesNotFitIsRefusedRatherThanCutInHalf) {
  mm::JobReport r;
  r.clientId = "1-a";
  r.outcome = mm::Outcome::Ok;
  char out[32];
  EXPECT_EQ(mm::writeJobResult(r, out, sizeof out), 0u);
}

// ---------------------------------------------------- the data inside the body (task p1.32-93)

// `JobRunner::Scratch` keeps the result's data in the **tail of the body** rather than in a
// kDataCap buffer of its own, which is 8 192 bytes of a V3's static RAM. What makes that safe is
// that `writeJobResult` has written only the envelope by the time it reads the data, and the
// envelope is shorter than the data's offset. These three hold the arithmetic.

// The longest envelope the runner's own report can put in front of the data, measured rather
// than counted on: every optional member at its bound, the longest outcome word, a client id
// that fills the runner's 48-byte buffer and kMaxClaimPathHops hops of seven characters.
TEST(TheDataInTheBody, TheEnvelopeBeforeTheDataFitsItsBound) {
  const std::string clientId(47, '9');
  std::vector<std::string> hopText(mm::kMaxClaimPathHops, std::string(7, 'f'));
  std::vector<const char*> hops;
  for (const std::string& h : hopText) hops.push_back(h.c_str());

  mm::JobReport r;
  r.clientId = clientId.c_str();
  r.outcome = mm::Outcome::Unauthorized;  // the longest of the six words, with "unreachable"
  r.startedAt = at("2026-12-16T10:00:05Z");
  r.finishedAt = at("2026-12-16T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = hops.data();
  r.pathCount = mm::kMaxClaimPathHops;
  r.hasHops = true;
  r.hops = mm::kMaxClaimPathHops;
  r.hasRttMs = true;
  r.rttMs = 2147483647;
  r.transactions = 2147483647;
  const std::string data = "{\"x\":1}";
  r.data = data.c_str();

  std::vector<char> out(mm::JobRunner::kBodyCap);
  const std::size_t len = mm::writeJobResult(r, out.data(), out.size());
  ASSERT_GT(len, 0u);
  const std::string body(out.data(), len);
  const std::size_t key = body.find("\"data\":");
  ASSERT_NE(key, std::string::npos);
  // Everything up to and including `"data":` is what stands in front of the data.
  const std::size_t prefix = key + 7;
  EXPECT_LE(prefix, mm::kJobResultPrefixCap) << "the envelope is " << prefix << " characters";
  // And the bound is what the scratch leaves in front of the data, so the one fits the other.
  EXPECT_LE(mm::kJobResultPrefixCap, mm::JobRunner::kDataOffset);
  EXPECT_EQ(mm::JobRunner::kDataOffset, mm::JobRunner::kBodyCap - mm::JobRunner::kDataCap);
}

// The data written in the body's own tail gives the same result as the data written beside it:
// the copy forward over the envelope reads every byte unharmed, including the largest data the
// runner can make.
TEST(TheDataInTheBody, DataInTheTailWritesTheSameResultAsDataBeside) {
  std::string data = "{\"values\":[";
  while (data.size() < mm::JobRunner::kDataCap - 16) data += "{\"k\":\"v\"},";
  data.erase(data.size() - 1);
  data += "]}";
  ASSERT_LT(data.size(), mm::JobRunner::kDataCap);

  mm::JobReport r;
  r.clientId = "12345-aabbccdd";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-12-16T10:00:05Z");
  r.finishedAt = at("2026-12-16T10:00:09Z");
  r.transactions = 1;
  r.log = "one line\nand another";

  // Beside: the data in a buffer of its own, which is what the runner did until task p1.32-93.
  std::vector<char> beside(mm::JobRunner::kBodyCap);
  r.data = data.c_str();
  const std::size_t wasLen = mm::writeJobResult(r, beside.data(), beside.size());
  ASSERT_GT(wasLen, 0u);

  // And in the tail, exactly where `Scratch::data()` points.
  std::vector<char> body(mm::JobRunner::kBodyCap);
  char* tail = body.data() + mm::JobRunner::kDataOffset;
  std::memcpy(tail, data.c_str(), data.size() + 1);
  r.data = tail;
  const std::size_t len = mm::writeJobResult(r, body.data(), body.size());
  ASSERT_GT(len, 0u);

  EXPECT_EQ(std::string(body.data(), len), std::string(beside.data(), wasLen));
  EXPECT_NE(std::string(body.data(), len).find("\"data\":{\"values\":["), std::string::npos);
}

// And an envelope that would run past the data is refused whole rather than copying bytes it had
// written over: the caller's "did not fit" path, which every caller has.
TEST(TheDataInTheBody, AnEnvelopeThatReachesTheDataIsRefusedWhole) {
  mm::JobReport r;
  r.clientId = "12345-aabbccdd";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-12-16T10:00:05Z");
  r.finishedAt = at("2026-12-16T10:00:09Z");

  std::vector<char> body(1024);
  // Sixteen bytes in, which no envelope ever ends before.
  char* tooEarly = body.data() + 16;
  const char kJson[] = "{\"x\":1}";
  std::memcpy(tooEarly, kJson, sizeof kJson);
  r.data = tooEarly;
  EXPECT_EQ(mm::writeJobResult(r, body.data(), body.size()), 0u);

  // The same data at the offset the scratch uses is written as it always was.
  std::vector<char> ok(mm::JobRunner::kBodyCap);
  char* tail = ok.data() + mm::JobRunner::kDataOffset;
  std::memcpy(tail, kJson, sizeof kJson);
  r.data = tail;
  EXPECT_GT(mm::writeJobResult(r, ok.data(), ok.size()), 0u);
}

// ------------------------------------------------------------------ the values, from the wire

// What the .NET agent's StatusHandler makes of tests/fixtures/companion/status-response.hex, as
// HandlerTests asserts it: every counter, and `recvErrors` beside `eventsFull` in the errors.
TEST(StatusResult, TheTranscribedReplyMakesTheResultTheDotNetAgentMakes) {
  const auto stats = companion("status-response", 8);
  mm::StatusReading s;
  ASSERT_TRUE(mm::parseRepeaterStats(stats.data(), stats.size(), s));

  mm::ErrorCounter errors[mm::kMaxStatusErrors];
  const int n = mm::statusErrors(s, errors, mm::kMaxStatusErrors);
  ASSERT_EQ(n, 3);
  EXPECT_STREQ(errors[0].name, "eventsFull");
  EXPECT_EQ(errors[0].value, 0);
  EXPECT_STREQ(errors[1].name, "recvErrors");
  EXPECT_EQ(errors[1].value, 2);
  EXPECT_STREQ(errors[2].name, "rxAirtimeS");
  EXPECT_EQ(errors[2].value, 5678);

  char out[768];
  const std::size_t len = mm::writeStatusResult(s, errors, n, nullptr, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len),
            "{\"batteryMv\":4012,\"noiseFloorDbm\":-112,\"lastRssi\":-97,\"lastSnr\":6.25,\"uptimeS\":864000,"
            "\"txQueueLen\":0,\"packets\":{\"recv\":12345,\"sent\":6789,\"recvFlood\":9000,\"recvDirect\":3345,"
            "\"sentFlood\":4000,\"sentDirect\":2789},\"airtimeS\":1234,\"dups\":{\"flood\":3,\"direct\":0},"
            "\"errors\":{\"eventsFull\":0,\"recvErrors\":2,\"rxAirtimeS\":5678}}")
      << "none of the three: they are a second request, and this read did not make it";
}

TEST(StatusResult, AReadCarriesAllThreeLinesTheOwnerInfoRequestFetched) {
  const auto stats = companion("status-response", 8);
  mm::StatusReading s;
  ASSERT_TRUE(mm::parseRepeaterStats(stats.data(), stats.size(), s));
  const auto reply = companion("binary-response-owner-info", 6);
  mm::OwnerInfoReply owner;
  ASSERT_TRUE(mm::parseOwnerInfo(reply.data(), reply.size(), owner));

  mm::ErrorCounter errors[mm::kMaxStatusErrors];
  const int n = mm::statusErrors(s, errors, mm::kMaxStatusErrors);
  char out[768];
  const std::size_t len = mm::writeStatusResult(s, errors, n, &owner, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_NE(std::string(out, len).find("\"firmware\":\"v1.17.1\",\"nodeName\":\"Grenaa Chimney #1\",\"ownerInfo\":\"TwinOak\"}"),
            std::string::npos)
      << std::string(out, len);
}

// 181's contract, field by field, on the three replies that are not the model's three lines: an
// owner info of two lines keeps its newline (JSON-escaped, as every string here is), a line the
// reply carried empty is `""` and not left out, and a line the reply did not carry at all is
// absent. The difference matters at the other end: an empty reading is stored - *the owner has
// written nothing* - and an absent one stores nothing.
TEST(StatusResult, AnEmptyLineIsWrittenAndAnAbsentOneIsLeftOut) {
  const mm::StatusReading s = contractSample();
  mm::ErrorCounter errors[mm::kMaxStatusErrors];
  const int n = mm::statusErrors(s, errors, mm::kMaxStatusErrors);
  char out[768];

  struct Case {
    const char* what;
    const char* reply;
    const char* tail;
  } cases[] = {
      {"two lines of owner info", "v1.18.0\nGrenaa\nTwinOak\nthomas@twinoak.dk",
       "\"firmware\":\"v1.18.0\",\"nodeName\":\"Grenaa\",\"ownerInfo\":\"TwinOak\\nthomas@twinoak.dk\"}"},
      {"an empty owner info", "v1.18.0\nGrenaa\n", "\"firmware\":\"v1.18.0\",\"nodeName\":\"Grenaa\",\"ownerInfo\":\"\"}"},
      {"an empty name and an empty owner info", "v1.18.0\n\n", "\"firmware\":\"v1.18.0\",\"nodeName\":\"\",\"ownerInfo\":\"\"}"},
      {"the version alone", "v1.18.0", "\"firmware\":\"v1.18.0\"}"},
  };
  for (const Case& c : cases) {
    const mm::OwnerInfoReply owner = ownerInfo(c.reply);
    const std::size_t len = mm::writeStatusResult(s, errors, n, &owner, out, sizeof out);
    ASSERT_GT(len, 0u) << c.what;
    const std::string json(out, len);
    EXPECT_NE(json.find(c.tail), std::string::npos) << c.what << ": " << json;
  }
}

// The second transaction of a status read, and when it is spent (EXIT-NODES §7,
// meshmaster.dk's tasks p4.3-68 and p4.30-181). readsOwnerInfo() is the one rule - the claim's
// payload, and **nothing about the class** since 181 - and the three fields are in the result
// when that rule said yes and absent when it said no, which is what a reader of the result has
// to be able to tell apart from a read that was attempted and failed.
TEST(StatusResult, TheOwnerInfoIsReadOnlyWhenTheClaimAsksForIt) {
  const auto stats = companion("status-response", 8);
  mm::StatusReading s;
  ASSERT_TRUE(mm::parseRepeaterStats(stats.data(), stats.size(), s));
  const auto reply = companion("binary-response-owner-info", 6);
  mm::OwnerInfoReply owner;
  ASSERT_TRUE(mm::parseOwnerInfo(reply.data(), reply.size(), owner));
  mm::ErrorCounter errors[mm::kMaxStatusErrors];
  const int n = mm::statusErrors(s, errors, mm::kMaxStatusErrors);

  // Five claims, parsed as they arrive: a read whose payload says nothing (an older server, and
  // that means read it) at each of the three classes a status read goes at, and `version: false`
  // at two of them - twenty-three of a repeater's twenty-four daily reads. The **guest** rows
  // are 181's change: `handleRequest` checks no permission for this request, and the node name
  // and the owner info are wanted for every repeater a person can see.
  struct Case {
    const char* what;
    const char* claimClass;
    const char* payload;
    bool reads;
    int transactions;
  } cases[] = {
      {"acl, payload {}", "acl", "{}", true, 2},
      {"acl, version false", "acl", "{\"version\":false}", false, 1},
      {"guest, payload {}", "guest", "{}", true, 2},
      {"guest, version false", "guest", "{\"version\":false}", false, 1},
      {"admin, payload {}", "admin", "{}", true, 2},
  };

  for (const Case& c : cases) {
    std::string reply =
        std::string("{\"serverTime\":\"2026-09-18T10:00:03Z\",\"jobs\":[{\"id\":27,\"type\":\"status\","
                    "\"repeater\":{\"id\":17,\"label\":\"x\",\"publicKey\":\"a1b2\"},"
                    "\"credentialClass\":\"") +
        c.claimClass + "\",\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"payload\":" + c.payload +
        ",\"credential\":{\"acl\":1}}]}";
    mm::ClaimedJob jobs[mm::kClaimMax];
    int count = 0;
    std::uint32_t serverTime = 0;
    char err[96] = {0};
    ASSERT_TRUE(
        mm::parseClaimResponse(&reply[0], reply.size(), jobs, mm::kClaimMax, count, serverTime, err, sizeof err))
        << c.what << ": " << err;
    ASSERT_EQ(count, 1) << c.what;
    EXPECT_EQ(mm::readsOwnerInfo(jobs[0]), c.reads) << c.what;

    // One status request, and the owner-info request only when the rule said so: the job's
    // transaction count is what the result reports and what the server prices.
    const int transactions = 1 + (mm::readsOwnerInfo(jobs[0]) ? 1 : 0);
    EXPECT_EQ(transactions, c.transactions) << c.what;
    EXPECT_EQ(mm::transactionsFor("status", jobs[0].credentialClass), 2)
        << c.what << ": §7's row is two at every class, and the payload is what takes it back down";

    char out[768];
    const std::size_t len =
        mm::writeStatusResult(s, errors, n, mm::readsOwnerInfo(jobs[0]) ? &owner : nullptr, out, sizeof out);
    ASSERT_GT(len, 0u) << c.what;
    const std::string json(out, len);
    EXPECT_EQ(json.find("\"firmware\":\"v1.17.1\"") != std::string::npos, c.reads) << c.what;
    EXPECT_EQ(json.find("\"nodeName\":\"Grenaa Chimney #1\"") != std::string::npos, c.reads) << c.what;
    EXPECT_EQ(json.find("\"ownerInfo\":\"TwinOak\"") != std::string::npos, c.reads) << c.what;
  }

  // And no other type fetches it, whatever its class says.
  mm::ClaimedJob telemetry;
  std::snprintf(telemetry.type, sizeof telemetry.type, "telemetry");
  telemetry.credentialClass = mm::CredentialClass::Acl;
  EXPECT_FALSE(mm::readsOwnerInfo(telemetry));
}

// **A version of 64 characters reaches the result whole, and the room is there for it** (task
// p1.23-75). The version line grew from 24 to the `ver` reply's own 64, so the widest status
// result this library can write grew by 40 characters. This writes that widest result - every
// field at its width, all three error counters - and holds it against the three bounds it has to
// live inside: the runner's `kDataCap`, the test buffers these results are written into here, and
// the offline buffer, which keeps `kMaxResults` of them. A long version is not what makes a
// status result fail to fit.
TEST(StatusResult, AVersionOfSixtyFourCharactersIsWrittenWholeAndTheWidestResultStillFits) {
  mm::StatusReading s = contractSample();
  s.hasRecvErrors = true;
  s.recvErrors = 4294967295u;
  s.hasRxAirtime = true;
  s.rxAirtimeS = 2147483647;
  mm::ErrorCounter errors[mm::kMaxStatusErrors];
  const int n = mm::statusErrors(s, errors, mm::kMaxStatusErrors);
  ASSERT_EQ(n, 3);

  const std::string version(mm::kMaxFirmwareVersionLen, 'v');
  const std::string name(mm::kMaxNodeNameLen, 'n');
  const std::string info(mm::kMaxOwnerInfoLen, 'o');
  const mm::OwnerInfoReply widest = ownerInfo(version + "\n" + name + "\n" + info);
  ASSERT_FALSE(widest.firmwareCut);
  ASSERT_FALSE(widest.nodeNameCut);
  ASSERT_FALSE(widest.ownerInfoCut);

  char out[768];
  const std::size_t len = mm::writeStatusResult(s, errors, n, &widest, out, sizeof out);
  ASSERT_GT(len, 0u) << "the widest status result must always be writable";
  const std::string json(out, len);
  EXPECT_NE(json.find("\"firmware\":\"" + version + "\""), std::string::npos) << json;
  EXPECT_NE(json.find("\"nodeName\":\"" + name + "\""), std::string::npos) << json;
  EXPECT_NE(json.find("\"ownerInfo\":\"" + info + "\""), std::string::npos) << json;

  // The 40 characters the field gained are 40 bytes of result and nothing else: the same reply
  // with the version this library used to keep is exactly that much shorter.
  const mm::OwnerInfoReply asItWas = ownerInfo(std::string(24, 'v') + "\n" + name + "\n" + info);
  const std::size_t was = mm::writeStatusResult(s, errors, n, &asItWas, out, sizeof out);
  ASSERT_GT(was, 0u);
  EXPECT_EQ(len - was, mm::kMaxFirmwareVersionLen - 24u);

  // The room, in the three places a status result's bytes are counted. **583** is the figure
  // docs/library.md and this task's report quote for the widest status result this library can
  // write, so it is named here: a change that moves it moves them.
  EXPECT_EQ(len, 583u) << json;
  EXPECT_LT(len, sizeof out) << "the 768-byte buffers of this file";
  EXPECT_LT(len, mm::JobRunner::kDataCap) << "the runner's own scratch";
  EXPECT_LT(len * mm::ResultBuffer::kMaxResults, mm::ResultBuffer::kCapacityBytes)
      << "the offline buffer holds a full set of the widest of them";
}

TEST(TelemetryResult, TheTranscribedReplyMakesTheFourChannelsTheDotNetAgentMakes) {
  const auto lpp = companion("telemetry-response", 8);
  mm::LppReading readings[mm::kMaxLppReadings];
  std::size_t undecodedFrom = 0;
  const int n = mm::decodeLpp(lpp.data(), lpp.size(), readings, mm::kMaxLppReadings, undecodedFrom);
  ASSERT_EQ(n, 4);
  EXPECT_EQ(undecodedFrom, lpp.size());

  char out[512];
  const std::size_t len = mm::writeTelemetryResult(readings, n, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len),
            "{\"channels\":[{\"channel\":1,\"type\":\"voltage\",\"value\":4.01,\"unit\":\"V\"},"
            "{\"channel\":2,\"type\":\"humidity\",\"value\":55.5,\"unit\":\"%\"},"
            "{\"channel\":2,\"type\":\"pressure\",\"value\":1013.2,\"unit\":\"hPa\"},"
            "{\"channel\":1,\"type\":\"temperature\",\"value\":21.5,\"unit\":\"C\"}]}");
}

// The padded reply of 26 September 2026: two readings, and the four zero bytes are nothing.
TEST(TelemetryResult, ThePaddedReplyDecodesToTwoReadingsAndNoPhantomChannelZero) {
  const auto lpp = companion("binary-response-telemetry-padded", 6);
  mm::LppReading readings[mm::kMaxLppReadings];
  std::size_t undecodedFrom = 0;
  const int n = mm::decodeLpp(lpp.data(), lpp.size(), readings, mm::kMaxLppReadings, undecodedFrom);
  ASSERT_EQ(n, 2);
  EXPECT_EQ(undecodedFrom, lpp.size());

  char out[512];
  const std::size_t len = mm::writeTelemetryResult(readings, n, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len),
            "{\"channels\":[{\"channel\":1,\"type\":\"voltage\",\"value\":4.11,\"unit\":\"V\"},"
            "{\"channel\":1,\"type\":\"temperature\",\"value\":16.7,\"unit\":\"C\"}]}");
  EXPECT_EQ(std::string(out, len).find("lpp.0"), std::string::npos);
  EXPECT_EQ(std::string(out, len).find("\"channel\":0"), std::string::npos);
}

TEST(NeighboursResult, TheTranscribedPageMakesTheResultTheDotNetAgentMakes) {
  const auto data = companion("binary-response-neighbours", 6);
  mm::NeighboursPage page;
  ASSERT_TRUE(mm::parseNeighboursPage(data.data(), data.size(), mm::kNeighbourPrefixLen, page));

  EXPECT_EQ(page.total, 2) << "the reply's first two bytes are the repeater's own count";

  char out[512];
  const std::size_t len = mm::writeNeighboursResult(page.entries, page.count, page.total, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len),
            "{\"neighbours\":[{\"prefix\":\"7f8e9dacbbcad9e8\",\"lastHeardS\":60,\"snr\":7.5},"
            "{\"prefix\":\"c0ffee0011223344\",\"lastHeardS\":3600,\"snr\":-2.25}],\"total\":2}");
}

// A trace is a **round trip** (task 24), and what the agent reports is all of it with its own
// hash appended: out, the repeater, back, and this exit node. The server takes the outward half
// - (count - 1) / 2 hops - and stores that; the agent halves nothing, because the SNR of every
// leg is a measurement and the result is where measurements go.
TEST(TraceResult, TheWholeRoundTripAndThisBoardsOwnHashAreWhatTheResultCarries) {
  // trace-data.hex: hashes a1 b2 a1, SNRs 7.25, -2.5, 6.5 - out to b2 and back to a1 - and the
  // final SNR 7.5 is what this board measured on the packet coming home.
  const auto frame = companion("trace-data", 1);
  const std::size_t pathLen = frame[1];
  const uint8_t flags = frame[2];
  const std::size_t hops = pathLen >> (flags & 0x03);
  mm::TraceReading trace;
  ASSERT_TRUE(mm::parseTrace(flags, &frame[11], pathLen, &frame[11 + pathLen], hops, trace));
  ASSERT_EQ(trace.count, 3);
  const double finalSnr = static_cast<int8_t>(frame[11 + pathLen + hops]) / 4.0;
  EXPECT_DOUBLE_EQ(finalSnr, 7.5);

  // The exit node's own hash, one byte of its key at this hash size, with the final SNR.
  ASSERT_LT(trace.count, mm::kMaxTraceHops);
  mm::TraceHop& self = trace.hops[trace.count];
  std::snprintf(self.prefix, sizeof self.prefix, "ff");
  self.hasSnr = true;
  self.snr = finalSnr;

  char out[512];
  const std::size_t len = mm::writeTraceResult(trace.hops, trace.count + 1, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len),
            "{\"hops\":[{\"prefix\":\"a1\",\"snr\":7.25},{\"prefix\":\"b2\",\"snr\":-2.5},"
            "{\"prefix\":\"a1\",\"snr\":6.5},{\"prefix\":\"ff\",\"snr\":7.5}]}");
}

// The five small results of the writes (task 05; tasks p4-54, p4-55), each the bytes the
// ContractsTests sample makes, and the shape of a silence.
TEST(ControlResults, TheSameInputMakesEachDotNetFixtureByteForByte) {
  char out[512];
  size_t len = mm::writeCliResult("neighbors", "a1 42 7.25", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("CliResult"));

  len = mm::writeAdvertRequestResult(true, "OK - Advert sent", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("AdvertRequestResult"));

  len = mm::writeClockSyncResult(at("2026-09-23T14:05:06Z"), true, 87, true, "OK - clock set: 14:05 - 23/9/2026 UTC", out,
                                 sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("ClockSyncResult"));

  len = mm::writePasswordSetResult("guestPassword", true, true, "OK", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("PasswordSetResult"));

  len = mm::writeRebootResult(true, "rebooting", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), fixture("RebootResult"));
}

TEST(ControlResults, ASilenceLeavesTheReplyOutAndSaysSo) {
  char out[512];
  size_t len = mm::writeCliResult("set advert.interval 120", nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"command\":\"set advert.interval 120\",\"answered\":false,\"isHardError\":false}");
  len = mm::writeCliResult("set flood.max 100", "Error, max 64", out, sizeof out);
  EXPECT_EQ(std::string(out, len),
            "{\"command\":\"set flood.max 100\",\"reply\":\"Error, max 64\",\"answered\":true,\"isHardError\":true}");
  len = mm::writeAdvertRequestResult(false, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"confirmed\":false}");
  // This firmware never reports a drift: the field is left out, as a null long is.
  len = mm::writeClockSyncResult(at("2026-09-23T14:05:06Z"), false, 0, false, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"setTo\":\"2026-09-23T14:05:06Z\",\"confirmed\":false}");
  len = mm::writeClockSyncResult(at("2026-09-23T14:05:06Z"), false, 0, false, "(ERR: clock cannot go backwards)", out, sizeof out);
  EXPECT_EQ(std::string(out, len),
            "{\"setTo\":\"2026-09-23T14:05:06Z\",\"confirmed\":false,\"reply\":\"(ERR: clock cannot go backwards)\"}");
  // The admin echo never reaches the result as it came: `password now: <set>`, whose angle
  // brackets travel as themselves since p1.6-24 - the default encoder wrote them \u003C and
  // \u003E, which cost this one reply ten bytes of a result.
  len = mm::writePasswordSetResult("adminPassword", true, true, mm::kPasswordSetAdminReplyRedacted, out, sizeof out);
  EXPECT_EQ(std::string(out, len),
            "{\"field\":\"adminPassword\",\"confirmed\":true,\"sent\":true,\"reply\":\"password now: <set>\"}");
  len = mm::writePasswordSetResult("adminPassword", false, true, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"field\":\"adminPassword\",\"confirmed\":false,\"sent\":true}");
  len = mm::writePasswordSetResult("", false, false, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"field\":\"\",\"confirmed\":false,\"sent\":false}");
  len = mm::writeRebootResult(true, nullptr, out, sizeof out);
  EXPECT_EQ(std::string(out, len), "{\"sent\":true}") << "the normal case: the firmware never answers a reboot";
}

TEST(LoginBelowClassResult, ItSaysWhatWasGrantedAndWhatWasNeeded) {
  char out[128];
  const std::size_t len = mm::writeLoginBelowClassResult("guest", "read-only", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"loggedInAs\":\"guest\",\"needed\":\"read-only\"}");
}

// LoginSilentResult(string Reason, string? ProbeAnsweredAs) as System.Text.Json writes it:
// `reason` first, `probeAnsweredAs` second, both camelCase, the reason the one constant of
// LoginSilentReasons. The server reads `reason` and treats `silentAfterReachable` exactly as a
// refusal, so a misspelling here is a rotation that silently stays unverified (task p1.3-13).
TEST(LoginSilentResult, ItIsTheOneReasonAndTheTierTheProbeWasAnsweredAt) {
  char out[128];
  std::size_t len = mm::writeLoginSilentResult("read-only", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"reason\":\"silentAfterReachable\",\"probeAnsweredAs\":\"read-only\"}");
  len = mm::writeLoginSilentResult("refused", out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"reason\":\"silentAfterReachable\",\"probeAnsweredAs\":\"refused\"}")
      << "the legacy LOGIN_FAIL frame to the probe is an answer, and says so";
  EXPECT_STREQ(mm::kLoginSilentAfterReachable, "silentAfterReachable");
  len = mm::writeLoginSilentResult(nullptr, out, sizeof out);
  ASSERT_GT(len, 0u);
  EXPECT_EQ(std::string(out, len), "{\"reason\":\"silentAfterReachable\"}") << "a null tier is left out, as the record's null is";
}

// ---------------------------------------------------------------------------------------------
// The answer to a result (API §3, task p1.20-69)
//
// `POST /jobs/{id}/result` answers `{ jobId, state, duplicate, late }`, and to an exit node whose
// last heartbeat stated an interval of its own it answers `jobsWaiting` last as well: whether a
// claim by that exit node now would be handed a job. It is the one member of the answer this
// firmware reads, and a wake claims again on it.

TEST(JobResultReply, TheWaitingFixtureSaysMoreWaits) {
  const std::string reply = fixture("JobResultReplyWaiting");
  EXPECT_EQ(reply, "{\"jobId\":12345,\"state\":\"succeeded\",\"duplicate\":true,\"late\":true,\"jobsWaiting\":true}")
      << "the waiting fixture is the line task p1.20-69 carries";
  EXPECT_TRUE(mm::resultReplySaysJobsWaiting(reply.c_str(), reply.size()));

  // And it is the answer every server has always given, with the one member appended: an exit
  // node that proposes nothing gets `JobResultReply.json` and reads no `jobsWaiting` from it.
  const std::string plain = fixture("JobResultReply");
  EXPECT_EQ(reply.find(plain.substr(0, plain.size() - 1)), 0u)
      << "the waiting reply is no longer JobResultReply.json with `jobsWaiting` last";
  EXPECT_FALSE(mm::resultReplySaysJobsWaiting(plain.c_str(), plain.size()))
      << "a reply that does not carry the member says nothing, and nothing is not `more waits`";
}

TEST(JobResultReply, FalseAndAbsentAndRubbishAreAllNoMore) {
  const char* const no[] = {
      "{\"jobId\":12345,\"state\":\"succeeded\",\"duplicate\":false,\"late\":false,\"jobsWaiting\":false}",
      "{\"jobId\":12345,\"state\":\"succeeded\"}",
      "{}",
      "{\"jobsWaiting\":\"true\"}",
      "{\"jobsWaiting\":1}",
      "[]",
      "not json at all",
      "",
  };
  for (const char* body : no) {
    EXPECT_FALSE(mm::resultReplySaysJobsWaiting(body, std::strlen(body))) << body;
  }
  EXPECT_FALSE(mm::resultReplySaysJobsWaiting(nullptr, 0));
}

TEST(JobResultReply, ItIsReadWhereverTheMemberSitsAndWhateverElseIsThere) {
  // The member is written last today, and a member this firmware does not know is not a reason to
  // stop reading one it does: the rule every reply of this protocol is read by (API §4).
  const char* const yes[] = {
      "{\"jobId\":12345,\"state\":\"succeeded\",\"duplicate\":true,\"late\":true,\"jobsWaiting\":true}",
      "{\"jobsWaiting\":true,\"jobId\":12345}",
      "{\"jobId\":12345,\"jobsWaiting\":true,\"somethingNew\":{\"a\":[1,2]}}",
  };
  for (const char* body : yes) {
    EXPECT_TRUE(mm::resultReplySaysJobsWaiting(body, std::strlen(body))) << body;
  }
}

// **The result of a read that asked no `ver` and no `board`**, byte for byte (task p1.39-107;
// meshmaster.dk's task p4.74-337): the snapshot of one value, whose `firmware` and `board` nothing
// filled, written by the writer every read's result goes through, inside the report every job's
// result goes through. The fixture waits in `contracts-ahead/`, and it says neither member.
TEST(JobResultReport, AReadThatAskedNoFactsMakesTheWaitingFixtureByteForByte) {
  static mm::ConfigSnapshot snapshot;
  snapshot.clear();
  ASSERT_TRUE(snapshot.put("name", "Grenaa Chimney #1"));
  char data[mm::kMinConfigReadResultCap];
  const std::size_t dataLen = mm::writeConfigReadResult(snapshot, data, sizeof data);
  ASSERT_GT(dataLen, 0u);
  EXPECT_EQ(std::string(data, dataLen), "{\"values\":{\"name\":\"Grenaa Chimney #1\"},\"raw\":[]}");

  const char* path[] = {"a1", "7f"};
  mm::JobReport r;
  r.clientId = "e7cb";
  r.outcome = mm::Outcome::Ok;
  r.startedAt = at("2026-09-18T10:00:05Z");
  r.finishedAt = at("2026-09-18T10:00:09Z");
  r.hasPathUsed = true;
  r.pathUsed = path;
  r.pathCount = 2;
  r.hasHops = true;
  r.hops = 2;
  r.hasRttMs = true;
  r.rttMs = 4210;
  r.transactions = 2;
  r.data = data;
  r.log = "login (admin) try 1: ok; 1 key(s), the claim's list, and no ver and no board; cli 'get name' try 1: ok";

  char out[1024];
  const std::size_t len = mm::writeJobResult(r, out, sizeof out);
  ASSERT_GT(len, 0u);
  const std::string written(out, len);
  EXPECT_EQ(written, waiting("JobResultReportConfigReadNoFacts"));
  EXPECT_EQ(written.find("\"firmware\""), std::string::npos) << written;
  EXPECT_EQ(written.find("\"board\""), std::string::npos) << written;
}

}  // namespace

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
