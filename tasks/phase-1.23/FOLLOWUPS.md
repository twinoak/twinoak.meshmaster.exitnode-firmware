# Phase 1.23 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**
- [ ] **[after the release] The Walter runs the old width** until its `upstream` workflow
  has taken this release and a Walter release carries it. meshmaster.dk's task 269 covers
  the time between.
- [ ] **[later] The repeater's and the Walter's releases** write their notes the same way
  and do not publish them as a file yet (carried from phase 1.22).
- [ ] **[later] The two addresses the owner saw on 22 November** were never received
  (carried from phase 1.22).

## The review of 75 (3 December)

**75 is not merged.** The session finished the task and stopped on purpose
(`logs/STOPPED-75.md`): GitHub Actions was in an outage on 2 December and started no run
for pull request #88. Read on 3 December: #88 is still open on b04734a and **no run has
started for it since**; the newest run in the repository is #229, the notes' push. The
event was lost, so waiting brings nothing: the pull request needs a new event.

Read: the report whole, on the branch; the diff of `ReplyCodec.h`, `ReplyCodec.cpp`,
`ConfigRead.h` and `JobRunner.cpp`. Not read: the tests, the docs.

- [x] **[Thomas] Bring #88 to a run and merge it on green:**
  `.\tasks\run-all.ps1 -Phase '1.23' -From 75`, or close and reopen #88 by hand.
  *Resumed on 3 December: a second session, #88 merged, master 47e57a5, run complete.*
- [x] **[Thomas] Pull request #87 is open** (*v0.7.8 is out: the notes filed and the
  version moved on*): its `ci` run waits for a maintainer's approval. `VERSION` on
  `master` is still 0.7.8, the version already released, and its notes (72 to 74) are
  still under `unreleased/`. Approve, and merge on green, before the next release.
  *(Corrected on 3 December: this line first said 0.7.7.)*
  *Merged on 4 December (122d85f): its `ci` run approved and green, merged in Thomas's
  browser at his word. `VERSION` on `master` is 0.7.9.*
- [x] **[none] 75's change is as asked.** `kMaxFirmwareVersionLen` is 64 and
  `kMaxConfigTextLen` is defined as it; `firmwareCut` is set by `parseOwnerInfo` and
  logged by the status job; the widest status result is 583 bytes (was 543), pinned by a
  test, against a buffer of 8 192 and kept results of 12 288; `OwnerInfoReply` is a local
  of `runStatus`, whose frame goes from 384 to 416 bytes of 1 024. Locally: 982 native
  cases, both boards, every rail.
- [x] **[none] The report's note for meshmaster.dk** (its rule knows 24, and an updated
  exit node cuts at 64) is answered in that repository's
  `tasks/phase-4.51/FOLLOWUPS.md`: at 64 every reading is cut alike, so the rule needs no
  second width.
