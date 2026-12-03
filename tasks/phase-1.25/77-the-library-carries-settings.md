# 77 — The library carries settings

**Depends on:** —
**Spec:** read only, in `meshmaster.dk` at its `master`: `docs/dev/exit-node-settings.md`, `tests/fixtures/contracts` (the `settings` fixtures) and `tasks/phase-4.52/271-an-exit-nodes-settings-are-asked-for.md` with its report. Here: `lib/agent-core/include/agent/AgentLoop.h` (`IHeartbeatObserver` ~L345, `IUpdateProvider` ~L358–400); `lib/agent-core/include/agent/Envelopes.h` (`HeartbeatUpdate` ~L118) and `ConfigReply.h` (`UpdateAsk` ~L50); `docs/library.md` §6.5 (~L1368), §9 (the fixtures, `tools/sync-fixtures.ps1` ~L1589–1620) and §10 (*what a bump may change* ~L1692–1700); `CHANGELOG.md`; `test/test_envelopes`, `test/test_loop`, `test/test_update_ask`, `test/test_contract_fixtures`; `tasks/phase-1.15/61-the-server-asks.md` and its report (the update's half, which this follows).
**Size:** one session.
**Model:** claude-opus-5

## Goal

meshmaster.dk may now set an exit node's settings from its page (its D-56). The contract
is its `docs/dev/exit-node-settings.md`: the heartbeat says a revision of what the board
would report, the reply asks for the report or for a change, and the board posts the
report and the result on two routes of their own.

The library's half is what it is for an update: **it does not know what a setting is.** A
consumer that can be set from the server gives the loop a provider, and the loop carries
four things between it and the server and decides none of them.

## Deliverables

1. **The fixtures across** at the commit of meshmaster.dk's `master` that holds 271
   (`tools/sync-fixtures.ps1`), the manifest moved, and each `settings` fixture read and
   written byte for byte by a test.
2. **`ISettingsProvider`,** beside `IUpdateProvider` and in its manner: describe the
   member for the heartbeat about to go (or leave it out); take the reply's member as it
   came (*report wanted*, and the ask); hand over a report to post and hear how the post
   went; hand over a result to post and hear how it went. The bytes of a report and a
   result are written through the library's writer from what the provider enumerates;
   the provider owns no JSON.
3. **A secret's value passes through and stays nowhere.** The ask's values are handed to
   the provider and are in no log line, no kept result, no kept image and no buffer that
   outlives the call. A test puts a marked value through an ask and reads the log, the
   kept results and the kept image.
4. **The room.** The largest report the contract allows against the buffers and the
   stack this would use on an ESP32 build, said in the report with the figures, and a
   test that pins the largest report the writer can make. If a report cannot be written
   in the room there is, say so and stop: the contract is the other repository's.
5. **A consumer with no provider** sends, byte for byte, the heartbeat it sent before,
   reads no member and posts nothing (the existing fixtures and tests, unedited).
6. **Host tests** through the loop: report wanted, posted, not wanted again; the post
   not reached, and tried at the next heartbeat; an ask handed over once and again
   (what is new is the provider's to decide); a result posted, taken, and answered 404;
   a wake's byte and second budgets still stop where they did.
7. **The words:** `docs/library.md` (a §6 section for the provider; the *what a bump may
   change* table; §11's list of what a consumer implements), `CHANGELOG.md` (a new
   optional interface), a line in `release-notes/unreleased/77.md`.

## Acceptance criteria

- [ ] Every `settings` fixture of meshmaster.dk is read and written byte for byte (the tests' names).
- [ ] A consumer that gives no provider sends the heartbeat it sent before and posts nothing new (the existing tests, unedited).
- [ ] A report is posted when the reply wants one and not again; an ask reaches the provider; a result is posted until it is taken (the tests' names).
- [ ] A secret's value is in no log, kept result or kept image (the test's name).
- [ ] The report says the largest report's size and the room it was checked against.
- [ ] `pio test -e native` green, both boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

This firmware's provider (78). What a key is, which keys there are, and whether a value
is good: the provider's. The Walter. Anything in meshmaster.dk.
