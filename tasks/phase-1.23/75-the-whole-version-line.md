# 75 — The whole version line

**Depends on:** —
**Spec:** `lib/agent-core/include/agent/ReplyCodec.h` (`kMaxFirmwareVersionLen` ~L113, `OwnerInfoReply` ~L117–131); `lib/agent-core/src/ReplyCodec.cpp` (`ownerInfoLine` ~L242, `parseOwnerInfo` ~L255–282); `lib/agent-core/src/JobRunner.cpp` (the owner-info request of a status job ~L1175–1196); `lib/agent-core/src/JobResults.cpp` (the three lines in the status result ~L66–82); `lib/agent-core/include/agent/ConfigRead.h` (`kMaxConfigTextLen` ~L62, `firmware` ~L85); `test/test_reply_codec/test_reply_codec.cpp` (`OwnerInfo` ~L201–230); `test/test_job_results/test_job_results.cpp`; `docs/console.md` (~L510–528); `docs/library.md`. Read only, in `meshmaster.dk`: `src/MeshMaster.Core/Register/Vocabulary.cs` (`RegisterLimits.Firmware`), `src/MeshMaster.Agent/Handlers.cs` (~L843–851) and `tasks/phase-4.51/269-a-version-cut-short-is-the-same-firmware.md`.
**Size:** one short session.
**Model:** claude-opus-5

## Goal

The owner-info reply is three lines: the version, the node name, the owner info. The
library keeps the name and the owner info at the widths of the firmware's own fields and
sets a flag when it cuts, which the job's log says. The version line has no field in the
firmware: `FIRMWARE_VERSION` is whatever a build defines. The library gives it 24
characters, and its comment says *a version longer than 24 characters is nobody's
firmware; no field reports it*.

An observer build's is 26: `v1.17.1.2-observer-8998409`. On 2 December meshmaster.dk
mailed *Firmware changed* for a repeater running it: *the snapshot before it said
v1.17.1.2-observer-89984*. The same exit node reads the same repeater's `ver` reply whole
(`kMaxConfigTextLen`, 64), so the server is told two versions of one firmware, a day
apart, and its rule opened four times in twenty days.

The server treats a cut reading as the same firmware from its task 269. This task makes
the reading whole.

## Deliverables

1. **The version line is kept at the `ver` reply's width.** One constant for both, 64,
   which is also what the server's column holds. `OwnerInfoReply::firmware` grows by 40
   bytes: say in the report where that struct lives (a stack, a static) and that it fits
   on both boards.
2. **A cut is said.** `firmwareCut` beside the other two flags, and the status job logs
   it in the words the other two use. The comment goes.
3. **The result has room.** The status result's buffer, and anything that counts a
   result's bytes (the kept results), hold a version 40 characters longer. The report
   says which sizes it checked and how. A long version must not be what makes a status
   result fail to fit.
4. **Host tests:** the mail's version kept whole with a name and an owner info after it;
   a version of exactly 64 kept; one of 65 cut, flagged and logged; a reply with no
   version line; the name's and the owner info's tests unedited; the status result's
   JSON with a version of 64.
5. **The words:** `docs/console.md` where the three lines are described; `docs/library.md`
   with what a sync of the library takes from this task (a struct's size and one flag; no
   interface). A line in `release-notes/unreleased/75.md`.

## Acceptance criteria

- [ ] `v1.17.1.2-observer-8998409` read from an owner-info reply reaches the status result whole (the test's name).
- [ ] A version longer than the field is cut, flagged and said in the job's log (the test's name).
- [ ] The `ver` reply and the owner-info version share one width (the constant's name in the report).
- [ ] The report says which sizes were checked for the longer result and what the Walter's sync takes.
- [ ] `pio test -e native` green, both boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

The Walter's repository. The server. MeshCore's reply. The widths of the node name and
the owner info.
