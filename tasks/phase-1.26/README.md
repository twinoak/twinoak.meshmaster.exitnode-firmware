# Phase 1.26 — the version moved on late

Written on 4 December.

**What happened.** v0.7.8 went out with tasks 72 to 74, and the pull request the release
opens (#87: the notes filed, the version moved to 0.7.9) stayed open until 4 December.
Tasks 75 to 78 merged in between. Each read `VERSION` as the release that comes next,
which `docs/release.md` §1 says it is, and it said 0.7.8: a version already tagged. So:

- **`CHANGELOG.md` holds the notes of piles 1.24 and 1.25 under `## v0.7.8`,** with
  *`agent-core` 0.7.8*. They are 0.7.9's. The Walter's upstream watch quotes the top
  section at the tag, and at `v0.7.9` it would quote *Nothing yet.*
- **`docs/library.md` says `0.7.8` twice** for what 0.7.9 brings (~L1458, ~L1658).

The firmware itself is right. #87 is merged now, so `VERSION` says 0.7.9 and an empty
`## v0.7.9` is open.

**My run order caused it:** on 3 December I put *merge #87* after the runs of 1.24 and
1.25. A release's pull request has to land before the next task merges.

**What this pile builds.** 79: the notes moved to where they belong, and a check that
stops a task from merging while the version has not moved on.

**Chosen by me, his to change before the run:**

- **The check is CI's,** in what `tools/release.ps1 -Action check` already does, so a
  task's pull request is red with one sentence that names what to merge first.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 79 | [the-version-moved-on-late](79-the-version-moved-on-late.md) | — | the notes of piles 1.24 and 1.25 under `## v0.7.9`; `## v0.7.8` as it read at its tag; the two lines of `docs/library.md`; a check that refuses a tree whose `VERSION` is already tagged |

```powershell
.\tasks\run-all.ps1 -Phase '1.26'
```

## Models

- **Opus**: 79.

## Afterwards (Thomas)

- **Release** (0.7.9: tasks 75 to 78), and merge the pull request it opens before the
  next pile runs.
- **Import on meshmaster.dk, then one board of your own first,** with both broker slots
  up: 78 costs 16.9 kB of RAM and what that leaves a V3 is arithmetic until measured
  (`tasks/phase-1.25/FOLLOWUPS.md`).

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
