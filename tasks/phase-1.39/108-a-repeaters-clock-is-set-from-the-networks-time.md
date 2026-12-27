# 108 — A repeater's clock is set from the network's time

**Depends on:** —
**Spec:** `lib/agent-core/src/JobRunner.cpp` (`runClockSync` ~L2529–2545, and its own comment: *the value is this board's clock - SNTP, or the server's time until SNTP answers*; the other askers of `hasTime()`: ~L180, ~L209, ~L533, ~L2732); `lib/agent-core/include/agent/IPlatform.h` (`IClock` ~L20–32: `hasTime`, `fromNetwork` — *the time came off the network … rather than being kept across a reset* — and `sourceName`); MeshCore's `CommonCLI.cpp` at the pin (`time <epoch>` refuses to go backwards); `tasks/phase-1.27/FOLLOWUPS.md` (~L22: the item, from meshmaster.dk's task 275).
**Size:** a short session.
**Model:** claude-fable-5-2

## Goal

`clock.sync` sets a repeater's clock to this board's. Before it does, it asks whether the
board has a time. It should ask whether that time came off the network. A board that
kept its clock across a reset has a time nothing has checked yet, and a repeater set
ahead from it cannot be set back by the same line: MeshCore's `time` refuses to go
backwards. Two repeaters' clocks were found far ahead in December (one by 201 478
seconds, one by 28 hours). Nothing says this was how; it is the one way the code allows
that nobody has closed. Open since pile 1.27.

## Deliverables

1. **`clock.sync` sets nothing unless the board's time is the network's.** It ends as it
   ends today for a board with no time, and the job's log says where the board's time
   came from (`sourceName()`).
2. **A sync that does set says the source in its log** beside the value.
3. **Every other asker of `hasTime()` is read.** The report says for each which of the
   two questions it needs, and why. One that needs the other is changed, with its test.

## Acceptance criteria

- [ ] A board whose time is kept across a reset and not yet from the network sends no `time` line and ends the job as a board with no time does (the test's name).
- [ ] A board on SNTP's time, and one on the server's, set the clock as today (the tests' names).
- [ ] The report's table of the askers of `hasTime()`.
- [ ] `pio test -e native` green, every board builds, the frame rail, the RAM rail (`tools/check-ram.py`) and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

- A clock that is ahead set back. The GPS.
