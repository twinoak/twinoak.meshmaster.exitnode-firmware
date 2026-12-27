# The fixtures that wait

**None waits today.** Everything this side needs is in the copied tree
([`tests/fixtures/contracts/`](../contracts/README.md)), which is the contract.
Thirty-five have waited here, and every one of them came across as the bytes that
had waited - the last twenty-five in the sync of 27 December (task p1.39-106),
which is the table below. The directory stays, because the two repositories'
piles will run side by side again.

**Not a copy — ever.** Every file here is an envelope of the agent protocol that
twinoak/meshmaster.dk has not put on its `master` at the time the task that needs
it ran, written here **from the line the task carries** so that this side can be
built and tested against the same bytes. The two repositories' piles run at the
same time, and neither waits for the other.

`tools/sync-fixtures.ps1` does not touch this directory and
[`MANIFEST.txt`](../contracts/MANIFEST.txt) does not list it. The copied tree is
the contract and stays the contract: when the other side lands,

```powershell
.\tools\sync-fixtures.ps1 -Set contracts -Commit master
```

brings the real file across, it must be **the same bytes** as the one here, the
tests are pointed at the copied tree and the file here goes. A difference is a
wire the two ends do not agree on, and it is found before any release: the
waiting file and its test then stay, and the difference is a task of its own.

## What waits

| File | Written for | From meshmaster.dk's | Why it waits |
|---|---|---|---|
| *none* | | | |

## What has waited, and where it went

Each was compared byte for byte with the copied file before it was deleted.
Two had been wrong while they waited and were corrected here to the generated
bytes, before any sync: `HeartbeatReplyConsole.json` said a `pollIntervalS` of 30
where the contract says 15 (task p1.31-88's report), and `DiscoverResultHome.json`
had been guessed under another name and with other hops (task p1.34-99's report).

| Files | Written for | From meshmaster.dk's | Came across |
|---|---|---|---|
| the neighbours result with its count, and the update's five | tasks p1.15-56 and p1.15-61 | its tasks 239 and 244 | 19 November |
| `ClaimRequestLeft`, `JobResultReplyWaiting`, `ClaimRequestHolding`, `ClaimRequestHoldingNothing` | tasks p1.20-69 and p1.20-70 | task p4.47-253 | 4 December (task p1.25-77) |
| `RouteFloodPayload` | task p1.29-86 | task p4.58-282 | 27 December (task p1.39-106, at `9282960`, as is every row below) |
| `HeartbeatConsole`, `AgentHeartbeatConsole`, `ConsoleReply`, `ConsoleAsk`, `HeartbeatReplyConsole`, `ConsoleResult` | task p1.31-88 | task p4.63-291 | |
| `ConsoleLog`, `HeartbeatConsoleLog`, `ConsoleReplyFollow` | task p1.31-89 | task p4.63-293 | |
| `ClaimedJobCloseRegionLoad`, `JobResultReportRegionClosed`, `JobResultReportRegionNone`, `JobResultReportRegionUnanswered`, `RegionLoadReport` | task p1.33-96 | task p4.64-294 | |
| `AgentHeartbeatAccessList`, `ClaimedJobLoginNone`, `JobResultReportLoginNone`, `JobResultReportLoginAfterSilence` | task p1.33-97 | task p4.64-296 | |
| `DiscoverResultHome`, `ClaimedJobPathHome`, `JobResultReportPaths`, `JobAir` | tasks p1.34-98 and p1.34-99 | task p4.65-297 | |
| `ClaimedJobFirmwareLevel` | task p1.36-103 | task p4.66-301 | |
| `JobResultReportFirmwareLevel` | task p1.37-104 | task p4.67-303 | |

Two of them are shapes this firmware does not meet on the wire from a server and
an agent of today, and what each is for is in the copied tree's own story:
`JobResultReportLoginAfterSilence.json` is what an *older agent* sends
(`docs/library.md` §3.11), and `ClaimedJobPathHome.json` is a claim this
firmware reads and meshmaster.dk writes in none.

## Adding one

1. Write the file here, from the one line the task carries, with the single
   trailing newline every fixture of the copied tree has. Do not touch
   `tests/fixtures/contracts/` and do not run a sync.
2. Add its line to `kWaiting` in
   [`test/test_contract_fixtures/test_contract_fixtures.cpp`](../../../test/test_contract_fixtures/test_contract_fixtures.cpp),
   beside the bytes themselves — a file here that no test holds to its task's
   line fails the build, and so does one that is already in the copied tree.
3. Add a row to *What waits* above, and name the task on both sides and the reason.
4. Read it in the tests exactly as a copied fixture is read, from
   `AHEAD_FIXTURES_DIR` (`platformio.ini`, `[env:native]`).
5. Put the sync, the byte-for-byte comparison and the deletion into the pile's
   `FOLLOWUPS.md`, tagged for the next pile.

A file here whose envelope **nests** — one fixture carried verbatim inside
another, as the copied tree's pairs are — says so in its row and is held to it by
the same suite.

[`docs/upstream.md`](../../../docs/upstream.md) is the page: there first, here
second, and the sync's copy is the one that holds.
