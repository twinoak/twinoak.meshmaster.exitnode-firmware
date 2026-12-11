// The network, as everything above it sees it (task p1.28-82).
//
// Before this task every user of the network asked WiFi by name: the server's client held a
// `WifiLink`, the observer was told whether WiFi was connected, a new firmware was kept when
// *the WiFi joined*, a fetch was ready when WiFi was, the clock said *no wifi*. The M7 has an
// Ethernet port, and a cable could not be put beside that - it would have had to be put in each
// of those places. So this is the one seam between the network and what uses it, and `WifiLink`
// is one link behind it. Task p1.28-83 puts the cable behind the same seam.
//
// A link is five things and nothing else - up or not, the edge of a new connection, how many
// connections there have been, how many fell, and one line for `status` - which is small enough
// that a test's stand-in is a few lines (`test/test_link`).
//
// Host-portable: no Arduino, no WiFi, nothing of the board. The native build compiles Link.cpp
// (platformio.ini, [env:native] build_src_filter), as it does agent/KeepAlive.cpp.

#pragma once

#include <cstddef>
#include <cstdint>

namespace mm {

class Link {
 public:
  virtual ~Link() {}

  // Whether the network can be reached right now.
  virtual bool up() const = 0;

  // True once for every new connection - the edge the clock and the server's client act on.
  virtual bool takeConnectedEdge() = 0;

  // How many connections there have been, and how many of them fell.
  //
  // The heartbeat's `wifiReconnects` is `connects() - 1` (lib/agent-core/src/AgentLoop.cpp:
  // *the first link is not a reconnection*). That is the contract's name on the wire and it is
  // not changing, but **since task p1.28-82 it counts links of any kind**: a cable that came up
  // is a connection like a WiFi network that was joined, and so is a change from one to the
  // other (`docs/console.md`, *The `wifi` line of `status`*).
  virtual uint32_t connects() const = 0;
  virtual uint32_t drops() const = 0;

  // One line for `status`, in this link's own words.
  virtual void describe(char* out, size_t cap) const = 0;
};

// The link that carries, to everything above it: `src/main.cpp` holds one of these and every
// user of the network holds it as a `Link`.
//
// The counts and the edge are **this** object's and not one link's, which is the whole of why it
// exists: a board that changed from one link to another has had one more connection, not a count
// that starts again at a second link's zero. So a change of link, when the new one is up, is a
// new connection to everything above - the kept TLS connection is dropped, the clock asks the
// network again, the observer's sessions are told - exactly as a link that fell and came back is.
//
// A **drop** is only ever a link reporting one of its own. Letting a link go is not a drop: on a
// board with two links the one that is given up is usually the one that was already down, and
// where it is not (the cable comes back while WiFi carries, task p1.28-83) the WiFi link did not
// fall, it was stopped. `drops()` therefore stays what `WifiLink::drops()` means today - the
// connections that fell under this board.
//
// Task p1.28-82 gives it one link, in `setup()`. Choosing between two is task p1.28-83's.
class CarryingLink final : public Link {
 public:
  // The link that carries from now on. A different one that is up is a new connection; nullptr
  // is a board with no link at all, which is what it is before `setup()` has run.
  void use(Link* link);
  const Link* carrying() const { return link_; }

  // Every pass of the main loop, after the links themselves have been pumped: read the carrying
  // link and move the counts.
  void loop() { sample(); }

  bool up() const override { return up_; }
  bool takeConnectedEdge() override;
  uint32_t connects() const override { return connects_; }
  uint32_t drops() const override { return drops_; }
  void describe(char* out, size_t cap) const override;

 private:
  // One reading of the carrying link: what it has connected and dropped since the last reading
  // is this board's too, and its edge is this board's edge.
  void sample();

  Link* link_ = nullptr;
  uint32_t connects_ = 0;
  uint32_t drops_ = 0;
  uint32_t seenConnects_ = 0;  // the carrying link's own counts when it was last read
  uint32_t seenDrops_ = 0;
  bool up_ = false;
  bool edge_ = false;
};

}  // namespace mm
