# Phase 1.30 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[Thomas, with the board] The M7 stores a token and keeps its identity** on the
  release after 87. Until then the cause is a reading.
- [ ] **[after that] The rest of the sheet** (`docs/field.md` §11): a packet sent, a
  heartbeat, the brokers, the cable pulled, PoE alone, an update. Phase 1.28's follow-ups
  have what was read on 10 December.
- [ ] **[Thomas] The person with an M7 waits for that release:** 0.7.11's image for the
  board cannot be provisioned.
- [x] **[next] Task 86 is not reviewed** (phase 1.29). Reviewed on 11 December (that
  phase's follow-ups); merged, released in 0.7.11.

## Review of 87 (11 December, from the report; the code was not read)

As asked. Stopped on purpose at 01:02 CET because 0.7.11's own pull request (#103) was
still open and the release's guard failed every branch; Thomas merged #103 and then this
one (#104, f772df4). Released as **0.7.12**. Not yet seen on a board.

- **The cause, read with file and line in the pinned ESP-IDF 4.4.7 and core 2.0.17.**
  In 0.7.11 the flash driver was set up at 80 MHz with divider 1. The core's
  `psramInit()` then started the octal PSRAM, which raised the clock the flash shares to
  160 MHz. From there every `esp_flash_read` ran at 160 MHz against a part made for 80,
  and returned `ESP_OK` and wrong bytes. Code kept running because it is fetched through
  the cache on the other SPI bus, which was set right. With `SPIRAM_BOOT_INIT` the PSRAM
  starts before the driver is set up, and the driver takes divider 2. It explains every
  line Thomas sent, and why the V4, which has PSRAM too, is untouched.
- **The core's two builds differ on four keys** and the M7 follows the octal one on each:
  `SPIRAM_MODE_OCT`, `SPIRAM_BOOT_INIT`, `SPIRAM_IGNORE_NOTFOUND`, and `SPIRAM_MODE_QUAD`
  deselected. The rail holds all three boards, the Heltecs to the quad build.
- **One more key moved by itself:** `SPIRAM_MEMTEST=y`, kconfgen's default once
  `BOOT_INIT` is on. Kept, because the board runs that test today. The cost is named: a
  flaky module now aborts at boot and restarts for ever, where 0.7.11 logged and went on.
  `CONFIG_SPIRAM_MEMTEST=n` in the M7's defaults file is the one line that undoes it.
- **A board that cannot store says so:** a line beginning `!!` at the top of `status`,
  naming NVS, the identity or the flash, and an error line for each in the log. And the
  table's sector is read once at boot by the driver and through the map, and compared.
- **The Heltecs grew by that code**; the configuration change alone was measured byte for
  byte identical first.
- [ ] **[later] `psramFound()` says yes without looking under `BOOT_INIT`.** `TlsHeap`
  asks it. On an M7 whose module does not answer, allocations then try PSRAM, fail and
  fall back, and are counted: visible, not silent. Ask the heap instead of the core.
- [ ] **[Thomas, with the board] The report's seven steps:** `update` names two slots;
  `status` has an identity and no `!!` line; the token is stored and a heartbeat answered;
  the identity is the same after the power is pulled; PSRAM still found; the boot's first
  timestamp (the memory test); the heap after an hour.
- [ ] **[Thomas] One `status` from a Heltec on 0.7.12:** no `!!` line, the same lines in
  the same order.
- **Two traps on the machine the driver runs on,** from the session's notes: a stray
  `tools/__pycache__` fails `test_tls_policy` (run throwaway Python with `-B`), and the
  working tree is CRLF throughout, which three suites that read source as text do not
  like. Neither is a fault of the code.
