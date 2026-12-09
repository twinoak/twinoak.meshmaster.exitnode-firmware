# 83 — The cable first

**Depends on:** 81, 82
**Spec:** MeshCore on disk at `[meshcore].pin`: `variants/thinknode_m7/platformio.ini` (`[ThinkNode_M7_ethernet]`: the five pins and the library's commit), `src/helpers/ethernet/ch390/CH390EthernetInterface.cpp` (`begin`: how the library is configured) and `variants/thinknode_m7/target.cpp` (the radio's own SPI). The library `liamcottle/ESP32-CH390` at that commit, on disk after a build: its README, `LICENSE`, `NOTICE` and source. Here: what task 82 left (the link's seam, and its report); `src/net/WifiLink.cpp` (the name handed over before the netif exists, ~L46–95) and `src/net/Hostname.h`; `src/net/Clock.cpp`; `src/net/MqttClient.cpp`; `src/agent/AgentClient.cpp`; `src/update/Trial.h` and `src/update/Fetch.h`; `src/Health.h`; `src/platform/TlsHeap.h`; `src/observer/Board.h` (the M7's profile, task 81); `sdkconfig.defaults` (`CONFIG_ETH_*` ~L1030–1035) and `tools/check-sdkconfig.py`; `test/test_hostname` (the walk for calls that choose a MAC, ~L43–60), `test/test_tls_policy`, `test/test_trial`; `README.md` (*Provisioning it*, *Rails that hold in every task*, *Licence*); `docs/console.md` (*The `wifi` line of `status`* ~L206); `docs/field.md` (§6, *When the board cannot reach the server*).
**Size:** one session.
**Model:** claude-opus-5

## Goal

Thomas, 9 December: *the person asking for it already have the ThinkNode M7 on hand and
plans to use it due to it having Ethernet with PoE, so that needs to go first.*

Two things he decided the same day:

- **The driver is the library MeshCore's own M7 build uses,** `liamcottle/ESP32-CH390`,
  whose README says LGPL-3.0-or-later, linked into the M7's image and no other. This
  repository's own source stays MIT.
- **Cable first, WiFi fallback.** The cable carries the traffic whenever it can, and
  WiFi carries it when the cable cannot.

A board on a PoE cable should need one thing typed: its token.

## Deliverables

1. **The driver,** at the commit MeshCore pins, a dependency of `[env:thinknode_m7]`
   and of no other environment, configured as MeshCore configures it at the pin. Not
   MeshCore's `SerialEthernetInterface`: that is a TCP server for the companion
   protocol, and nothing in this firmware listens on a port. The report says, from the
   library's source: how it joins the ESP-IDF's network stack, so that the server's
   client, the brokers' and the clock's go over it unchanged; which SPI host it takes
   and which the radio has; the task it starts and that task's stack; what it
   allocates and from where.
2. **The licence, read and written down.** `LICENSE` and `NOTICE` at the commit, in the
   report. `README.md`'s *Licence* says which image links the library, under what, at
   which commit, and that this repository and its build are what lets anybody build
   that image again with the library changed. If the licence at the commit is not what
   the README says, stop and say so.
3. **The cable is a link** (task 82's seam): link and address, the address by DHCP,
   connects and drops, one line for `status` with speed, duplex, address, MAC and name.
   The address is the chip's own Ethernet address and nothing sets one: the walk of
   `test/test_hostname` learns the library's way of choosing one and fails on it. The
   name on the network is the board's one name, on both links.
4. **The choice is a table, not a guess.** One piece of logic with no hardware in it,
   tested on the host through every row:
   - the cable carries whenever it has a link and an address;
   - WiFi is started only while the cable cannot carry and `wifi.ssid` is set, and is
     stopped when the cable carries again. One interface is up at a time, so there is
     one route and one set of name servers, and which link carries is never inferred;
   - a cable with a link and no address is waited for, a fixed time, before WiFi is
     started; a cable that got its address back holds it a fixed time before WiFi is
     stopped. Two named constants, in the report with the reason for each;
   - every change of carrier is one log line and a new link to everything above it.
   No key chooses: there is nothing to set.
5. **What the rails meant.** A new firmware is kept when the mesh started, *the link is
   up with the clock off the network* and a heartbeat was answered, whichever link that
   was. The deliberate restart counts failures against a live link of either kind. A
   fetch goes over whichever carries, and a change of carrier in the middle of one
   ends it the way a dropped WiFi does today.
6. **The console.** `status` gains the cable's line and says which link carries. `wifi`
   is unchanged. A board with no cable port prints what it printed.
7. **A Heltec has none of it.** No file of the driver and no line of the choice is in
   the `heltec_v3` or `heltec_v4` image; the report gives their sizes before and after.
8. **The words.** `README.md` (*Provisioning it*: a board on a cable needs its token
   and nothing else; the rail on a board's address), `docs/console.md`, `docs/field.md`
   §6 for a board on a cable, a line in `release-notes/unreleased/83.md`.

## Acceptance criteria

- [ ] `pio run -e thinknode_m7` builds with the library at MeshCore's commit, and the two Heltec environments do not have it among their libraries (the report shows each environment's list).
- [ ] The report quotes the library's licence at the commit and `README.md` says what deliverable 2 asks.
- [ ] Every row of the choice has a host test: cable up at boot; no cable at boot with and without `wifi.ssid`; the cable pulled; the cable back; a link with no address past the wait; an address lost with the link still up (the tests' names).
- [ ] WiFi is never started while the cable carries, and never left up once it carries again (the tests' names).
- [ ] No call or field that chooses a MAC is under `src/` or `lib/`, the library's own included (the test's name).
- [ ] `test/test_tls_policy` and `test/test_trial` pass, edited only where a sentence said WiFi and means the link (the report lists the edits).
- [ ] The report's *Not verified here* list covers: the port's LEDs, an address by DHCP, the name in a router's list, a heartbeat over the cable, the brokers over the cable, the cable pulled and WiFi carrying, the cable back, a board fed by PoE alone, an update fetched and kept over the cable.
- [ ] `pio test -e native` green, the three boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

A fixed address, a second name server or any `eth.*` key. Both links up at once. Telling
meshmaster.dk which link carries. A port the board listens on. A driver of our own.
