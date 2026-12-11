# Phase 1.29 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[next] The waiting fixture comes across.** `RouteFloodPayload.json` was written into
  `tests/fixtures/contracts-ahead/` from task 86's own contract line, because meshmaster.dk's
  task p4.58-282 had not landed. When it has: `tools/sync-fixtures.ps1 -Commit master`, compare
  the copied file with the waiting one **byte for byte**, point `test_claim` at the copied tree
  and delete the waiting file and its `kWaiting` line.
- [ ] **[next] The heartbeat's fixtures gain the fourteenth type.** The copied heartbeat
  fixtures carry thirteen job types, because `JobTypes.All` has not moved on the server yet, so
  `test_envelopes` compares against the fixture's bytes **with `"route.flood"` appended to
  `jobTypes` and nothing else touched** (`heartbeatFixture`). The same sync brings the real
  files: then that helper goes and the comparison is the file again.
- [ ] **[the server] The survey itself** is meshmaster.dk's pile 4.58. A board on this
  release lists `route.flood`; the server asks no other board for one.
- [ ] **[later] The way back straight after a flooded login.** A flooded login makes a
  repeater forget its way back to this board, and its next reply floods: about 180
  observations each on meshview.dk on 9 December. `route.flood` sidesteps it by keeping no
  session. A `discover` does not: it tells the way back only once a reply has come
  flooded. Offered to Thomas that day; not asked for.
- [ ] **[later] The way back before a first login does nothing:** a repeater cannot read
  a path packet from a client it does not know yet. It costs one packet through every
  relay each time.
- [ ] **[later] What the scope sweep learned could go to the server.** The board asks
  every repeater it hears at zero hops for its regions and reports to the brokers. The
  server's survey form says what is known about a named scope from config reads alone.
- [ ] **[later] The Walter and the repeater firmware** take the library's new type at
  their next upstream sync. A unit that sleeps is not taken by a survey.
- [x] **[next] Tasks 81 to 85 are not reviewed** (phase 1.28). Reviewed on 9 December
  (that phase's follow-ups); merged, not released.

## Review of 86 (11 December, from the report; the code was not read)

As asked. Merged (#102) and in 0.7.11 and 0.7.12. No board in the field runs either yet,
so no exit node floods on request.

- **Three deviations, all for the same reason:** the contract fixtures are copies of
  meshmaster.dk's, hash-pinned, and the server's half had not landed. The heartbeat
  fixtures are not edited (`test_envelopes` appends the fourteenth type to what it reads);
  one waiting payload file in `contracts-ahead/`, with a scope; no claim fixture per type.
- `unsupported` is decided before anything is sent, and a name no region has is the same
  answer as a mesh that cannot scope. `FloodPolicy::sent()` and `answered()` now return at
  depth 0, so a flood outside a transaction is in none of the counts by construction. An
  unanswered flood says `failedAt: login`. The ACL restore stays for this type.
- `kFloodScopeNameCap` is 30, MeshCore's `RegionEntry::name`, held to it by a
  `static_assert`: a bump that widens the field breaks the build.
- **The two `[next]` items above do not come by themselves.** meshmaster.dk's 282 and 283
  kept `route.flood` out of the contract heartbeat sample *until a board sends the word*.
  So the sync brings the payload files (282 wrote two: with a scope and without) and not
  a heartbeat with the type. The move is meshmaster.dk's first; phase 4.58's follow-ups
  say so.
