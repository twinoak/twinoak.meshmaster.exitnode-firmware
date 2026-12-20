// The cable: a CH390 Ethernet port as one `Link` (task p1.28-83).
//
// The ThinkNode M7 has a WCH CH390 on SPI with PoE, and this is that port behind the seam task
// p1.28-82 put between the network and everything above it (src/net/Link.h): the server's client,
// the observer, the trial, the fetch and the clock ask *the link that carries* and never this
// class. `src/net/LinkChoice.h` is the rule that decides which of the two carries.
//
// **The driver is not ours.** `liamcottle/ESP32-CH390` at the commit MeshCore pins for its own M7
// build (platformio.ini's `[libs].ethernet`), configured as MeshCore configures it at the pin
// (`src/helpers/ethernet/ch390/CH390EthernetInterface.cpp`, `begin`) - the five pins of
// `[ThinkNode_M7_ethernet]` and the library's own defaults for everything else. It is **LGPL-3.0-
// or-later** and is linked into this board's image and no other (README.md, *Licence*).
//
// What this firmware does **not** take from MeshCore is `CH390EthernetInterface` itself: that is a
// TCP server for the companion protocol, and nothing in this firmware listens on a port. Only the
// library is used, and only to bring the netif up.
//
// **The address is the chip's and nothing sets one.** The library has two ways of choosing one -
// a field of its configuration struct and a setter on its object, which test/test_hostname names
// and walks `src/` and `lib/` for, this file included - and neither is used here. Left alone, the
// driver reads `esp_read_mac(ESP_MAC_ETH)`, which on this chip is the eFuse address with its last byte
// plus one and the locally-administered bit set (`esp_derive_local_mac` of the pinned ESP-IDF's
// esp_hw_support; `CONFIG_ESP_MAC_ADDR_UNIVERSE_ETH` is not set in sdkconfig.defaults). It is therefore a
// different address from the station's, and the same one at every boot - which is what a
// reservation in a router is made by, and `status`' `cable` line prints it.
//
// **The name is the board's one name, on both links** (src/net/Hostname.h): `begin()` is handed
// the name `src/net/WifiLink.cpp` built from the station MAC and gives it to the Ethernet netif,
// so a router's lease list shows one board under one name whichever cable or radio it came in on.
//
// Board-only, and in **this board's image only**: the whole file is under
// `#ifdef MESHMASTER_ETH_CH390`, which `[env:thinknode_m7]` alone defines. `src/CMakeLists.txt`
// registers `src/` by a recursive glob, so a define is what keeps a file out of another board's
// image rather than a filter, and a Heltec compiles this to nothing at all.

#pragma once

#ifdef MESHMASTER_ETH_CH390

#include <cstddef>
#include <cstdint>

#include "net/Hostname.h"
#include "net/Link.h"

namespace mm {

class EthLink final : public Link {
 public:
  // Start the driver and hand the netif this board's name. `hostname` is copied.
  void begin(const char* hostname);

  // Poll the netif: a link, and an address. Cheap, and rate-limited inside.
  void loop();

  // ---- the five things a link is (src/net/Link.h) ---------------------------------------------

  // The cable can reach the network: a link **and** an address.
  bool up() const override { return linkUp_ && hasAddress_; }
  bool takeConnectedEdge() override;
  uint32_t connects() const override { return connects_; }
  uint32_t drops() const override { return drops_; }
  // One line for `status`, e.g. "connected, 100 Mbit/s full duplex, 192.168.1.31 (1 connects,
  // 0 drops), mac 36:85:18:1a:2b:3d, name meshmaster-2b3c".
  void describe(char* out, size_t cap) const override;

  // ---- what the choice reads (src/net/LinkChoice.h) -------------------------------------------

  // The driver started. False is a board whose CH390 did not answer, which is then a board with
  // no cable at all as far as the choice is concerned.
  bool present() const { return present_; }
  // The PHY has a link, whether or not there is an address yet.
  bool linkUp() const { return linkUp_; }
  bool hasAddress() const { return hasAddress_; }
  // The driver has had time to say whether there is a cable (LinkFacts::cableSettled).
  bool settled() const;

  // What the status message reports (task: the M7's LAN dropouts): times the PHY lost its link,
  // and times the address went with the link still up. `drops()` is either of the two.
  uint32_t linkLosses() const { return linkLosses_; }
  uint32_t addressLosses() const { return addressLosses_; }

  const char* macText() const { return macText_; }
  const char* hostname() const { return hostname_; }

 private:
  void sample();

  void* netif_ = nullptr;  // esp_netif_t* for "ETH_DEF", looked up after the driver started
  char macText_[kMacTextCap] = {0};
  char hostname_[kHostnameCap] = {0};
  uint32_t startedAt_ = 0;
  uint32_t lastPoll_ = 0;
  uint32_t address_ = 0;  // the netif's IPv4 address, network order, 0 for none
  uint32_t connects_ = 0;
  uint32_t drops_ = 0;
  uint32_t linkLosses_ = 0;
  uint32_t addressLosses_ = 0;
  bool present_ = false;
  bool linkUp_ = false;
  bool hasAddress_ = false;
  bool everHadALink_ = false;
  bool edge_ = false;
};

}  // namespace mm

#endif  // MESHMASTER_ETH_CH390
