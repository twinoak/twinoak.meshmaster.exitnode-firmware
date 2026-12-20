# The observer: an exit node on the community's maps

An *observer* is a MeshCore node that publishes every packet it hears to the
MQTT brokers behind the community's maps and analysers —
[meshview.dk](https://meshview.dk) and [meshmapper.net](https://meshmapper.net)
in Denmark — signed in with a token made from its own key, no shared secret
anywhere. The firmware those brokers were written for is
[`agessaman/MeshCore`, branch `observer-firmware`](https://github.com/agessaman/MeshCore/blob/d664d89df66bdacc1319900a2e2d152fa31b9dc9/MQTT_IMPLEMENTATION.md),
the one [observer.gessaman.com](https://observer.gessaman.com/) flashes. Since
pile 1.7 an exit node speaks the same dialect, from the same console lines, beside
its MeshMaster uplink — and the uplink always comes first.

**It is off by default.** A board does nothing of this until an `mqtt1.preset`
(or `mqtt2.preset`) is set on the console, and it stops the moment both are set
back to `none` or `erase confirm` forgets them. MeshMaster sees none of what is
published; it receives only the observer's **state**, in the heartbeat, and
shows it on an *Observer* card
([below](#what-meshmaster-shows); meshmaster.dk
[D-46](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md)).

**Since task p1.25-78 MeshMaster may set these keys**, on the exit node's
*Settings* tab, which took back one sentence of D-46
([D-56](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md)):
every `mqtt` and `mqttN` key of [`console.md`](console.md#keys) is reported by
the board and can be changed from that page, a password among them —
**write-only**, set from there and never read back, so the page says *set* or
*not set* and shows nothing of it. There is still **no job** for any of it and
nothing is pushed at the board: a change waits for the board's next heartbeat
and is then applied exactly as the same line typed at the console would be, by
the same check and the same store, and `get mqtt.status` tells the same story
either way. Three things have not changed. The brokers are still somebody
else's service and MeshMaster still sees nothing of what is published. The
sign-in is still this node's own identity, and nothing of it is settable from
anywhere. And **an observer is still opt-in**: a slot is off until a preset is
set for it, and whoever may set one from the page is the exit node's own owner
or an admin in a full session and nobody else — the same circle that may
retire the exit node altogether. What that page may never do is set WiFi, the
server's address or the token: those four keys are the console's for ever, the
board does not report them, and an ask that named one is refused by name
([`console.md`](console.md#what-meshmasterdk-may-set)). This page is where all
of it is written down.

## The lines to type

**Both brokers fit on all three boards.** Measured on 2 November with task p1.9-36's
lighter TLS, on a Heltec V3: the board has 120 392 bytes free with no broker, one
broker connection costs 19 468 of them, and the MeshMaster uplink's call dips
6 404 over the connection it keeps or 26 404 for the rare handshake — so two
brokers and a handshake together leave about 55 000 free. On `v0.5.0` a slot cost
63 564 and a second one never got memory to connect (it stayed
*waiting-for-heap*). Since task p1.9-37 **all three boards open two slots**
(`src/observer/Board.h`: the Heltec V3, the Heltec V4 and the ThinkNode M7), so
every line of the guide below takes on a V3 as it does on a V4 or an M7, and
`get mqtt.status` shows two slots. The gate is still what decides, board by
board and minute by minute: a slot the heap cannot take waits instead of
connecting, a slot whose own handshake the heap cannot take waits too, and a
MeshMaster call that comes near the floor closes the highest slot for ten
minutes ([*What it costs*](#what-it-costs-and-the-order-of-priority)). **A board
that holds one of the two runs one and says so**, which is not an error: `status`
reads *1 of 2 slot(s) connected, 1 waiting for heap (not an error)*.

The Danish observer guide, as the console of this firmware takes it. `set` takes
effect at once — no `reboot` is needed for any line here, though the guide's
`reboot` lines are accepted and do what they say.

```
# Grundlæggende opsætning
set timezone CEST            answered: this firmware keeps UTC and publishes in UTC
set bridge.source rx         answered: an exit node publishes what it receives, forwards nothing

# WiFi opsætning
set wifi.ssid navn_ssid
set wifi.pwd password        wifi.pwd is wifi.pass; echoes as asterisks

# MQTT opsætning, sæt IATA til en af: AAL, AAR, BLL, ODE, CPH eller RNN
set mqtt.iata XXX
set mqtt.owner [PublicKeyPåDinNode]     your own node's key, 64 hex: the token names you as the owner

# MeshView opsætning i slot 1
set mqtt1.preset meshview    the guide's four `custom` lines as one name (below)

# MeshMapper opsætning i slot 2
set mqtt2.preset meshmapper

# Hvor noden står - giver observeren en position på kortene
set lat 56.162939
set lon 10.203921
```

`set lat` and `set lon` are not in that guide: they are this firmware's two keys
for *where the node stands*, and what they are for is
[*A position for the observer*](#a-position-for-the-observer) below. The rest of
the lines are the guide's.

`set mqtt1.preset meshview` is the guide's four lines —
`set mqtt1.preset custom`, `set mqtt1.server wss://mqtt.meshview.dk:443/mqtt`,
`set mqtt1.audience mqtt.meshview.dk`, `set mqtt1.topic meshcore/{iata}/{device}/{type}` —
which are also accepted as typed. `get mqtt.presets` lists the presets; `get mqtt.status`
shows the two slots; `status`'s `observer` line is the summary.
[`console.md`](console.md) has every key.

A broker of your own is a `custom` slot: `set mqttN.server wss://host:port/path`
(or `mqtts://host:port`; `ws://` and `mqtt://` are refused, see *TLS* below),
then `set mqttN.audience host` for the token sign-in, or `set mqttN.username …`
and `set mqttN.password …` for a broker that wants those; `set mqttN.topic …`
for a template other than `meshcore/{iata}/{device}/{type}`.

## What is published, and to whom

To each configured slot's broker, and to nobody else:

| Topic | Message | QoS | Retained |
|---|---|---|---|
| `meshcore/{iata}/{device}/packets` | every packet the radio received — the frame's raw bytes as hex, its hash, type, route, lengths, SNR, RSSI, the rebroadcast score and the path — as the observer firmware's `packets` message, byte for byte | 0 | no |
| `meshcore/{iata}/{device}/status` | `online`: the node's name and key, board, firmware, radio settings, uptime, heap, how many slots are up — at connect and every five minutes (the observer firmware's `mqtt.interval` default). **The firmware is the MeshCore this image is built from**, as a stock build of that commit names itself — `v1.19.0-a292187` — and **the client is `meshmaster-agent/<version>`**, so the *Firmware* and *Client* columns on these maps read as every other observer's do (task p1.28-85). The agent's own line, `meshmaster-agent <version> on MeshCore <tag>`, is what `status` and the boot log print | 1 | where the preset allows: meshmapper yes, meshview no (a custom slot's rule) |
| the same topic, as the last will | `offline`, left by the broker when the connection is lost without a goodbye | 1 | as above |
| the packets topic, again | **this node's own advert** — a companion advert with the position `lat` and `lon` give it, the name it publishes under and the clock's time, signed with the node's own key, its path stating the **two-byte** hash width this board's floods use — as a `packets` message with direction `tx`, which is what the observer firmware publishes of a self-advert its radio has sent. Only while both keys are set: after the `status` of each connect, at once after `lat`, `lon` or `mqtt.origin` changes, and every twelve hours ([*A position for the observer*](#a-position-for-the-observer)) | 0 | no |
| `meshcore/{iata}/{device}/neighbors` | the repeaters this node hears at **zero hops**, each with its SNR, when it was last heard and the flood regions it answers a regions request with — MeshView's *Direct neighbours* — once every `mqtt.neighbors.interval` hours (24) while `mqtt.neighbors` is on, and after `discover.scopes` ([*Neighbours*](#neighbours), task p1.8-33) | 0 | as the status |

`{device}` is this node's public key, 64 uppercase hex — the same string
`status` prints and meshmaster.dk shows. Nothing in this firmware decodes a
payload, logs it or shows it; the raw bytes go from the radio into the message
and out, as on every observer on these maps. The messages are
`src/observer/Dialect.h`'s, held to fixtures written from the observer firmware's
source (`test/test_observer`).

**The sign-in** is the observer firmware's JWT: header `{"alg":"Ed25519","typ":"JWT"}`,
claims with this node's public key, the broker's name as audience, `iat`, `exp`
(24 hours, 5 minutes less for slot 2 so the two do not renew together),
`mqtt.owner` and `mqtt.email` when set and `client`, which is the same
`meshmaster-agent/<version>` the status message publishes as its `client_version`
— signed with the node's own Ed25519 key, the signature as 128 hex
characters. Username `v1_<KEY>`, password the token. It is renewed five minutes before it expires, with a new session,
because MQTT takes a password at CONNECT and nowhere after. The private key never
leaves MeshCore's identity; nothing of a token is ever printed.

## A position for the observer

On the maps an observer's position is **its node's**: meshview.dk shows the
`lat`, `lon` and role of the node record with the same public key, and it fills
a node record from that node's **adverts**. The `status` message carries no
position — not here and not in the observer firmware. An exit node sends no
advert on the radio, so until task p1.24-76 the four exit-node observers on that
map had no node record at all, and so no position and no role.

So an exit node makes **an advert of its own** and publishes it to its brokers.
It is a `packets` message with direction `tx`, which is exactly what the
observer firmware publishes of the self-advert its radio has just sent
(its `mqtt.tx` default is `advert`), and the site takes such an advert: one
observation, direction `tx`, an empty path, a valid signature.

**Nothing of it is ever sent on the radio.** Thomas's choice, 3 December: the
brokers only. The bytes are built, formatted into the message and forgotten; no
part of the observer can hand a packet to the dispatcher, and the air-time
budget is not asked for anything (`test/test_observer` greps `src/observer/`
for every sending primitive MeshCore has).

**The two lines.** `set lat 56.162939` and `set lon 10.203921`, decimal degrees,
-90..90 and -180..180. They are kept to the **microdegree**, which is the unit
an advert carries, so `get lat` says back the six decimals that were typed; a
seventh is rounded into the sixth. Both unset by default, both forgotten by
`erase confirm`, and **nothing is published until both are set** — a latitude
without a longitude is not a position. [`console.md`](console.md) has the keys.

**What the advert says.** A *companion* (`ADV_TYPE_CHAT`), which is what an exit
node is on the mesh — it hears adverts and forwards nothing — with the position
and the name the brokers already see it under (`mqtt.origin`, or
`MeshMaster-` and the first four characters of the key), stamped with the clock's
time and signed with the node's own Ed25519 key. It is built anew every time, so
its timestamp moves and the site's *last seen* with it. An advert's app data is
32 bytes and a position takes nine of them, so **a name is cut to 23 bytes**
where `mqtt.origin` allows 31 — cut at a whole character, never in the middle of
one. `get mqtt.status`'s `advert` line says how much of the name fits.

**It says two bytes.** A frame's second byte carries the width of its path's
hashes and the number of hops it has taken, and this advert has taken none — but
the width is still stated, and meshview.dk reads a node's hash width off its
advert. Every flood this board originates goes out at **two bytes**, never one,
because two repeaters whose keys share a first byte would both repeat a packet
addressed to that byte; so the advert states two as well, from the same constant
the floods take theirs from. MeshCore's own default is one, which is what this
advert said until task p1.27-80 and why the first exit node with a position was
listed on the map as a one-byte node.

**When.** To each connected slot: after the `status` of every connect, at once
after `lat`, `lon` or `mqtt.origin` changes, and **every twelve hours**
otherwise. Twelve hours is one constant with no key for it. With either key
unset there is no advert and every message a slot sends is byte for byte the one
it sent before any of this existed.

```
> set lat 56.162939
ok lat
> set lon 10.203921
ok lon
> get lat
lat 56.162939
> get mqtt.status
...
advert    position 56.162939, 10.203921 as "MeshMaster-7F3A" (15 of 23 byte(s) of name); 2 sent, last at 12:03:20, next at 00:03:20
```

With no position the same line reads *no position: set lat and set lon to give
this node's observer one on the maps; nothing of it is ever sent on the radio*.
The log says one line per advert and no coordinates in it:

```
[12:03:20] I observer: slot 1 meshview: the node's own advert (574 bytes) is handed to the broker
```

The heartbeat is unchanged: MeshMaster still receives the observer's **state**
and nothing else, and it has no field for a position. Setting one from the exit
node's page is phase 1.25.

## Neighbours

MeshView's page for a node has a **Direct neighbours** section: the repeaters
the node hears at zero hops, each with its SNR and the flood regions it is
configured with. It is drawn from the `neighbors` message the observer firmware
publishes once a day, and since task p1.8-33 an exit node publishes the same
one, built the same way:

- **The table.** A repeater's advert heard with **no hops** — the frame came
  from its own radio, not through another repeater — puts it in a table of
  twenty: its key, the SNR and RSSI the radio measured, when it was heard. A
  twenty-first replaces the one heard longest ago. The table is a fixed array
  (`src/observer/Neighbours.h`); nothing is allocated for it. Once per cycle it
  is refreshed by a **node discovery** — one `CTL_TYPE_NODE_DISCOVER_REQ` for
  repeaters, zero hop, the same request the repeater firmware's own
  `discover.neighbors` sends — and sixty seconds of taking the answers. Since
  MeshCore 1.18 (`f19733e4`, #3538) a repeater whose `flood.advert.interval` is
  0 — with its local `advert.interval` 0 too, which the repeater's own CLI makes
  it on the first `set` — is a *hidden node* that answers no node discovery, so
  the discovery misses it and only the adverts it sends, if any, put it in the
  table.
- **The scopes.** Then one anonymous **regions** request per neighbour, newest
  first: the login's datagram with two other bytes, `{tag}{0x01}{0x00}`, sent
  **direct on an empty path**, because a repeater answers it only when the
  request was direct, and at most four times in three minutes. The reply is the
  comma-separated names of the regions the repeater floods (`exportNamesTo` with
  `REGION_DENY_FLOOD`), which is what its own console's `region` lists with `F`;
  bounded to 256 characters, cut at valid UTF-8. A neighbour is `responded`,
  `timeout` or `send_failed`, with the observer firmware's own timeout: the
  repeater's response delay, its CAD window, one retry, and the air time of a
  full packet twice, at this radio's settings — a few seconds at SF 8.
- **The exit node's rules around it.** Nothing of the sweep goes on the air
  while a job is open or in flight; a request waits for the **airtime gate the
  jobs share** (`JobRunner::gate`) and is counted on it, so a sweep of twenty
  neighbours at the default budget of two a minute takes about ten minutes and
  a job claimed in the middle of it waits for the one query that is on the air
  and nothing more — a query is synchronous and bounded by the timeout. The
  frames of the sweep are decoded exactly as a job's are: the peer is set for
  the query and forgotten after it, and every other frame is released as it
  always was. The discovery's answers are the one new thing let through, for
  the sixty seconds the window is open, and they are plaintext.
- **The report.** `timestamp`, `origin`, `origin_id`, `total_neighbors`,
  `queried_neighbors`, `truncated`, `self: { scopes: "", default_scope: <flood.scope> }`
  — an exit node forwards no flood, so it has no regions of its own, which is
  what a repeater with none says; its `default_scope` is `flood.scope`, or `*`
  — and one entry per neighbour: `pubkey` (64 uppercase hex), `snr` (dB),
  `heard_secs_ago`, `scopes`, `status`, sorted by recency, then SNR, then key,
  at most twenty and at most 10 KB, byte for byte the observer firmware's field
  order (`test/test_observer`, `fixtures/neighbours.fixture`). It is built once
  into a buffer of its own (static, like the queues) and handed to each
  connected slot **one at a time** — the next only when the previous one's
  outbox has drained, because the client copies a message into its outbox and
  this one is ten kilobytes — at QoS 0, retained where the preset allows (the
  status topic's rule). It goes out only when the gate says the heap can take
  the outbox's copy on top of the uplink's next call, the floor and the margin;
  otherwise that cycle is **skipped** and `get mqtt.status` says so. It is never
  published from inside a MeshMaster call: the uplink's calls are synchronous,
  and the observer's loop never runs during one. CoreScope's ingestor (the
  software behind MeshView) reads `self.scopes` as the node's own, a neighbour's
  scopes only when its status is `responded`, drops a key that is not 64 hex
  and a timestamp more than five minutes ahead of its clock — all of which this
  report satisfies by construction.
- **When.** Every `mqtt.neighbors.interval` hours (12..336, default 24) while
  `mqtt.neighbors` is `on` — the default here; the observer firmware's is off,
  but an exit node's observer is already opt-in slot by slot, and the report is
  why one is on — and only when a broker slot is connected, because the report
  has nowhere else to go. The first cycle runs five minutes after the sweep is
  switched on, so the table has heard a round of adverts and the slots have had
  their handshakes. `discover.scopes` runs one cycle now, whatever the setting
  and the schedule say, and prints the table as it stands:

  ```
  > discover.scopes
  neighbours 2 heard at zero hops (table of 20); nbr: next in 23h 12m, last ok 47m 50s ago, 2 neighbours, 2 responded
    key           snr     rssi  heard       last cycle
    8F1A2B3C4D5E   12.25   -71      38 s ago  responded: dk,dk-aarhus
    C0FFEE0123AB    4.50   -98    1402 s ago  responded: *
  cycle     starts now: 60 s of node discovery, then one regions request per neighbour on the airtime budget; the report goes to every connected slot (get mqtt.status: nbr)
  ```

  The cycle runs in the background of the main loop; the log says how it went
  (`neighbours: node discovery sent …`, `neighbours: regions request to 8F1A: responded, scopes dk,dk-aarhus`,
  `neighbours: report built (812 bytes, 2 neighbours, 2 responded), going to 1 slot(s)`,
  `observer: slot 1 meshview: the neighbours report (812 bytes) is handed to the broker`),
  and `get mqtt.status`'s `nbr:` line has the schedule and the last outcome.
- **What it costs.** On the air: one zero-hop control packet and one anonymous
  request per neighbour per cycle — twenty-one transactions a day at most, on
  the jobs' own budget — and the repeaters' replies. In heap: nothing for the
  table or the report; the outbox's copy of the report, up to 10 KB per slot
  while the client sends it, which is what the gate checks before it is offered
  (`get mqtt.status`'s `memory` line has the figures; the row *the neighbour
  report's peak* in [*What it costs*](#what-it-costs-and-the-order-of-priority)).
  In static RAM: the table (about 1 KB), the sweep's snapshot (about 6 KB, the
  twenty entries with their scopes) and the report buffer (10 KB).
- **Which repeaters answer.** Any stock MeshCore repeater at the pin this
  firmware builds against: `handleAnonRegionsReq` is in its `MyMesh.cpp`,
  answered only to a direct request and limited by `anon_limiter` to four in
  three minutes. A repeater with no region map answers with nothing — an empty
  `scopes`, status `responded` — which is what MeshView shows as no scopes. A
  companion or a room server does not answer, and is not in the table either:
  only a repeater's advert enters it.
- **Two things that are not here**, by the task: RSSI in the report (the
  observer firmware's `feat/neighbors-rssi` is not in the released dialect; the
  console's table prints it) and a report on a slot whose custom topic has no
  `{type}` — it would land on the packets topic, so that slot gets none.

The status message, which MeshView showed with *—* for battery, noise floor and
TX/RX, now carries `noise_floor` from the radio, `tx_air_secs` and `rx_air_secs`
from the dispatcher's air-time counters, `recv_errors` — the frames the radio
received and dropped since boot, CRC and header errors among them, as MeshCore
counts them — and `battery_mv` from the board's ADC
when it reads a volt or more (a board on USB with nothing on that pin reads
noise, which is left out). `noise_floor` is left out for the moment after an AGC
reset while the radio is sampling the floor again, because what MeshCore answers
then is `0` and that is not a level (task p1.18-66,
[`console.md`](console.md#the-radio-and-frames-lines-of-status)).

**Why a board restarted, and what its cable did.** The status message also
carries `reset_reason` — what the board called its last reset — and
`last_reboot`, the newest reason in its RTC reboot log (`reboots` on the
console), both strings at the top level after `repeat` and each left out when
unknown; the log, and so `last_reboot`, is gone after a power cut. A board with a
cable (the ThinkNode M7) adds `eth_connects`, `eth_link_losses` (the PHY lost its
link) and `eth_address_losses` (the address went with the link still up) to
`stats`, each since boot. All of it is this firmware's own and comes after
everything the observer firmware writes.

**Every slot down for ten minutes restarts the board.** An observer that is
enabled, has a slot configured and has had **no** slot connected for ten minutes
restarts itself and writes `mqtt: all N slots down M min, …` into the reboot log,
whatever its link says (`src/observer/MqttWatchdog.h`). One slot up resets the
count. Each such restart with no slot connected since doubles the next wait — 10,
20, 40, then 80 minutes at most — so brokers that are away for a long time do not
restart a board every ten minutes; the streak lives in RTC memory and goes back
to zero the moment a slot connects, or at a power cut. It does nothing while an
update is being fetched. The uplink's own guard (an hour and a half of
unanswered server calls with the link up) is unchanged.

## TLS

Every connection is verified; none is ever told to accept an unverified chain
(`test/test_tls_policy` greps the tree for the ways of saying so). The roots are
in `src/agent/TlsRoots.h` with their subject, validity and fingerprint beside the
PEM:

- **ISRG Root X2** and **ISRG Root X1** for the two presets. Read off the live
  chains on 27 October 2026: `mqtt.meshview.dk` and `mqtt.meshmapper.net` both
  serve Let's Encrypt's ECDSA chain (leaf ← YE1/YE2 ← Root YE ← ISRG Root X2,
  cross-signed by ISRG Root X1), which verifies against either root alone.
- A **custom** broker is verified against the same two first and, if its chain
  ends elsewhere, once against the ESP32 core's own certificate bundle — the
  Mozilla roots — exactly as the MeshMaster uplink does for meshmaster.dk. A chain
  that verifies against neither is refused with the reason, and the slot backs off.
- `ws://` and `mqtt://` are refused at `set mqttN.server`: the observer firmware
  skips certificate checks on those, and this one has nothing to skip them with.

## What it costs, and the order of priority

**The radio first, the MeshMaster uplink second, the observer last.** The
figures are this firmware's own, measured on the bench, not the observer
firmware's (`src/observer/Board.h`, where each one says where it comes from).
The **ThinkNode M7** shares the second column to the byte: `Board.h` gives it the
Heltec V4's figures for the same reason the V4 has the V3's - nobody who wrote
them has an M7, so each is the conservative one - and its PSRAM is the octal
module `sdkconfig.thinknode_m7.defaults` configures, so the large TLS buffers go
there as they do on a V4. The one thing it does not share is the display panel,
which it has none of (task p1.28-81).

| | Heltec V3 | Heltec V4 and ThinkNode M7 |
|---|---|---|
| internal heap free, idle, no slot | 120 392 (measured 2 Nov 2026 on FD9B **on the build that became `v0.6.0`**, ten minutes after boot; 136 580 on `v0.4.0`). **Out of date: see the row below** | not measured; the same core, so about the same less what PSRAM's own bookkeeping takes |
| one slot costs | **19 468** internal (measured 2 Nov 2026 **on `v0.6.0`**: 120 392 → 100 924 with MeshView up, where `v0.5.0` cost 63 564) | **19 468** internal — the V3's figure unreduced, because since 36 a connection holds no mbedtls allocation over the 4 KB threshold between records — and up to **40 960** PSRAM while a record is in flight (not measured on a V4) |
| the uplink's call dips (both **on `v0.6.0`**) | **6 404** over the kept connection (120 392 → 113 988), **26 404** for a handshake (120 392 → 93 988 — one handshake in sixteen calls); the gate assumes the handshake until the board has measured a call of its own, and then uses *what that call dipped* | the same two figures, unreduced (not measured on a V4) |
| the floor a call must stay above | 16 384 (not measured, and the walk never came near it: 69 736 was the lowest the board ever saw with a slot up) | the same |
| the gate's margin | 4 096 | the same |
| **slots the gate will open** | **2** | **2** |
| where the TLS buffers are | internal heap, and only while a record is in flight (task p1.9-36) | PSRAM (every mbedtls allocation of 4 KB and over, through a hook on its allocator - `src/platform/TlsHeap.cpp`) |
| the hour with one slot up | 100 924 free, **69 736** min ever, 86 004 largest block; one handshake in fifty-five calls, and the slot's own handshake dipped to 74 960 (measured 2 Nov 2026 **on `v0.6.0`**) | not walked: Thomas had no V4 on 2 November, so **two slots on a V4 are expected, not measured** |
| **16 December 2026, the same board (FD9B) on `0.7.13`** | **38 172** free, **10 828** min ever, 24 564 largest block, half a minute after a power-on with both slots configured; **39 896** free a quarter of an hour later with both slots up, two jobs run and no error counted, and `min ever` still the start's. The board had closed slot 1 for ten minutes earlier that day, a call having dipped to 13 552 - under the floor. **Nothing of it leaks at rest**: the least the heap ever saw is the start's own. Of the 82 220 bytes between this row and the first, **33 856 are the image's static RAM** (189 452 at `v0.6.0`, 223 308 today - `tools/check-ram.py`, task p1.32-92) and most of the rest is the two broker slots the row above was measured without. `status`' `boot` line is what says which part of a start takes the remainder ([`console.md`](console.md#the-boot-line-of-status-and-where-the-memory-went)) | not read |
| **0.7.14, by arithmetic - no board has said yet** | **about 73 000** free with both slots up, where the row above read 39 896: task p1.32-93 gave a V3 back **26 624 bytes of static RAM** (223 380 -> 196 756, `tools/check-ram.py`) and **6 400 bytes of heap** the start used to take and keep (four of WiFi's eight static TX buffers, `sdkconfig.defaults`), which is 33 024 between them. **By arithmetic and not measured**: a session can build and count bytes and cannot hold a board, so this row stays *by arithmetic* until a `status` from Risskov replaces it with a reading - the `heap` and `boot` lines a quarter of an hour after a start, with both slots up. The figures the gate itself uses are still 2 November's and are task p1.32-94's to correct | not read |

So:

- A slot connects only while **free internal heap is at least one slot + the
  uplink's dip + the floor + the margin**, and the largest free block holds one
  TLS content buffer (17 KB) on a V3 or the handshake's largest internal
  allocation (4 KB) on a V4, whose PSRAM must in turn hold the slot's 40 KB and a
  17 KB block. With the figures above and no call measured yet that is **66 352**
  on either board - the conservative sum, because it assumes the handshake - and a
  V3 at rest has 120 392, so the first slot opens without waiting and the second
  looks at 100 924. The board then swaps in **what its own last call dipped**
  (`status`'s `uplink` line, *lowest during*) as soon as it has one: a call over
  the kept connection dips 6 404, and the gate asks for 46 352. Below the figure a
  slot waits (`waiting-for-heap`) and looks again every five seconds;
  `get mqtt.status`'s `memory` line prints the whole sum and which dip is in
  force.
- **And only while the heap holds the handshake a slot of this board has actually
  been measured making** (task p1.32-94). The sum above is what a slot costs *at
  rest*; its own handshake takes far more than that while it lasts, and that is
  the moment Risskov ran out of memory in on 16 December - a Heltec V3 whose
  start had taken the heap to 10 828 bytes with nothing else running, which lost
  one slot to the gate and an hour later both to transport errors. So as soon as
  a slot of this board has made a
  handshake, the board measures what it cost (free heap before, the least during,
  and when - `get mqtt.status`'s `handshake` lines) and the gate asks for **free
  heap less that, at or above the floor** as well. It asks for the floor on top of
  the handshake and **no room for a call of the uplink**, because since task
  p1.31-95 no call runs inside a slot's handshake: they all wait for the turn
  first (the bullet below). Until one has been measured on
  this boot the gate is the sum above and nothing else. A slot the second
  condition refuses reads
  `heap 42000 free, the last handshake took 26404, floor 16384` and looks again
  every five seconds, as it always has.
- **One handshake at a time, the uplink's included, on a board without PSRAM**
  (task p1.32-94). Two slots never open at once - the second waits for the
  first's handshake - and since that task the **MeshMaster uplink takes the same
  turn**: a slot does not begin to connect while a call of the uplink is in
  flight, and **every call of the uplink waits for a slot's handshake to end
  before it begins**, *fifteen seconds at most*, and then goes anyway. The uplink
  is never the one to lose, so the wait is bounded and the call is always made.
  **Every call, and not only one that opens a connection** (task p1.31-95): a
  call over the kept connection makes no handshake of its own, but it still takes
  6 000 to 9 000 bytes of heap while it runs, and one of those inside a slot's
  handshake is what took Risskov to 2 740 free bytes on 16 December. The waiting
  costs an ordinary call nothing - there is nothing to wait for unless a slot is
  opening at that moment, and a slot's handshake against a broker lasts a second
  or two. On a board **with** PSRAM none of this applies - the large mbedtls
  allocations go there, so two handshakes never meet in the internal heap - and
  nothing on a V4 or an M7 waits for anything it did not wait for before.
  `get mqtt.status`'s `turns` line says which board it is and how often a call
  has had to wait.
- **A fetch of a release closes every slot, and nothing opens while it runs.**
  Before the first request of a fetch leaves — whether meshmaster.dk's *Update*
  started it or `update fetch` at the console — every slot that is up or opening
  is closed, and none opens again until the fetch has ended. Their state is
  `standing-down`, and it is **not** counted as `gave way`: nothing went wrong.
  An exit node stops all its observers before it tries to update, because a
  release is 1.5 MB fetched over the same TLS as a slot's own and each open slot
  holds a 16 KB content buffer whenever a record is in flight. On 20 November
  Aarhus C — the one board of the fleet with both slots connected — could not
  finish a single range of 0.7.5, and Risskov, with one slot, took the same
  release in a minute. When the fetch is **refused** the slots open again at
  once, by the ordinary rule above and with no ten minutes to wait out; when it
  is **fetched** a switch follows within a pass or two and the board restarts, so
  they stay down over it rather than opening a session the restart would throw
  away. A board whose switch never came has them back a minute later rather than
  needing a reboot.
- **The gate keeps watching.** Every MeshMaster call's lowest free heap is read
  (task p1.8-30 measures it); a call that **dipped under the floor** while a slot
  was up - it went through, but nearly did not - closes the **highest slot for
  ten minutes**, exactly as a call that **failed for want of memory** does
  (mbedtls said an allocation failed, or the largest free block after the failure
  could not hold a TLS buffer). `get mqtt.status` counts both as `gave way N
  time(s)`, and the slot's `last error` says which it was and the figures. Since
  task p1.32-94 **a connect that fails says what the heap was** too - the free
  heap and the largest free block at the failure, after the reason it already had
  (`transport error (esp 0x0, tls -0x0000); heap 39896 free, largest block
  24564`) - because a transport error reads the same whether the board had 40 000
  bytes free or 11 000. A sign-in the *broker* refused carries no figures: that
  is the broker's answer and the board's memory had nothing to do with it. A
  handshake call on a V3 with a slot up is the case that trips it: the kept
  connection makes those rare (the server closes an idle one after about two
  minutes, and the walk saw one handshake in fifty-five calls), and the walk of
  2 November is where `min ever` answered whether a slot on a V3 fits - **69 736**
  over an hour with MeshView up, four times the floor, so no call of that hour
  came near it. Two slots take the same arithmetic 19 468 lower, to about 50 000,
  which is why both are allowed.
- **A board has the slots its memory allows**, and since task p1.9-37 that is
  **two on all three boards**: every line of the Danish guide takes on a V3, and
  `set mqtt2.preset meshmapper` is no longer refused anywhere. The mechanism is
  still there for a board that fits one - such a board answers
  `error: mqtt2.preset: this board has memory for one broker only` and shows a
  stored slot 2 off with the same words - but none of the three boards this
  repository builds is one. Task p1.9-36 is why: the ESP-IDF is built from source
  with mbedtls's buffers allocated per record rather than per connection (README,
  *Building it*), which took a slot from 63 564 bytes to 19 468 and the uplink's
  handshake from 81 116 to 26 404. The figures above are the walk of 2 November
  that measured it.
- **Two slots allowed is not two slots open.** A profile says how many the gate
  *may* open; the heap says how many it does. A board with room for one runs one
  and keeps looking for the other every five seconds - `status` reads *1 of 2
  slot(s) connected, 1 waiting for heap (not an error)* and the heartbeat carries
  the waiting slot's state and its reason, so the exit node's Observer card shows
  the same thing. **No rule picks which broker**: the slots are tried in order, so
  the lower one is simply the one that opened first.
- The client runs on its own task: a publish is an enqueue, and the mesh loop and
  the agent loop never wait on a broker. Its sizes are set with their arithmetic
  in `src/net/MqttClient.cpp`: a 512-byte receive buffer (nothing is subscribed),
  a 1 792-byte send buffer (the CONNECT with its 768-byte token and its 768-byte
  will, whole - larger than any packet message) and a 6 144-byte task stack
  (esp-mqtt's default, with the lowest it ever got printed by `get mqtt.status`
  so the bench can say whether a smaller one would do). Between the radio and the
  client is a queue of 2 KB per slot — about three packet messages — oldest
  dropped and counted when it fills; a slot that is not connected drops at once
  and hoards nothing. The brokers see the packets a connected node hears, not a
  backlog. The queue is static RAM, not heap, so it stays: shrinking it would
  free nothing the gate counts.
- Static RAM: the connections and their queues are about 7.6 KB of the image's
  RAM (57.8 % of the V3's 320 KB, 189 452 bytes, at task p1.9-37); the TLS contexts and esp-mqtt's
  tasks are heap, taken when a slot connects and given back when it closes.
  `status`'s `heap` line (and on a V4 its `psram` figures) is where to read it.
- **The neighbour report's peak** (task p1.8-33): the report is built into a
  static 10 KB buffer and costs the heap nothing until it is handed to a
  client, which copies it into its outbox — up to **10 KB of internal heap per
  slot** while the client sends it, one slot at a time. Before it is offered,
  the gate asks for *free heap ≥ the report + the uplink's dip + the floor + the
  margin* and a block the copy fits in; below that the cycle is skipped and
  `nbr:` says `skipped (heap)`. Not measured on a board yet: the bench walk of
  pile 1.8 reads `status`'s `min ever` after a cycle.

## What the console shows

```
> get mqtt.status
observer  slot 1 meshview connected, slot 2 meshmapper connected; iata AAR, origin "MeshMaster-7F3A"; 412 packet message(s) made, 0 did not fit; 2 of 2 slot(s) connected (get mqtt.status)
slot 1 meshview (wss://mqtt.meshview.dk:443/mqtt): connected since 12:03:20, root ISRG Root X1/X2; 413 published, 0 dropped, 0 queued; 1 connects, 0 refusal(s), 0 error(s), 0 renewal(s), gave way 0 time(s); last error: none
slot 2 meshmapper (wss://mqtt.meshmapper.net:443/mqtt): connected since 12:03:26, root ISRG Root X1/X2; 409 published, 4 dropped, 0 queued; 1 connects, 0 refusal(s), 0 error(s), 0 renewal(s), gave way 0 time(s); last error: none
memory    heltec_v4 opens 2 slot(s) while free heap >= 45528 (one slot 19468 + the uplink's dip 5580 measured + floor 16384 + margin 4096) and the largest block >= 4096 (now 121304 and 65524); and psram >= 40960 with a 17408 block (now 1894320 and 1835008): the TLS buffers, its last call's lowest 115724; a call under the floor closes the highest slot for 10 min
nbr: next in 22h 41m, last ok 1h 18m ago, 7 neighbours, 5 responded
uplink    0 memory failure(s) so far, 41 call(s); the last 121304 free before, lowest 115724 during, 121180 after
handshake slot 1: 121304 free before, 95340 the least during (25964 taken), 1724 s ago
handshake slot 2: 101836 free before, 76120 the least during (25716 taken), 1718 s ago
turns     not on this board: its TLS buffers are in psram, so two handshakes do not meet
tls       buffers of 4096 bytes and over in psram: 9 allocation(s) routed there, 0 fell back to internal heap
stack     loop task: 16384 bytes, the least ever free 11240
stack     slot 1 task: 6144 bytes, the least ever free 2328
stack     slot 2 task: 6144 bytes, the least ever free 2312
```

That is a V4. A V3 prints the same two slots — `heltec_v3 opens 2 slot(s) while
free heap >= 45528 (one slot 19468 + the uplink's dip 5580 measured + floor 16384
+ margin 4096) and the largest block >= 17408 (now …); a measured slot handshake
took 25964, so free heap >= 42348 too` — with no `psram` figures,
`tls buffers in internal heap (this board has no psram)` in place of the `tls`
line above, and a `turns` line that reads
`one at a time: nobody is in a handshake; 2 call(s) waited, the longest 1240 ms,
0 went anyway, 0 slot(s) held back`. A ThinkNode M7 reads as the V4 does, under
its own name. A board whose profile opened one slot would show the second as
`slot 2 meshmapper: off (this board has memory for one broker only)`; none of the
three boards this repository builds is such a board (task p1.9-37).

**And a V3 that holds one slot of the two** — the thing task p1.32-94 exists for —
reads like this, with nothing in it counted as an error:

```
> get mqtt.status
observer  slot 1 meshview connected, slot 2 meshmapper waiting-for-heap; iata AAR, origin "MeshMaster-7F3A"; 412 packet message(s) made, 0 did not fit; 1 of 2 slot(s) connected, 1 waiting for heap (not an error) (get mqtt.status)
slot 1 meshview (wss://mqtt.meshview.dk:443/mqtt): connected since 12:03:20, root ISRG Root X1/X2; 413 published, 0 dropped, 0 queued; 1 connects, 0 refusal(s), 0 error(s), 0 renewal(s), gave way 0 time(s); last error: none
slot 2 meshmapper (wss://mqtt.meshmapper.net:443/mqtt): waiting for heap since 12:03:26, next look in 3 s; 0 published, 0 dropped, 0 queued; 0 connects, 0 refusal(s), 0 error(s), 0 renewal(s), gave way 0 time(s); last error: heap 42000 free, the last handshake took 26404, floor 16384
memory    heltec_v3 opens 2 slot(s) while free heap >= 42948 (one slot 19468 + the uplink's dip 3000 measured + floor 16384 + margin 4096) and the largest block >= 17408 (now 42000 and 24564); a measured slot handshake took 26404, so free heap >= 42788 too; a call under the floor closes the highest slot for 10 min
```

Slot 2 has `0 connects, 0 refusal(s), 0 error(s)` and `gave way 0 time(s)`:
nothing failed and nothing was lost — it never opened, because the board said
there was no room for the moment of opening it. It looks again every five
seconds, for ever, and opens the moment the heap allows. **Which slot runs is not
a decision**: the slots are tried in order, so slot 1 is the one that happened to
open first.

**Read line by line**, because every number in it answers a question the bench
asks:

| Line | What to read in it |
|---|---|
| `observer  …` | the same line `status` prints: each slot and its state, then the region code, the origin name, how many packet messages this board has **made** (not published — that is per slot), how many did not fit the message buffer, and *N of M slot(s) connected*. When the observer is off it says `off:` and **why** — *no slot configured*, *mqtt.iata is not set*, *no identity* — which is the first line to read when nothing is happening |
| `slot N <preset> (<url>)` | which broker this slot is and how it is reached. `slot 2 none: off (preset is none)` is an empty slot and is not a fault |
| `… : <state> since <time>` | the state word and when it was entered, by this board's clock. The seven words are below; `backing off since …, next attempt in N s` and `waiting for heap since …, looks again in N s` carry the wait as well |
| `root ISRG Root X1/X2` | which CA store verified this connection — the two roots this firmware carries, or `the core's bundle` for a custom broker whose chain ends elsewhere. Never *unverified*: there is no such state |
| `N published, N dropped, N queued` | **published** is what the broker took, packets and status alike; **dropped** is packet messages this slot threw away — its 2 KB queue was full, or it was not connected; **queued** is what is waiting in that queue right now. `dropped` climbing while `published` does not is a slot that is down, not a slot that is slow |
| `N connects, N refusal(s), N error(s), N renewal(s), gave way N time(s)` | sessions the broker accepted; CONNECTs it refused; transport failures and lost connections; tokens made again before they expired (about one a day per slot); and how often this slot closed so the MeshMaster uplink could have the heap — after a call of the uplink's that failed for want of memory, or one that went through but dipped under the floor. **`gave way` climbing on a healthy board is the board being too small for the slot and a handshake at once**: the slot's `last error` says which call did it and the figures, and `src/observer/Board.h` and `Connection.h` (the floor) are where the constants are |
| `last error: <phrase>` | the last refusal or failure, one phrase and its numbers (`bad username or password (CONNACK 4)`, `tls handshake failed (tls -0x7780, errno 104); heap 39896 free, largest block 24564`), or `none`. Since task p1.32-94 a failure that is **not** a refusal carries the free heap and the largest free block at the moment it failed, after the reason; a slot `waiting-for-heap` carries the three figures the gate refused it on. This is the line to copy verbatim into a bench note; it is also the one the heartbeat carries, so MeshMaster's card shows the same words |
| `memory  …` | the board, how many slots it opens, and the sum a slot opens above — one slot, the uplink's dip (`measured` from this board's last call, or `assumed` from the table above until it has made one), the floor, the margin — then the block the largest allocation needs, the heap as it is **now** (free, and the largest block), on a V4 the same for PSRAM, the last call's lowest free heap, and the rule that closes a slot. If `now` is under the sum, a slot is waiting and its line says so |
| `nbr: …` | the neighbour report ([*Neighbours*](#neighbours)): when the next cycle runs (`next in 22h 41m`; `running (discovery, 42 s left)` or `running (query 3 of 7)` while one does; `due, waiting for a slot` when it is time but no broker is connected; `off (mqtt.neighbors off)`), how the last report went and how long ago (`ok`, `skipped (heap)`, `failed` — no slot took it — `no slot`, or `none yet`), how many repeaters are in the table now and how many of the last cycle's answered. `discover.scopes` prints the table itself |
| `uplink  …` | how often the uplink's call has failed for want of memory, how many calls it has made, and what the last one cost (`status`'s `uplink` line has the same, with the kept connection) |
| `handshake slot N: …` | **what that slot's last handshake cost the internal heap** (task p1.32-94): the free heap before it, the least seen while it ran, what the two make - *N taken* - and how long ago. It is the figure the `memory` line's second condition is made of, and until a slot has made one on this boot it reads `none measured yet` and the gate asks for the sum alone. A *taken* figure climbing over the boots is a board whose handshake is getting more expensive, and the figure to put in a bench note |
| `turns  …` | **who may make the next handshake** (tasks p1.32-94 and p1.31-95). On a board without PSRAM: whether anybody is in one now, how many **calls** of the uplink have had to wait for a slot - every call waits, not only one that opens a connection - the longest such wait, how many waited the whole fifteen seconds and went anyway, and how many times a slot was told to wait for a call. `0 went anyway` is a board where every handshake ended well inside the bound; **above zero is a handshake that did not end in fifteen seconds**, and the one figure of this line to send back. On a board with PSRAM it says so and counts nothing: the large TLS buffers are in PSRAM there, so two handshakes never meet |
| `tls  …` | where the TLS buffers are: PSRAM on a V4 (with how many allocations went there and how many had to fall back to internal heap - a V4 with fallbacks is a V4 whose PSRAM is full, which should not happen), the internal heap on a V3 |
| `stack  …` | the **loop task** first — the same line the boot and `status` print, there for scale — and then each slot's task stack and the least of it that was ever free since the slot opened, read on the task itself; the bench's figure for whether the stack could be smaller ([`console.md`](console.md#the-stack-lines-and-the-command-each-one-is-in)) |

A slot's state is one of `off`, `waiting-for-wifi`, `waiting-for-clock` (a token
carries an issue time; nothing is sent before SNTP or the server set the clock),
`waiting-for-heap`, `standing-down` (a release is being fetched: the bullet above),
`connecting`, `connected`, `backing-off` (a refused sign-in,
a failed handshake or a lost connection: 5 s, doubled each time to ten minutes,
with the reason). **Those eight words are a contract**, not a display string:
the heartbeat carries each slot's state and meshmaster.dk shows it, so renaming
one here changes what the Observer card says
(`test/test_connection` holds them).

The OLED's third line gains `MQTT 2/2` against its right edge while a slot is
configured — `HB 12:03:14  MQTT 2/2` — and says nothing about MQTT when none is.

The log says connects, refusals and drops as counts and reasons and nothing else:

```
[12:03:14] I observer: slot 1 meshview: wss://mqtt.meshview.dk:443/mqtt, token, topics meshcore/AAR/7F3A…/packets
[12:03:19] I observer: slot 1 meshview: connecting to wss://mqtt.meshview.dk:443/mqtt with token, root ISRG Root X1/X2
[12:03:20] I observer: slot 1 meshview: connected (root ISRG Root X1/X2; 1 connects)
[12:03:25] I observer: slot 2 meshmapper: connecting to wss://mqtt.meshmapper.net:443/mqtt with token, root ISRG Root X1/X2
[12:03:26] I observer: slot 2 meshmapper: connected (root ISRG Root X1/X2; 1 connects)
[13:41:02] W observer: slot 2 meshmapper: connection lost; next attempt in 5 s (0 refusal(s), 1 error(s))
[13:41:08] I observer: slot 2 meshmapper: connected (root ISRG Root X1/X2; 2 connects)
```

Never a packet, a token or a password: `test/test_connection` runs the whole
state machine against a fake broker and reads the log ring back to hold it.

## What MeshMaster shows

The heartbeat carries the observer's **state** and nothing else, and only while
the observer is on: a board with both slots `none` sends a heartbeat with no
observer object in it at all, byte for byte the heartbeat it sent before this
existed. When it is on, the object is the region code and one entry per slot —
the preset, the broker, the state word, when the slot entered that state, how
many messages were published, how many were dropped, and the last error. That is
the whole of it: **not a packet, not a byte of one, not the radio's numbers for
one, and not a count of them per key.** What a slot sent is between this node
and that broker.

The exit node's page, `/exit-nodes/{id}`, then draws an **Observer** card from
the newest object it has received:

- A lead line, *It publishes every packet it hears to its community brokers, set
  up on its own console* — or, when a slot is down, *…and one of its brokers is
  not taking it now.*
- One row per slot: **slot 1 · meshview — connected since 4 minutes ago**, the
  broker under it with *1420 published, 3 dropped*, and the slot's last error in
  amber when there is one. A slot that is off reads *no broker*.
- *Reported <when>*, and a Help panel saying what **dropped** and **published**
  count and that MeshMaster relays and stores no packet.
- The exit nodes list gains an **Observer** column, *connected over configured* —
  `2/2`, `0/1` — and it is **empty** for an exit node that is not one, because
  most are not and a column of dashes is noise.

Two things that card does deliberately. A state word MeshMaster has never heard
of is **kept and shown as it came** rather than refused, so this firmware can
gain a state before the server has heard of it; only `connected` is ever counted
as connected. And an observer object with a field over the server's bound is
**refused by name while the rest of the heartbeat is still taken** — a broker's
name being too long must never take an exit node off the air. The bounds are
`preset` 32, `host` 64, `state` 32 and `lastError` 120 characters, and six
slots; everything this firmware can produce is inside them.

The card **disappears a day** after the observer is switched off — a day of
heartbeats carrying none, which is long enough that a reboot or a reflash does
not empty it.

## Privacy, in one place

The observer forwards the raw bytes the radio received — as every observer on
these maps does — to the brokers the node's owner configured, and to nobody
else. Nothing in this firmware decodes them, logs them or shows them; MeshMaster
receives only the observer's state (meshmaster.dk D-46). `mqtt.owner` and
`mqtt.email` go into the token and nowhere else; the brokers use them to show
you your own node.

**A position goes to the brokers only when its owner types one.** `lat` and
`lon` are unset on a board out of the box, and with either of them unset nothing
of a position is published anywhere. Once both are set they go into this node's
own advert and to the same broker slots as everything else above — and to
**nothing on the radio**: the advert is never transmitted, so no neighbour, no
repeater and no stranger within range ever hears where the board stands. The
position is not in the heartbeat either, so MeshMaster does not have it. It is
on the local serial console (`get lat`, `get mqtt.status`) because the person
reading that console is the person who typed it.
