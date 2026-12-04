# 80 — The advert says two bytes

**Depends on:** —
**Spec:** `src/observer/Advert.cpp` (`buildAdvert` ~L93–135; the header and `path_len` ~L101–104) and `Advert.h`; `src/mesh/AgentMesh.h` (`kFloodPathHashSize` ~L198–212, and how a `path_len` byte is made ~L328) and `AgentMesh.cpp` (~L263, ~L416–424); `lib/agent-core/include/agent/IMesh.h` (`floodPathHashSize` ~L194); `src/observer/Observer.cpp` (where the advert's fields are filled); `test/test_observer` (`Advert.TheBytesAreTheAdvertMeshCoreWouldHaveBuilt` ~L955; `fixtures/packet-tx-advert.fixture`); `docs/observer.md` (the advert's row); `docs/upstream.md` (the row for the port, ~L69); `tasks/phase-1.24/reports/76.md` (*the frame is a flood advert: header `0x11`, path hash size 1, no hops*). MeshCore at the pin: `src/Mesh.cpp` (`sendFlood`), `src/Packet.cpp` (`writeTo`, `calculatePacketHash` ~L41–50). Read only, in `meshmaster.dk`: `spec/DECISIONS.md` D-33.
**Size:** one short session.
**Model:** claude-opus-5

## Goal

Thomas, 3 October 2026: *always use >= 2-byte hashes; if there is something where this
can be considered, always go for at least 2 byte.* That is meshmaster.dk's D-33, and
every flood this board sends states two bytes (`kFloodPathHashSize`).

The advert of task 76 is never sent on the radio, but it is a frame all the same, and
its second byte says how wide its path's hashes are. 76 wrote `0x00`: no hops, at a
width of one, which is MeshCore's default and not this board's choice. meshview.dk
reads a node's width off its advert, so the first board with a position is listed there
as a one-byte node: Thomas, 4 December, *does exit-nodes use 1-byte hashes?*

## Deliverables

1. **The advert's `path_len` states the width this board's floods use,** and no hops:
   the byte a flood advert of a two-byte node leaves its radio with. The number comes
   from where the floods take theirs, not from a second literal; `src/observer/` still
   compiles on the host.
2. **The fixture and the tests move with it,** and say why: `packet-tx-advert.fixture`'s
   `raw`, and the test that reads the bytes back. Say in the report whether the packet's
   hash moves (`calculatePacketHash` at the pin) and what else of the message does.
3. **Anything else this firmware writes with a width of its own choosing** and not from
   that constant: found by a search the report shows. A received frame's bytes are not
   this board's choice and stay as heard.
4. **The words:** `docs/observer.md` (the advert's row says two bytes and why),
   `docs/upstream.md` (the port's row), a line in `release-notes/unreleased/80.md`.

## Acceptance criteria

- [ ] The published advert's second byte states a path-hash width of two and no hops, and it is the floods' own constant that says so (the test's name).
- [ ] The fixture is the message a board with a position now publishes, and every other fixture is unedited.
- [ ] The report shows the search of deliverable 3 and what it found.
- [ ] `pio test -e native` green, both boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

The advert's interval. An advert on the air. What meshview.dk does with the byte: that
is read after the release.
