# 81 — A third board

**Depends on:** —
**Spec:** MeshCore on disk at `[meshcore].pin` (`.pio/libdeps/heltec_v3/MeshCore`): `variants/thinknode_m7/platformio.ini` (`[ThinkNode_M7]`), `target.cpp`, `target.h`, `ThinkNodeM7Board.h`, `pins_arduino.h`; `boards/thinknode_m7.json`; `src/helpers/radiolib/CustomLR1110.h`, `CustomLR1110Wrapper.h` and `RadioLibWrappers.cpp` beside `CustomSX1262Wrapper.h`; `src/helpers/ESP32Board.h` (`getBattMilliVolts`). Here: `platformio.ini` (`[libs]` ~L41, `[esp32_base]` ~L124, `[env:heltec_v3]` ~L198, `[env:heltec_v4]` ~L306 with the note on `MESHMASTER_TX_DBM_DEFAULT` ~L300); `boards/README.md`; `sdkconfig.defaults` (the `SPIRAM` block ~L958–985), `tools/check-sdkconfig.py`, `tools/pio/arduino_component.py`; `src/platform/TableBytes.h` (~L21–50), `tools/check-partitions.py`, `tools/check-table-bytes.py`; `src/platform/TlsHeap.h`; `src/observer/Board.h` (the profiles ~L57–80) and `Board.cpp`; `src/main.cpp` (`fillBoardStats` ~L343, `applyDisplaySettings` ~L421, `printStatus` ~L472, `display.begin` ~L1199, `oled.begin` ~L1327, the radio's calls ~L348–375); `src/mesh/Receiver.h`; `src/ui/Oled.h`; `src/settings/Keys.h` (`KeyDef` ~L82, `kKeyCount` ~L98) and `Keys.cpp`; `src/settings/Reported.h`; `.github/workflows/ci.yml` (the matrix ~L108), `tools/check-runners.py` (~L268), `tools/check-library-host.py` (~L54), `tools/check-frames.py`; `README.md` (*Building it*, *What a session can and cannot check*, *Rails that hold in every task*); `docs/console.md`; `docs/upstream.md` (the places a bump re-reads, ~L27–36).
**Size:** one session.
**Model:** claude-opus-5

## Goal

Thomas, 9 December: *I think we should create tasks for creating an additional
buildtarget besides Heltec V3/V4.* A person has an Elecrow ThinkNode M7 and wants it as
an exit node.

The M7 is an ESP32-S3 with 8 MB of flash and PSRAM, an LR1110 radio, a CH390 Ethernet
port with PoE, two LEDs and a button. It has no display and no battery. MeshCore has a
variant for it at the pin, and this firmware reaches a radio only through MeshCore's
wrapper, so the radio is the variant's flags and not code of ours.

This task makes the board build and be the exit node a Heltec is, over WiFi. Its cable
is task 83, its place in a release is task 84.

**Nobody who writes or reviews this has the board.** What a build cannot show goes into
the report's *Not verified here* list, in the order a person with the board would meet
it.

## Deliverables

1. **The environment.** `[env:thinknode_m7]`, composed from MeshCore's `[ThinkNode_M7]`
   block at the pin the way the two Heltecs' are from theirs, with a comment that says
   where each flag comes from. `MC_VARIANT=thinknode_m7`,
   `MESHMASTER_BOARD='"thinknode_m7"'`. `boards/thinknode_m7.json` copied from the pin
   unedited, in `boards/README.md`'s table and in `docs/upstream.md`'s list of what a
   bump re-reads. Not one file of upstream's is edited: if the variant does not compile
   against the RadioLib release `[libs]` names, say so with the error and stop.
2. **The PSRAM is found.** The module's is octal (`memory_type` `qio_opi` in the board
   file); the one ESP-IDF configuration every board is built under says quad
   (`CONFIG_SPIRAM_MODE_QUAD`). Give this board the configuration its module needs
   without moving a line of what a Heltec is built under, and let
   `tools/check-sdkconfig.py` hold the difference with its reason. Large TLS buffers go
   to PSRAM as on the V4.
3. **The flash is the V3's.** 8 MB: `boards/partitions/meshmaster_8MB.csv` and its
   bytes. `src/platform/TableBytes.h` picks a pair by a board's name today; make it pick
   by the table the environment names, so the next board needs no line there.
   `tools/check-partitions.py` and `tools/check-table-bytes.py` green for the
   environment.
4. **No panel.** Nothing of the display is built into this image and nothing is drawn.
   `status` says in a word that the board has none. `display.timeout` is not a key on a
   board without a panel: it is in no `get`, no `help` and no report to meshmaster.dk,
   and `set display.timeout` is refused in a sentence. That is a property of the key's
   row and not a test at each place a key is listed. The button only lights a panel
   today, so nothing reads it here; `docs/console.md` says so.
5. **What the board says it is.** `status`' `board` line, the heartbeat's `board`, the
   observer's status message. `src/observer/Board.cpp` chooses a profile by whether the
   build has PSRAM, which would call this board a V4: choose by the board's name. A
   profile for the M7, each figure conservative with its reason beside it, as
   `Board.h` asks of a figure nobody has measured. No battery pin: the battery member
   is left out as it is for a Heltec on USB, and a test says so.
6. **The radio is another chip.** For every call this firmware makes on the radio
   (`setParams`, `setTxPower`, the noise floor, the receiver's reset of
   `src/mesh/Receiver.h`, the seed, boosted gain) the report has a row: what MeshCore's
   SX1262 wrapper does at the pin, what its LR1110 wrapper does, and whether the
   firmware's use still holds. A key whose range is wrong for this chip gets this
   board's range. The transmit power's fallback is upstream's for the variant, with the
   reason written where the V4's is.
7. **CI builds three.** The matrix of `ci.yml` and every step a board gets there (the
   configuration, the frames, the partitions, the table's bytes, the descriptor);
   `tools/check-runners.py` and `tools/check-library-host.py` know the third. The
   release's own list is task 84's.
8. **The words.** `README.md` (the boards it is for; *Building it*), `docs/console.md`
   (what differs on a board with no panel; the `radio` line), `docs/upstream.md`, a line
   in `release-notes/unreleased/81.md`.

## Acceptance criteria

- [ ] `pio run -e thinknode_m7` builds, with MeshCore's variant unedited and the board file byte for byte the pin's (the report shows the comparison).
- [ ] The generated configuration of `heltec_v3` and of `heltec_v4` is what it was before this task, line for line (the report shows the comparison), and the M7's says octal PSRAM.
- [ ] `display.timeout` is absent from `get`, `help` and the report on a board without a panel, and present on a Heltec as before (the tests' names).
- [ ] A build that says `thinknode_m7` gets the M7's profile whether or not it has PSRAM (the test's name).
- [ ] The report has the radio's table of deliverable 6, every row read at the pin with file and line.
- [ ] The report's *Not verified here* list covers: the console's port and speed, the boot's last line, PSRAM in use, both LEDs, a packet heard, a packet sent, the WiFi joined, a heartbeat answered.
- [ ] `pio test -e native` green, the three boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

The cable (83). The release, its notes and the sheet for the person with the board (84).
A display, a GPS or a battery on this board. Anything in meshmaster.dk. The MeshCore
pin.
