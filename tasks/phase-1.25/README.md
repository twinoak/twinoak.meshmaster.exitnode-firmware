# Phase 1.25 — settings from the server

Written on 3 December.

**What Thomas decided, 3 December.** An exit node's settings should be seen and changed
on its page in MeshMaster, with the console still working: *I think it is ok for
meshmaster to control the exit-node. Wifi is purely CLI and so is the token+serverurl.
Safety first, no reading secrets. Write-only in case of secrets.* meshmaster.dk's D-56
holds it and takes back D-46's *MeshMaster configures nothing*.

**The contract is meshmaster.dk's** (its phase 4.52, task 271):
`docs/dev/exit-node-settings.md` and the fixtures beside it. A member of the heartbeat,
a member of its reply, a report and a result, shaped as an update's ask is.

**What this pile builds.** 77: the library carries the four shapes between a provider
and the server, and decides nothing. 78: this firmware's provider, over its own table of
keys.

**Run it after** meshmaster.dk's 271 is on its `master` (77 brings the fixtures across at
that commit) and after this repository's phase 1.24, whose `lat` and `lon` are then two
more keys in the table.

**Chosen by me, his to change before the run:**

- **Three classes of key in the table:** set from the server; a secret, set from the
  server and never told; the console's own (`wifi.ssid`, `wifi.pass`, `meshmaster.url`,
  `meshmaster.token`), which are not reported and refuse an ask.
- **An ask goes through the console's own `set`:** the same check, the same store, the
  same taking effect at once. All of its keys or none.
- **What is reported is what `get` prints.**

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 77 | [the-library-carries-settings](77-the-library-carries-settings.md) | — | `ISettingsProvider`: the heartbeat's `settings`, the ask of a reply, the report and the result posted; held to meshmaster.dk's fixtures; a consumer with no provider sends what it sent |
| 78 | [this-boards-settings-from-the-server](78-this-boards-settings-from-the-server.md) | 77 | the table's three classes; the report and its revision; an ask applied through the console's own `set`, all or none; the console's own keys refused; the docs say MeshMaster may set a board |

```powershell
.\tasks\run-all.ps1 -Phase '1.25'
```

## Models

- **Opus**: 77, 78.

## Afterwards (Thomas)

- **Release**, import on meshmaster.dk, update one board from its page.
- **Its *Settings* tab** (meshmaster.dk's 272, deployed): the keys as `get` prints them;
  change `display.timeout`, see it applied; `get display.timeout` on the console agrees.
- **The Walter:** its `upstream` workflow takes 77; a provider of its own is a pile there.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
