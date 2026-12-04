# 79 — The version moved on late

**Depends on:** —
**Spec:** `docs/release.md` §1 (*the version is in the repository, and it names the next release*), §3 (what the press refuses) and §6 (the pull request a release opens); `CHANGELOG.md` (the preamble ~L14–32; `## v0.7.9`, `## v0.7.8`); `git show v0.7.8:CHANGELOG.md` and `git show v0.7.8:docs/library.md`; `docs/library.md` (~L1458 *Since `0.7.8`*, ~L1658 *at `v0.7.8` it is `d1fe99b`*); `tools/release.ps1` (`-Action check` ~L440–480, `-Action ci-commit`, `-SelfTest`); `.github/workflows/ci.yml` (where the check runs and what its checkout fetches) and `release.yml`; `tools/release/test_release.py`; `tasks/phase-1.25/reports/77.md` and `78.md`. Read only, in `twinoak.meshcore.walter-firmware`: `.github/workflows/upstream.yml` (how it quotes this repository's `CHANGELOG.md` at a tag).
**Size:** one short session.
**Model:** claude-opus-5

## Goal

`VERSION` names the release that comes next, and `CHANGELOG.md`'s top section is headed
with it so that the file reads right at the tag. That holds only if the pull request a
release opens is merged before anything else is.

After v0.7.8 it was not: #87 stayed open while tasks 75 to 78 merged, each of them
reading *0.7.8* as the next release. #87 is merged now. What is left on `master`:

- `## v0.7.9` says *Nothing yet.*, and `## v0.7.8` holds the notes of piles 1.24 and
  1.25 with *`agent-core` 0.7.8 in the three manifests*;
- `docs/library.md` says *Since `0.7.8`* of `ISettingsProvider` and *at `v0.7.8` it is
  `d1fe99b`* of the fixtures' commit.

Nothing in CI saw it: the check compares the top heading with `VERSION`, and both said
0.7.8.

## Deliverables

1. **`CHANGELOG.md`:** everything written under `## v0.7.8` since the tag `v0.7.8` moves
   under `## v0.7.9`, with the version it names put right; `## v0.7.8` reads exactly as
   it does at its tag.
2. **`docs/library.md`:** the two places say 0.7.9, and what each says of 0.7.8 itself
   (the fixtures' commit at that tag) is true of the tag.
3. **Every other place** outside `tasks/` that calls work merged after the tag *0.7.8*:
   found by a search the report shows, and put right. Reports are history and stay.
4. **A check that would have stopped it.** `tools/release.ps1 -Action check`, which CI
   runs on every pull request, refuses a tree whose `VERSION` is a version already
   tagged, in one sentence that says the release's pull request has to be merged first.
   The release's own pull request passes it (its `VERSION` is the next one), and so does
   a dry run. Say in the report how CI learns the tags, since its checkout may fetch
   none. Cases in the script's self-test: tagged and refused; not tagged; the release's
   pull request; no tags at all.
5. **The words:** `docs/release.md` §6: the pull request is merged before the next task
   merges, what happens when it is not, and that CI now says so.

## Acceptance criteria

- [ ] At `master`'s head the top section of `CHANGELOG.md` is `## v0.7.9` and holds the notes of piles 1.24 and 1.25 with 0.7.9 in them; `## v0.7.8` is byte for byte the section at the tag `v0.7.8`.
- [ ] No file outside `tasks/` calls anything merged after the tag *0.7.8* (the search, in the report).
- [ ] The check refuses a tree whose `VERSION` is tagged and passes this one, the release's pull request and a dry run (the self-test's cases).
- [ ] `pio test -e native` green, both boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, `tools/release.ps1 -SelfTest` green, CI green.

## Out of scope

Tagging or releasing anything again. The release notes' lines (`release-notes/`), which
#87 filed correctly. The Walter. The driver.
