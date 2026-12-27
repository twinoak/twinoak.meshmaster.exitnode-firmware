# 109 — A fetch that moves is not refused

**Depends on:** —
**Spec:** `src/update/Fetch.cpp` (the bound, ~L427–436: `ranges * kFileRequestsPerRange + tries`; a request that stopped part-way and is asked on from where it stopped, ~L543 and ~L559; `spentTheRequests` ~L675–680 and its refusal, *cost N request(s) for M range(s), which is all one file gets*); `src/update/UpdateRecord.h` (a journal note's 96 characters); `docs/release.md` and `docs/field.md` where they speak of an update; `tasks/phase-1.35/FOLLOWUPS.md` (*Found on a board, 19 December*, ~L44–70).
**Size:** one session.
**Model:** claude-fable-5-2

## Goal

On 19 December two V3 boards on 0.7.13 refused 0.7.17, twice each: *cost 53 request(s)
for 25 range(s), which is all one file*. Nearly every request had stopped part-way
through its 64 kB and been asked on from where it stopped. The bound counts such a
request as hard as one that brings nothing, so a fetch that was moving ran out of
requests. One board took the update after a power cycle; somebody drove to the other.
And the refusal said what the fetch had cost and not why its ranges stopped, so the
cause, memory by every sign, was never read from afar.

## Deliverables

1. **The bound counts what made no progress.** A request that brought bytes does not cost
   what one that brought none costs. The report states the rule and its arithmetic for a
   file of today's size: the most requests, the longest time, and why it always ends.
2. **A request that brought nothing costs what it costs today.**
3. **The refusal for a spent bound carries the last stop's own words** (*client …, tls …,
   block …, no memory*), inside the journal note's length. What does not fit is cut at
   the end and the report says how.
4. **The journal shows a fetch that crawls**: how far it is, not a line a request.
5. **How long the observer's slots are down for a fetch at its worst** is in the report,
   before and after.
6. **`docs/field.md` says what a person sees** and what to do at such a refusal.

## Acceptance criteria

- [ ] The trace of 19 December, 25 ranges each arriving in pieces, completes (the test's name).
- [ ] A server that brings nothing is refused at the count it is refused at today (the test's name).
- [ ] The worst case the rule allows ends, in the requests and the time the report says (the test's name).
- [ ] A refusal for a spent bound holds the last stop's words and fits a journal note (the test's name).
- [ ] `pio test -e native` green, every board builds, the frame rail, the RAM rail (`tools/check-ram.py`) and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

- A board that restarts itself before it fetches. The TLS buffers. The server.
