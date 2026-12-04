# Phase 1.25 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[later] The Walter's provider:** its own keys through 77's interface, a pile in
  its repository. `wake.interval` set from the server meets meshmaster.dk's D-55; Thomas
  to say which gives way.
- [ ] **[78] The two routes are the uplink's, and `AgentClient` has neither.**
  `IUplink::postSettingsReport` and `postSettingsResult` have bodies that answer
  false, so nothing of 77 reaches the air until this firmware's own client makes
  the calls - `POST /agent/v1/settings/report` and
  `POST /agent/v1/settings/{id}/result`, beside `postUpdateResult` in
  `src/agent/AgentClient.cpp`, with the 400 and the 404 read off the status.
- [ ] **[78] The heartbeat's reply buffer is 2 kB.** `AgentClient::postHeartbeat`
  reads a reply into `kBodyCap` (2 048) bytes, and an ask of many keys at the
  contract's longest value is larger than that: a reply that does not fit is a
  heartbeat that failed. 78 sizes the buffer from the asks its own table can be
  sent, and `mm::SettingsAskKeys::kTextCap` (2 048) is what the library can carry
  of one.
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**
