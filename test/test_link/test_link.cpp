// The link seam (task p1.28-82): one thing between the network and everything that uses it.
//
// Three parts, because the rule has three and each is proved where it lives:
//
//   the carrying link   `mm::CarryingLink` driven with stand-in links - `StandIn` below is the
//                       whole of what a link is, in a dozen lines, which is the point of the
//                       seam. A link that fell and came back is one more connection and one
//                       drop; a **change from one link to another** is one more connection and
//                       a new edge, whatever kind either of them is.
//   the kept connection `mm::uplink::KeepAlive::linkRemade`, driven with test_keepalive's fake
//                       wire: the kept TLS connection goes with the link it was made over, and
//                       a count that did not move drops nothing.
//   the wiring          a walk over `src/`: nothing outside src/net/WifiLink.* and src/main.cpp
//                       holds a WifiLink, nothing asks WiFi whether the network is up, and
//                       `loop()` hands the observer, the clock and the agent loop what the
//                       carrying link says.
//   the choice           `mm::LinkChoice` (task p1.28-83): cable first and WiFi fallback, every
//                       row of it, driven with four facts and a clock a test moves. It is the
//                       header-only rule a board with two links asks, and it has no hardware in
//                       it at all - which is why the whole of *which link carries* can be read
//                       here rather than walked on a bench.
//
// What the telling *does* is said where it was already said: test/test_connection for the
// observer's slots when `setLinkUp` goes false and true again, and test/test_loop for
// `onLinkUp()`.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "agent/KeepAlive.h"
#include "net/Link.h"
#include "net/LinkChoice.h"

#ifndef PROJECT_DIR
#error "PROJECT_DIR must be defined; platformio.ini's [env:native] does it"
#endif

namespace {

namespace fs = std::filesystem;

// A link, in full. Everything above the network sees this and nothing more.
class StandIn final : public mm::Link {
 public:
  explicit StandIn(const char* name) : name_(name) {}
  void comeUp() {
    up_ = true;
    connects_++;
    edge_ = true;
  }
  void fall() {
    up_ = false;
    drops_++;
  }
  bool up() const override { return up_; }
  bool takeConnectedEdge() override {
    const bool e = edge_;
    edge_ = false;
    return e;
  }
  uint32_t connects() const override { return connects_; }
  uint32_t drops() const override { return drops_; }
  void describe(char* out, size_t cap) const override {
    std::snprintf(out, cap, "%s, %s", name_, up_ ? "up" : "down");
  }

 private:
  const char* name_;
  bool up_ = false;
  bool edge_ = false;
  uint32_t connects_ = 0;
  uint32_t drops_ = 0;
};

std::string describe(const mm::Link& link) {
  char line[160] = {0};
  link.describe(line, sizeof line);
  return line;
}

// ---- a board with two links, for the choice (task p1.28-83) -----------------------------------
//
// The rule's four facts, its answer, and the little that src/main.cpp does with that answer:
// start or stop WiFi, and hand over whichever interface is up. Nothing of a cable or a radio is
// here - `plugIn`, `pullOut` and `wifiJoins` are what a bench does, written down.
class TwoLinks {
 public:
  mm::LinkFacts facts;
  bool wifiRunning = false;  // what WifiLink::running() would say
  bool wifiUp = false;       // ... and WifiLink::up()
  int starts = 0;            // how many times WiFi was started
  int stops = 0;             // ... and stopped
  uint32_t now = 1000;       // millis(), which a test moves and nothing else does

  // One pass of src/main.cpp's chooseTheLink(), `byMs` after the last.
  mm::Carrier step(uint32_t byMs = 250) {
    now += byMs;
    const bool wanted = choice.decide(facts, now);
    if (wanted && !wifiRunning) {
      wifiRunning = true;
      starts++;
    } else if (!wanted && wifiRunning) {
      wifiRunning = false;
      wifiUp = false;  // WifiLink::stop() is not a drop; it is the link put down
      stops++;
    }
    return mm::LinkChoice::carrier(facts.cableLink && facts.cableAddress, wifiUp);
  }

  // Pass after pass for `ms`, as a board would, and the carrier at the end of it.
  mm::Carrier run(uint32_t ms) {
    mm::Carrier c = mm::LinkChoice::carrier(facts.cableLink && facts.cableAddress, wifiUp);
    for (uint32_t gone = 0; gone < ms; gone += 250) c = step(250);
    return c;
  }

  void settle() { facts.cableSettled = true; }
  void plugIn() {
    facts.cableLink = true;
    facts.cableSettled = true;
  }
  void addressArrives() { facts.cableAddress = true; }
  void addressLost() { facts.cableAddress = false; }
  void pullOut() {
    facts.cableLink = false;
    facts.cableAddress = false;
    facts.cableSettled = true;
  }
  // WiFi finishes a join. A board only ever gets here while WiFi is running.
  void wifiJoins() { wifiUp = wifiRunning; }

  std::string note() const {
    char line[160] = {0};
    choice.describe(facts, now, line, sizeof line);
    return line;
  }

  mm::LinkChoice choice;
};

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

}  // namespace

// ---- the carrying link --------------------------------------------------------------------------

TEST(TheLink, ABoardWithNoLinkIsDownAndSaysSo) {
  mm::CarryingLink carrying;
  EXPECT_FALSE(carrying.up());
  EXPECT_EQ(0u, carrying.connects());
  EXPECT_EQ(0u, carrying.drops());
  EXPECT_FALSE(carrying.takeConnectedEdge());
  EXPECT_EQ("no link", describe(carrying));
  EXPECT_EQ(nullptr, carrying.carrying());
  carrying.loop();  // and a pass with nothing under it is nothing
  EXPECT_FALSE(carrying.up());
}

TEST(TheLink, TheCountsAndTheEdgeAreTheLinkUnderneathsWhileItCarries) {
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  carrying.use(&wifi);
  EXPECT_FALSE(carrying.up()) << "the link is not up yet; nothing has happened";
  EXPECT_EQ(0u, carrying.connects());

  wifi.comeUp();
  carrying.loop();
  EXPECT_TRUE(carrying.up());
  EXPECT_EQ(1u, carrying.connects());
  EXPECT_EQ(0u, carrying.drops());
  EXPECT_TRUE(carrying.takeConnectedEdge()) << "a new connection is an edge, once";
  EXPECT_FALSE(carrying.takeConnectedEdge());
  EXPECT_EQ("wifi, up", describe(carrying)) << "the line of `status` is the carrying link's own words";

  // It fell and came back: one more connection, one drop, one more edge.
  wifi.fall();
  carrying.loop();
  EXPECT_FALSE(carrying.up());
  EXPECT_EQ(1u, carrying.drops());
  EXPECT_FALSE(carrying.takeConnectedEdge());
  wifi.comeUp();
  carrying.loop();
  EXPECT_TRUE(carrying.up());
  EXPECT_EQ(2u, carrying.connects()) << "which is one `wifiReconnects` on the heartbeat";
  EXPECT_EQ(1u, carrying.drops());
  EXPECT_TRUE(carrying.takeConnectedEdge());
}

// Deliverable 3, and the one thing a count kept inside one link could not do.
TEST(TheLink, AChangeFromOneLinkToAnotherIsOneMoreConnectionAndANewEdge) {
  StandIn cable("cable");
  StandIn wifi("wifi");
  mm::CarryingLink carrying;

  cable.comeUp();
  carrying.use(&cable);
  EXPECT_TRUE(carrying.up());
  EXPECT_EQ(1u, carrying.connects());
  EXPECT_TRUE(carrying.takeConnectedEdge());
  EXPECT_EQ("cable, up", describe(carrying));

  // The cable is unplugged and WiFi is joined in its place. The second link's own count starts
  // at one of its own; what everything above the network reads is this board's second
  // connection, and not a count that began again.
  cable.fall();
  carrying.loop();
  EXPECT_FALSE(carrying.up());
  EXPECT_EQ(1u, carrying.drops());

  wifi.comeUp();
  EXPECT_EQ(1u, wifi.connects()) << "the stand-in's own count, which is not what is read above";
  carrying.use(&wifi);
  EXPECT_TRUE(carrying.up());
  EXPECT_EQ(2u, carrying.connects()) << "one more link, of another kind";
  EXPECT_EQ(1u, carrying.drops()) << "letting a link go is not a drop; only a link that fell is";
  EXPECT_TRUE(carrying.takeConnectedEdge()) << "the clock asks the network again and the sessions are told";
  EXPECT_EQ("wifi, up", describe(carrying));
  EXPECT_EQ(&wifi, carrying.carrying());

  // And back to the cable, with WiFi still up: the same again, counted the same way.
  cable.comeUp();
  carrying.use(&cable);
  EXPECT_TRUE(carrying.up());
  EXPECT_EQ(3u, carrying.connects());
  EXPECT_EQ(1u, carrying.drops());
  EXPECT_TRUE(carrying.takeConnectedEdge());
  EXPECT_EQ("cable, up", describe(carrying));
}

TEST(TheLink, AChangeToALinkThatIsNotUpYetIsNoConnectionUntilItComesUp) {
  StandIn cable("cable");
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  cable.comeUp();
  carrying.use(&cable);
  ASSERT_EQ(1u, carrying.connects());
  ASSERT_TRUE(carrying.takeConnectedEdge());

  carrying.use(&wifi);  // WiFi is being joined; it has not got there
  EXPECT_FALSE(carrying.up());
  EXPECT_EQ(1u, carrying.connects()) << "nothing carries, so nothing connected";
  EXPECT_FALSE(carrying.takeConnectedEdge());
  EXPECT_EQ("wifi, down", describe(carrying));

  wifi.comeUp();
  carrying.loop();
  EXPECT_TRUE(carrying.up());
  EXPECT_EQ(2u, carrying.connects());
  EXPECT_TRUE(carrying.takeConnectedEdge());
}

TEST(TheLink, TheSameLinkHandedOverAgainIsNothing) {
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  wifi.comeUp();
  carrying.use(&wifi);
  ASSERT_EQ(1u, carrying.connects());
  ASSERT_TRUE(carrying.takeConnectedEdge());

  carrying.use(&wifi);
  carrying.use(&wifi);
  EXPECT_EQ(1u, carrying.connects()) << "one link is one connection, however often it is handed over";
  EXPECT_FALSE(carrying.takeConnectedEdge());
}

TEST(TheLink, WhatTheLinkDidBetweenTwoPassesIsNotLostWhenItIsLetGo) {
  StandIn cable("cable");
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  carrying.use(&cable);

  // The cable came up and fell again inside one pass of the main loop, and then it was let go.
  cable.comeUp();
  cable.fall();
  carrying.use(&wifi);
  EXPECT_EQ(1u, carrying.connects()) << "the connection the cable made is still this board's";
  EXPECT_EQ(1u, carrying.drops()) << "and so is the drop";
  EXPECT_FALSE(carrying.up());
}

TEST(TheLink, ABoardThatLosesEveryLinkIsDownAndKeepsItsCounts) {
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  wifi.comeUp();
  carrying.use(&wifi);
  ASSERT_EQ(1u, carrying.connects());

  carrying.use(nullptr);
  EXPECT_FALSE(carrying.up());
  EXPECT_EQ(1u, carrying.connects());
  EXPECT_EQ("no link", describe(carrying));
  carrying.loop();
  EXPECT_FALSE(carrying.up());
}

// ---- the kept connection ------------------------------------------------------------------------

namespace {

// test_keepalive's wire, cut to what this file asks of it: whether a connection is kept, and
// whether it was closed.
class FakeWire : public mm::uplink::Transport {
 public:
  bool alive = false;
  int closes = 0;
  int exchanges = 0;

  bool connected() override { return alive; }
  void close() override {
    if (alive) closes++;
    alive = false;
  }
  mm::uplink::Attempt exchange(mm::uplink::Root) override {
    exchanges++;
    alive = true;
    mm::uplink::Attempt a;
    a.code = 200;
    return a;
  }
};

constexpr uint32_t kEpoch = 1796000000;  // December 2026, the month of this task

}  // namespace

using mm::uplink::KeepAlive;
using mm::uplink::Root;
using mm::uplink::Why;

TEST(TheKeptConnection, AChangeFromOneLinkToAnotherRemakesIt) {
  FakeWire wire;
  KeepAlive line;

  // One connection, kept, made over the link that carried then.
  StandIn cable("cable");
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  cable.comeUp();
  carrying.use(&cable);
  EXPECT_FALSE(line.linkRemade(wire, carrying.connects())) << "the first call only reads the count";
  ASSERT_EQ(200, line.call(wire, Root::IsrgRootX1, kEpoch).code);
  ASSERT_TRUE(line.kept());
  EXPECT_FALSE(line.linkRemade(wire, carrying.connects())) << "the same link: the connection stands";
  EXPECT_TRUE(line.kept());
  EXPECT_EQ(0, wire.closes);

  // The cable goes and WiFi carries. The TLS connection went with the cable.
  cable.fall();
  carrying.loop();
  wifi.comeUp();
  carrying.use(&wifi);
  ASSERT_EQ(2u, carrying.connects());
  EXPECT_TRUE(line.linkRemade(wire, carrying.connects())) << "there was a kept connection, and it is gone";
  EXPECT_FALSE(line.kept());
  EXPECT_EQ(Why::Dropped, line.why());
  EXPECT_EQ(1, wire.closes);

  // The next call handshakes, over the link that carries now.
  ASSERT_EQ(200, line.call(wire, Root::IsrgRootX1, kEpoch + 30).code);
  EXPECT_TRUE(line.kept());
  EXPECT_EQ(2u, line.counters().handshakes);
  EXPECT_EQ(0u, line.counters().reused);
}

TEST(TheKeptConnection, ALinkThatFellAndCameBackRemakesItToo) {
  FakeWire wire;
  KeepAlive line;
  StandIn wifi("wifi");
  mm::CarryingLink carrying;
  wifi.comeUp();
  carrying.use(&wifi);
  ASSERT_FALSE(line.linkRemade(wire, carrying.connects()));
  ASSERT_EQ(200, line.call(wire, Root::IsrgRootX1, kEpoch).code);
  ASSERT_TRUE(line.kept());

  wifi.fall();
  carrying.loop();
  wifi.comeUp();
  carrying.loop();
  ASSERT_EQ(2u, carrying.connects());
  EXPECT_TRUE(line.linkRemade(wire, carrying.connects()));
  EXPECT_FALSE(line.kept());
}

TEST(TheKeptConnection, ARemadeLinkWithNothingKeptIsNotSomethingToSayOutLoud) {
  FakeWire wire;
  KeepAlive line;
  EXPECT_FALSE(line.linkRemade(wire, 0u));
  // The count moved before any call was made: there is nothing kept to drop, and nothing to log.
  EXPECT_FALSE(line.linkRemade(wire, 1u));
  EXPECT_FALSE(line.kept());
  EXPECT_EQ(Why::NotYet, line.why()) << "a drop with nothing kept is not a reason the console prints";
  EXPECT_EQ(0, wire.exchanges);
}

// ---- the wiring ---------------------------------------------------------------------------------

// The acceptance criterion of the task: the link is one seam, and WiFi is behind it. A mention of
// the class in a sentence is fine - holding one, or including its header, is what this refuses.
TEST(TheWiring, OnlyWifiLinkAndMainHoldAWifiLink) {
  const fs::path src = fs::path(PROJECT_DIR) / "src";
  ASSERT_TRUE(fs::is_directory(src)) << src.generic_string();
  std::vector<std::string> hits;
  int scanned = 0;
  for (const auto& item : fs::recursive_directory_iterator(src)) {
    if (!item.is_regular_file()) continue;
    scanned++;
    const std::string name = fs::relative(item.path(), fs::path(PROJECT_DIR)).generic_string();
    if (name == "src/net/WifiLink.h" || name == "src/net/WifiLink.cpp" || name == "src/main.cpp") continue;
    const std::string text = readFile(item.path());
    const bool includes = text.find("include \"net/WifiLink.h\"") != std::string::npos ||
                          text.find("include \"WifiLink.h\"") != std::string::npos;
    const bool holds = text.find("WifiLink*") != std::string::npos || text.find("WifiLink&") != std::string::npos ||
                       text.find("mm::WifiLink") != std::string::npos;
    if (includes || holds) hits.push_back(name);
  }
  std::sort(hits.begin(), hits.end());
  EXPECT_GT(scanned, 20) << "is PROJECT_DIR " << PROJECT_DIR << " right?";
  EXPECT_EQ(std::vector<std::string>{}, hits)
      << "a file of src/ holds a WifiLink or includes its header. Everything above the network "
         "holds the link seam (src/net/Link.h); the WiFi link is one link behind it, and "
         "src/main.cpp is where the two are wired together.";
}

// And the other half of the same thing: nothing asks WiFi whether the network is up.
TEST(TheWiring, NothingUnderSrcAsksWifiWhetherTheNetworkIsUp) {
  const fs::path src = fs::path(PROJECT_DIR) / "src";
  std::vector<std::string> hits;
  for (const auto& item : fs::recursive_directory_iterator(src)) {
    if (!item.is_regular_file()) continue;
    const std::string text = readFile(item.path());
    if (text.find("wifi.connected()") != std::string::npos || text.find("wifi_->connected()") != std::string::npos ||
        text.find("WifiLink::connected") != std::string::npos) {
      hits.push_back(fs::relative(item.path(), fs::path(PROJECT_DIR)).generic_string());
    }
  }
  std::sort(hits.begin(), hits.end());
  EXPECT_EQ(std::vector<std::string>{}, hits) << "the question is the link's: Link::up()";
}

// `loop()` gives the observer, the clock and the agent loop what the carrying link says, and the
// WiFi link nothing but its own pass. This is the wiring test_connection and test_loop stand on:
// they say what `setLinkUp` and `onLinkUp` *do*, and this says they are called with the link.
TEST(TheWiring, TheMainLoopTellsTheObserverTheClockAndTheAgentLoopWhatTheCarryingLinkSays) {
  const std::string main = readFile(fs::path(PROJECT_DIR) / "src/main.cpp");
  ASSERT_FALSE(main.empty()) << "src/main.cpp could not be read";
  const std::string loop = functionBody(main, "\nvoid loop() {");
  ASSERT_FALSE(loop.empty()) << "src/main.cpp has no loop()";

  const size_t pumped = loop.find("wifi.loop();");
  const size_t read = loop.find("the_link.loop();");
  ASSERT_NE(std::string::npos, pumped) << "the WiFi link is no longer pumped";
  ASSERT_NE(std::string::npos, read) << "the carrying link is never read, so its counts never move";
  EXPECT_LT(pumped, read) << "the carrying link must be read after the links under it have run";

  const size_t edge = loop.find("if (the_link.takeConnectedEdge()) {");
  ASSERT_NE(std::string::npos, edge) << "the clock and the agent loop act on the carrying link's edge";
  EXPECT_NE(std::string::npos, loop.find("agentClock.startSntp();", edge));
  EXPECT_NE(std::string::npos, loop.find("agent.onLinkUp();", edge));
  EXPECT_NE(std::string::npos, loop.find("observer.setLinkUp(the_link.up());"))
      << "the observer's slots are told what the link that carries says";
}

// The other users, each in one line of its own.
TEST(TheWiring, TheTrialTheFetchTheDisplayAndTheServersClientAskTheCarryingLink) {
  const std::string main = readFile(fs::path(PROJECT_DIR) / "src/main.cpp");
  ASSERT_FALSE(main.empty());
  EXPECT_NE(std::string::npos,
            main.find("bool linkAndClock() const override { return the_link.up() && agentClock.fromNetwork(); }"))
      << "the trial's second condition";
  EXPECT_NE(std::string::npos, main.find("server.configured() && the_link.up()")) << "the fetch is ready when the link is";
  EXPECT_NE(std::string::npos, main.find("state.wifiConnected = the_link.up();")) << "the display's second line";
  EXPECT_NE(std::string::npos, main.find("server.begin(settings, agentClock, the_link, meshmaster_agent_version());"))
      << "the server's client is given the link that carries, and never a WifiLink";
  // The main loop and the job pump, as before: both of them read the link.
  EXPECT_EQ(2u, occurrences(main, "observer.setLinkUp(the_link.up());"));
  EXPECT_EQ(2u, occurrences(main, "observer.setLinkUp("));
  // And `status`' line is the link's words, under the `wifi` label it has always had.
  EXPECT_NE(std::string::npos, main.find("the_link.describe(line, sizeof line);"));
}

// ---- the choice: cable first, WiFi fallback (task p1.28-83) ----------------------------------
//
// One row a test. The rule is src/net/LinkChoice.h; `TwoLinks` above is the board around it.

TEST(TheChoice, ACableUpAtBootCarriesAndWifiIsNeverStarted) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  b.plugIn();
  b.addressArrives();
  EXPECT_EQ(mm::Carrier::Cable, b.run(60000));
  EXPECT_EQ(0, b.starts) << "wifi must never be started while the cable carries: " << b.note();
  EXPECT_FALSE(b.wifiRunning);
  EXPECT_EQ("the cable carries, wifi stopped", b.note());
}

TEST(TheChoice, NoCableAtBootWithAnSsidFallsBackToWifiOnceTheCableHasAnswered) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  // The driver has not answered yet: for those first seconds nothing is started on the cable's
  // account, because *no link* and *not asked yet* look the same (src/net/EthLink.h).
  EXPECT_EQ(mm::Carrier::Nothing, b.run(3000));
  EXPECT_EQ(0, b.starts);
  EXPECT_EQ("the cable has not answered yet", b.note());

  b.settle();
  b.step();
  EXPECT_EQ(1, b.starts) << "with no cable there is nothing to wait for";
  EXPECT_TRUE(b.wifiRunning);
  EXPECT_EQ("no cable, so wifi carries", b.note());
  b.wifiJoins();
  EXPECT_EQ(mm::Carrier::Wifi, b.step());
}

TEST(TheChoice, NoCableAtBootAndNoSsidIsABoardWithNothingAndNoFallbackToStart) {
  TwoLinks b;  // wifiConfigured stays false: nothing was ever typed
  b.settle();
  EXPECT_EQ(mm::Carrier::Nothing, b.run(120000));
  EXPECT_EQ(0, b.starts);
  EXPECT_FALSE(b.wifiRunning);
  EXPECT_EQ("no cable, and wifi.ssid is unset", b.note());
}

TEST(TheChoice, ACableThatCarriesWithNoSsidIsStillTheCableAndNothingIsStarted) {
  TwoLinks b;
  b.plugIn();
  b.addressArrives();
  EXPECT_EQ(mm::Carrier::Cable, b.run(60000));
  EXPECT_EQ(0, b.starts);
  EXPECT_EQ("the cable carries; wifi.ssid is unset, so there is no fallback", b.note());
}

TEST(TheChoice, TheCablePulledStartsWifiAtOnce) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  b.plugIn();
  b.addressArrives();
  ASSERT_EQ(mm::Carrier::Cable, b.run(30000));

  b.pullOut();
  EXPECT_EQ(mm::Carrier::Nothing, b.step()) << "nothing carries while the fallback joins";
  EXPECT_EQ(1, b.starts) << "a cable that is out is not a cable to wait for";
  b.wifiJoins();
  EXPECT_EQ(mm::Carrier::Wifi, b.step());
  EXPECT_EQ("no cable, so wifi carries", b.note());
}

TEST(TheChoice, TheCableBackStopsWifiAfterTheHoldAndNotBefore) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  b.settle();
  b.run(1000);
  b.wifiJoins();
  ASSERT_EQ(mm::Carrier::Wifi, b.step());
  ASSERT_EQ(1, b.starts);

  b.plugIn();
  b.addressArrives();
  // The hold starts on the first pass that sees the cable carrying; from there it is exact.
  ASSERT_EQ(mm::Carrier::Wifi, b.step());
  // The hold: WiFi is still up, so WiFi is still what carries - the ESP-IDF would route over it
  // whatever this firmware believed (src/net/LinkChoice.h).
  EXPECT_EQ(mm::Carrier::Wifi, b.run(mm::kCableHoldMs - 1000));
  EXPECT_EQ(0, b.stops) << "a cable that has only just come back must not cost a working link";
  EXPECT_TRUE(b.wifiRunning);
  EXPECT_EQ("the cable carries, wifi stops in 1 s", b.note());

  EXPECT_EQ(mm::Carrier::Cable, b.run(1000));
  EXPECT_EQ(1, b.stops) << "and once the cable has held it, wifi is not left up";
  EXPECT_FALSE(b.wifiRunning);
  EXPECT_EQ("the cable carries, wifi stopped", b.note());
}

TEST(TheChoice, ALinkWithNoAddressIsWaitedForAndThenWifiStarts) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  b.plugIn();  // a link, and DHCP has not answered
  // The wait starts on the first pass that sees the link; from there it is exact.
  ASSERT_EQ(mm::Carrier::Nothing, b.step());

  EXPECT_EQ(mm::Carrier::Nothing, b.run(mm::kCableAddressWaitMs - 1000));
  EXPECT_EQ(0, b.starts) << "DHCP may still answer: " << b.note();
  EXPECT_EQ("the cable has a link and no address, 1 s before wifi starts", b.note());

  b.run(1000);
  EXPECT_EQ(1, b.starts) << "and past the wait the cable is given up on";
  EXPECT_EQ("the cable has a link and no address, and wifi was started", b.note());
  b.wifiJoins();
  EXPECT_EQ(mm::Carrier::Wifi, b.step());

  // And if DHCP answers late after all, the cable takes it back - after the hold.
  b.addressArrives();
  EXPECT_EQ(mm::Carrier::Wifi, b.run(mm::kCableHoldMs - 1000));
  EXPECT_EQ(mm::Carrier::Cable, b.run(2000));
  EXPECT_EQ(1, b.stops);
}

TEST(TheChoice, AnAddressLostWithTheLinkStillUpIsWaitedForTheSameWay) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  b.plugIn();
  b.addressArrives();
  ASSERT_EQ(mm::Carrier::Cable, b.run(30000));

  b.addressLost();  // the lease went and the switch is still there
  EXPECT_EQ(mm::Carrier::Nothing, b.run(mm::kCableAddressWaitMs - 1000));
  EXPECT_EQ(0, b.starts) << "a renewal is worth the same wait a first lease is";
  b.run(2000);
  EXPECT_EQ(1, b.starts);
  b.wifiJoins();
  EXPECT_EQ(mm::Carrier::Wifi, b.step());
}

TEST(TheChoice, ACableThatFlapsCostsTheBoardNeitherLink) {
  TwoLinks b;
  b.facts.wifiConfigured = true;
  b.settle();
  b.run(1000);
  b.wifiJoins();
  ASSERT_EQ(mm::Carrier::Wifi, b.step());

  // Three seconds of cable, out again, three more: the hold is never reached, so WiFi is never
  // stopped and the board never has a moment with no link at all.
  for (int i = 0; i < 4; i++) {
    b.plugIn();
    b.addressArrives();
    EXPECT_EQ(mm::Carrier::Wifi, b.run(3000)) << "pass " << i;
    b.pullOut();
    EXPECT_EQ(mm::Carrier::Wifi, b.run(3000)) << "pass " << i;
  }
  EXPECT_EQ(0, b.stops);
  EXPECT_EQ(1, b.starts);
}

TEST(TheChoice, WifiIsNeverStartedWhileTheCableCarriesWhateverTheCableDidBefore) {
  // Every order a cable can come up in, run for two minutes: as long as it is carrying at the
  // end, WiFi is down. This is the criterion as a loop rather than as one row.
  for (int order = 0; order < 3; order++) {
    TwoLinks b;
    b.facts.wifiConfigured = true;
    if (order == 1) b.settle();
    if (order == 2) {
      b.plugIn();  // a link first, then the address, inside the wait
      b.run(5000);
    }
    b.plugIn();
    b.addressArrives();
    EXPECT_EQ(mm::Carrier::Cable, b.run(120000)) << "order " << order;
    EXPECT_FALSE(b.wifiRunning) << "order " << order << ": " << b.note();
    EXPECT_EQ(0, b.starts) << "order " << order;
  }
}

TEST(TheChoice, WifiCarriesWhileBothAreUpBecauseTheStationHasTheHigherRoutePriority) {
  // Not a preference: the ESP-IDF gives WIFI_STA_DEF route_prio 100 and ETH_DEF 50, so while both
  // netifs are up the station is what packets leave by. The carrier says so rather than guessing.
  EXPECT_EQ(mm::Carrier::Wifi, mm::LinkChoice::carrier(true, true));
  EXPECT_EQ(mm::Carrier::Cable, mm::LinkChoice::carrier(true, false));
  EXPECT_EQ(mm::Carrier::Wifi, mm::LinkChoice::carrier(false, true));
  EXPECT_EQ(mm::Carrier::Nothing, mm::LinkChoice::carrier(false, false));
  EXPECT_STREQ("the cable", mm::LinkChoice::carrierWord(mm::Carrier::Cable));
  EXPECT_STREQ("wifi", mm::LinkChoice::carrierWord(mm::Carrier::Wifi));
  EXPECT_STREQ("nothing", mm::LinkChoice::carrierWord(mm::Carrier::Nothing));
}

TEST(TheChoice, TheTwoWaitsAreTheNamedConstantsAndNothingSetsThem) {
  EXPECT_EQ(30000u, mm::kCableAddressWaitMs) << "a managed switch's spanning tree can hold a port 30 s";
  EXPECT_EQ(10000u, mm::kCableHoldMs) << "past an auto-negotiation, and short enough to watch";
  // No key chooses, and there is nothing to set: the settings table has no eth key at all.
  const std::string keys = readFile(fs::path(PROJECT_DIR) / "src/settings/Keys.cpp");
  ASSERT_FALSE(keys.empty());
  EXPECT_EQ(std::string::npos, keys.find("\"eth.")) << "the cable is not configured; it is plugged in";
}

TEST(TheChoice, TheRuleItselfHasNoHardwareInIt) {
  // The whole point of the header: a Heltec includes it from nowhere and a host test drives every
  // row. If this ever fails, the rule has grown a dependency and both of those stop being true.
  const std::string rule = readFile(fs::path(PROJECT_DIR) / "src/net/LinkChoice.h");
  ASSERT_FALSE(rule.empty()) << "src/net/LinkChoice.h could not be read";
  for (const char* forbidden : {"include <Arduino.h>", "include <WiFi.h>", "include <ESP32_CH390.h>",
                                "include <esp_netif.h>", "include \"net/EthLink.h\"",
                                "include \"net/WifiLink.h\"", "include \"Link.h\""}) {
    EXPECT_EQ(std::string::npos, rule.find(forbidden)) << forbidden;
  }
  // The three it does include are the C++ library's, and there are no others.
  EXPECT_EQ(3u, occurrences(rule, "#include ")) << "the rule needs <cstddef>, <cstdint> and <cstdio> and nothing else";
  EXPECT_NE(std::string::npos, rule.find("#include <cstddef>"));
  EXPECT_NE(std::string::npos, rule.find("#include <cstdint>"));
  EXPECT_NE(std::string::npos, rule.find("#include <cstdio>"));
  // And it is header-only, so there is no .cpp of it in any board's build.
  EXPECT_FALSE(fs::exists(fs::path(PROJECT_DIR) / "src/net/LinkChoice.cpp"));
}

// ---- and the board's half of it, as a walk over src/main.cpp ---------------------------------

TEST(TheWiring, TheCableAndTheChoiceAreInTheM7sImageAndNoOthers) {
  const std::string ini = readFile(fs::path(PROJECT_DIR) / "platformio.ini");
  ASSERT_FALSE(ini.empty());
  // The define that puts the files in an image, and the library that is linked into it: both in
  // [env:thinknode_m7] and nowhere else.
  EXPECT_EQ(1u, occurrences(ini, "-D MESHMASTER_ETH_CH390")) << "one environment defines it";
  EXPECT_EQ(1u, occurrences(ini, "${libs.ethernet}\n")) << "one environment takes the library";
  // The section headers themselves: both names are mentioned in comments higher up the file, so
  // the newline either side is what makes these the sections and not a sentence about them.
  const size_t m7 = ini.find("\n[env:thinknode_m7]\n");
  const size_t native = ini.find("\n[env:native]\n");
  ASSERT_NE(std::string::npos, m7);
  ASSERT_NE(std::string::npos, native);
  const size_t define = ini.find("-D MESHMASTER_ETH_CH390");
  const size_t linked = ini.find("${libs.ethernet}\n", m7);
  EXPECT_GT(define, m7) << "the define is in the M7's environment";
  EXPECT_LT(define, native);
  EXPECT_GT(linked, m7);
  EXPECT_LT(linked, native);

  // The two files guard themselves as well, so a glob that picked them up compiles nothing.
  const std::string eth = readFile(fs::path(PROJECT_DIR) / "src/net/EthLink.cpp");
  ASSERT_FALSE(eth.empty());
  EXPECT_NE(std::string::npos, eth.find("#ifdef MESHMASTER_ETH_CH390"));
  const std::string header = readFile(fs::path(PROJECT_DIR) / "src/net/EthLink.h");
  EXPECT_NE(std::string::npos, header.find("#ifdef MESHMASTER_ETH_CH390"));
}

TEST(TheWiring, TheMainLoopAsksTheChoiceAfterBothLinksHaveHadTheirPass) {
  const std::string main = readFile(fs::path(PROJECT_DIR) / "src/main.cpp");
  ASSERT_FALSE(main.empty());
  const std::string loop = functionBody(main, "\nvoid loop() {");
  ASSERT_FALSE(loop.empty());
  const size_t cable = loop.find("eth.loop();");
  const size_t radio = loop.find("wifi.loop();");
  const size_t chosen = loop.find("chooseTheLink();");
  const size_t carried = loop.find("the_link.loop();");
  ASSERT_NE(std::string::npos, cable) << "the cable is never pumped";
  ASSERT_NE(std::string::npos, chosen) << "nothing chooses between the two links";
  EXPECT_LT(cable, chosen) << "the choice reads facts the cable's own pass set";
  EXPECT_LT(radio, chosen);
  EXPECT_LT(chosen, carried) << "the carrying link is read after the choice has handed it over";

  // The choice starts and stops WiFi, and hands over whichever interface is up.
  const std::string choose = functionBody(main, "\nvoid chooseTheLink() {");
  ASSERT_FALSE(choose.empty()) << "src/main.cpp has no chooseTheLink()";
  EXPECT_NE(std::string::npos, choose.find("the_choice.decide(the_facts, millis())"));
  EXPECT_NE(std::string::npos, choose.find("wifi.start();"));
  EXPECT_NE(std::string::npos, choose.find("wifi.stop();"));
  EXPECT_NE(std::string::npos, choose.find("mm::LinkChoice::carrier(eth.up(), wifi.up())"));
  EXPECT_NE(std::string::npos, choose.find("the_link.use(link);")) << "a change of carrier is a new link above";
  EXPECT_NE(std::string::npos, choose.find("LOG_I(\"link: %s\", line)")) << "and one log line";
}

TEST(TheWiring, StatusSaysTheCableTheWifiAndWhichCarriesAndABoardWithOnePortIsUnchanged) {
  const std::string main = readFile(fs::path(PROJECT_DIR) / "src/main.cpp");
  ASSERT_FALSE(main.empty());
  const std::string body = functionBody(main, "\nvoid printStatus(Stream& out) {");
  ASSERT_FALSE(body.empty());
  EXPECT_NE(std::string::npos, body.find("out.printf(\"cable     %s\\r\\n\", line);"));
  EXPECT_NE(std::string::npos, body.find("out.printf(\"link      %s\\r\\n\", line);"));
  // The `wifi` line twice: the WiFi link's own on a board with a cable, and the carrying link's -
  // which is the same words - on a board with one port, so that line does not move on a Heltec.
  EXPECT_EQ(2u, occurrences(body, "out.printf(\"wifi      %s\\r\\n\", line);"));
  EXPECT_NE(std::string::npos, body.find("the_link.describe(line, sizeof line);"));
  EXPECT_NE(std::string::npos, body.find("wifi.describe(line, sizeof line);"));
  EXPECT_NE(std::string::npos, body.find("eth.describe(line, sizeof line);"));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
