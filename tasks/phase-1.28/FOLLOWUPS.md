# Phase 1.28 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[waiting for a person with the board] The sheet's lines from a ThinkNode M7.**
  Nothing of 81 or 83 has run on one.
- [ ] **[after their log] The M7 off the release's list of boards nobody has run,** and
  measured figures for its profile in `src/observer/Board.h`.
- [ ] **[after the release] One Heltec updated and kept** before the others: task 82
  moved what every board's network goes through.
- [ ] **[later] meshmaster.dk is not told which link carries.**
- [ ] **[Thomas asked, not a task yet] The way back races the login on two hops and
  more.** Thomas, 9 December: repeaters more than one or two hops away do not answer.
  Read the same day, from the code and not yet from a job's log: the way back (task
  71) goes out before every direct login and is given `air * (1 + 2.5 * hops)` to
  clear, which is MeshCore's stock `direct.txdelay` of 0.3 (`AgentMesh.h`,
  `kHopDelayNumerator`). A repeater holds a direct packet up to
  `5 * direct.txdelay * air` (`simple_repeater/MyMesh.cpp` ~L551–554 at the pin), and
  the Danish standard's table sets 0.4 to 0.9 (meshmaster.dk's `MeshguideImportTests`:
  rows `[1.0, 0.4, 2]` to `[2.0, 0.9, 8]`). So a hop may hold the way back 3 to 5.5
  airtimes where 2.5 are waited, and on two hops the second repeater can be relaying
  the way back while the first should hear the login. With no hop or one, each end
  hears the other and waits. A repeater keeps the way back it was told
  (`ClientACL.cpp`), so telling it at every login is more than it needs.
- [ ] **[next]** `JobRunner::runClockSync` asks `clock_->hasTime()` where it should ask
  `AgentClock::fromNetwork()` (`lib/agent-core/src/JobRunner.cpp`); from meshmaster.dk
  task 275's report. Not a task yet.
- [ ] **[Thomas] Pull request #95** (*MeshCore companion-v1.19.0*) is red, read on 9
  December. Both builds: 1.19's `variants/heltec_v3/target.h` includes `<UITask.h>` and
  declares a `ui_task` when a display class is defined, and this firmware builds no
  example that has one. The native job stopped before its tests, at the release's own
  guard, because the run was made on the tree from before v0.7.10's pull request
  merged; whether the native tests pass at 1.19 is not known. A sync task
  (`tools/new-sync-task.ps1`), after this pile.
- [ ] **[Thomas to decide] 12 hours or the stock 47** for the advert.
- [ ] **[after an update] The two columns on meshview.dk** (task 85), and both broker
  slots connected on the board that got it first: MeshMapper's broker has not been seen
  to take a token whose `client` does not begin `meshcore/`.
- [ ] **[after an update] The heap of a V3 with both broker slots up** on 0.7.9 and
  after (78's 16.9 kB): nothing has been read after an hour.
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**
