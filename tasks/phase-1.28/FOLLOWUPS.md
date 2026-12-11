# Phase 1.28 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[waiting for a person with the board] The sheet's lines from a ThinkNode M7.**
  Nothing of 81 or 83 has run on one.
- [ ] **[after their log] The M7 off the release's list of boards nobody has run,** and
  measured figures for its profile in `src/observer/Board.h`.
- [ ] **[after the release] One Heltec updated and kept** before the others: task 82
  moved what every board's network goes through.
- [ ] **[later] meshmaster.dk is not told which link carries.**
- [ ] **[Thomas asked, not a task yet] The way back races the login on two hops and
  more.** Thomas, 9 December: repeaters more than one or two hops away do not answer.
  Read the same day, from the code and not yet from a job's log: the way back (task
  71) goes out before every direct login and is given `air * (1 + 2.5 * hops)` to
  clear, which is MeshCore's stock `direct.txdelay` of 0.3 (`AgentMesh.h`,
  `kHopDelayNumerator`). A repeater holds a direct packet up to
  `5 * direct.txdelay * air` (`simple_repeater/MyMesh.cpp` ~L551–554 at the pin), and
  the Danish standard's table sets 0.4 to 0.9 (meshmaster.dk's `MeshguideImportTests`:
  rows `[1.0, 0.4, 2]` to `[2.0, 0.9, 8]`). So a hop may hold the way back 3 to 5.5
  airtimes where 2.5 are waited, and on two hops the second repeater can be relaying
  the way back while the first should hear the login. With no hop or one, each end
  hears the other and waits. A repeater keeps the way back it was told
  (`ClientACL.cpp`), so telling it at every login is more than it needs.
- [ ] **[next]** `JobRunner::runClockSync` asks `clock_->hasTime()` where it should ask
  `AgentClock::fromNetwork()` (`lib/agent-core/src/JobRunner.cpp`); from meshmaster.dk
  task 275's report. Not a task yet.
- [ ] **[Thomas] Pull request #95** (*MeshCore companion-v1.19.0*) is red, read on 9
  December. Both builds: 1.19's `variants/heltec_v3/target.h` includes `<UITask.h>` and
  declares a `ui_task` when a display class is defined, and this firmware builds no
  example that has one. The native job stopped before its tests, at the release's own
  guard, because the run was made on the tree from before v0.7.10's pull request
  merged; whether the native tests pass at 1.19 is not known. A sync task
  (`tools/new-sync-task.ps1`), after this pile.
- [ ] **[Thomas to decide] 12 hours or the stock 47** for the advert.
- [ ] **[after an update] The two columns on meshview.dk** (task 85), and both broker
  slots connected on the board that got it first: MeshMapper's broker has not been seen
  to take a token whose `client` does not begin `meshcore/`.
- [ ] **[after an update] The heap of a V3 with both broker slots up** on 0.7.9 and
  after (78's 16.9 kB): nothing has been read after an hour.
- [ ] **[next] Tasks 72 to 74 are not reviewed line by line.**

## Review of 81 to 85 (9 December, from the reports; the code was not read)

All five as asked. Merged (#97 to #101), not released: 0.7.11 waits with four notes.
1 110 native cases, three boards build. Nothing of the M7 has run on a board.

**81, a third board.** Three deviations, none of substance: no key's range moved for the
LR1110 (`radio.tx`'s -9..22 is valid on it), the board file is the pin's with LF endings,
and `tools/pio/arduino_component.py` learned the variant's directory. Both Heltecs'
generated configurations are byte for byte what they were.

- The M7 runs at **240 MHz** where a Heltec runs at 80: upstream's block sets no clock.
- `Serial` is UART0 and the board's socket is the ESP32-S3's own USB. Whether a prompt
  comes out of that socket is the sheet's first question, and the rest depends on it. If
  it does not, the answer is a change to `[env:thinknode_m7]` that nobody here can test.
- No time until the network gives one: upstream's M7 starts no fallback clock.
- A noise floor at -110 dBm is the LR1110 wrapper's failed read and not a quiet band.
- A board name no profile knows gets the V3's profile.

**82, a link is a link.** `lib/agent-core` untouched, no test edited, a Heltec 760 bytes
larger. One word a person reads moved: `time` says `no link` where it said `no wifi`. No
release-notes line, for the report's reason; agreed.

- [ ] **[next] Three sentences still say WiFi:** `AgentLoop.cpp`'s reboot reason ends
  `, wifi up`, and the OLED says `WiFi:` and `no wifi`. The panel's are wrong on no board
  there is (the M7 has none); the reboot reason is wrong on an M7 on its cable.
- What would show a regression on the first Heltec updated: `2 connects, 1 drops` after
  a drop, `wifiReconnects` moving, both broker slots back, an update that ends
  `committed`. The report's six steps are the walk.

**83, the cable first.** The cable is a link behind 82's seam and the rule is one header
with thirteen host tests. Nothing of the driver or the rule is in a Heltec's image (no
symbol of either); a Heltec grew about 220 bytes, all of it `WifiLink`'s start and stop.
The M7's image grew 38 kB. The licence was read at the commit and is in `README.md`.

- **Three constants where two were asked:** 30 s for an address, 10 s before WiFi is
  stopped once the cable carries again, and 5 s before *no cable* is believed at boot.
  Agreed with the third: without it a cabled board with `wifi.ssid` set joins and drops
  WiFi at every boot.
- **While both are up WiFi carries,** by the ESP-IDF's own route priority, so `status`
  names WiFi for the ten seconds of the hold. Right, and it is why only one is up.
- **The library forwards its four Ethernet events shuffled** at the pinned commit.
  Nothing here uses them: the netif is polled, as WiFi's is.
- `gpio_install_isr_service(0)` is a line of ours the library needs; without it every
  inbound frame waits up to a second.
- [ ] **[offered] An issue at `liamcottle/ESP32-CH390`** about the shuffled events.
  Thomas's to file, or to ask for.
- [ ] **[later] WiFi stopped is not the radio off.** The station stays in STA mode, so a
  cabled board pays its idle current. A bench figure first.
- [ ] **[later, not asked] A cable with an address and no way out still carries.** The
  rule reads a link and an address; WiFi is not tried while both are there.
- [ ] **[later, meshmaster.dk] `wifiReconnects` counts a cable that came up and a change
  of link** on an M7. The page there says WiFi.

**84, the release carries three.** Two things beyond the task, both right: the notes'
table moved out of the workflow's shell into `tools/release.ps1 -Action boards`, where it
has tests, and a file for a board nobody named now stops the release. meshmaster.dk takes
a manifest of three images as it is (read at e565b1d).

- [ ] **[Thomas, before 0.7.11] A dry run first.** No release of three boards has run on
  GitHub: Actions, *release*, *Run workflow* with *Dry run* ticked. Its notes should read
  as `out/84-release-notes-rehearsal.md` does, but for the version and the hashes.
- [ ] **[later] `kMaxManifestBytes` is 4 096** and a manifest of three boards is about
  2 700 bytes: room for a fourth board and not a fifth.
- [ ] **[next] `docs/observer.md` and `docs/console.md` say *both boards*** about the
  broker slots. Three have the same answer.
- The sheet is `docs/field.md` §11: ten steps, 40 boxes, none ticked by anybody.

**85, a firmware and a client.** No deviation. The status message's `firmware_version`
is `v1.18.0-81dbae5`; its `client_version` and the token's `client` are
`meshmaster-agent/<version>`. In the fixtures 2 of 9, 2 of 23 and 1 of 7 fields moved and
nothing else; the heartbeat's are unedited.

- The tag loses its `companion-`, where upstream's shell takes what follows the last
  dash: the same for every tag upstream has made, different for an `-rc1`.
- At the 1.19 sync the text follows the pin by itself; `docs/upstream.md` has a row that
  says to read upstream's `build.sh` again.
- MeshMapper's broker and the two columns are the two *after an update* items above.

## First lines from a ThinkNode M7 (10 December, two screenshots from Thomas)

`status` on 0.7.11+1ea1025, three minutes after a power-on.

- **Read for the first time, and as the reports expected:** a console on the board's USB
  socket; PSRAM found (8.4 MB free); the radio hears (28 frames, noise floor -98 dBm, not
  the wrapper's -110); the cable up at 100 Mbit/s full duplex with an address by DHCP, its
  MAC the station's plus one with the local bit set; `the cable carries` and WiFi never
  started; a time from SNTP; `oled none`.
- **Not read yet:** a packet sent (`tx 0`), a heartbeat, the brokers, the cable pulled, a
  board on PoE alone, an update.
- [ ] **[open] Nothing this board is told is kept.** `set meshmaster.token` answers
  `could not be stored in NVS`, and `identity` is `none`. The first is the `nvs`
  partition and the second the file system on `spiffs` (`src/main.cpp`: `SPIFFS.begin`
  ~L1323, `setUpIdentity` ~L463), which are the two places this firmware writes flash
  while it runs. Without an identity there is no heartbeat and no observer.
  - **Flashed as the README says:** the merged image, by flasher.meshcore.io. So the
    table on the flash is ours and the board booted from it.
  - **`update` says `table other` and names no `app0`.** `readTable` reads the sector at
    0x8000 with `esp_flash_read` (`src/platform/TableFlash.cpp`), was told the read
    succeeded, and found no entry at all. So the flash driver hands back bytes that are
    not on the flash, while code runs from that same flash without a fault.
  - **The cause, as far as a reading goes:** task 81 moved one key for this board,
    `CONFIG_SPIRAM_MODE_OCT`, and its defaults file says nothing else of the block needs
    moving. The Arduino core's own octal build (`tools/sdk/esp32s3/qio_opi`, 2.0.17) also
    sets `CONFIG_SPIRAM_BOOT_INIT` and `CONFIG_SPIRAM_IGNORE_NOTFOUND`; its quad build,
    which `sdkconfig.defaults` is, sets neither. Without the first the PSRAM is started
    late, by the core's `psramInit()`, after the flash driver has taken its clock from
    the bus as it then stood. Octal PSRAM at 80 MHz doubles that bus's clock, so the
    driver then speaks to the flash at twice the speed. Only a board can confirm it.
  - **So 0.7.11's M7 image cannot be provisioned,** by anybody. The two Heltec images are
    not touched by this: their PSRAM mode changes no clock.
  - `error: NVS could not be opened` is printed at boot to the port alone and is not in
    `dump`; `status` has no line for a board that cannot store.
