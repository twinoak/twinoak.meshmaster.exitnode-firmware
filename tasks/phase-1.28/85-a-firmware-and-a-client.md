# 85 — A firmware and a client

**Depends on:** —
**Spec:** `src/version.h` and `src/version.cpp` (`firmwareString`, `meshcorePin`, `meshcoreTag` ~L31–35); `src/observer/Observer.cpp` (the client's text made ~L63 and handed to the link ~L139; the status message's fields ~L290–302) and `Observer.h` (`clientVersion_` ~L194); `src/observer/Dialect.h` (the status message's table ~L40–52; `formatClientVersion` ~L205) and `Dialect.cpp` (~L79–81, ~L219–226); `src/observer/Token.h` (the `client` claim ~L19) and `Token.cpp` (~L135); `src/observer/Presets.cpp`; `test/test_observer` (`fixtures/status-online-bare.fixture`, `fixtures/status-online-stats.fixture`, `fixtures/token.fixture`; `test_observer.cpp` ~L319–326), `test/test_connection` (~L207, ~L599), `test/test_envelopes` (~L460); `docs/observer.md` (the status topic's row ~L112; the token ~L127); `docs/upstream.md` (*What of MeshCore this firmware actually uses*, ~L46–70). MeshCore on disk at `[meshcore].pin`: `build.sh` (~L130–150, how a stock build names itself).
**Size:** one short session.
**Model:** claude-opus-5

## Goal

Thomas, 9 December, on meshview.dk's observers page: *the columns "Firmware" and
"Client" are kinda filled with a lot of text on MeshMaster exitnodes. What about just
having the MeshCore firmware version in one of them and then "meshmaster-agent
0.7.10+542d862" on the other?*

Read there the same day. A board says
`meshmaster-agent 0.7.10+542d862 on MeshCore companion-v1.18.0` as its firmware and the
same behind `meshcore/` as its client, which the site cuts at 64 characters. The other
observers say the radio's MeshCore version as a stock build writes it
(`v1.18.0-81dbae5`) and a client as `name/version` (`meshcore-dev/meshcore-ha:3.0.6`).

The two values came across with the observer firmware's dialect, where the firmware is
one thing and the client is `meshcore/` and that thing again. This firmware is two
things: the MeshCore it is built from, and the agent on top of it.

## Deliverables

1. **The firmware is the MeshCore it is built from,** written as a stock build at the
   pin writes its own (MeshCore's `build.sh`): the tag without its `companion-`, a dash,
   and the first seven digits of the pin. `v1.18.0-81dbae5` today. Made from the two
   defines the pin already arrives in, so a bump moves it and nobody types it.
2. **The client is the agent:** `meshmaster-agent/` and the version the heartbeat calls
   `agentVersion`. `meshmaster-agent/0.7.10+542d862` for the release these boards run.
   A slash where Thomas wrote a space, as every other client on that page writes it; he
   agreed. The token's `client` claim is the same text, as it is now.
3. **Nothing else moves.** The `firmware` line of `status`, the boot's first line and
   the heartbeat's `agentVersion` and `companionFirmware` say what they said. Every
   other field of the status message and of the token is byte for byte what it was.
4. **The fixtures and the tables say so.** The two status fixtures and the token's
   carry the new values. Their headers, and the tables of `Dialect.h` and `Token.h`,
   say that these two values are this firmware's own and no longer the observer
   firmware's.
5. **The words.** `docs/observer.md`, `docs/upstream.md` where a row cites either
   value, a line in `release-notes/unreleased/85.md`.

## Acceptance criteria

- [ ] A build at `companion-v1.18.0` and a pin that begins `81dbae5` says `"firmware_version":"v1.18.0-81dbae5"`, and the text follows the two defines (the tests' names).
- [ ] The status message says `"client_version":"meshmaster-agent/<agentVersion>"` and the token's `client` is the same text (the tests' names).
- [ ] Every other byte of the three fixtures' messages is unedited (the report shows the differences).
- [ ] `test/test_envelopes` and the heartbeat's fixtures are unedited.
- [ ] `pio test -e native` green, every board builds, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

What meshmaster.dk shows as an exit node's firmware. Any other field of either message.
Whether a broker reads the `client` claim: that is read on a board after the release.
