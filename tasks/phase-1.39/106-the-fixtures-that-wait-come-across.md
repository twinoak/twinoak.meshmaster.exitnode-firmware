# 106 — The fixtures that wait come across

**Depends on:** —
**Spec:** `tests/fixtures/contracts-ahead/README.md` (what waits, and whether each was written from a contract's words or copied, and from where); `tests/fixtures/contracts/README.md` (the copied tree, which is the contract); `tools/sync-fixtures.ps1` (`-Commit master`); the follow-ups that name them: `tasks/phase-1.20/FOLLOWUPS.md` (~L5), `tasks/phase-1.29/` (~L5, ~L10), `tasks/phase-1.31/` (~L23, ~L34, ~L97), `tasks/phase-1.33/` (~L15, ~L24), `tasks/phase-1.34/` (~L9), `tasks/phase-1.36/` (~L15); the sibling clone `..\meshmaster.dk`, read only.
**Size:** one session.
**Model:** claude-opus-5-6

## Goal

Twenty-five fixtures wait in `tests/fixtures/contracts-ahead/`. Each was written from a
contract's words, or copied from a branch, because meshmaster.dk's side had not landed
when its task ran here. All of those tasks are on meshmaster.dk's `master` now, and until
the sync nobody knows that the two sides still say the same bytes.

## Deliverables

1. **The sync, at meshmaster.dk's `master` as that clone has it.** The report names the
   commit. A driver may be running in that clone tonight: nothing is checked out,
   fetched or written there. If the tool would do any of that, read the files with `git
   --no-optional-locks -C ..\meshmaster.dk show master:<path>` and say so.
2. **Each waiting fixture is compared with what came across.** The same bytes: the
   waiting copy goes and its tests read the copied tree.
3. **One that differs is a finding and not a merge.** The report shows both, and says
   which the code here agrees with. The waiting copy and its test stay, and it is named
   for a task of its own. Nothing a board sends or accepts changes in this task.
4. **One with no counterpart there keeps waiting**, with the reason in the README.
5. **`tests/fixtures/contracts-ahead/README.md` says what waits now**, each with its
   reason, and its count is right.
6. **The report lists the follow-ups' items the spec names** with what became of each.
   The reviewer ticks them.

## Acceptance criteria

- [ ] `tests/fixtures/contracts/` is meshmaster.dk's at the commit the report names.
- [ ] No fixture is in both places with the same bytes.
- [ ] Every fixture that differed is in the report, both versions, with the side the code agrees with.
- [ ] Under `src/` and `lib/` only tests' paths changed (the diff's own summary, in the report).
- [ ] `pio test -e native` green, every board builds, the frame rail, the RAM rail (`tools/check-ram.py`) and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

- A change of behaviour for a fixture that differs.
