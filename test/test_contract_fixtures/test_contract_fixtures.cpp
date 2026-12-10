// The contract fixtures are a copy, and this is the half of the rail that `pio test -e native`
// can see: every file MANIFEST.txt lists is here, is the size that was recorded, and is a JSON
// document; and nothing is in the directory that the manifest does not know about. The other half
// is tools/sync-fixtures.ps1 -Verify, which checks the SHA-256 of every file and which CI runs on
// every commit - hashing does not belong in a firmware test, but "the file somebody edited by
// hand is a different size" is caught here too.
//
// From F-01 on, the tests that round-trip the agent's envelopes read the same files.
//
// The second half of this file is tests/fixtures/contracts-ahead/, the envelopes a task writes
// here from its own line while meshmaster.dk has not landed them. **One waits**:
// `RouteFloodPayload.json`, the payload of the job type task p1.29-86 built, from the contract
// text that repository's task p4.58-282 carries word for word.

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
// **One waits today**, and the ten before it came across in two syncs - the neighbours result and
// the update's five on 19 November (tasks p1.15-56 and p1.15-61), and the four claims and answers
// of tasks p1.20-69 and p1.20-70 in task p1.25-77's sync, each the same bytes as the line that had
// waited. A task that writes a waiting fixture adds `{"Name.json", kName}` to `kWaiting`, with
// the line it carries above it, and `NoneOfThemIsUnaccountedFor` fails until it does.

struct Waiting {
  const char* name;
  const char* line;
};

// `RouteFloodPayload` (task p1.29-86; meshmaster.dk's task p4.58-282): the payload of
// `route.flood`, whose one member is optional - a region's name for this one flood, as an exit
// node's own `flood.scope` may be one, and never `*`. A payload that names none is `{}`, which is
// the bytes `DiscoverPayload.json` already carries in the copied tree and is not a file of its
// own; the scope is what this sample is for.
const char kRouteFloodPayload[] = "{\"scope\":\"dk-jylland\"}\n";

const std::vector<Waiting> kWaiting = {
    {"RouteFloodPayload.json", kRouteFloodPayload},
};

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
