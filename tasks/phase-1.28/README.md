# Phase 1.28 — a third board: the ThinkNode M7

Written on 9 December.

**What Thomas asked, 9 December.** Whether an exit-node image for the Elecrow ThinkNode
M7 is viable, and then: *the person asking for it already have the ThinkNode M7 on hand
and plans to use it due to it having Ethernet with PoE, so that needs to go first. I
think we should create tasks for creating an additional buildtarget besides Heltec
V3/V4.*

**The board.** An ESP32-S3 with 8 MB of flash and octal PSRAM, an LR1110 radio, a CH390
Ethernet port on SPI with PoE, two LEDs and a button. No display, no battery. MeshCore
has `variants/thinknode_m7` at this repository's pin, and this firmware reaches a radio
only through MeshCore's wrapper.

**What he decided, 9 December.**

- **The Ethernet driver is the library MeshCore's own M7 build uses,**
  `liamcottle/ESP32-CH390`, whose README says LGPL-3.0-or-later. It is linked into the
  M7's image and no other; this repository's source stays MIT.
- **Cable first, WiFi fallback.**

**What this pile builds.** 81: the board builds and is an exit node over WiFi. 82: one
seam between the network and everything that uses it, with nothing changed on a Heltec.
83: the cable behind that seam, and the rule for which link carries. 84: the M7 in the
release, and a sheet for the person who has the board.

**And one thing that is not the M7's.** Thomas, the same day, on meshview.dk's observers
page: the *Firmware* and *Client* columns are full of text for a MeshMaster exit node.
85: the firmware is the MeshCore the board is built from, the client is the agent, and
it rides this pile's release.

**Nobody here has the board.** Each task says what a build could not show, the person
who has an M7 is the bench, and the release's notes say so for the M7 until their
console's lines have been read.

**Chosen by me, his to change before the run:**

- **One interface at a time.** WiFi is started only while the cable cannot carry, and
  stopped when it can again. One route, and never a question of which link a packet
  took. Falling back therefore takes as long as joining WiFi takes.
- **The address is by DHCP,** and no key sets anything about the cable.
- **The M7 is in the next release,** named in its notes as a board nobody releasing it
  has run.
- **CI builds a third board,** one more build job a run. The checks `master` requires
  stay the two they are.
- **The transmit power's fallback is upstream's for the variant.**

**This pile does not wait for MeshCore 1.19.** Pull request #95 is red (read on 9
December): 1.19's Heltec variants include a `UITask.h` this firmware does not have, which
is a sync task of its own (`docs/upstream.md`, tier two). At 1.19 the M7's variant has
the same flags, the same Ethernet pins and the same library commit as at the pin. If the
pin moves first all the same, the tasks read the variant at the pin they find.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 81 | [a-third-board](81-a-third-board.md) | — | `[env:thinknode_m7]` from MeshCore's variant, unedited; octal PSRAM found; the V3's partition table; no panel and no `display.timeout`; a profile chosen by the board's name; the radio's calls read for the LR1110; CI builds three |
| 82 | [a-link-is-a-link](82-a-link-is-a-link.md) | 81 | the server's client, the observer, the trial, the fetch and the clock ask *the link*; `WifiLink` is one; a Heltec does what it did |
| 83 | [the-cable-first](83-the-cable-first.md) | 81, 82 | the CH390 library in the M7's image only, its licence written down; the cable as a link; cable first and WiFi fallback as a table tested on the host; `status` says which carries |
| 84 | [the-release-carries-three](84-the-release-carries-three.md) | 81, 83 | a third image in the release and its manifest; the notes name what nobody has run and what the M7 links; first install on an M7; the sheet for the person with the board |
| 85 | [a-firmware-and-a-client](85-a-firmware-and-a-client.md) | — | the observer's status message says `v1.18.0-81dbae5` as its firmware and `meshmaster-agent/<version>` as its client, and the token's `client` with it; nothing else of either message moved |

```powershell
.\tasks\run-all.ps1 -Phase '1.28'
```

## Models

- **Opus**: 81, 82, 83, 84, 85.

## Afterwards (Thomas)

- **Release** (0.7.11), and merge the pull request it opens before the next pile runs.
- **One Heltec first.** Task 82 moved what every board's network goes through: update
  one board from this release and see it kept before the others get it.
- **The person with the M7** gets the release's page and the sheet (`docs/field.md`).
  They register the exit node on meshmaster.dk themselves and type its token; the first
  flash is over USB.
- **Their console's lines** come back to you, and I read them into the follow-ups.
- **meshview.dk's two columns** once a board runs the release, and both of that board's
  brokers still connected: MeshMapper's has not been seen to take a client that does
  not begin `meshcore/`.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
