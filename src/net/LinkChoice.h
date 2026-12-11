// Cable first, WiFi fallback: which link carries, as a table and not a guess (task p1.28-83).
//
// Thomas, 9 December 2026: *cable first, WiFi fallback.* The ThinkNode M7 has a CH390 Ethernet
// port with PoE and the person who asked for the board plans to use it, so on a board with both
// the cable carries whenever it can and WiFi carries only when it cannot.
//
// **One interface at a time.** WiFi is started only while the cable cannot carry, and stopped when
// it can again - so there is one route, one set of name servers, and which link carries is never
// inferred. It is not merely tidy: the ESP-IDF gives the station's netif `route_prio` 100 and the
// Ethernet netif 50 (esp_netif_defaults.h at framework-espidf 3.40407), so a board with both up
// would send everything over WiFi while reporting a cable. Falling back therefore costs a WiFi
// join, which is the price of there being one answer.
//
// **No key chooses.** There is nothing to set: no `eth.*` key, no preference, no fixed address.
// The address on the cable is the one DHCP gives it.
//
// This header is the whole of the rule and has no hardware in it - no Arduino, no WiFi, no
// CH390 - which is what lets test/test_link drive every row of it on the host. It is header-only
// on purpose: a Heltec includes it from nowhere, so not a line of the choice is in that image
// (deliverable 7), and the native test compiles it into its own translation unit.
//
// The board's two links are src/net/WifiLink.h and src/net/EthLink.h; `src/main.cpp`'s
// `chooseTheLink()` is the one caller, and `src/net/Link.h`'s `CarryingLink` is what a change of
// carrier is announced to.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace mm {

// Which link carries, to everything above the network.
enum class Carrier : uint8_t { Nothing, Cable, Wifi };

// **A cable with a link and no address is waited for this long before WiFi is started.** A link
// means the port is plugged into something that answered auto-negotiation; an address means DHCP
// answered. Between the two there can be a legitimate half minute: classic spanning tree holds a
// newly linked port in *listening* and then *learning* for 15 seconds each before it forwards a
// frame, so a board behind a managed switch gets no DHCP reply for up to 30 seconds through no
// fault of its own. A board that fell back sooner than that would fall back on every boot behind
// such a switch - and falling back is not free, because it costs a WiFi join and then costs
// another one when the cable finally answers.
constexpr uint32_t kCableAddressWaitMs = 30000;

// **A cable that carries again holds its address this long before WiFi is stopped.** The cable
// carrying is not by itself a reason to tear down the link that is working: a switch that was
// restarted, a port that renegotiated, a cable pushed back in and out again would otherwise cost
// the board its WiFi and then leave it with neither. Ten seconds is well past an
// auto-negotiation (under two) and a DHCP exchange on a quiet network, and short enough that a
// person who has just plugged the cable in sees `status` change while they are still at the board.
constexpr uint32_t kCableHoldMs = 10000;

// What the board knows about its two links, every pass. Nothing here is a judgement: four
// readings, taken from the two links after they have been pumped (src/main.cpp).
struct LinkFacts {
  // The cable's driver has had time to answer at all. The esp_eth driver asks the PHY for a link
  // every `check_link_period_ms` - 2 000 ms at the pinned ESP-IDF - so for the first seconds of a
  // boot *no link* and *not asked yet* look the same, and a board on a cable would join WiFi and
  // drop it again at every boot. src/net/EthLink.h answers this.
  bool cableSettled = false;
  bool cableLink = false;     // the port is plugged in and the PHY has a link
  bool cableAddress = false;  // ... and the netif has an address
  bool wifiConfigured = false;  // `wifi.ssid` is set; without it there is no fallback at all
};

// The rule, with the two timers it needs. One object, in `src/main.cpp`.
class LinkChoice {
 public:
  // What to do about WiFi: true while it should be running, false while it should not. Called
  // every pass with the facts and the board's millis().
  bool decide(const LinkFacts& facts, uint32_t nowMs) {
    const bool carries = facts.cableLink && facts.cableAddress;

    // The two timers, each started by the state it times and cleared by anything else.
    if (carries) {
      if (!carryingSet_) {
        carryingSince_ = nowMs;
        carryingSet_ = true;
      }
    } else {
      carryingSet_ = false;
    }
    if (facts.cableLink && !facts.cableAddress) {
      if (!waitingSet_) {
        waitingSince_ = nowMs;
        waitingSet_ = true;
      }
    } else {
      waitingSet_ = false;
    }

    if (!facts.wifiConfigured) {
      // There is no fallback to start or stop. A board on a cable needs its token and nothing
      // else (README.md, *Provisioning it*).
      wifiWanted_ = false;
    } else if (carries) {
      // The cable carries. WiFi goes - once the cable has held its address for the hold above.
      if (wifiWanted_ && since(carryingSince_, nowMs) >= kCableHoldMs) wifiWanted_ = false;
    } else if (!facts.cableSettled) {
      // Nothing is known about the cable yet, so nothing is started or stopped on its account.
    } else if (facts.cableLink) {
      // A link and no address: DHCP may still answer. Wait, then fall back.
      if (since(waitingSince_, nowMs) >= kCableAddressWaitMs) wifiWanted_ = true;
    } else {
      // No cable at all - unplugged, or a port that never came up. There is nothing to wait for.
      wifiWanted_ = true;
    }
    return wifiWanted_;
  }

  // Which link carries, from what the two links say **after** `decide()` has been acted on. WiFi
  // wins while it is up, because while both netifs are up the station's higher `route_prio` is
  // what the ESP-IDF actually sends over - which is the whole reason one of the two is stopped.
  static Carrier carrier(bool cableUp, bool wifiUp) {
    if (wifiUp) return Carrier::Wifi;
    if (cableUp) return Carrier::Cable;
    return Carrier::Nothing;
  }

  static const char* carrierWord(Carrier c) {
    switch (c) {
      case Carrier::Cable: return "the cable";
      case Carrier::Wifi: return "wifi";
      default: return "nothing";
    }
  }

  // What the rule is doing, for the `link` line of `status` and for the log line a change of
  // carrier prints. The facts are the ones last decided on; `nowMs` is read again so that a
  // count-down is the count-down a person is reading.
  void describe(const LinkFacts& facts, uint32_t nowMs, char* out, size_t cap) const {
    if (out == nullptr || cap == 0) return;
    out[0] = '\0';
    const bool carries = facts.cableLink && facts.cableAddress;
    if (!facts.wifiConfigured) {
      if (carries) {
        std::snprintf(out, cap, "the cable carries; wifi.ssid is unset, so there is no fallback");
      } else if (facts.cableLink) {
        std::snprintf(out, cap, "the cable has a link and no address; wifi.ssid is unset, so there is no fallback");
      } else if (!facts.cableSettled) {
        std::snprintf(out, cap, "the cable has not answered yet; wifi.ssid is unset, so there is no fallback");
      } else {
        std::snprintf(out, cap, "no cable, and wifi.ssid is unset");
      }
      return;
    }
    if (carries) {
      if (wifiWanted_) {
        std::snprintf(out, cap, "the cable carries, wifi stops in %lu s", seconds(carryingSince_, nowMs, kCableHoldMs));
      } else {
        std::snprintf(out, cap, "the cable carries, wifi stopped");
      }
      return;
    }
    if (!facts.cableSettled) {
      std::snprintf(out, cap, "the cable has not answered yet");
      return;
    }
    if (facts.cableLink) {
      if (wifiWanted_) {
        std::snprintf(out, cap, "the cable has a link and no address, and wifi was started");
      } else {
        std::snprintf(out, cap, "the cable has a link and no address, %lu s before wifi starts",
                      seconds(waitingSince_, nowMs, kCableAddressWaitMs));
      }
      return;
    }
    std::snprintf(out, cap, "no cable, so wifi carries");
  }

  // For a test and for `status`: what was last decided.
  bool wifiWanted() const { return wifiWanted_; }

 private:
  // millis() wraps every 49.7 days; the subtraction of two unsigned readings does not.
  static uint32_t since(uint32_t then, uint32_t now) { return now - then; }
  static unsigned long seconds(uint32_t then, uint32_t now, uint32_t of) {
    const uint32_t gone = now - then;
    const uint32_t left = gone >= of ? 0 : of - gone;
    return static_cast<unsigned long>((left + 999) / 1000);
  }

  bool wifiWanted_ = false;  // a board starts with its WiFi down: the cable gets the first word
  bool carryingSet_ = false;
  bool waitingSet_ = false;
  uint32_t carryingSince_ = 0;
  uint32_t waitingSince_ = 0;
};

}  // namespace mm
