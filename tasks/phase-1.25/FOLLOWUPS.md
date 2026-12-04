# Phase 1.25 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[later] The Walter's provider:** its own keys through 77's interface, a pile in
  its repository. `wake.interval` set from the server meets meshmaster.dk's D-55; Thomas
  to say which gives way.
- [x] **[78] The two routes are the uplink's, and `AgentClient` has neither.**
  `IUplink::postSettingsReport` and `postSettingsResult` have bodies that answer
  false, so nothing of 77 reaches the air until this firmware's own client makes
  the calls - `POST /agent/v1/settings/report` and
  `POST /agent/v1/settings/{id}/result`, beside `postUpdateResult` in
  `src/agent/AgentClient.cpp`, with the 400 and the 404 read off the status.
- [x] **[78] The heartbeat's reply buffer is 2 kB.** `AgentClient::postHeartbeat`
  reads a reply into `kBodyCap` (2 048) bytes, and an ask of many keys at the
  contract's longest value is larger than that: a reply that does not fit is a
  heartbeat that failed. 78 sizes the buffer from the asks its own table can be
  sent, and `mm::SettingsAskKeys::kTextCap` (2 048) is what the library can carry
  of one.
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**

## The review of 77 and 78 (4 December)

Both merged on 4 December (#90, #91; master 7db17d7). Read: the two reports whole; the
table's classes in `Keys.cpp`. Not read: the library's loop, `Reported.cpp`, the tests.

- **The two `[78]` items above are done in 78** and ticked: `AgentClient` makes the two
  calls, and the heartbeat's reply buffer is its own, 6 144 bytes, sized from the asks
  this table can be sent.
- [x] **[none] 77 is as asked.** The library carries the four shapes and knows no word
  of them; an ask's store is wiped the moment the provider has had it; a consumer with
  no provider sends what it sent.
- [x] **[none] 78 is as asked.** Three classes, and the four console keys are
  `KeyClass::Console`; the revision is a hash of the report, so it needs no store and
  setting a password again does not move it; a number's bound is reported as the
  shortest decimal that reads back the same (7.8, not 7.800000190734863).
- [ ] **[after the release] 78 costs 16.9 kB of RAM on both boards.** By the report's
  arithmetic a V3 with both broker slots up dips to about 38 000 bytes free at a
  handshake, against a floor of 16 384; nothing has measured it. The first board to
  take 0.7.9 should be one of Thomas's own with both slots up: `status`, `get
  mqtt.status`, and no slot left at *waiting-for-heap*.
- [ ] **[after the release] The bench list** of `docs/field.md` §10: nothing of this has
  been on the wire.
- [ ] **[later] An ask over 2 048 bytes of names and values is refused whole,** with a
  sentence that says to ask for fewer keys. A plausible ask of every key is 1 431.
- [ ] **[79] The notes of these two piles are under `## v0.7.8` in `CHANGELOG.md`,** and
  `docs/library.md` says 0.7.8 twice: pull request #87 was open while they merged. Phase
  1.26.
