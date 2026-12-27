# 107 — A read of one key is one packet

**Depends on:** 106 (the fixtures' README).
**Spec:** `lib/agent-core/src/JobRunner.cpp` (`runConfigRead` ~L2281–2350: the claim's keys, then `kConfigReadExtras`; a line that is not answered ends the read with what it has); `lib/agent-core/src/ConfigRead.cpp` (~L20) and `include/agent/ConfigRead.h` (~L34: `ver`, `board`); `JobEnvelopes.cpp` (~L416: the claim's `keys`); `Envelopes.cpp` (~L299) and the writer of a read's result; `docs/library.md`; `tests/fixtures/contracts-ahead/README.md`.
**Size:** one session, a short one.
**Model:** claude-fable-5-2

## Goal

MeshMaster reads one setting of a repeater by itself since 23 December. On the air it is
`get <key>`, then `ver`, then `board`: three exchanges, and a read ends at the first line
that is not answered, so all three have to come home for one value. A read of the
regions alone was four. On a weak path three answers in a row are far rarer than one,
and the firmware and the board were known before the read.

## The contract

The same words in meshmaster.dk's task 337 (pile 4.74) and in task 107 of the exit nodes'
firmware (pile 1.39). Either side may be released first.

- **The claim.** The payload of a `config.read` may hold `"facts": false`. Absent, or
  `true`, the read is what it is today: its keys, and after them the two lines `ver` and
  `board`. With `false` the agent asks its keys and nothing after them.
- **The result.** A read made with `"facts": false` says neither: its result holds no
  `firmware` member and no `board` member. A server reads either member, absent or empty,
  as *not asked*, and keeps what it knew.
- **When the server says it.** Only for a read a person asked of one row (that row's keys
  and no others), and only of a repeater whose firmware and board it already holds from
  an earlier read. A whole read never says it: the nightly one, *Read the configuration*,
  a repeater's first read.
- **An agent that does not know the member** ignores it and asks both lines, which costs
  two exchanges and breaks nothing. So no heartbeat says whether an agent knows it, and a
  read's lease and price stay what they are for the three lines.
- **Two fixtures, by these names on both sides:** `ClaimedJobConfigReadNoFacts.json`, a
  claim of a `config.read` whose payload is `{"keys":["name"],"facts":false}`, and
  `JobResultReportConfigReadNoFacts.json`, the report of its result: `values` with that
  one key, and no `firmware` and no `board`. Each side writes them from these words in
  its own fixtures' form; the firmware's wait in `tests/fixtures/contracts-ahead/` until
  a sync compares them with meshmaster.dk's.

## Deliverables

1. **The claim's `facts` is read.** Absent or `true`: today's read, to the line.
2. **With `false` the read is its keys and nothing after them.** The regions keep their
   own two lines.
3. **Its result says neither** `firmware` nor `board`: the members are not written.
4. **The two fixtures**, written from the contract into `tests/fixtures/contracts-ahead/`
   with their line in its README, each read by a test.
5. **Counted, not argued:** a test counts the lines a read puts on the air.
6. **The claim's parse costs no static RAM worth naming**; the figure is in the report.
7. **`docs/library.md` says the member**, and the release's line says it in a user's
   words.

## Acceptance criteria

- [ ] A read of one key claimed with `facts: false` puts one line on the air and its result has no `firmware` and no `board` member (the tests' names).
- [ ] The same claim without the member, and with `true`, puts three (the tests' names).
- [ ] A read of `regions` with `facts: false` puts two (the test's name).
- [ ] A whole read is unchanged, line for line (the test's name).
- [ ] The two fixtures are read by tests.
- [ ] `pio test -e native` green, every board builds, the frame rail, the RAM rail (`tools/check-ram.py`) and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

- The Walter's firmware, which takes this with its next sync of the library.
- Which keys a whole read asks: that list is the server's.
