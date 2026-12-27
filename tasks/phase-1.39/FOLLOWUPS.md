# Phase 1.39 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[later] A board that cannot fetch restarts itself before it tries again**, at a
  person's press and once. Left out of 109 until a refusal's own words say memory.
- [ ] **[his to decide] A `set` once or three times** (105's report).
- [ ] **[later] The release workflow does not run the RAM rail.**
- [ ] **[next, the Walter's firmware] It takes 107 and 108 with its next sync of the
  library.**
- [ ] **[next pile, after meshmaster.dk's task 337 has landed] The two fixtures of 107
  come across**: `tools/sync-fixtures.ps1 -Set contracts -Commit master`, then
  `ClaimedJobConfigReadNoFacts.json` and `JobResultReportConfigReadNoFacts.json` are
  compared byte for byte with the two in `tests/fixtures/contracts-ahead/`. They were
  written from the contract's words and not from a line, so a difference in a sample
  value (the claim's class, the report's `clientId`, `transactions` or `log`) is
  expected and is settled by taking meshmaster.dk's bytes; a difference in the claim's
  `payload` or in the report's `data` is a wire the two ends disagree on, and a task.
  Then the four tests that read them are pointed at the copied tree and the waiting
  files and their `kWaiting` lines go (the fixtures' README says which bytes were this
  side's choice).
- [ ] **[mine] The two contributors' pull requests that are open** (the observer's restart
  after ten minutes with every slot down; the M7's no-CRC header flag) are not read.
