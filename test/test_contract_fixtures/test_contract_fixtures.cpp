// The contract fixtures are a copy, and this is the half of the rail that `pio test -e native`
// can see: every file MANIFEST.txt lists is here, is the size that was recorded, and is a JSON
// document; and nothing is in the directory that the manifest does not know about. The other half
// is tools/sync-fixtures.ps1 -Verify, which checks the SHA-256 of every file and which CI runs on
// every commit - hashing does not belong in a firmware test, but "the file somebody edited by
// hand is a different size" is caught here too.
//
// From F-01 on, the tests that round-trip the agent's envelopes read the same files.
//
// The last part of this file is tests/fixtures/contracts-ahead/, the envelopes a task writes here
// from its own line while meshmaster.dk has not landed them. **`kWaiting` below names every one of
// them**, each beside the bytes its task carries. Nothing waits today: the twenty-five that did came
// across in task p1.39-106's sync, every one the same bytes.

#include <gtest/gtest.h>

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifndef FIXTURES_DIR
#error "FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif
#ifndef AHEAD_FIXTURES_DIR
#error "AHEAD_FIXTURES_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

namespace fs = std::filesystem;

struct Entry {
  std::string sha256;
  std::uintmax_t size = 0;
  std::string name;
};

struct Manifest {
  std::string commit;
  std::vector<Entry> entries;
};

bool is_hex(const std::string& s, std::size_t len) {
  if (s.size() != len) return false;
  for (char c : s) {
    const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    if (!ok) return false;
  }
  return true;
}

fs::path fixtures_dir() { return fs::path(FIXTURES_DIR); }
fs::path ahead_dir() { return fs::path(AHEAD_FIXTURES_DIR); }

// "# source: <repo>/<path> at commit <sha>" and, for every file, "<sha256>  <bytes>  <name>".
Manifest read_manifest() {
  Manifest m;
  std::ifstream in(fixtures_dir() / "MANIFEST.txt");
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::string marker = "at commit ";
    if (line.rfind("# source:", 0) == 0) {
      const auto at = line.find(marker);
      if (at != std::string::npos) m.commit = line.substr(at + marker.size());
      continue;
    }
    if (line.empty() || line[0] == '#') continue;
    std::istringstream fields(line);
    Entry e;
    fields >> e.sha256 >> e.size;
    std::getline(fields >> std::ws, e.name);
    if (!e.name.empty()) m.entries.push_back(e);
  }
  return m;
}

// The top-level member names of a JSON object, in the order they are written. The same reading
// `test/support/Fixtures.h`'s `keysOf` makes, written again here because this suite links none of
// the fakes: a member name is a string at depth 1 that a colon follows.
std::vector<std::string> keys_of(const std::string& json) {
  std::vector<std::string> keys;
  int depth = 0;
  bool in_string = false;
  bool escaped = false;
  bool collecting = false;
  std::string current;
  for (std::size_t i = 0; i < json.size(); i++) {
    const char c = json[i];
    if (in_string) {
      if (escaped) {
        escaped = false;
      } else if (c == '\\') {
        escaped = true;
      } else if (c == '"') {
        in_string = false;
        if (collecting) {
          std::size_t j = i + 1;
          while (j < json.size() && json[j] == ' ') j++;
          if (j < json.size() && json[j] == ':') keys.push_back(current);
        }
        collecting = false;
        current.clear();
      } else if (collecting) {
        current.push_back(c);
      }
      continue;
    }
    if (c == '"') {
      in_string = true;
      collecting = depth == 1;
      current.clear();
    } else if (c == '{' || c == '[') {
      depth++;
    } else if (c == '}' || c == ']') {
      depth--;
    }
  }
  return keys;
}

std::string read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream all;
  all << in.rdbuf();
  return all.str();
}

// Not a parser: enough to say "this is a JSON document and not a fetch that went wrong" - the
// brackets outside strings balance and the whole of it is one object or array.
bool looks_like_json(const std::string& text) {
  std::size_t i = 0;
  while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) i++;
  if (i >= text.size() || (text[i] != '{' && text[i] != '[')) return false;

  int depth = 0;
  bool in_string = false;
  bool escaped = false;
  for (; i < text.size(); i++) {
    const char c = text[i];
    if (in_string) {
      if (escaped) { escaped = false; continue; }
      if (c == '\\') { escaped = true; continue; }
      if (c == '"') in_string = false;
      continue;
    }
    switch (c) {
      case '"': in_string = true; break;
      case '{':
      case '[': depth++; break;
      case '}':
      case ']':
        depth--;
        if (depth < 0) return false;
        break;
      default: break;
    }
  }
  return depth == 0 && !in_string;
}

}  // namespace

TEST(ContractFixtures, ManifestNamesTheMeshmasterCommitItCameFrom) {
  ASSERT_TRUE(fs::is_directory(fixtures_dir())) << fixtures_dir();
  ASSERT_TRUE(fs::exists(fixtures_dir() / "MANIFEST.txt"))
      << "run tools/sync-fixtures.ps1 - the fixtures are a copy, never written by hand";

  const Manifest m = read_manifest();
  EXPECT_TRUE(is_hex(m.commit, 40))
      << "MANIFEST.txt must record the full meshmaster.dk commit, not '" << m.commit << "'";
}

TEST(ContractFixtures, EveryListedFileIsHereAndIsTheRecordedSize) {
  const Manifest m = read_manifest();
  for (const Entry& e : m.entries) {
    const fs::path file = fixtures_dir() / e.name;
    ASSERT_TRUE(fs::exists(file)) << e.name << " is in MANIFEST.txt but not on disk";
    EXPECT_EQ(e.size, fs::file_size(file))
        << e.name << " is not the size MANIFEST.txt recorded; change it in meshmaster.dk and sync";
    EXPECT_TRUE(is_hex(e.sha256, 64)) << e.name << ": MANIFEST.txt holds no SHA-256";
    EXPECT_TRUE(looks_like_json(read_file(file))) << e.name << " is not a JSON document";
  }
}

TEST(ContractFixtures, NothingInTheDirectoryIsMissingFromTheManifest) {
  const Manifest m = read_manifest();
  for (const auto& item : fs::directory_iterator(fixtures_dir())) {
    if (!item.is_regular_file() || item.path().extension() != ".json") continue;
    const std::string name = item.path().filename().string();
    bool listed = false;
    for (const Entry& e : m.entries) {
      if (e.name == name) { listed = true; break; }
    }
    EXPECT_TRUE(listed) << name << " is in the directory but not in MANIFEST.txt - a fixture that "
                                   "was not copied by tools/sync-fixtures.ps1";
  }
}

// The settings' five nested fixtures (task p1.25-77, meshmaster.dk's task p4.52-271): the rule
// the copied tree's README states, over the deepest nesting it has - a key inside an ask inside a
// member inside a reply. Held against the copied tree, which is the contract.
TEST(ContractFixtures, TheSettingsNestedOnesAreHeldVerbatimByTheirEnvelope) {
  const std::string member = read_file(fixtures_dir() / "HeartbeatSettings.json");
  const std::string heartbeat = read_file(fixtures_dir() / "AgentHeartbeatSettings.json");
  const std::string reply = read_file(fixtures_dir() / "HeartbeatReplySettings.json");
  const std::string replyMember = read_file(fixtures_dir() / "SettingsReply.json");
  const std::string ask = read_file(fixtures_dir() / "SettingsAsk.json");
  const std::string value = read_file(fixtures_dir() / "SettingValue.json");
  const std::string report = read_file(fixtures_dir() / "SettingsReport.json");
  const std::string description = read_file(fixtures_dir() / "SettingDescription.json");
  const std::string result = read_file(fixtures_dir() / "SettingsResult.json");
  for (const std::string* one : {&member, &heartbeat, &reply, &replyMember, &ask, &value, &report, &description,
                                 &result}) {
    ASSERT_FALSE(one->empty()) << "run tools/sync-fixtures.ps1";
  }

  // Each is the whole of its file less the trailing newline, inside the one that carries it.
  const auto body = [](const std::string& text) { return text.substr(0, text.size() - 1); };
  EXPECT_NE(std::string::npos, heartbeat.find(body(member)))
      << "AgentHeartbeatSettings.json no longer holds HeartbeatSettings.json verbatim";
  EXPECT_NE(std::string::npos, reply.find(body(replyMember)))
      << "HeartbeatReplySettings.json no longer holds SettingsReply.json verbatim";
  EXPECT_NE(std::string::npos, replyMember.find(body(ask)))
      << "SettingsReply.json no longer holds SettingsAsk.json verbatim";
  EXPECT_NE(std::string::npos, ask.find(body(value)))
      << "SettingsAsk.json no longer holds SettingValue.json verbatim";
  EXPECT_NE(std::string::npos, report.find(body(description)))
      << "SettingsReport.json no longer holds SettingDescription.json verbatim";

  // And the heartbeat is AgentHeartbeat.json with the member appended, which is what makes the
  // two one sample rather than two agents.
  const std::string whole = read_file(fixtures_dir() / "AgentHeartbeat.json");
  ASSERT_FALSE(whole.empty());
  std::string base = whole;
  while (!base.empty() && (base.back() == '\n' || base.back() == '\r')) base.pop_back();
  ASSERT_FALSE(base.empty());
  EXPECT_EQ(base.substr(0, base.size() - 1), heartbeat.substr(0, base.size() - 1))
      << "AgentHeartbeatSettings.json is no longer AgentHeartbeat.json plus the settings member";

  // The result is nobody's member: it is a body of its own, on a route of its own.
  EXPECT_EQ(std::string::npos, reply.find(body(result)));
}

// The two nested pairs of the update's fixtures (task p1.15-61, meshmaster.dk's task 244), now
// that the sync of 19 November has brought them across: a member that is a file of its own
// appears inside the envelope that carries it, byte for byte. It is the rule the fixtures'
// README states, and it is held here against the copied tree, which is the contract.
TEST(ContractFixtures, TheNestedOnesAreHeldVerbatimByTheirEnvelope) {
  const std::string member = read_file(fixtures_dir() / "HeartbeatUpdate.json");
  const std::string heartbeat = read_file(fixtures_dir() / "AgentHeartbeatUpdate.json");
  const std::string ask = read_file(fixtures_dir() / "UpdateAsk.json");
  const std::string reply = read_file(fixtures_dir() / "HeartbeatReplyUpdate.json");
  ASSERT_FALSE(member.empty()) << "run tools/sync-fixtures.ps1";
  ASSERT_FALSE(heartbeat.empty()) << "run tools/sync-fixtures.ps1";
  ASSERT_FALSE(ask.empty()) << "run tools/sync-fixtures.ps1";
  ASSERT_FALSE(reply.empty()) << "run tools/sync-fixtures.ps1";

  // Each of the two is the whole of its file less the trailing newline, inside the other.
  EXPECT_NE(std::string::npos, heartbeat.find(member.substr(0, member.size() - 1)))
      << "AgentHeartbeatUpdate.json no longer holds HeartbeatUpdate.json verbatim";
  EXPECT_NE(std::string::npos, reply.find(ask.substr(0, ask.size() - 1)))
      << "HeartbeatReplyUpdate.json no longer holds UpdateAsk.json verbatim";

  // And the heartbeat is AgentHeartbeat.json with the member appended, which is what makes the
  // two one sample rather than two agents.
  const std::string whole = read_file(fixtures_dir() / "AgentHeartbeat.json");
  ASSERT_FALSE(whole.empty());
  std::string body = whole;
  while (!body.empty() && (body.back() == '\n' || body.back() == '\r')) body.pop_back();
  ASSERT_FALSE(body.empty());
  EXPECT_EQ(body.substr(0, body.size() - 1), heartbeat.substr(0, body.size() - 1))
      << "AgentHeartbeatUpdate.json is no longer AgentHeartbeat.json plus the update member";
}
// The console's four that nest (task p1.31-88): the same rule over the console's files. A member that is a file of its own appears inside the envelope that
// carries it, byte for byte - and the heartbeat is `AgentHeartbeat.json` with the member appended,
// which is what makes the two one sample rather than two agents.
TEST(ContractFixtures, TheConsolesNestedOnesAreHeldVerbatimByTheirEnvelope) {
  const std::string member = read_file(fixtures_dir() / "HeartbeatConsole.json");
  const std::string heartbeat = read_file(fixtures_dir() / "AgentHeartbeatConsole.json");
  const std::string replyMember = read_file(fixtures_dir() / "ConsoleReply.json");
  const std::string reply = read_file(fixtures_dir() / "HeartbeatReplyConsole.json");
  const std::string ask = read_file(fixtures_dir() / "ConsoleAsk.json");
  const std::string result = read_file(fixtures_dir() / "ConsoleResult.json");
  for (const std::string* one : {&member, &heartbeat, &replyMember, &reply, &ask, &result}) {
    ASSERT_FALSE(one->empty());
  }

  const auto body = [](const std::string& text) { return text.substr(0, text.size() - 1); };
  EXPECT_NE(std::string::npos, heartbeat.find(body(member)))
      << "AgentHeartbeatConsole.json no longer holds HeartbeatConsole.json verbatim";
  EXPECT_NE(std::string::npos, reply.find(body(replyMember)))
      << "HeartbeatReplyConsole.json no longer holds ConsoleReply.json verbatim";
  EXPECT_NE(std::string::npos, replyMember.find(body(ask)))
      << "ConsoleReply.json no longer holds ConsoleAsk.json verbatim";

  const std::string whole = read_file(fixtures_dir() / "AgentHeartbeat.json");
  ASSERT_FALSE(whole.empty());
  std::string base = whole;
  while (!base.empty() && (base.back() == '\n' || base.back() == '\r')) base.pop_back();
  ASSERT_FALSE(base.empty());
  EXPECT_EQ(base.substr(0, base.size() - 1), heartbeat.substr(0, base.size() - 1))
      << "AgentHeartbeatConsole.json is no longer AgentHeartbeat.json plus the console member";

  // The result is nobody's member: a body of its own, on a route of its own.
  EXPECT_EQ(std::string::npos, reply.find(body(result)));
}

// The region load's own nesting (task p1.33-96): `RegionLoadReport.json` is a record and the
// three results carry it, so the file is inside the result that reports a closed load byte for
// byte - and the claim is `ClaimedJob.json` with the one member appended, which is what makes the
// member an addition to the claim rather than a claim of its own.
TEST(ContractFixtures, TheRegionLoadsAreHeldVerbatimByTheEnvelopesThatCarryThem) {
  const std::string member = read_file(fixtures_dir() / "RegionLoadReport.json");
  const std::string closed = read_file(fixtures_dir() / "JobResultReportRegionClosed.json");
  const std::string claim = read_file(fixtures_dir() / "ClaimedJobCloseRegionLoad.json");
  const std::string base = read_file(fixtures_dir() / "ClaimedJob.json");
  for (const std::string* one : {&member, &closed, &claim, &base}) {
    ASSERT_FALSE(one->empty()) << "run tools/sync-fixtures.ps1";
  }

  const auto body = [](const std::string& text) { return text.substr(0, text.size() - 1); };
  EXPECT_NE(std::string::npos, closed.find(body(member)))
      << "JobResultReportRegionClosed.json no longer holds RegionLoadReport.json verbatim";
  // The claim: every byte of `ClaimedJob.json` less its closing brace, then the member.
  std::string head = body(base);
  ASSERT_EQ('}', head.back());
  head.pop_back();
  EXPECT_EQ(head + ",\"closeRegionLoad\":true}\n", claim)
      << "ClaimedJobCloseRegionLoad.json is no longer ClaimedJob.json plus the one member";

  // The other two states carry the member too, and neither carries `regions`: a load that was
  // never open loaded nothing, and one that answered nothing said nothing of a count.
  for (const char* name : {"JobResultReportRegionNone.json", "JobResultReportRegionUnanswered.json"}) {
    const std::string result = read_file(fixtures_dir() / name);
    ASSERT_FALSE(result.empty()) << name;
    EXPECT_NE(std::string::npos, result.find("\"regionLoad\":{\"state\":\"")) << name;
    EXPECT_EQ(std::string::npos, result.find("\"regions\":")) << name;
  }
}

// A job on the access list's four (task p1.33-97): the heartbeat is `AgentHeartbeat.json` with the
// one member appended - which is what makes `accessList` an addition to the heartbeat and not a
// heartbeat of its own - and each of the three members is **last** in the envelope that carries
// it, which is the whole of the contract's placement rule.
TEST(ContractFixtures, TheAccessListsFourAreTheirEnvelopesWithTheMemberLast) {
  const std::string heartbeat = read_file(fixtures_dir() / "AgentHeartbeatAccessList.json");
  const std::string claim = read_file(fixtures_dir() / "ClaimedJobLoginNone.json");
  const std::string none = read_file(fixtures_dir() / "JobResultReportLoginNone.json");
  const std::string after = read_file(fixtures_dir() / "JobResultReportLoginAfterSilence.json");
  const std::string base = read_file(fixtures_dir() / "AgentHeartbeat.json");
  for (const std::string* one : {&heartbeat, &claim, &none, &after, &base}) {
    ASSERT_FALSE(one->empty()) << "run tools/sync-fixtures.ps1";
  }

  // The heartbeat: every byte of `AgentHeartbeat.json` less its closing brace, then the member.
  std::string head = base;
  while (!head.empty() && (head.back() == '\n' || head.back() == '\r')) head.pop_back();
  ASSERT_EQ('}', head.back());
  head.pop_back();
  EXPECT_EQ(head + ",\"accessList\":true}\n", heartbeat)
      << "AgentHeartbeatAccessList.json is no longer AgentHeartbeat.json plus the one member";

  // Last in each envelope, and `true` rather than a word in the heartbeat: one shape on the wire.
  EXPECT_NE(std::string::npos, heartbeat.find(",\"accessList\":true}"));
  EXPECT_NE(std::string::npos, claim.find(",\"login\":\"none\"}"));
  EXPECT_NE(std::string::npos, none.find(",\"login\":\"none\"}"));
  EXPECT_NE(std::string::npos, after.find(",\"login\":\"afterSilence\"}"));
  // A `none` result carries **no** `loggedInAs`: no login was made, so no login fell short.
  EXPECT_EQ(std::string::npos, none.find("\"loggedInAs\""));
  // And the claim's pair is an `acl` pair at admin, which is what earns the word at all.
  EXPECT_NE(std::string::npos, claim.find("\"credentialClass\":\"acl\""));
  EXPECT_NE(std::string::npos, claim.find("\"credential\":{\"acl\":3}"));
}

// **The way home's two are their envelopes with the member inside the `path` record** (task
// p1.34-98). `hops` is the way out and `home` the way home, and because `PathInfo.Home` is declared
// after that record's positional parameters the member lands after `learnedAt` - the last of the
// four and not the second. The same record carries it in a result and in a claim, which is why the
// two files are the two envelopes that hold one.
TEST(ContractFixtures, TheWayHomesTwoCarryTheMemberLastOfThePathRecord) {
  const std::string result = read_file(fixtures_dir() / "DiscoverResultHome.json");
  const std::string claim = read_file(fixtures_dir() / "ClaimedJobPathHome.json");
  const std::string baseClaim = read_file(fixtures_dir() / "ClaimedJob.json");
  for (const std::string* one : {&result, &claim, &baseClaim}) {
    ASSERT_FALSE(one->empty()) << "run tools/sync-fixtures.ps1";
  }

  // The **claim** is still its copied envelope with the member inserted before the `path` object's
  // closing brace and nothing else moved, which is what makes it the shape this firmware reads.
  const std::string claimPathEnd = "2026-09-18T10:00:00Z\"}";
  std::string wantClaim = baseClaim;
  ASSERT_NE(std::string::npos, wantClaim.find(claimPathEnd));
  wantClaim.replace(wantClaim.find(claimPathEnd), claimPathEnd.size(),
                    "2026-09-18T10:00:00Z\",\"home\":[\"7f\",\"a1\"]}");
  EXPECT_EQ(wantClaim, claim) << "ClaimedJobPathHome.json is no longer ClaimedJob.json plus the member";

  // The **result** is a named second sample of its own and not `DiscoverResult.json` plus a member:
  // its hops and its `learnedAt` are job 83257's, which is the job the whole of task p4.65-297 and
  // this one were written for. What holds of both is the one thing the record decides - the member
  // is **after** `learnedAt`, last of the four, because `PathInfo.Home` is a property declared after
  // that record's positional parameters.
  EXPECT_LT(result.find("\"learnedAt\""), result.find("\"home\""));
  EXPECT_LT(claim.find("\"learnedAt\""), claim.find("\"home\""));
  EXPECT_NE(result.find("\"home\":[\"89b8\",\"6933\"]}"), std::string::npos)
      << "the hops the reply came home by, last of the path record: " << result;

  // And `DiscoverResult.json` itself is untouched: `home` is absent by contract, so the copied tree
  // puts it on this sample and leaves the base alone.
  EXPECT_EQ(read_file(fixtures_dir() / "DiscoverResult.json").find("\"home\""), std::string::npos);
}

// **The three members of a job's paths go after everything else** (task p1.34-99): `pathHome`,
// `pathHomeFrom` and `air`, in that order, after `log` and after every optional member of the
// record - which is where `JobResultReport`'s own parameter order ends. `test/support/Fixtures.h`'s
// `withTheLastMembers` says exactly that of a run's result, and this is what makes that claim the
// contract's rather than the helper's.
TEST(ContractFixtures, ThePathsOfAJobAreTheResultsOwnMembersAfterEverythingElse) {
  const std::string paths = read_file(fixtures_dir() / "JobResultReportPaths.json");
  const std::string air = read_file(fixtures_dir() / "JobAir.json");
  const std::string base = read_file(fixtures_dir() / "JobResultReport.json");
  for (const std::string* one : {&paths, &air, &base}) {
    ASSERT_FALSE(one->empty()) << "run tools/sync-fixtures.ps1";
  }

  // The base is byte for byte what it was: all three are absent by contract.
  for (const char* member : {"pathHome", "pathHomeFrom", "air"}) {
    EXPECT_EQ(base.find(std::string("\"") + member + "\":"), std::string::npos)
        << "JobResultReport.json carries " << member << ", and all three are absent by contract";
  }

  // And the sample's own keys are the base's keys and then these three, in this order and last.
  const std::vector<std::string> want = keys_of(base);
  std::vector<std::string> got = keys_of(paths);
  ASSERT_EQ(got.size(), want.size() + 3) << paths;
  for (std::size_t i = 0; i < want.size(); i++) EXPECT_EQ(got[i], want[i]) << "member " << i;
  EXPECT_EQ(got[want.size()], "pathHome");
  EXPECT_EQ(got[want.size() + 1], "pathHomeFrom");
  EXPECT_EQ(got[want.size() + 2], "air");

  // `JobAir.json` is the member as a record of its own, and the result nests it verbatim - as
  // `JobResultReportRegionClosed.json` nests `RegionLoadReport.json`.
  std::string bare = air;
  while (!bare.empty() && (bare.back() == '\n' || bare.back() == '\r')) bare.pop_back();
  EXPECT_NE(paths.find("\"air\":" + bare), std::string::npos)
      << "JobResultReportPaths.json no longer holds JobAir.json verbatim";
  EXPECT_NE(bare.find("{\"sent\":"), std::string::npos) << bare;
  for (const char* member : {"sent", "relayHeard", "asked", "answered"}) {
    EXPECT_NE(bare.find(std::string("\"") + member + "\":"), std::string::npos) << member << " is not in " << bare;
  }
}

// **The claim's firmware level is the `none` claim with the member last** (task p1.36-103). The
// contract's line says the bytes outright: `ClaimedJobLoginNone.json` with `,"firmwareLevel":2`
// before the closing brace. So the two files are held to each other here, which is what
// makes this file the `none` claim plus one member rather than a claim of its own - and the member
// is **after** `login`, last of the envelope, as every member a task adds to a claim has been.
TEST(ContractFixtures, TheFirmwareLevelIsTheNoneClaimWithTheMemberLast) {
  const std::string level = read_file(fixtures_dir() / "ClaimedJobFirmwareLevel.json");
  const std::string none = read_file(fixtures_dir() / "ClaimedJobLoginNone.json");
  ASSERT_FALSE(level.empty());
  ASSERT_FALSE(none.empty());

  std::string head = none;
  while (!head.empty() && (head.back() == '\n' || head.back() == '\r')) head.pop_back();
  ASSERT_EQ('}', head.back());
  head.pop_back();
  EXPECT_EQ(head + ",\"firmwareLevel\":2}\n", level)
      << "ClaimedJobFirmwareLevel.json is no longer ClaimedJobLoginNone.json plus the one member";

  // Last of the envelope, after the word that earns it: a job that logs in takes its own login's
  // answer, so the level only ever travels beside `login: none`.
  EXPECT_NE(std::string::npos, level.find(",\"login\":\"none\",\"firmwareLevel\":2}"));
  // And a number, not a word: `FIRMWARE_VER_LEVEL` is a byte of the login reply.
  EXPECT_EQ(std::string::npos, level.find("\"firmwareLevel\":\""));
}

// **The result's firmware level is the ok result with the member last** (task p1.37-104). The
// contract's line says the bytes outright: `JobResultReport.json` with `,"firmwareLevel":2` before
// the closing brace. The member goes **after** `air`, which is where `JobResultReport`'s
// own parameter order ends, and `JobResultReport.json` carries neither `air` nor this: both are
// absent by contract and live on named second samples.
TEST(ContractFixtures, TheResultsFirmwareLevelIsTheResultWithTheMemberLast) {
  const std::string level = read_file(fixtures_dir() / "JobResultReportFirmwareLevel.json");
  const std::string base = read_file(fixtures_dir() / "JobResultReport.json");
  ASSERT_FALSE(level.empty());
  ASSERT_FALSE(base.empty()) << "run tools/sync-fixtures.ps1";

  std::string head = base;
  while (!head.empty() && (head.back() == '\n' || head.back() == '\r')) head.pop_back();
  ASSERT_EQ('}', head.back());
  head.pop_back();
  EXPECT_EQ(head + ",\"firmwareLevel\":2}\n", level)
      << "JobResultReportFirmwareLevel.json is no longer JobResultReport.json plus the one member";

  // The base is byte for byte what it was: the member is absent by contract, so the copied tree
  // puts it on a sample of its own and leaves the ok result alone.
  EXPECT_EQ(base.find("\"firmwareLevel\""), std::string::npos)
      << "JobResultReport.json carries the member, and it is absent by contract";

  // Its own keys are the base's keys and then this one, last.
  const std::vector<std::string> want = keys_of(base);
  const std::vector<std::string> got = keys_of(level);
  ASSERT_EQ(got.size(), want.size() + 1) << level;
  for (std::size_t i = 0; i < want.size(); i++) EXPECT_EQ(got[i], want[i]) << "member " << i;
  EXPECT_EQ(got.back(), "firmwareLevel");

  // And a number, not a word: `FIRMWARE_VER_LEVEL` is one byte of a login reply.
  EXPECT_EQ(std::string::npos, level.find("\"firmwareLevel\":\""));
}

// ---------------------------------------------------------------------------------------------
// The fixtures that wait (task p1.15-56)
//
// `tests/fixtures/contracts-ahead/` is **not** a copy: each file there is an envelope written
// here from the line of the task that needs it, because the two repositories' piles run at the
// same time and meshmaster.dk has not put it on its master. `tools/sync-fixtures.ps1` does not
// touch the directory and MANIFEST.txt does not list it. What this suite can hold such a file to
// is the bytes: they are the task's line exactly, so that when the sync brings the real file the
// two can be compared byte for byte and a wire the two ends do not agree on is found before any
// release.
//
// **Two wait today**, task p1.39-107's. Thirty-five have before them, and all of those came across
// as the bytes that had waited: ten in the syncs of 19 November and of task p1.25-77, and
// twenty-five in task p1.39-106's. A task that writes a waiting fixture adds `{"Name.json", kName}`
// to `kWaiting`, with the line it carries above it, and `NoneOfThemIsUnaccountedFor` fails until it
// does.

struct Waiting {
  const char* name;
  const char* line;
};

// **A read of one key that asks no `ver` and no `board`** (task p1.39-107; meshmaster.dk's task
// p4.74-337, which had not landed when this was written). The contract's words name the two files
// and say what each holds, and not their bytes: "a claim of a `config.read` whose payload is
// `{"keys":["name"],"facts":false}`" and "the report of its result: `values` with that one key,
// and no `firmware` and no `board`". So the claim is `ClaimedJob.json` with its type and its
// payload changed and nothing else moved, and the report is `JobResultReport.json`'s envelope
// around a `ConfigReadResult` of the one value. What the sync has to compare is in the README.
const char kClaimedJobConfigReadNoFacts[] =
    "{\"id\":12345,\"type\":\"config.read\",\"repeater\":{\"id\":17,\"label\":\"Grenaa Chimney #1\",\"publicKey\":\"a1b2\"},\"credentialClass\":\"guest\",\"leaseUntil\":\"2026-09-18T10:02:03Z\",\"timeouts\":{\"perHopMs\":8000,\"loginMs\":16000},\"payload\":{\"keys\":[\"name\"],\"facts\":false},\"credential\":{\"guestPassword\":\"guest-pw-sample\"},\"path\":{\"hops\":[\"a1\",\"7f\"],\"source\":\"advert\",\"learnedAt\":\"2026-09-18T10:00:00Z\"},\"idempotencyKey\":\"schedule:17:status:2026-09-18T10:00Z\",\"groupWith\":[12346]}\n";
const char kJobResultReportConfigReadNoFacts[] =
    "{\"clientId\":\"e7cb\",\"outcome\":\"ok\",\"startedAt\":\"2026-09-18T10:00:05Z\",\"finishedAt\":\"2026-09-18T10:00:09Z\",\"pathUsed\":[\"a1\",\"7f\"],\"hops\":2,\"rttMs\":4210,\"transactions\":2,\"data\":{\"values\":{\"name\":\"Grenaa Chimney #1\"},\"raw\":[]},\"log\":\"login (admin) try 1: ok; 1 key(s), the claim's list, and no ver and no board; cli 'get name' try 1: ok\"}\n";

const std::vector<Waiting> kWaiting = {
    {"ClaimedJobConfigReadNoFacts.json", kClaimedJobConfigReadNoFacts},
    {"JobResultReportConfigReadNoFacts.json", kJobResultReportConfigReadNoFacts},
};

// The claim that waits is the copied `ClaimedJob.json` with the two things the contract's words
// name changed - the type, and the payload - so a member the copied claim gains or moves is found
// here and not at the sync.
TEST(WaitingFixtures, TheNoFactsClaimIsTheCopiedClaimWithItsTypeAndItsPayload) {
  std::string claim = read_file(fixtures_dir() / "ClaimedJob.json");
  const std::string type = "\"type\":\"status\"";
  const std::string payload = "\"payload\":{}";
  ASSERT_NE(claim.find(type), std::string::npos);
  claim.replace(claim.find(type), type.size(), "\"type\":\"config.read\"");
  ASSERT_NE(claim.find(payload), std::string::npos);
  claim.replace(claim.find(payload), payload.size(), "\"payload\":{\"keys\":[\"name\"],\"facts\":false}");
  EXPECT_EQ(read_file(ahead_dir() / "ClaimedJobConfigReadNoFacts.json"), claim);
}

// And the report that waits says neither `firmware` nor `board`, anywhere in it: the two members
// a server reads, absent, as *not asked*.
TEST(WaitingFixtures, TheNoFactsReportSaysNeitherTheFirmwareNorTheBoard) {
  const std::string report = read_file(ahead_dir() / "JobResultReportConfigReadNoFacts.json");
  EXPECT_NE(report.find("\"data\":{\"values\":{\"name\":\"Grenaa Chimney #1\"},\"raw\":[]}"), std::string::npos) << report;
  EXPECT_EQ(report.find("\"firmware\""), std::string::npos) << report;
  EXPECT_EQ(report.find("\"board\""), std::string::npos) << report;
}

TEST(WaitingFixtures, TheyAreTheirTasksLineByteForByte) {
  ASSERT_TRUE(fs::is_directory(ahead_dir())) << ahead_dir();
  for (const Waiting& w : kWaiting) {
    const fs::path file = ahead_dir() / w.name;
    ASSERT_TRUE(fs::exists(file)) << file;
    EXPECT_EQ(read_file(file), std::string(w.line))
        << w.name
        << ": a waiting fixture is the line its task carries, and nothing else - it is compared "
           "with the copied file byte for byte when the sync brings it";
  }
}

// Every file in the directory is one of the lines above: a waiting fixture that no test holds to
// its task's line would be a wire nobody checked.
TEST(WaitingFixtures, NoneOfThemIsUnaccountedFor) {
  for (const auto& item : fs::directory_iterator(ahead_dir())) {
    if (!item.is_regular_file() || item.path().extension() != ".json") continue;
    const std::string name = item.path().filename().string();
    bool held = false;
    for (const Waiting& w : kWaiting) {
      if (name == w.name) { held = true; break; }
    }
    EXPECT_TRUE(held) << name << " is waiting and no test holds it to the line of the task that wrote it";
  }
}

TEST(WaitingFixtures, NoneOfThemIsInTheCopiedTreeOrItsManifest) {
  const Manifest m = read_manifest();
  for (const auto& item : fs::directory_iterator(ahead_dir())) {
    if (!item.is_regular_file() || item.path().extension() != ".json") continue;
    const std::string name = item.path().filename().string();
    EXPECT_TRUE(looks_like_json(read_file(item.path()))) << name << " is not a JSON document";
    for (const Entry& e : m.entries) {
      EXPECT_NE(e.name, name) << name << " is waiting and is also in MANIFEST.txt: the sync has "
                                         "brought it, so point the tests at the copied tree and "
                                         "delete the waiting one (the pile's FOLLOWUPS.md)";
    }
    EXPECT_FALSE(fs::exists(fixtures_dir() / name))
        << name << " is in the copied tree now; the waiting one has had its day";
  }
}

// PlatformIO's googletest integration links no gtest_main, so every test file brings its own -
// the pattern of MeshCore's own test/ at the pin.
int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
