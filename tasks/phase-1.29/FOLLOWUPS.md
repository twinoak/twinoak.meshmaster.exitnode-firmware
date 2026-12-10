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
