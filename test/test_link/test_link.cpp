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

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
