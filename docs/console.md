# The serial console

The board is provisioned, watched and reset over its USB serial port: 115 200
baud, one command per line, a `>` prompt. Any terminal will do
(`pio device monitor -b 115200`, PuTTY, `screen`). Typed characters are echoed
by the board, so leave local echo off; the value of `set wifi.pass` and
`set meshmaster.token` echoes as asterisks.

The parser is a pure function (`src/console/Parser.cpp`) and every line shape
and every refusal below has a native test (`test/test_console_parser`). The
provisioning session in [`README.md`](../README.md) is replayed by the same
test, so it is the session the console accepts, line for line.

## Commands

| Command | What it does |
|---|---|
| `help` | the commands and the keys, with one line of help each |
| `set <key> <value>` | store a setting in NVS; it takes effect at once (see below). The value is the rest of the line, trimmed; a WiFi name with spaces is fine |
| `get <key>` | print one setting. `wifi.pass` and `meshmaster.token` print `set` or `unset` and never the value |
| `get` | print every setting, one per line, in the order of the table below; an unset key shows its fallback in brackets |
| `status` | a first line in `!!` while this board's partition-table sector holds no table and the firmware is putting the old one back (`update slot`, below) — and nothing at all there otherwise — then firmware, board and reset reason, the public key, the radio and its frame counters, WiFi with this board's own address on the network and the name it announces itself by (below), time and where it came from, the server's last answer, the heartbeat, the flood scope and what each shape has earned (task p1.8-32, below), the observer (its two slots and their states, or why it is off, how many packet messages it has made and how many slots are connected), the settings meshmaster.dk may set and what it last set (task p1.25-78, below), the heap, the loop task's `stack` line (below — the observer's own two tasks' `stack` lines are in `get mqtt.status`), and the uplink's kept connection with what the last call cost (task p1.8-30, below) |
| `mesh` | the adverts heard: how many, how many are waiting to be posted and how many the ring dropped, and the last five with their names, roles, hops, SNR and RSSI |
| `server` | the exit node's loop: the last heartbeat and the next, the last observation batch, the batch that went out and is still waiting for an answer (`batchid`, when there is one), the job counters, and the four error counters the heartbeat itself carries |
| `jobs` | the airtime budget in force and what it has spent, how many claims were made, the fourteen job types this firmware advertises, and the last ten jobs with their outcome, their transaction count and when they ended. A job whose result the server **refused** carries the status it was refused with — *(refused by the server: http 400)* — and a `refused` line counts them; *(not posted)* means the result is still waiting in the buffer |
| `sessions` | the repeater logins the board holds: per repeater the first twelve characters of its key, the class the session serves, the level the repeater granted and its age. A session is a key, a class, a role byte and a time; no secret is in one, and none is printed |
| `errors` | every counter the heartbeat carries, under the name the exit node's page shows it by, with what it means and the figures beside it that never leave the board |
| `reboots` | why this board is running: this boot's reset reason, how many restarts there have been since the last power cut, and the last five with their reason, the time and the uptime they happened at. The log is in RTC memory, so it survives a watchdog reset and a `reboot`, and a power cut clears it |
| `dump` | the last 4 kB of the log, oldest first, whole lines only — a board's answer to the Pi agent's journal. The same bytes the port printed and no others |
| `wifi` | a blocking scan (a few seconds): every network with channel, RSSI and security, then the link's state |
| `reboot` | restart; the reason is noted so that `reboots` after it says *asked for on the console* |
| `update` | the same `!!` first line as `status` while the table sector holds no table, and then three things, read and printed; nothing is written. **`image`** — what this image says it is, read back from the 96 bytes the build placed inside it: the role, the board, the band and the version (`FIRMWARE-MANIFEST.md` §4, [`release.md` §5](release.md)). **`keys`** — the release keys this build trusts a manifest to be signed with, by their ids; `no release key in this build: no update will be taken` is the safe state and means exactly that. **`table`** — which partition table this board runs on: `one` (the table every merged image wrote before task p1.15-57's release: one application slot), `two` (a second slot, `app1`, is there) or `other` (a table this firmware does not recognise), and the application slots it has, with their offsets and sizes. **`other`** — what the slot that is not running holds: the version, the size, the first sixteen characters of the SHA-256 and the release it was fetched from, or `holds nothing this firmware will boot`. It survives a restart (task p1.15-59). **`back`** - what the slot that is **not** running holds, read out of the slot itself and not out of a record: the version its descriptor names, or that it holds an image with no descriptor, or nothing this firmware would boot, or another product for another board - and `update back` under it where that is what the command would do (task p1.16-64). **`trial`** - while a switched image is on trial: each of the three conditions, and the minutes left. **`last`** - how the last update ended, `committed` or `rolled back` with what was missing, with the versions either side and when the switch was made (task p1.15-60). **`asked`** - what meshmaster.dk asked for, if anything: the ask's id, the step it stands at, the release and its size while one is in hand, or how the last one ended and whether the server has its result yet. `this build trusts no release key` there means the server is never offered this board at all (task p1.15-61) |
| `update slot` | add the second application slot to this board's table: erase the one sector at `0x8000`, write the new table, read it back and compare, then say to `reboot`. **The only command here that erases or writes flash**, and it writes that one sector and nothing else — the settings, the identity, the token and the application are all outside it. On a `two` board it says the slot is already there and writes nothing; on an `other` board it refuses in a sentence and says to flash the release's merged image over USB. **A write that fails is tried again**: the new table up to three times, and then the old one, as many times, so that a board whose table will not change is still a board that boots. One of three endings, named in the line below the sentence with the tries it took when it took more than one — `added`, `as-it-was` (the board is exactly as it was, and nothing is lost but the second slot) or `no-table` (neither held; the sector holds no table and the board does not boot if it restarts). While `no-table` stands the firmware puts the old table back once a minute for as long as it runs, and `update` and `status` both begin with a line saying the power must stay on; it goes away by itself when one holds. A power cut while any of it runs leaves a board that needs the merged image over USB before it boots again ([`field.md` §9](field.md#9-updating-a-board-that-is-already-in-the-field)) |
| `update fetch <id>` | fetch release `<id>` from the configured server into the slot that is not running, and judge what was written. `<id>` is the release's number as meshmaster.dk shows it, and nothing but digits is accepted. The command starts the fetch and returns — a file of 1.4 MB is fetched in pieces from the loop, so the mesh, the heartbeat and this console keep working while it runs — and each step and the ending go to the log, which is this same port. The manifest and its signature are fetched and checked **before one byte of an image is asked for**; the image then comes in ranges of 64 kB straight into the slot, and a range that drops is asked for again from where the slot's writing stands - one that stopped short but brought bytes is carried on from there and costs the fetch nothing, and its line says why it stopped ([`field.md`](field.md#a-range-that-stopped-short-and-what-its-line-says)). **Every broker slot is closed while a fetch runs** and opens again when it has ended ([`observer.md`](observer.md#what-it-costs-and-the-order-of-priority)). One of four endings: **`fetched`** with the version, the hash and the bytes; **`check`** with the number 1 to 5 of `FIRMWARE-MANIFEST.md` §5 that refused it; **`fetch`** when the release could not be had (no link, a 404, a redirect, three requests in a row that brought nothing, or a file that cost all the requests one file gets); **`slot`** when this board has no second application slot, which is refused before any request is made. It is also refused, before any request, **while an update is in hand** - a firmware on trial, or one switched to that the board has not restarted into yet - because the slot a fetch writes is then the one holding the image the board would go back to (task p1.15-60). **Anything but `fetched` leaves the slot holding nothing this firmware will boot**: its first sector is erased. Nothing is switched — the running firmware and the boot choice are as they were. Neither this command nor `update` prints a byte of the token or any header |
| `update apply` | switch to the image `update fetch` judged, and restart into it. It is refused in a sentence - and nothing at all is switched - when the other slot holds nothing judged, when the bytes in the slot no longer hash to what the record says was judged, when an update is already in hand, or when this board has no second slot. Otherwise the record of the update is written, then the boot choice, then what waits in RAM for the server is given its one try, and then the board restarts. **The new image then has ten minutes to prove itself**: the mesh started, the WiFi joined with the clock set off the network, and a heartbeat answered `2xx`. All three and it is kept - `update` says `committed`; ten minutes without them, or a crash, the watchdog or a power cut during them, and the old image runs again by itself and `update` says `rolled back` with what was missing. `status` says *on trial* in its first line while it is. A trial that failed and that **nothing could send back** - the framework refused to mark the image invalid and the board came up in it again, with a boot choice that could not be set back either - says `stuck`, never `rolled back`, and names the version that is running: nothing is called rolled back before the board is back (task p1.16-64). Nothing of this needs the network afterwards and nothing of it can be left half done: the record is finished by the boot after the trial, whichever image that is ([`field.md` §9](field.md#9-updating-a-board-that-is-already-in-the-field)) |
| `update back` | switch to whatever lies in the slot that is **not** running, and restart into it on trial like any other, with the same ten minutes and the same three conditions as `update apply`. **This is the way back to the release before**: a board that has taken an update runs from the second slot and the first still holds the firmware it was switched from, and flashing that release again over USB does nothing, because the bytes of a slot are the same whether they were flashed a minute ago or have lain there since the update - so the board says what it found at its boot and waits to be asked. It is refused in a sentence, and nothing at all is switched, when an update meshmaster.dk asked for is in hand, when a fetch is running, when a firmware is on trial or an update has not been restarted into yet, when this board has one application slot, when the other slot holds nothing this firmware would boot, when it holds an image with no descriptor (every release older than the second slot: only a merged image over USB reaches one of those, and the identity goes with it) and when it holds another product or another board's firmware. A trial it fails ends in the image the command was typed in ([`field.md` §9](field.md#9-updating-a-board-that-is-already-in-the-field)) |
| `erase confirm` | forget every setting. The identity is not a setting and stays, so the exit node keeps its key on meshmaster.dk. Without the word, `erase` refuses and says what the word is |
| `get flood.scope` | the region every flood carries, and a second line with the region's transport key and the code of a fixed example payload, so two boards can be compared (task p1.8-32, below) |
| `get mqtt.presets` | the broker presets an `mqttN.preset` can name — `meshview`, `meshmapper`, `custom`, `none` — with each one's broker and sign-in (task p1.7-26) |
| `get mqtt.status` | the observer's broker slots — two on either board (tasks p1.8-31 and p1.9-37) — one line each: preset or host, state (`waiting-for-wifi`, `waiting-for-clock`, `waiting-for-heap`, `standing-down` — a release is being fetched and every slot is closed until it has ended ([`observer.md`](observer.md#what-it-costs-and-the-order-of-priority)) — `connecting`, `connected`, `backing-off`), since when, published, dropped, queued, connects, refusals, errors, token renewals, how often it gave way to the uplink, and the last error — then the memory rule the slots live under with this board's figures and what the heap is now, the neighbour report's `nbr:` line (task p1.8-33: when the next cycle runs, how the last report went, how many neighbours are in the table and how many answered), the `advert` line (task p1.24-76: the position this node publishes in its own advert, the name it publishes it under and how much of that name an advert has room for, how many have gone and when the last and the next one are - or that no position is set), what the uplink's last call cost, where the TLS buffers are (PSRAM on a V4) and three `stack` lines: the loop task's, which is the same line `status` and the boot print, and the least stack each slot's own task ever had (task p1.7-27, [`observer.md`](observer.md)). A board whose profile opens one slot takes `none` and nothing else in the slots beyond it: `error: mqtt2.preset: this board has memory for one broker only` — neither board this repository builds is one since task p1.9-37 |
| `discover.scopes` | the neighbour table — the repeaters heard at zero hops, each with its SNR, RSSI, when it was last heard and what the last cycle's regions request found — and a cycle of the scope sweep started now: sixty seconds of node discovery, then one anonymous regions request per neighbour, newest first, each a transaction on the airtime budget and none while a job is open; the report goes to every connected broker slot (task p1.8-33, [`observer.md`](observer.md#neighbours)). The observer firmware's command, as typed there |

A refusal is one line starting with `error:` and names what was wrong:
an unknown command or key, a missing value, a value out of range, a scheme
that is not `https://`, a line over 200 characters, a control character.

Two lines of the observer firmware's guide are **answered rather than
stored**, with one line each and no `error:`: `set timezone …` (this firmware
keeps UTC from the server or SNTP, and what it publishes is stamped in UTC) and
`set bridge.source …` (an exit node publishes what it receives and forwards
nothing). `set wifi.pwd …` is that guide's name for `set wifi.pass …` and is
the same key: redacted on echo, `set` or `unset` in `get`.

## Keys

| Key | Value | Fallback while unset | Set from MeshMaster |
|---|---|---|---|
| `wifi.ssid` | 1..32 characters | none: WiFi stays off | **no** - the console's own |
| `wifi.pass` | 8..63 characters, the WPA passphrase; never printed | none | **no** - the console's own |
| `meshmaster.url` | `https://host[:port][/path]`, the scheme required, at most 128 characters | `https://meshmaster.dk`: the project has one server, and this is only set to point a board elsewhere | **no** - the console's own |
| `meshmaster.token` | the agent token from `/exit-nodes/new` on the server: `mma_` and base64url; never printed | none: no call is made | **no** - the console's own |
| `radio.freq` | MHz, 150..2500 | 869.618 | yes |
| `radio.bw` | kHz, 7.8..500 | 62.5 | yes |
| `radio.sf` | 5..12 | 8 | yes |
| `radio.cr` | 5..8 | 8 | yes |
| `radio.tx` | dBm, -9..22 | 22 | yes |
| `agc.reset.interval` | seconds between resets of the radio's receiver, 0..3600; `0` never resets it. Whole seconds, taken by MeshCore's own dispatcher, in force from the moment it is set ([the `radio` line](#the-radio-and-frames-lines-of-status) below) | `4`, the seconds the standard profile gives the repeaters | yes |
| `log.level` | `error`, `warn`, `info`, `debug` | `info` | yes |
| `log.frames` | `on`, `off`: one log line per frame, both directions. A frame of a job in flight - the login, the request, a CLI line and its reply, a trace - is printed as hex, header, path and payload; a login that carries a password, and the `password` line of a rotation and the reply that echoes it, are printed with their encrypted bodies as one `*` per byte, which is the .NET agent's redaction of `CMD_SEND_LOGIN` and of a sensitive CLI line; an advert and the mesh's own chat are the header line only, never their bytes | `off` | yes |
| `display.timeout` | seconds, 0..86400: how long the OLED stays lit after a button press. **On a board with a panel only** — a ThinkNode M7 has none, so it has no such key: it is in no `get`, no `help` and no report, and `set display.timeout …` answers `error: display.timeout: this board has no display panel` (task p1.28-81) | `0`: it never turns off. `300` is the five minutes this firmware did before task p1.2-09 | yes |
| `flood.scope` | the region every flood carries: a region name of at most 30 characters (the firmware's own region-name characters — letters, digits and `-`; a leading `#` is accepted and dropped), or `*` for no transport code at all. A private region (`$name`) is refused: the setting takes names, never keys | `dk`, the Danish standard's region | yes |
| `flood.unscoped` | `retry`, `never`: whether the **second** flood of a transaction drops the scope, which is one try at the shape a repeater with no region map still forwards | `retry`, while unscoped floods are forwarded at all | yes |
| `lat` | the node's latitude in decimal degrees, -90..90. Kept to the **microdegree** — the unit an advert carries — and printed back with its six decimals, so `set lat 56.162939` is what `get lat` says and what is published; a seventh decimal is rounded into the sixth and `set lat 56` is kept as `56.000000`. With `lon` it is published in this node's own advert to its broker slots, which is what gives its observer a position on the maps ([`observer.md`](observer.md#a-position-for-the-observer)). **Nothing of it is ever sent on the radio** | none: no advert is published | yes |
| `lon` | the node's longitude, -180..180, by the same rules as `lat` | none: no advert is published | yes |
| `mqtt.origin` | 1..31 characters: the observer's name in what it publishes | `MeshMaster-` and the first four characters of the key | yes |
| `mqtt.iata` | three letters, any case typed, stored uppercase: the region the brokers file this node under — `AAL`, `AAR`, `BLL`, `ODE`, `CPH` or `RNN` in Denmark | none: no slot on the default topic publishes until it is set | yes |
| `mqtt.owner` | the owner's public key, 64 hex digits, named in the sign-in token | none: the token names no owner | yes |
| `mqtt.email` | the owner's email, `name@host`, at most 63 characters, named in the sign-in token | none | yes |
| `mqtt.neighbors` | `on`, `off`: the neighbour report — the repeaters heard at zero hops and the scopes each one answers with — published to every connected slot once per interval (task p1.8-33, [`observer.md`](observer.md#neighbours)). The observer firmware's default is `off`; here an observer is already opt-in slot by slot, and the report is why one is on | `on` | yes |
| `mqtt.neighbors.interval` | hours between neighbour reports, 12..336 | `24` | yes |
| `mqtt1.preset`, `mqtt2.preset` | `none`, `meshview`, `meshmapper` or `custom` (`get mqtt.presets`) | `none`: the slot is off | yes |
| `mqttN.server` | `custom` only: `wss://host[:port][/path]` or `mqtts://host[:port]`, at most 63 characters. TLS only — `ws://` and `mqtt://` are refused, because every connection this firmware makes is verified | none | yes |
| `mqttN.audience` | `custom` only: the broker's name as the token's audience, a host name of at most 63 characters. Set, the slot signs in with the token; unset, with `mqttN.username` and `mqttN.password` | none | yes |
| `mqttN.topic` | `custom` only: a topic template with `{iata}`, `{device}` (the key, uppercase hex) and `{type}` (`status`, `packets`); printable, no space, no `+` or `#`, at most 95 characters | `meshcore/{iata}/{device}/{type}` | yes |
| `mqttN.username` | `custom` only, 1..31 characters: for a broker that wants a username instead of a token | none | yes |
| `mqttN.password` | `custom` only, 1..63 characters; never printed | none | **write-only** |

The radio's fallbacks are the Danish MeshCore channel, the one the field
repeaters run; the ranges are MeshCore's own. A `set` takes effect at once:
`wifi.*` drops the link and rejoins, `meshmaster.*` starts the server loop
again (and forgets a 401), `radio.*` reprograms the SX1262,
`agc.reset.interval` is the next interval the dispatcher arms, `log.*` changes
what is printed, `display.timeout` restarts the panel's timer, `lat` and `lon`
send the node's own advert to every connected broker slot at once once both are
set, `mqtt.*` and
`mqttN.*` make the observer read its settings again — a slot whose broker,
sign-in or topics changed closes and connects again with the new ones, the other
keeps its session, and no `mqtt` key needs a reboot.

**The last column** is who may set the key (task p1.25-78, meshmaster.dk's
[D-56](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md)).
`yes` is a key the exit node's *Settings* tab shows with its value and takes a
change to; **write-only** is a secret, which that page says is *set* or *not
set* and never shows — it can be given a new value from there and never read
back; **no** is the four that are this console's for ever, which the board
does not report at all, so there is no field for them on that page and an ask
that named one is refused by name. Everything the page shows comes from what
the board itself reports — the keys in this order, the `Value` column as the
field's rule, the `help` line as its hint and the fallback as *unset
(fallback)* — so a key added to this firmware is on that page the day the
board runs it, and the server keeps no list of its own. A change made there
and a `set` typed here are the same store, the same check and the same taking
effect at once; **whichever came last is what the board runs**. `status` says
when settings were last set from the page and which keys, a secret by its name
alone ([below](#what-meshmasterdk-may-set)).

The `mqtt` keys are the observer's (task p1.7-26, `src/observer/`): the names
and the shapes are the observer firmware's
([agessaman/MeshCore, branch observer-firmware](https://github.com/agessaman/MeshCore/blob/d664d89df66bdacc1319900a2e2d152fa31b9dc9/MQTT_IMPLEMENTATION.md)),
so its Danish guide typed on this console ends in the same two slots. What is
published, to whom, over which roots and what it costs in memory is
[`observer.md`](observer.md): two TLS WebSocket connections at most, signed in
with the node's own token, verified against the roots in `src/agent/TlsRoots.h`,
and the first thing to give way when the MeshMaster uplink is short of heap.

`radio.freq`, `radio.bw`, `radio.sf` and `radio.cr` are also what the heartbeat
reports as its `radio` block, which is what the exit node's page on
meshmaster.dk shows and what it warns about when it differs from the network
standard ([EXIT-NODES §10](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#10-exit-node-lifecycle-and-health)).
`radio.tx` is the board's own and is not reported:
the record has no field for it.

Everything is stored in NVS under one namespace, `meshmaster`, one entry per
key. Flash encryption is the owner's choice and is not assumed: without it, NVS
is readable by anyone with the board in hand and a cable.

## What the port prints besides replies

The log: `[HH:MM:SS] I text` once the clock is known, `[+123s] I text`
before that, at `log.level` and below. Every state change of the link, the
clock and the server call is one line, so a bench walk is reading:

```
[+1s] I meshmaster-agent 0.0.0-dev on MeshCore companion-v1.18.0
[+1s] I board: heltec_v3, Power-on reset
[+2s] I radio: 869.618 MHz, bw 62.5 kHz, sf 8, cr 8, tx 22 dBm
[+2s] I radio: receiver reset every 4 s
[+2s] I identity: 7f3a...
[+2s] I clock: no time yet
[+2s] I wifi: mac 34:85:18:1a:2b:3c, name meshmaster-2b3c
[+2s] I wifi: connecting to Twinoak (attempt 1)
[+2s] I stack: loop task: 16384 bytes, the least ever free 11240
[+5s] I wifi: connected, 192.168.1.20, rssi -61 dBm
[+5s] I clock: sntp started against pool.ntp.org
[+7s] I server: GET https://meshmaster.dk/agent/v1/config (root: ISRG Root X1)
[12:03:12] I clock: 2026-09-28T12:03:12Z from sntp
[12:03:14] I uplink: handshake 1 for call 1 (the first call)
[12:03:14] I heap: 187432 free after the call (231212 before, lowest 152880 during), min ever 152880
[12:03:14] I server: config ok: agent 17 "Window at Grenaa", transport onboard, budget 2/min gap 20 s, poll 30 s, serverTime 2026-09-28T12:03:14Z
[12:04:19] I observations: 20 posted, 20 accepted
[12:06:31] I uplink: handshake 2 for call 7 (the server closed it)
```

`uplink: handshake N for call M (why)` is printed at every TLS handshake and
never for a call that went over the kept connection (those are one line each at
`debug`), so at `info` the log says how often the connection is remade and why:
`the first call`, `the server closed it` (its idle timeout, about two minutes -
see the `uplink` line below), `the root changed`, `the last call failed`,
`dropped on purpose` (a `set meshmaster.*`), or `the WiFi link was remade`. A
kept connection that turns out dead when a request goes over it is
`uplink: the kept connection was dead under the request; reopened inside the
call`, and the call is answered on the new connection: nothing the loop sees.

### The `!!` lines of `status`, and a board that cannot store

Two things put a line at the very top of `status`, above `firmware`, marked
`!!`. Both stay for as long as the firmware runs, because neither can come
right by itself, and a board with neither of them prints no such line at all.

```
!!        the sector holds no table ...
!!        cannot store: NVS could not be opened - nothing you type will be kept
```

The **first** is the partition table's own sector holding neither table, which
only `update slot` can bring about and which `update` prints too — see that
command above.

The **second** is a board that **cannot keep what it is told**, and it names
which of three things went wrong. Any of them means the same thing to whoever
is at the window: nothing typed will be kept, the token included.

| in the line | what it is |
|---|---|
| `NVS could not be opened` | the settings store did not open at boot. Every `set` is refused in a sentence of its own (`error: <key> could not be stored in NVS`) and every key reads its built-in default |
| `the identity could not be saved` | the radio made a key and the file system would not keep it, so this board is somebody new after every restart and meshmaster.dk sees a new exit node each time |
| `the flash driver and the memory map disagree at byte 0x0NN of the table's sector` | **the fault under the other two.** The firmware reads its own partition table twice at boot — once the way the ESP-IDF's flash driver reads it, once through the memory map the processor fetches its own code through — and the two are not the same bytes. The driver is reading the flash at the wrong clock and hands back bytes that are not on it, with no error; the board still runs, because code comes through the map. This is what 0.7.11's ThinkNode M7 did, and what it did not say |

Each of the three is an **error line in the log** where it was found, so `dump`
has all of them and the order they happened in; the line above is the summary
`status` prints afterwards. A board that can store prints neither the line nor
the log lines, and `status` is exactly what it always was.

### The `radio` and `frames` lines of `status`

```
radio     869.618 MHz, bw 62.5 kHz, sf 8, cr 8, tx 22 dBm; companion role, no repeat; receiver reset every 4 s
frames    rx 32 (advert 23, grp-txt 6, txt 0, ack 0, path 0, trace 0, other 3), tx 3, noise floor -112 dBm, frame log off
```

**`receiver reset every 4 s`** is `agc.reset.interval`, and `receiver never
reset` is what the line says at `0`. MeshCore's dispatcher puts the radio's
receiver back on a timer of this length — a warm sleep of the radio, which
resets its analog frontend, and then the calibration its chip needs: the SX1262
re-calibrates for the operating frequency and re-applies the DIO2 switch and the
boosted gain, the ThinkNode M7's LR1110 warm-sleeps, calibrates every block and
re-calibrates image rejection for the frequency in use
(`src/helpers/radiolib/SX126xReset.h` and `LR11x0Reset.h` at the pin). The line
is the same on either chip, and so is the timer, which is the firmware's to turn
on: it is
off in MeshCore unless an application asks for it, and this firmware asked for
it in task p1.18-66. Four seconds is what the standard profile gives the
repeaters, and the number is yours to change; it is in force from the moment it
is set, with no reboot.

**Why.** From the evening of 19 November 2026 until it was restarted the next
morning, the exit node at Risskov got no reply to most of what it asked, from
repeaters that were there and heard it at the same -96 dBm all night. A receiver
that stops hearing until its radio is restarted is what the reset is for, and
with the timer on, a night like that one ends within one interval instead of
lasting until somebody notices. If a board does go quiet, `reboot` still ends it
at once — [`field.md` §8](field.md#8-the-week-at-the-window) is what to look at.

**`noise floor being measured`** is the `frames` line where the number usually
is. Every reset starts the floor's sampling again from nothing, and MeshCore
answers `0` until it has converged — which is not a level, so it is printed as
what it is and the observer's status message leaves its `noise_floor` out for
that moment ([`observer.md`](observer.md)). On a board with the timer on it is
what `status` says for a moment now and then; it should be a number again by the
next `status`.

### The `wifi` line of `status`, and the name on the network

```
wifi      connected to Twinoak, 192.168.1.20, rssi -61 dBm (1 connects, 0 drops), mac 34:85:18:1a:2b:3c, name meshmaster-2b3c
wifi      off, wifi.ssid is unset, mac 34:85:18:1a:2b:3c, name meshmaster-2b3c
```

This is the line of **the link that carries** (`src/net/Link.h`, task p1.28-82),
and on a board with one network port — both Heltecs — that is WiFi and nothing
else, so the line is word for word what it was. What `connects` and `drops` count, here and in the heartbeat's
`wifiReconnects` (`errors`, and the exit node's page), is now connections of
**any** kind of link: a WiFi network joined, and from task p1.28-83 a cable that
came up or a change from one of the two to the other. `wifiReconnects` is the
agent contract's name and is not changing — the server and the .NET agent share
it — so it is read as *links after the first* and not as *WiFi*.

Everything that is WiFi's own stays WiFi's own and is on no other board's
line: the `wifi` command's scan, the `wifi.ssid` and `wifi.pass` keys, and the
rejoin with backoff that this line's `waiting to retry … in N s` is about.

**`mac`** is this board's station address, and **`name`** is what it calls
itself on the network: `meshmaster-` and the last four characters of that
address, lower case. Both are on the line in every state, including before any
WiFi name has been set, because that is when they are wanted: the name is the
line to look for in a router's list of leases, and the address is what a
reservation there is made by.

Neither can be changed. There is no key for the name and nothing of it is
stored: it is made from the address each time the board starts, so a board comes
back under the same name after a reflash, an `erase confirm` or an update. And
the address is the chip's own, burnt in at the factory — this firmware sets no
MAC, and a native test walks `src/` and `lib/` for every call that would
([`README.md`](../README.md), *Rails that hold in every task*).

### The `cable` and `link` lines, on a board with an Ethernet port

A ThinkNode M7 has a CH390 Ethernet port with PoE, so `status` on that board has
three lines about its network where a Heltec has one:

```
cable     connected, 100 Mbit/s full duplex, 192.168.1.31 (1 connects, 0 drops), mac 36:85:18:1a:2b:3d, name meshmaster-2b3c
wifi      stopped, Twinoak is the fallback and the cable carries (0 connects, 0 drops), mac 34:85:18:1a:2b:3c, name meshmaster-2b3c
link      the cable carries (1 connects, 0 drops); the cable carries, wifi stopped
```

**`cable`** is the port: a link, its speed and duplex, the address DHCP gave it,
how many times it has come up and how many of those fell, its own MAC and the
board's name. The states it can be in are `no cable` (nothing plugged in, or
nothing at the other end), `cable, 100 Mbit/s full duplex, waiting for an
address` (a link, and DHCP has not answered yet), `connected`, and
`not found (the CH390 did not start)` — which is a board whose Ethernet chip did
not answer at boot and which is then a board with no cable at all.

**`wifi`** is the WiFi link's own line, in the same words it has on a Heltec,
with one state more: `stopped`, which is WiFi deliberately down because the cable
carries. `wifi.ssid` and `wifi.pass` still do what they do, and `wifi` still
scans; the board simply does not join while it has a cable.

**`link`** is which of the two carries, the board's own connect and drop counts —
the ones the heartbeat's `wifiReconnects` is one less than — and what the rule is
doing. **Cable first, WiFi fallback**, and there is no key for any of it:

- the cable carries whenever it has a link **and** an address;
- WiFi is started only while the cable cannot carry and `wifi.ssid` is set, and
  is stopped when the cable carries again. **One interface is up at a time**, so
  there is one route and one set of name servers and no question of which link a
  packet took — falling back therefore takes as long as joining WiFi takes;
- a cable with a link and no address is waited **30 seconds** before WiFi is
  started (a managed switch's spanning tree can hold a freshly linked port that
  long before a DHCP reply can get through), and a cable that got its address
  back holds it **10 seconds** before WiFi is stopped (so that a switch being
  restarted does not cost the board the link that is working);
- for the first five seconds of a boot the `link` line says *the cable has not
  answered yet*: the Ethernet driver asks the chip for a link on a two-second
  timer, so until then *no cable* and *not asked yet* look the same and nothing
  is started on the cable's account.

Every change of carrier is one line in the log — `link: the cable carries (1
connects, 0 drops); …` — and is a **new connection** to everything above the
network: the kept TLS connection to meshmaster.dk is dropped and made again, the
clock asks the network for the time again, and the observer's broker sessions are
told. That is the same thing a WiFi link that fell and came back has always been.

**The port's MAC is not the station's.** The cable's address is the one the chip
derives for Ethernet — the eFuse address with its last byte plus one and the
locally-administered bit set — so an M7 appears in a router's lease list under
**one name and two addresses**, one per link. A reservation for the cable is made
by the `cable` line's MAC and a reservation for WiFi by the `wifi` line's.
Neither is settable: this firmware sets no MAC on either link.

A board with no Ethernet port prints neither of these lines and is unchanged.


The name is handed to the network before the board asks for an address, so the
first DHCP request already carries it. Two boards on one network are therefore
two names in the router's list where they used to be one, which is what
[`field.md`](field.md#2-the-bench-from-a-dark-board-to-a-heartbeat) tells an
owner of two to look for. `mac unknown, name unknown` would mean the chip's
address could not be read at all; the board then runs under the framework's own
name, and the boot log says so in a line of its own.

### The `stack` lines, and the command each one is in

The **boot** logs one, when `setup()` ends:

```
[+2s] I stack: loop task: 16384 bytes, the least ever free 11240
```

**`status`** has the same line, the figure as it stands when the command is
typed, and no other `stack` line:

```
stack     loop task: 16384 bytes, the least ever free 11240
```

**`get mqtt.status`** has it too, for scale, with the observer's two broker
tasks' own below it:

```
stack     loop task: 16384 bytes, the least ever free 11240
stack     slot 1 task: 6144 bytes, the least ever free 1560
stack     slot 2 task: 6144 bytes; nothing measured yet
```

The **loop task** is the task `setup()` and `loop()` run on, and that means
everything this firmware does: the console's command, the mesh, the agent's
call, the TLS handshake, a release's signature, the fetch of a 1.4 MB image. It
has 16 384 bytes since task p1.17-65 (`CONFIG_ARDUINO_LOOP_STACK_SIZE`), and
*the least ever free* is how much of them FreeRTOS has never seen touched since
the board started — so it only ever falls. All three lines are one function's
words (`src/platform/LoopStack.h`): the boot's figure is the one at the moment
the board came up, and the two commands' is the figure now.

**Why it is there at all.** 0.7.3 did not start: one function put 2 864 bytes on
that stack inside another that put 5 696 there, on 8 192, and the board
restarted for ever with *Stack canary watchpoint triggered (loopTask)*. The
figure is the warning that was missing, and
[`docs/field.md` §9](field.md#9-updating-a-board-that-is-already-in-the-field)
says what to do when it is small.

The **slot** lines are the observer's two MQTT tasks, which have 6 144 bytes
each (`MqttClient::kTaskStackBytes`) and are measured when an event arrives on
one; *nothing measured yet* is a slot that has had none. They are in
`get mqtt.status` alone, where the rest of the observer's memory is read
([`observer.md`](observer.md)).

### The `uplink` line of `status`

```
heap      free 136580, min ever 97212, largest block 73716; after the tls call 136580
uplink    connection kept since 12:03:14 (root ISRG Root X1); 2 handshake(s) for 41 call(s), 39 reused, 0 reopened in-call; last call 136580 free before, lowest 97212 during, 136412 after
```

Since task p1.8-30 the uplink keeps **one** TLS connection to meshmaster.dk
between calls (`src/agent/KeepAlive.h`): the handshake happens at the first call
and again only when the connection is gone. The line says:

| | |
|---|---|
| `connection kept since HH:MM:SS (root …)` | there is a connection, made at that time, verified against that root. Otherwise `no connection kept (why)`: `the server closed it`, `the last call failed`, `the server answered and closed`, `the root changed`, `dropped on purpose` — which is the URL or the token having changed, or **the link having been remade under it**: a WiFi network rejoined, or a change from one link to another (`src/agent/KeepAlive.h`, task p1.28-82). A connection kept over a link that is gone is dropped rather than left for the next request to wait fifteen seconds to find out |
| `N handshake(s) for M call(s)` | TLS handshakes since boot against calls since boot. One per connection, not one per call: on a board whose calls are 30 s apart this is a handful against hundreds. `reused` is the calls answered on a kept connection; `reopened in-call` the kept connections that were dead under a request and remade inside the same call |
| `last call … free before, lowest … during, … after` | what the last call cost the heap. *Lowest* is the lowest free heap seen during the call: **exact for mbedtls's own allocations** - every one of them goes through a wrapper of its allocator while a call is in flight, which is the whole handshake and both 16 KB content buffers - sampled at four points for the rest (lwIP, HTTPClient's buffers), and exact for everything if the board's `min ever` moved during the call. The handshake is the peak; a reused call dips far less |

**How long the server keeps an idle connection.** Measured from a PC on
31 October 2026 with one TLS connection, one request and then silence:
meshmaster.dk (IIS, its default `connectionTimeout` of 120 s) closed it after
**128 s** of idling; a second request after 30 s and after 100 s of idling was
answered on the same connection. The heartbeat is every 30 s with work and
every 120 s idle, timed from the end of the previous call, so the kept
connection is normally still there at the next heartbeat; a job, a hold or a
backoff in between outlasts it, and the next call handshakes again - one
`uplink: handshake` line, and not a failure. The two figures are what task 31
sets the observer's gate from.

### What meshmaster.dk may set

```
settings  revision 37ac4e84, 31 keys reported; wifi, the server's address and the token are this console's
          set from meshmaster.dk at 12:01:33: 2 key(s), display.timeout, mqtt1.password
```

Since task p1.25-78 the exit node's **Settings** tab on meshmaster.dk shows
this board's settings and takes a change to them
([D-56](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md)),
and `status` has these lines about it. Nothing of it is a job and nothing is
pushed at the board: the board reports its keys on a route of its own, and a
change made on that page reaches it **in the reply to its next heartbeat**,
which is thirty seconds to two minutes away.

| | |
|---|---|
| `revision …` | eight hex digits: the **hash of the report this board would post**. It moves when anything in that report moves - a `set` typed here, an `erase confirm`, an ask applied - and at no other time, a restart included, because it is not a counter and nothing of it is stored. The server compares it as text against the report it holds and asks for a new one whenever the two differ |
| `N keys reported` | how many of the table's keys the page can see. The four of the `Set from MeshMaster` column's `no` are not among them, and that absence is what refuses them: the server keeps no list of keys of its own and may set only one this board reported |
| `set from meshmaster.dk at HH:MM:SS: N key(s), …` | the last change that came from the page: when, how many keys and **their names** - a secret by its name alone, because nothing of one is printed here or anywhere else. `nothing has been set from meshmaster.dk since this board started` until one arrives; `before the clock was set` where the board had no time yet |
| `the ask N is in hand, …` | an ask has been taken and is applied at the next pass of the loop - not inside the heartbeat it arrived in, and never in the middle of a job |
| `the ask N was applied/refused and the result has not been taken yet` | the one result is posted at every heartbeat's turn until the server takes it |
| `the last refusal: …` | the sentence the page quotes at the key it names. It is this console's own words for the same refusal: `radio.sf: out of range, 5..12` here is `radio.sf: out of range, 5..12` there |

**An ask is these lines typed.** Every key of it goes through the same check,
the same normalising and the same store as a `set` at this prompt, and then
the same taking effect at once - so the page can never set a value this
console would have refused, and a value typed here is never undone by a stale
one from there. **All of an ask or none of it**: the keys are all checked
before any is stored, and one refusal refuses the whole ask with that key's
reason, because somebody who asked for three things at once wanted the three
together. An ask that names a key this board does not have, or one of the
console's four, is refused by name and stores nothing. The log says all of it
too - `dump` has it - and never a value of a secret.

### The `flood` line of `status`, and `get flood.scope`

```
flood     scope dk, answered scoped 41 / unscoped 3 / none 2 since boot; the second flood of a transaction goes unscoped
```

A *flood* is what this board sends when it holds no path to a repeater — a
login, and path discovery — and nothing else. Since task p1.8-32 every one of
them carries a **transport code** for the region `flood.scope` names
(meshmaster.dk's D-47), which is what a repeater matches its region map against
before it forwards one; the first flood of a transaction is scoped and the
second drops the scope, while `flood.unscoped` is `retry`. Direct-routed
traffic, which is most of what MeshMaster sends, is untouched: a repeater only
checks the scope of a flood.

The three counts are **per flooded transaction** since boot — a transaction
being one retry loop: a login's two tries, a request and its retry, a discover's
flooded login and the path-discovery request after it — and each transaction
moves exactly one of them, by which of its floods was answered. A transaction
that never flooded moves none, which is every transaction of a board whose
repeaters all have paths. `unscoped` is the number the whole thing exists for:
it says, in figures, whether the second try still finds anything. The clause
after the counts is the rule in force: *the second flood of a transaction goes
unscoped*, *every flood is scoped (flood.unscoped never)*, or *every flood goes
out with no transport code (flood.scope \*)*.

`get flood.scope` prints a second line with the region's key and a code to
compare boards by:

```
> get flood.scope
flood.scope unset (dk)
scope     dk: key 4a447e7539b0418bd14cf28aa8241529 (sha-256 of "#dk", first 16 bytes; public by construction), example payload -> transport code 0x234b
```

The key is the first sixteen bytes of SHA-256 over `#` and the name
(`TransportKeyStore::getAutoKeyFor` at the pin), so it is public by
construction and printing it gives nothing away — a *private* region (`$name`),
whose key lives in a node's own keystore, is refused by `set` for exactly that
reason. The example payload is fixed so that the code is comparable: payload
type 0 and the eight bytes `00 01 02 03 04 05 06 07`
(`src/mesh/TransportScope.h`). Two boards given the same scope print the same
two values; a board that prints others is not flooding the same region.

At `log.level debug` there is one line per heartbeat reply and one per advert
heard - the key's first four bytes, the role, the hops and the SNR, and never
the name, which is read on demand with `mesh`:

```
[12:03:16] D server: heartbeat reply: serverTime 2026-09-28T12:03:16Z, budget 2/min gap 20 s, poll 120 s, jobs waiting no
[12:03:41] D advert: a1b2c3d4, repeater, hops 0, snr 7.25; 3 waiting to be posted
```

A job is one line per step, and the same text goes to the server as the job's
`log`:

```
[12:31:02] I jobs: 2 claimed
[12:31:02] I jobs: job 12345 status for repeater 17 "Risskov Water Tower" (acl)
[12:31:07] I jobs: job 12345: ok after 2 transaction(s)
[12:31:27] I jobs: job 12346 telemetry for repeater 17 "Risskov Water Tower" (acl)
[12:31:31] I jobs: job 12346: ok after 1 transaction(s)
[13:00:04] I jobs: job 12400 config.read for repeater 17 "Risskov Water Tower" (admin)
[13:04:51] I jobs: job 12400: ok after 21 transaction(s)
```

The job's own log, which the server shows on the job's page, says the same in
more words: which login was sent and what it was answered (`login (admin) try
1: logged in as admin, firmware level 2 (direct)`), each command and its
outcome, and for a repeater this exit node holds a grant on the session's last
command (`restore: cli 'setperm <own key> 1': ok`, then `the ACL entry of this
exit node's key is back at read-only, as granted; the session is now read-only
(task 60)`). A password is never an argument of any of those lines.

**That last line cannot be asked twice** (task p1.10-48), and neither can the
grant, which is the same line: the login table is the access list, so once
`setperm <own key> <level>` has run this board is no longer admin on that
repeater and every further console line from it is dropped without a word. It is
therefore sent **once**, and when nothing answers it the entry is read back with
a blank login instead of the line being retried:

    cli 'setperm c3d4e5f60718... 1' try 1: no reply (direct)
    cli 'setperm c3d4e5f60718... 1': no answer, and this line cannot be asked
      twice - if it ran, this key is no longer admin and the repeater drops a
      retry from it without a word. What it did is read back with a blank login
      instead (task p1.10-48)
    the entry check (blank login): answered at read-only (direct)
    the blank login was answered at read-only, which is the level the line asked
      for: the line ran and its "OK" was lost - confirmed by the login and not by
      an "OK" (task p1.10-48)

**And where this board should hold nothing, that last line is its removal**
(task p1.10-50). An admin-password login puts this board's key in the repeater's
access list at admin and saves it there, so an admin job through a repeater this
exit node holds no grant on — a guest association whose daily configuration read
goes at admin, a one-off job through an exit node with no association — used to
leave it at admin for good. meshmaster.dk's claim now says `acl: 0` for those
(its task p4.33-191), and the session's last line is `setperm <own key> 0`:

    removal: cli 'setperm <own key> 0' try 1: no reply (direct)
    the entry check (blank login): answered at guest (direct)
    the blank login was answered at guest, which is what a repeater answers a key
      its access list does not hold: this exit node's key is off it, so the line
      ran - confirmed by the login and not by an "OK" (task p1.10-48)
    this exit node's key is off the repeater's access list, which the blank login
      answered at guest confirmed and no "OK" did: nothing of ours is left
      behind, and the session is gone with the entry (task p1.10-50)

So such a job costs **one transaction more** than it did, as a restore does, and
`sessions` shows none for that repeater afterwards: the entry *is* the session, so
taking the entry off takes the session with it. A `config.read` says what became
of it in the same `aclRestored` the restore uses — what became of this board's own
entry after the read, which here is whether the key came off. Three jobs send
**nothing**: one that ended in silence (`the job ended unreachable, so the removal
is not sent; no login takes an entry off, so the next admin job here is what takes
it`), a `reboot` (`no restore and no removal on this session … until the next admin
job here takes it off`), and an `acl.set` on this board's own key, where the
command **is** the level. A claim of another class that says 0, or one over a
unit's own box link, is refused with a line of its own: no login takes an entry
off, and a unit logs in to its own repeater as the repeater it is.

A check answered **at admin** means the line never arrived: the line goes once
more and is checked once more (`the line did not arrive, and the session is
admin again - sending it once more`), two rounds at most, and after that it is
not confirmed. A check answered **at guest** confirms a level-0 line - the key
is off the access list, which is what a revoke asked for - and a check nothing
answers confirms nothing at all (`the blank login was not answered either: a
repeater with a guest password answers a key it does not hold with silence, and
so does one that is off the air`). So `jobs` shows an `acl.set` or an admin job
whose restore had to be checked at **one transaction more** than before, and the
result of a grant that could not be confirmed says so for meshmaster.dk's verify
step to settle. After a **confirmed** grant of this board's own key the session
is **not kept** (`the entry set is this exit node's own: the session is not
kept, so the next job for this repeater logs in by key`), so the verify that
follows is a login by this board's key and not a reuse of the password's
session.

**Every console line carries a two-character prefix** (task p1.10-49), where the
repeater is known to reflect one. `handleCommand` copies the first three
characters of a line whose third character is `|` to the head of its reply, so
`a7|get name` is answered `a7|> Grenaa Chimney #1` - and a console reply, which
carries no tag of ours, can therefore be told from a late reply to the line
before it. The job's log says it once, at the first line:

    every console line of this job carries the firmware's two-character prefix,
      so only a reply that carries this line's own is its answer (task p1.10-49)
    cli 'get name' try 1: no reply (direct)
    cli 'get name' try 2: ok (direct, 1 240 ms)
    cli 'get tx' try 1: a console reply that does not carry this line's prefix
      arrived instead; dropped, and the wait goes on (task p1.10-49)
    cli 'get tx' try 1: ok (direct, 980 ms)

The prefix changes with every line and every try, so the reply to try 1 of a
line cannot be read as the answer to try 2 - which matters most for the one line
that cannot be asked twice, above. **No byte of a dropped reply is printed**, in
the job's log or on this console: a console reply can be the echo of a
`password` line. The serial log says it in one line of its own
(`jobs: job NN: cli 'get tx' try 1: a console reply that was not this line's was
dropped`), so a repeater that does this often is visible without the job's page.

Some lines go bare, and the log says which when it is the repeater's doing: a
repeater whose login reply named no firmware level, or a level below 1, has not
told this board that it reflects a prefix at all (`this job has not been told the
repeater's firmware level, so its console lines carry no prefix: a reply that
arrives late cannot be told from this line's own`), and its lines go exactly as
every line went before this task - a prefix such a repeater does not strip would
be run as part of the command. The others are quiet, because they are the same
on every repeater: the region loader's lines and its one-space terminator (the
firmware reads those before it reads a prefix), and the `region` listing, whose
reply fills the repeater's whole reply window with no room for three more
characters. `docs/library.md` §3.8 is the table.

A login is tried twice: `login (admin) try 1: no reply (flood, scope dk)`, then
`try 2: … (flood, unscoped)` — the word beside `direct` or `flood` is the
*shape* the packet went out in, which since task p1.8-32 names the flood scope
(below),
and two silences are `unreachable`. **Only a login reply ends a login's wait**
(task p1.10-47): a login reply carries the repeater's own clock and no tag of
ours, so the next response from that repeater reaches the runner whatever it is,
and one that is not a login reply - most often the late reply to the request that
had just timed out - is dropped with a line of its own (`login (acl) try 1: the
late reply to a request this job sent arrived instead; dropped, and the login's
wait goes on`) while the wait runs to its end. Stock firmware answers a password it does
not know with the same silence a repeater off the air gives, and in one place
that matters: a job handed the **new** candidate of an unverified credential
rotation (meshmaster.dk's CONFIGURATION §7 step 4), where the server's fallback
to the old candidate is keyed to a refusal. So on that path alone a silent first
try is followed by one **blank login** - this board's own key and no password,
the `acl` login every status read makes, which any repeater on the air that
holds the key's entry answers - before the second try: `reachability probe
(blank login): answered at read-only (direct)`, and when the second try is then
silent too the job is `unauthorized` rather than `unreachable`, its log ends
`the repeater answered a blank login at read-only and then said nothing to the
new candidate: on stock firmware that silence is a refusal of the password (task
p4.7-95); the server will try the old candidate next`, and its `data` is
`{"reason":"silentAfterReachable","probeAnsweredAs":"read-only"}`. A probe that
is silent too (`the blank login was not answered either`) proves nothing and the
job is `unreachable` as before. There is no third answer: since task p1.10-47 a
response that is not a login reply does not end the probe's wait, it is dropped
(`reachability probe (blank login): a reply that is not a login reply arrived
instead`) and the wait goes on, so `probeAnsweredAs` is one of the four levels
and never `refused` - nothing of the firmware this board reads refuses a login
at all. One transaction more, only there - `jobs`
counts **3** for that job - and no session is stored by the probe. An `old`
candidate, or a job with none, never probes. The serial console says the same
in one line per probe (`jobs: job N: reachability probe (blank login): …`).

A **guest** job whose claim carried no password at all logs in **blank**, and its log
says so in one line: `no guest password in the claim: the blank login, which a
repeater with no guest password answers at guest`. That is meshmaster.dk's guest
door in its empty form (its tasks p4.7-94 and p4.11-111, and task p1.4-14 here),
and the pair's `discover` runs at class `guest` too: `handleLoginReq` compares the
password with `_prefs.guest_password`, which the firmware leaves empty, so a
repeater whose owner never set one answers that login *at guest* and the job runs
on the session it opened (`the guest session is open for 600 s`). A repeater that
*does* have a guest password answers the same login with silence, and the job is
`unreachable` after the two tries - by design on both sides. An **admin** job whose
claim carried no admin password is still `unauthorized` with nothing sent at all
(`the claim carried no admin material; nothing to log in with`): there is no admin
login without one.

A `status` is the one read whose transaction count moves with what the claim
asked for: it makes a second request (`owner info`) only when the claim's
payload wants the reply, which the server asks for once a day per repeater and
not on the other reads of that day (meshmaster.dk's task p4.3-68). So `jobs`
shows such a read as **2 transaction(s)** the first time after a grant and after
each day's refresh, and **1** the rest of the time; a payload that says nothing
at all - an older server - is two every time, which is what the count was
before. Nothing is logged when the claim's payload is what skipped it, because
nothing was sent.

That request goes at **every class** since meshmaster.dk's task p4.30-181, not
at `acl` alone: its reply is three lines - the firmware version, the node name
and the owner info - and `handleRequest` checks no permission at all for it, so a
guest login is answered the whole of it. The result carries all three
(`firmware`, `nodeName`, `ownerInfo`), each absent when the request was not made;
a value longer than the width it is kept at is kept, cut, and the log says it was
cut. **One repeater is not asked**: a login reply that said `FIRMWARE_VER_LEVEL`
below 2 is a repeater that does not know the request and would answer it with
silence, so the request is skipped and the log says why in one line - `owner info
not asked for: the login said firmware level 1, and the request arrived at level
2`. A job that reused an earlier job's session was told no level, and *not knowing
is not a reason to skip*: it asks.

**The three widths of that reply.** The node name's 31 characters and the owner
info's 119 are the firmware's own fields (`node_name[32]` and `owner_info[120]`
of `CommonCLI.h`). The version line has no field at all: `FIRMWARE_VERSION` is
whatever the build defined, and an observer build's is 26 characters. Until task
p1.23-75 this firmware kept **24** of them and said nothing, so one repeater was
read as `v1.17.1.2-observer-89984` by its daily `status` and whole by the nightly
`ver` of a `config.read` - one firmware in two spellings, and meshmaster.dk
mailed *Firmware changed* four times in twenty days for a firmware nobody had
touched. The version line is kept at **64** now, the width the `ver` reply has
had all along and the one the server's own column holds, so the two readings of
one firmware agree. A line longer than even that is still kept, cut, and `jobs`
shows the line that says so - `the firmware version was longer than the 64
characters the field holds, and the rest is dropped`, beside the node name's and
the owner info's `... than the 31 characters the firmware's field holds ...`.

The writes (task 05) say what they sent and what came back, and the .NET agent's
words for it: `apply plan 3f2a…: 2 command(s), single attempt, stop at the first
refusal or silence`, then one line per command (`'set advert.interval 120' try
1: ok`, or `flood.max: the repeater answered 'set flood.max 100' with 'Error,
max 64', and this line wanted 'OK'`), the re-read (`re-read 'get
advert.interval' try 1: ok`), and `applied 1 of 3 command(s) as the repeater
answered them; re-read 2 of 2 touched key(s)`; a `cli` says `the repeater
answered 'neighbors': …`; a `reboot` says `no restore on this session … (task
60)` — or `no restore and no removal on this session …` where the claim said this
board should hold nothing — and then `reboot sent; the firmware does not answer
one`; a `password.set`
says `cli 'password <new>' try 1: ok`, `the repeater confirmed the new admin
password`, the restore, and `the session is dropped`.

What it never prints: the passphrase, the token (not in a reply, not in a log
line, not in `status`), a repeater's password (the claim carries one for every
admin job - a `discover`, an `acl.set`, a `config.read`, and the six writes -
and the new one of a `password.set` beside it; each lives in one fixed buffer
for the job, is zeroed when the job ends, reaches no log line and no NVS key,
and `log.frames on` prints the login that carried it, the `password` line and
the echo that answers it with their bodies as stars), and
anything the mesh *says* - an advert's name is read on demand with `mesh` and
never logged, the mesh's own chat is counted by type and dropped unread, and
`log.frames on` prints the bytes of a job's own frames and of nothing else.

## The OLED

**A board without one.** The ThinkNode M7 has no display and no button this
firmware reads: nothing of the panel is in its image, `status`' last line says
`oled none` in place of `on`/`off`/`not found`, and `display.timeout` is not one
of its keys (the row above). The board's button is upstream's
`PIN_USER_BTN_ANA`, which on a Heltec only lights a panel — so with no panel
there is nothing for it to do and nothing here reads it. Everything below is a
Heltec's.

Four lines, redrawn once a second, and the panel **stays on**: `display.timeout`
is the seconds of no button press after which it goes dark and its default is
`0`, which never turns it off. A **click on the user button** (PRG, GPIO 0)
toggles it - off when on, on when off - and restarts the timer when one is set.
Holding PRG through a reset is the ESP32-S3's own bootloader and is nothing this
firmware does.

```
ID: 46F6     12:03:14
WiFi: yes Online: yes
Heartbeat: 12:03:14
Idle, last 12:34:56
```

| Line | What it says |
|---|---|
| 1 | the first four characters of the companion key - the prefix meshmaster.dk shows this exit node by - and the clock right-aligned, or `no time` until it is set. `no identity` alone when the radio made none. The IP address is not here; `status` has it |
| 2 | `WiFi` is the link, `Online` is *the last call to meshmaster.dk was answered and the next one is not waiting*: a heartbeat has happened, nothing has gone unanswered since, the token has not been refused, and no backoff or `Retry-After` hold is running |
| 3 | when the server last heard from this board, `Heartbeat: none` until the first. With an observer slot configured the word is cut to `HB` and the broker connections take the right edge: `HB 12:03:14  MQTT 2/2` is connected slots over configured slots (task p1.7-27) |
| 4 | what it is doing, and when it is doing nothing, why - the table below |

**Line four is the one to read when something is wrong.** Line two's *no* says
something is wrong; line four says what.

| Line four | What it means |
|---|---|
| `Job 1234 acl.set` | a job is on the air: its id and its type, live, because the job's own waits pump the display |
| `Idle, last 12:34:56` | nothing is running; the newest job ended then |
| `Idle, no jobs yet` | nothing has run since this board started |
| `token revoked/wrong` | a 401: nothing is sent until `set meshmaster.token <token>` or a reboot |
| `no wifi` | the link is down, so the server cannot be reached either |
| `no token: set it` | the link is up and `meshmaster.token` is unset: `set meshmaster.token <token>` |
| `no server: retry 30s` | the link is up and there is a wait before the next call - a backoff, or a 503's own `Retry-After` through a deploy - and the countdown is how long |

The radio keeps running and hearing through all of it: the mesh is pumped by
the same loop, the adverts go into the ring, and they are posted when the
server comes back. What the four lines say is a pure function of a struct
(`src/ui/DisplayLines.h`) and every line above has a native test
(`test/test_display_lines`); the toggle and the timeout need the board.

## The bench walk

**A Heltec's.** A ThinkNode M7 has a cable, no panel and nothing read off one
yet: [`field.md` §11](field.md#11-a-thinknode-m7-from-the-box) is that board's
own walk, step by step, with the lines to copy back.

1. Flash (README.md), open the port, see the banner and the prompt.
2. `status`: an identity (64 hex characters), the radio parameters, `wifi off`,
   `no time`, `server not configured`, a heap figure.
3. `set wifi.ssid ...`, `set wifi.pass ...`: within a few seconds
   `wifi: connected` and an address; then `clock: ... from sntp`. Pull the
   network cable from the router's uplink to see the retry lines back off (5 s,
   10 s, 20 s ... up to five minutes) and the link come back by itself.
4. The token from `/exit-nodes/new` (`set meshmaster.url` only for a server
   that is not meshmaster.dk): `server: GET ...`, then `heap: ... free after the call`
   and `server: config ok: agent <id> "<label>" ...`. A wrong token is
   `server: http 401`, and that **halts the loop**: nothing more is sent until
   `set meshmaster.token <token>` or a reboot, and the OLED's fourth line says
   `token revoked/wrong`. A URL the chain does not verify for is
   `server: no reply: connection refused (tls -9984: ...)` and the next attempt
   tries the core's certificate bundle. `status` then shows
   `server ... config ok at HH:MM:SS ... root ISRG Root X1`, the heap after
   the TLS call, and the `uplink` line: `connection kept since HH:MM:SS`,
   `1 handshake(s) for 1 call(s)` and what that first call cost - the numbers
   every later task budgets from. After ten minutes the handshake count should
   still be a handful while the call count has climbed.
5. Block UDP 123 at the router and reboot: `no time` until the config call,
   then `clock: ... from the server (corrected by ... s)`.
6. The loop: `server` shows the last heartbeat, when the next is due, the poll
   interval the server answered (30 s or 120 s) and the counters. The exit
   node's page on meshmaster.dk goes *online* within one interval.
7. The air, still passive: `mesh` after some minutes at a window shows adverts
   heard and the last five with their names; `observations: N posted` follows
   in the log, and the keys turn up under **Unknown nodes** on the server. With
   no repeater associated to this exit node, `status` still shows **`tx 0`**.
8. The jobs. Associate a repeater with the board's key on meshmaster.dk (the
   wizard, as with the Pi), then press **Read now** on its page. Within a poll
   interval the log shows `jobs: 2 claimed` and a line per job; `jobs` on the
   console shows them with their outcome and their transaction count, and the
   repeater's page shows the reading. `status`'s `tx` is now the number of
   transactions and nothing more: **one packet per transaction** is the rail,
   and `jobs` is where the arithmetic is checked.
9. `neighbours` and `trace` from the repeater's **Monitoring** tab: the first
   costs one request per nine neighbours, the second none at all if no path is
   known yet (`unreachable`, and the log says *run discover first*).
10. Leave it: `status` after an hour shows frames received, a `tx` that matches
    the transactions `jobs` counted, and a heap figure that has not moved.
11. The association through the board (task 04). Run the wizard on meshmaster.dk
    with this exit node: the `discover` logs in with the admin password (the log
    says `login along the path the server holds` or `flooded login`, then
    `logged in as admin`), the grant's `acl.set` reuses that session (`session
    reused (admin, admin, N s old)`, one login across the two jobs, and `the
    entry set is this exit node's own: the session is now read-only`), and the
    verify's `status` at class `acl` logs in blank. `sessions` between the steps
    shows the one session and its level moving from admin to read-only.
12. *Read the configuration* on the repeater's page: 19 transactions and the
    login, 21 in all with the restore, and `log.frames on` shows the last CLI
    frame sent is `setperm <this board's key> 1`. The next read's `acl` value
    lists the board's key at level 1 (`<12 hex>:1`), and the result's
    `aclRestored` is `true`. With `set log.frames on` the login frame prints as
    hex up to the key and then stars, never the body.
13. A night of probes with the association `active`: `sessions` in the morning
    shows a read-only session or none, never an admin one, and the association
    on the server has not moved to `needs-regrant`.
14. The first apply through the board (task 05; meshmaster.dk's
    `tasks/phase-4/FIRST-APPLY.md`, step one): one harmless key,
    `advert.interval`, from the Configuration tab. The log shows the plan line,
    `'set advert.interval 120' try 1: ok`, the re-read of that key and `ver`,
    `applied 1 of 1`, and the restore last; `jobs` counts **5**: the login, the
    set, the two gets, the restore. `get advert.interval` on the repeater's own
    console must say what MeshMaster says.
15. The refusal, then the partial plan (FIRST-APPLY steps two and three): `set
    advert.interval 15` from the CLI console passes the server's blocked list
    and comes back `Error: interval range is 60-240 minutes`, which the job
    records verbatim and reports `failed`; a plan whose second command the
    repeater refuses leaves the third `not-sent` and reads back the two that
    were sent. With `log.frames on`, every `set` prints exactly **once** as a
    `frame tx txt` line, and the timestamps in those frames (the first four
    payload bytes are ciphertext; read the job's log instead) are never repeated.
16. The small jobs from the repeater's **Ask the repeater** row: `advert`
    (`OK - Advert sent`, and the board hears the advert within the minute -
    `mesh` shows it), `time <unix>` (`OK - clock set: HH:MM - D/M/Y UTC`, or
    `(ERR: clock cannot go backwards)` recorded as the refusal it is; the value
    sent is this board's clock, so `status` must show a time from SNTP first).
    **Reboot** only with the cable in: the job is `ok` as *sent* on silence, the
    log says why no restore was sent, and the next status read confirms it by
    the uptime on the server.
17. A rotation on a test repeater (`docs/ops/credentials.md` §6 on
    meshmaster.dk): `cli 'password <new>' try 1: ok`, `the repeater confirmed
    the new admin password`, then `restore: cli 'setperm <own key> 1': ok`
    **after** it, then `the session is dropped`; `sessions` shows none for that
    repeater. With `log.frames on` the `password` frame and its reply print as
    two hex bytes and then stars. `jobs` counts **3** through an acl pair: the
    login, the password line, the restore. The next admin job logs in with the
    new password. **A rotation whose reply was lost** (task p1.3-13): make the
    repeater's answer go missing (power it off between the `password` line and
    its echo, or rotate to a password the repeater will not take), so the
    server marks the row `unverified`. The next admin job's log says `the claim
    carries the new candidate of an unverified credential: logging in afresh
    with it`, `login (admin) try 1: no reply`, then `reachability probe (blank
    login): answered at read-only` and, after `try 2: no reply`, `the repeater
    answered a blank login at read-only and then said nothing to the new
    candidate …`; `jobs` counts **3** and `unauthorized`, the serial line says
    `reported unauthorized (silentAfterReachable)`, the job's page shows
    `reason: silentAfterReachable`, and the attempt after it is handed the old
    candidate and logs in. With the repeater off the air instead, the probe
    says `no reply` and the job is `unreachable` at 3, nothing noted.
18. Staying up (task 06). Pull the router's uplink for ten minutes with a job
    in flight: the log backs off (`server: next attempt in 30 s (the 30 s
    step, jittered)`, then 60, then 120 and **120 again** — two minutes is the
    ceiling once WiFi is up and the clock came off the network, task p1.2-10),
    the OLED's fourth line says `no server: retry Ns`, `mesh` keeps counting
    adverts, and `jobs` shows the result waiting under `buffer`. Plug it back in: `jobs: N result(s) that
    waited went through` and the job's row on the server fills in, late and
    complete. Pull the *WiFi* instead and the fourth line says `no wifi`.
    Then `errors` (every counter, and how many failures from a
    restart), `reboots` (`Power-on reset` and an empty log on a board that has
    just been plugged in), and `dump` (the last 4 kB of exactly what the port
    printed - no secret can be in it that was not on the terminal already).
19. The guest door at its empty form (task p1.4-14), on a repeater whose owner
    never set a guest password - meshmaster.dk's repeater 10 through this exit
    node is the one waiting. Associate it from the wizard's second door, *I have
    the guest password only — or none*, with the field left empty. The pairing
    `discover` now runs at class **guest** instead of being answered
    `unsupported`: the log says `no guest password in the claim: the blank login,
    …`, then `flooded login, for the path its reply comes back along: logged in
    as guest`, `path of N hop(s), learned from the login` and `the guest session
    is open for 600 s`; the job is `ok` with `loggedInAs: guest`, the verify's
    `status` at guest reuses that session, and the pair goes `active`. `sessions`
    shows one **guest** session, and the Neighbours tab's read - which asks at
    guest once the pair is active - fills. On a repeater that *does* have a guest
    password the same `discover` is `no reply` twice and `unreachable`, which is
    the right answer and not a fault.
20. The flood scope (task p1.8-32). `get flood.scope` prints `dk` and the key
    `4a447e7539b0418bd14cf28aa8241529` with the example code `0x234b`; a second
    board prints the same two. Then a **flooded** login: press *Discover* for a
    repeater this exit node holds no path to, or `set` a wrong path and let one
    go stale. The job's log reads `flooded login, for the path its reply comes
    back along: … (flood, scope dk)`, and `status`'s `flood` line moves by one -
    `answered scoped 1` when the repeater's region map holds `dk`, `answered
    unscoped 1` when it does not and the second try got through, `none 1` when
    neither did. A repeater that follows the Danish standard (`region` on its own
    console lists `dk` with `F`) answers the scoped try; one with an empty region
    map answers only the unscoped one, which is what `unscoped` counts and the
    reason the retry exists. `set flood.unscoped never` and repeat on the
    repeater with no region map: both tries now say `flood, scope dk` and the
    count is `none`. `set flood.scope *` and repeat: every line says
    `flood, unscoped`, and the exit node's page on meshmaster.dk shows the scope
    and the three counts within a heartbeat.
21. A guest answer the job can use (task p1.10-46; meshmaster.dk's p4.30-180).
    On a test repeater with **no guest password** set and an `active` `acl` pair
    with this exit node, take the entry away from its own console:
    `setperm <this exit node's key> 0`. Then press *Read the neighbours* on the
    repeater's page, which asks at class `acl`. The job's log should read
    `logged in as guest, below the read-only this job asked for … but this
    firmware answers a neighbours request to any login, so the read runs at
    guest (task p4.30-180)`, then the `neighbours page at 0` and its reply;
    `jobs` shows **ok** at 2 transactions, the job's page shows the neighbour
    list **and** says the login was answered at guest, and the association moves
    to `needs-regrant` with the fallbacks offered - the same move the
    `unauthorized` made before this, with the reading kept. `sessions` shows one
    **guest** session for that repeater. A *Read the status* of the same
    repeater is the same thing at 3 transactions, with the battery reading and
    the owner info on the page. Then press *Read the telemetry*: it must still
    be **unauthorized**, `{"loggedInAs": "guest", "needed": "read-only"}`, with
    `jobs` showing a **second** login - the guest session is invisible to a job
    of the class that asked for more - and no telemetry request on the air. Put
    the entry back (`setperm <key> 1`, or *Re-grant* from the page) and the next
    read says nothing about a tier at all.
22. A slow repeater, and the reply that came too late (task p1.10-47;
    meshmaster.dk's p4.32-186). The walk a session cannot do: a repeater far
    enough away, or busy enough, that a reply misses its wait. On a repeater with
    an `active` `acl` pair through this exit node, press *Read the neighbours*
    twice within a session's lifetime - the second job finds the session live
    (`session reused (acl, read-only, N s old)` in its log) - and watch for the
    sequence this task exists for:

        neighbours page at 0 try 1: no reply (direct)
        no reply on a reused session: logging in again once
        login (acl) try 1: the late reply to a request this job sent arrived
          instead; dropped, and the login's wait goes on (task p1.10-47)
        login (acl) try 1: logged in as read-only, firmware level 2 (direct)

    The job must end **ok** with the neighbour list, and the association must
    stay `active`. What must **never** appear again is `login (acl) try 1:
    refused` - and with it an `unauthorized` carrying no data, which is what
    parked ten working pairs as *the ACL entry is gone* on 12 November 2026. The
    first line is the one to look for: it is printed to the serial log as well
    (`jobs: job NN: login (acl) try 1: a late reply to one of this job's own
    requests was dropped`), so a repeater that does this often is visible on the
    console without the job's page. A repeater that answers inside its wait every
    time prints none of these lines, and that is the common case: the walk is
    *watch for it*, not *make it happen*. The far end of it, if you can arrange
    a repeater with **no neighbours** at all: its empty page is the one reply
    that would have read as *logged in as guest*, so such a read must still say
    `logged in as read-only` and carry no tier on the result.
23. A grant whose "OK" is lost (task p1.10-48; meshmaster.dk's p4.32-188). On a
    test repeater, take the entry off from its own console (`setperm <this exit
    node's key> 0`) and run the association wizard's grant again from
    meshmaster.dk - or press *Run the grant again* on a pair in
    `needs-regrant`. The ordinary run is unchanged: `cli 'setperm
    <key>... 1' try 1: ok`, `the repeater answered 'OK'`, and `jobs` counts
    **2**. Then make the answer go missing: the surest way on a bench is to put
    the repeater at the far end of the garden, or to run the grant while it is
    busy answering something else, so that the reply misses the 16 s wait. The
    job's log must then read `no answer, and this line cannot be asked twice`,
    `the entry check (blank login): answered at read-only` and `confirmed by the
    login and not by an "OK"`; `jobs` counts **3** and the job is **ok**, with
    `confirmed: true` on its page and no `reply` beside it. `get acl` on the
    repeater's own console must list this board's key at `01`. What must never
    happen again is a grant that ends `unreachable` with the entry set - 20 of
    meshmaster.dk's 52 failed grants of 12 November 2026 were that. Watch the
    **next** job too: the pair's verify must show a login of its own (`login
    (acl) try 1: logged in as read-only`) and never `session reused`.
24. A revoke of a key that is not last in the table (the same task). This one is
    read off the firmware and has never been tried on a board, which is why it
    is here. Grant two keys on a test repeater - this exit node's **first**, then
    any other key (`setperm <some other key> 1`) - and then *Revoke* the pair
    from meshmaster.dk. `applyPermissions` deletes our entry and moves the later
    one down, while `onPeerDataRecv` addresses the reply to the slot the sender
    held before the line ran, so the "OK" should go to the *other* key and never
    come back to us: the log must read `no answer, and this line cannot be asked
    twice`, then `the entry check (blank login): answered at guest` and `this
    exit node's key is off it, so the line ran`, and the job must be **ok** with
    `confirmed: true` at **3** transactions. `get acl` must show our key gone and
    the other key still at its level. Then the same revoke with ours **last** in
    the table: the "OK" should come home as usual, at 2 transactions. If the
    first case answers its line after all, the reading of the pinned source in
    `test/support/FakeMesh.h` is wrong and this walk is how we find out. A
    repeater with a **guest password** set is the third case: there the blank
    login is silence, the job is `unreachable` with `confirmed: false`, and
    meshmaster.dk's p4.32-188 says the command went out and no answer came back,
    which is usual for a key's own removal.
25. A console reply that belongs to the line before (task p1.10-49). Nobody has
    seen this one, and nothing would have shown it: a `get` answers a value and
    not the key it belongs to, so the reply to `get name` arriving while
    `get radio` is awaited used to be stored as the radio. The walk is the same
    slow repeater as item 22 - one far enough away, or busy enough, that a reply
    sometimes misses its 16 s wait - and the job to press is *Read the
    configuration*, which is thirty console lines in a row. Three things to look
    for in its log. First, the one sentence at the top: `every console line of
    this job carries the firmware's two-character prefix`. If it says instead
    that the job *has not been told the repeater's firmware level*, the repeater
    is older than `repeater-v1.9.0` and this read is unprotected - note which
    repeater it was. Second, when a line does go unanswered and the next one is
    answered quickly, watch for `a console reply that does not carry this line's
    prefix arrived instead; dropped, and the wait goes on` - that is the swap
    being caught, and it is printed to the serial log too. Third, and this is
    what must **not** change: the configuration the job reports must be the
    repeater's. Compare the `name`, `tx` and `freq` of the read against `get
    name`, `get tx` and `get freq` on the repeater's own console. A value that
    belongs to the key above it is the fault this task exists for.

    Two things want a deliberate look, because they are the lines that go
    **bare**. A `config.apply` whose plan carries a **regions** entry must still
    load: press *Apply* with a region map from meshmaster.dk and check `region`
    on the repeater's own console afterwards - a region named `a7|dk` would mean
    a prefix reached the loader, which is what the firmware reads before it
    reads a prefix. And the `region` listing of a *Read the configuration* on a
    repeater with a **full** map (close to the firmware's 160 characters) must
    come back whole and must not reboot the repeater: those three characters
    would have come out of the same buffer the map is written into.
26. Nothing of ours left behind (task p1.10-50; meshmaster.dk's p4.33-191). This
    is the walk for the entry an admin password leaves on a repeater we hold no
    grant on, and it needs meshmaster.dk's 191 deployed so the claim carries
    `acl: 0`. Take a test repeater with a **guest** association through this exit
    node and the admin password stored — the daily configuration read of such a
    pair is planned at admin, which is the case that leaves an entry behind every
    day — and press *Read the configuration*. Before it, `get acl` on the
    repeater's own console: our key is either absent or listed at `03` from an
    earlier admin job. During it, the job's log must end with
    `removal: cli 'setperm <own key> 0'` and then either the repeater's `OK` or
    `the entry check (blank login): answered at guest` and *this exit node's key
    is off it, so the line ran*; `jobs` counts **21** (or 22 with the check) and
    the result's `aclRestored` is `true`. **After it, `get acl` must not list this
    board's key at all**, and `sessions` must show none for that repeater. The
    read's own `acl` value still lists us at `03`, because the access list is read
    before the line — that is what the result says `aclRestored` for.

    Then the three that send nothing, each one line in a log: a **reboot** of the
    same repeater (`no restore and no removal on this session`, and `get acl`
    still lists us at `03` until the next admin job); a job that ends
    **unreachable** (pull the repeater's power mid-job: *no login takes an entry
    off, so the next admin job here is what takes it*); and a *Revoke* of a pair,
    whose `acl.set` of `(own key, 0)` must still be the **one** line of walk item
    24 and never two. And the one that must not happen at all: a *Read the
    configuration* of a unit's **own** repeater over the box link must send no
    `setperm` of any level — if it ever logs `no removal over the local door`,
    the server sent a level over that link and meshmaster.dk is the half to fix.
