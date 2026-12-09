# 82 — A link is a link

**Depends on:** 81
**Spec:** `src/net/WifiLink.h` and `WifiLink.cpp`; `src/net/Hostname.h`; `src/agent/AgentClient.h` (`begin` ~L76, the kept connection ~L27–40, `wifi_` ~L243, `linkConnectsSeen_` ~L263) and `AgentClient.cpp` (~L159–190, ~L336); `lib/agent-core/include/agent/IUplink.h` (`LinkState` ~L62–70) and `lib/agent-core/src/AgentLoop.cpp` (`wifiReconnects` ~L111, ~L399, ~L1567–1585); `src/main.cpp` (`linkAndClock` ~L214, the fetch's `ready` ~L285, the `wifi` line of `status` ~L517, `observer.setLinkUp` ~L1039 and ~L1386, the display's `wifiConnected` ~L1137, `wifi.begin` ~L1260, the edge ~L1370–1375); `src/update/Trial.h` (`TrialConditions` ~L160–168); `src/observer/Observer.h` (`setLinkUp` ~L100); `src/net/Clock.cpp` (the phrase ~L99); `src/Health.h` (~L16); `src/ui/DisplayLines.h` (~L51); `test/test_keepalive`, `test/test_connection`, `test/test_trial`, `test/test_display_lines`, `test/test_seams`, `test/test_hostname`; `README.md` (*Rails that hold in every task*: the trial's three conditions, *It stays up*, the board's address and name); `docs/console.md` (*The `wifi` line of `status`* ~L206, *The `uplink` line* ~L281).
**Size:** one session.
**Model:** claude-opus-5

## Goal

Thomas, 9 December, on what should carry a ThinkNode M7's traffic: *cable first, WiFi
fallback.*

Today everything that needs the network asks WiFi by name: the server's client holds a
`WifiLink`, the observer is told `wifi.connected()`, a new firmware is kept when *the
WiFi joined*, a fetch is ready when WiFi is, the clock says *no wifi*. A cable cannot be
added beside that; it would have to be added in each of those places.

This task puts one seam between the network and what uses it, and changes nothing a
board does. Task 83 puts a cable behind it.

## Deliverables

1. **The link, as its users see it:** up or not, the edge of a new connection, how many
   there have been and how many fell, and one line for `status`. Small enough that a
   test's fake is a few lines. `WifiLink` is one.
2. **Every user asks the link.** The server's client, the observer, the trial's second
   condition, the fetch, the clock's phrase, the deliberate restart of `src/Health.h`
   and the display's second line hold the link and not WiFi. What is WiFi's own stays
   WiFi's: the `wifi` command, the `wifi.*` keys, `reconfigure`, the scan.
3. **A link that was remade is a new connection to everything above it,** whatever
   kind it is: the kept TLS connection is made again, the observer's sessions are told,
   the clock asks the network again. The existing tests say this for WiFi; a test with
   a second link standing in says it for a change from one link to another.
4. **The names on the wire stay.** `wifiReconnects` is the contract's name and from
   here on counts links of any kind; a comment and `docs/console.md` say so. Nothing of
   `lib/agent-core` changes: its `LinkState` never said WiFi.
5. **The rails' words.** `README.md` says *the WiFi joined* and *a live WiFi link*
   where it will mean *the link*; move the words with the code and no further.
6. **A Heltec does what it did.** Every existing native test passes unedited. The
   report gives the size of the `heltec_v3` and `heltec_v4` images before and after.

## Acceptance criteria

- [ ] Outside `src/net/WifiLink.*` and `src/main.cpp`, nothing under `src/` holds a `WifiLink` or includes its header (the report shows the search).
- [ ] The existing native tests pass unedited (the report lists any file under `test/` it changed, and why).
- [ ] A change from one link to another remakes the kept connection, tells the observer and counts as one more link (the tests' names).
- [ ] `lib/agent-core` is unchanged (the report shows `git diff --stat` for it).
- [ ] The report gives both Heltec images' sizes before and after.
- [ ] `pio test -e native` green, the three boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

A cable, a driver, a choice between two links (83). A new key or a new line of `status`.
The contract's names. The Walter.
