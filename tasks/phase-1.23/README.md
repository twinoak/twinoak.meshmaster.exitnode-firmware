# Phase 1.23 — the whole version line

Written on 2 December.

**What happened.** On 2 December meshmaster.dk mailed *Firmware changed* for a repeater
whose firmware had not changed: *reads v1.17.1.2-observer-8998409 (Build: 18 Aug 2026);
the snapshot before it said v1.17.1.2-observer-89984*. The second string is this
library's: `parseOwnerInfo` keeps 24 characters of the version line of the owner-info
reply and tells nobody that it cut. The exit node was a Heltec V3 on 0.7.7; the alert had
opened four times in twenty days.

**What this pile builds.** 75: the version line kept as wide as the `ver` reply already
is, and a cut said in the job's log.

meshmaster.dk treats a cut reading as the same firmware from its phase 4.51 (task 269),
so the mails stop before any exit node is updated.

**Chosen by me, his to change before the run:**

- **64 characters:** the width the library gives the `ver` reply, and what the server's
  column holds. One constant for both.
- **Nothing is added to the result.** A cut is said in the job's log, as the node name's
  and the owner info's are.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 75 | [the-whole-version-line](75-the-whole-version-line.md) | — | the owner-info version kept at 64 characters, one width with the `ver` reply; a cut flagged and logged; the result's room checked |

```powershell
.\tasks\run-all.ps1 -Phase '1.23'
```

## Models

- **Opus**: 75.

## Afterwards (Thomas)

- **Release**, import on meshmaster.dk, update Risskov and Aarhus C from their pages.
  SkyMeshMaster is its owner's to update.
- **The Walter:** its `upstream` workflow takes the library at that release (a struct
  grows and gains a flag; no interface changes), then a Walter release.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
