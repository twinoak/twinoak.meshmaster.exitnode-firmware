# MeshMaster exit-node firmware — an exit node that is one board

An exit node that is one board. A Heltec V3 (ESP32-S3, SX1262, WiFi, an OLED)
on USB power at a window — or a Heltec V4, or an Elecrow ThinkNode M7
(ESP32-S3, LR1110, WiFi, Ethernet with PoE, no display) — joins WiFi, registers with
[meshmaster.dk](https://github.com/twinoak/meshmaster.dk), heartbeats, reports
the adverts it hears, and runs the jobs the server hands it — status,
telemetry, neighbours, trace, then logins and the writes — with no Raspberry Pi
and no companion cable. **It can also be an observer**, publishing every packet
it hears to the community's MQTT maps — meshview.dk, meshmapper.net — in the
dialect their own firmware speaks and signed in with its own key: that is
**off until you turn it on**, it is set up on this console and nowhere else, and
the MeshMaster uplink always comes first
([`docs/observer.md`](docs/observer.md)). It speaks the agent protocol
([EXIT-NODES §6](https://github.com/twinoak/meshmaster.dk/blob/fbf4625a0352663e1c26bd6877e45e6c555d4f7c/spec/EXIT-NODES.md#6-agent--server-protocol),
[API §3](https://github.com/twinoak/meshmaster.dk/blob/fbf4625a0352663e1c26bd6877e45e6c555d4f7c/spec/API.md#3-agent-api-agentv1))
exactly as the .NET agent does, from the same `MeshMaster.Contracts` shapes, and
the server sees an ordinary `mesh`-kind exit node whose transport is `onboard`.

Decided by Thomas on 28 September 2026
([D-28](https://github.com/twinoak/meshmaster.dk/blob/fbf4625a0352663e1c26bd6877e45e6c555d4f7c/spec/DECISIONS.md#3-new-decisions)).
**The spec lives in twinoak/meshmaster.dk and stays there** — the protocol has
two ends and the other one is the server's. This repository is the board's end:
the firmware, its toolchain, its tests and its releases.
[`tasks/README.md`](tasks/README.md) is the table of how the two relate.

## Building it

[PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/)
and nothing else — MeshCore comes as a pinned dependency and the toolchain
downloads itself on the first build.

```bash
pio run -e heltec_v3     # the first board
pio run -e heltec_v4     # the second: same firmware, MeshCore's V4 variant
pio run -e thinknode_m7  # the third: the Elecrow ThinkNode M7, MeshCore's M7 variant
pio test -e native       # the tests that need no board
```

**Three boards, one firmware.** Every environment is MeshCore's own variant
block at the pin, copied and composed with `[esp32_base]`, and nothing in
`src/` knows which board it is on except by name: `MESHMASTER_BOARD` is what
`status` prints, what the heartbeat reports and what chooses the board's profile
(`src/observer/Board.h` — how many broker slots its heap will open, whether the
TLS buffers go to PSRAM, and whether it has a display panel at all).

**The ESP-IDF is compiled from source**, since pile 1.9 (`platformio.ini`:
`framework = arduino, espidf`, *Arduino as an ESP-IDF component*). The Arduino
core is the same 2.0.17 the platform ships, on the same ESP-IDF 4.4.7 it was
built on, but the ESP-IDF is built here under the committed
[`sdkconfig.defaults`](sdkconfig.defaults) instead of coming precompiled inside
the core — because one thing in it is not a build flag: mbedtls's TLS buffers.
The precompiled core holds two 16 KB content buffers for the life of every TLS
connection and keeps the certificates after the handshake, and a Heltec V3 with
its connection to meshmaster.dk kept open had no room for a broker beside it.
`sdkconfig.defaults` is the core's own configuration, copied whole, with the
mbedtls section changed to allocate those buffers while a record is in flight
and free the certificates after the handshake; `tools/check-sdkconfig.py` holds
it to the core's on every CI build and names every key that differs with its
reason, and nothing else about the firmware moved — the partition tables, the
flash mode, the merged image's layout, what the board prints. The price is the
first build of a clean tree: it compiles the ESP-IDF, which takes minutes rather
than seconds, and CI pays it on every run; after that a build is incremental
like any other. `CMakeLists.txt` and `src/CMakeLists.txt` are the two files the
mode needs, and `tools/pio/arduino_component.py` hands the core the board's
defines and pin header the Arduino-only build gave it. One habit that follows:
PlatformIO empties `.pio/build` whenever its *own* version changes (the
project checksum hashes it), so a `pio test -e native` in the container below
with CI's PlatformIO after a host build with another one throws the compiled
ESP-IDF away — run the container first, or pin the same version in both.

Two board definitions of MeshCore's are copied into this repository — the V4's
and the ThinkNode M7's — because PlatformIO reads `boards_dir` before it clones
a dependency, so `board = heltec_v4` cannot name a file inside one
([`boards/README.md`](boards/README.md)). A V4 out of the box transmits at
**10 dBm**, not the V3's 22: its external PA is on for every transmission and
upstream's own note says 10 at the chip is 22 dBm at the socket. The range
`radio.tx` accepts is the same on all three, and the M7's 22 is upstream's for
that variant.

**The M7 differs in three ways a reader will meet.** Its radio is an **LR1110**
and not an SX1262, which is MeshCore's wrapper's business and not this
firmware's — nothing of `src/` names a radio chip. It has **no display**: no
panel code is in its image, `status` says `oled none`, and `display.timeout` is
not a key on it at all (`get`, `help` and the report to meshmaster.dk leave it
out and a `set` of it is refused in a sentence). And its PSRAM module is
**octal** where the one ESP-IDF configuration every board is built under says
quad, so it reads a second defaults file after that one —
[`sdkconfig.thinknode_m7.defaults`](sdkconfig.thinknode_m7.defaults), every key
held with its reason by `tools/check-sdkconfig.py`.

**That file is the core's own octal build, whole.** The Arduino core is shipped
built twice for this chip, once for a quad PSRAM module and once for an octal
one, and everything the two configurations differ on is a key the module
decides: the mode, and **starting the PSRAM at boot rather than afterwards**.
Octal PSRAM is sampled at both clock edges, so the ESP-IDF runs the clock the
flash and the PSRAM share at twice the speed and halves the flash's divider to
keep the flash where it was — and a board that starts its PSRAM *after* the
flash driver has read that divider is left with a driver clocking the flash at
twice its rate, handing back bytes that are not on it with no error at all,
while the code keeps running because the processor reads through the cache on
the other port. That is a board that boots, talks, hears the radio and can keep
**nothing**: no settings, no token, no identity, no file system. 0.7.11's image
for the M7 was one, which is why `tools/check-sdkconfig.py` now reads both of
the core's builds on every board build and refuses any key of that list this
board neither follows nor excuses with a reason — a second one cannot go
missing quietly. The firmware also reads its own partition table twice at
boot, once through the driver and once through the memory map, and says so when
the two disagree ([`docs/console.md`](docs/console.md), *the `!!` lines*).

**Nobody releasing this firmware has run it on an M7**; its release notes say
so until a console log comes back from somebody who has.

On Windows `pio test -e native` needs a C++ compiler the machine usually has
only inside a container;
[`tasks/RUNBOOK.md §2`](tasks/RUNBOOK.md) has the one-line `docker run` for it.
Those same two commands are what CI runs on every pull request, on GitHub's
runners — *Where CI runs*, below, says where every workflow runs, why it is not
at home, and what it would take to move it there.

Those tests are not units alone. Since pile 1.5 they run **the whole agent** —
the loop, the runner, every one of the fourteen job types, the login sequence,
the ACL restore, the airtime gate, the offline buffer, the backoff — against a
scripted repeater, a scripted server and a clock that only moves when a test
says so, with nothing sleeping and no board in the room:
[`docs/host.md`](docs/host.md) says what those fakes are, what they are not, and
how a consumer of the library reuses them.

The tree is in two halves. `src/` is **this board**: the serial console and its
settings, WiFi and the clock, the TLS client and the roots it verifies against,
the OLED, the mesh in companion role, the watchdog, where a log line goes, and
since pile 1.7 the observer — the dialect of the community's MQTT maps and the
two broker connections that carry it ([`docs/observer.md`](docs/observer.md)) —
MeshCore's core, the Heltec variant and its display driver are compiled from the
pinned package beside it, and no example of upstream's is built.

[`lib/agent-core/`](lib/agent-core/library.json) is **the agent**, a library
with a name and a version of its own since pile 1.5 — the next section is what
it is and who it is for. The files of `src/` the native tests still reach are
the key table, the console parser, the OLED's four lines and the version
string; the rest of `src/` needs a board.

## The library

Since pile 1.5 the portable half of the agent is
[`lib/agent-core/`](lib/agent-core/library.json), a library with a manifest, an
ESP-IDF component file and a version of its own: the job runner and the agent
loop, the envelopes and results of the agent API, the reply codec, the ISO-8601
helper, the credential buffer, the config read, the apply engine and the CLI
reply rules, the airtime budget, the session cache, the observation ring, the
rate limiter, the offline result buffer, the log ring and the log's formatting,
the backoff, and the policy that reads the server's status codes. It stands on
three seams — `lib/agent-core/include/agent/IMesh.h`, `IUplink.h`,
`IPlatform.h` — with this board's mesh, WiFi client and ESP32 behind them; it
includes nothing of Arduino, the ESP-IDF, WiFi, NVS or MeshCore
(`test/test_library` is that boundary, as an allow list over every include);
and `pio test -e native` compiles and runs the whole of it on a host.

**A second firmware takes it at a tag**, the way this one takes MeshCore.
[`docs/library.md`](docs/library.md) is the page for that firmware: what it
gets and what it must provide, the three interfaces method by method, the
lifecycle, the rails it inherits and must keep, the fixtures that are the wire
contract, and what a bump may change.
[`docs/upstream.md`](docs/upstream.md) says what pinning it means and
[`CHANGELOG.md`](CHANGELOG.md) is what a consumer watches — whose top section is
headed with the version [`VERSION`](VERSION) names, so that the file reads right
at the tag ([`docs/release.md`](docs/release.md)). The first consumer
is the Walter of a repeater-v2 unit, whose platform is the ESP-IDF and whose
mesh is a RAK on a serial link — which is why there are three interfaces and
not one.

**Where things stand at `v0.3.0`.** Pile 1.6 is the library as its first
consumer found it: it builds in a `gnu++` dialect and at `-O2` on GCC 13 now
(20), a wake spends no byte and no second outside its budget at the job step
(21), a device that sleeps can keep one image of results and adverts across the
sleep (22, `agent/IRetained.h`), and the interface can say what a firmware *is*
and what its mesh cannot carry (23). **The Heltec does none of those things**:
it does not sleep, it passes no store, its mesh carries everything and its
heartbeat still says `onboard`. What did change for it is one thing, and it is
on the wire: meshmaster.dk moved its envelopes to .NET's relaxed JSON encoder,
so a `+`, a `>` and a Danish letter travel as themselves instead of as
`\uXXXX` (24). A CLI reply that starts `> ` is five bytes shorter, and a repeater
called Grenå costs four fewer in every result that names it. Against `v0.2.0`
the V3 image is **336 bytes more RAM and 1 892 bytes more flash** (the V4, 336
and 1 884), every byte of it named in `tasks/phase-1.6/reports/`.

**Where things stood at `v0.2.0`.** The tree moved and the behaviour did not.
The Heltec does exactly what it did at `v0.1.4`: every native test that existed
before this pile passes with **no assertion changed**, and against that release
the V3 image is **208 bytes more RAM and 8.4 kB less flash** (the V4, 208 and
8.3 kB). Both figures are one thing: 17 kB of the agent's buffers were
*initialised* data that the image carried and the boot copied into RAM, and as
members of one scratch object they are zero-initialised instead — `.dram0.data`
−16 896, `.dram0.bss` +17 104 — against which code and read-only data grew 8.3
kB for the seams, the two new uplink calls and the one-wake mode.
`tasks/phase-1.5/reports/` has it task by task and symbol by symbol.

What is new is where the agent *lives* and how much of it can be tested without
a board — the host suite now runs the loop, the runner and all fourteen job
types end to end against a scripted repeater, a scripted server and a clock
that only moves when a test says so ([`docs/host.md`](docs/host.md)) — and that
the loop has a second way to be driven, `wake(intent, budget)`, for a device
that sleeps. The Heltec does not call it, and the linker leaves it out of the
board image altogether.

## Flashing it

**The usual way: a release, with the MeshCore web flasher.** Open
<https://meshcore.io> in Chrome or Edge, choose **Custom firmware**,
and pick the release's file for the board:

- a board **out of the box, or coming from other firmware**: the
  `-merged.bin`. The flasher writes it at `0x0` **after erasing the whole
  flash** (it warns you), so the board comes up with a new key and no settings;
- an **upgrade** of a board already running this firmware: the plain `.bin`,
  which the flasher writes at `0x10000` and which keeps the WiFi, the token and
  the key. **Never upgrade with the `-merged.bin` there**: the erase takes the
  key, and the exit node then needs a new token and its associations made again.

**Going back a release is not a flash.** A board that has taken an update — from
meshmaster.dk, or with `update apply` at the console — runs from its *second*
application slot, and the flasher writes the plain `.bin` to the first one
whatever the board boots from. The first slot is where the release it came from
still lies, so flashing that release again writes the same bytes it already
holds and the board comes up on the newer one: the flasher succeeds and nothing
changes. **`update back` at the console is the way back** — it switches to
whatever is in the other slot and puts it on trial like any other, so a release
that cannot reach the mesh, the WiFi or the server is not what you are left
with — and the board's boot says which release it found and did not switch to
([`console.md`](docs/console.md), [`field.md` §9](docs/field.md#9-updating-a-board-that-is-already-in-the-field)).
A release older than the second slot has nothing inside it saying what it is, and
nothing switches to one of those: the only way back there is the `-merged.bin`,
and it takes the key with it.

The release notes say the same with each version's file names, and the
console lines to set it up (below). What follows is the same for a developer,
with PlatformIO or `esptool` — and **with those tools a merged image erases
nothing outside the span it writes**, which is why the paragraphs below say it
keeps the settings.

From a build on this machine, with the board on USB (`-e heltec_v4` for a V4):

```bash
pio run -e heltec_v3 -t upload            # add --upload-port COM5 if there is more than one port
pio device monitor -b 115200              # the console; Ctrl+C leaves it
```

From CI's artifact (`firmware-heltec_v3-<sha>`, the application image alone),
onto a board that already has a bootloader and partition table — that is, any
board that has been flashed once by either line above:

```bash
esptool.py --chip esp32s3 --port COM5 --baud 921600 write_flash 0x10000 firmware.bin
```

**A ThinkNode M7's first install.** The file is
`meshmaster-agent-thinknode_m7-vX.Y.Z-merged.bin`, flashed exactly as a Heltec's
merged image is: the web flasher at <https://meshcore.io>, **Custom firmware**,
that file — or over USB with

```bash
esptool.py --chip esp32s3 --port COM7 --baud 921600 write_flash 0x0 meshmaster-agent-thinknode_m7-vX.Y.Z-merged.bin
```

`0x0` because it is the merged image, and `--baud 921600` because that is the
speed [`boards/thinknode_m7.json`](boards/thinknode_m7.json) names. The board has
8 MB of flash and takes the V3's partition table, so `app0` is at `0x10000` and
the plain `.bin` upgrades it there like any other board's.

Three things are **not** like a Heltec. **There is no panel**, so nothing is
watched on the board itself: the serial console is the only thing it shows you
(`status`' `log` line ends `oled none`, and `display.timeout` is not one of its
keys). **Its Ethernet port is the link it prefers**, so a first install needs
only its token typed — *Provisioning it*, below. And **which socket the console
comes out of has not been read off a board**: the M7 has one USB-C socket, its
USB identity is the ESP32-S3's own (`0x303A:0x1001`), that is the socket the
flasher and `esptool` use, and this image builds `Serial` as **UART0** rather
than as the USB CDC port — so whether the banner and the `>` prompt appear on
that same socket at 115 200 baud is the **first question on the sheet**
([`docs/field.md` §11](docs/field.md#11-a-thinknode-m7-from-the-box)), and not
something this repository can answer yet. **Nobody who releases this firmware
has run an M7**; the release's notes say so, and the sheet is what takes that
line away again.

A release publishes, per board, a **merged** image (bootloader + partition table
+ application, flashed at `0x0`) and the **application** image alone beside it,
with `SHA256SUMS` and the one `esptool` line to use — and, once per release,
`manifest.json` and `manifest.json.sig`: what every file is, with its size and
its SHA-256, and one Ed25519 signature over those bytes, made where the images
are built. Nothing you flash by hand needs them; they are what meshmaster.dk
imports a release by and what a board checks before it boots an update it
fetched itself (`FIRMWARE-MANIFEST.md` §5, and
[`docs/release.md`](docs/release.md) §5). Every image also carries **96 bytes
inside itself** saying what it is — the role, the board, the band and the
version — so a file that was renamed or mixed up is still known for what it is;
`update` on the console prints them. **One press of a button
makes one**: *Actions → release → Run workflow*, which publishes the version
[`VERSION`](VERSION) names, from `master`'s head, with CI green on it, and with
*What's new* compiled from the lines the tasks left in `release-notes/unreleased/`.
Those same lines are published as a file of the release, `WHATSNEW.md` — listed in
`SHA256SUMS`, in neither the manifest nor its signature — so that meshmaster.dk
shows what an update brings on the page where it offers it. The run then moves the
version on in a pull request of its own. A **dry run** box on
the same button rehearses the whole thing and publishes nothing, and a tag pushed
by hand starts nothing at all. [`docs/release.md`](docs/release.md) is the page.
Both are built on a **GitHub-hosted** runner, a machine that is new every time,
like every other job here (*Where CI runs*, below).

**Which of the two.** The merged image is for a board **out of the box, or one
coming from other firmware** — the repeater image, a companion build — because
it carries the bootloader and the partition table that the application image
presumes are already there. The application image at `0x10000` is the upgrade
for a board already running this firmware; so is `pio run -t upload`, which
writes the same region. **Either keeps the settings and the identity.** This
firmware's partition table ([`boards/README.md`](boards/README.md)) puts NVS —
the WiFi credentials, the server URL, the token — above the application, where
a merged image, which ends where the application ends, cannot reach it; the
identity in SPIFFS sits above that, at the same offset as in every table this
firmware has ever had, which is why a repeater's ACL entry for this board holds
through any reflash. CI holds both on every build (`tools/check-partitions.py`).

**The merged image now carries two application slots**, and the plain `.bin`
does not carry a table at all. Since this release the partition table has an
`app1` again — the second slot an update is fetched into, in the region that
was left unallocated when `app1` went in October — so a board flashed with the
merged image has it from the first boot. **A board upgraded with the plain
`.bin` keeps the table it already has**, because that image is the application
and nothing else, and that is deliberate: the web flasher erases the whole
board before it writes a merged image, which costs the key, the token and the
WiFi, so no board in the field is asked for one. Such a board adds the slot
itself when a person asks it to, on the console: `update` says which table it
runs on (`one`, `two` or `other`) and `update slot` writes the new one, one
sector of 4 kB, after which `reboot`. Nothing else changes — not the
application, not NVS, not the identity — and a board that is already on `two`
is told so and nothing is written. The one risk is a power cut in the second
that sector is being written: that board then needs a merged image over USB
(`esptool`, which erases nothing outside what it writes).

**Which slot a board runs from, and why the plain `.bin` still wins.** With
two slots a board runs from one of them and an update is fetched into the
other: `update fetch <id>` writes it, `update apply` makes it the next to boot
and restarts, and the new firmware then has **ten minutes to prove itself**
(*Rails that hold in every task*, below). A board that has taken an update
that way is running from the **second** slot — and the web flasher writes the
plain `.bin` to the **first** one whatever the board boots from. So a board
running from the second slot looks at the first at every boot: an image there
that the record does not know, that the framework will load, and that carries
this product's descriptor for this board is switched to once, and runs on
trial like any other. **Flashing by hand is always the last word**, and an
owner who flashes a release over USB gets that release and not the one the
board fetched. An image the record knows — the one running, the one it was
switched from, or one it already tried and rolled back — is not switched to
again.

**The one exception, once per board.** A board provisioned under `v0.1.1` or
earlier carries the framework's default table, which keeps NVS at `0x9000` —
inside the span `esptool`'s merge fills with `0xFF`. The **first merged flash**
of a release with this firmware's table onto such a board **forgets the
settings**: it writes the new table, and NVS is now read from a region nothing
ever wrote, so the board comes up with `wifi off, wifi.ssid is unset` and
`server not configured` and is provisioned again from the console —
`set wifi.ssid`, `set wifi.pass`, and a **new** token, because the old one is
gone from the board and the server keeps only its hash: *Generate a new token*
on the exit node's page on meshmaster.dk, then `set meshmaster.token`. The
identity is untouched — `status` shows the same 64 hex characters before and
after, and the repeater's ACL still holds the board — so the exit node is
itself again, associations and all, and not a fresh registration. Upgrading
such a board with the application image instead keeps its old table and its
settings, and postpones the re-provisioning to its next merged flash. After
that one flash, no image reaches the settings again. `erase confirm` on the
console forgets the settings on purpose; the identity stays even then. What any
reflash loses is what was in RAM: results and observations this board had not
posted yet, and the reboot log `reboots` prints
([`docs/field.md`](docs/field.md)).

## Provisioning it

Over the USB serial console — 115 200 baud, one command per line, a `>` prompt,
[`docs/console.md`](docs/console.md) for every command and key — not over a
captive portal.

**A board on a cable needs one thing typed: its token.** A ThinkNode M7 plugged
into its Ethernet port takes an address by DHCP and uses the cable whenever it
can, so `set wifi.ssid` and `set wifi.pass` are worth typing only as a fallback
for when the cable cannot carry — and there is no key for the cable at all: no
address, no name server, no preference. `status`' `cable` and `link` lines say
what the port has and which link carries
([`docs/console.md`](docs/console.md)). The token comes from the exit node's registration page on
meshmaster.dk (`/exit-nodes/new`) and is kept in NVS; the server is
`https://meshmaster.dk` unless `meshmaster.url` says otherwise (a staging
installation, a test stack behind a certificate the board can verify). A board
from nothing:

```console
> status
firmware  meshmaster-agent 0.0.0-dev on MeshCore companion-v1.18.0 (81dbae59)
board     heltec_v3, Power-on reset, up 0d 00:00:41
identity  7f3a9c02e1b44d9a0f6c2b7d8e9a1c3f5d7b9e0a2c4e6f8a0b1c2d3e4f5a6b7c
radio     869.618 MHz, bw 62.5 kHz, sf 8, cr 8, tx 22 dBm; companion role, no repeat; receiver reset every 4 s
frames    rx 3 (advert 2, grp-txt 1, txt 0, ack 0, path 0, trace 0, other 0), tx 0, noise floor -112 dBm, frame log off
wifi      off, wifi.ssid is unset, mac 34:85:18:1a:2b:3c, name meshmaster-2b3c
time      no time (sntp not started, no link)
server    not configured (meshmaster.token unset)
flood     scope dk, answered scoped 0 / unscoped 0 / none 0 since boot; the second flood of a transaction goes unscoped
observer  off: no slot configured (set mqtt1.preset ...); slot 1 none (preset is none); 3 frame(s) heard while off
heap      free 203980, min ever 200772, largest block 110580
log       level info, frames off, oled on
> set wifi.ssid Twinoak
ok wifi.ssid
> set wifi.pass ********************
ok wifi.pass
> set meshmaster.token mma_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
ok meshmaster.token
> get meshmaster.token
meshmaster.token set
> get wifi.pass
wifi.pass set
> get
wifi.ssid Twinoak
wifi.pass set
meshmaster.url unset (https://meshmaster.dk)
meshmaster.token set
radio.freq unset (869.618)
radio.bw unset (62.5)
radio.sf unset (8)
radio.cr unset (8)
radio.tx unset (22)
agc.reset.interval unset (4)
log.level unset (info)
log.frames unset (off)
display.timeout unset (0)
flood.scope unset (dk)
flood.unscoped unset (retry)
lat unset
lon unset
mqtt.origin unset
mqtt.iata unset
mqtt.owner unset
mqtt.email unset
mqtt.neighbors unset (on)
mqtt.neighbors.interval unset (24)
mqtt1.preset unset (none)
mqtt1.server unset
mqtt1.audience unset
mqtt1.topic unset
mqtt1.username unset
mqtt1.password unset
mqtt2.preset unset (none)
mqtt2.server unset
mqtt2.audience unset
mqtt2.topic unset
mqtt2.username unset
mqtt2.password unset
> set radio.tx 23
error: radio.tx: out of range, -9..22
> set meshmaster.url http://meshmaster.dk
error: meshmaster.url: the scheme must be https://
> status
firmware  meshmaster-agent 0.0.0-dev on MeshCore companion-v1.18.0 (81dbae59)
board     heltec_v3, Power-on reset, up 0d 00:03:10
identity  7f3a9c02e1b44d9a0f6c2b7d8e9a1c3f5d7b9e0a2c4e6f8a0b1c2d3e4f5a6b7c
radio     869.618 MHz, bw 62.5 kHz, sf 8, cr 8, tx 22 dBm; companion role, no repeat; receiver reset every 4 s
frames    rx 32 (advert 23, grp-txt 6, txt 0, ack 0, path 0, trace 0, other 3), tx 3, noise floor -112 dBm, frame log off
wifi      connected to Twinoak, 192.168.1.20, rssi -61 dBm (1 connects, 0 drops), mac 34:85:18:1a:2b:3c, name meshmaster-2b3c
time      2026-09-28T12:03:14Z (sntp)
server    https://meshmaster.dk: config ok at 12:03:14, agent 17 "Window at Grenaa", transport onboard, budget 2/min gap 20 s, poll 30 s, root ISRG Root X1
heartbeat last at 12:03:16, 4 answered, poll 120 s; 20 observation(s) posted, 3 waiting, 0 dropped
jobs      2 run, 3 transaction(s); last job 12346 telemetry ok after 1 tx
flood     scope dk, answered scoped 2 / unscoped 0 / none 0 since boot; the second flood of a transaction goes unscoped
observer  off: no slot configured (set mqtt1.preset ...); slot 1 none (preset is none); 32 frame(s) heard while off
heap      free 160104, min ever 152280, largest block 90112; after the tls call 160104
log       level info, frames off, oled on
> mesh
adverts   23 heard, 3 waiting to be posted (ring 64), 0 dropped, 0 undecodable
frames    rx 32, tx 3, overheard 6 (counted, never read)
last five newest first: key, name, role, hops, snr, rssi, heard
  a1b2c3d4e5f6  Grenaa Chimney #1                repeater   0 hop(s)  snr 7.25  rssi -84  41 s ago
> server
state     running
heartbeat last 12:03:16 (65 s ago), 4 answered; jobs waiting no
next      in 55 s (poll 120 s, budget 2/min gap 20 s)
batch     last 12:04:19, 20 item(s); 1 batch(es), 20 observation(s) posted
pending   3 of 64 in the ring, 0 dropped, 23 heard in all
jobs      1 claim(s), 2 job(s) run, 0 claim(s) unanswered; `jobs` prints the last ten
errors    overheard 6, wifiReconnects 0, httpFailures 0, observationsDropped 0, resultsDropped 0, reboots 0; `errors` has the rest
requests  8 in the last minute of the 120 the policy allows, 0 held back; 0 batch(es) refused
> jobs
budget    2/min, gap 20 s; 3 transaction(s) sent, 20 s waited for the budget
claims    1 made, 2 job(s) run, 0 result(s) not taken first time
buffer    0 result(s) waiting of 8, 0 of 12288 bytes; 0 dropped, 2 held in all
types     status, telemetry, neighbours, config.read, config.apply, cli, trace, discover, advert.request, clock.sync, password.set, acl.set, reboot
last ten  newest first: id, type, outcome, transactions, when
  12346    telemetry   ok            1 tx  12:05:11
  12345    status      ok            2 tx  12:04:48
> reboots
this boot Power-on reset, up 0d 00:05:41; watchdog 90 s on the loop task
counted   0 restart(s) since the last power cut, 0 of them this firmware's own
log       empty: the RTC memory did not survive, which is what a power cut looks like
last five none remembered
```

Between the `set` lines and the second `status`, the log on the same port says
`wifi: connected`, `clock: ... from sntp`, `server: config ok ...` and
`observations: N posted` as they happen. The value of a secret is typed once,
echoes as asterisks, and is printed by nothing afterwards; the two `error:`
lines are what a wrong value gets. Every `set` takes effect at once, so no
reboot is part of provisioning. The session above is replayed by the native
tests against the parser, reply for reply.

### Flood scope

Nothing to type: **`flood.scope` is `dk` out of the box**, which is the Danish
standard's region, and only an installation outside that standard changes it.

A *flood* is what this board sends when it has no path to a repeater — a login,
and path discovery — and nothing else; the direct-routed traffic that is most of
what MeshMaster sends is unaffected, because a repeater only checks the scope of
a flood. A stock repeater forwards an **unscoped** flood only while its wildcard
region allows flood and only for `flood.max.unscoped` hops (15 under the Danish
standard today, and the firmware's own comment names the day it is 0, where such
a flood dies at the first hop). A **scoped** flood is forwarded only by a
repeater whose region map holds that scope — `dk` on every repeater that follows
the standard, and *not* on one with no region map at all. So the first flood of a
transaction carries `dk` and the second drops it, and `status` counts which one
was answered:

```console
> get flood.scope
flood.scope unset (dk)
scope     dk: key 4a447e7539b0418bd14cf28aa8241529 (sha-256 of "#dk", first 16 bytes; public by construction), example payload -> transport code 0x234b
> set flood.scope dk-aarhus
ok flood.scope
> set flood.scope *
ok flood.scope
> set flood.unscoped never
ok flood.unscoped
```

`*` is every flood with no transport code at all; `never` turns off the unscoped
second try, for the day unscoped floods stop being forwarded. A scope is a
region **name** and never a key — a public region's key is the first sixteen
bytes of SHA-256 over `#name`, so it is public by construction and `get` prints
it — and a private region (`$name`) is refused. `status`'s `flood` line is the
whole of it:

```
flood     scope dk, answered scoped 41 / unscoped 3 / none 2 since boot; the second flood of a transaction goes unscoped
```

That `unscoped 3` is the point: it is what says, in numbers rather than by
guess, the day the second try has stopped finding anything. The same figures go
to meshmaster.dk in the heartbeat, which shows them and configures nothing — the
scope is set here and nowhere else (meshmaster.dk's D-47).

## What the display says

**On a board that has one.** The ThinkNode M7 has no panel, nothing of one is
built into its image, `status`' last line reads `oled none` and
`display.timeout` is not one of its keys — everything in this section is a
Heltec's.

The OLED **stays on**. Four lines, written for the window a board is mounted in,
redrawn once a second:

```
ID: 46F6     12:03:14
WiFi: yes Online: yes
Heartbeat: 12:03:14
Idle, last 12:34:56
```

Line one is the first four characters of the companion key — the prefix
meshmaster.dk shows an exit node by — and the clock, or `no time` until it is
set; `no identity` alone when the radio made none. Line two is the two
questions worth asking at a glance: *WiFi* is the link, *Online* is whether the
last call to meshmaster.dk was answered. Line three is when the server last
heard from this board, `Heartbeat: none` until the first — and, once an observer
slot is configured, `HB 12:03:14  MQTT 2/2`: the broker connections up, over the
slots configured ([`docs/observer.md`](docs/observer.md)). Line four is what it
is doing — `Job 1234 acl.set` while a job is on the air, `Idle, last 12:34:56`
otherwise, `Idle, no jobs yet` before any — and when it is doing nothing
because something is wrong, which of the four it is: `token revoked/wrong`
after a 401, `no wifi` when the link is down, `no token: set it` when the link
is up and no token has been set, `no server: retry 30s` while there is a wait
before the next call — a doubling backoff, or the `Retry-After` a deploy's 503
named. Line two's *no* says something is wrong; line four says what, and
*Online* is `no` through a `Retry-After` hold as it is through a backoff.

A **click on the PRG button** (GPIO 0) toggles the panel: off when it is on, on
when it is off. `display.timeout` is the seconds of no button press after which
it goes dark, and its default is **`0`**, which never turns it off;
`set display.timeout 300` is the five minutes this firmware did before and takes
effect without a reboot. Holding PRG through a reset is the chip's bootloader
and has nothing to do with either.

## What you should see on meshmaster.dk

A provisioned board is an ordinary exit node with an extra word. Within one
poll interval of the first heartbeat, `/exit-nodes` shows the row **online**,
and where another exit node's transport column says `serial` or `tcp` this one
says **onboard · Heltec V3** (or **Heltec V4**, or **ThinkNode M7**) — the transport and the `board`
its heartbeat reported ([UI §6](https://github.com/twinoak/meshmaster.dk/blob/master/spec/UI.md#6-exit-nodes)).

Its page, `/exit-nodes/{id}`, is filled in from the heartbeat and from nothing
else:

- **Agent version** the firmware's own (`meshmaster-agent 0.1.0+abc1234`, or
  `0.0.0-dev` from a local build), **Firmware** the MeshCore release this image
  is built from (`companion-v1.18.0`) and **Board** `heltec_v3`. On a board
  the companion firmware *is* the firmware, so the two lines together are the
  string `status` prints.
- **Companion key** the board's own identity, the 64 hex characters `status`
  shows. It is made once from radio noise and kept in SPIFFS, so it survives a
  reflash and an `erase confirm`; if it ever changes the server flags the exit
  node and suspends admin routing through it until the owner confirms the new
  key, which is
  [EXIT-NODES §10](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#10-exit-node-lifecycle-and-health)'s
  *Replace* and is the reason `erase confirm` keeps the identity.
- **Radio** `869.618 MHz, BW 62.5, SF8, CR8` — the `radio.*` settings, read
  from the board and not from the registration form. A radio that differs from
  the `network.radio` setting raises the page's warning, which is the point of
  reporting it.
- **Job types** all fourteen of API §3 — the four reads, `discover`, `acl.set`
  and `config.read`, the six that change a repeater: `config.apply`, `cli`,
  `advert.request`, `clock.sync`, `password.set`, `reboot`, and `route.flood`,
  which is one flooded login and nothing else on the air so that a route survey
  can read which way a flood reaches a repeater — and **queue depth** 0.
  Routing requires the type advertised, so the server sends these
  and nothing else; a job of any other type is answered `unsupported` at no
  transaction. Every admin job carries the repeater's admin password in the
  claim, and a `password.set` the new one beside it; each lives in one fixed
  buffer for the length of the job and is zeroed when the job ends, whatever it
  came to (`lib/agent-core/include/agent/Credentials.h`). Every admin session on a repeater this
  exit node holds a grant on ends with `setperm <own key> <granted level>`, so
  the entry the association made is read-only again when the job is over — a
  `password.set` sends it after its password line and then drops the session,
  and a `reboot` sends none, because nothing answers after it. A write is sent
  **once**: an apply's commands in order with strictly increasing sender
  timestamps, stopped at the first refusal or silence, and the region loader's
  terminator sent even when the sequence dies (`lib/agent-core/include/agent/ConfigApply.h`).
- **Error counters** `overheard` (frames of the mesh's own chat this board
  discarded unread — a large number is a busy public channel, not a fault),
  `wifiReconnects` (the name on the wire, and since task p1.28-82 the count of
  connections of **any** kind of link — a cable that came up, a WiFi network
  that was joined, a change from one to the other), `httpFailures`,
  `observationsDropped` (adverts the RAM ring had to drop because the server or
  the link was away), `resultsDropped` (the same for job results) and `reboots`
  (restarts this firmware asked for itself, because the server had been
  unreachable against a live link for an hour and a half). `errors` on the console prints all six with the
  counters that never leave the board beside them, and `reboots` says why each
  restart happened.

And, **only if you turned the observer on**, an **Observer** card: the region it
publishes under and one row per slot — *slot 1 · meshview — connected since 4
minutes ago*, the broker, *1420 published, 3 dropped*, and the slot's last error
when there is one — with an **Observer** column of *connected over configured*
(`2/2`) in the list. MeshMaster shows that state and **configures none of it**,
and it neither relays nor stores a single published packet: what a slot sent is
between this board and that broker
([D-46](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md),
[`docs/observer.md`](docs/observer.md)). The card is drawn only for an exit node
that has reported an observer, and it disappears a day after one is switched off.

And **Unknown nodes** fills up. Every advert the radio hears becomes one
observation — the public key, the path and hop count it arrived by, the SNR and
RSSI, and the name, position and role the advert carried — posted in batches of
twenty, or every sixty seconds if fewer have come in. A key the register
already knows teaches that (exit node, repeater) pair a path; a key it does not
appears under `/unknown-nodes` with the hops it was heard at, ready to be
adopted. At a window this starts within a few minutes.

And the jobs get answered. A repeater associated with this exit node, on its
schedule or on a press of **Read now**, produces a claim of up to two jobs; each
is one login and one request or two, paced by the budget the heartbeat carried,
and its reading is on the repeater's page within a poll interval. The job's row
shows the outcome, the transaction count, the path used and the round trip, and
its `log` says the same things the console printed — **one entry per line**, as
the .NET agent sends it, so *The agent's log* on the job's page reads line by
line. A log that fills its kilobyte keeps the end and drops whole entries off
the front.

What the page will *not* show is anything the mesh said: a message is counted
under `overheard` and dropped unread. The console's **`tx`** is the other half
of it — it counts one packet per transaction and nothing else, so `jobs` and
`status` have to agree, and a `tx` larger than the transactions `jobs` counted
is the bug this rail exists to catch.

## Where CI runs

**On GitHub's runners, every job of every workflow.** Not at home, and that is a
decision rather than an omission.

| Workflow | What it does | `runs-on` |
|---|---|---|
| [`ci.yml`](.github/workflows/ci.yml) | every pull request and every push to `master`: the board matrix, the native tests, the library, the fixtures | `ubuntu-latest` |
| [`upstream.yml`](.github/workflows/upstream.yml) | the weekly MeshCore check | `ubuntu-latest` |
| [`release.yml`](.github/workflows/release.yml) | *Run workflow*: the images people flash, the manifest and its signature, the Release, and the pull request that moves the version on ([`docs/release.md`](docs/release.md)) | `ubuntu-latest` |

`release.yml` is the one workflow here with a secret: `RELEASE_SIGNING_KEY`, the
private half of the key a release's manifest is signed with. It reaches the
signing step through the environment and through nothing else — no argument,
which would be in the process table, and no file, which would be one `git add`
from being committed — and nothing prints it. A secret is never given to a
workflow a fork's pull request can start, and none of these is one. A **dry
run** needs no secret at all: it signs with the specification's public test key,
which signs nothing that is published.

Twinoak's other repositories — meshmaster.dk, the repeater firmware — moved
their CI home in October 2026, to self-hosted runners on Thomas's Unraid box
(`myoung34/github-runner`, the containers `unraid-1`…`unraid-5`, labels
`self-hosted` and `unraid`), because GitHub-hosted minutes got out of hand.
**This repository is public, and that changes both halves of the sum.**

**Running here costs nothing.** [Actions on standard GitHub-hosted runners are
free in a public repository](https://docs.github.com/en/actions/concepts/billing-and-usage),
so this repository's CI has never spent a credit of the organisation's. The
minutes that got out of hand were the private repositories', which is where
moving home paid. There is nothing here to save.

**And a public repository is the one place a self-hosted runner must not be.**
Anyone may fork this repository and open a pull request, and a pull request can
change a workflow file; on a self-hosted runner that pull request's code would
run on the Unraid host, with its docker socket, its LAN and its Tailscale.
GitHub's own guidance is that
[self-hosted runners "should almost never be used for public repositories"](https://docs.github.com/en/actions/security-for-github-actions/security-guides/security-hardening-for-github-actions#hardening-for-self-hosted-runners).
A runner group reaches a public repository only when its *Allow public
repositories* is ticked, and in this organisation it is not — which is what
stops it today, from outside the repository. The guard below is what stops it
from inside.

**If this repository is ever made private**, the sum changes back and the move
is already written: commit
[`dc0861b`](https://github.com/twinoak/twinoak.meshmaster.exitnode-firmware/commit/dc0861b)
(*CI runs at home, the release does not*) puts `ci.yml` and `upstream.yml` on
`[self-hosted, unraid]`, leaves `release.yml` away from home because a
self-hosted runner keeps its toolchains between jobs, skips the caches at home
with `if: runner.environment == 'github-hosted'`, and carries the guard the
other way round. It is not a clean `git revert` — the commits after it on the
same branch edit the same lines — but it is the whole of the move in one diff,
with a commit message explaining each half. What it needs beyond itself is `g++`
and `cmake` on the runner image, which nothing in a job installs (below).

**Neither half may move by accident.** The first real step of `ci.yml`'s native
job is [`tools/check-runners.py`](tools/check-runners.py), which reads every job
of every file in `.github/workflows/` and fails — naming the file, the line and
the job — when one runs on a `self-hosted` label (whatever other label is beside
it), when one names a runner by a label that is not GitHub's, when a job has no
`runs-on` at all, or when its `runs-on` is an expression that could evaluate to
anything. The rule and the reason for it are at the top of that one file, and
`--self-test` runs it against ten planted workflows: nine it must refuse and one
it must accept.

**What a runner must have** is short, because a GitHub-hosted `ubuntu-latest`
has all of it: `actions/setup-python` (Python itself comes from the step, into
the tool cache), **pwsh** (the fixture check and `upstream-check.ps1`), **gh**
and **jq** (`release.yml`'s wait for a green `ci`, `upstream.yml`'s pull
request), **node** (every `actions/*` step), **git**, **g++** and **cmake** (the
native tests, the library's five host compiles, and the ESP-IDF component file),
and `curl`. The list is here for the day the move of `dc0861b` is taken back: a
self-hosted image is where two of them, `g++` and `cmake`, are not a given.

**One habit kept from the move anyway.** `upstream.yml` writes its blobless
clone of MeshCore and its pull request body to `$RUNNER_TEMP` rather than to a
fixed path in `/tmp`. `$RUNNER_TEMP` is per-job and emptied when the job starts,
so a second run cannot trip over what a first one left behind — which is true on
a hosted runner that is new every time as well, and would be the difference
between green and red on one that is not.

## Keeping up with MeshCore

MeshCore is a dependency pinned at one commit (`[meshcore]` in
`platformio.ini`): `companion-v1.18.0`, `81dbae59`, the commit the field
repeater runs. It moves, and this firmware is meant to move with it, in three
tiers — a weekly workflow that opens the bump as a pull request, one command
that turns a red bump into a task, and the rare wire-protocol change that is a
meshmaster.dk change first. [`docs/upstream.md`](docs/upstream.md) is the page.

## The tasks

[`tasks/phase-1/README.md`](tasks/phase-1/README.md): six tasks from a board
that boots to an exit node that stays up, run unattended by
`tasks/run-all.ps1`, one headless session each. The repository itself was pile
4.2's task 65 in
[twinoak/meshmaster.dk](https://github.com/twinoak/meshmaster.dk/blob/fbf4625a0352663e1c26bd6877e45e6c555d4f7c/tasks/phase-4.2/65-bootstrap-the-firmware-repo.md).

| # | Task | Milestone |
|---|---|---|
| 01 | [the-board-speaks](tasks/phase-1/01-the-board-speaks.md) | boots, serial CLI, WiFi, time, TLS to meshmaster.dk with the token; nothing on the air |
| 02 | [an-exit-node-with-no-jobs](tasks/phase-1/02-an-exit-node-with-no-jobs.md) | **milestone 1**: registered, heartbeating, reporting adverts |
| 03 | [the-read-jobs](tasks/phase-1/03-the-read-jobs.md) | status, telemetry, neighbours, trace |
| 04 | [logins-and-the-config-read](tasks/phase-1/04-logins-and-the-config-read.md) | discover, acl.set, config.read; passwords in RAM only |
| 05 | [the-writes](tasks/phase-1/05-the-writes.md) | config.apply, cli, advert.request, clock.sync, password.set, reboot |
| 06 | [a-node-that-stays-up](tasks/phase-1/06-a-node-that-stays-up.md) | watchdog, reconnect, buffering, [the field runbook](docs/field.md), the Heltec V4 |

## What a session can and cannot check

A session can **build** (all three boards), run the **native** tests, and read
the MeshCore source it builds against (on disk under `.pio/libdeps/<env>/MeshCore`
after a build). It cannot flash a board or hear a radio — and for the ThinkNode
M7 nobody involved has one at all, so everything that board does on the air, on
its LEDs and on its console is still unread. Every task therefore ends with a *Not
verified here* list that is Thomas's to walk with the board on the bench, and
the firmware prints enough on its serial console that the walk is a matter of
reading.

## Rails that hold in every task

- **TLS is verified.** Every certificate chain is checked against a bundled
  root (ISRG Root X1 for meshmaster.dk's Let's Encrypt chain, ISRG Root X1 and
  X2 for the observer's brokers, and the ESP32 core's certificate bundle beside
  them); no client is ever told to accept an unverified chain, and a native
  test greps the tree for the calls and flags that would tell it so
  (`test/test_tls_policy`).
- **Secrets stay where they are.** The agent token lives in NVS and is printed
  by no command (`get meshmaster.token` says *set*); a repeater's password lives
  in RAM for the job and is overwritten after (a test reads the bytes back, and
  another greps the modules it passes through for the NVS and file APIs); the
  serial log redacts as the .NET agent does, and `log.frames on` prints a login
  that carries a password, and a `password` line and its echo, with their
  bodies as `*` (`lib/agent-core/include/agent/Credentials.h`). `dump` prints the log ring, which
  holds the bytes the port already printed and no others. Flash encryption is
  documented as the owner's choice, not assumed.
- **Nothing the mesh says is logged as text.** Overheard channel and contact
  messages are counted and dropped, never printed; an advert's name is read on
  demand with `mesh` and never logged. `log.frames on` prints the bytes of a
  job's own frames — the login, the request, the reply — and of nothing else.
  `MESH_PACKET_LOGGING` and `MESH_DEBUG` stay off, whatever upstream's examples
  do.
- **One send per command.** A `set` sent twice is a change made twice: single
  send, strictly increasing sender timestamps, the region loader's terminator.
- **Every call that erases or writes flash is in the one file named for it.**
  Adding a board's second application slot means writing the partition table's
  own sector, which the ESP-IDF refuses and, as the Arduino core configures it,
  aborts the board over — so that guard is off for the whole image
  (`tools/check-sdkconfig.py` carries the key and the reason). What it used to
  do is done by three files instead, and by no fourth:
  `src/platform/TableFlash.cpp` holds the raw-flash calls with the address and
  the length as constants of its own and refuses every call outside that one
  sector; `src/platform/OtaSlot.cpp` holds the framework's OTA writer, bounded
  by the application partition that is **not** running; and
  `src/platform/BootChoice.cpp` holds the call that changes which slot a board
  boots and the two that write the running image's verdict into `otadata`,
  which between them decide which of two firmwares a board comes back as. A
  native test walks `src/` and `lib/` and fails when one of those calls is
  anywhere but the file named for it — in another of the three included — and
  when any file but that one defines `verifyRollbackLater()`
  (`test/test_flash_writes`). The same rail holds the one *reading* call that
  picks a raw address rather than a partition: the firmware maps the table's
  sector into memory once at boot to hold the flash driver's bytes against the
  map's, and the file that picks that page is the file that picks the sector.
- **A new firmware is kept only when it has reached the server.** An image
  switched to runs **on trial** for ten minutes from its boot, and it is kept
  only when all three of these have been seen in that one boot: the mesh
  started, the link up with the clock set off the network, and a heartbeat
  answered `2xx`. Then, and at no moment before, it is marked valid. Ten
  minutes without them — or a crash, the watchdog or a power cut during
  them — and the old image runs again without anybody's help: the bootloader
  undoes an image that is still pending at a reset, and where a board's
  bootloader does not, the firmware sets the boot choice back itself. The
  Arduino core would mark a pending image valid before `setup` ran; it is told
  not to, in the one file that owns the boot choice
  (`src/platform/BootChoice.cpp`), so the three conditions and nothing else
  decide. What happened is written down — the
  versions either side, the time, and a journal of every step — and survives
  both restarts, so `update` can say *committed* or *rolled back: no link*
  afterwards (`src/update/Trial.h`, `test/test_trial`).
- **An update is started by a person, on the server or at the console, and by
  nothing else.** A release existing starts nothing, and neither does a schedule
  or the server by itself: either somebody types `update apply` at this board's
  console, or somebody presses *Update* for this board and one release on
  meshmaster.dk — which the server then puts in the reply to this board's next
  heartbeat, and the board does the steps in order by itself and posts one result
  (`src/update/Ask.h`, `test/test_update_ask`). An ask is taken once; while one is
  in hand no job is claimed, and a job that was already running is finished
  first. A build that trusts no release key tells the server nothing and takes no
  ask at all, because it could believe no signature.
- **It stays up, and says why when it did not.** A task watchdog on the loop
  that is also the network, a deliberate restart when the server has been
  unreachable against a live link for an hour and a half, and the last five
  reasons in RTC memory for `reboots` to print (`src/Health.h`). What the
  server was away for is buffered in RAM — bounded, oldest dropped, counted,
  and posted late with the bytes it was written with — and a job whose lease
  ran out while it waited is not put on the air at all. Every bound has a
  native test (`test/test_buffers`), and so has every answer the server can
  give and the wait it earns (`test/test_server_policy`): a 503 that carries
  `Retry-After` is believed to the second, and once the link is up and the
  clock came off the network the backoff stops doubling at **two minutes**,
  because then the only thing not answering is the server.
- **No function of ours puts more than 1 024 bytes on the stack, and the board
  says how much of the loop task's is left.** Everything `setup()` and `loop()`
  do runs on one FreeRTOS task — the console's command, the mesh, the agent's
  call, the TLS handshake, a release's signature, the fetch of a 1.4 MB image —
  and that task has 16 384 bytes (`CONFIG_ARDUINO_LOOP_STACK_SIZE`,
  `tools/check-sdkconfig.py` carries the key and the reason). Every board build
  compiles with `-fstack-usage` and `tools/check-frames.py` reads what the
  compiler wrote: a frame of ours over the limit fails the build, and so does one
  the compiler could not bound at all. An exception is a line in that file with
  today's size as its ceiling and a reason, and `src/update/` may have none.
  0.7.3 is why: one function there put 2 864 bytes on the stack inside one that
  put 5 696 there, on the 8 192 the task had, and the board restarted for ever
  before anything was written. The boot's last line and `status`' `stack` line
  say the least that was ever free, so the next one of these is read off a window
  rather than off a panic (`src/platform/LoopStack.h`, `test/test_loop_stack`).
- **A board's address on the network is the chip's, and its name is its own.**
  Nothing under `src/` or `lib/` sets a MAC: an interface's address is the one
  burnt into the chip's eFuse — the station's as it stands, and the Ethernet
  port's derived from it by the ESP-IDF — which is why both survive a reflash, an
  `erase confirm` and an update, and why a reservation in a router can be made by
  either. A native test walks both trees for every call **and field** that would
  choose one instead — the ESP-IDF's five, the Arduino core's wrapper, and the
  two the CH390 Ethernet library offers — and fails on any of them, planted files
  and all. The *name*
  is the half a firmware may choose, and each board announces one of its own:
  `meshmaster-` and the last four hex digits of that address, handed over before
  the first `WiFi.mode(WIFI_STA)`, which at the pinned Arduino core is the one
  call that puts a name on the station's netif and so into its DHCP request.
  Nothing stores it and no `set` reaches it; `status` prints it beside the
  address (`src/net/Hostname.h`, `test/test_hostname`).
- **Path hashes are two bytes or more, never one.** Wherever this firmware
  chooses a path-hash width - every flood it originates
  (`AgentMesh::kFloodPathHashSize`), a trace it builds, anything a later task
  adds - the width is at least two bytes. One-byte hashes let two repeaters
  that share a first byte both repeat a direct packet, and the first bench
  showed a five-hop path of them. A path learned from a reply keeps the width
  it was learned at, and so does a path the server sends - the library never
  widens one, because the extra byte of a narrow hop belongs to no node. **A
  trace to a direct neighbour is at the board's width**: there is no learned
  hop there, the only hash is one computed from the repeater's key, and the
  mesh is asked for the number (`IMesh::floodPathHashSize`, task p1.10-39).
  It was one byte until then, which is how job 20005 reported an `86` that
  three repeaters within earshot could have sent. Thomas, 3 October 2026, for
  all MeshCore work
  ([D-33](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md#3-new-decisions)).
- **The observer publishes, and tells MeshMaster only its state.** The raw
  bytes the radio heard go to the brokers this board's owner configured and to
  nobody else; nothing in this firmware decodes them, logs them or shows them.
  What travels to meshmaster.dk is the **state** of each slot — the preset, the
  broker, a state word, since when, published, dropped, the last error — and
  not a packet, not a byte of one, not the radio's numbers for one and not a
  count of them per key. It is off until an `mqtt1.preset` is set here, it is
  configured here and never from MeshMaster, and a slot gives way rather than
  letting the MeshMaster uplink fail for want of memory
  ([`docs/observer.md`](docs/observer.md), *Privacy, in one place*).
- **The contract is the .NET agent's.** Every envelope is checked against
  `MeshMaster.Contracts`' fixtures, copied byte for byte into
  [`tests/fixtures/contracts/`](tests/fixtures/contracts/README.md), and every
  reply a repeater sends is read from the transcribed frames of
  [`tests/fixtures/companion/`](tests/fixtures/companion/README.md). A
  difference is a bug in the firmware, not a second dialect.

## Licence

MIT — [`LICENSE`](LICENSE), the one GitHub wrote when the repository was created
(holder: *twinoak*; twinoak/meshmaster.dk's says *Thomas Eg*, and both are the
same person's). MeshCore is MIT too and is a dependency, not a fork: nothing of
its tree is vendored here.

**One image links a copyleft library.** The `thinknode_m7` image — and no other —
links `liamcottle/ESP32-CH390` at commit `47b401f1`, the driver for that board's
CH390 Ethernet chip and the one MeshCore's own ThinkNode M7 build uses. It is
**LGPL-3.0-or-later** (its `README.md`, `LICENSE` and `NOTICE` at that commit; it
is a port of Espressif's Apache-2.0 `esp-eth-drivers/ch390`, relicensed by its
author, and Apache-2.0 permits that). The pin is one line in `platformio.ini`'s
`[libs].ethernet` and is taken by `[env:thinknode_m7]` alone; no source of this
repository is derived from it and no other board's image contains it.

What the LGPL asks of somebody who hands that image to another person is that
they can replace the library in it. **This repository and its build are that**:
`platformio.ini` names the library, the commit and every flag the image is built
with, `pio run -e thinknode_m7` reproduces the image on the toolchain the file
pins, and the two files that use the library — `src/net/EthLink.h` and
`src/net/EthLink.cpp` — are MIT like the rest of `src/`. Changing the line in
`[libs].ethernet` to another commit, or to a fork, and building again is the whole
of it. A release's `.bin` for that board carries the library statically linked;
the release's page links this repository at the tag it was built from
([`docs/release.md`](docs/release.md)).

The two Heltec images contain no file of it: `src/net/EthLink.*` is compiled only
under `MESHMASTER_ETH_CH390`, which `[env:thinknode_m7]` alone defines.
