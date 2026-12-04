# Phase 1.26 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [x] **[after the release] The pull request the release opens** is merged before the
  next pile runs.
  *v0.7.9 is out: release #31 on 4 December, from ee4d0a9, 11 min 6 s, Latest, four
  lines of notes (tasks 75 to 78). Launched in Thomas's browser at his word. It opened
  pull request #93 (the release's own ten files); its held `ci` run was approved the
  same way, and it was merged on green (8c5df51). `VERSION` on `master` is 0.7.10.*
- [ ] **[Thomas] Import v0.7.9 on meshmaster.dk and update one board of his own first,**
  both broker slots up (78's 16.9 kB).
  *Imported on 4 December at his word (*yeah, import it*): release 27 on meshmaster.dk,
  0.7.9+ee4d0a9, signature checked against key 73efdd383a957596, 0 updates. No board
  touched: the update is his.*
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**

## The review of 79 (4 December)

Merged on 4 December (#92; master ee4d0a9). Read: the report whole; `CHANGELOG.md`'s
three top sections and the two lines of `docs/library.md` on `master`. Not read: the
script's new cases, the workflow step.

- [x] **[none] 79 is as asked.** `## v0.7.9` holds the notes of piles 1.24 and 1.25 with
  0.7.9 in them; `## v0.7.8` is the section at its tag; `docs/library.md` says 0.7.9 in
  both places and now reaches back to `v0.7.8`'s `28daabd`, checked against the tag's
  manifest. `check` refuses a tree whose `VERSION` is tagged, first and on its own; CI's
  native job fetches the tags for it; a tree with no tags passes.
- [ ] **[later] The same slip happened once before, at v0.7.2 to v0.7.3** (found by
  79's search, left alone): `## v0.7.2` holds pile 1.15's notes, which first shipped in
  v0.7.3, and `docs/library.md` §6.5 says *Since `0.8.0`* of `IUpdateProvider`, which
  shipped at v0.7.3. Moving them would make a section no longer read as at its tag.
- [ ] **[Thomas] `origin/task/p1.26-79-the-version-moved-on-late` could not be deleted**
  by the driver (`logs/run-all.log`): by hand.
