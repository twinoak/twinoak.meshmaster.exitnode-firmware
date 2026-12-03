# 76 — A position for the observer

**Depends on:** —
**Spec:** `docs/observer.md` (*The lines to type*, *What is published, and to whom*, *Privacy, in one place*); `src/observer/Dialect.h` (the packet message and its `direction` ~L9–29, `PacketFields` ~L90) and `Dialect.cpp` (`"rx"` ~L143); `src/observer/Observer.h` (`begin` ~L73, `reconfigure` ~L77, `loop` ~L90) and `Observer.cpp` (`onRxFrame` ~L205–224); `src/observer/Connection.h` (the `status` at connect ~L46, `kStatusIntervalMs` ~L214); `src/settings/Keys.h` (`ValueKind` ~L35) and `Keys.cpp` (`radio.freq` ~L39, `mqtt.origin` ~L64); `src/console/Parser.cpp`; `src/mesh/AgentMesh.h` (the mesh in companion role: hears adverts, forwards nothing); `docs/console.md` (the keys ~L58–80); `test/test_observer`, `test/test_console_parser`. MeshCore at this repository's pin: `src/helpers/AdvertDataHelpers.h` (`AdvertDataBuilder`, `ADV_TYPE_CHAT`), `src/Mesh.h` (`createAdvert`), `src/MeshCore.h` (`MAX_ADVERT_DATA_SIZE`). The observer firmware at the commit `Dialect.h` names (d664d89d): `mqtt.tx` and what a `tx` packet message carries.
**Size:** one session.
**Model:** claude-opus-5

## Goal

meshview.dk asked the owner of an exit node to give his observer a position (Thomas, 3
December). Read the same day, on the site's own API:

- **An observer's position is its node's.** The observer's `lat`, `lon` and role are
  those of the node record with the same public key, and a node record is filled from
  that node's advert. The `status` message carries no position, here or in the observer
  firmware.
- **The four exit-node observers have no role and no position.** An exit node never
  sends an advert, so no node record exists; and its console has no `lat` and no `lon`.
- **An advert only its sender published is taken:** direction `tx`, an empty path, one
  observation, a valid signature. It is among its node's recent adverts and moves the
  node's *last seen*. On the observer firmware that is `mqtt.tx advert`, the default.

So an exit node publishes an advert of its own to its brokers. **Thomas's choice: to the
brokers only, never on the radio.**

## Deliverables

1. **Two keys, `lat` and `lon`,** by the observer firmware's names: `set lat <degrees>`,
   `set lon <degrees>`, -90..90 and -180..180, six decimals. Kept as whole microdegrees,
   which is what an advert carries, and printed back to six decimals as typed; not as a
   32-bit float (`ValueKind::Float` is one: the report says what `get lat` prints for
   56.162939 either way). Unset by default, unset again the way every key of this
   console is, and forgotten by `erase confirm`.
2. **The advert is MeshCore's own** (`createAdvert` with `AdvertDataBuilder`), signed
   with the node's identity: a companion (`ADV_TYPE_CHAT`), the name the observer
   publishes under (`mqtt.origin` or its fallback), the position, the clock's time. Built
   anew each time, so its timestamp moves. With a position the advert has room for fewer
   bytes of name than `mqtt.origin` allows: cut at a whole character, and the docs say
   how many.
3. **Published as the observer firmware publishes its own advert:** a `packets` message
   with direction `tx`. Read at the pin what such a message carries and leaves out (SNR,
   RSSI, score, path, route) and cite file and line as `Dialect.h` does. A fixture from
   that source beside the others in `test/test_observer`.
4. **Never to the radio.** The packet is built, written out and released; nothing hands
   it to the dispatcher and the airtime gate is not asked. A test holds it: with a
   position set and both slots up, what the radio is given to send is what it was.
5. **When:** only while both keys are set, and to each connected slot: after the
   `status` at each connect, at once after `lat`, `lon` or `mqtt.origin` changes, and
   every 12 hours (one constant, the stock `flood.advert.interval` default; no key). With
   either key unset there is no advert and every message is byte for byte today's.
6. **What the console shows:** `get mqtt.status` says the position being published and
   when the advert last went, or that none is set. The heartbeat's observer state is a
   contract and gains nothing.
7. **Host tests:** the advert's bytes read back (type, name, `lat` and `lon` to the
   microdegree for 56.162939 / 10.203921, a negative pair and the four limits) and its
   signature verified with the node's public key; the message against the fixture;
   nothing with one key unset; at connect, on a change and at 12 hours of the fake clock
   and not before; `set lat 91` and `set lon 181` refused; what `get lat` prints; a name
   too long for the advert.
8. **The words:** `docs/observer.md` (the two lines among *The lines to type*; a row in
   *What is published*; *Privacy*: a position goes to the brokers only when its owner
   types one, and nothing of it is sent on the radio), `docs/console.md` (the two keys),
   and a line in `release-notes/unreleased/76.md`.

## Acceptance criteria

- [ ] With `lat` and `lon` set, each connected slot is sent the node's own advert as a `packets` message with direction `tx`, and the advert reads back as the position typed, to the microdegree, with a valid signature (the tests' names).
- [ ] Nothing is handed to the radio for it (the test's name).
- [ ] With either key unset nothing is published that is not published today (the existing fixtures, unedited).
- [ ] The advert goes at connect, on a change and every 12 hours (the tests' names).
- [ ] The `tx` message is cited to the observer firmware's source by file and line and held by a fixture.
- [ ] `get lat` prints 56.162939 for 56.162939 (the test's name).
- [ ] `pio test -e native` green, both boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

An advert on the air. Setting the position from MeshMaster (phase 1.25). The library and the Walter: the observer is this repository's `src/observer`.
The heartbeat's contract. meshmapper.net's reading of a position: only meshview.dk's was
looked at.
