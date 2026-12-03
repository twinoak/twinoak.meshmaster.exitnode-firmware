# Phase 1.24 — a position for the observer

Written on 3 December.

**What happened.** meshview.dk asked the owner of an exit node to give his observer a
position. It cannot be done today: the observer's `status` message carries none, an exit
node never sends an advert, and its console has no `lat` and no `lon`.

**What was read on meshview.dk the same day** (the site's own API, reading only):

- An observer's position there is the node record of the same public key, and a node
  record is filled from that node's advert. The four exit-node observers have no role and
  no position: no node record exists for them.
- The site takes an advert that only its sender published: direction `tx`, an empty
  path, one observation, a valid signature. Such an advert is among its node's recent
  adverts and moves the node's *last seen*.

**What this pile builds.** 76: `set lat` and `set lon` on the console, and the node's own
signed advert published to its brokers. Nothing is sent on the radio.

**Thomas's choices, 3 December:** brokers only, no advert on the air. He asked what the
interval would be and was answered 12 hours.

**Chosen by me, his to change before the run:**

- **Every 12 hours, as one constant:** the stock firmware's default flood-advert
  interval, which every repeater on that map lives on. Also at each connect and at once
  after a change. No key for it.
- **A companion by role,** which is what an exit node is on the mesh, under the name the
  observer already publishes (`mqtt.origin`).
- **Nothing is published until both keys are set.**
- **The console only, in this pile.** Setting a board from its page in MeshMaster is
  phase 1.25 (decided by Thomas the same evening), and these two keys are then on it.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 76 | [a-position-for-the-observer](76-a-position-for-the-observer.md) | — | `lat` and `lon` on the console, kept to the microdegree; the node's own advert to each connected broker as a `tx` packet at connect, on a change and every 12 hours; nothing on the radio |

```powershell
.\tasks\run-all.ps1 -Phase '1.24'
```

## Models

- **Opus**: 76.

## Afterwards (Thomas)

- **Pull request #87 first** (v0.7.8's notes and the version): approve its run and merge
  it, or the release has the wrong version.
- **Release**, import on meshmaster.dk, update an exit node from its page.
- **`set lat` and `set lon` on that exit node's console, then meshview.dk:** its observer
  has a position. This is the proof of the one thing not proven: that the site *makes* a
  node record from an advert only its sender published.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
