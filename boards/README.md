# `boards/` — board definitions PlatformIO cannot find anywhere else

PlatformIO reads `boards_dir` (this directory, by default) **before** it clones
a dependency, so a board definition that lives inside MeshCore's package is not
one a consumer of that package can point `board =` at. There are exactly two
such boards here, each copied from the pin and unedited — line for line, with
this repository's LF endings, which `.gitattributes` gives every text file:

| File | Copied from | At |
|---|---|---|
| `heltec_v4.json` | `boards/heltec_v4.json` in [MeshCore](https://github.com/meshcore-dev/MeshCore) | the commit `[meshcore].pin` names in `platformio.ini` (`companion-v1.18.0`, `81dbae59`) |
| `thinknode_m7.json` | `boards/thinknode_m7.json` in the same tree (task p1.28-81) | the same commit |

Nothing here is edited: a difference between one of these files and the pinned
package's is a bug, not a feature, and a pin bump re-copies it
([`docs/upstream.md`](../docs/upstream.md), which lists this directory among
the places a bump re-reads). The Heltec V3 needs none — its board is
PlatformIO's own `esp32-s3-devkitc-1`, which is what MeshCore's own V3 variant
uses too.

The Arduino *variant* a definition names (`"variant": "heltec_v4"`, the
directory `pins_arduino.h` lives in) is **not** copied: it is reached with
`-I ${meshcore.dir}/variants/heltec_v4` in the environment's `build_flags`,
which is how MeshCore reaches its own, and the variant's sources are compiled
into the MeshCore library by `MC_VARIANT=heltec_v4` (upstream's
`build_as_lib.py`). So the one thing vendored is the one thing that cannot be
referenced.

**The M7's two names do not match.** `thinknode_m7.json` says
`"variant": "ELECROW-ThinkNode-M7"` and its `pins_arduino.h` is in
`variants/thinknode_m7`, so the directory cannot be found from the definition
alone. Since pile 1.9 the Arduino core is compiled as an ESP-IDF component and
is handed that header by `tools/pio/arduino_component.py`, which therefore looks
for it under `MC_VARIANT` as well as under the definition's `variant` — without
it the M7's core would compile with the ESP-IDF's own `esp32s3` pins, where
`SDA` and `SCL` are two of the radio's SPI lines and `ESP32Board::begin()`'s
bare `Wire.begin()` would drive them. The file is upstream's and stays unedited;
the looking is ours.

## `partitions/` — the two tables, and why they exist

`meshmaster_8MB.csv` (the V3 and the ThinkNode M7, which have 8 MB of flash
each) and `meshmaster_16MB.csv` (the V4) are the
framework's `default_8MB.csv` and `default_16MB.csv` with **two changes: `nvs`
is above the application**, at the offset `app1` had, and **`app1` is back
lower down**, in the region that move left unallocated. `platformio.ini` names
them per environment (`board_build.partitions`); the board definitions above
are not edited for it.

**Which pair a build carries as bytes is the table's flash size and not the
board.** Every board environment passes `-D MESHMASTER_PARTITION_TABLE_MB`
beside its `board_build.partitions`, `src/platform/TableBytes.h` picks by that,
and `tools/check-partitions.py` holds the two against each other on every build
— so a third board of the V3's flash size needed no line in that header
(task p1.28-81).

Beside each of them is the table that board holds **today**:
`meshmaster_8MB_one_slot.csv` and `meshmaster_16MB_one_slot.csv`, which are the
same files without the `app1` line. Nothing is built with those; they are kept
because the firmware has to recognise a board's own table by its bytes before
it will write over it (*The second slot*, below).

The reason is the merged image. A board out of the box is flashed with
bootloader + partition table + application as one file from `0x0`, and
`esptool merge_bin` fills the gap between the partition table (`0x8000`) and
`boot_app0` (`0xE000`) with `0xFF`. The framework's default puts NVS — the
WiFi credentials, the server URL, the token — at `0x9000`, inside that gap, so
every merged flash of `v0.1.1` erased a provisioned board's settings (bench,
4 October 2026). A merged image ends where the application ends; NVS above the
application is NVS a merged image cannot reach.

**The fill stops at `otadata`, and `otadata` stays where the framework put
it.** The `0xFF` runs from `0x9000` to `0xDFFF` and no further, because
`FLASH_EXTRA_IMAGES` names the framework's own `boot_app0.bin` at `0xE000`:
the same merge writes its 8 192 bytes over both `otadata` sectors, and what
lands there is the record that says *boot `app0`* - which is exactly what the
bootloader wants to find on a board that has never done an OTA. (Checked on
this repository's own merged V3 image, 5 October 2026: `0x9000`-`0xDFFF` is
all `0xFF`, and `0xE000`-`0xFFFF` is `boot_app0.bin` byte for byte.) So
`otadata` is not a casualty of the merge and needs no protecting; moving it
above the application to "protect" it would leave that write landing in a hole
and the bootloader reading an erased `otadata`.

What **does not move**, and why it is held in CI rather than promised:

- **`spiffs`** keeps the default's offset and size on both boards. The identity
  lives there (`IdentityStore(SPIFFS, "/identity")`), it is the one thing on a
  board that cannot be re-provisioned, and a `spiffs` that moves by one sector
  is an identity that is gone and a repeater ACL that names a stranger.
- **`app0`** keeps `0x10000` and its size: the application image and
  `pio run -t upload` write there, and `otadata` at `0xE000` keeps pointing at
  it. **`coredump`** stays where it was.
- **`nvs` keeps its label** and the default's size: `Preferences` opens the
  partition by that label (`src/settings/Store.cpp` changes nothing).
- **`app1` is not where the default has it**, because `nvs` is there now. It
  lives further up, in the region that was left unallocated when it went:
  `0x350000` size `0x320000` on the V3, `0x660000` size `0x630000` on the V4 —
  on a 64 kB boundary, which an application partition must be, and ending
  exactly where `spiffs` begins. The 44 kB between `nvs`'s end and that
  boundary stays unallocated, and so does the gap at `0x9000`–`0xDFFF`.
  `spiffs` was not given the region, then or now: that would have moved
  `spiffs`.

[`tools/check-partitions.py`](../tools/check-partitions.py) reads the csv each
environment names and holds all of that against the framework default for the
board's flash size, then checks that the merged image really does end before
`nvs` begins — in `ci.yml`, after `pio run` and `-t mergebin`, on every build of
every board, so the day the application grows past its region CI says so before
a release does. Its own tests are the two wrong tables in
[`tests/fixtures/partitions/`](../tests/fixtures/partitions/README.md). A
framework bump that moves a default (`platformio/espressif32` in
`platformio.ini`) is a red build there too, which is right: these tables are
derived from the defaults and would need re-deriving.

What a board goes through on the day this table lands is in README.md's
*Flashing it*: the application image keeps the old table and the old settings;
the first merged flash gets the new table, keeps the identity, and needs WiFi
and a new token once.

## The second slot, and how a board in the field gets it

`app1` was taken out in October — *this firmware does no OTA, so the second
slot was never written* — and put back on 18 November, because an owner asked
for an update they could start from meshmaster.dk and an update needs a slot to
be fetched into (task p1.15-57). Everything above still holds: not one other
line of either table moved by a byte.

A board gets its table from a merged image, and the MeshCore web flasher erases
the whole board before it writes one — the key, the token and the WiFi with it.
So **no board in the field is asked to flash a merged image**. It takes a
release as the plain `.bin`, which keeps everything and keeps the table it has,
and **the firmware writes the one sector itself** when a person types
`update slot` on the console. That is four kilobytes at `0x8000`, erased and
written once, and nothing else on the board is touched.

For that it has to know what it is writing over, so it carries both tables as
bytes (`src/platform/TableBytes.cpp`, generated from the files here by
`tools/check-table-bytes.py`) and calls what it finds one of three words
(`src/platform/PartitionTable.h`):

| Word | The sector holds | What `update slot` does |
|---|---|---|
| `two` | a table with an `app/ota_1` entry — the new table, or the framework's own default | nothing: it says the slot is there, and where |
| `one` | this board's `meshmaster_<size>_one_slot.csv`, byte for byte, with `0xFF` above it | erases the sector, writes the new table, reads it back and compares |
| `other` | anything else | nothing: it refuses in a sentence, and says to flash a merged image over USB |

**A power cut in the moment of that write leaves a board that needs a merged
image over USB** — `esptool` writes one without erasing anything outside what
it writes, so the key, the token and the WiFi survive that too. It is the only
moment in this work that can leave a board needing a cable.

Three things hold it, all in CI: `tools/check-partitions.py` (where `app1` is,
and that the application fits the **smaller** of the two slots, which is `app1`
on both boards), `tools/check-table-bytes.py` (the firmware's bytes are these
files' bytes, and the table it would write is the merged image's at `0x8000`)
and the native suites `test/test_partition_table` and `test/test_flash_writes`.
