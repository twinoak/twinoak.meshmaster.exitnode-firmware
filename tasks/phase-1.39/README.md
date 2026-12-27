# Phase 1.39 — a read of one key, a clock from the network, a fetch that moves

Written on 27 December. meshmaster.dk's half of task 107 is its pile 4.74 (task 337).
Neither waits for the other.

**What was asked.** Thomas, 27 December, of what the reviews had found and left: *"I'd
like to modify the existing pile and inklude everything you've found and let it run
through the night....also in the other repos if we have any there..."*.

**What had been found, and left.**

- **Twenty-five fixtures wait** in `tests/fixtures/contracts-ahead/`, written from a
  contract's words or copied from a branch while meshmaster.dk's side had not landed.
  Every one of those tasks has landed there since. Nobody has compared.
- **A read of one key is three lines** (meshmaster.dk's task 314, 23 December): `get
  <key>`, then `ver`, then `board`, and a line that is not answered ends the read.
- **`clock.sync` asks whether the board has a time**, where it should ask whether the
  time came off the network (open since pile 1.27).
- **A fetch that stops part-way through every range is refused** although it moves (two
  V3 boards, 19 December), and its refusal does not say why the ranges stopped.

**Chosen by me, his to change before the run:**

- **107:** the claim says `facts: false`; no heartbeat says whether an agent knows it.
- **108:** a board whose clock was kept across a reset sets no repeater's clock until its
  own time has come off the network.
- **109:** the rule for the bound is the session's to state, between two fences: a fetch
  always ends, and a request that brought nothing costs what it costs today.

**Left out:** a board that restarts itself before it fetches again (until a refusal's own
words say memory, which 109 makes readable); a `set` once or three times, which is
Thomas's to decide; the release workflow and the RAM rail; the two contributors' pull
requests that are open, which nobody has read yet.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 106 | [the-fixtures-that-wait-come-across](106-the-fixtures-that-wait-come-across.md) | — | the copied contract at meshmaster.dk's `master`, and nothing waiting that is the same bytes there |
| 107 | [a-read-of-one-key-is-one-packet](107-a-read-of-one-key-is-one-packet.md) | 106 | a `config.read` claimed with `facts: false` asks its keys and no `ver`, no `board` |
| 108 | [a-repeaters-clock-is-set-from-the-networks-time](108-a-repeaters-clock-is-set-from-the-networks-time.md) | — | `clock.sync` only from a time that came off the network |
| 109 | [a-fetch-that-moves-is-not-refused](109-a-fetch-that-moves-is-not-refused.md) | — | a bound that counts what made no progress, and a refusal that says why the ranges stopped |

```powershell
.\tasks\run-all.ps1 -Phase '1.39'
```

## Before the run (Thomas)

- Nothing. The release's own pull request of v0.7.20 is merged (read on 24 December).
  Two contributors' pull requests are open and are not in this pile's way.
- To know: meshmaster.dk's drivers run beside it tonight. Task 106 reads that clone and
  writes nothing there.

## Models

- **`claude-fable-5-2`**: 107 (what a board sends), 108 (when a board may set another's
  clock), 109 (what a board does with an update).
- **`claude-opus-5-6`**: 106.

## Afterwards (Thomas)

- A release, its own pull request merged at once, and each board's update started by a
  person.
- 107 does nothing until meshmaster.dk's task 337 is released, and the other way round.

## Follow-ups

`FOLLOWUPS.md`.
