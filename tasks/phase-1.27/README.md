# Phase 1.27 — the advert says two bytes

Written on 4 December.

**What happened.** Risskov's advert reached meshview.dk on 4 December, which was the
proof that brokers alone give an observer a position. Thomas then asked: *does
exit-nodes use 1-byte hashes?* On the air they do not: every flood goes out at
`kFloodPathHashSize`, two bytes, by meshmaster.dk's D-33 (*at least two bytes, wherever
MeshMaster chooses*). But the advert task 76 publishes is written with a `path_len` of
`0x00`, *a path of no hops with a hash size of one*, and the site reads a node's width
off its advert: Risskov's record there says `hash_size` 1.

76's report said *path hash size 1* in so many words, and my review did not set it
against D-33.

**What this pile builds.** 80: the advert states the width the board's floods use.

**Chosen by me, his to change before the run:**

- **The advert stays every 12 hours.** The stock default is 47; Thomas has not said to
  change it.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 80 | [the-advert-says-two-bytes](80-the-advert-says-two-bytes.md) | — | the published advert's `path_len` states the floods' own width, from one constant; the fixture and the port's row moved with it |

```powershell
.\tasks\run-all.ps1 -Phase '1.27'
```

## Models

- **Opus**: 80.

## Afterwards (Thomas)

- **Release** (0.7.10), and merge the pull request it opens before the next pile runs.
- **Import, update Risskov,** and within twelve hours (or at once after a `set lat`)
  meshview.dk's record of it says two bytes.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
