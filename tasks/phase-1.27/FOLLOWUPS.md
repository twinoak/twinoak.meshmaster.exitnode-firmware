# Phase 1.27 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [x] **[after the release] meshview.dk's record of Risskov** says `hash_size` 2 after
  its next advert. Read on 9 December: `hash_size` 2 for Risskov and for the five other
  boards on 0.7.10.
- [ ] **[Thomas to decide] 12 hours or the stock 47** for the advert.
- [ ] **[after the release] The heap of a V3 with both broker slots up** on 0.7.9 and
  after (78's 16.9 kB): Risskov reconnected both slots a minute after its update;
  nothing has been read after an hour.
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**

## Review of 80 (8 December, from the report; the code was not read)

- As asked, no deviation. `src/observer/Advert.cpp` writes `kAdvertPathLen`, derived in
  `Advert.h` from `mm::kFloodPathHashSize` (now in `agent/IMesh.h`); the published
  advert's `raw` begins `1140`.
- Released as v0.7.10 from 542d862 on 8 December; its pull request #96 merged as d6505a0.
- [ ] **[next]** `JobRunner::runClockSync` asks `clock_->hasTime()` where it should ask
  `AgentClock::fromNetwork()` (`lib/agent-core/src/JobRunner.cpp`); from meshmaster.dk
  task 275's report. Not a task yet.
- [ ] **[Thomas]** Pull request #95 (*MeshCore companion-v1.19.0*, opened by the
  `upstream` workflow) waits with its `ci` run held.
