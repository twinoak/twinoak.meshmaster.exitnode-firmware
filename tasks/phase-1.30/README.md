# Phase 1.30 — the M7 keeps what it is told

Written on 10 December.

**What happened.** Thomas, 10 December, at a ThinkNode M7 flashed with 0.7.11's merged
image by flasher.meshcore.io:

```
> set meshmaster.token ****
error: meshmaster.token could not be stored in NVS
```

and `status` said `identity none`. The rest of the board was read for the first time and
was right: the console on its USB socket, PSRAM found, the radio hearing, the cable up
with an address by DHCP and carrying, WiFi never started, a time from SNTP.

**What his `dump` and `update` showed.** *identity: created a new one, but it could not
be saved*, and `table other` with no `app0` named. `readTable` reads the table's sector
with `esp_flash_read`, was told the read succeeded and found no entry, on a board that
had booted from that table. So the flash driver returns bytes that are not on the flash,
while code runs from the same flash without a fault. NVS and the file system are the two
things that need the driver.

**The cause, as far as a reading goes.** Task 81 moved one key for this board,
`CONFIG_SPIRAM_MODE_OCT`, and its defaults file says nothing else of the block needs
moving. The Arduino core's own octal build (2.0.17,
`tools/sdk/esp32s3/qio_opi/include/sdkconfig.h`) also defines `CONFIG_SPIRAM_BOOT_INIT`
and `CONFIG_SPIRAM_IGNORE_NOTFOUND`. Its quad build, which `sdkconfig.defaults` is,
defines neither. Without the first, the PSRAM is started late by the core's `psramInit()`,
after the flash driver has taken its clock setting from the bus as it then stood; octal
PSRAM at 80 MHz then doubles that bus's clock. The two keys are verified. That they are
the fault is a reading, and only the board settles it.

**So 0.7.11's M7 image cannot be provisioned.** The two Heltec images are not touched:
their PSRAM mode changes no clock, and boards in the field store their settings.

**What he said, 10 December.** Yes to a task, for Opus.

**Chosen by me, his to change before the run:**

- **The M7 follows the core's octal build wherever the core's two builds differ,** and a
  rail holds it there, so that a second missing key cannot happen quietly.
- **A board that cannot store says so,** in `dump` and in `status`. This one said it in
  one line at boot that the log does not keep.
- **One check at boot that would have named this fault:** the table's sector read by the
  driver against the same sector read through the memory map.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 87 | [the-m7-keeps-what-it-is-told](87-the-m7-keeps-what-it-is-told.md) | — | the M7 built as the core's octal build is, each key with its reason and a rail that compares the two; a board that cannot store says so in `dump` and `status`; the driver checked against the memory map at boot |

```powershell
.\tasks\run-all.ps1 -Phase '1.30'
```

## Before the run (Thomas)

- **0.7.11's own pull request merged,** as before every pile after a release.

## Models

- **Opus**: 87.

## Afterwards (Thomas)

- **Release** (0.7.12), and merge the pull request it opens.
- **The M7 again,** with the merged image: `update` should say two slots and name both,
  `status` an identity, and `set meshmaster.token` should answer as on a Heltec. Then
  pull the power and see the identity is the same one. The report has the list.
- **If it still cannot store,** send `status`, `dump` and `update` again: the new lines
  say which half failed.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
