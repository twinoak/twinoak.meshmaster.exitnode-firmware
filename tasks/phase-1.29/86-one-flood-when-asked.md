# 86 — One flood, when asked

**Depends on:** —
**Spec:** `lib/agent-core/src/JobRunner.cpp` (`runDiscover` ~L1414–1490 and the note above it; `loginOnce` ~L412–450; `learned` ~L1381–1412; the dispatch by type ~L2142; `scopeTheNextSend` ~L2685; the path a job starts with ~L2120–2132), `lib/agent-core/src/JobEnvelopes.cpp` (the types this board says it carries ~L32; a type's own rules ~L89; the payloads that say something ~L328–402), `lib/agent-core/include/agent/JobEnvelopes.h` (`ClaimedJob`), `FloodScope.h` (`floodModeFor`, `FloodPolicy`, what a count is), `IMesh.h` (the flood scope ~L171–185: `floodScope`, `setFloodMode`), `Sessions.h`, `JobResults.h` (a discover's result); `src/mesh/TransportScope.h` (`isFloodScopeValue` ~L50, `floodScopeBareName` ~L53, `floodScopeKey` ~L57, `transportCodeFor` ~L67), `src/mesh/AgentMesh.cpp` (`setFloodScope` ~L379–398; the codes of a send ~L415–425) and `AgentMesh.h` (~L93); `test/test_runner`, `test/test_flood_scope`, `test/test_envelopes`, `test/test_claim`, `test/test_contract_fixtures`; `docs/library.md`, `docs/console.md`; **meshmaster.dk, read only:** `tasks/phase-4.58/282-a-flood-that-is-asked-for.md` (the same contract) and, once that task is merged, `tests/fixtures/contracts/RouteFloodPayload.json`.
**Size:** one session.
**Model:** claude-opus-5

## Goal

A route survey (meshmaster.dk's pile 4.58) asks an exit node, once an hour for a day, which
way a flood gets to a repeater. Nothing this board has answers exactly that. A `discover`
tries the claim's path first, and on 9 December the one through Sunds never flooded,
because that try was answered. When a discover does flood it sends a second flood of
another shape, unscoped.

So: one job type that is one flooded login and nothing else, in a scope the server may
name for that one send.

## The contract

meshmaster.dk's task 282 has the same text.

```
Type      route.flood
          One flooded login to the repeater and nothing else on the air: no try along a
          path, no second flood, no path-discovery request. Class acl or guest, as the
          claim says. One attempt.

Claim     carries no path, whatever the pair has.

Payload   RouteFloodPayload.json
{ "scope": "dk-jylland" }

  scope   optional. A region's name, as an exit node's own `flood.scope` may be one;
          never `*`.
          Absent: the flood goes out in the exit node's own scope, as it is set.
          Present: this one flood goes out in that region's scope. Every flood after it
          goes out in the exit node's own, as before.

Result    a discover's (DiscoverResult.json)
{ "path": { "hops": ["8623", "8626"], "source": "login", "learnedAt": "2026-12-09T14:45:11Z" },
  "loggedInAs": "guest" }

  path    the route the request reached the repeater by, as its reply said.

  Outcome ok when the login was answered; unreachable when nothing came back;
          unsupported when the exit node cannot send in the scope named; the rest as a
          discover's.

  The exit node keeps nothing of it. The session the login opened is dropped, and so is
  one it held for that repeater. No path it holds for the repeater is replaced. The flood
  is in none of the heartbeat's three flood counts.
```

## Deliverables

1. **The type,** in the list this board tells the server, in the library, so that every
   firmware built on the library has it.
2. **One flooded login.** With the material a discover would log in with at the claim's
   class. The mesh holds no path for the repeater when it is sent, whatever the claim or
   an earlier job left: a claim of this type that does carry a path is flooded all the
   same, and the log says the path was ignored. Not answered is the end of the job: no
   second login, no path-discovery request.
3. **The scope.**
   - None in the payload: the flood goes out as this board's first flood of a transaction
     does, in its own scope.
   - One in the payload: that region's transport key for this one send, through one seam
     on the mesh that takes a name for the next flood and forgets it when the send is
     over, sent or not. `flood.scope`, the stored setting and what `get flood.scope` and
     the heartbeat say are untouched.
   - A name that is not a region's (`*`, empty, a character a region's name cannot have),
     or a mesh that cannot send in a named scope at all (the seam's default, which is what
     a firmware built on the library has until it implements it): `unsupported`, a line
     in the log, nothing on the air.
4. **Never unscoped.** `flood.unscoped` has nothing to say here: there is no second
   flood.
5. **The result** is a discover's, by the code that writes a discover's: the route the
   reply said, and the tier the login was answered at.
6. **Nothing is kept.** The session this login opened is dropped; a session held for the
   repeater before it is dropped; the next job starts from its own claim. Say in the
   report what the next job for that repeater then sends, in order: it should be the way
   back, then a login along the claim's path.
7. **Nothing is counted.** The three flood counts on `status` and in the heartbeat are as
   they were. Say in the report where a transaction is opened today and how this one
   stays out of it.
8. **The log** says, in the words the other handlers use: flooded login, the scope it
   went out in, answered or not and how the reply came, the route.
9. **The fixtures.** The payload's, with a scope and without; the result's is a
   discover's and is there. A claim of this type with no path, and one with a path.
10. **The words.** `docs/library.md` (the type), `docs/console.md` only if a line of
    `status` moved, and it should not have. One line in
    `release-notes/unreleased/86.md`.

## Acceptance criteria

- [ ] An answered `route.flood` puts exactly one login on the air, flooded, and reports the reply's route as a discover does (the tests' names).
- [ ] An unanswered one puts exactly one login on the air and ends `unreachable`; no path-discovery request is sent, with `flood.unscoped` at `retry` and at `never` (tests).
- [ ] With `"scope":"dk-jylland"` the login carries the transport code of `dk-jylland` for its payload, and a flood sent by the next job carries the board's own (tests, by the example payload of `TransportScope.h`).
- [ ] With no scope the login carries the board's own scope's code (test).
- [ ] `"scope":"*"`, `"scope":""`, and a named scope given to a mesh without the seam: `unsupported`, and the fake mesh saw no send (tests).
- [ ] A claim of this type that carries a path is flooded, and the log says so (test).
- [ ] A session held for the repeater before the job is gone after it, answered or not; the job after it logs in again (tests).
- [ ] The three flood counts are equal before and after, answered or not (test).
- [ ] The heartbeat's job types have `route.flood`; every other byte of the heartbeat's fixtures is unedited.
- [ ] `get flood.scope` prints the same line before and after a scoped `route.flood` (test).
- [ ] `pio test -e native` green, every board builds, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

A trace: it follows the claim's path already. A `discover`: it does what it did. The way
back straight after a discover's flooded login (this pile's follow-ups). Asking a
repeater which regions it carries. Anything on meshmaster.dk.
