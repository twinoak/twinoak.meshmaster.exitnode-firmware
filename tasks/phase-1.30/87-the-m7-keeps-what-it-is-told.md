# 87 — The M7 keeps what it is told

**Depends on:** —
**Spec:** `sdkconfig.thinknode_m7.defaults` (the whole file, and its sentence that nothing else of the block needs moving); `sdkconfig.defaults` (`# CONFIG_SPIRAM_BOOT_INIT is not set` ~L979); `tools/check-sdkconfig.py` (the note on a board's own keys ~L32–38, `BOARD_DEFAULTS` ~L107–121, `--built`); `CMakeLists.txt` (~L19–29) and `tools/pio/arduino_component.py` (~L36); `tools/check-partitions.py` (`framework_partitions_dir` ~L344: a rail that reads the installed framework); the installed core's `tools/sdk/esp32s3/qio_qspi/include/sdkconfig.h` and `qio_opi/include/sdkconfig.h`; `platformio.ini` (the platform ~L152, `[env:thinknode_m7]` ~L456–495); `.github/workflows/ci.yml` (~L151–160); `src/main.cpp` (`settings.begin()` ~L1296–1298, `SPIFFS.begin` ~L1323, `setUpIdentity` ~L463–479, `status`: identity ~L577, heap ~L642, the table ~L837); `src/settings/Store.cpp` (`begin` ~L11, `put` ~L50), `src/console/Console.cpp` (~L151–155); `src/platform/TableFlash.cpp` (the one file that touches raw flash, and why), `PartitionTable.cpp` (`readTable` ~L93–143), `TlsHeap.h`, `src/observer/Board.h` (`kThinkNodeM7` ~L107); `test/test_flash_writes`, `test/test_connection`, `test/test_link` (the walk over `status`); `README.md` (the M7's paragraphs), `docs/console.md`, `docs/field.md` §11 (step 4, the token, ~L1226); `tasks/phase-1.28/81-a-third-board.md` and its report (*The PSRAM*); `tasks/phase-1.28/FOLLOWUPS.md` (*First lines from a ThinkNode M7*).
**Size:** one session.
**Model:** claude-opus-5

## Goal

A ThinkNode M7 on 0.7.11, flashed with the merged image, 10 December:

```
> set meshmaster.token ****
error: meshmaster.token could not be stored in NVS

> update
table     other
          this is not a table this firmware knows, so it will not be written over
```

and in `dump`: *identity: created a new one, but it could not be saved*. Everything
else on the board worked, PSRAM included.

`update` names no `app0`. `readTable` read the sector at 0x8000 through the flash
driver, the read reported success, and there was no entry in it, on a board that had
booted from that table. The driver hands back bytes that are not on the flash. NVS and
SPIFFS are what use the driver; code runs through the memory map and is untouched.

Task 81 gave this board one key, `CONFIG_SPIRAM_MODE_OCT`. The Arduino core's own octal
build defines two more that its quad build does not: `CONFIG_SPIRAM_BOOT_INIT` and
`CONFIG_SPIRAM_IGNORE_NOTFOUND`. Without the first the PSRAM is started late, by the
core's `psramInit()`, after the flash driver has taken its clock setting; octal PSRAM at
80 MHz then doubles the clock of the bus the two share.

The keys are a fact. That they are the fault is a reading of the ESP-IDF's start-up
order: read it in the pinned source and say in the report whether it holds, with file
and line. Nobody here has the board.

## Deliverables

1. **The M7 is built as the core's octal build is.** Read the installed core's two
   configurations for this chip, `qio_qspi` and `qio_opi`. Every key on which they differ
   is this board's to follow, on the octal side. Each one this board's defaults file
   sets has its reason in `BOARD_DEFAULTS`; one it does not follow has its reason in the
   report and in the rail. The file's sentence that nothing else needs moving goes.
2. **A rail that compares,** in CI with the others: the M7's generated configuration
   against the core's octal build, over exactly the keys the core's two builds differ
   on. A difference without a reason is a red build. Its self-test plants one.
3. **Not a line of what a Heltec is built under moves.** Both generated configurations
   are byte for byte what they were, and both images the size they were.
4. **What the start-up does now.** The report gives every key of the M7's generated
   configuration that moved, before and after, and says for each what it changes on the
   board: when the PSRAM is started, what is tested at boot and how long that takes on
   8 MB, what happens on a board where no PSRAM answers, and whether anything of ours
   assumed the late start (`TlsHeap.h`, the `psram` figures of `status`, `Board.h`'s
   profile).
5. **A board that cannot store says so.** When the settings cannot be opened, or the
   identity cannot be saved: an error line in the log, so that `dump` has it, and one
   line in `status`, near the top, saying which of the two and that nothing typed will
   be kept. A board that can store prints what it printed.
6. **The driver against the map, once at boot.** The table's sector as the flash driver
   reads it, and the same sector through the memory map. Equal: nothing is printed.
   Different: an error line in the log and the line of deliverable 5, in words of its
   own. It reads and never writes, it lives where raw flash is allowed to be touched,
   and `test/test_flash_writes` still holds.
7. **The words.** `README.md` (the M7's paragraph on its PSRAM), `docs/console.md` (the
   new line), `docs/field.md` §11 (step 4: what a board that cannot store prints, and to
   send `status`, `dump` and `update`). One line in `release-notes/unreleased/87.md`.
8. **Not verified here, as a list for Thomas with the board,** in the order he meets
   it: `update` names two slots; `status` has an identity; the token is stored and a
   heartbeat answered; the identity is the same after the power is pulled; PSRAM still
   found; the heap after an hour.

## Acceptance criteria

- [ ] The report lists the keys the core's two builds differ on, and for each what the M7 has and why.
- [ ] `tools/check-sdkconfig.py --built thinknode_m7` holds `CONFIG_SPIRAM_BOOT_INIT` and every other key of that list; a planted difference is refused (the self-test).
- [ ] `sdkconfig.heltec_v3` and `sdkconfig.heltec_v4` are byte for byte what they were, and so are the two images' sizes.
- [ ] The report says, with file and line of the pinned ESP-IDF and core, where the flash driver takes its clock setting and where the PSRAM's start changes the clock, and in which order each build runs them.
- [ ] A board whose settings cannot be opened has the error in `dump` and the line in `status`; one that can has neither (tests).
- [ ] The driver's sector and the map's, equal and different, each give what deliverable 6 says (tests, behind the seam the table's tests use).
- [ ] No second file erases or writes raw flash (`test/test_flash_writes`, unedited or stricter).
- [ ] The report's *Not verified here* has the list of deliverable 8.
- [ ] `pio test -e native` green, every board builds, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

Moving a key of `sdkconfig.defaults`. The radio's clock, 240 MHz, the console's socket.
A release. Anything on a Heltec.
