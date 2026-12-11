// A board that cannot keep what it is told says so (task p1.30-87, src/StorageHealth.h).
//
// A ThinkNode M7 on 0.7.11 refused `set meshmaster.token`, had no identity and found no entry in a
// partition table it had just booted from, and the one line that said the settings had never
// opened went to the serial port before the log existed - so `dump` did not have it and `status`
// did not say it. Two things are held here:
//
//   the line      `mm::StorageHealth` driven through each of the three faults and every
//                 combination of them: what it says, that it names which of them went wrong, that
//                 a board where none did has no line at all, and that reporting one twice does not
//                 make the line grow.
//   the wiring    a walk over `src/main.cpp`: each of the three is reported where it is found and
//                 each prints an error line at the same place, and `printStatus` prints the line
//                 above everything but the table keeper's.
//
// What the *flash* half of it is - the driver's bytes against the memory map's - is
// test/test_partition_table's, where the seam the table's own tests use already is.

#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "StorageHealth.h"

#ifndef PROJECT_DIR
#error "PROJECT_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

namespace fs = std::filesystem;

std::string readFile(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

size_t occurrences(const std::string& text, const std::string& needle) {
  size_t n = 0;
  for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) n++;
  return n;
}

// One function of src/main.cpp, from its signature to the closing brace in the first column.
std::string functionBody(const std::string& text, const std::string& signature) {
  const size_t at = text.find(signature);
  if (at == std::string::npos) return std::string();
  const size_t end = text.find("\n}", at);
  if (end == std::string::npos) return std::string();
  return text.substr(at, end - at);
}

std::string line(const mm::StorageHealth& health) { return std::string(health.line()); }

}  // namespace

// ---- the line ---------------------------------------------------------------------------------

TEST(StorageHealth, ABoardThatCanStoreHasNoLineAtAll) {
  mm::StorageHealth health;
  EXPECT_FALSE(health.cannotStore());
  EXPECT_EQ("", line(health)) << "a healthy board prints exactly what it printed before this task";
}

TEST(StorageHealth, TheSettingsThatDidNotOpenAreNamedAndSoIsWhatItMeans) {
  mm::StorageHealth health;
  health.settingsCouldNotBeOpened();
  EXPECT_TRUE(health.cannotStore());
  EXPECT_EQ("cannot store: NVS could not be opened - nothing you type will be kept", line(health));
}

TEST(StorageHealth, TheIdentityThatCouldNotBeSavedIsItsOwnFault) {
  mm::StorageHealth health;
  health.theIdentityCouldNotBeSaved();
  EXPECT_TRUE(health.cannotStore());
  EXPECT_EQ("cannot store: the identity could not be saved - nothing you type will be kept", line(health));
}

TEST(StorageHealth, TheDriverThatDisagreesWithTheMapIsSaidInWordsOfItsOwn) {
  mm::StorageHealth health;
  health.theDriverDisagreesWithTheMap(0x38);
  EXPECT_TRUE(health.cannotStore());
  EXPECT_EQ(
      "cannot store: the flash driver and the memory map disagree at byte 0x038 of the table's sector - nothing you "
      "type will be kept",
      line(health))
      << "the fault, not a symptom of it: two ways of reading one sector, disagreeing";
}

TEST(StorageHealth, AllThreeAtOnceAreOneLineThatNamesEveryOneOfThem) {
  mm::StorageHealth health;
  health.settingsCouldNotBeOpened();
  health.theIdentityCouldNotBeSaved();
  health.theDriverDisagreesWithTheMap(0);
  const std::string one = line(health);
  EXPECT_NE(std::string::npos, one.find("NVS could not be opened"));
  EXPECT_NE(std::string::npos, one.find("the identity could not be saved"));
  EXPECT_NE(std::string::npos, one.find("disagree at byte 0x000 of the table's sector"));
  EXPECT_NE(std::string::npos, one.find("nothing you type will be kept"));
  EXPECT_EQ(std::string::npos, one.find('\n')) << "one line, whatever went wrong";
  EXPECT_EQ(1u, occurrences(one, "cannot store: "));
  EXPECT_LT(one.size(), 220u) << "it has to fit the buffer `status` prints it from";
}

TEST(StorageHealth, ReportingOneTwiceDoesNotMakeTheLineGrow) {
  mm::StorageHealth health;
  health.settingsCouldNotBeOpened();
  const std::string once = line(health);
  health.settingsCouldNotBeOpened();
  health.settingsCouldNotBeOpened();
  EXPECT_EQ(once, line(health));
}

TEST(StorageHealth, TheFirstByteReportedIsTheOneTheLineKeeps) {
  mm::StorageHealth health;
  health.theDriverDisagreesWithTheMap(0x004);
  health.theDriverDisagreesWithTheMap(0xC00);
  EXPECT_NE(std::string::npos, line(health).find("byte 0x004 of"))
      << "a second report is the same fault seen again, and a later byte says nothing more";
}

TEST(StorageHealth, TheOrderTheFaultsAreReportedInDoesNotChangeTheLine) {
  mm::StorageHealth a;
  a.settingsCouldNotBeOpened();
  a.theIdentityCouldNotBeSaved();
  mm::StorageHealth b;
  b.theIdentityCouldNotBeSaved();
  b.settingsCouldNotBeOpened();
  EXPECT_EQ(line(a), line(b));
  EXPECT_EQ("cannot store: NVS could not be opened; the identity could not be saved - nothing you type will be kept",
            line(a));
}

// ---- and the wiring, as a walk over src/main.cpp -----------------------------------------------

TEST(StorageHealth, EachOfTheThreeIsReportedWhereItIsFoundAndLoggedAsAnError) {
  const std::string main = readFile(fs::path(PROJECT_DIR) / "src/main.cpp");
  ASSERT_FALSE(main.empty()) << "src/main.cpp could not be read";

  const std::string setup = functionBody(main, "\nvoid setup() {");
  ASSERT_FALSE(setup.empty()) << "src/main.cpp has no setup()";
  EXPECT_NE(std::string::npos, setup.find("storageHealth.settingsCouldNotBeOpened();"))
      << "the settings that did not open are reported in setup(), where begin() is called";
  EXPECT_NE(std::string::npos, setup.find("LOG_E(\"settings: NVS could not be opened"))
      << "and as an error line, so that `dump` has it - a bare Serial print is what 0.7.11 did";
  EXPECT_EQ(std::string::npos, setup.find("Serial.println(\"error: NVS could not be opened"))
      << "the bare print is gone, not doubled";

  // The one check of the driver against the map: once, in setup(), and nowhere else in the file.
  EXPECT_EQ(1u, occurrences(main, "theDriverAgreesWithTheMap("))
      << "once at boot, which is what the clock being set once makes enough";
  EXPECT_NE(std::string::npos, setup.find("theDriverAgreesWithTheMap(mm::partitionTableFlash())"));
  EXPECT_NE(std::string::npos, setup.find("storageHealth.theDriverDisagreesWithTheMap(reading.at);"));
  EXPECT_NE(std::string::npos, setup.find("LOG_E(\"%s\", reading.line);"))
      << "the mismatch is an error line in the log, in the words PartitionTable.cpp gives it";

  const std::string identity = functionBody(main, "\nvoid setUpIdentity() {");
  ASSERT_FALSE(identity.empty()) << "src/main.cpp has no setUpIdentity()";
  EXPECT_NE(std::string::npos, identity.find("storageHealth.theIdentityCouldNotBeSaved();"));
  EXPECT_NE(std::string::npos, identity.find("LOG_E(\"identity: created a new one, but it could not be saved\");"))
      << "an error and not a note: the board is somebody new after every restart";
  EXPECT_NE(std::string::npos, identity.find("LOG_I(\"identity: created a new one and saved it\");"))
      << "and the board that could save it still says what it said";
}

TEST(StorageHealth, StatusPrintsTheLineAboveEverythingButTheTableKeepers) {
  const std::string main = readFile(fs::path(PROJECT_DIR) / "src/main.cpp");
  ASSERT_FALSE(main.empty()) << "src/main.cpp could not be read";
  const std::string body = functionBody(main, "\nvoid printStatus(Stream& out) {");
  ASSERT_FALSE(body.empty()) << "src/main.cpp has no printStatus()";

  const std::string ours = "if (storageHealth.cannotStore()) out.printf(\"!!        %s\\r\\n\", storageHealth.line());";
  const size_t at = body.find(ours);
  ASSERT_NE(std::string::npos, at) << "`status` has no line for a board that cannot store";

  const size_t keeper = body.find("tableKeeper.theSectorHoldsNoTable()");
  ASSERT_NE(std::string::npos, keeper);
  EXPECT_LT(keeper, at) << "the sector that holds no table is the older of the two warnings and stays first";
  const size_t firmware = body.find("out.printf(\"firmware  ");
  ASSERT_NE(std::string::npos, firmware);
  EXPECT_LT(at, firmware) << "near the top: before the firmware line, which is the first of the ordinary ones";
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
