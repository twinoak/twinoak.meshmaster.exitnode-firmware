# Phase 1.24 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [x] **[Thomas] Pull request #87 is open** (v0.7.8's notes and the version): `VERSION`
  on `master` is the version already released. Before the next release.
  *Merged on 4 December (122d85f): its `ci` run approved and green, merged in Thomas's
  browser at his word. `VERSION` on `master` is 0.7.9.*
- [ ] **[after the release] The proof on meshview.dk:** an exit node with `lat` and `lon`
  set has a node record and its observer a position. Not proven before: the three nodes
  seen fed by such an advert had records already.
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**
- [ ] **[later] meshmapper.net was not looked at:** whether it reads an observer's
  position the same way.
- [x] **[none] An exit node's settings on its page in MeshMaster** (asked on 3
  December). *Decided by Thomas the same evening: MeshMaster may set a board; WiFi, the
  server's address and the token stay the console's; secrets are write-only. Written as
  phase 1.25 here and meshmaster.dk's phase 4.52.*

## The review of 76 (4 December)

Merged on 3 December (#89). Read: the report whole. Not read: the code, the tests.

- [x] **[none] 76 is as asked,** with two deviations that are right:
  - **the advert's bytes are a cited port** and not a call into `createAdvert`: it is
    held on the host, the signature is verified with MeshCore's own `ed25519`, and no
    packet is borrowed from the pool. It also found that `AdvertDataBuilder` cuts where
    it should round: 56.162939 would have gone out as 56.162938.
  - **12 hours is not the stock flood-advert default.** At the pin that is 47 hours
    (`examples/simple_repeater/MyMesh.cpp:905`). My README said otherwise, and so did my
    answer to Thomas on 3 December. The constant is 12 hours because he was answered 12.
- [x] **[none] `lat` and `lon` are a kind of their own,** kept as six decimals: a 32-bit
  float would have printed 56.162937 for 56.162939, two metres away.
- [ ] **[Thomas to decide] 12 hours or the stock 47.** Nothing on the air either way; a
  constant in `src/observer/Connection.h`.
- [ ] **[later] `Dialect.h`'s line numbers for the `packets` message do not match the
  pinned commit** (pile 1.7's citations: `MQTTPayloadBuilder.cpp:259-345` is `:107-193`
  there). 76 corrected the lines it used.
