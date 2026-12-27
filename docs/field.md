# In the field: a board at a window, and what to do when it goes quiet

Written to be the only page open on a laptop beside a windowsill. It takes a
Heltec V3 or V4 from a cable on a bench to an exit node that has been up for a
week, and it says what every line the board can show you means.

**With an Elecrow ThinkNode M7 in your hand, start at
[§11](#11-a-thinknode-m7-from-the-box)** — the sheet for that board, which has an
Ethernet port, no display, and which **nobody who wrote or released this firmware
has ever run**.

The desk-bound half of this — every command and every key — is
[`console.md`](console.md); flashing and the images are
[`README.md`](../README.md); the server's side of an exit node is
meshmaster.dk's own [`docs/ops/exit-nodes.md`](https://github.com/twinoak/meshmaster.dk/blob/master/docs/ops/exit-nodes.md).
This page is the order of operations and the troubleshooting.

---

## 1. What you need with you

- The board — a **Heltec V3** or a **Heltec V4**, with its antenna screwed on,
  or an **Elecrow ThinkNode M7** ([§11](#11-a-thinknode-m7-from-the-box) is that
  board's own sheet, and it needs a patch cable too).
  *Never power a LoRa board without an antenna.*
- A USB-C cable that carries **data**. A charge-only cable is the single most
  common wasted half-hour.
- A laptop with a terminal at 115 200 baud (`pio device monitor -b 115200`,
  PuTTY, `screen /dev/ttyACM0 115200`).
- The WiFi name and passphrase of the house the board will live in.
- A login to meshmaster.dk that may register an exit node, with a second factor
  inside the re-authentication window — *Register* is a gated action.

A board is provisioned **over its USB port and nowhere else**: there is no
serial console over the network and no captive portal
([EXIT-NODES §5](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#5-the-agent),
"What it cannot do"). Whatever is typed here is typed once, at the bench.

## 2. The bench: from a dark board to a heartbeat

**A Heltec's walk.** A ThinkNode M7 is provisioned with one thing typed — its
token — because its cable carries and takes an address by DHCP:
[§11](#11-a-thinknode-m7-from-the-box) is that board's walk in full.

1. **Flash it.** `pio run -e heltec_v3 -t upload`, or the merged image from a
   release with `esptool` — [`README.md`](../README.md) has both lines. Use
   `-e heltec_v4` for a V4. Either keeps a provisioned board's settings and its
   identity, with the one exception README's *Flashing it* spells out: the
   **first** merged flash of a release carrying this firmware's partition table
   over a board provisioned under `v0.1.1` or earlier forgets the settings — not
   the identity — and is steps 4 to 7 again, with a new token.
2. **Open the port.** The banner, then a `>` prompt. If nothing appears, it is
   the cable.
3. **`status`.** An identity of 64 hex characters, the radio parameters,
   `wifi off`, `no time`, `server not configured`. Write the identity down:
   that is the board's **companion public key** and it is what the exit node is
   known by. It is made once from radio noise, lives in SPIFFS, and survives a
   reflash and an `erase confirm`.
4. **`set wifi.ssid …` and `set wifi.pass …`.** The passphrase echoes as
   asterisks and is printed by nothing afterwards. Within a few seconds
   `wifi: connected` and an address, then `clock: … from sntp`.
5. **Register the exit node** on meshmaster.dk (`/exit-nodes/new`): owner,
   label, location, hardware, transport **onboard**. The token is shown once.
6. **`set meshmaster.url https://meshmaster.dk`** and
   **`set meshmaster.token mma_…`**. The log says `server: GET …/agent/v1/config`
   and then `server: config ok: agent <id> "<label>" …`. Within one poll
   interval the exit node's row is **online** and its transport column says
   *onboard · Heltec V3*.
7. **`server`** and **`errors`**: the heartbeat, when the next one is due, and
   every counter at zero.

**Nothing to type about the flood scope** (task p1.8-32): `flood.scope` is `dk`
out of the box, which is the Danish standard's region, and a board outside that
standard is the only one that needs `set flood.scope <region>` or
`set flood.scope *`. `get flood.scope` prints the region and the transport key
it derives, and `status`'s `flood` line counts which shape of flood was
answered — [`console.md`](console.md) has both.

**Its address on the network, and its name there.** `status`'s `wifi` line ends
with `mac …, name meshmaster-xxxx` ([`console.md`](console.md#the-wifi-line-of-status-and-the-name-on-the-network)).
The **mac** is the board's address on the network — the chip's own, burnt in at
the factory, and the same after a reflash, an `erase confirm` and an update — so
**reserve an address in the router by that**, never by the IP the board happens
to have been given. The **name** is what the board calls itself in the router's
list of leases, and it is built from the same address, so two boards are two
names there: that is how you tell which line is which when you go to reserve.
Neither can be set, and the line says both before any WiFi name has been typed,
which is when you want them.

Nothing is stored anywhere else, and no reboot is part of provisioning: every
`set` takes effect at once.

## 3. The window

- **One hop is the goal, two is acceptable, three is diagnostic-only**
  ([EXIT-NODES §12](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#12-placement-guidance-for-the-uis-help-text)).
  Put the board where its antenna can see the sky in the direction of the
  repeaters, not behind a radiator or a metal blind.
- **Vertical antenna**, a hand's width from the window glass and from anything
  metal. A board flat on a sill with the antenna horizontal loses most of its
  range to polarisation alone.
- **USB power from a wall charger**, not a laptop that sleeps. The board draws
  little and has no battery management worth relying on for this.
- **Out of the sun.** An ESP32-S3 behind south-facing glass in July gets hot
  enough to matter.
- Leave it ten minutes and read `mesh`: the adverts heard, and the last five
  with their names, roles, hops and SNR. If the repeater you care about is not
  in that list at zero hops, move the board before you do anything else. The
  keys it does hear turn up under **Unknown nodes** on the server within a
  minute or two.

## 4. The OLED's four lines

The display **stays on**: `display.timeout` is the seconds of no button press
after which it goes dark, and its default is `0`, which never turns it off. A
**click on the user button** (PRG, GPIO 0) toggles it - off when it is on, on
when it is off. `set display.timeout 300` gives back the five minutes this
firmware did until the display task, without a rebuild and without a reboot.

```
ID: 46F6     12:03:14      <- who: the key's first four, and the clock (or "no time")
WiFi: yes Online: yes      <- the link, and whether the last call to the server was answered
Heartbeat: 12:03:14        <- when meshmaster.dk last heard from this board
Idle, last 12:34:56        <- what it is doing, or why it is doing nothing
```

Line one is `no identity` alone if the radio did not come up - the console
still works and the board hears nothing. Line two is the glance: *WiFi* is the
link, *Online* is the last call having been answered **and** nothing waiting
before the next - so a deploy's 503 that says *come back in 45 s* makes it
`no`, because that is a wait and not an answer. Line three is
`Heartbeat: none` until the first one.

**Line four is the one to read when something is wrong.** Line two's *no* says
something is wrong; line four says what:

| Line four | What it means | What to do |
|---|---|---|
| `Job 1234 acl.set` | a job is on the air, this id and this type | nothing; it is working |
| `Idle, last 12:34:56` | nothing is running; the newest job ended then | nothing |
| `Idle, no jobs yet` | nothing has run since this board started | nothing, unless line two says *no* |
| `no wifi` | the WiFi link is down, so the server cannot be reached either | `status` says how far the retry has got; §6 |
| `no token: set it` | the link is up and no agent token has been set | `set meshmaster.token <token>` from the exit node's page; §2 |
| `no server: retry 45s` | the link is up and there is a wait before the next call | §6; the countdown is the next attempt, whether it is a backoff or a 503's `Retry-After` |
| `token revoked/wrong` | the token was revoked, or is wrong | §6; nothing is sent until it is set again |

A board that is up but unprovisioned shows `WiFi: no Online: no` and `no wifi`:
there is no SSID to join. Give it one and the line becomes `no token: set it`
until the token is set, which is the state the first merged flash leaves
behind. Through a deploy of meshmaster.dk the line reads
`no server: retry Ns` and *Online* is `no` - the server answered 503 and said
when to come back, which is a wait and not an answer. The console's `status` and `server` have everything
the lines leave out - the IP address, the certificate root, the config call's
own answer, the poll interval.

## 5. What the exit node's page says, and what to do about it

`online` is a heartbeat within three poll intervals, `quiet` is one within
24 hours, `offline` is neither
([EXIT-NODES §10](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#10-exit-node-lifecycle-and-health)).

**The page says *quiet* or *offline*.** The board cannot be asked over the
network — there is no ssh here. Walk to it with a cable, and read four things
in this order:

```console
> reboots
this boot Task watchdog reset, up 0d 00:04:12; watchdog 90 s on the loop task
counted   3 restart(s) since the last power cut, 2 of them this firmware's own
last five newest first: when, uptime at the time, why
  09:14:33   after 1d 07:22:41  Task watchdog reset
  02:51:09   after 0d 19:04:55  12 server calls in a row got no answer, with wifi up
  ...
> errors
> server
> dump
```

- **`reboots`** first, because it answers "has it been restarting?" in one
  line. Three kinds of entry:
  - *asked for on the console* — somebody typed `reboot`.
  - *N server calls in a row got no answer, with wifi up* — the board decided
    its own TLS stack was wedged and restarted to clear it. One of these after
    a long server outage is normal; a string of them means the server (or the
    route to it) has been down, not the board.
  - anything else — the board's own name for the reset: *Task watchdog reset*,
    *Brownout reset*, *Panic reset*. A watchdog reset is the loop stuck for
    90 seconds, which on this firmware means a network call that never came
    back. A brownout is the power supply: change the charger or the cable.
  - *log empty: the RTC memory did not survive* — a power cut. The log lives in
    RTC memory, which a reflash and a watchdog reset keep and a loss of power
    does not.
- **`errors`** second: the six counters the heartbeat carries, and the ones
  beside them. `httpFailures` climbing with `observationsDropped` and
  `resultsDropped` at zero is a short outage the buffers absorbed;
  `resultsDropped` above zero means a job's answer was lost for good.
- **`server`** third: the last heartbeat, the next, the backoff in force.
- **`dump`** last, which prints the final four kilobytes of the log — about
  fifty lines, the same bytes the port printed when nobody was watching. That
  is where the reason usually is.

**The page's Firmware tab says *handed over*, and then nothing for a while.**
That is the update running, and it is normal: since the release of task p1.15-61
a press of *Update* goes out in the reply to this board's next heartbeat — within
two minutes — and the board then does the steps itself, restarting once or twice.
The tab shows the step the board's own heartbeat last carried, which is all the
server hears until the end:

| the step | what the board is doing |
|---|---|
| `check` | deciding whether it can take this release at all |
| `adding-slot` | writing the one sector of its partition table; the restart follows |
| `fetching` | downloading the release into the slot that is not running. A download whose pieces keep stopping part-way writes the step again at a quarter, a half and three quarters of the file, with how far it is and why the last piece stopped (§9, *A fetch that crawls*) |
| `switching` | the boot choice is set and the restart follows |
| `proving` | the new firmware is running and has ten minutes to prove itself |

and then one of four endings, which is what the tab finally says:

| the ending | what it means, and what to do |
|---|---|
| *updated to X* (`committed`) | the new firmware runs and has proved itself. Nothing to do |
| *rolled back* | it ran, did not prove itself, and the old one runs again. **Nothing to do at the window**: the exit node is itself again. The journal says what was missing — no link, no server, or *restarted during the trial* — so fix that and press *Update* again |
| *refused* | nothing was switched, and the word says why: `inProgress` (an update was already in hand), `table` (this board's table is one the firmware will not write — `update` at the console says so), `current` (the release asked for is the one it runs), `fetch` (the release could not be downloaded) or `check` with a number 1 to 5 (the signature, the manifest, the image for this board, the file's hash, the descriptor) |
| *stuck* | the board cannot say what happened. Walk to it: `update` on the console prints the ask, the step it reached and the journal |

`table` is the refusal of **`other` alone**: a table this firmware does not
recognise is one it will not write over, and that board needs the merged image
over USB (§9). A board whose `update` says **`one`** is *not* refused — since the
release of p1.15-61 it adds the second slot itself at the first ask, which is
what the `adding-slot` step above is, and `update slot` at the console does the
same thing by hand.

A *stuck* that came out of `adding-slot` says in its journal which of two things
happened: *the table is the one the board had*, which is a board that is exactly
as it was and can be asked again, or *the sector holds no partition table*, which
is a board to walk to now — §9 says what it is doing about it and what not to do.

**The page says *online* but the jobs come back `unreachable`.** That is the
radio, not the network: `mesh` to see whether the repeater is heard at all, and
a `discover` from its page to find a path. Moving the board a metre is often
the whole fix.

**The page says *companion changed*.** The board's identity changed, which
happens only if SPIFFS was wiped or the board was replaced. Every ACL grant
named the old key: confirm the new key on the exit node's page and re-run each
association's grant.

## 6. When the board cannot reach the server

Both retries of this firmware back off the same way — a doubling sequence with
**jitter**, so that a houseful of boards that lost the same router do not all
come back at the same second:

| | first | then | ceiling |
|---|---|---|---|
| WiFi | 5 s | ×2 | 5 min |
| the server, link proven | 30 s | ×2 | **2 min** |
| the server, link not proven | 30 s | ×2 | 10 min |

and each wait is that step plus or minus a quarter. The log says both numbers:
`server: next attempt in 88 s (the 120 s step, jittered)`.

**The link proven** is the link that carries up *and* a time that came off the
network (`status` says `from sntp`, or `from server`) — the cable on a board on a
cable, WiFi on a board on WiFi. Then the board's own end is
working and the only thing left not answering is meshmaster.dk, which deserves
a call within two minutes rather than within ten: a release of the server costs
a minute or two and the wait used to outlast it by a quarter of an hour, so the
exit node read *quiet* long after the server was back (bench, 3 October 2026).
A board whose link is **not** proven — a WiFi that associates and goes nowhere, a
captive portal, a DNS that answers nothing — keeps the ten minutes it always
had, because then the suspect is at this end.

**And a server that says when to come back is believed.** A 503 (or a 502 or a
504) carrying `Retry-After` holds for exactly that, to the second, and nothing
doubles — the log says `server: http 503; the wait is Retry-After's 90 s`. That
is the 429's rule, which rate limiting always had, extended to the three
statuses a deploy answers. A 5xx with no header backs off as above.

Through all of it **the mesh keeps running**: the radio is listening, adverts
go into the ring, and the ring holds 64 of them — when it is full the oldest is
dropped and counted, and the count is the heartbeat's `observationsDropped`.
Job results the server did not *reach* are kept the same way, oldest dropped and
counted (`resultsDropped`), and posted late with the bytes and the client id
they were written with, which is why a late result is still a good result: the
server takes it and de-duplicates.

**A result the server turns away is not kept.** When the server answers and its
answer is about what the result *said* — an http 400, 404, 409, 410, 413 or 422 —
the same bytes would be turned away at every wake for ever, so that result is
dropped there and then, and the results behind it are posted in the same breath.
`status` says how many have gone and what the last was answered with, `jobs`
marks the job *(refused by the server: http 400)*, and the log line names the job
and the status. A 401, a 403, a 429 and every 5xx are not that: they are the
token, a pause of this exit node or the server itself, and the result waits as
before. One such result sat oldest in a unit's buffer on 24 November 2026 and held
three hours of a repeater's readings behind it.

**The connection it keeps, and a router that drops idle sessions.** Since task
p1.8-30 the uplink keeps one TLS connection to meshmaster.dk between calls
rather than building one per call ([`console.md`](console.md), the `uplink`
line of `status`). The server closes an idle connection after about two
minutes (IIS's default, measured at 128 s on 31 October 2026), which is
longer than the idle heartbeat's 120 s, so most calls go over the kept
connection and the handshake - the expensive part, in heap and in seconds -
is paid once per connection rather than once per call. A home router that
drops a TCP session that has been quiet for less than that is the one thing
in the way: the board cannot see a silent drop, so its next call goes over the
dead connection, waits out the 15 s reply timeout, and is then made again on
a new connection **inside the same call** (`uplink: the kept connection was
dead under the request; reopened inside the call`). The call is answered, the
loop counts no failure, and the only sign is that call's extra fifteen seconds
and the `reopened in-call` count on the `uplink` line. A router that does that
at every idle interval turns the kept connection back into one per call,
fifteen seconds slower; if the count climbs with the calls, raise the router's
TCP idle timeout above two minutes or accept it. A connection the server or the
router closes *properly* costs nothing at all: the board sees the close before
the request and handshakes anew.

**What the board will do by itself.** After twelve consecutive unanswered
calls *with the WiFi link up*, **and** an hour and a half of them, it decides
the TLS stack is wedged and restarts, having written the reason into RTC memory
first. Both conditions, because at the two-minute ceiling above twelve failures
can be twenty minutes end to end and twenty minutes of a server being away is
an ordinary deploy, not a wedged stack. That is the whole of its self-healing,
and `reboots` is where it confesses to it (`12 server calls in a row got no
answer in 94 min, wifi up`). It will not do that while the link is down: a
router that is off is not something a reboot fixes. `errors` prints how far
along both conditions are.

**What it will not do.** It has no journal: a restart, a reflash or a power cut
loses whatever was in the buffers. Flash a board when the mesh is quiet, or
accept the gap.

**A 401.** `server: the token was refused (http 401)` halts everything but the
console, because retrying fixes neither a revoked token nor a wrong one. Set
`meshmaster.token` again and the loop starts without a reboot.

### A board on a cable

A ThinkNode M7 has an Ethernet port, and on that board `status` has a `cable`
line and a `link` line beside the `wifi` one
([`console.md`](console.md)). **The cable carries whenever it can; WiFi is the
fallback and only ever one of the two is up.** So when such a board cannot reach
the server, read the `link` line first — it says which link carries and what the
rule is waiting for — and then the line of that link:

| `link` says | what is going on | what to do |
|---|---|---|
| `the cable carries, wifi stopped` | the normal state of a board on a cable | nothing; the trouble is further out, as above |
| `the cable has not answered yet` | the first five seconds of a boot | wait |
| `the cable has a link and no address, N s before wifi starts` | the port is plugged into something, and DHCP has not replied | if it stays there, it is the DHCP server or the switch. The board falls back to WiFi by itself after 30 s **if `wifi.ssid` is set** |
| `no cable, so wifi carries` | nothing is plugged in, or nothing is at the other end | check the cable and the port's own LEDs; the board is on WiFi meanwhile |
| `no cable, and wifi.ssid is unset` | a board with no cable and no fallback | plug the cable back in, or set `wifi.ssid` and `wifi.pass` |
| `the cable carries, wifi stops in N s` | the cable has just come back and WiFi is still carrying | wait; it is ten seconds |

**Falling back takes as long as joining WiFi takes** — up to twenty seconds for
the attempt, and the backoff above if it fails — because the two interfaces are
never up together: there is one route and one set of name servers, and the `link`
line is the answer rather than a guess. Pulling the cable on a board whose
`wifi.ssid` is unset leaves it with no network at all, and `status` says so.

**A change of carrier is a new connection**, exactly as a WiFi link that fell and
came back is: the kept TLS connection to meshmaster.dk is remade, the clock asks
the network for the time again, the broker sessions are made again, and the
board's connect count — the heartbeat's `wifiReconnects` plus one — goes up by
one. A fetch that was running when the carrier changed ends the way one does when
WiFi drops under it, and `update fetch` begins it again
([§9](#9-updating-a-board-that-is-already-in-the-field)).

**The cable's own MAC is not the station's.** An M7 shows up in a router's lease
list under one name and two addresses, one per link; a reservation for the cable
is made by the address on the `cable` line.

**The boot starts the network whether WiFi starts or not.** On a board whose
cable carries from boot the WiFi driver is never started — but the network layer
under both links, which is what resolves a server's name, is started at every
boot on every board. Release 0.7.16 restarted an M7 on a cable a few seconds
after boot for want of it (`Panic / exception reset` in the update journal, and
the trial put the old firmware back); this firmware does not. If a board on a
cable ever prints `wifi: the core's network layer would not start`, it has no
network on either link and that line is the one to copy back.

## 7. Pulling the log ring

```console
> dump
log       3980 of 4096 bytes, 412 line(s) written, 369 overwritten
---- the log, oldest first ----
[09:12:44] I wifi: connected, 192.168.1.20, rssi -67 dBm
[09:12:46] I server: config ok: agent 17 "Window at Grenaa", ...
...
---- end ----
```

Copy it out of the terminal. Four kilobytes is about fifty lines — enough for a
boot, a join, a clock, a config call and a job or two, which is the window
around whatever went wrong. It holds exactly what the port printed: no secret
can be in it that was not on the terminal already, because the redaction
happens where a line is written and not here. If you want more than that, set
`log.level debug` and leave a terminal attached.

## 8. The week at the window

The exit criterion for this firmware is a board that has answered every job
type at least once against a real repeater and has been up for a week with no
hand on it. On the seventh day, with a cable:

- `status` — `up 7d hh:mm:ss`, and a `heap free` and `min ever` that have not
  moved since the first day. Every buffer this firmware has is `.bss`; a heap
  figure that walks downward is a leak and is worth a report. The `uplink`
  line's handshakes should be a small fraction of its calls, and `reopened
  in-call` near zero - a count that climbs with the calls is the router
  dropping idle sessions (§6).
- `reboots` — ideally *none remembered* and `0 restart(s) since the last power
  cut`.
- `errors` — `overheard` will be large at a busy window and is not a fault;
  `observationsDropped` and `resultsDropped` should be 0 or should match an
  outage you know about.
- `jobs` — the last ten, all `ok`, and a transaction count that matches what
  the server's job rows say.
- `dump` — the last four kilobytes, for the record.
- `mesh` — the repeaters still heard, at the hop counts they were heard at on
  day one.
- `flood` on `status` — the three counts of flooded transactions (task
  p1.8-32). On a settled board most of them are `scoped`, because every
  repeater MeshMaster knows a path to is reached **directly** and a flood only
  happens when it does not. `unscoped N` is the one to read: it is how often the
  second, scope-less try was the one that answered, which means a repeater out
  there has no region map yet. `none` climbing is a repeater nobody can reach in
  either shape, and `discover` on its page is the next step.

### A board that stopped hearing

**The symptom.** The board sends and is heard, and almost nothing it asks for
comes back. Every read through it ends *no reply (direct)*, hour after hour,
from repeaters that are still in `mesh` and still hear it; the repeaters' own
charts on meshmaster.dk show holes where that exit node's reads should be, and
another exit node on the same mesh is fine. On `status`, `frames rx` has stopped
rising while `tx` goes on.

**What was seen.** From the evening of 19 November 2026 until it was restarted
the next morning, the exit node at Risskov did exactly that: 10 of 12 hours
without a reply for one repeater, 11 of 12 for another, and its first try at the
repeater standing beside it failed every hour from 20:00 to 06:00 UTC. A
repeater heard *it* at the same -96 dBm in the middle of that night as by day.
The two nights before were clean; a restart cured it. Two repeaters had stood
beside the board for days, heard at -41 and -53 dBm, and were handled and moved
that afternoon.

**What to do.** `reboot` ends it at once, and that is still the answer if it
happens. Since task p1.18-66 the firmware should end it by itself: MeshCore's
dispatcher resets the radio's receiver every `agc.reset.interval` seconds — four
unless you set it — so a receiver that has gone deaf is put back within one
interval and nothing of it reaches the server's charts. `status`' `radio` line
says the interval it is running with, and `set agc.reset.interval <seconds>`
changes it without a reboot (`0` turns the timer off;
[`console.md`](console.md#the-radio-and-frames-lines-of-status)). `noise floor
being measured` on the `frames` line is a floor that is being sampled again
after one of those resets, and is a number again a moment later.

**It is not proven.** Nothing the server keeps says what an exit node's receiver
was doing that night, and the state cannot be brought on at will. The reset is
what MeshCore has for it and what the repeaters run with; a week of quiet nights
is the only evidence there will be.

## 9. Updating a board that is already in the field

By flashing, and by nothing else
([`docs/ops/agent.md` §8](https://github.com/twinoak/meshmaster.dk/blob/master/docs/ops/agent.md#8-updating-the-agent--and-the-board-that-is-one)):
there is no package and no service to restart. Somebody stands at the board
with a USB cable.

- **The token and the identity survive.** Both live outside the application
  image — the token in NVS, the identity in SPIFFS — so the exit node comes
  back as itself, with its history, its budget and its associations. Either
  image keeps them: this firmware's partition table puts NVS above the
  application, where a merged image cannot reach it
  ([`boards/README.md`](../boards/README.md)). A board that is wiped is a
  revoke and a fresh registration.
- **One flash, once per board, forgets the token and the WiFi** and nothing
  else: the **first** merged image of a release carrying this firmware's
  partition table, flashed over a board provisioned under `v0.1.1` or earlier
  (whose table kept NVS in the span a merged image overwrites —
  [`README.md`](../README.md), *Flashing it*). The identity stays, `status`
  shows the same key, and the exit node is still itself with its associations;
  it needs its WiFi again and a **new** token from *Generate a new token* on
  its page — not a fresh registration. Upgrading such a board with the
  application image at `0x10000` keeps its old table and its settings, and
  postpones that to its next merged flash. After that one flash, no image
  reaches the settings again.
- **What is in RAM is lost**: unposted results and observations, and the reboot
  log. Do it when the mesh is quiet.
- **A board being replaced takes its key with it unless you move it.** The
  identity is what the repeaters and meshmaster.dk know the exit node by, and it
  lives on the board. `get prv.key` on the old one and `set prv.key` on the new
  one moves it, with a new token issued first and the old board switched off
  before the new one comes up - the walk is
  [`console.md`](console.md#moving-an-exit-node-to-a-new-board). Skip it and the
  new board is a key nobody has seen: admin routing through the exit node is
  suspended until an owner confirms the new companion, and every association has
  to be granted again.
- **A V4 is not a V3.** Flash `heltec_v4` images to a V4 and `heltec_v3` to a
  V3; the pin maps and the transmit power differ. A V4 out of the box transmits
  at 10 dBm because its external power amplifier adds the rest — `radio.tx 22`
  on a V4 is not 22 dBm at the socket, it is far more, and it is neither legal
  nor good for the amplifier. Leave `radio.tx` unset unless you know why you
  are changing it.

### The `stack` line, and what a small number means

Since task p1.17-65 the last line of the boot says how much of the loop task's
stack has never been used:

```
[+2s] I stack: loop task: 16384 bytes, the least ever free 11240
```

and since task p1.18-67 **`status`** says it again at any time, in the same
words (in 0.7.4 that line was in `get mqtt.status` alone, which is where the
observer's two broker tasks' own `stack` lines still are —
[`console.md`](console.md#the-stack-lines-and-the-command-each-one-is-in)):

```
stack     loop task: 16384 bytes, the least ever free 11240
```

That task is the one `setup()` and `loop()` run on, so it is the one
**everything** runs on: the console's command, the mesh, the heartbeat, the TLS
handshake, a release's signature, the fetch of a 1.4 MB image. *The least ever
free* only falls, and it falls at the deepest moment the board has had so far —
so the number to read is the one after the board has been online a while, and
again after an `update fetch`, which is the deepest thing it does.

- **A board that does not reach this line at all** is the shape 0.7.3 had: it
  restarted for ever after `clock: no time yet`, with *Stack canary watchpoint
  triggered (loopTask)* in between. Flash the **previous release's plain
  `.bin`** over USB; it comes back with its key, its token and its WiFi, and
  the release that did not start is one to withdraw.
- **Under about 4 000 bytes free** after a fetch is a board with no margin
  left: say so rather than updating other boards, because the next deep call is
  the one that does not fit. Nothing on the board can make the stack bigger —
  it is `CONFIG_ARDUINO_LOOP_STACK_SIZE` in the image — so the answer is a
  release with a larger one or with less on that task.
- **Over about 8 000 bytes free** is the figure 16 384 was chosen for: half the
  task has never been needed.
- **`nothing measured yet`** means no seam has answered, which cannot happen on
  a board past `setup()`; on a board it would be a bug worth reporting.

The numbers Thomas reads off a board go into `tasks/phase-1.17/FOLLOWUPS.md`:
they are the only measurement of what that task really uses.

### The `boot` line, and a board that has too little heap

Since task p1.32-92 `status` has a line under the `heap` line that says what
the heap had at each of six marks of the board's **start** - free heap and the
largest free block, in the order a board passes them:

```
heap      free 38172, min ever 10828, largest block 24564; after the tls call 59144
boot      free/largest block: settings 310284/204788, mesh 198432/110592, wifi 142000/90000, uplink 120392/102388, slot 1 100924/86004, slot 2 81456/70000
```

`settings` is the settings store open with nothing else allocated, `mesh` the
radio and MeshCore begun, `wifi` the link started, `uplink` the first TLS
handshake to meshmaster.dk done, and `slot 1` and `slot 2` each broker slot's
first connect. A mark not reached says `not yet`, and each is the **first**
reading and no other, so a slot that drops and reconnects does not rewrite it
([`console.md`](console.md#the-boot-line-of-status-and-where-the-memory-went)).

**Why to read it.** On 16 December 2026 Risskov had 38 172 bytes of free heap
half a minute after a power-on, where the same board had 120 392 on 2 November,
and twice that day it lost broker slots - once to the heap gate, once to
transport errors. Nothing leaked: the least the heap ever saw was the start's
own. Half of the fall is the image's static RAM, which has grown from 189 452
bytes at `v0.6.0` to 223 308 (and every build now holds that figure against
`tools/ram-figures.json`); the rest is the start, and this line is the only
place it is read.

- **Read it a quarter of an hour after a start**, with both slots up, and send
  the whole paste with `get mqtt.status`. `settings` less `wifi` is what the
  link cost on *this* board, and `uplink` less `slot 1` less `slot 2` is what
  each broker connection cost on it.
- **A slot stuck at `waiting-for-heap`** is a board whose free heap never
  reaches what `get mqtt.status`'s `memory` line asks for. The `boot` line says
  whether the board ever had it: if `wifi` is already under that figure,
  nothing a slot does will help and the answer is one broker instead of two
  (`set mqtt2.preset none`) or a release with less in it.
- **`nothing measured yet`** means no mark has been taken, which on a board
  past `setup()` cannot happen; on a board it would be a bug worth reporting.

### The second application slot, and the one command that writes flash

Since the release of task p1.15-57 the partition table has a second
application slot — `app1`, the place an update will be fetched into — and a
board flashed with the **merged** image has it from the first boot. A board
**upgraded with the plain `.bin` keeps the table it already has**, which is
right: the web flasher erases the whole board before it writes a merged image,
and that costs the key, the token and the WiFi. Such a board adds the slot
itself, once, when you ask it to.

```
> update
table     one
app0      0x010000, 0x330000 bytes
app1      none: this is the table boards were flashed with before the second slot existed
          type `update slot` to add it, then `reboot`; the settings and the identity are untouched
> update slot
added: app1 at 0x350000, 0x320000 bytes. Type `reboot`; the table is read at the next boot
> reboot
```

- `update` says one of three words and nothing else happens: **`two`** — the
  slot is there, and the two offsets are printed; **`one`** — the table is the
  one every merged image wrote before this release, and the slot can be added;
  **`other`** — the table is not one this firmware recognises, and it will not
  be written over. `other` is not a fault to fix at the window: flash the
  release's merged image over USB with `esptool` (never the web flasher) and
  the board has two slots at once.
- `update slot` is **the only command on this console that erases or writes
  flash**. It writes one sector of 4 kB at `0x8000`, reads it back and
  compares; it touches nothing else, and it restarts nothing. Settings,
  identity, token and WiFi are all outside it. **Do not pull the power while
  it runs.** A board cut off in that second needs the merged image over USB
  before it boots again — the only moment in this work that can leave a board
  needing a cable.
- On a board that is already `two`, `update slot` says so and writes nothing.

**A write that fails is tried again.** The new table is written and read back up
to three times; when it will not hold, the table the board came with is put back
the same way and as many times, because a board whose table is the one it had is
a board that boots. So `update slot` has three endings, and it names the one that
happened — with the tries, when it took more than one:

| what it says | what has happened | what to do |
|---|---|---|
| *added* (`added`) | the sector holds the new table, and the board has `app1` from the next boot | `reboot`, then `update` to see `two` |
| *the board is as it was* (`as-it-was`) | the new table would not hold, and the sector holds the one the board came with, byte for byte | nothing at the window: the board boots and runs as before. Try again later; if it keeps failing, flash the release's merged image over USB with `esptool` |
| *the sector holds NO table* (`no-table`) | neither table would hold. **This board does not boot if it restarts now** | **do not cut the power.** The firmware keeps putting the old table back, once a minute, for as long as it runs, and says so in the first line of `update` and of `status` until one holds. Leave it on the power and watch those lines. If you must move it, flash the merged image over USB first |

The third is rare and loud: the firmware has already asked six times by the time
it says it. While it stands, `update` and `status` both begin with

```
!!        DO NOT CUT THE POWER: the partition table's sector holds no table and the old one is being put back once a minute (2 more tries so far). A board that reboots first needs the merged image over USB
```

and that line goes away by itself the moment a write holds — the board is then as
it was, without the second slot, and can be asked again.

The server's own ask does the same writing with nobody at the window, so an ask
that ends *stuck* at `adding-slot` carries whichever of the last two it was in
its journal (§5).

### Fetching a release into the second slot

Since the release of task p1.15-59 a board with two slots can fetch a release
off meshmaster.dk into the slot it is not running and check it there. **Nothing
is switched by it**: the board goes on running the firmware it was running, and
the fetched image sits in the other slot until a later release can switch to it.
A person starts every fetch; nothing fetches a release because one exists.

```
> update fetch 12
fetch     /agent/v1/firmware/12: the manifest and its signature first, then the image in pieces; the steps follow
[12:03:11] I fetch: manifest.json: 1612 bytes
[12:03:11] I fetch: manifest.json.sig: 108 bytes
[12:03:12] I fetch: checks 1, 2 and 3 passed: twinoak-exitnode-firmware 0.8.0+1a2b3c4: the image exit-node.heltec_v3.868, 2 file(s)
[12:03:12] I fetch: meshmaster-agent-heltec_v3-v0.8.0.bin: 1446640 bytes wanted, by its hash
[12:03:13] I fetch: range 0-65535: http 206, 65536 bytes (65536 of 1446640 held)
...
[12:03:52] I fetch: checks 4 and 5 passed: ... the one descriptor at 0x1189C agrees with it
[12:03:52] W update: fetched 0.8.0+1a2b3c4, 1446640 bytes, sha 4f2a91c0b7d2e5a8...
> update
other     holds 0.8.0+1a2b3c4, 1446640 bytes, sha 4f2a91c0b7d2e5a8..., fetched from /agent/v1/firmware/12
```

- **The release id** is the number meshmaster.dk shows for the release. Nothing
  but digits is accepted, because the id goes into the path the board asks for.
- **It does not block the board.** The file comes down in ranges of 64 kB, one a
  pass of the main loop, so the radio keeps hearing, the heartbeat keeps going
  out and this console keeps answering while it runs. It is seconds to a minute
  on a good WiFi link.
- **The ending is one of four words.** `fetched` — the slot holds a judged
  image, and `update` says which. `check` with a number from 1 to 5 — the
  release was had and refused: 1 the signature, 2 the manifest, 3 no image for
  this board, 4 the size or the hash of what was written, 5 what the image says
  inside itself. `fetch` — the release could not be had: no link, a 404, a
  redirect, three requests in a row that brought nothing, a file that cost all
  the requests one file gets that make no headway, or a fetch that took all the
  time one gets (*A fetch that crawls* below). `slot` —
  this board has no second application slot; `update slot` adds one.
- **Anything but `fetched` leaves the slot unbootable**, by erasing its first
  sector. There is never half an image waiting to be switched to.
- **A restart does not continue a fetch**; it begins again. The record of a
  *judged* image does survive a restart, and `update` still shows it.
- **Nothing here erases or writes anything the board needs.** The settings, the
  identity, the token, the WiFi and the running application are all outside the
  slot being written.

### The observers stand down for a fetch

Since the release of task p1.19-68 **every broker slot is closed before a fetch
asks for its first byte, and none opens again until the fetch has ended.** It
happens whether meshmaster.dk's *Update* started the fetch or you typed
`update fetch` at the console, and `get mqtt.status` says so while it runs:

```
> get mqtt.status
observer  AAR, 2 slot(s) configured, 0 connected, origin MeshMaster-A1B2
slot 1 meshview (wss://mqtt.meshview.dk:443/mqtt): standing down since 12:03:11 for a release being fetched; 413 published, 0 dropped, 0 queued; 1 connects, 0 refusal(s), 0 error(s), 0 renewal(s), gave way 0 time(s); last error: standing down while a release is fetched
slot 2 meshmapper (wss://mqtt.meshmapper.net:443/mqtt): standing down since 12:03:11 for a release being fetched; 409 published, 4 dropped, 0 queued; 1 connects, 0 refusal(s), 0 error(s), 0 renewal(s), gave way 0 time(s); last error: standing down while a release is fetched
```

`gave way` does **not** move: nothing went wrong, and the slots stood down for
the update rather than losing to it. When the fetch is refused they open again at
once, with no ten minutes to wait out; when it is fetched a switch follows and
the board restarts, so they stay down over it. A slot whose preset is `none`
stays off through all of it.

Why: a release is 1.5 MB over the same TLS a slot uses, and each open slot holds
a 16 KB buffer for every record in flight. On 20 November Aarhus C, the one board
with both slots connected, could not finish a single range of 0.7.5; Risskov,
with one slot, took the same release in a minute.

### A range that stopped short, and what its line says

A fetch of twenty-five ranges can lose one and carry on. **A range that stopped
short and brought bytes that were kept is asked on from where it stopped**; only
a request that brought *nothing at all* is a failure, and three of those **in a
row** end the fetch. The line says which, and since task p1.19-68 it says why:

```
[12:03:19] I fetch: range 131072-196607 stopped at 48208 of 65536 bytes: client -5, tls -0x7f00, block 47092, no memory; asking on from 179280 (179280 of 1515024 held)
[12:03:21] E update: fetch: range 196608-262143 brought nothing: client -5, tls -0x7f00, block 47092, no memory (3 failure(s), which is all this fetch gets)
```

The same sentence is the last line of the journal on the board's *Firmware* tab
when meshmaster.dk asked for the update, so this is readable without a cable.
Four words, and what each one means:

| word | what it is | what to do |
|---|---|---|
| `client N` | what the HTTP client itself returned where the body stopped: the bytes it moved, or one of its own negative codes — `-5` the connection was lost, `-11` the read timed out, `-9` the slot refused the bytes | with `-5` or `-11`, the link or the memory below. Anything else is worth sending on |
| `tls -0xNNNN` | mbedtls's own error for that moment, in the notation its header uses. `-0x7f00` is *could not allocate*, which is the memory case; `-0x7280` and its neighbours are the link's | `-0x7f00` is the memory row below |
| `block N` | the largest single allocation the heap could still make. A TLS record needs **17 408** bytes of it | under about 20 000 the board had no room for the next record: the memory row below |
| `no memory` | the firmware's own reading of the two above, and it is counted with the uplink's memory failures (`get mqtt.status`'s `uplink` line) | the memory row below |

And what to do:

| the line says | what it is | what to do |
|---|---|---|
| `no memory`, or a `block` under about 20 000 | the board could not take a TLS record's buffer while the fetch ran | the observers already stand down for a fetch, so something else is holding the heap. `get mqtt.status`'s `memory` line and `status`'s `heap` line, both **after** the fetch, are the figures to send on. As a way through now: `set mqtt.preset none` and `set mqtt2.preset none`, `reboot`, fetch, then set them back — or the release's plain `.bin` over USB |
| `client -11` with a healthy `block` | the read timed out: the WiFi link, not the board | §6, and try again when the window is better. A fetch that is asked again begins from zero |
| `brought nothing` three times in a row | three requests in a row brought no byte at all | the two rows above, by what they say. A range that brought *some* bytes never ends a fetch |
| `last stop: …; H of S held, N of M request(s) made no headway, which is all one file gets` | N requests each brought under 8 kB, or nothing, and N is all a file gets — twice its ranges plus three | *A fetch that crawls* below: the words after `last stop:` are the reason, read against the table above |
| `last stop: …; H of S held after 900 s and M request(s), which is all the time one fetch gets` | the fetch was moving, and a quarter of an hour was not enough for it | the same: the words after `last stop:` |
| `cost N request(s) for M range(s), which is all one file gets` | **a board on 0.7.20 or older**, saying the first of the two rows above without the reason. On 19 December it was memory both times it was seen | cut the board's power, and ask for the update again as soon as it is online. That is what got Risskov through |
| `no reply` | no status line came back at all | §6: the board cannot reach the server |
| `http 404` | there is no such release, or this board may not see it | the release on meshmaster.dk, not the board |

### A fetch that crawls, and the two bounds that end one

On 19 December two V3 boards refused a release twice each with *cost 53
request(s) for 25 range(s), which is all one file gets*. Nearly every request had
stopped part-way through its 64 kB and been asked on from where it stopped: the
fetch was moving, and it ran out of requests because every request counted. The
refusal said what the fetch had cost and not why its ranges stopped.

Since the release of task p1.39-109 **a request that moved the file forward costs
nothing, however short of its range it stopped.** Moving it forward is 8 kB: the
slot holds at least 8 192 bytes more than the most it ever held in this fetch, or
all that was asked for at the file's end. A request that did not — one that
brought nothing, one that brought a handful of bytes, one whose `200` sent the
slot back to zero — costs one, as every request did before, and a file gets twice
its ranges plus three of those. And a fetch gets a quarter of an hour in all.

So the same boards with the same heap now fetch the release, slowly, and say so:

```
[10:33:07] I fetch: range 0-65535 stopped at 15440 of 65536 bytes: client -5, tls -0x7f00, block 14000, no memory; asking on from 15440 (15440 of 1590112 held)
...
[10:33:48] I update: fetching: 404912 of 1590112, 16 of 16 request(s) short: client -5, tls -0x7f00, block 14000, no memory
...
[10:35:44] I fetch: fetched 0.7.21, 1590112 bytes, sha 4f2a91c0b7d2e5a8... in 157412 ms: 66 request(s), 64 for the file, 0 failure(s), 63 short range(s), 0 restart(s)
```

The console has a line a request, as it always had. **The journal on the board's
*Firmware* tab has at most three**: `fetching` again when the file passes a
quarter, a half and three quarters, and only when a range has stopped short
since the last one — how far the file is, how many of the requests so far stopped
short, and the last stop's own words. A fetch whose ranges all came whole writes
none of them, so a journal with a second `fetching` in it is a board to look at
even when the update went through.

A fetch that does not get there ends in one of two sentences, and both begin
with the reason:

```
[10:43:11] E update: fetch: last stop: client -5, tls -0x7f00, block 14000, no memory; 1203984 of 1590112 held, 53 of 201 request(s) made no headway, which is all one file gets
[10:48:07] E update: fetch: last stop: client -11, block 90412; 771200 of 1590112 held after 900 s and 58 request(s), which is all the time one fetch gets
```

The journal's last line is the first 96 characters of that sentence: the words
after `last stop:` and how far the file was are always inside it, and what is
cut off is the end — the counts, which the console has. `no range stopped` in
their place means every request brought all it was asked for and the link was
simply too slow.

What to do, by the words after `last stop:`:

| they say | what it is | what to do |
|---|---|---|
| `no memory`, `tls -0x7f00`, or a `block` under about 20 000 | the heap could not hold a TLS record's buffer, so each connection was lost at the first full record and the next request paid a handshake | **cut the board's power and ask for the update again as soon as it is online**: a fresh heap is what cured it on 19 December. A board that cannot be reached with a hand wants the `status` `heap` line sent on instead |
| `client -11` or `client -5` with a healthy `block` | the link dropped the connection or went silent | §6, and ask again when the window is better. A fetch that is asked again begins from zero |
| `http 5xx`, `no reply` | the server, or the way to it | §6; nothing on the board |
| `no range stopped` | only in the *time* sentence: the link moved under 1.8 kB a second | §6 |

The numbers, for a release of 1.59 MB, which is 25 ranges: 53 requests may make
no headway, at most 195 can make it, and the last of the one kind ends the fetch
before the last of the other, so **247 requests at the very most** where it was
53 — ten minutes at the 2.4 s a request those boards took. The quarter of an
hour is looked at between two requests, so a fetch ends one request after it at
the latest. **The observer's slots are down for all of it** (above), which is the
price of a fetch that crawls: up to a quarter of an hour without them, where a
fetch that works is a minute.

### Switching to it, and the ten minutes that decide

Since the release of task p1.15-60 a judged image can be switched to, and the
firmware that comes up then has to **prove itself** before it is kept. A
firmware that boots is not yet a firmware that works: what an exit node is for
is reaching meshmaster.dk and the mesh, and an image that cannot do either would
leave a board nobody can ever tell to update again. So it runs on trial.

```
> update apply
apply     switching; the board restarts now
[12:06:02] I update: switching: 0.7.2+4a4e791 to 0.8.0+1a2b3c4, 1446640 bytes, in app1
... the board restarts, and the new firmware comes up ...
[12:06:31] I update: proving: on trial for 10 min; a reset ends it and the bootloader undoes it
> status
firmware  meshmaster-agent 0.8.0+1a2b3c4 on MeshCore companion-v1.19.0 (a2921870) - on trial
> update
trial     on trial, 9 min 2 s left: mesh yes, link and clock yes, heartbeat not yet
          0.8.0+1a2b3c4, switched to from 0.7.2+4a4e791 at 2026-11-20T12:06:02Z; the bootloader undoes it if this boot does not end
[12:06:48] I update: committing: mesh, the link and the clock, and a heartbeat answered 17 s into the trial
> update
last      committed: 0.8.0+1a2b3c4, from 0.7.2+4a4e791, switched at 2026-11-20T12:06:02Z
```

- **The three conditions**, all of them in that one boot: the mesh started, the
  WiFi joined **and** the clock was set off the network, and a heartbeat was
  answered `2xx`. Then, and at no moment before, the image is marked valid.
  `update` shows each of them and the minutes left while the trial runs, and
  `status` says *on trial* in its first line.
- **Ten minutes, and then the old firmware is back.** Nobody has to be there.
  Ten minutes without all three and the image marks itself invalid and the board
  restarts into the old one. A crash, the watchdog or a power cut during the
  trial has the same end, and nothing in the application does it: the bootloader
  undoes an image that is still pending at a reset. **On a board whose
  bootloader came from other firmware** that may not happen — the journal's
  `proving` line then says *this bootloader leaves it new, not pending* — and
  the firmware sets the boot choice back itself instead, on the same three
  conditions and the same ten minutes.
- **What to do with a board that went back.** Nothing, at the window: the old
  firmware is running and the exit node is itself again. `update` says what was
  missing — `rolled back: no link…`, `rolled back: no server…`, or
  *restarted during the trial* with the reset's own reason — and `reboots`
  says when.
  Fix what the sentence names (the access point, the token, the server) and
  `update fetch` and `update apply` again. The image that failed stays in the
  other slot and is **not** switched to again by itself.
- **`update apply` is refused, and nothing is switched**, when the other slot
  holds nothing judged, when the bytes in it no longer hash to what the record
  says (read back from the slot before anything is written), when an update is
  already in hand, or when this board has no second slot.
- **And `update fetch` is refused while an update is in hand**, in a sentence:
  the slot a fetch writes is the one holding the image the board would go back
  to, so nothing writes over it until `update` says *committed* or
  *rolled back*.
- **Nothing starts an update but a person** — `update apply` here, or, from the
  next release, one press on meshmaster.dk. A release existing starts nothing.
- **A flash over USB is still the last word, for a firmware the board has never
  run.** A board that has taken an update runs from the second slot, and the web
  flasher writes the plain `.bin` to the first one whatever the board boots from.
  So at its next boot the board finds a firmware there it has never run, switches
  to it once and puts *it* on trial. An image it already tried and rolled back is
  not taken again — and neither is the release it was switched *from*, which is
  what the next section is about.
- **A trial that nothing could send back says `stuck`, not `rolled back`.** The
  framework can refuse to mark a failed image invalid; the board then restarts,
  because a restart is what undoes an image that is still on trial, and the boot
  after it says what is running. Only if that boot comes up in the failed image
  *again* and the boot choice cannot be set back either is there nothing to be
  done, and `update` then says `stuck` with the version that is running. Nothing
  is called rolled back before the board is back.
- **On the OLED** nothing new appears: the panel shows the clock, the link and
  the open job as it always did, and the version it shows is simply the version
  that is running. The trial is on the console and in the log.

### Going back a release

Since the release of task p1.16-64 there is `update back`.

**Flashing the release before over USB does not bring it back** on a board that
has been updated from the server. After an update from A to B the board runs B
from the second slot and the first slot still holds A; the paragraph above
switches at boot only to a firmware the board has **never run**, and it has run
A — A is the version it was switched from. The bytes in the slot are the same
whether somebody flashed A a minute ago or it has lain there since the update,
so the firmware cannot tell the two apart and does not guess. The flasher
succeeds, and the board comes up on B.

What it does instead is **say so at the boot**, once, and wait to be asked:

```
[12:31:04] W update: the first slot holds 0.7.2+4a4e791, which this board has run, so it is not switched to: `update back` goes back to it
> update
other     holds nothing this firmware will boot
back      app0 holds 0.7.2+4a4e791
          `update back` switches to it and restarts; it then has ten minutes to prove itself
> update back
back      switching; the board restarts now
[12:31:40] I update: switching: back to 0.7.2+4a4e791, which lies in app0
... the board restarts, and 0.7.2 comes up on trial ...
[12:32:08] I update: proving: on trial for 10 min; a reset ends it and the bootloader undoes it
```

- **It is on trial like any other**, with the same three conditions and the same
  ten minutes, so a release that cannot reach the mesh, the WiFi or the server
  from this board is not what you are left with: a trial it fails ends in the
  image the command was typed in.
- **The `back` line of `update` is not the `other` line.** `other` is what a
  *fetch* judged, read from a record; `back` is what is **in** the slot, read out
  of the slot itself. A board that has taken an update has nothing judged at all
  and still has a firmware in the other slot.
- **It is refused in a sentence, and nothing at all is switched**, when an update
  meshmaster.dk asked for is in hand, when a fetch is running, when a firmware is
  on trial or an update has not been restarted into yet, when this board has one
  application slot, when the other slot holds nothing this firmware would boot,
  when it holds an image with no descriptor, and when it holds another product or
  another board's firmware.
- **An image with no descriptor is never switched to**, by this command or at the
  boot. Every release older than the second slot has none, so the only way back
  to one of those is the merged image over USB — and that erases the key, the
  token and the WiFi. The boot says which it is rather than passing it over in
  silence:

```
[12:31:04] W update: the first slot holds an image with no descriptor, so it is not switched to: a release older than the second slot carries none, and only a merged image over USB reaches one
```

- **The line at the boot is printed once a boot**, and nothing switches by itself
  that did not before: the one switch a boot makes is still the one above.

### Started from meshmaster.dk instead

Since the release of task p1.15-61 everything above can be done by one press on
the exit node's Firmware tab, and the board does the steps by itself. It is the
same machine: the same table, the same fetch, the same switch, the same ten
minutes.

- **The press reaches the board in the reply to its next heartbeat**, which is
  thirty seconds to two minutes away. There is no job for it — a job belongs to a
  repeater — and nothing is pushed to the board: it asks, as it always does.
- **The board adds the slot itself.** A board that still says `one` does not need
  `update slot` typed: the first ask writes the sector and restarts, and the ask
  goes on after that restart without being asked again. A power cut in that one
  moment leaves a board that needs a merged image over USB, and it is the only
  moment that can.
- **No job is claimed while it runs**, and a job that was already running is
  finished and its result posted first. The adverts the radio heard still go to
  the server throughout.
- **One result, at the end**, posted until the server takes it — a restart in the
  middle does not lose it. `update` on the console prints the same thing: the ask,
  its step, and how it ended.
- **An ask is taken once.** The same press again while it runs changes nothing;
  the same press after it ended has the same result posted once more, and nothing
  is done twice.
- **Nothing starts an update but a person.** A release existing starts nothing.

```
> update
...
asked     update 17 in hand at `fetching`: release 9, 0.8.0+1a2b3c4, 1446640 bytes
          no job is claimed until it has ended; 0.7.2+4a4e791 is what was running
```

### ⚠ Waiting for a board on the bench

These cannot be checked without hardware, and they come **before any owner is
told the firmware can be updated**. On a **V3** and on a **V4**, each
provisioned and running the release before this one, then upgraded with this
release's plain `.bin`:

- [ ] **⚠ The board starts, and the boot reaches its `stack` line.** The boot
      passes `clock:` and prints
      `stack: loop task: 16384 bytes, the least ever free N`. This is the one
      0.7.3 failed — it restarted for ever instead — so it comes before
      everything else and before anybody else is told of the release. If the
      board restarts for ever instead: **0.7.2's plain `.bin`** brings it back,
      and what it printed is what to report.
- [ ] **⚠ The least ever free, twice.** `status` after ten minutes online, and
      again after an `update fetch`: both numbers into
      `tasks/phase-1.17/FOLLOWUPS.md`. They are the only measurement of what
      the loop task really uses, and nothing in a session can make them.
- [ ] **⚠ The word is `one`, and the identity is the same.** `update` says
      `one`; `status` shows the same 64 hex characters it showed before the
      upgrade.
- [ ] **⚠ The slot is added and survives the reboot.** `update slot` says
      *added* with `app1`'s offset, then `reboot`; after it, `update` says
      `two` and prints both slots.
- [ ] **⚠ Nothing else moved.** After that reboot: `status` shows the same 64
      characters, the WiFi comes up by itself, and the exit node's page on
      meshmaster.dk shows a heartbeat **with the token it already had** — no
      re-provisioning, no new token.
- [ ] **⚠ A merged flash is `two` at once.** A board flashed with this
      release's merged image through `esptool` says `two` on its first
      `update`, with no `update slot`.
- [ ] **⚠ `update slot` on a `two` board writes nothing.** Typed a second
      time, it says the slot is already there and names its offset.
- [ ] **⚠ The image says what it is, and the keys are there.** `update`'s
      first two lines: `image  exit-node heltec_v3, band 868, version X.Y.Z+<sha7>`
      — the board's own name, and the version `status` prints — and
      `keys  1 release key trusted: 73efdd383a957596`. Neither *carries no
      descriptor this firmware can read* nor *no release key in this build*
      may appear on a released image: the first would mean the build did not
      place the 96 bytes, the second that it trusts nobody and would take no
      update at all.

**With a release of this firmware imported on meshmaster.dk and served to this
board**, on a V3 and on a V4 that both say `two`:

- [ ] **⚠ `update fetch <id>` ends *fetched*.** The ending line names the
      release's version, its byte count and the first sixteen characters of its
      hash, and the steps above it show the manifest, the signature, *checks 1,
      2 and 3 passed*, the ranges and *checks 4 and 5 passed*. Note **how long
      it took** and what the last call left of the heap — the ending line
      carries both figures, and they are the ones no session can measure.
- [ ] **⚠ `update` shows it in the other slot.** The `other` line names the
      same version, byte count and hash the ending did.
- [ ] **⚠ Nothing else changed while it ran.** `status` and `server` show
      the heartbeat still going out on its interval during the fetch, `mesh`
      shows adverts still being heard, and the console answered throughout.
- [ ] **⚠ After `reboot` the old firmware runs and `update` still shows the
      fetched one.** `status` shows the version it showed before the fetch, and
      the `other` line is unchanged — nothing was switched.
- [ ] **⚠ A release of the other board is refused with a number.** Fetch
      the V4's release on the V3: the ending is `check` 3, naming the board.
- [ ] **⚠ A release id that is not there is refused.** `update fetch 99999`
      ends `fetch` with *there is no such resource*, and `update`'s `other` line
      then says *holds nothing this firmware will boot* — a fetch clears the
      record before it asks for anything, because the slot is about to be
      written over.
- [ ] **⚠ A board that says `one` refuses before it asks.** On a board that
      has not had `update slot`, `update fetch 12` ends `slot` at once and the
      exit node's page shows no download against it.

**With a second release to update *to*** — imported on meshmaster.dk and
served to the board — on a **V3** and on a **V4** that both say `two`, with
release A
running and release B fetched:

- [ ] **⚠ `update apply` commits B inside two minutes.** After `update fetch`
      and `update apply` the board restarts, `status`'s first line says
      *on trial* and names B, and `update` shows the three conditions going
      `yes` one after another; inside two minutes `update` says
      `last      committed` with B and with A as the version it came from. The
      identity is **the same 64 characters** as before, and the exit node's page
      on meshmaster.dk shows B.
- [ ] **⚠ With no WiFi, ten minutes later the old one is back.** From B,
      fetch a third release, switch the access point **off**, then
      `update apply`. Ten minutes after the new image boots the board restarts
      by itself and B is running again. Switch the WiFi back on: `update` says
      `rolled back: no link...` and names the release it tried.
- [ ] **⚠ The power pulled one minute in is the same ending.** The same
      again, and the power pulled about a minute after the new image starts. At
      power-up **the old image runs** — the bootloader did it, not the
      application — and `update` says `rolled back` with *restarted during the
      trial* and the reset's reason.
- [ ] **⚠ A flash over USB still wins.** With the board running from the
      second slot (that is, after a committed update), flash the plain `.bin` of
      any release through the web flasher. After the flash the board restarts
      once more by itself and **that release runs**; `update` then shows it as
      the version it was switched to, from the one that was running.
- [ ] **⚠ Flashing the release it came *from* changes nothing, and the boot
      says so.** With B committed from A, flash **A**'s plain `.bin` through the
      web flasher. The flasher succeeds and the board still comes up on **B**;
      the log of that boot carries one line naming A and `update back`, and
      `update`'s `back` line names A too. This is the thing that was silent
      before task p1.16-64.
- [ ] **⚠ `update back` commits A inside two minutes.** From B, `update back`:
      the board restarts, `status` says *on trial* and names A, and inside two
      minutes `update` says `last      committed` with A, from B. The identity
      is the same 64 characters, and the exit node's page shows A.
- [ ] **⚠ And a `update back` whose trial fails ends where it was typed.** From
      A, with the access point switched **off**, `update back`: the board
      switches to B, B's ten minutes go by without the WiFi, and the board comes
      back on **A** — the image the command was typed in. Switch the WiFi back
      on: `update` says `rolled back: no link...` and names B.
- [ ] **⚠ `update back` is refused on a board that has never updated.** On a
      board that says `two` with nothing fetched, `update back` says the other
      slot holds nothing this firmware would boot, and nothing is switched.

**With meshmaster.dk's pile 4.42 deployed**, release A on a board that has
**never had a second slot** and release B released or canary for it, on a **V3**
and on a **V4**:

- [ ] **⚠ *Update to B* commits, from a board that says `one`.** Press *Update*
      on the exit node's Firmware tab: within two minutes the page says
      *handed over*; the board restarts **twice** (once for the slot, once into
      B); the page ends *updated to B* with a journal of `check`, `adding-slot`,
      `fetching`, `switching`, `proving` and the commit. `update` at the console
      says `asked     update <id> ended committed` and `two`, and `status` shows
      the same 64 hex characters it showed before.
- [ ] **⚠ The same press again refuses.** The page says *the version is the one
      it runs* — the refusal `current` — and nothing is fetched: the download
      count against the release does not move.
- [ ] **⚠ A job queued for a repeater of that exit node while the update runs is
      carried after it, and not lost.** Queue a `status` for one of its repeaters
      from the moment the page says *handed over*; it is claimed and run once the
      update has ended, and its result is on the job's page.
- [ ] **⚠ A job that was already running is finished first.** Start a
      `config.read` (eleven minutes at two transactions a minute), press
      *Update* while it runs: the job finishes and its result is posted, and only
      then does the board begin the update's steps.
- [ ] **⚠ The result survives a restart.** With the WiFi off, let an update be
      refused (`update fetch` cannot reach the server), then `reboot`, then put
      the WiFi back: within one heartbeat the page shows the result.
- [ ] **⚠ A board on an `other` table is refused and nothing is written.** On a
      board whose `update` says `other`, the press ends *refused* with `table`
      and the console's `update` shows the same table it showed before.


## 10. Changing a setting without a cable

Until the release of task p1.25-78 every setting of a board on a mast was
typed on its serial console, and a board on a mast meant somebody with a
cable. Now the exit node's **Settings** tab on meshmaster.dk shows what the
board itself reports and takes a change to it
([D-56](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md)),
and the console still works and still has the last word.

**What an owner can do from that page**, with no cable and nobody at the
window:

- **See every key the board reports** — 31 of them on this firmware — with
  what each one runs on now, its bounds and the board's own one-line help as
  the field's hint. The page is made from the board's report and from nothing
  else, so a key this firmware added is on it the day the board runs it.
- **Change any of them**: the radio's five, `agc.reset.interval`, the two
  `log` keys, `display.timeout`, the two `flood` keys, `lat` and `lon`, and
  every `mqtt` and `mqttN` key — the two broker slots and their topics
  included.
- **Give a broker password a new value**, which is *write-only*: the page says
  *set* or *not set* and never shows one, no route reads one back, and the
  audit says *a new value* or *cleared* and never the value.
- **Empty a field to unset a key**, which puts it back on its fallback. For a
  password an empty field means *leave it alone*, and a *Clear* box is the only
  way to unset one.
- **Ask for several keys at once**, which is one ask: the three radio keys
  changed together are in force together, or none of them is.

**What it cannot do, now or with a way back:**

- **WiFi, the server's address and the token.** `wifi.ssid`, `wifi.pass`,
  `meshmaster.url` and `meshmaster.token` are this console's for ever: a
  mistake in one of them takes the board off the air, and the only way back
  would be the cable this page is meant to save. The board does not report
  them, so there is no field for them, and an ask that named one is refused by
  name.
- **Read a secret.** No password of this board can be read from anywhere -
  there or here.
- **Reach the board.** Every change waits for the board's **next heartbeat**,
  which is thirty seconds to two minutes away, and an hour of silence from the
  board ends the ask by itself. A board that has not checked in for a day has
  the ask ended *ran out* - whoever saved the form a day ago is told so rather
  than left waiting.
- **Change anything because something happened.** A person makes every ask:
  no schedule, no rule, no tick.
- **Be set by anybody.** The exit node's own owner or an admin, in a full
  session, and nobody else - the same circle that may retire the exit node.

**What a change looks like from the board's side.** The owner presses *Apply*;
the board hears the ask in the reply to its next heartbeat, applies it at the
next pass of its loop — **never in the middle of a job**, and a job that was
already running is finished first — and posts one result. Then the page says
*applied* and shows the keys as they are now. A refusal is quoted at the key it
names, in the board's own words: `radio.sf: out of range, 5..12` on the page is
the same sentence the console prints. On the board, `status` says when settings
were last set from the page and which keys — a password by its name alone — and
`dump` has the same lines
([`console.md`](console.md#what-meshmasterdk-may-set)).

**Whichever came last is what the board runs.** A `set` typed at the window
and a change from the page are the same store, the same check and the same
taking effect at once; neither undoes the other afterwards, and `get <key>` at
the console is always the truth.

### ⚠ Waiting for a board on the bench

Nothing of this reaches a radio or a server in a session, so all of it is
Thomas's with a board. It needs a release of this firmware flashed and
meshmaster.dk's pile 4.52 deployed:

- [ ] **⚠ The board reports its table, once.** Within two minutes of the first
      heartbeat the *Settings* tab of the exit node's page shows **31 keys**, in
      the order [`console.md`](console.md#keys) lists them, grouped by the first
      word of each name, each with its help line as the hint and its bounds as
      the field's own. `status` on the console shows the same `revision` the page
      was built from.
- [ ] **⚠ The four are not there.** No field for `wifi.ssid`, `wifi.pass`,
      `meshmaster.url` or `meshmaster.token` anywhere on that page.
- [ ] **⚠ `display.timeout` changed from the page is in force on the board.**
      Set it to `300` there; within two minutes `get display.timeout` says `300`
      and the OLED's timer is the new one. The page says *applied*.
- [ ] **⚠ A password set from the page is stored and never read back.** Set
      `mqtt1.password` there; the page then says *set* and shows nothing of it,
      `get mqtt1.password` says `set`, `dump` has no line with the value in it,
      and the slot signs in with the new one.
- [ ] **⚠ The three radio keys are in force together.** Change `radio.freq`,
      `radio.bw` and `radio.sf` in one *Apply*: `status`'s `radio` line shows
      all three new, and the mesh is on the new channel.
- [ ] **⚠ One bad value refuses the whole ask.** Change `log.level` and
      `radio.sf` together with `radio.sf` out of its range: the page quotes
      `radio.sf: out of range, 5..12` at that field, `get log.level` is
      unchanged, and `status`'s `the last refusal:` line says the same sentence.
- [ ] **⚠ The revision moves on a `set` at the console, and the page asks for a
      new report.** Type `set display.timeout 0`; `status`'s `revision` changes,
      and within two minutes the page shows `0`.
- [ ] **⚠ It does not move across a restart.** `reboot`; `status` shows the
      same `revision` it showed before, and the page does not ask for a report
      it already has.
- [ ] **⚠ `erase confirm` moves it too**, and the page then shows every key
      unset with its fallback.
- [ ] **⚠ A change asked for while a job runs waits for the job.** Start a
      `config.read` (eleven minutes) and press *Apply* on `display.timeout`: the
      job finishes and its result is posted, and only then does `get
      display.timeout` show the new value.
- [ ] **⚠ A board that is away has its ask given up.** Press *Apply*, then pull
      the board's power for over an hour: the page says the ask was given up,
      and the board on its return reports a revision the server then asks for.
- [ ] **⚠ The heartbeat still fits.** With every `mqtt` key set to its longest
      value, `server` shows heartbeats still going out and no
      `the heartbeat body did not fit` line in `dump`.

## 11. A ThinkNode M7, from the box

**For the person who has the board.** An Elecrow ThinkNode M7 is an ESP32-S3 with
an LR1110 radio, 8 MB of flash, octal PSRAM, an **Ethernet port with PoE**, two
LEDs, a button and **no display**. The firmware builds for it, every test it has
passes, and **nobody who wrote or released it has one in their hand**: not one
line of an M7's own console has been read. So this section is not a
troubleshooting page, it is a **sheet** — a walk in the order you will meet it,
with what to look for at each step and the lines to copy back. Everything above
in this page is about a Heltec unless it says otherwise; sections
[§3](#3-the-window) (the window), [§6's *A board on a cable*](#a-board-on-a-cable)
and [§9](#9-updating-a-board-that-is-already-in-the-field) (updating) apply as
written.

**What you need:** the board with its antenna screwed on (*never power a LoRa
board without an antenna*), a USB-C cable that carries **data**, an Ethernet
patch cable into a router or switch that hands out addresses by DHCP, a laptop
with a terminal at 115 200 baud, and a login on meshmaster.dk that may register
an exit node. A PoE injector or switch only for step 10.

**Nothing here asks for a secret.** The token is typed at the board and copied
back **nowhere** — not into a report, not into an issue, not into a chat. Where a
step says *copy the line back*, it means the console line, which never contains
the token, the WiFi passphrase or a repeater's password.

### Step 1 — Flash it

The release's file for this board is `meshmaster-agent-thinknode_m7-vX.Y.Z-merged.bin`
for a board out of the box, and the plain `…-vX.Y.Z.bin` only for a board that is
already running this firmware. [`README.md`](../README.md)'s *Flashing it* has
the web-flasher and the `esptool` line; an M7 out of the box is the **merged**
file.

- [ ] **⚠ Which socket, and which device.** The board has one USB-C socket and
      its USB identity is the ESP32-S3's own (`0x303A:0x1001`). Say **what the
      laptop called the port** — `COM7`, `/dev/ttyACM0`, something else — and
      whether the flasher found the chip without holding any button. If a button
      had to be held, say which and for how long.
- [ ] **⚠ The flash finished.** The flasher's own last line, copied back. 8 MB of
      flash with the V3's partition table is what the image expects; a refusal
      naming a size or an offset is the thing to report.

### Step 2 — Open the console

Open the port at **115 200 baud**. Expect the banner, then a `>` prompt.

- [ ] **⚠ Does the prompt appear at all, and on which port?** *This is the first
      unread thing about this board and everything below depends on it.* The
      firmware writes to `Serial`, which this image builds as **UART0** and not
      as the USB CDC port, and nobody has read an M7 to know where UART0 comes
      out. Three endings, and which one it is is the answer:
      **(a)** the banner and the `>` prompt on the USB-C port — the good one,
      carry on; **(b)** a boot log that stops before any banner, with no prompt
      and no answer to `status` — then UART0 is on the board's pins and not on
      the socket, and the console is unreachable over USB. Copy back **whatever
      the port did print**, byte for byte. That ending is a two-line change to
      `platformio.ini` (the USB CDC console) and not a fault of the board, and it
      is a task somebody has to do before the rest of this sheet can be walked;
      **(c)** nothing at all — try another cable first, then say so.
- [ ] **⚠ The boot's last line.** The last line `setup()` prints is
      `stack: loop task: 16384 bytes, the least ever free N`. Seeing it means
      the whole of `setup()` ran: no panel, the radio up, the identity made, the
      watchdog armed, the updater's record read, the core's network layer and
      then the cable's driver started.
      Copy the **whole boot log** back once — it is a few dozen lines and it is
      the single most useful thing from this board.

### Step 3 — `status`, before anything is typed

- [ ] **⚠ `oled none`, and no `display.timeout`.** The `log` line's last word is
      `oled none`, `get display.timeout` is refused as an unknown key, and
      `help` does not list it. This board has no panel and nothing of one is in
      its image.
- [ ] **⚠ The identity.** 64 hex characters on the `identity` line. Write them
      down: that is the board's **companion public key**, what the exit node is
      known by, and it survives a reflash and an `erase confirm`.
- [ ] **⚠ PSRAM was found.** The `heap` line ends with
      `; psram free …, largest block …`. **If those two figures are missing, the
      octal PSRAM configuration did not take** and this board is running with
      its TLS buffers in the internal heap — copy the `heap` line back either
      way.
- [ ] **⚠ The radio, and the noise floor.** The `radio` line should read
      `869.618 MHz, bw 62.5 kHz, sf 8, cr 8, tx 22 dBm` with `companion role, no
      repeat`. The `frames` line's noise floor sitting at or near **−110 dBm** is
      the LR1110 wrapper's *failed read* value and not a quiet band: read it
      **twice, minutes apart**, and copy both.
- [ ] **⚠ The clock starts at the epoch.** The `time` line says `no time`.
      Upstream's M7 target does not start a fallback clock from backup memory, so
      this board has no time at all until the network gives it one — unlike a
      Heltec, which can come back from a reboot with an approximate one.
- [ ] **⚠ The cable line exists, and says `no cable`.** With nothing plugged in:
      `cable     no cable (0 connects, 0 drops), mac …, name meshmaster-xxxx`.
      **A `cable` line reading `not found (the CH390 did not start)` is the
      chip, its five SPI pins or the SPI host** — that is the end of the cable
      half of this sheet and the line to report. The `link` line then says
      `nothing carries (0 connects, 0 drops); no cable, and wifi.ssid is unset`.
- [ ] **⚠ The two LEDs at rest.** Green is the status LED and **this firmware
      never drives it**; blue is the LoRa transmit LED and MeshCore blinks it on
      every transmission. Both are on when the pin is **low**, and the core
      writes the blue one low in its own `begin()` — so **if the blue LED is lit
      from boot and stays lit, say so**; it should be dark at rest.
- [ ] **⚠ Is the board warm?** Upstream runs this board at **240 MHz** where a
      Heltec runs at 80. Put a finger on it after ten minutes and say.

### Step 4 — Type the token, and nothing else

The token comes from meshmaster.dk: *Exit nodes → New* (`/exit-nodes/new`) —
owner, label, location, hardware, transport **onboard**. It is shown once.

```console
> set meshmaster.token mma_…
```

**That is the whole of provisioning a board on a cable.** No `set wifi.ssid`, no
`set wifi.pass`, and **there is no key for the cable at all**: no address, no
name server, no preference. The address comes by DHCP.

- [ ] **⚠ `set meshmaster.token` is accepted and prints nothing of the token.**
      `ok meshmaster.token`, and `get meshmaster.token` says `set` and never the
      value. `dump` must have no line with the token in it.
- [ ] **⚠ If it is refused** — `error: meshmaster.token could not be stored in
      NVS` — **this board cannot store, and `status` now says which half.** Its
      first line, above `firmware`, is `!!        cannot store: …`, and it names
      one or more of three things: `NVS could not be opened`, `the identity could
      not be saved`, or `the flash driver and the memory map disagree at byte
      0x0NN of the table's sector`. The third is the fault and the other two are
      its symptoms: the flash driver is reading bytes that are not on the flash,
      which is what 0.7.11's image for this board did and did not say
      ([`console.md`](console.md), *the `!!` lines*). **Send `status`, `dump` and
      `update`** — all three, in that order — and stop the sheet here: nothing
      below it will hold on a board that forgets. `dump` has the error lines in
      the order the boot found them.

### Step 5 — Plug the cable in

Plug the patch cable into the RJ45 socket with the board already running, and
watch the socket's own link and activity LEDs.

- [ ] **⚠ The log, within about two seconds.** `cable: link up, 100 Mbit/s full
      duplex`, then one line `cable: 192.168.x.y`. Copy both.
- [ ] **⚠ What the speed really is.** The library answers *100* and *full* when
      its own read of the chip fails, so `100 Mbit/s full duplex` **on a 10 Mbit
      hub** would be the library and not the board. If you have a managed switch,
      say what the switch thinks the port negotiated.
- [ ] **⚠ An address, or not.** If the `cable` line stays
      `waiting for an address`, the DHCP server did not answer. With `wifi.ssid`
      unset the board waits there for ever and says so; the `link` line is the
      count-down when WiFi *is* set (step 9).
- [ ] **⚠ The clock and the server follow by themselves.**
      `clock: … from sntp`, then `server: GET …/agent/v1/config` and
      `server: config ok: agent <id> "<label>" …`.

### Step 6 — `status`, with the cable carrying

This is the deliverable of the whole cable: **one thing typed, and the board is
an exit node.**

- [ ] **⚠ The three lines, copied back as they are.**
      `cable     connected, 100 Mbit/s full duplex, 192.168.x.y (1 connects, 0 drops), mac …, name meshmaster-xxxx`;
      `wifi      off, wifi.ssid is unset and the driver is stopped, mac …, name meshmaster-xxxx`;
      `link      the cable carries (1 connects, 0 drops); the cable carries; wifi.ssid is unset, so there is no fallback`.
- [ ] **⚠ `time` says `from sntp`, and `server` says it was answered.**
- [ ] **⚠ The cable's MAC is not the station's.** The `cable` line's MAC should be
      the station's with its **last byte plus one and the locally-administered
      bit set** (`34:85:18:1a:2b:3c` → `36:85:18:1a:2b:3d`), and the **name is
      the same on both lines**. Copy both lines and both MACs.
- [ ] **⚠ One board, one name, in the router's lease list.** The M7 should appear
      **once by name** — `meshmaster-xxxx` — with the cable's address against it.
      **If the router shows the board under the framework's own name instead**
      (`espressif`, `esp32-…`), the hostname did not reach the DHCP request: say
      what the router shows.
- [ ] **⚠ The heap, with the cable up and no brokers yet.** `status`' `heap`
      line as it stands here, and `get mqtt.status`' `tls` line, which should say
      `… in psram: N allocation(s) routed there, M fell back`. The driver's
      receive task and its DMA buffer come out of the same internal heap the
      broker slots are gated on, so this reading is the one to take **before**
      step 8 opens them.

### Step 7 — The exit node's page on meshmaster.dk

- [ ] **⚠ The row goes online within one poll interval,** and the transport
      column says **`onboard · ThinkNode M7`**.
- [ ] **⚠ The page's three fields.** **Board** `thinknode_m7`, **Firmware** the
      MeshCore release this image is built from, **Agent version** the firmware's
      own. **Companion key** the same 64 characters `status` showed.
- [ ] **⚠ `errors` and `server` at the console** agree with the page: the
      heartbeat going out on its interval, and the counters at zero.

### Step 8 — The air: a packet heard, and a packet sent

Put the board at a window ([§3](#3-the-window)) and leave it ten minutes.

- [ ] **⚠ A packet heard.** `mesh` lists the adverts heard with their names,
      roles, hops and SNR; `status`' `frames` line counts them by type. **If the
      repeater you care about is not in that list at zero hops, move the board**
      before anything else.
- [ ] **⚠ A packet sent, and the blue LED.** `discover.scopes` starts a sweep:
      `status`' `frames` line's `tx` counter moves, `jobs` shows the
      transactions, and **the blue LED should blink** while something is on the
      air. This is where a wrong RF-switch table or a wrong transmit power would
      show up as *nothing answers* from repeaters that hear a Heltec in the same
      place — so if a Heltec at that window reaches a repeater and the M7 does
      not, say so with both `mesh` listings.
- [ ] **⚠ The I²C bus, if the boot ever stalls.** The clock helper probes I²C
      while the radio comes up. A boot that stops there, or a radio that fails to
      initialise, is the first place to look; copy the boot log.
- [ ] **⚠ The brokers, over the cable.** `set mqtt.iata <your region>`, then
      `set mqtt1.preset meshview` and `set mqtt2.preset meshmapper`:
      `get mqtt.status` should show **both slots `connected`** with their
      `connects` counters moving. The TLS handshakes go over the cable with no
      code of ours knowing it — a slot that cannot connect over the cable but
      **can** over WiFi is the netif's name servers or its MTU, and the slot's
      `last error` is the line to copy.
- [ ] **⚠ And then an hour with both slots up.** `status`' `heap` line and
      `get mqtt.status`' `memory` and `tls` lines, **an hour after both slots are
      connected**. `M fell back` should be **0**. **These are the most valuable
      figures on this sheet**: every number in this board's profile inside the
      firmware is today the V3's measured figure used as a guess, and these are
      what replace them.

### Step 9 — Pull the cable, with WiFi set as the fallback

Now set the fallback, so the board has somewhere to go:
`set wifi.ssid …` and `set wifi.pass …` (the passphrase echoes as asterisks and
is printed by nothing afterwards). Nothing joins: the log says
`wifi: not started, the cable carries` and the `wifi` line reads
`off, the cable carries; <ssid> is the fallback and the driver is stopped (0
connects, 0 drops)` **at once**, because **only ever one interface is up** and
while the cable carries the station is not merely down — its driver is not
running at all (task p1.31-91). What *is* running, driver or no driver, is the
network layer the names are resolved through: it is started at every boot on
every board (task p1.35-100), so a board on a cable reaches the server without
the WiFi driver ever having been up.

Then **pull the cable**.

- [ ] **⚠ The log, in this order.** `cable: link dropped`,
      `link: nothing carries …`, `wifi: connecting to <ssid> (attempt 1)`,
      `wifi: connected, …`, `link: wifi carries (2 connects, 1 drops); no cable,
      so wifi carries`, `clock: sntp started …`, and at the next server call
      `uplink: the link was remade; …`. Copy the lot.
- [ ] **⚠ How long it took.** It should take about as long as **joining that
      WiFi** takes and no longer. Say how many seconds.
- [ ] **⚠ `status` afterwards.** `link` reads `wifi carries (2 connects, 1 drops)`
      and `errors` shows `wifiReconnects 1` — the heartbeat's own name for *a
      connection of any kind*.
- [ ] **⚠ And the server never noticed.** The exit node's page stays online
      across the change; at most one heartbeat is late.
- [ ] **⚠ `wifi` still scans.** `wifi` at the console lists the networks this
      board can see, with their signal — both while WiFi carries and while the
      cable carries and the driver is off. In the second case the command
      **borrows** the driver and says so in one line,
      `the driver was off, so it was started for this scan and stopped again`,
      and the state line under it should read `off, the cable carries; …` again.
      Copy both lines. This board's WiFi is the ESP32-S3's own, as on both
      Heltecs, and nothing of the cable touched it.
- [ ] **⚠ And the scan cost the cable nothing.** Right after the `wifi` above:
      the `cable` and `link` lines of `status` should be what they were, with
      the same connect and drop counts, and the exit node's page should not have
      noticed. Borrowing the driver must not disturb the link that carries.

### Step 10 — Put the cable back, and the rest

- [ ] **⚠ The cable comes back and WiFi goes, ten seconds later and not sooner.**
      `cable: link up …`, `cable: <address>`, then — after ten seconds —
      `wifi: stopped`, `wifi: the driver was stopped` and `link: the cable
      carries (3 connects, 1 drops); the cable carries, wifi stopped`. The
      `wifi` line of `status` should read `off, the cable carries; <ssid> is the
      fallback and the driver is stopped (1 connects, 0 drops)`.
- [ ] **⚠ What the PoE port draws, before and after (task p1.31-91).** This is
      the figure nobody has, and it needs a meter — an inline USB/PoE power
      meter, or a managed switch that reports per-port draw. Take a reading with
      the firmware **before** this change (the WiFi driver ran from boot whether
      the cable carried or not) and one with it, both with the cable carrying
      and the board idle for a few minutes, and say what the two were. The
      board's temperature by hand at the same two moments is worth having too.
      The saving is the WiFi radio and its task; the expectation is tens of
      milliamps at 5 V, and **a reading either way is the answer** — nothing in
      the firmware can measure it.
- [ ] **⚠ Two quick pulls change nothing.** Pull the cable and put it straight
      back, twice in a row: **nothing should stop**, and the `link` line should
      stay `wifi carries` throughout. That ten-second hold is exactly what it is
      for.
- [ ] **⚠ An update over the cable.** With the cable carrying and `wifi.ssid`
      **unset**: `update fetch <id>`, then `update apply`. `update trial` should
      show its second condition met once the cable is up with the clock off the
      network, and the ending should be `committed`. **A `rolled back: no link…`
      with a working cable is a bug and the thing to report.** And once, the
      harder one: **pull the cable in the middle of a fetch** and see the fetch
      end and `update fetch` begin again, as a dropped WiFi does today
      ([§9](#9-updating-a-board-that-is-already-in-the-field)).
- [ ] **⚠ A board fed by PoE alone, for an hour.** No USB at all. The console is
      then unreachable, so what says it is up is the **exit node's page**:
      online, heartbeats arriving. The CH390, a radio at 240 MHz and the WiFi
      station's idle current together are a load nobody has measured on a PoE
      injector — say what injector or switch it was, and whether it held.
- [ ] **⚠ Anything the board did that is not in this sheet.** A restart nobody
      asked for (`reboots` says why), a line that looks wrong, a counter that
      climbs. `dump` pulls the log ring out ([§7](#7-pulling-the-log-ring)) and
      holds nothing a terminal has not already shown.
