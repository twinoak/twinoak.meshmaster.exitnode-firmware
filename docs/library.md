# agent-core — the library, for a firmware that is not this one

This is the page for a second firmware. You have an ESP32 (or something like
one), a mesh you can reach somehow, a way of making an HTTPS call, and you want
your unit to be a MeshMaster agent on meshmaster.dk: registered, heartbeating,
answering the jobs the server hands out. All of that is written, tested and
proven on the air in this repository, and since pile 1.5 the portable half of it
is a library you can take at a tag: [`lib/agent-core/`](../lib/agent-core/library.json).

You write three classes. The library is everything else.

Nothing here requires reading this repository's `src/`. Where a sentence below
would be easier to believe with the Heltec's own implementation open beside it,
the file is named — but it is named as an example, not as a thing to copy.

## 1. What it is, and what it is not

**It is the agent.** Fourteen job types and their rules; the login sequence and
its four classes; the ACL restore that ends an admin session, and the check that
tells whether the one line of it that cannot be asked twice ran (§3.7); the config read and
the config apply engines; the session cache; the airtime budget; the agent API's
envelopes and result shapes; the reply codec that reads what a stock MeshCore
repeater answers; the observation ring; the offline result buffer; the rate
limiter; the backoff and the policy that reads the server's status codes; the log's
formatting; and the loop that drives all of it — for ever (`loop()`) or one wake at
a time (`wake()`).

**It is not your hardware.** It has no uplink, no mesh, no storage, no clock, no
console and no main. It includes nothing of Arduino, the ESP-IDF, WiFi, NVS,
lwIP, FreeRTOS or MeshCore — `test/test_library` is that boundary, as an allow
list over every `#include` in the library — and its one dependency is
ArduinoJson 7.4.3.

Concretely, these are yours:

| Yours | Why it cannot be the library's |
|---|---|
| the mesh (`IMesh`) | in this repository it is MeshCore in the same process; on a repeater-v2 unit it is a RAK across a UART. Same calls, nothing else in common |
| the uplink (`IUplink`) | WiFi and `WiFiClientSecure` here, an LTE-M modem with its own TLS stack there |
| the platform (`IPlatform`, `IClock`) | `millis()`, a delay, random bits, the heap, the wall clock, and the one drastic thing a board can do to itself |
| where a log line goes | one function pointer, `mm::logSetSink` |
| storage | the library reads no setting and writes no file. Everything it needs comes in as a value: the token is your uplink's, the identity and the radio parameters are a `HeartbeatIdentity` you fill. The one thing it will *hand you* to store is the image a sleep keeps (`IRetained`, §5.1) — optional, and only a device that sleeps wants it |
| the console, the display, a watchdog, sleep | yours entirely. The library's console *reports* (`jobs`, `sessions`, `server`, `errors`) write to a `TextOut` you implement if you want them |
| the observer (`src/observer/`, pile 1.7) | the Heltec's and not the library's: the dialect of the community's MQTT observers, signed in with the node's own key, over the frames *this* radio hears. The Walter has no use for it — its radio is a RAK across a UART, and what it carries to meshmaster.dk goes through `IUplink`, not to a broker — so it is a module of this firmware beside the library, host-tested on its own (`test/test_observer`), and nothing of it is reached from `<agent/...>`. The **one** place the library meets it is the heartbeat: since `0.4.0` a consumer that has an observer hands the loop an `IHeartbeatObserver` and the loop writes what it says (§6.1). The library still does not know what an observer *is* |

## 2. Taking it

A tag `vX.Y.Z` of this repository is the pin; the version in
`lib/agent-core/library.json`, `lib/agent-core/idf_component.yml` and
`agent/Version.h` is the same number, and `test/test_library` fails if one of
them moves alone. [`docs/upstream.md`](upstream.md)'s *This repository is an
upstream too* is the page.

**This repository is private, so a dependency line cannot fetch it.** The short
form this page gave at `v0.2.0` was a `git:` source at a tag:

```yaml
# ESP-IDF: the component manager, in your idf_component.yml - and see below: as
# written this needs a credential the machine doing the build has to be given
dependencies:
  twinoak/agent-core:
    git: https://github.com/twinoak/twinoak.meshmaster.exitnode-firmware.git
    path: lib/agent-core
    version: v0.3.0
```

```ini
; PlatformIO, the same line and the same problem
lib_deps = https://github.com/twinoak/twinoak.meshmaster.exitnode-firmware.git#v0.3.0
```

Either of those is a `git clone` of a private repository at build time. On a
developer's machine it prompts for a credential; in CI it fails, because a
workflow's own `GITHUB_TOKEN` can read the repository it runs in and no other.
So a consumer has to choose between two arrangements, and the first consumer
chose the first.

### 2.1 A checked copy at a tag — what the Walter did

The library arrives in the consumer's own tree as a **copy at one commit**, never
edited there, with a manifest that says which commit and what every file's
SHA-256 is — the same arrangement a copied specification or a copied fixture
directory has here, and for the same reason. The Walter's
`tools/sync-agent-core.ps1` is the script, and it brings two trees across:

| In the consumer's tree | From here | Why that shape |
|---|---|---|
| `components/agent-core/` | `lib/agent-core/`, the prefix stripped | the ESP-IDF component as it stands, its own `CMakeLists.txt` and `idf_component.yml` included and unedited |
| `host_test/agent-core/` | `test/support/`, `test/test_runner/`, `test/test_loop/`, `tests/fixtures/contracts/`, `tests/fixtures/companion/`, `platformio.ini` — **at this repository's own paths** | so that every case of the library's own two suites runs there unmodified: `test_runner`'s `Citations` case reads `test/support/FakeMesh.h`, `platformio.ini`'s `[meshcore]` pin and `tests/fixtures/companion/` relative to a `PROJECT_DIR` it is handed, so tidying the layout would cost a case |

Each tree gets a `MANIFEST.txt` whose header is the tag and the commit it was
copied at, and whose body is a SHA-256 and a size per file. Two commands:

```powershell
.\tools\sync-agent-core.ps1 -Ref v0.3.0    # copy at that tag, write both manifests
.\tools\sync-agent-core.ps1 -Verify        # re-hash both trees against them
```

`-Verify` needs no network and no clone of this repository, which is the point:
it runs in CI before anything is built, so a copy somebody edited by hand is a
red build there rather than a surprise on a board. A bump is then a session on a
machine that *does* have the clone — two commands and a pull request — and the
tag and the commit are in the manifest for anybody reading the tree later.

**Write the commit down, not only the tag.** A tag is a pointer and a pointer
can be moved; `git rev-parse v0.3.0` is the commit. The manifest of your copy,
your lock file and the fixtures' own `MANIFEST.txt` should all agree with it —
one version in two places is how a pin drifts.

### 2.2 A read-only token — what fetching instead would take

To make the `git:` line above work, the machine doing the build needs a
**fine-grained personal access token with *Contents: read* on
`twinoak/twinoak.meshmaster.exitnode-firmware` and nothing else**, handed to git
for that one host (a `url.…insteadOf` with the token in the URL, or
`GIT_ASKPASS`). In GitHub Actions it is a repository secret:

```powershell
gh secret set AGENT_CORE_READ_TOKEN --repo <your org>/<your repository>
```

**Where that token lives: in the secret store and nowhere else.** Not in
`idf_component.yml`, not in `platformio.ini`, not in a lock file, not in a
checked-in `.netrc` or `.gitconfig`, and not in a log line — a clone URL with a
token in it is printed by every verbose git. It is an environment variable on a
developer's machine and an Actions secret in CI, and a build that does not have
it should say so and stop rather than half-work: the Walter's weekly watch of
this repository takes exactly this route, and without the secret its workflow
ends **green** at the first step with the explanation in the run summary,
because a watch that failed red every Monday would be noise and one that
pretended to have looked would be worse.

The third way out is not a consumer's to take: if this repository is ever made
public, the two dependency lines above work as written and §2.1 is a paragraph
of history. Nothing else about the library changes with it.

Under the ESP-IDF, `lib/agent-core/CMakeLists.txt` registers the library as a
component: one include directory (`include`), 23 sources, and an empty
`REQUIRES` — it needs no component of yours, which is what the three interfaces
are for. ArduinoJson is declared in `idf_component.yml` as a managed component
(`bblanchon/arduinojson: "==7.4.3"`) and the component manager adds it to this
component's requirements itself.

Every include is `<agent/X.h>`:

```cpp
#include <agent/AgentLoop.h>
#include <agent/JobRunner.h>
#include <agent/IMesh.h>
#include <agent/IUplink.h>
#include <agent/IPlatform.h>
```

**The ESP-IDF build of the component is unverified** at `v0.3.0` — the boards'
own ESP-IDF build (since pile 1.9) takes the library through PlatformIO's
dependency finder, not as a component. What has run is the CMake file parsed and
held against the sources on disk (`tools/check-idf-component.cmake`), and every
source compiled on a host with an IDF consumer's strictness,
`-Wall -Wextra -Werror -fno-exceptions -fno-rtti`, in the five configurations
below (`tools/check-library-host.py`). The first real IDF build is the first
consumer's, and the two things to expect there are in
[`docs/upstream.md`](upstream.md)'s last section.

The library is built with `-Wall -Wextra -Werror` wherever it is built: those
flags are in `library.json`'s `build.flags`, so a warning in it is your build's
error too. It is written to C++11 and is compiled here as `gnu++11` on the board
and `c++17` on the host; it carries no `-std=` of its own, so the standard is
yours to choose.

**Which dialects and levels are proven.** The whole library, source by source,
on CI's Linux runner — whose GCC is the version the job's log names, 13.3 today —
in five configurations, every one of them with
`-Wall -Wextra -Werror -fno-exceptions -fno-rtti` and nothing but
`lib/agent-core/include` and ArduinoJson on the include path:

| | `-O0` | `-O2` |
|---|---|---|
| `-std=c++17` | proven | proven |
| `-std=gnu++17` | proven | proven |
| `-std=c++17`, AddressSanitizer + UndefinedBehaviorSanitizer | — | proven |

and `gnu++11`, by the board build itself (that is the dialect the
Arduino-on-ESP32 framework compiles the whole image in). Both dialects are in
the list because a GNU one **predefines names a strict one does not** — `unix`
and `linux` on a Linux host — and an identifier of the library that collides
with one is not a warning but a file that stops being code; the first consumer
found a parameter named `unix` that way, and the check now holds every
identifier of the library against the compiler's own list of predefined macro
names. Both levels are in the list because about half of GCC's warnings are
raised by the middle end *after* inlining and are unreachable at `-O0`. The
sanitizer line is the configuration a consumer's host tests are built in, and it
is the only one of the five that raises ArduinoJson 7.4.3's own
`-Wmaybe-uninitialized`; `agent/Json.h` is where that one warning is turned off,
for the dependency's code and nothing else. Nothing in the library carries
`-Wno-error`: your build keeps every warning of ours.

## 3. `IMesh` — one repeater at a time

`agent/IMesh.h`. This is the public surface of this repository's `AgentMesh` and
nothing more: one peer at a time, one packet per send, one reply awaited. It is
the interface the repeater-v2 link protocol was designed against, so a link
client implements it request for request (§11 below).

**The whole of it is single-threaded and synchronous.** The library has one
thread of control: it sends, it waits, it reads one reply, it sends again. No
method of `IMesh` may be called from an interrupt or another task, and none of
them is called re-entrantly — except through the `pump` the library hands to the
two `await*` calls, which you must treat as *other people's code that may do
anything but touch this mesh*.

### 3.1 The constants you must honour

```cpp
constexpr size_t kMeshReplyDataCap = 184;  // MeshCore's MAX_PACKET_PAYLOAD at this pin
constexpr size_t kMeshPathCap = 64;        // MeshCore's MAX_PATH_SIZE, and the link's own cap
constexpr size_t kMaxCliReplyLen = 160;    // agent/ReplyCodec.h: what CommonCLI writes
```

They are MeshCore's numbers at this repository's pin (`companion-v1.19.0`,
`a2921870`), written as the library's own, and `MeshReply`'s buffers are sized by
them. **If your mesh is a different MeshCore build, hold its numbers against
these with a `static_assert` of your own** — this repository does it in
`src/mesh/AgentMesh.h` — because a reply that does not fit is an overrun and not
a truncation. A build that *shrinks* either is fine; one that grows either must
be caught at compile time.

`MeshReply` itself is a plain struct the library owns and reuses. You fill it;
`reply()` hands back a const reference to it. It is valid from the moment an
`await*` returned true until the next send on the same mesh, and no longer.

```cpp
struct MeshReply {
  enum class Kind : uint8_t { None, Response, Trace, Text };
  Kind kind;  uint32_t tag;
  uint8_t data[kMeshReplyDataCap];  uint8_t len;   // a RESPONSE, after its four-byte tag
  char text[kMaxCliReplyLen + 1];                  // a TXT_MSG of CLI data, untrimmed
  uint8_t traceFlags, traceHashes[kMeshPathCap], traceHashBytes,
          traceSnrs[kMeshPathCap], traceSnrCount;  float traceFinalSnr;
};
```

`kind` is what the library branches on, and getting it wrong is the one way to
make a correct reply unreadable: a `Response` for a request or a login, a `Text`
for a CLI reply, a `Trace` for a trace. `data` is the repeater's reply bytes
**after** the four-byte tag; the codec in `agent/ReplyCodec.h` parses them, and
it is the library's job and not yours.

Of this struct the library reads exactly `kind`, `data`, `len`, `text` and the
six `trace*` fields — `traceFinalSnr` is the SNR you measured on the trace coming
home, and it becomes the result's last hop, this unit's own. `tag` is for your own
matching inside `awaitReply`; the library never reads it back. **Every field is
read by something**, since `v0.3.0`: `viaPath` and `snr`, which every mesh filled
and nothing read, are gone (the `discover` job asks `hasPath()` after a flooded
login, and a status's or a neighbour's SNR is the repeater's own figure out of its
reply bytes). A mesh that assigned them stops compiling at that version, and the
fix is to delete the two lines — the link's `via_path` and `snr_q4` are yours to
print and have nowhere to go in the envelope.

`SendResult` is MeshCore's `MSG_SEND_*` under another name: `Failed` (the packet
could not be built or could not be handed to the radio at all), `Flood` (it went
flooded) and `Direct` (it went along the path). The library treats `Flood` and
`Direct` alike except in one log line; `Failed` is a job-ending failure.

### 3.2 The methods

**Setup and counters.** None of these blocks.

| Method | Contract |
|---|---|
| `setRing(ObservationRing*)` | Where a heard advert goes. The loop calls it once, in `begin()`, with its own ring. Until it is set, count adverts and drop them. Every advert you hear becomes one `HeardAdvert` (`agent/Observations.h`) pushed into the ring: the key, the path and hop count it arrived by, SNR and RSSI, and the name, position and role the advert carried — `heardAtMillis` from the same `millis()` the platform returns, because the loop turns it into a timestamp at the moment the batch is built. Never a message's text. The ring drops its own oldest when full and counts it; you do not have to |
| `counters()` | A `MeshCounters` reference. The library reads **one** field of it: `advertsDropped`, the adverts whose data did not decode, for the `errors` report. `rx`, `tx`, `adverts` and `rxByType[16]` are for *your* console; leave them zero if you have no such counts. `tx` is worth keeping honest all the same — one per transaction and nothing else is the rail that catches a firmware sending twice |
| `overheard()` | The heartbeat's `overheard` error counter: frames of the mesh's own chat you counted and never read. On this board it is `rxByType[GRP_TXT] + rxByType[GRP_DATA] + rxByType[TXT_MSG]`. If your mesh cannot tell you a by-type count, report what it can and say so in your own docs — a number that is too low is a lie to the server's page, and 0 says *this transport cannot see chat*, which for a link client may be the truth |
| `loop()` | The pump. The library calls it whenever it idles — waiting for the airtime budget, waiting for a reply — so that what the radio hears is taken in while a job waits. In-process that is MeshCore's own loop; for a link client it is "read the link, dispatch its events". It must return promptly and must not block |
| `supports(jobType)` | **What your mesh cannot do** (since `v0.3.0`). Asked for each of the fourteen core types when the heartbeat is built, and once more before a job of one of them is run - and since `0.3.1` by `JobRunner::meshDeclines()`, which is that second question as a method, so that a caller which **prices** a claimed job before running it (`wake()`) asks it before it prices one: a type you decline costs no transaction, and pricing it first made a bound job of it `failed`, *wake budget*. Answer `false` and the type is **not advertised** — routing requires the type advertised, so the server sends none of it here — and a job of it that arrives all the same is reported `unsupported` at no transaction, with nothing sent and `beginJob` never called. The extension's types are not asked; they are yours. **It has a default, `true`**: a mesh that does not override it carries everything, which is what every mesh was before and what this board's is. A link client answers from what its link carries — the Walter's UART link has no request for a trace, so it returns `false` for `"trace"`. `jobType` is one of `kJobTypes`' static strings; a `strcmp` is the whole of it, and it must be cheap and never block |
| `floodScope()` | **The region every flood of this mesh goes out in** (since `0.5.0`, meshmaster.dk's D-47): a region's name, `*` for *no transport code at all*, or **`nullptr` for a mesh that says nothing about scope** - whatever its radio holds decides, which is what every exit node built before the setting existed is. The library never computes a key or a transport code and never will: it reads this to write the heartbeat's `flood` object, and `nullptr` leaves the object out altogether. **It has a default, `nullptr`**, so a mesh that does not override it is the mesh it was. The string outlives the call; nothing copies it |
| `floodPathHashSize()` | **The path-hash width every flood of your mesh originates**, in bytes (unreleased, task p1.10-39; `CHANGELOG.md` gives it its version at the next release). The library chooses a width in **one** place — a trace to a *direct neighbour*, where the claim carried a path of zero hops, so there is no learned hop to take a width from and the only hash is one the library computes itself from the repeater's key — and this is the number it uses, for the repeater's hash on the way out and for your own on the way back. Every other path keeps the width the claim carried; the library never widens one, because the extra byte of a narrow hop belongs to no node. **It has a default, `2`**, which is the rail below and meshmaster.dk's D-33, so a mesh that does not override it never traces at one byte; override it only to say *wider*. 1, 2, 4 and 8 are what a trace packet can state, and any other answer makes such a trace `unsupported` rather than a frame nothing on the path can follow |
| `answersLocally()` | **This job is answered without the air** (unreleased, task p1.10-40; `CHANGELOG.md` gives it its version at the next release). True from a `beginJob` for a repeater your mesh reaches by something other than the mesh, until the `endJob` that closes that job — and false between jobs. The one such mesh is the repeater-v2 unit's Walter, whose own radio is wired to it over a UART, so a job *for that radio* is served over the link and nothing leaves an antenna (its *local door*). Such a job **neither waits for the airtime budget nor spends it**, and its exchanges count **no transaction**: the budget exists to share one radio channel (EXIT-NODES §8) and a job that never touches the channel has nothing to share. Two things do not change. The **lease** still ends such a job, because a lease is the server's claim on the repeater and says nothing about the air. And `transactions` in the result stays what EXIT-NODES §7 defines — *one request/response exchange with one repeater over the mesh* — so a local job reports **0**, which is the reading that keeps meshmaster.dk's planned load ([§8](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#8-airtime-budget), *what the schedules will cost on the air*) a figure about the air and comparable with the budget it is weighed against; the server prices a local repeater's schedule as air all the same, because it cannot know, and that over-estimate is the right way round. Since task p1.10-43 a wake **prices** such a job as local too, before it runs it: see `answersLocallyFor` below, which is the question it asks to find out. **It has a default, `false`**, so a mesh that does not override it is on the air for every job, as every mesh was before and as this board's is — the Heltec's radio is its own. Cheap, const, never blocks. Such a job also **logs in with no material at all**, at every class — see [§3.5](#35-what-a-login-carries-and-why-a-local-one-carries-nothing) (unreleased, task p1.10-41) |
| `answersLocallyFor(publicKeyHex)` | **Would a job for this repeater be answered without the air?** (unreleased, task p1.10-43; `CHANGELOG.md` gives it its version at the next release) — the same door as `answersLocally()` above, asked for a key **before** any job has begun, because the caller that needs to know is the one that **prices** a claimed job before running it (`wake()`, §6). The two must agree: this is true for a key exactly when a job begun for that key would make `answersLocally()` true — on the first consumer both are the one comparison `beginJob` makes, the claim's key against the unit's own radio's. The key is 64 lowercase hex characters, as a claim carries it and as `beginJob` takes it; a key you cannot parse is `false` and not an error. What the library does with a `true`: the job is priced at **its reply waits**, with no airtime gaps and **no transactions** — neither is spent on a job that never touches the channel. Priced as air instead, a 34-line `config.read` of a unit's own repeater looked like 34 × (20 s + 8 s) = 952 s to a wake that would really have finished it in seconds, and a wake slice shorter than that refused it `failed`, *wake budget*, at no transaction and in no time at all — the very job `answersLocally()` had just made fast. **It has a default, `false`**, so a mesh that does not override it is priced as air for every job, as this board's is. Cheap, const, never blocks |
| `scopeTheNextFloodAs(region)` | **One flood in a region a job named** (unreleased, task p1.29-86; `CHANGELOG.md` gives it its version at the next release). The scope every flood of your mesh goes out in is `floodScope()` above and is its owner's; a `route.flood` job may name another for **the next flood and that one only**, because a route survey picks the smallest region that covers the exit nodes it is comparing and that choice is the survey's. Take the name, compute that region's transport key, hash the next flood under it instead of your own — and **forget the name when that send is over, sent or not**: it is for one flood, and a flood that never happened must not scope the next job's. `nullptr` drops a name already given, which the runner does at the end of such a job; answer `true` to that. Answer `false` for a name you will not take — `*` is *no transport code at all* and is not a region, a private `$name`'s key is not derivable, and an empty string names nothing — and the job is reported `unsupported` with **nothing on the air**, which is right: a measurement made in the wrong scope is worse than no measurement. **It has a default, `false`**, so a mesh that does not override it cannot be asked for one and every `route.flood` that names a scope is `unsupported` on it; one that names none floods in your own scope and needs nothing of this. Nothing of `flood.scope`, its stored value or what the heartbeat says may move: that setting is the owner's |
| `setFloodMode(mode)` | **Scoped or unscoped for the next flood** (since `0.5.0`), told per send and never per job. `agent/FloodScope.h`'s rule, held by the job runner, decides which send gets which: the **second** flood of a transaction goes `Unscoped` while `JobRunner::setFloodRetry` is `Retry`, so a repeater with no region map yet is still found. A direct send ignores it, and so does a mesh whose scope is `*` or `nullptr` - there is nothing to drop. **It has a default that does nothing**, so again a mesh that ignores it floods as it did. What the code *is* - SHA-256 over `#name` for the scope's key, HMAC-SHA256 over the payload for the code - is yours; this board's is `src/mesh/TransportScope.h` |

**A job's exchanges.** A job is bracketed by `beginJob` / `endJob`, and between
them there is one peer and at most one awaited reply.

| Method | Blocking | Contract |
|---|---|---|
| `beginJob(publicKeyHex, pathHashes, hopCount, hashSize)` | no | The repeater this job is for, and the path the server knew to it: `hopCount` hashes of `hashSize` bytes each, or `nullptr`/0 for *no path*, which means **flood**. End any job in progress first. Return `false` when `publicKeyHex` is not 64 hex characters — the library reports the job `failed` with *the repeater's public key is not 64 hex characters* and sends nothing. A key you cannot address is not an error of this call: address it and let the sends go unanswered |
| `endJob()` | no | No job in flight: forget the peer, wipe the shared secret, and stop accepting a reply from anybody. The library calls it at the end of every job, whatever the outcome — and your `beginJob` must end one still in flight itself, because the library does not call this first |
| `setDirectPath()` | no | The server knows this repeater as a direct neighbour: a path of **zero hops**, sent direct with an empty path rather than flooded. Called right after `beginJob` when the claim carried a path of length zero |
| `forgetPath()` | no | The path is stale — a direct login along it got nothing back. Forget it so the next send floods and its reply teaches a fresh one |
| `hasPath()` | no | Whether a path is held. The library reads it to choose a reply timeout and to write the result's `pathUsed`, and the `discover` job reads it after a login to learn whether the reply taught one |
| `pathHopCount()` | no | The hops in that path, 0 for a direct neighbour. **This is the reply timeout's multiplier** (§3.3) |
| `describePath(char hops[][8], int max)` | no | The path now held, as hex hops of `hashSize` bytes each, in the order they go into a packet — which for a server-supplied path is the order the claim carried — into the caller's array; return how many were written. It becomes the result's `pathUsed` |
| `tellTheWayBack()` | no — returns when the packet is away | **Tell this job's repeater the way back to this exit node** (unreleased, task p1.21-71; `CHANGELOG.md` gives it its version at the next release), so that this job's replies come home along the hops its requests go out by. A repeater answers a direct request along the `out_path` it has stored for that client and **floods** the reply when it has none, and it stores one only from a PATH packet the client sends it — so until a mesh sends one, every reply to an exit node is a flood. Return a `WayBack`: `How::Told` with the hops it named and `clearMs`, **your own** figure for how long the packet needs to clear those hops before the next send may go; `How::Failed` when you tell one and could not; `How::NotTold` when you tell none. What to send is [§3.9](#39-the-way-back-and-how-a-reply-came-home). The library calls it before a job's **first** login that goes out direct — **once a job, and not before each try of that login** (unreleased, task p1.38-105); before every try until then — and once more before the next send when a reply came home flooded all the same — never before a send that floods. Since unreleased (task p1.33-97) there is one more place: before the **first** send of a job the server marked `login: none`, which makes no login at all to carry one, and then only where one is **owed** - where a table of the last eight repeaters told does not already hold this repeater at this path, or where **three jobs in a row** to it heard nothing (unreleased, task p1.36-102) ([§3.11](#311-a-job-the-server-marks-login-none)). It is one packet **inside the login's own slot** of the airtime budget and counts **no transaction**, and it is **not a command**: nothing retries it and nothing awaits an answer. **It has a default that tells nothing and says so**, so a mesh that overrides nothing is exactly the mesh it was and the library says one sentence about it in the job's log |
| `sendLogin(password, tag&)` | no — returns when the packet is away | A login as *this unit* (EXIT-NODES §7). `password` empty or `nullptr` is the **ACL login**: our own key and no secret at all. With a password it is the guest or admin login, and **at most 15 bytes of it go** (`kMaxPasswordLen`), because that is what the firmware at the other end keeps; wipe the plaintext as soon as the packet is encrypted. Set `tag = 0`: a login reply carries the peer's timestamp and not ours, so the await that follows is "the next reply from this peer" |
| `sendRequest(reqType, data, len, tag&)` | no | One request datagram on the session the login opened — the four `kReqTypeGet*` constants of `agent/IMesh.h`, and `kReqTypeGetAccessList` beside its parser in `agent/ReplyCodec.h`. `tag` out is the timestamp you drew, which the reply will carry back |
| `sendCli(text, sensitive, timestamp&)` | no | One CLI line as a text datagram of CLI type, on the admin session. **You draw the sender timestamp**, put it in the packet and hand it back in `timestamp` — the repeater judges replays by it and will answer an *equal* one with nothing at all, so the series must be strictly increasing per peer. A retry calls again and gets a fresh one. `sensitive` is a line made from a password: its frame, and the reply awaited for it, must be printed with their bodies redacted if you print frames at all |
| `sendDiscovery(tag&)` | no | The path-discovery request as a companion's `CMD_SEND_PATH_DISCOVERY_REQ` makes it — a base-telemetry request, **always flooded**, whose reply comes back as a returned path. The last resort of a `discover` job |
| `sendTrace(roundTripHashes, hashBytes, hashSize, tag&)` | no | A trace along the round trip: the way out, the repeater, and the way back. `hashSize` is 1, 2, 4 or 8 — a trace packet cannot express three-byte hashes, and the library refuses such a path before it ever reaches you (`unsupported`, at no transaction). Needs no session and no login |
| `awaitReply(tag, timeoutMs, pump)` | **yes** | Wait up to `timeoutMs` for the `Response` (or `Trace`) with this tag; `tag == 0` means *the next reply from the peer*. Pump your own mesh and call `pump` (when it is not null) while waiting. Return `true` with `reply()` filled, or `false` on silence. A reply with the wrong tag is not this one: drop it as a late reply, do not return it |
| `awaitText(timeoutMs, pump)` | **yes** | The same for a CLI reply: the first text datagram of CLI data from the peer, which carries **no tag** at all |
| `reply()` | no | The last reply an `await*` returned true for. Fill its `route` (unreleased, task p1.21-71): `ReplyRoute::Direct` for a reply that arrived along a path, `Flood` for one that was flooded, `NotKnown` — the default — for a mesh that cannot say. The library puts it in the job's log at every answered exchange and reads nothing else from it; a `NotKnown` is never read as *flooded*. Since unreleased (task p1.34-99) fill `home` and `homeLen` as well, for a **flooded** reply: the hops that reply itself came home by, in the order travelled, as a MeshCore path — a `path_len` byte of `(hashSize - 1) << 6` and then `hopCount × hashSize` bytes of hash. The library names them in the job's log (*reply flooded via 89b8/6933*) and reads nothing else from them; `homeLen` 0 is *this mesh cannot say*, which is the default and what every mesh was. A direct reply has no such path to carry |
| `relayHeard(which)` | no | **Was this exit node's own first hop heard sending one of these packets on?** (unreleased, task p1.34-99.) `which` is `AirSend::WayBack` or `AirSend::Command` — **two sends at most are held**, a way back and the send after it, which is every send the library has in flight at once. Answer a `RelayHeard`: `listened` false for *this send was not watched*, which covers a mesh that does not listen at all and any send that did not go through a hop; `heard` for *a frame that hashed to this packet arrived*; and `afterMs`, how long after the send it did. **The window is the library's** and not yours — the wait for that send's own answer, or `kWayBackRelayWindowMs` (5 000) for a way back — so what you keep is a time and never a verdict. **It has a default that says `listened` false**, so a mesh that overrides nothing carries no `air` at all and is the mesh it was. Cheap, const, never blocks: whatever work this costs belongs at the frame, not here |

`uniqueTime()` is deliberately **not** on this interface. Every send draws its
own timestamp and hands it back, so nothing in the library ever asks for one;
keeping it would have made every implementation answer a question nobody asks.
`test_seams` fails if it comes back.

### 3.3 Timing, and who decides it

The library decides every timeout and hands it to you; you never choose one.

- a **request** waits `job.perHopMs × (pathHopCount() + 1)`, and a flood waits as a
  three-hop request would, because nobody knows how far it went. `perHopMs` is
  the claim's, 4 000 ms by default — so 16 s for a flood.
- a **login** waits the longer of that and `job.loginMs` (8 000 ms by default).
- those two defaults are what the library assumes when a claim carries no
  `timeouts` member at all. **meshmaster.dk itself sends 8 000 and 16 000** since
  its task p4.32-187, measured on 12 November 2026 from one unanswered try for
  every answered one — so a flood waits 32 s there
  (`tests/fixtures/contracts/JobTimeouts.json` is the sample, and §9 is what
  those files are).
- between two sends there is the **airtime budget**: at the conservative default
  (EXIT-NODES §8) two transactions a minute, twenty seconds apart. The library
  waits that gap by calling `loop()` and `IPlatform::delayMs(1)` in a tight idle
  loop, which is why both must be cheap and neither may block. **A job your mesh
  answers locally is not paced by it at all** (`answersLocally()` above): no
  wait, no slot spent, no transaction counted, and - since task p1.10-43 - no
  gap in the price a wake refuses it by either (`answersLocallyFor()`, and §6).
  The lease still ends it.

The practical consequence for a device that sleeps: the pace dominates
everything. A `config.read` of the default key list is 21 transactions, which is
about eleven minutes of *waiting for the budget* and a few seconds of radio. One
wake's `Budget` is how you refuse such a job rather than be surprised by it (§6).

### 3.4 What the library does when your mesh fails

| What happens | What the library does |
|---|---|
| `supports(type)` false | the type is left out of the heartbeat's `jobTypes`; a job of it anyway is `unsupported` at no transaction, *this mesh cannot carry a 'trace' job* in the log, nothing sent, `beginJob` not called |
| `beginJob` false | the job is `failed`, one log line, nothing sent |
| `sendLogin`/`sendRequest`/`sendCli` → `Failed` | *the packet could not be built*: the job ends `failed` |
| `awaitReply` false after a login | silence. Stock firmware answers a login it will not take with **silence**, and that cannot be told from a repeater that is off the air: the sequence (`agent/LoginSequence.h`) tries **three times** — `mm::kMaxTries`, the number every packet of a job has (unreleased, task p1.38-105); twice until then — and reports `unreachable` — or `unauthorized`, when a blank probe login after the first of them *was* answered and every try of the password after it was silent. A `discover` job escalates further on its own: `forgetPath()`, a flooded login, and the path-discovery request last. Since `0.4.0` the result also says **where** it failed: `failedAt: "login"` (§6.2) |
| `awaitReply` **true** after a login, with something that is not a login reply | **dropped, and the wait goes on** (unreleased, task p1.10-47): one log line, the same wait's remainder, and then the silence above. A login is awaited with tag 0 — *the next response from this peer* — because a login reply carries the repeater's clock and no tag of ours, so your mesh will hand the runner the late reply to a request that has just timed out. The library drops it; you need do nothing (§3.6) |
| `awaitReply` false after a request on a reused session | one retry with a **fresh login**, then `unreachable`. `failedAt` is `"request"` when the fresh login was answered and the second try was not, and `"login"` when the fresh login was not answered either — the step the job *ended* at (§6.2) |
| `awaitText` false after a CLI line | **nothing is sent again.** One send per command is the rail: a `set` sent twice is a change made twice. The line is recorded as unanswered and the sequence stops. **One line is checked rather than retried** (unreleased, task p1.10-48): `setperm <own key> <level>`, whose silence is read back with a blank login because the line has moved this key off admin and a retry of it could not be answered (§3.7). **And a line that may be repeated does go again** (unreleased, task p1.36-102), three times at most, in a job the server marked `login: none`: `mm::cliLineMayBeRepeated` (`agent/CliReplies.h`) is the contract's own table of the lines running twice leaves the repeater as running once does (§3.11). **In a job that logs in, the lines of that table that only ask and the two adverts go three times too** (unreleased, task p1.38-105): `get …`, `ver`, `clock`, `neighbors`, `board`, the forms of `region` that read, `advert` and `advert.zerohop`. What such a job sent once it still sends once — `set …`, `time …` and `setperm …` (`mm::cliLineWritesAValue`), and every line the table does not name (§3.11) |
| a login the repeater answered **below** the job's class | the refusal it is: `unauthorized` at the login, the tier and the need in the result's data, nothing sent after it, and the session cached at the class it can carry. **Except for a `status` or a `neighbours` at class `acl` answered at guest**, which the firmware serves whole and which therefore *runs*, `ok`, with the tier on the envelope's `loggedInAs` (§6.3) |
| a job the server marked `login: none` whose claim holds this key **below** what its type needs on the access list | the refusal it is, and **nothing is sent at all**: `unauthorized` at no transaction, with the need and the level the claim carried in the job's log. A job that makes no login has no reply to be refused by, so this end does the refusing (§3.11) |
| a reply the codec cannot read | a **request's** reply that will not parse is `failed`; a response that reaches a *login's* wait and is not a login reply is dropped and the wait goes on (the row above, §3.6). Either way the bytes never reach a log line |

### 3.5 What a login carries, and why a local one carries nothing

You never choose the material either. The library asks one function
(`loginMaterialFor`, `agent/LoginSequence.h`, on a host so that every branch of
it is a native test) and hands you the answer at `sendLogin`. It decides in this
order, and the job's log gets one line about it that **never carries the value**:

| The job | What `sendLogin` is handed | Why |
|---|---|---|
| your mesh answers it locally (`answersLocally()` true) | `""` at **every** class, `admin` included (unreleased, task p1.10-41) | the board at your end of the seam answers the login itself, at admin, without looking at what it carried (`LinkMesh::localLogin`), so there is nothing to log in with and nothing missing. A password the claim *did* carry is **not sent** to a door that would ignore it |
| class `acl` or `none` | `""` | the **ACL login**: this unit's own key and no secret at all, which the repeater answers at the level its access list holds that key at |
| class `guest`, no guest password in the claim | `""` | the **blank login** of the guest door (since `0.4.0`): `handleLoginReq` compares it with a `guest_password` the repeater's owner never set, answers *at guest* and the job runs; a repeater that *has* one answers it with silence, which is `unreachable` — by design on both sides (EXIT-NODES §4.1 step 2) |
| class `guest` or `admin`, with the password | the password, **cut to 15 bytes** (`kMaxPasswordLen`) | that is what the firmware at the other end keeps. The log line says a password was cut and not what it was |
| class `admin`, no admin password, and the claim holds this key at **admin** on the repeater's access list | `""`, the **blank login at admin** (unreleased, task p1.33-97) | `handleLoginReq` answers a blank password from a key the list holds at the level it holds it at, and asks for no password on the way: where the entry is at admin, the ACL login *is* the admin login, so an admin job on such an entry has a door after all (§3.11) |
| class `admin`, no admin password | **nothing at all**: the job is `unauthorized` at no transaction, with nothing sent | there is no admin login without one |

The two rows that want a password are why the local one is first. Every CLI job — `cli`,
`reboot`, `config.apply`, `clock.sync`, `advert.request`, `acl.set`,
`password.set` — is `admin`-class, so a library that asked the class before the
door refused all of them for a repeater its own unit *is*: on 7 November 2026
meshmaster.dk refused a scheduled `config.read` of the first repeater-v2 unit's
own radio with *no admin password stored*, because the radio's settings had been
lost and its admin password was a random one nobody knows. A unit now configures
its own repeater with **no password stored anywhere**, and
[meshmaster.dk hands none](https://github.com/twinoak/meshmaster.dk/blob/master/src/MeshMaster.Core/Transport/AgentProtocol.cs)
at any class for such a pair.

One thing that is **not** keyed to the door: the ACL restore (`restoreAcl`,
task p4.1-60, the `setperm` that puts this unit's own entry back after an admin
session rewrote it). It is gated on the **level the claim carried**, and a unit's
own repeater is handed none — so nothing is restored on a repeater the unit is.

And since unreleased (task p1.10-50) that level may be **0**, which is not a
level to put the entry back to but *this key should hold nothing here*: an
admin-password login writes it into the access list at admin and saves it to
flash, so where there is no grant of ours to put back the session's last command
is `setperm <own key> 0` and the entry comes off (§3.7). Two doors it never goes
through, and both are a claim the server does not send: a job of any class but
**admin** (a blank login answered above the grant is put back by the job that
made it, and that is not evidence this key should hold nothing), and a job your
mesh answers **locally** — a unit logs in to its own repeater as the repeater it
is, so taking that key off would be the repeater forgetting itself, with nothing
on the other side of the line to put it back. Each is refused with one line in
the job's log.

### 3.6 What ends a login's wait, and why your mesh need not filter

A login is awaited with **tag 0** — `awaitReply(0, …)`, *the next response from
this peer* — and that is not a shortcut. `handleLoginReq` stamps its reply with
the **repeater's** `getCurrentTimeUnique()` where `handleRequest` reflects the
sender's timestamp back, so a login reply carries no tag of ours to match on; the
companion's own `onContactResponse` matches a login reply by the contact's key
and no tag either.

The consequence is that on a tag-0 wait your mesh hands the runner **every**
response from the peer, including the reply to the request before it — the one
that had just timed out, which is why there is a login at all. Since
unreleased (task p1.10-47) the library decides what that was, and a response
that is not a login reply **does not end the wait**:

- **a tag this job sent** is that request's reply, however late and whatever it
  parses as. This is the half a parse cannot do: a neighbour page of a repeater
  with no neighbours is `total(i16)`, `returned(i16)` — four zero bytes,
  zero-padded to the cipher block — and `parseLoginReply` reads a first byte of
  zero as *login ok*, the fourth as the permissions and the ninth as the
  firmware level, so that page arrives as *logged in as guest, firmware level
  0*. A status reply can do it too: its first field is the battery in
  millivolts, little-endian, so one reading in 256 has a low byte of zero;
- **anything else that is not a login reply**: another kind, or bytes
  `parseLoginReply` does not know.

Either is dropped with one line in the job's log, the wait runs to its end, and
the login is then *no reply* — the second try follows as for any silence. So
**nothing says `unauthorized` of a login the repeater did not answer**:
`LoginTry::Refused` is a login answered **below the class it was for** and
nothing else, and the reachability probe of §7's rotation path is answered or
silent and never refused. Nothing of MeshCore at the pin sends a refusal to a
login — `handleLoginReq` answers `RESP_SERVER_LOGIN_OK` or `return 0`, and so do
`simple_room_server` and `simple_sensor` — so no verdict is lost by dropping
these. meshmaster.dk parked ten working ACL associations as *the ACL entry is
gone* on 12 November 2026 for want of this rule, and its own task p4.32-186 is
the half that protects an exit node nobody has flashed.

**For your `IMesh`: do nothing.** The rule is in the library because it has to
hold for a mesh that filters nothing, and an in-process mesh that *can* drop a
tag it did not wait for is free to — `AgentMesh` does so on every wait but a
login's, where it cannot. You are not asked to know the job's tags.

### 3.7 The one line that cannot be asked twice

`setperm <this unit's own key> <level>` is the one command the library sends
**once and then checks**, rather than retrying it. There are three places it goes
out: the grant of an association ([EXIT-NODES §4.1](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#41-the-onboarding-flow)
step 3, an `acl.set` on our own key), the restore that ends every
admin-password session on a repeater that holds a grant for this unit
(§3.5's last paragraph, [§7](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#7-agent--mesh-the-transaction-model)),
and — since unreleased (task p1.10-50) — the **removal** that stands in for that
restore where the claim says this key should hold nothing (`acl: 0`), which is
the same line at level 0.

On stock firmware the login table **is** the access list, and a login fills the
same `ClientInfo` that `setperm` then writes: so the moment that line has run,
this unit's key is at `<level>` and no longer admin, and `onPeerDataRecv` runs a
console line only for a sender that `isAdmin()` — it drops every further line
from this key without a word. The retry of §3.4's row above is therefore
unanswerable, and a lost "OK" used to end the job `unreachable` with the line
having done its work. On meshmaster.dk, 12 November 2026: 20 of 52 failed grants
were exactly this, and the restore the same — one association found *elevated*
seven times in 39 days.

So the line is sent once, and what it did is read back with a **blank login**:
this unit's own key, no secret, one transaction, and a reply whose permission
byte is the entry's own.

| the blank login is answered | what the library decides |
|---|---|
| at the level the line asked for | the line ran and its "OK" was lost: **confirmed**, and the job's log says it was confirmed by the login and not by an "OK" |
| at **admin** | the line did not arrive, and the session is admin again: the line goes **once more** and is checked once more. Two rounds at most |
| at **guest**, for a level-0 line | the entry is off the repeater, which is what a revoke asked for: **confirmed**. `applyPermissions` *deletes* a guest-role entry rather than holding one, so the blank login falls through to the password compare and a repeater with no guest password answers it at guest |
| not at all | **not confirmed**, and nothing is guessed: a repeater with a guest password answers a key it does not hold with silence, and so does one that is off the air. The result says the line went out and could not be confirmed, and the server decides — for a grant, by the verify that follows it |

**A job that logs in to nobody makes no such check** (unreleased, task
p1.36-102). `setperm <this unit's own key> 0` is in the contract's table of the
lines that may be repeated (§3.11) for exactly the reason this section exists:
the second send runs **nothing**, because the first one took this key off admin.
So where the claim says `login: none` the removal goes out until it is answered,
**three times at most**, and no blank login follows it - there is no session for
one to stand in for, and what became of the line is settled by the next read of
that access list. The three rows above are a job that logs in, and that job is
exactly as it was.

Two consequences worth knowing about:

- **a confirmed grant keeps no session**, and neither does a confirmed removal.
  After an `acl.set` on our own key the session cache is cleared for that
  repeater, so the verify that follows logs in with this unit's own key — which
  is the only thing that verify proves. A **removal** has no session left to keep
  at all: the entry *is* the session, so taking the entry off takes the session
  with it, and the job's log says *the session is gone with the entry*. The
  **restore** keeps its session, at the level it put back, as it always did.
- **the price went up by the check.** `mm::kTransactionsForAclRestore` and
  `transactionsFor("acl.set")` are **2** rather than 1
  (`mm::kTransactionsForOwnEntryWrite`): the line, and the blank login it needs
  when the line is not answered. A repeater that answers the line still costs
  the one transaction [§7](https://github.com/twinoak/meshmaster.dk/blob/master/spec/EXIT-NODES.md#7-agent--mesh-the-transaction-model)
  prices, so a `config.read` through a pair with a grant is 21 transactions when
  nothing is lost and 22 when the restore has to be checked — and the same two
  numbers for a read through a pair that holds **nothing**, whose last command is
  the removal (task p1.10-50): one line either way, counted wherever the claim
  carries a level at all, 0 included. The **second round**
  is not in the estimate, exactly as the login's own second and third tries are not
  (`kTransactionsForLogin` is 1 and the sequence tries three times): the lease and the
  gate bound those, and pricing them here would refuse the daily probes of every
  pair that holds a grant - a wake slice twice what such a job has ever needed.

**For your `IMesh`: do nothing.** As with §3.6, the rule is the library's.

### 3.8 The prefix a console line carries

A console reply carries **no tag**. `onPeerDataRecv` answers a CLI line with a
`TXT_MSG` of the repeater's own clock, and the sender timestamp the line went out
with is nowhere in it — so until unreleased (task p1.10-49) the first text of
CLI data from the peer while one was awaited was the answer, whatever it
answered. On a mesh where replies arrive later than the board waits (§3.6, and
meshmaster.dk's task 187 has the numbers) the reply to `get name` can arrive
while `get radio` is awaited and be stored as the radio; a configuration read is
thirty such lines in a row, and nothing would show the swap either, because a
`get` answers a value and not the key it belongs to.

The firmware has a tag for it, and it is upstream's own: `MyMesh::handleCommand`
reflects an **optional prefix** — a line longer than four characters whose third
character is `|` has its first three characters copied to the head of the reply,
and the rest is run. `a7|get name` is answered `a7|> Grenaa Chimney #1`. It is
there for the companion radio's CLI and has been in the repeater since commit
`1209d54d` of 27 February 2025, released in `repeater-v1.0.0a`.

So every console line the library sends now carries one, **counted out one per
line**, and only a reply that starts with it is that line's answer: another
prefix, or none, is a late reply, dropped with a line in the job's log
while the wait runs to its end (`JobRunner::awaitCliReply`, eight drops a wait as
§3.6's bound is, and the drops do not extend the wait). The reply that is this
line's reaches the rest of the library with its prefix taken off, so nothing
downstream — `cliReplyValue`, `cliReplyIsConfirmed`, the apply engine, the
password echo — sees it at all.

**And the level may be the session's** (unreleased, task p1.38-105). A session
keeps the `FIRMWARE_VER_LEVEL` its login was told (`RepeaterSession::firmwareLevel`),
and a job that **reuses** the session — which makes no login of its own — weighs
that level exactly as it would weigh its own login's answer. Until that task such
a job had been told nothing and sent its lines bare: job 89129 of 20 December 2026
ran on a session job 89132 had opened 43 seconds earlier and said so. The job's
log names it on the line that says the session was reused
(`session reused (admin, admin, 43 s old, firmware level 2)`), and the **result**
still carries `firmwareLevel` only where a login of the job's own did (§6).

**One per line, and not one per try** (unreleased, task p1.36-103). Until that
task each try of a line drew a prefix of its own, so the reply to try 1 arriving
while try 2 was awaited was dropped as another line's — and on a path where an
answer takes eleven seconds that is the answer the job wants. A line goes out
again only where running it twice leaves the repeater as running it once does
(§3.11's table), so **the reply to any try of a line is that line's answer** and
every try carries the one prefix. Two separate sends of the same text still draw
two prefixes, which is what the two rounds of §3.7 stand on: there the second
round is a decision taken after a check, not a retry.

**Four kinds of line go bare**, and each is a reading of the firmware rather than
a preference (`agent/CliReplies.h`):

| the line | why |
|---|---|
| a repeater whose **FIRMWARE_VER_LEVEL this job does not know**, or whose level is below 1 | the level is in the login reply only since `repeater-v1.9.0` (commit `c2159634`, 25 September 2025), seven months *after* the prefix, so any level at all means the prefix is reflected — but a repeater that names none is either older than the prefix or between the two releases, and the two cannot be told apart. Nothing looser is used: the `ver` text is a console reply, which is the thing being matched. A repeater that does not strip the prefix **runs it**: `rep-v6` answers `a7|get name` with `Unknown: a7|get name (commands: …)`. A job that makes **no login** is told the level by its claim instead (unreleased, task p1.36-103, §3.11); the job's log says which of the two it was — *has not been told the repeater's firmware level* for a job nothing told, and *this repeater's firmware is level N, below 1* for one that was told a level under the bar |
| a line of **two characters or fewer** | `strlen(command) > 4` is `handleCommand`'s own condition, with the prefix on it. The region loader's terminator is one space, and that is how it stays bare |
| `region` and `region def …` | their reply is `RegionMap::exportTo(reply, 160)`, the whole of the repeater's reply window (`onPeerDataRecv`'s `uint8_t temp[166]`, the reply at `&temp[5]`). The prefix is reflected into the front of that same window, so three characters of it are three the map has not got — and a full map plus a prefix would write past the end of that buffer, which is the repeater's stack |
| a line the caller **awaits no reply for**, and an **escape line** that ends a mode | the reflected prefix alone is a non-empty reply (`if (text_len > 0)`), so prefixing a silent line would put a packet on the air for every region in a map; and `handleCommand` returns from its region-load branch *before* it reads a prefix, so a line sent in that mode would be loaded as a region named `a7|…` |

A **session reused from an earlier job** carries no firmware level into this one
(`JobContext.FirmwareVerLevel` is this job's own login's), so its console lines
go bare. That is the conservative half of the first row and not a bug, but it is
the one case where the protection is absent and a reply can still be late: the
level would have to be kept with the session for it to hold there. A claim's
`firmwareLevel` does not stand in for it either — it is read only for a job that
makes **no** login, because a job that logs in has a fresher answer of its own
and must not be overruled by what the server last saw.

**Nothing of a password changed.** `password <new>` and
`set guest.password <new>` are sensitive with a prefix exactly as they were
without one — the frame's body is still printed as stars, the echo is still
compared and recorded redacted, and the buffer the prefixed line is built in is
wiped with the one the secret is built in.

**For your `IMesh`: do nothing.** As with §3.6 and §3.7, the rule is the
library's, and for the same reason: it has to hold for a mesh that hands every
text through. You are not asked to know which line is in flight.

### 3.9 The way back, and how a reply came home

A trace goes out and comes back along the hops it names. A reply did not.

MeshCore's repeater answers a **direct** request along the `out_path` it has
stored for that client and **floods** the reply when it has none
(`examples/simple_repeater/MyMesh.cpp` at `a2921870`: a login's reply ~L596–619
through `mesh::chooseReplyRoute`, a request's ~L684–697, a console reply
~L744–756). It stores one **only** from a PATH packet the client sends it
(`onPeerPathRecv` ~L766–782), and a login that arrives as a flood makes it forget
the one it had (~L131–133). This library sent none, and with a path from the
server nothing of ours is flooded for the repeater to answer with a path return
either — so every reply to an exit node was a flood, repeated by every repeater
that could hear it.

On 22 November 2026 a trace of TwinOak Ebeltoft through the Risskov exit node
read 7 to 12 dB at all six receptions, and a status read along the same pinned
path two minutes later had two logins unanswered. Ebeltoft answered a login, a
status and a telemetry request in each of seven hours that morning and its
`sentDirect` moved by **five** in all.

**What a way back is** — *where nothing has proved otherwise.* The hops of the
path this job holds, in the **opposite order**, at the width the path carried:

- a direct packet is routed by the **front** of its path — each hop matches
  `path[0]` against itself and then takes itself off (`src/Mesh.cpp` ~L88–105) —
  so a path is read in the order of travel;
- a **flood** appends each repeater's hash at the **end** (`routeRecvPacket`,
  ~L344–356), which is why a repeater can store what a flooded request arrived
  with and answer back along it.

So the way out read backwards is the way home read forwards. A path of **no
hops** is the **empty** path, which `Packet::copyPath` stores as an
`out_path_len` of 0 and not `OUT_PATH_UNKNOWN` — the repeater then answers that
client direct with no hops at all. And a path a **flooded** reply taught is the
path that reply itself travelled.

On this board the packet is MeshCore's own reciprocal path return, made exactly
as `Mesh::onRecvPacket` makes one for a client's flood (`src/Mesh.cpp`
~L174–178): `createPathReturn` to the peer with that reversed path as its
payload, no extra payload, sent **direct** along the path the job holds. The
whole of it is `AgentMesh::tellTheWayBack`.

**And where something has: the way home a flood proved** (unreleased, task
p1.34-98). The reply to a flooded request carries **two** paths, and until that
task this library kept one of them:

- its **payload** names the hops the request went **out** by — that is what the
  repeater copied out of our flood and answered with
  (`createPathReturn(sender, secret, packet->path, packet->path_len, …)`,
  `examples/simple_repeater/MyMesh.cpp` ~L731–734 at the pin). It is what
  `hasPath()` becomes true from and what `describePath()` answers;
- the **packet itself** arrives with the hops it came **home** by, appended one
  at a time in the order travelled by every repeater that forwarded it
  (`routeRecvPacket`, `src/Mesh.cpp` ~L344–356). That order is the order a
  repeater sends along, so it is **not** to be reversed. Stock MeshCore's own
  client answers a flooded path return with exactly it.

So the way out was proven by the flood and the way home was *assumed* to be the
same hops backwards — which it is only where the link carries alike both ways.
Three methods of `IMesh` keep it, all three with bodies and all three optional:

| | |
|---|---|
| `wayHome()` | `Reversed`, `Flood` or `Claim`: whether a way home is held and where it came from. `Reversed` is *nothing proved one*, which is the default and what every mesh was |
| `describeWayHome(hops, max)` | those hops as hex, in the order travelled. **Zero** of them with `wayHome()` not `Reversed` is a reply heard with **no hop between**, which is a way home and not the absence of one |
| `setClaimWayHome(hashes, hopCount, hashSize)` | the way home a **claim** named (`path.home`), set once before the job's first send. A flooded reply of the job itself replaces it: that one is proved and this one is told |

`tellTheWayBack()` then tells the way home where one is held, **as it is**, and
says which in `WayBack::from` — and the way out reversed where none is. Two
limits:

- **one byte a hop is never told** (D-33: one byte is shared by many repeaters,
  and three of the Kjellerup repeaters begin `8620`, `8621` and `8623`). Such a
  path is kept as evidence, reported, and sent along by nothing; the way out
  reversed goes instead and the job's log says why;
- a way home of more than `kWayBackPathBytes` (24) bytes is not kept at all,
  because that is the widest path this library carries anywhere — eight hops of
  three bytes, which is the widest a claim can hold.

`WayBack` also hands back the path exactly as it went out (`pathLen` and
`path`), which is what the table of [§3.11](#311-a-job-the-server-marks-login-none)
remembers this repeater was told: so the question that table answers is *has
this repeater been told **this** way back*, and a claim whose `path.home`
changes is told again where one whose `home` is the same is not.

**And a `discover` and a `route.flood` report it.** `DiscoverResult`'s `path`
gains `home` beside `hops` — the packet's own path as it arrived, at the width
it arrived in, an empty list where it was heard with no hop between, and
**absent** where the reply did not come flooded. It is written **last** of that
record (`hops`, `source`, `learnedAt`, `home`), which is where `PathInfo`
declares it. `writeDiscoverResult` therefore takes three parameters it did not:
a consumer that calls it directly has a compile error and one line to fix.

**`clearMs` is yours.** The library waits exactly what you return before the send
that follows, because the two packets would otherwise race each other at the
first repeater. This board's figure is arithmetic over its radio's own numbers
and nothing picked by hand: the packet's airtime once for its own transmission,
and for each hop the longest that hop may hold it plus its own transmission of
it — and the longest a hop may hold a direct packet is **one and a half
airtimes**, because MeshCore's repeater draws `nextInt(0, 5·t + 1)` with
`t = airtime × direct_tx_delay_factor` and `direct_tx_delay_factor` is `0.3` out
of the box. Answer 0 and nothing is waited.

**When the library calls it.**

| | |
|---|---|
| before a job's **first** login that goes out direct | the login's own reply then takes the way back, and a path that changed is told before anything has to come back along the old one. **Once a job, and not before each try** (unreleased, task p1.38-105): until then every try of a login was preceded by one, so a job of two silent tries was four packets of which two asked anything (jobs 89130 to 89132 of 20 December 2026). A way back told twice is the same way back, nothing answers one and nothing waits for one — so what brings another is evidence, the row below, and never a count of tries. One that **could not be sent** told nobody anything and is tried again before the next try |
| once more before the job's next send, when a reply came home **flooded** | the repeater did not hold this exit node's key when the packet arrived — a guest's very first login is what writes that entry, and a PATH packet from a key the access list does not hold is dropped before it is decrypted — or the packet was lost, or a flooded reply has just taught a path there were no hops for before. **Once a job**, whatever happens after it: a way back told twice is the same way back |
| before the first send of a job that **reuses a session** whose claim named another path | a session remembers the path it was opened along, because that is what the repeater was told the way back from |
| before the **first** send of a job the server marked `login: none` | such a job makes **no login**, so there is no login to carry one. A table of the last eight repeaters told, by key and by path, stands in for the login that used to pace this — a repeater it does not hold at this path is told once, and a reply that comes home flooded takes its row off again (§3.11) |
| before the first send of a job the server marked `login: none` whose repeater **three jobs in a row heard nothing from** | unreleased, task p1.36-102. The table above says what was told; it cannot say whether the path it was told along still carries. Three silent jobs is what asking again costs (§3.11) |
| never | before a send that **floods** (there are no hops to name), and never for a job your mesh answers without the air (`answersLocally()`). **A job whose logins flood tells nothing before any of its three tries**; when the reply to one teaches it a path, the second row owes one before its next direct send |

**What gets less forgiving.** A reply has one way home now. A pair that is good
out and poor back fails where a flood might have got through — and then the job
ends exactly as a silence has always ended it, `unreachable`, with nothing new
tried. A trace shows both directions; a pin is the cure.

**And the result says all of it** (unreleased, task p1.34-99;
meshmaster.dk's task p4.65-297). Job 83257 of 17 December 2026 was a `telemetry`
from Kibæk through DK_6933_Kibæk to TwinOak Nr Snede: twelve packets with the
ways back, seven of them asking, one answer. Its log said *no reply (direct)* six
times and named no hop at all — and the hop had in fact relayed ten of the twelve,
which took seven hours of MeshView's packets read by hand to learn, of air this
exit node had heard with its own radio. So three members of the result now say it,
and the job's log names the hops:

| Member | What it says |
|---|---|
| `pathHome` | the hops of the way back this job told, in the order travelled, or `[]` for a pair of no hops. **The last one told**, where a job told more than one |
| `pathHomeFrom` | `reversed`, `flood` or `claim` — `WayBack::from`, which is the table of §3.9 above |
| `air` | `{sent, relayHeard, asked, answered}`: packets sent direct through one hop or more, way backs included; those this exit node then heard its first hop send on; those of them that expect an answer; and the answers that came |

`pathHome` and `pathHomeFrom` are **stored together or not at all** — a job that
told no way back carries neither — and `air` is its own question: a job can tell a
way back along hops nobody listened for. Both are absent from every result a mesh
that overrides nothing writes, so nothing of the wire moves for a consumer that
does none of this.

**What the listening is.** `Packet::calculatePacketHash` is SHA-256 over the
payload type and the payload and nothing else — the header, the path byte and the
hops are all outside it (`src/Packet.cpp` ~L41–50 at the pin) — so the copy a hop
forwards hashes to the same value as the packet that left here. Keep that hash at
the send; when a frame arrives, hash it and compare. That is the whole of it, and
it needs **no extra receive**: a direct packet's hop takes itself off the front of
the path and sends the rest on, and a node in earshot of that hop takes the frame
like any other (`Dispatcher::checkRecv` ~L219–240). This board hashes a frame only
while a slot is armed and unheard and only after a type-and-length prefilter has
said it could still match, so a board between jobs does no SHA-256 for this at
all.

**It is evidence and nothing else.** Nothing in the library waits, is sent again
or fails because a relay was or was not heard: `relayHeard` is read at exactly two
places, the counts behind `air` and the clause the job's log puts on each send
(*login (acl) try 1 of 3: no reply (direct via 6933, relayed)*, or *relay not heard*).
`test_seams` fails if anything of the runner's own machinery appears near it.

**The job's log is 2 048 bytes** since this task (`JobLog`), because naming the
hops at every send is what job 83256 of the same morning had already cost its
beginning — whole entries fall off the front of a full log, and the beginning is
what falls. `JobLog::add` now **measures the line first** and drops the front
rather than cut the newest entry in half, where there is a front to drop: *whole
entries go, not bytes* was only ever true of the oldest line before that. An entry
longer than half the buffer is cut at the end as it always was. `ResultBuffer::kCapacityBytes` and `JobRunner::kBodyCap` moved with
it, to 11 264, so that a result with the widest `data` this library writes and a
full log still fits rather than being refused whole.

### 3.10 A console that reads every line as a region name

`region load` puts the repeater's console into a **mode**, and the mode is the
repeater's own: from the line that opened it until one blank line arrives, every
console line it hears is read as a region name, stored if it looks like one, and
**answered with nothing**
(`examples/simple_repeater/MyMesh.cpp` at `a2921870`: `startRegionsLoad` ~L1283,
the branch ~L1335–1367). `ver` sent to such a repeater is a region called `ver`.
`set tx 20` is a region called `set tx 20`. Nothing comes back, and until task
p1.33-96 this library read that silence as a repeater off the air: Ebeltoft's
node answered nothing for eighteen days, every job of it ended `unreachable`, and
the repeater was on the air the whole time with an apply's lost blank line still
holding its console open.

**One blank line ends it**, and that line is safe to send to a console in no such
mode at all: `CommonCLI::handleCommand` skips the leading spaces, nothing matches
an empty command, and the last branch answers `Unknown command`
(`src/helpers/CommonCLI.cpp:444-445`). So its answer says which it was —
`OK - loaded N regions` is a load that really was open, anything else is a
console that was not — and asking costs one line.

So the library sends it in **two places** (unreleased, task p1.36-102, which
took the third off), each with the same three tries:

| where | when |
|---|---|
| a `config.apply` | where the sequence's own escape line goes today, unchanged in what it sends |
| **before a job's first console line**, after its login where it has one | the claim carries `closeRegionLoad: true` — the server says a load may be open on this repeater |

Each try is its own transaction with its own sender timestamp, and the line goes
out **whatever the lease says** (`JobRunner::spend`): until it arrives, that
console answers nothing at all, so a lease that has run out is no reason to leave
it open for the next job. It carries no prefix, for the reason §3.8's last row
gives.

**It is not sent because a console line went unanswered** (unreleased, task
p1.36-102). Task p1.33-96 sent it once a job after such a silence, in a job the
repeater had otherwise answered, to find out whether the mode was what the
silence was - and three lines were exempt from that check because their silence
*is* their answer (`reboot`, `region load` itself, and `setperm <own key>`,
§3.7). Silence is also what a path that loses packets sounds like. TwinOak
Brædstrup answers about one exchange in seven through its two hops, and jobs
87187 and 87188 of 19 December 2026 each spent three packets asking that question
through it, heard nothing, and reported a console that reads every line as a
region name - minutes after job 87186 had `OK` to `set name` from the same
repeater. The reading those exemptions were, `mm::cliSilenceIsTheAnswer`, is
still public in `agent/CliReplies.h` for a consumer that composes its own console
lines; the library itself now asks it of nothing.

**The result says what the line came to**, whenever it was sent, as
`regionLoad` on the envelope:

```json
{"state":"closed","tries":2,"regions":7}
```

`closed` is a load that was open and is now shut — `regions` is the count the
repeater answered with. `none` is a console that was in no such mode, and the job
carries on. `unanswered` is three tries and no answer: **whether a load is open is
not known**, the server makes no mark and takes none off, and **the job's own
lines go out all the same** (unreleased, task p1.36-102). A line read as a region
name does nothing — `handleCommand` stores one only behind an indent of one to
seven spaces, and a job's line has none — and an answer to any of the job's own
lines says the console was open after all. **Nothing is withheld for it**: the
ACL restore is sent where the claim asked for one, and the session is kept,
exactly as after any other silence. Until that task this state stopped the job
dead, and job 87222 of 19 December 2026 logged in, sent three closing lines and
ended with its `advert` never sent. Where such a job then ends `unreachable` on
its own line, the restore is not sent for the reason it never is — nothing is sent
into a silence — and the next login from this key puts the entry back
(EXIT-NODES §7's third rule). The one job that sends the line and reports nothing
is an apply whose own load closed `OK - loaded` at the **first** try: that is the
apply working as it always did, and it was never a load this job found.

**For your `IMesh`: do nothing.** As with §3.6 to §3.9, the rule is the
library's. A job that puts no console line on the air — a status read, a
telemetry read, a trace — ignores the claim's member entirely, because
`region load` is `handleCommand`'s mode and a binary request never passes through
it.

### 3.11 A job the server marks `login: none`

A repeater answers a request from **any key its access list holds**, with no
login at all, and runs a console line from a key that list holds at **admin** the
same way. `onPeerDataRecv` finds the sender's entry, judges a request on that
entry's own permissions (`examples/simple_repeater/MyMesh.cpp` at `a2921870`,
~L798–828) and a console line on `client->isAdmin()` (~L829–844); neither path
asks when that key last logged in. A login is how a key **gets into** the list.
It is not how it is read back out of it.

So meshmaster.dk marks a claim whose repeater already holds this board's key, at
a level the job's type is covered by, with **`login: "none"`** (its task
p4.64-296). Such a job sends its request, or its console line, and **nothing
before it** — where the whole of a status read used to be a login and a request,
it is now a request.

**The heartbeat says it first.** `Heartbeat::accessList` is written as
`accessList: true`, **left out** when false and never written as `false`, and it
is the heartbeat's **last** member, after `console`. The runner in this library
can run such a job, so `AgentLoop` sets it for every firmware that uses the
runner; an exit node that does not say it keeps getting claims of today's shape
and runs them exactly as it did.

**What the claim carries.** `ClaimedJob::loginNone`, read from the claim's
`login`. `"none"` is the only word this end acts
on: `"afterSilence"`, any other word, and a claim with no member at all are all
read as *log in as you always did*. A word a consumer does not know must never
turn a login off.

**And the repeater's firmware level beside it** (unreleased, task p1.36-103;
meshmaster.dk's task p4.66-301). `ClaimedJob::firmwareLevel`, read from the
claim's `firmwareLevel` — a number or absent, and the **last** member of the
envelope, after `login`. It is MeshCore's `FIRMWARE_VER_LEVEL` as the repeater's
last answered login carried it, kept with the pair on the server, and a job that
makes no login takes it **for what a login would have told it**: that is what
decides whether its console lines carry a reflected prefix (§3.8). Anything that
is not a number — a word, a `null`, a server that has never heard of the member,
a number outside a byte — is read as absent, and absent is *nothing is known*, so
such a job's lines go bare as they did before. A job that **logs in** reads the
member not at all: its own login's answer is the level of the firmware now, where
the claim's is the level at the last login the server saw answered.

**What is weighed before anything is sent.** The level a type needs **on the
entry** is `mm::levelNeededOnTheEntry` (`agent/JobEnvelopes.h`), which is the
server's own table, and the claim's `acl` is weighed against it as a number:

| the job's type | what its entry must hold |
|---|---|
| `status`, `telemetry`, `neighbours` | **read-only** (1) — `handleRequest` serves a request to any entry |
| `config.read`, `config.apply`, `cli`, `advert.request`, `reboot`, and `clock.sync` (unreleased, task p1.36-102) | **admin** (3) — a console line needs `isAdmin()` |
| `acl.set` | **admin** (3), and then only for the one line of its kind this end may send into no session at all: `setperm <this exit node's own key> 0`, the **removal** of its own key (unreleased, task p1.36-102). An `acl.set` on any other key, or at any other level, is refused the word whatever the claim says |
| `password.set`, `discover`, `route.flood`, `trace`, and every type this end does not know | **nothing is enough** — a `none` claim for one of these is refused |

A claim short of its need is `unauthorized` at **no transaction**, with the need
and the level in the job's log. A level of **0** — *this key should hold nothing
here* (§3.5) — meets nothing, and a level **above** admin is not folded back into
a role: the number is weighed as it came.

**Every send carries a later timestamp than the one before it.** A repeater
judges a request on `timestamp > last_req_timestamp` and a console line on
`sender_timestamp >= last_timestamp` (~L804, ~L842), and with no login between
two sends there is nothing else that moves those marks. The library draws every
sender timestamp from `getCurrentTimeUnique()`, which never returns a value it
has returned before, and draws **one per transaction** — a way back draws none —
so the second send of a pair is always above the first. Across a restart of the
**repeater** the marks are gone and the entry is not: `ClientACL::save` writes
the key, the permissions, the out-path and the shared secret and **no timestamp**
(`src/helpers/ClientACL.cpp` ~L55–78). Across a restart of **this** board the
margin to clear is how far `getCurrentTimeUnique()` can run ahead of the wall
clock, and with a minimum gap of a second or more between transactions that is
**nothing at all**.

**A blank login at admin is a door after all** (§3.5). Because `handleLoginReq`
answers a blank password at the level the list holds that key at, an
`admin`-class job with **no admin password** whose claim holds this key at admin
logs in blank where it used to refuse itself at no transaction. Until unreleased
(task p1.36-102) that was also what a `none` job fell back on after a silence;
now it is simply what any claim of that shape gets, read off the claim and never
off a silence.

**What paces a `none` job is the way back, not the login.** A login carried the
way home (§3.9); a job that makes none has nothing to carry one. So the runner
keeps a table of the last **eight** repeaters it has told, by key and by path,
and a `none` job's first send is preceded by a way back only where that table
does not already hold its repeater **at this path**. A ninth repeater replaces
the oldest row. A reply that came home **flooded** takes that repeater's row off,
so the next send to it owes one again — which is §3.9's second row exactly,
read off a table instead of a job. **And three jobs in a row that heard nothing
owe one too** (unreleased, task p1.36-102): each row counts the jobs to that
repeater in which not one packet came home, anything heard at all puts that count
back to zero, and the job after the third is preceded by a way back again. What
the table knows is what was *told*; the one thing it cannot know is whether the
path it was told along still carries, and three silences is what asking again
costs. The table is this board's RAM and the
`out_path` is the repeater's flash, so a restart here costs one packet to each
repeater again and nothing is wrong; `sessions` prints the table
([`console.md`](console.md)).

**After a silence: the same packet again** (unreleased, task p1.36-102). A
`none` request nobody answered goes out **again, three times at most**, each try
its own transaction with a sender timestamp of its own. A console line goes out
three times where the contract's table lets it be repeated and **once** where it
does not. Nothing else is sent at all: no login is made to learn why, and no line
is sent to find out. A silence is `unreachable`, as a silence has always been,
and a `none` job does not end `unauthorized` for one.

**The table of lines that may be repeated** is `mm::cliLineMayBeRepeated`
(`agent/CliReplies.h`), the contract's own two columns, and the rule behind them
is *running it twice leaves the repeater as running it once does, or costs one
more advert*:

| may be repeated | goes once |
|---|---|
| `get …`, `set …` except `set prv.key`, `ver`, `clock`, `neighbors`, `board`, `region` and the forms of it that only read, `advert`, `advert.zerohop`, `time …`, `setperm <this exit node's own key> 0` | every other line |

**Three tries in every job, and which lines that is in a job that logs in**
(unreleased, task p1.38-105). Until that task the paragraphs above were about a
`none` job alone: a job that logs in had **two** tries of its login, **two** of a
request, and of a console line whatever its handler had always said — which for a
`cli`, an `advert.request` and a `clock.sync` was **one**. While a pair has not
risen to admin every command is such a job, and on 20 December 2026, on a path
that answers one exchange in three, jobs 89130 to 89132 were each the way back and
a login, twice, and where the login was answered the line `advert` once. Now
`mm::kMaxTries` — 3, and `mm::kNoLoginMaxTries` is the same number under its older
name — is how often a login, a request and a console line that may be repeated go
out, in **every** job.

*What may be repeated was not widened for it.* A job that logs in reads the table
**less the lines that write a value** — `set …`, `time …` and `setperm …`, which
`mm::cliLineWritesAValue` names:

| in a job that logs in | |
|---|---|
| three tries | `get …`, `ver`, `clock`, `neighbors`, `board`, `region` and the forms of it that only read, `advert`, `advert.zerohop` — and whatever its handler already sent again: a `config.read`'s lines, the `setperm` of somebody else's key |
| one try, as before | `set …`, `time …`, `setperm <this exit node's own key> …` (checked by §3.7's blank login, not repeated), and every line the table does not name: `reboot`, `password …`, an apply's commands |

So a `set` typed at the console of a pair that logs in goes once and a `get` three
times, where a `none` job sends both three times. The difference is deliberate
and it is the smaller change: the table's rule holds for a `set` either way, but
what a job that logs in did with a line that changes something is what it did
before this task.

**The job's log says the try of how many**: `login (acl) try 2 of 3: no reply`,
`status request try 1 of 3: ok`, `cli 'advert' try 3 of 3: no reply`. A packet
that goes once says `try 1` and no more.

Two readings worth having in writing. `time <secs>` sent twice is answered
`(ERR: clock cannot go backwards)` and leaves the clock where the **first** send
put it (`CommonCLI::handleCommand` at `a2921870`), so the repeater is as one send
left it and the job learns the line arrived: that is the compromise the contract
accepts, and it is why `clock.sync` may be claimed `none` at all. And `board` is
in **neither** column of the contract's table while satisfying its rule — it only
prints — so it is here as a line that may be repeated, because a `config.read` of
thirty lines should not end on one lost answer to a line that changes nothing.

Until this task the silence of a `none` job earned a **blank login** instead,
reading this key's own level off the entry (`readOwnEntryLevel`), after which the
packet went once more and the result said `login: "afterSilence"`; a login
answered below the type's need was `unauthorized` with the tier on `loggedInAs`.
Job 87174 of 19 December 2026 was the request twice, the way back and that login,
and not one of the four was answered: through a pair that carries about one
exchange in seven, a login that is not answered says nothing, and the packet it
cost was the packet the request could have had. A demotion now shows itself the
next time this board logs in to that repeater, and the server reads it off the
access list it already keeps.

A console line that **changes** something is still never sent a second time
(§3.4's rail): where the table says *goes once*, the line goes once, and
`reboot`, `password …` and `set prv.key …` are in that column.

**What the result says.** `JobReport::login` is the result's **last** member:
`"none"` for a job that sent nothing before its request, and **absent** for every
job that logged in — which is every result an exit node built before task
p1.33-97 writes. **`"afterSilence"` is written no more** (unreleased, task
p1.36-102): it is what an **older agent** sends, a server reads it from one as it
did, and `mm::kJobLoginAfterSilence` stays in `agent/JobEnvelopes.h` as the word
this end reads and never writes. `loggedInAs` is written only where a login *was*
answered.

**What such a job gives up.** It raises no grant, so there is nothing for the ACL
restore to put back and none is sent (§3.5). The server marks a job `none`
knowing it.

Until unreleased (task p1.36-103) it gave up one thing more: it never saw a login
reply, so it never learned the repeater's firmware level and its console lines
carried **no reflected prefix** (§3.8) — unprotected on exactly the paths such a
claim is written for. The claim says the level now, and a claim that says none
leaves that job's lines bare as before.

**Where the claim's level comes from** (unreleased, task p1.37-104): a result of
the **same pair** that said `firmwareLevel` (§6.4). Until that task no result ever
did, so no claim could carry one and every such job's lines went bare whatever the
server knew. A `none` job's own result still says **none** — the level it used is
the server's own reading handed back, and a record that renewed itself from its own
output would never go stale — so one answered login of a pair is what buys the
prefix for its `none` jobs, and a repeater reflashed under it is read again at the
next login of any job that makes one.

**The repeater's clock it does get** (unreleased, task p1.36-102). A console
reply carries the repeater's clock in the same leading four bytes a login's
answer does (`ReplyCodec::parseCliReply`, and `MeshReply::tag` carries it for a
text reply), so the **first** console reply of a job that made no login fills
`repeaterClockS` and `agentClockS` (§6.4). A `none` job that sends no console
line — a status read, a telemetry read — still reports neither, because a binary
reply carries no clock at all.

**For your `IMesh`: nothing new.** `tellTheWayBack` is the call §3.9 already
asked for; a `none` job uses that, `sendRequest` and `sendCli`, and nothing else.

### 3.12 A read that asks no `ver` and no `board`

A `config.read` asks the claim's keys and, after them, two lines no `get`
carries: `ver` and `board`, which fill the result's `firmware` and `board`. A
line that is not answered **ends the read** with what it has, so a read of one
key was three exchanges that all had to come home for one value, and a read of
the regions alone was four. On a weak path three answers in a row are far rarer
than one, and the server knew the firmware and the board before it asked.

So the payload of a `config.read` may hold **`"facts": false`** (unreleased, task
p1.39-107; meshmaster.dk's task p4.74-337), and `ClaimedJob::configFacts` is
what the library read of it:

| the payload says | the read | its result |
|---|---|---|
| nothing, or `"facts": true` | the keys, then `ver`, then `board` — what it always was, to the line | `firmware` and `board` when each was answered |
| `"facts": false` | **the keys and nothing after them**. `regions` keeps its own two lines (`region`, `region default`), and `acl` its one request | **no `firmware` member and no `board` member** |

**Only a `false` is read.** A word, a number, a `null` and a server that has
never heard of the member are all the read with both lines, because a member a
consumer does not understand must never take something *off* a read. The same
holds the other way round: an agent built before this ignores the member and
asks both lines, which costs two exchanges and breaks nothing — so **no
heartbeat says whether an agent knows it**, and the server need not ask.

**The server reads an absent or empty `firmware` or `board` as *not asked*** and
keeps what it knew. That was already how a read that ended early was written —
`writeConfigReadResult` leaves out a member nothing filled — so the result's
writer did not change, and a result of yours that goes through it is right
without any work.

**When meshmaster.dk says it:** only for a read a person asked of one row of the
Configuration tab, and only of a repeater whose firmware and board it holds from
an earlier read. The nightly read, *Read the configuration* and a repeater's
first read never say it. The library does not check that: it obeys `false` on
any list, the default one included.

**What does not move: the price.** `configReadTransactions` and
`jobTransactions` (`agent/Airtime.h`) still count the two lines for every read,
and the server's lease is still for all of them, whatever `facts` says — the
contract's own word, so that the two ends price a read the same whether or not
the agent knows the member. A read with `facts: false` is therefore priced two
exchanges above what it spends, and its result reports the `transactions` it
really made. A wake `Budget` that fits a read of one key at three lines fits it
at one.

**For your `IMesh`: nothing.** Fewer calls of `sendCli`, and no new one.

The two fixtures are `ClaimedJobConfigReadNoFacts.json` and
`JobResultReportConfigReadNoFacts.json`, and both **wait** (§9.1).

## 4. `IUplink` — meshmaster.dk

`agent/IUplink.h`. Seven calls of [API §3](https://github.com/twinoak/meshmaster.dk/blob/master/spec/API.md#3-agent-api-agentv1),
and five more that have a body here and are asked of nobody who does not want
them, each answering a `Call` record the library's `ServerPolicy` reads. **Every
one of them blocks** until the server answered or the attempt failed; the library
makes one at a time and never from inside another.

What you must put on the wire for all of them:

- `Authorization: Bearer <agentToken>` — the token is **yours** to store and
  yours to wipe. The library never sees it and has no setting for it.
- `X-Agent-Version: <your version>` — a missing header is a 400 that names it.
- `Accept: application/json`, and `Content-Type: application/json` on a POST.
- the body exactly as the library wrote it, bytes unchanged. Do not re-serialise
  it: the fixtures are the contract (§9).
- the reply parsed by the library's own parser — `mm::parseAgentConfig`,
  `mm::parseHeartbeatReply`, `mm::parseClaimResponse`,
  `mm::parseObservationsReply`, `mm::parseExtendReply`,
  `mm::parseProgressReply`, `mm::resultReplySaysJobsWaiting`. Do not write a second
  reader of these shapes.

**The reply buffer is yours**, and `mm::parseClaimResponse` takes a **mutable**
`char*` because it parses the claim in place — that is deliberate, and it is why
a credential never becomes a second string somebody has to wipe. The library
offers no size for these buffers; this board's figures are a reasonable place to
start, and they are: **2 kB** for the config, heartbeat, observations, extend and
progress replies, and **6 kB** for a claim, which is two jobs with their
credentials, paths and timeouts. A reply that does not fit should be cut and the
call reported `ok = false` with a reason, which is what the parser would say
anyway.

**There is no `Retry-After` parser in the library** — a thing worth knowing
before you go looking for one. `Call::retryAfterS` is a count of seconds you
parse yourself, and the rule is simple: the integer form as it stands, and
**0 when the header is absent, unparseable, or an HTTP date**.
`mm::retryAfterMs` turns a 0 into one minute and bounds anything above an hour,
so the date case costs you nothing to not handle. (This board's own parser does
exactly that, in `src/agent/AgentClient.cpp`, and caps at an hour itself.)

| Method | Returns true when | Notes |
|---|---|---|
| `configured() const` | a URL and a token are set, so a call can be made at all | the loop gates every call on it and says *no token* when it is false. Not blocking |
| `link() const` | — | `LinkState { up, connects, drops }`: the loop gates on `up`, reports `connects - 1` as the heartbeat's `wifiReconnects`, and reads `up` for the backoff's *proven link* rule. Not blocking |
| `fetchConfig()` | 200 and the body parsed | `GET /agent/v1/config`, once at startup and again after a new link. Keep the reply: `hasConfig()` and `config()` report it |
| `postHeartbeat(hb, reply&)` | 200 and the body parsed | `POST /agent/v1/heartbeat` with the bytes `writeHeartbeat` made. The reply carries the server time, the budget, the accepted poll interval and `jobsWaiting` — it is the single most important call in the agent, and the only one that carries a clock |
| `postObservations(body, len, accepted&, duplicate&)` | 200 and the body parsed | `POST /agent/v1/observations`. `accepted` is how many the server took; `duplicate` means this batch's client id had been posted before, which is **not** a failure — the ring consumes the batch either way |
| `claimJobs(jobs, max, count&, transactionsLeft, holding, holdingCount)` | 200 and the body parsed | `POST /agent/v1/jobs/claim` with the body `writeClaimRequest(max, …, transactionsLeft, holding, holdingCount)` makes — pass all four straight on and write no member yourself. Parse into the caller's array with `parseClaimResponse`, which parses **in place** and puts the credential in the job's own buffer and nowhere else. `count` may be 0. `transactionsLeft` **below 0 is not stated** — the first claim of a wake, and every claim `loop()` makes. `holding` is what this exit node is running or keeps a result for, and the library fills it for **every** claim: `[]` when it holds nothing, which says *nothing held* where an absent member says *this agent does not say*, and the server hands a lost lease back only on the first (§6). And **leave `lastCall()` saying what really came back** — `reachable` false with `httpStatus` 0 for no reply, `httpStatus` 200 with `ok` false for a 200 whose body did not parse — because that is how a wake tells a lost answer from a refusal (`mm::answerWasLost`) and decides whether to claim once more |
| `postJobResult(jobId, body, len, jobsWaiting&, refusedWith&)` | 200 | `POST /agent/v1/jobs/{id}/result`. A late result is taken all the same and a duplicate `clientId` stores nothing twice, so this is safe to retry — which is what the offline buffer does. Set `jobsWaiting` from the answer's own `jobsWaiting` with **`mm::resultReplySaysJobsWaiting(body, len)`**, so the reply is parsed once, in your client, and the library is handed an answer rather than the bytes; false when the member was not there, and false whenever you return false. A wake claims again on it (§6). And set `refusedWith` to the **status** when the server answered one that is its verdict on this body, which is the third answer of §4.3 |
| `extendLease(jobId, seconds, leaseUntil&)` | 200 | `POST /agent/v1/jobs/{id}/extend` with `{"seconds":N}` (1–1800). A **409 is "you are not the lease holder any more"** and is false. Nothing in the library calls this yet; it is here because the protocol has it and a long job of your own will want it |
| `postUpdateResult(updateId, body, len, notFound&)` | 200 | `POST /agent/v1/updates/{id}/result` with the bytes `writeUpdateResult` made (§6.5). **This one has a body already**, so a consumer that cannot be updated from the server implements nothing and is never asked. A result the server already has is answered 200 too — the first one stands — so it is safe to retry, which the loop does at every heartbeat's turn; `notFound` is the one **404** (an id that is not this exit node's), and it means *stop posting it*, not *it failed* |
| `postSettingsReport(body, len, refused&)` | 200 | `POST /agent/v1/settings/report` with the bytes `writeSettingsReport` made (§6.6). **This one has a body already** too, so a consumer whose settings are its console's implements nothing and is never asked. The newest report is what the server keeps, so it is safe to post again; `refused` is the **400** that names a field it will not store, which means *these bytes will not do*, not *it failed* |
| `postSettingsResult(askId, body, len, notFound&)` | 200 | `POST /agent/v1/settings/{id}/result` with the bytes `writeSettingsResult` made (§6.6). **Defaulted** as the two above. A result the server already has is answered 200 — the first one stands — so it is safe to retry, which the loop does at every heartbeat's turn; `notFound` is the one **404** (an id that is not this exit node's, or is no ask at all) and it means *stop posting it* |
| `postProgress(jobId, body, len)` | 200 | `POST /agent/v1/jobs/{id}/progress` with the bytes `writeProgressReport` made: an intermediate `data` and a note, kept on the job and replaced by the next. Not a result. Also uncalled by the library |
| `hasConfig()`, `config()`, `last()`, `lastCall()`, `limiter()` | — | reads of what you kept. `last()` is the config call's `Outcome` (the console's `server` line); `lastCall()` is the record of the most recent call of any kind; `limiter()` is the client-side 120-a-minute ceiling (§4.2) |

### 4.1 The `Call` record, which is how a failure is read

Every call must leave one behind, and the loop's whole behaviour against a server
that is unwell comes out of three of its fields:

```cpp
struct Call {
  bool reachable;      // a reply arrived, whatever its status. False for DNS, TCP, TLS, a timeout
  bool ok;             // 2xx and the body parsed
  int httpStatus;      // not read when !reachable
  uint32_t retryAfterS;      // the answer's Retry-After in seconds; 0 when it carried none
  int rateLimitRemaining;    // X-RateLimit-Remaining, or -1
  char error[128];     // one sentence for a log line and the console
  uint32_t atEpoch, atMillis;
  const char* via;     // one word for how it went; a **static** string, never a buffer of the call's
};
```

`mm::actionFor(reachable, httpStatus, retryAfterS)` turns that into what the loop
does (`agent/ServerPolicy.h`), and it is worth knowing before you write the
client, because it tells you which headers you must actually parse:

| Answer | Action |
|---|---|
| 2xx | take the reply, reset the backoff |
| **401** | **halt.** The token is revoked or wrong and retrying fixes neither. Nothing is sent again until a person acts; the state survives a sleep |
| 429 | wait exactly its `Retry-After` |
| 502, 503, 504 **with** `Retry-After` | the same: a deploy of meshmaster.dk says how long it will be, and that is believed rather than doubled past |
| another 4xx | discard what was being sent; do not retry it |
| any other 5xx, or no reply at all | back off: 30 s doubling with jitter, to **two minutes** once the link is proven (up, and a time off the network) and ten minutes while it is not |

So the only headers you must read are `Retry-After` (as above) and —
if you want the console line — `X-RateLimit-Remaining`. Everything else is the
status code. Note that `reachable` and `ok` are different questions: a 503 is
`reachable` and not `ok`, and a backoff is earned by both a 5xx *and* a TLS
failure, which is why the policy takes `reachable` as its first argument.

### 4.2 The ceiling on your own side

The server's `agent` policy is 120 requests a minute per token. The library keeps
the same ceiling on this side (`agent/RateLimit.h`) so that a call that would
break it is never made: hold a `RateLimiter`, `take()` before a call, and answer
`limiter()` with it. The ordinary loop never comes near it; a bug that polls in a
tight loop meets it instead of meeting the server's 429.

### 4.3 A result has three answers, not two

`postJobResult` is the one call of this interface whose `false` was ambiguous, and
the ambiguity cost a repeater three hours of readings on 24 November 2026. The
library keeps results until they are taken, oldest first, and the flush stops at
the first post that fails; the server had turned one result away for what it
*said*, and *refused* read exactly like *not reached*, so the same bytes went out
at every wake and everything behind them waited.

So the call answers three things:

| Answer | `return` | `refusedWith` | What the library does |
|---|---|---|---|
| **taken** | `true` | `0` | forgets the result |
| **not reached** | `false` | `0` | keeps it, posts it again, and **stops the flush** — the results behind it are not posted either, because the server has not been reached |
| **refused** | `false` | the **HTTP status** | drops it, counts it (`resultsRefused()`), logs it with the job and the status, marks it in what `jobs` prints — and **goes on to the next kept result** |

**Which statuses are a verdict is the library's to decide, not yours.**
`mm::resultIsTheServersVerdict(status)` is the one function
(`agent/JobEnvelopes.h`): **400, 404, 409, 410, 413** and **422** are — the
envelope or the job type's own contract, no such job, a `clientId` that belongs to
another job, a body larger than the server will read. **401, 403, 408, 429** and
every **5xx** are **not**: they are about the token, a pause, the clock or the
server, and the result they did not take is posted again when that is seen to. A
status the function does not know is not a verdict either — keeping a result is
what this library has always done, and a result dropped cannot be got back.

It is deliberately **not** `actionFor`'s `ServerAction::Discard` (§4.1), which is
the same list *and 403*: that question is *retry this call now, or back off?*, and
an exit node its owner paused should do neither. This one is *is this body
finished?*, and a pause is no answer about a body.

Your implementation has the status already — it is `Call::httpStatus` — so this is
one line:

```cpp
bool MyUplink::postJobResult(long long jobId, const char* body, size_t len, bool& jobsWaiting, int& refusedWith) {
  jobsWaiting = false;
  refusedWith = 0;
  // … the POST …
  if (!call.ok) {
    if (call.reachable && mm::resultIsTheServersVerdict(call.httpStatus)) refusedWith = call.httpStatus;
    return false;
  }
  jobsWaiting = mm::resultReplySaysJobsWaiting(reply, replyLen);
  return true;
}
```

An uplink that leaves `refusedWith` 0 always behaves exactly as this interface did
before pile 1.22 — including holding every result behind the one the server will
not take.

## 5. `IPlatform` and `IClock` — seven primitives and a wall clock

`agent/IPlatform.h`. This is everything the portable files used to take from
Arduino and the ESP-IDF directly, and nothing more.

| Method | Contract |
|---|---|
| `millis()` | Milliseconds since boot, monotonic, wrapping every 49.7 days. Every comparison in the library is a signed difference, so the wrap is handled — but it must not jump backwards *within* a boot. After a deep sleep it may start again at zero; that is what `WakeState` exists for (§6), and why `restore()` is told how long the sleep was rather than being left to guess |
| `delayMs(ms)` | Yield for at least this long. Called with 1 in the idle loop between pumps, and with longer waits nowhere. On a host fake this *is* the passage of time |
| `random()` | Thirty-two random bits: a result's `clientId`, the backoff's jitter, a batch's id. It does not have to be cryptographic; it does have to differ between two units that booted together |
| `clock()` | The wall clock, below. Called on every heartbeat, every result and every lease check |
| `freeHeap()`, `minFreeHeap()` | What is free now and the least that ever was. Reported, never decided on |
| `rebootForHealth(why)` | Restart the board on purpose, having noted why. **Does not return** — it is `[[noreturn]]`. Called by `loop()` after twelve consecutive unanswered calls over ninety minutes *with the link up*, because a TLS stack that has failed that long against a live link will not recover by being asked again. In one-wake mode it is **never called**: the report says `rebootWanted` and the reason, and your supervisor decides. A `wake()`-only firmware may implement this as a hard fault handler, or as an abort it never expects |
| `selfReboots()` | How many times this firmware has restarted itself that way since the last power cut: the heartbeat's `reboots` counter. Keep it where a restart does not clear it (RTC memory on an ESP32) |

`IClock`, reached as `platform.clock()`:

| Method | Contract |
|---|---|
| `hasTime()` | False while nothing has set the clock. Then `now()` is 0 and **no lease has run out** — a job is not refused for want of a clock |
| `now()` | UNIX seconds, 0 while `!hasTime()` |
| `fromNetwork()` | The time came off the network (SNTP, or the server's own) rather than being kept across a reset. With the link up, that is what proves the link, which lowers the backoff ceiling to two minutes. **It is also what `clock.sync` asks before it sets a repeater's clock, and what a result's pair of clocks asks before it is reported** (task p1.39-108): while it is false a `clock.sync` is `failed` with nothing sent, as with no time at all, because MeshCore's `time` refuses to go backwards and a repeater set ahead from an unchecked clock cannot be set back by the same line. So do not leave it false for a kept time the network has since confirmed: this board counts a kept time found within five seconds of the server's as the server's from then on |
| `sourceName()` | One word for a job's log: `"sntp"`, `"server"`, `"rtc"`, `"none"`. A `clock.sync` writes it beside the value it set, and beside its reason when it set nothing |
| `takeServerTime(serverEpoch, difference&)` | Offered the server's time by every config reply, heartbeat reply and claim. Return true when you took it; `difference` is server minus local *before* any change, for the log. A time that already came off the network should win over it — that is this board's rule and a sensible one |

**The log is the third seam of this header and is not a method.** `mm::logf`
(`agent/Log.h`) is the one entry point every file uses; it formats the line —
level letter, `[HH:MM:SS]` once the clock is known and `[+123s]` before that, CR
LF, truncation at 288 bytes — and hands it to the sink you set:

```cpp
mm::logBegin(&epochNowOrZero, &uptimeMs);   // two function pointers
mm::logSetSink(&myLogSink);                 // void(const char* line, size_t len)
mm::logSetLevel(mm::LogLevel::Info);
```

With no sink set a line is formatted and **dropped**: a library owns no port. Set
it before anything logs.

### 5.1 `IRetained` — what outlives a sleep (optional)

`agent/IRetained.h`. A fourth interface, and the only optional one: a device
that drives the loop with `loop()` never needs it, and the Heltec passes none.

A result the server did not *reach*, or one a wake kept for its budget, waits in
the offline buffer — which is RAM. (A result the server **refused** waits for
nothing: it is dropped where it was refused, §4.3.) On a device that deep-sleeps between wakes
the RAM goes with the sleep, so until pile 1.6 the result was lost and its job
stayed leased until the server's lease lapsed; the adverts a wake could not post
went the same way. `WakeState` cannot carry them — ten kilobytes of results
against an RTC memory that is nearly full — so this seam carries them instead,
into whatever you have: a flash region, an NVS blob, a file. The library neither
knows nor includes any of them.

| Method | Contract |
|---|---|
| `capacity()` | The most bytes an image may be. Constant for the life of the store |
| `write(image, len)` | Store `len` bytes as the one image, replacing whatever was there; true when stored whole. A torn write is not yours to detect — the image carries its length and a CRC-32, and a torn one is refused whole at the next read |
| `read(out, cap)` | The image last stored, into `out`: how many bytes were put there, or 0 when the store holds none. Handing back more than the image is long (a whole flash region) is fine; the image says its own length |

**The rule the loop keeps, in one sentence:** *kept results first, oldest first,
then the waiting adverts with the moment each was heard, then the id of the
batch still waiting for an answer, whole or not at all, one write a wake and
none when nothing changed.* What the store cannot hold is
dropped from RAM as well and counted in the two figures the heartbeat already
carries, `resultsDropped` and `observationsDropped`, which the image carries
across the sleep too — so a store that is too small is a number on the exit
node's page, not a silent loss. Results go first because a lost result leaves a
job leased; a lost advert is heard again.

**And an advert nothing can date is dropped the same way** (since `0.3.1`). An
advert is kept with the moment it was heard; a unit whose clock has not got the
time yet — no RTC, no heartbeat answered, which is exactly the wake that keeps
adverts — has no such moment to write: `millis()` dies with the sleep and the
sleep's length is unknown. Those adverts are dropped at the write and counted in
`observationsDropped` rather than written with no time and stamped by the next
`restoreKept()` with the moment of the restore, which is wrong by the whole
outage. `WakeReport::observationsNotKept` counts both kinds and the log line says
which it was. If your unit has an RTC, or takes the server's time before it ever
sleeps, this never happens.

**And the batch still waiting for an answer crosses the sleep with them**
(since `0.7.2`). A batch that has gone out and not been accepted must go out
again *under the id it was built with*, because the server de-duplicates on that
id (`EXIT-NODES` §6). The id and how many of the ring's oldest adverts it holds
used to live in the loop's RAM and nowhere else, so a unit that slept woke with
the adverts and no id, built a new batch of the old ones and the new, and the
server — which had no id it knew — stored every advert a second time. They are in
the image now, as **version 2** of it: after `restoreKept()` the first post
carries that id and those adverts, a server that answers *had it already* costs
the ring exactly them, and what was heard since follows as a new batch under a
new id. `AgentLoop::pendingBatchCount()` and `pendingBatchId()` are the pair, and
the console's `status` prints a `batchid` line while one is waiting.

A batch that is **no longer whole is no longer that batch**, and its id is
forgotten rather than re-used: a batch whose adverts the ring dropped from its
front while it waited, or that the image could not hold every advert of, is
rebuilt as a new batch under a new id. Posting the remainder under the old id
would have the server de-duplicate on it, store nothing, and the board consume
adverts it never saw.

**A version 1 image is still read**, as an image with no batch pending: the
first boot after an update takes what the older firmware kept rather than
refusing it. Any *other* version is refused whole, as ever.

**The image may hold nothing a result does not.** Its layout is written down in
`agent/KeptImage.h` — a 32-byte header, then result bodies exactly as
`postJobResult` would be handed them, then adverts exactly as the ring holds
them, then the 40 bytes of a pending batch's id — and the runner's rule already
keeps every credential out of a result.
`test_loop`'s `TheImageHoldsNothingAResultDoesNot` greps the image's own bytes
for the fixtures' sample passwords after a rotation, a guest login and a `cli`
job. A person with your flash in hand learns what the server would have.

**How large is an image?** `mm::kMaxKeptImageLen` — the largest this library can
write, a full result buffer, a full ring and a pending batch's id, **19 368
bytes** at this version. Size a scratch and a store by that constant rather than
by a sum done by hand: it moves when the library moves, and a buffer of that many
bytes can never itself be the reason something is dropped.

**Wear.** At most one write a wake, and none when the image would be what the
store already holds — in particular none when nothing is kept and the previous
image was already empty. A unit whose wakes post everything writes nothing; one
on a metered plan writes a few images a day. Size a flash region for that.

## 6. The lifecycle

Construct, wire, drive. The objects are yours to own: the library has no globals
of its own and allocates nothing of its own on a heap — its buffers are members
of the two objects below. (It is not heap-free: the reply parsers each hold an
ArduinoJson `JsonDocument`, which allocates while it parses and frees when the
call returns. The largest of them reads a claim, and this board's heap figures
with it are in its `status` command.)

```cpp
MyMesh      mesh;        // : mm::IMesh
MyUplink    uplink;      // : mm::IUplink
MyPlatform  platform;    // : mm::IPlatform  (and a mm::IClock behind clock())

mm::JobRunner jobs;      // tens of kilobytes of buffers: namespace scope, never a local
mm::AgentLoop agent;
mm::HeartbeatIdentity identity;   // kept alive as long as the loop: it is read at every heartbeat
```

`JobRunner` is large on purpose — one scratch area every job shares, rather than
a stack frame: `sizeof(mm::JobRunner)` is 66 kB on a 64-bit host and somewhat
less on a 32-bit target, of which 13 kB is the two claimed jobs and 18 kB the
result's data and body. It must be a namespace-scope or static object; a
neighbour list alone is more than the 8 kB of stack the Arduino loop task has.
`AgentLoop` is 7.6 kB, most of it the 64-entry observation ring.

1. **`mm::logBegin` / `logSetSink`**, before anything else logs.
2. **Fill `identity`** — `agentVersion`, `transport`, `board`, `companionFirmware`
   and the `RadioParameters` the radio is actually programmed with — and refresh
   it whenever one of those changes. The library reads no setting; this struct is
   how it knows what to say about you. `transport` is meshmaster.dk's word for how
   you reach your radio (EXIT-NODES §2): `onboard` is the default and the Heltec's,
   a unit that *is* its repeater says `native`, and the library validates nothing
   — the vocabulary is the server's.
3. **`jobs.begin(mesh, uplink, platform, pump)`.** `pump` is a plain function
   pointer, or null: it is called in every idle loop inside a job, which is where
   all the time is. The Heltec's keeps the console, the display and the watchdog
   alive and calls `agent.heartbeatIfOverdue()` — see below.
4. **`agent.begin(uplink, platform, mesh, jobs, identity)`**, then
   **`agent.setIdentity(publicKeyHex)`** with this unit's own 64 lowercase hex
   characters, or `nullptr` while it has none — it forwards to the runner, which
   is why there is one call and not two. `begin()` is also where the loop hands
   its observation ring to the mesh and the airtime budget to the runner.
5. **The observer in the heartbeat** (optional, §6.1):
   `agent.setHeartbeatObserver(&yours)` if your unit also publishes every packet
   it hears to the community's MQTT brokers. Give none and the heartbeat is the
   heartbeat it always was, byte for byte.
6. **The update in the heartbeat** (optional, §6.5):
   `agent.setUpdateProvider(&yours)` if your unit can be updated from
   meshmaster.dk. Give none and the heartbeat is the heartbeat it always was,
   byte for byte, no ask is read, no claim is ever held and
   `postUpdateResult` is never called.
7. **The settings in the heartbeat** (optional, §6.6):
   `agent.setSettingsProvider(&yours, &store, body, sizeof body)` if your unit's
   settings may be seen and set from its page on meshmaster.dk. Give none and the
   heartbeat is the heartbeat it always was, byte for byte, no member of the reply
   is read and neither settings route is called — and the server never asks such
   a unit for anything, because writing the member is what says it can be asked.
   `store` and `body` are RAM of yours: the library allocates nothing.
8. **Drive it**, one of two ways:
   - **`agent.loop()`** — call it for ever, as often as you like, with the link
     up. It does at most one blocking call per pass, in the .NET agent's order:
     the config call once, the heartbeat every accepted interval, then the
     offline buffer, then the claim, then one observation batch. This is what the
     Heltec does from the Arduino loop. Tell it about a new link with
     `onLinkUp()`, and about a changed token with `reconfigure()` (which also
     forgets a 401).
   - **`agent.wake(intent, budget)`** — one bounded pass, for a device that
     sleeps. Returns a `WakeReport`; then you sleep for
     `report.acceptedIntervalS`, but never less than `report.sleepAtLeastS`,
     and call it again.
9. **Across a sleep**: `const mm::WakeState s = agent.state();` into retained
   storage as bytes before you sleep, and `agent.restore(s, awayMs)` after the
   next boot, before the wake. It is a trivially copyable POD of 76 bytes; every
   duration in it is a *duration* and not a deadline, because `millis()` restarts
   at zero, and `restore()` re-bases them against the clock it finds. It refuses
   a blob of another `version` and changes nothing. What it carries: the backoff
   and how long the present run of failures has lasted, the accepted interval,
   the airtime budget, a 401, and the counters the heartbeat reports.

   **`awayMs` is how long you were away**, between that `state()` and this
   `restore()`, measured on a clock that ran through the sleep — yours, because
   the library's only clock is `millis()` and the sleep kills it. The rule is
   that a duration is re-based against the new clock **after the time away is
   taken off it**: a hold is what is left of `holdForMs` and never less than
   nothing, whether it was a backoff or a Retry-After the server named, because
   either way the server asked for a number of seconds of *real* time; and
   `failingForMs` is longer by it, because the run of failures lasted through the
   sleep as well. Measure it so it is **never more than really passed** — a timer
   wake has slept the interval it asked for, less the timer's own error; a wake
   on something else has no measure and passes nothing — and `restore(s)` with
   one argument still means *no time passed*, which is what a power-on wants and
   is exactly the behaviour this call had before task p1.10-42. Getting it wrong
   the other way is what that task fixed: the sleep used to count for nothing, so
   a unit waking every fifteen minutes spent a 30 s hold five or six seconds at a
   time, sent nothing at any of those wakes (`report.why` is *a wait the server
   asked for is still running*), and was quiet for about ninety minutes after one
   failed call — six hours at an hourly wake, and a whole day at the backoff's
   two-minute ceiling.
10. **What the sleep keeps** (optional, §5.1): `agent.setRetained(&store,
   scratch, sizeof scratch)` once after `begin()`, with a store of yours and a
   scratch the image is built in — the library allocates nothing, so the RAM is
   yours; **`mm::kMaxKeptImageLen`** (19 368 bytes) is the largest image it can
   ever write, and the image is never larger than the smaller of the scratch and
   the store's `capacity()`.
   Then, once a boot and before the first wake, **`agent.restoreKept()`**
   after `restore(s)`: it reads the image back into the offline buffer, the ring
   and the batch that was waiting for an answer, true when one was read. The end of every `wake()` writes the next
   image by itself; `report.keptImageWritten` says whether this wake did, and
   `report.resultsNotKept` / `observationsNotKept` what the store was too small
   for. A torn, short, foreign-version or bad-checksum image is refused whole —
   never half-read — counted in `keptImagesRefused()` (a count the next image
   carries across the sleep as well) and logged with the reason, and the next
   wake writes a fresh image over it.

```cpp
static uint8_t keptScratch[mm::kMaxKeptImageLen];   // yours: the image is built here
MyRetained kept;                          // : mm::IRetained, over a flash region

agent.setRetained(&kept, keptScratch, sizeof keptScratch);
agent.restore(savedState, awayMs);        // the WakeState, and how long the sleep was
agent.restoreKept();                      // the results and the adverts, from the store
const mm::WakeReport r = agent.wake(intent, budget);   // ... and the image is written here
```

**One wake, in detail.**

```cpp
mm::WakeIntent intent;
intent.nextCheckInS = 3600;            // what the heartbeat promises the server (60..86400)
intent.maxTransactionsThisWake = 12;   // and what this wake has the energy for
intent.maxClaimsThisWake = 4;          // how many times it may ask for work; 0 and 1 are once

mm::Budget budget;
budget.wakeSeconds = 240;              // the whole wake; 0 is "no bound"
budget.uplinkSeconds = 60;             // of that, what the server calls together may take
budget.postBytes = 16384;              // every body this wake posts, for a metered plan

const mm::WakeReport r = agent.wake(intent, budget);
```

**A wake's byte and uplink budgets cover every call it makes.** Not only the
loop's — the claim and every result a job posts go through the same ledger
(`agent/UplinkMeter.h`), so `r.bytesPosted` is every byte of body the wake
posted from every step and `r.uplinkMs` is what all its calls took together.
What the budget has no room for is **kept**, never dropped and never posted out
of turn: the oldest result goes first, a result that does not fit waits in the
offline buffer behind the queue, and `r.resultsKept` counts it (*kept: budget*).
That is a bound of yours and not a failure of the server's — nothing backs off
for one, and the next wake posts it with the timestamps it was made with. The
one thing the byte cap does not bound is the config call, the heartbeat and the
claim: their bodies are written inside your `IUplink` and are not countable from
here, though their seconds are counted like any other call's.

The six steps run in this order, each recording its own outcome in the report —
`Skipped`, `Done`, `Failed`, `NoTime` or `NoBudget`: **config** (only when this
uplink has none, which after a deep sleep is once a boot), **heartbeat** (always,
and it is where the clock and the accepted interval come from — a heartbeat that
did not come back stops the wake there), **results** (the offline buffer, oldest
first, with the timestamps they were made with — a result the server refuses is
dropped and the flush goes on, §4.3), **claim** (only when the
heartbeat said work waits; `max` sized from what the transaction cap can hold),
**jobs** (each priced by `mm::transactionsOf` and refused *before* it goes on the
air if it will not fit — unless your mesh answers `answersLocallyFor()` true for
its repeater, which is priced at its reply waits, no gaps and no transactions,
because a job that never touches the channel spends neither), **observations**
(as many batches as the byte cap allows).

**The claim and the jobs run more than once when you let them.** Since `0.7.6`.
A claim takes two jobs at most (`mm::kClaimMax`) because two is the room this
library has at a time, so a wake that is one claim does two jobs an hour at best
however much is queued. Set `intent.maxClaimsThisWake` above 1 and a wake that
has finished what it was handed **asks again** — while all of this holds: the
answer to the last result it posted said `jobsWaiting` (which is what your
`postJobResult` reports, §4); no result of that claim was kept for the budget;
the last claim handed over at least one job; the transaction cap can still hold
a job; there is uplink time left; and it has made fewer than
`maxClaimsThisWake` claims. The number is **yours and is not sent to the
server** — it is the board that knows its battery — and what the server is told
instead is the claim's optional `transactionsLeft`, written in every claim of a
wake after the first and never in the first. `report.claimsMade` is how many
were made, `report.claimsEndedBy` is which of the six ended the asking in a word
or two, and `jobsClaimed`, `jobsRun` and `jobsNotRun` are counted over the whole
wake. Every claim's jobs are priced exactly as the first claim's are. With
`maxClaimsThisWake` 0 or 1 — a caller that says nothing — a wake makes the one
claim it always made, to the call.

**Every claim says what this exit node holds, and a claim that was lost is made
once more.** Since `0.7.6`. The server leases the jobs of a claim **in the moment
it answers**, so a claim whose answer did not come back whole leaves it holding
leases this end knows nothing of — on 21 November 2026 a unit's claim answered
*http 200* without its body and a download with one attempt was failed as *the
exit node took this job and never reported a result*. Two things follow, and both
are the library's: they need nothing of you but the two new parameters of
`claimJobs`.

- **`holding` in every claim**, `loop()`'s and `wake()`'s alike: the ids of the
  results in the offline buffer, oldest first, and `[]` when there are none. A
  job **in hand** is never among them, because this library claims between jobs
  and never during one. `JobRunner::holding(out, cap)` is where the list comes
  from and `mm::kClaimHoldingMax` is its bound, which is the buffer's own
  capacity.
- **One more claim.** A claim whose answer did not come back whole is made once
  more, at once, in the same wake, with the same `max` and the same `holding` —
  *one*, not a loop. A second failure ends the wake's jobs exactly as a failure
  did before, and the pair counts **one** `claimFailures` and not two; a claim
  the server **refused** (a 4xx, a 5xx, a 429) is not asked again, because the
  server spoke. `report.claimsLost` is how many were asked twice. In `loop()` the
  next poll's claim **is** that second claim already, so nothing was added there
  but `holding`.
- **A job handed over twice is run once.** A job whose id this end keeps a result
  for is not run again: the kept result is posted and nothing goes on the air.
  `report.jobsHandedOverAgain` counts them and they are neither `jobsRun` nor
  `jobsNotRun`, because the job was answered the first time it was handed over.
  With `holding` in the claim the server does not hand such a job over at all;
  this is the rail for the server that does.

Three guarantees worth relying on: **no job a claim handed over is ever left
leased and silent** — one the wake has no room for is reported `failed` with
*wake budget* in its log, at no transaction and with nothing sent, and one whose
result the byte cap or the uplink seconds cannot carry is kept in the offline
buffer for the next wake rather than posted past the budget (*offline is normal*:
a late result is still taken, and de-duplicated on the client id it was written
with); **a backoff does not spin**, it comes back as `sleepAtLeastS`; and **the
reboot guard does not fire**, it sets `rebootWanted` and the reason. With a
store (§5.1) the first of those holds **across the sleep** too: a kept result is
in the image, the next boot reads it back, and the wake after it posts it under
the client id it was made with. Without a store the promise holds within one
boot, which is what it was before pile 1.6 and is the documented behaviour of a
board that does not sleep (EXIT-NODES §5).

The transaction cap is the *intent's* `maxTransactionsThisWake` and not a field
of `Budget`, deliberately: it is stated to the server in the heartbeat and
enforced locally against the same arithmetic, and two fields holding one number
can disagree.

**`heartbeatIfOverdue()`** is the one re-entrant call in the library, and it
exists for `loop()`: a claim is run to the end before `loop()` gets its turn
back, and a `config.read` is eleven minutes, so without it the exit node's page
would read *quiet* while the board was working perfectly. Call it from your
`pump` if you drive with `loop()`. It is harmless inside a wake (the wake sends
its own heartbeat first and sets the schedule), and a wake short enough to
matter never reaches it.

**`postWhatWaits()`** is for a restart you are about to ask for on purpose.
Since `0.7.2`. It gives what waits in RAM for the server **one try** each - the
results the offline buffer holds, then one observation batch - and returns what
went out (`AgentLoop::Posted`: `results`, `observations`). Nothing else of the
loop runs in it: no heartbeat, no config call, no claim. A consumer that never
restarts a working board on purpose never needs it; this firmware calls it
before it switches to a new image, because a deliberate restart should cost less
than an accidental one ([`field.md` §9](field.md#9-updating-a-board-that-is-already-in-the-field)).
Whatever is left goes with the RAM, as it does at any restart.

**The console reports** are optional and free: `agent.report(out)`,
`agent.reportErrors(out)`, `jobs.report(out)`, `jobs.reportSessions(out)`, and
`describe(buf, cap)` on either, where `out` is a `mm::TextOut` of yours (one
`write(text, len)`, and `print`/`println`/`printf` come with it). They print what
this firmware's `server`, `errors`, `jobs` and `sessions` commands print.

### 6.1 `IHeartbeatObserver` — the observer in the heartbeat (optional)

Since `0.4.0`. An exit node may also be an **observer**: a MeshCore node that
publishes every packet its radio hears to the MQTT brokers behind the
community's maps — meshview.dk, meshmapper.net —
signed in with a token made from its own key. MeshMaster's part is to *show the
state* of that and to configure none of it
([D-46](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md);
this firmware's [`observer.md`](observer.md) is what an owner reads).

**This library does not know what an observer is.** Not a broker, not a topic,
not a key, not a packet — and it is not going to. What it knows is that the
heartbeat has an `observer` member and that somebody else fills it:

```cpp
class MyObserver : public mm::IHeartbeatObserver {
 public:
  bool describeObserver(mm::HeartbeatObserver& out) override {
    if (!on_) return false;              // not an observer *now*: the member is left out
    slots_[0].slot = 1;                  // 1, 2, … as your own console numbers them
    slots_[0].preset = "meshview";       // nullptr leaves the field out
    slots_[0].host = "wss://mqtt.meshview.dk:443/mqtt";
    slots_[0].state = "connected";       // one of the seven words below
    slots_[0].since = enteredAtEpoch_;   // 0 leaves it out: a unit with no clock yet
    slots_[0].published = published_;
    slots_[0].dropped = dropped_;
    slots_[0].lastError = error_[0] == '\0' ? nullptr : error_;
    out.iata = "AAR";
    out.hasSlots = true;                 // false leaves `slots` out; it is not an empty array
    out.slots = slots_;
    out.slotCount = 1;
    return true;
  }
 private:
  mm::HeartbeatObserverSlot slots_[2];   // yours, and it outlives the call
};

MyObserver observer;
agent.setHeartbeatObserver(&observer);   // or never call it, and nothing changes
```

Five things to know, and then it is done:

- **Nothing is copied.** The strings and the slot array are yours, and they have
  to be valid until the heartbeat has been posted — the same rule
  `HeartbeatIdentity` lives by. Members of your object, as above, is the simple
  way to be right.
- **Absent is a first-class answer.** No provider, or a provider that returns
  `false`, means there is no `observer` member in the body at all — which is
  what a unit whose owner has not turned one on sends, and what a unit whose
  owner has just turned one *off* sends from the next heartbeat. The loop asks
  at every heartbeat, so the answer may change between two of them.
- **The state words are a contract**, spelled in the server's
  `AgentObserverStates` and held to this firmware's `slotStateName` by
  `test/test_connection`: `off`, `waiting-for-wifi`, `waiting-for-clock`,
  `waiting-for-heap`, `connecting`, `connected`, `backing-off`. A word the
  server has not heard of is **kept and shown** rather than refused, and only
  `connected` is counted as connected — so inventing one does not break a
  heartbeat, it quietly changes what the Observer card says.
- **The server's bounds are the server's, and this library enforces none of
  them**: `preset` 32, `host` 64, `state` 32 and `lastError` 120 characters, at
  most six slots, and the whole object under `AgentLimits.Json`. A field over
  its bound is **refused by name while the rest of the heartbeat is still
  taken** — a bad observer object must never take an exit node off the air — so
  a provider that overshoots loses the object and keeps its exit node. Keep your
  own buffers inside those numbers and nothing is ever refused.
- **Size your heartbeat body for it.** `writeHeartbeat` returns 0 rather than
  writing a truncated body, and a heartbeat that does not fit is a unit the
  server reads as offline. Two slots at the bounds above are about 700 bytes on
  top of what your own fields come to; this firmware's buffer is 2 048 bytes
  (`src/agent/AgentClient.cpp`), up from 1 024 at `0.3.1`.

`published` and `dropped` are the record's non-nullable `long`s and are written
whatever they are, zero included. Everything else optional is left out when it
is absent, which is what the records' nulls mean (§9).

**What it must not carry** is the other half of D-46, and it is a rail rather
than a convention: *not a published packet, not a byte of one, not the radio's
numbers for one, and not a count of them per key.* What a slot sent is between
that unit and that broker; the heartbeat carries the slot's state and nothing
else.

The heartbeat's **other** optional member works the same way and is §6.5's: the
`update`, for a unit that can be updated from the server.

### 6.2 `failedAt` — where a failed job failed

Since `0.4.0`, and you get it for nothing: `JobRunner` fills it for every job it
runs and `writeJobResult` writes it. It exists because **`unreachable` was two
different things** — a login nobody answered, which on stock firmware is also a
wrong password, and a request lost at every try after a login that *was* answered — and
the page that tells an owner *the stored guest password is probably wrong* must
say it for the first alone.

`JobReport::failedAt` is one of three values, and `JobRunner` chooses by the
step the job **ended** at:

| | What it means |
|---|---|
| `mm::kFailedAtLogin` (`"login"`) | no login was answered: silence to the password at each of its three tries (two until unreleased, task p1.38-105), or a refusal, or a login answered below the class the job needed |
| `mm::kFailedAtRequest` (`"request"`) | a login was answered — fresh or a reused session — and the request or the CLI line after it was not |
| `nullptr` | the field is left out |

It is **absent** in three cases, each of them deliberate: an `ok` result (the
field is the one member `JobResultReport.json` never carries, which is why
`JobResultReportFailed.json` is a file of its own); a `CredentialClass::None`
job, because a `trace` logs in to nobody and has no step to name; and a job that
put **nothing on the air** — a type your mesh declines, a lease that had already
run out, a wake with no room for it — because naming a login that never went out
would point an owner at a password on the strength of a packet nobody sent.
`test/test_runner`'s `failedAt` suite has one case per credential class.

The server reads a result without the field exactly as it read every result
before this, so nothing of yours has to change. **If you write a `JobReport`
yourself** rather than letting `JobRunner` do it — the `IJobExtension` path
writes its own `data` but not its own envelope, so this is only for a consumer
that bypasses the runner — set it by the same rule, and leave it `nullptr`
sooner than guess.

### 6.3 `loggedInAs` — a read a guest login served

Also for nothing, and for one case only. A login is judged against the class it
was for the moment the reply comes back (§3.4): a reply that grants less than the
class needs is the refusal it is, the job is `unauthorized` at the login, and
the session is cached at the class it can carry. **For two job types that threw
away a reading the firmware would have given**, and since
meshmaster.dk's task p4.30-180 it no longer does:

> when a login at class **`acl`** is answered **below `read-only`** — which on
> stock firmware is *guest* and nothing else — and the type is one a guest login
> serves **whole**, the job runs on the session it was given, and the result is
> `ok` with the data and the tier on `JobReport::loggedInAs`.

The two types are `status` and `neighbours`, which is what `handleRequest` says:
the status request's line is commented *guests can also access this now* and
checks no permission at all, and the neighbour request checks none either.
`mm::servedWholeAtGuest(type)` and `mm::guestIsEnough(type, class, role)`
(`agent/JobEnvelopes.h`) are the predicates, and they are
`JobTypes.ServedWholeAtGuest` and `GuestIsEnough.Covers` of
`MeshMaster.Contracts` — the server and both agents read one rule, so what one
runs and another reads cannot drift.

**Everything else is judged exactly as it was.** `telemetry` is *not* served
whole at guest — `perm_mask` is forced to `0x00` for a guest sender, so the reply
is the base channels and none of the sensors — and a `get` is admin's; both end
at the login with `writeLoginBelowClassResult` as their data, as before. So does
every class but `acl`: an admin login answered at guest is a wrong admin
password, not a missing entry.

**The login is still the evidence it was**, which is the point of the field: an
`acl` login answered at guest says the ACL entry this exit node's key was granted
is gone or demoted, and the server moves the association **exactly** as it moves
it for the `unauthorized` carrying the same tier — the data is stored as any
`ok`'s is, and the job's page says what the login was. So the field is written
for a job that ran *below* its class, for a job whose **blank login at admin**
was answered below admin (§3.11, unreleased), and for nothing else: `nullptr` —
absent on
the wire — means the login did what the job asked for, which is every other
result and every result from an exit node built before this.

Two things follow for a consumer, and neither needs a line of your code:

- **The session is kept at what it can carry.** `SessionStore::put` stores such a
  login at `guest`, and `get` hands it out only to a job of a class it satisfies
  — so the `telemetry` grouped with the read logs in afresh and is refused on its
  own merits, and a later `acl`-class job is never handed the guest session.
  `test_airtime`'s `Sessions` suite is the rule; a grouped pair costs **two**
  logins where a pair at the class it asked for costs one, and that is the price
  of keeping the reading.
- **The envelope grew a member.** `JobResultReportAtGuest.json` is the fixture
  (`loggedInAs` last, after `failedAt`), the way `JobResultReportFailed.json` is
  for `failedAt`. If you write a `JobReport` yourself, the rule above is the
  whole of it: one of `guest`, `read-only`, `read-write`, `admin`, and `nullptr`
  sooner than a guess — a word outside the four is a 400 on the result.

### 6.4 `repeaterClockS` and `agentClockS` — the clock a login showed

Also for nothing, and from `0.7.1`. **A login reply begins with four bytes of the
repeater's own clock** — `getRTCClock()->getCurrentTimeUnique()` in
`handleLoginReq` — and this library has always read them, as `MeshReply::tag`,
and always thrown them away: a login is awaited with tag `0` for exactly that
reason (§3.6). They are the cheapest reading there is of what time a repeater
thinks it is — **no request, no airtime, at every class a login is made at** —
and a repeater with no battery-backed clock starts again from an old date after a
power loss, which makes its adverts look like replays until somebody sets it.

> every job that made a **login of its own** and was **answered** reports that
> number and this board's own time at the same moment, as
> `JobReport::repeaterClockS` and `JobReport::agentClockS`.

**Two numbers and no arithmetic by you**: the server subtracts one from the other
and stores the difference as a metric per repeater (meshmaster.dk's task
p4.37-210). They go **together or not at all** — one of them alone is a `400` on
`repeaterClockS` — which is what the single `JobReport::hasClock` is for, and each
is a `uint32_t`, exactly the range four bytes hold and the range the server
accepts.

**Whichever login it was**, because the one place they are kept is the wait a
login reply ends (`JobRunner::noteRepeaterClock`, called only from
`awaitLoginReply`): the job's own login, the blank reachability probe after the
first of its tries (§3.5), the one after *no reply on a reused session*, and the
`discover`'s. Where a job made more than one, **the last answered login wins** —
the freshest reading, and the login the job went on to run on.

They are **absent** in three cases, and your mesh decides two of them:

| | Why |
|---|---|
| the job made no login of its own | a reused session, a `trace`, a job nothing was sent for: nothing asked the repeater what time it is, and the previous job's reading is not this job's |
| `answersLocally()` is true | the door at your end answered the login itself (§3.5), so the four bytes are no repeater's clock |
| `IClock::hasTime()` is false | there is no second number to put beside the first, and half the pair is a `400` |

Absent is also every result of every exit node built before this, which the
server reads exactly as it read them. The outcome does not matter: a login that
was answered said what time the repeater thought it was, and a request lost after
it does not unsay it — so an `unreachable` that failed at the request carries the
pair, exactly as `loggedInAs` is carried whatever the outcome.

The job's log says the **difference** in words, because a bench reads the log;
that sentence is no part of the result. **If you write a `JobReport` yourself**,
set `hasClock` or leave it, and never fill one number without the other.
`JobResultReportWithClock.json` is the fixture, the two members last of all,
after `loggedInAs`.

**And the level that answer carried, beside them** (unreleased, task p1.37-104;
meshmaster.dk's task p4.66-301). The ninth byte of the same login reply is
MeshCore's `FIRMWARE_VER_LEVEL` — the number §3.8's first row weighs a console
line's prefix against — and this library has read it since meshmaster.dk's task
p4.30-181 and until now kept it to itself. So the server could keep no level for a
pair, and the claim of §3.11 could
carry none: a claim can only say what a result once said.

> every job that made a **login of its own** and was **answered** reports the
> level that answer carried, as `JobReport::firmwareLevel` with
> `JobReport::hasFirmwareLevel` beside it.

It rides **in the same place** the clock pair does — the reading of a login's
answer — and is **not held to it**: a reply may carry one and not the other, so
there is a flag of its own and no shared one. The three absences are the clock's
first and third plus one more that is this member's alone:

| | Why |
|---|---|
| the job made no login of its own | a reused session, a `trace`, a job nothing was sent for — including a job the claim marked `login: none`, whose level came from the claim and is the server's own reading handed back, not an answer this job read (§3.11) |
| the login was not answered | silence says nothing about a firmware |
| the answer carried **no level** | the **legacy** repeater's reply, which is the two letters `OK` and nothing else (`login-success-legacy.hex`): no permission byte, no blob, no level. It is the only shape of it — a reply is zero-padded to the cipher block, so a reply of the nine bytes less the last one arrives long enough to read and is read as a level of **0**, which is a repeater that has said it reflects no prefix |

`IClock::hasTime()` is **not** among them: a level is one number and needs no
second one beside it. A job through the local door (§3.5) reports what the door's
own answer carried, which is the same reading the library already weighs that
job's console lines against.

Absent is also every result of every exit node built before this, which the
server reads exactly as it read them, and the outcome does not matter — an
`unreachable` that failed at the request carries the level its login gave, as it
carries the clock. **If you write a `JobReport` yourself**, set
`hasFirmwareLevel` only for a login of that job's own that came back with the
byte; a level you were told by somebody else is not a reading.
`JobResultReportFirmwareLevel.json` is the fixture, the member
last of all, after `air`.

### 6.5 `IUpdateProvider` — the update in the heartbeat, and the ask in its reply (optional)

Since `0.8.0`. A person on meshmaster.dk may press *Update* for one exit node and
one release. It is **not a job** — a job belongs to a repeater and this is about
the exit node itself — so the server asks in the reply to that exit node's
heartbeat, in every reply from the moment it was pressed until the result is
recorded; the unit does whatever its own update means, and posts **one** result.

**This library does not know what an update is.** Not a slot, not a release, not
a signature, not a trial — and it is not going to. What it knows is that the
heartbeat has an `update` member, that the reply may carry an ask, that there is a
route to post a result to, and that somebody else does all of it:

```cpp
class MyUpdates : public mm::IUpdateProvider {
 public:
  bool describeUpdate(mm::HeartbeatUpdate& out) override {
    if (!canBeUpdated_) return false;      // no member at all: a build that takes no update
    out.table = tableWord_;                // your own vocabulary; the server keeps a word it
    out.hasAsk = inHand_;                  //   has not heard of
    out.id = id_;                          // only while an ask is in hand
    out.step = step_;                      //   - the newest step of its journal
    return true;
  }
  void onUpdateAsk(const mm::UpdateAsk& ask) override { keepItForLater(ask); }
  void onHeartbeatAnswered(const mm::HeartbeatUpdate& posted) override { … }
  bool resultToPost(long long& id, const char*& body, size_t& len) override { … }
  void onResultPosted(long long id, bool taken, bool notFound) override { … }
  bool holdsJobs() const override { return inHand_; }
};

MyUpdates updates;
agent.setUpdateProvider(&updates);         // or never call it, and nothing changes
```

Six things to know, and then it is done:

- **Absent is a first-class answer.** No provider, or a provider that returns
  `false`, means there is no `update` member in the body at all, no ask is read,
  no claim is ever held and `postUpdateResult` is never called. That is what the
  Walter sends — it updates itself by a job of its own — and what this firmware
  sends when it was built with no release key, because then nothing could be
  signed in a way it believes.
- **Nothing is copied.** `table` and `step` are yours and must be valid until the
  heartbeat has been posted, as `HeartbeatIdentity`'s strings are. So are the
  result's bytes, until `onResultPosted` has been called.
- **`onUpdateAsk` is called from inside the heartbeat**, which on some consumers
  happens inside a running job (`heartbeatIfOverdue`). Keep the ask and act on it
  from your own loop: a provider that writes flash or restarts the board inside
  that call restarts it in the middle of a job. This firmware keeps it and takes
  it one pass later, which is also what makes *a job that was running when the ask
  came is finished first* true for nothing.
- **The loop decides nothing about what is new.** Every ask a reply carries is
  handed over, the same `id` included, because only you know what you have in
  hand. The server asks in every reply until it has a result.
- **`onHeartbeatAnswered` hands back the member that went out**, and only when one
  did and the call was answered `2xx`. That is how *the new firmware has reached
  the server over TLS with its token* can be a condition of a trial without this
  library knowing there is a trial: you wrote `step`, so you know what was proved.
- **`holdsJobs()` holds the claim and nothing else.** The `claimDue_` the server
  asked for is not cleared while you hold it, so the claim is made as soon as you
  let go; the heartbeat, the offline buffer and the observation batch all go out
  meanwhile, because a unit in the middle of an update is still an exit node.

**The result's bytes** are `mm::writeUpdateResult` (`agent/Envelopes.h`), and its
journal comes through one more small interface, `mm::UpdateJournal`, rather than
an array: forty entries of a step and a note at the contract's bounds are four
kilobytes of structs, and a unit that keeps them as one text should not have to
build them. The two strings it hands back are **borrowed** — the writer writes
each entry before it asks for the next — so one buffer of your own is enough.
`writeUpdateResult` returns 0 rather than a half-written body, and the caller's
answer to that is to drop the oldest journal entries and ask again.

The words — `committed`, `rolledBack`, `refused`, `stuck`, and a refusal's
`inProgress`, `table`, `current`, `fetch` or `check` — are meshmaster.dk's and
this library writes them as it is given them: the vocabulary lives at the two ends
of the protocol, and a copy of it here would be a third that could drift.

### 6.6 `ISettingsProvider` — the settings in the heartbeat, the ask in its reply (optional)

Since `0.7.9`. A person on meshmaster.dk may see an exit node's settings on its
page and change one, and the console still works: a `set` typed on a cable and an
ask from the page are the same store, and whichever came last is what the unit
runs. meshmaster.dk's
[D-56](https://github.com/twinoak/meshmaster.dk/blob/master/spec/DECISIONS.md) is
the decision and its `docs/dev/exit-node-settings.md` is the whole contract.

**It is not a job**, for the update's own reason — a job belongs to a repeater and
this is about the exit node itself — so it travels in the heartbeat and in the
reply to it, and the two things the unit sends back have a route each.

**This library does not know what a setting is.** Not a key, not a kind, not a
value, not a bound, and not whether a value is good. What it knows is that the
heartbeat has a `settings` member, that the reply may want a report or carry an
ask, that there are two routes to post to, and that somebody else does all of it:

```cpp
class MySettings : public mm::ISettingsProvider {
 public:
  bool describeSettings(mm::HeartbeatSettings& out) override {
    if (!canBeSetFromTheServer_) return false;  // no member at all, and never asked
    out.revision = revision_;        // yours, opaque, and it moves when your table would
    out.hasAsk = inHand_;            //   read differently - a counter, a hash, a time
    out.id = id_;                    // only while an ask is in hand
    return true;
  }
  void onSettingsReply(const mm::SettingsReply& reply) override {
    if (reply.report) reportWanted_ = true;
    if (reply.hasAsk) keepItForLater(reply.ask);   // the keys are gone when this returns
  }
  bool reportToPost(mm::SettingsReport& out) override {
    if (!reportWanted_) return false;
    out.revision = revision_;
    out.keys = &myTable_;            // a mm::SettingsKeys of yours; the loop writes the bytes
    return true;
  }
  void onReportPosted(bool taken, bool refused) override { … }
  bool resultToPost(long long& id, mm::SettingsResult& out) override { … }
  void onSettingsResultPosted(long long id, bool taken, bool notFound) override { … }
};

MySettings settings;
mm::SettingsAskKeys askStore;        // ~2.3 kB, yours; namespace scope, never a local
static char settingsBody[8192];      // where a report and a result are written
agent.setSettingsProvider(&settings, &askStore, settingsBody, sizeof settingsBody);
// or never call it, and nothing changes
```

The body need not be a buffer of its own. The library writes a report or a result
into it and posts it inside **one** pass of its settings step, with no call of its
own in between, and it keeps no pointer into it afterwards — so a buffer your
uplink already has for something that is never live at the same time will do. The
Heltec hands it the one buffer its own `AgentClient` reads a reply into
(`mm::AgentClient::callScratch()`, task p1.32-93), which is 7 168 bytes it does not
hold twice. The ask store above is the one that **must** be yours and must outlive
the loop.

Eight things to know, and then it is done:

- **Absent is a first-class answer, and here it is also a lock.** No provider, or
  a provider that returns `false`, means there is no `settings` member in the body
  at all — and the server's own rule is that an exit node which writes no member
  is **never asked and is asked for no report**. So a unit that implements none of
  this cannot be set from the server even by a person who tries.
- **Nothing is copied.** `revision` is yours and must be valid until the heartbeat
  has been posted, as `HeartbeatIdentity`'s strings are. So is every string a key
  of your table hands back, until the next `at()` call.
- **The provider owns no JSON.** You enumerate a table — one
  `mm::SettingDescription` at a time through `mm::SettingsKeys` — and the loop
  writes the bytes with `mm::writeSettingsReport`; the result is a struct of four
  strings and `mm::writeSettingsResult` writes that. The one buffer both go into
  is the one you handed over, and **`mm::kMaxSettingsReportLen` (16 384) is the
  most the server will store**: size it from the largest report your own table can
  come to, and know that the per-field bounds alone would allow a report four
  times that — which no server takes.
- **A secret is write-only.** Your report says whether a secret is **set** and
  never its value, at any revision. The value of one comes to you once, in an
  ask, and the library keeps it nowhere: the store is wiped the moment
  `onSettingsReply` returns, so there is no buffer of the library's that outlives
  the call. Keep it the same way — in no log line, no kept result and no kept
  image.
- **An ask is all of its keys or none.** Check every key before you store any, and
  let one key you refuse refuse the whole ask with that key's own reason, which is
  what a `refused` result with a `key` and a `reason` says. **An ask that arrives
  with `truncated` set is larger than this library can carry** (48 keys, and 2 kB
  of names and values together) and is one to refuse whole for the same reason: the
  keys you can see are not the ask.
- **A key whose value is absent is *unset it***: run on that key's fallback again.
  `mm::SettingsAskKeys::value(i)` is `nullptr` for such a key, which is how a null
  member reaches this end.
- **`onSettingsReply` is called from inside the heartbeat**, which on some
  consumers happens inside a running job (`heartbeatIfOverdue`). Keep the ask and
  act on it from your own loop, as you would an update's.
- **The loop decides nothing about what is new.** Every member a reply carries is
  handed over, the same ask `id` included, because only you know what you have in
  hand; the server carries the ask in every reply until it has a result. One post
  goes out per heartbeat's turn, the **result before the report** — the server
  gives an ask an hour to be answered and asks for a report at every heartbeat
  until one comes — and in a `wake()` the step is bounded by the same byte cap and
  the same uplink seconds as every other, so a report that will not fit is kept
  for the next wake (`report.settings`).

The words — `text`, `secret`, `integer`, `decimal`, `onOff`, `choice` for a kind,
`on` / `off` for an on/off value, `applied` / `refused` for an outcome — are
meshmaster.dk's and this library writes them as it is given them: the vocabulary
lives at the two ends of the protocol, and a copy of it here would be a third that
could drift. Nothing is bounded here either; the bounds are
`docs/dev/exit-node-settings.md`'s, and a field over one has the server refuse the
report by name while the exit node stays on the air.

### 6.7 `IConsoleProvider` — what your console would print, asked for (optional)

Since `0.7.15`. A person on meshmaster.dk may ask an exit node **what its console
would print for one line**, and read the answer on its page. It is not a console:
the unit offers the list of lines it answers, the server may only ask for one of
them, and nothing is parsed from the server at all.

**It is not a job**, for the update's and the settings' own reason, so it travels
in the heartbeat and in the reply to it, and the answer has a route of its own.

**This library does not know what a command is.** Not a name, not what one
prints, not what is safe to run. What it knows is that the heartbeat has a
`console` member, that the reply may carry an ask, that there is a result to post,
and that somebody else does all of it:

```cpp
class MyConsole : public mm::IConsoleProvider {
 public:
  bool describeConsole(mm::HeartbeatConsole& out) override {
    out.commands = kLines;          // yours, valid until the heartbeat has been posted
    out.commandCount = kLineCount;  // at most mm::kMaxConsoleCommands (24)
    return true;                    // false, or no provider: no member, and never asked
  }
  void onConsoleAsk(const mm::ConsoleAsk& ask) override {
    keepItForLater(ask);            // id and command; run it from your own loop
  }
  bool resultToPost(long long& id, const char*& body, size_t& len) override {
    if (!resultWaits_) return false;
    id = askId_;                    // the ask's own id
    body = body_;                   // mm::writeConsoleResult wrote these bytes
    len = bodyLen_;                 //   into a buffer of yours
    return true;
  }
  void onConsoleResultPosted(long long id, bool taken, bool notFound, bool refused) override {
    if (taken || notFound || refused) resultWaits_ = false;  // only a call that did
  }                                                         //   not go through goes again
};

MyConsole console;
agent.setConsoleProvider(&console);
// or never call it, and nothing changes
```

Unlike the settings, **the body is yours and the library never writes it**: you
call `mm::writeConsoleResult(result, buffer, cap)` with the output you captured,
the time it ran and whether you had more than you sent, and hand the bytes over.
That is because the bytes have to survive from the moment a command ran until the
server takes them — which is a later pass of the loop and several calls away — so
a buffer the uplink lends you for the length of one call will not do for them. A
buffer like that is exactly what the **capture** should be, though: the Heltec
runs the command into `mm::AgentClient::callScratch()` from its own loop, where no
call is in flight, and keeps only the finished result (5 120 bytes) of its own.

Six things to know, and then it is done:

- **Absent is a first-class answer, and here it is also a lock.** No provider, or
  a provider that returns `false`, means there is no `console` member in the body
  at all — and the server's own rule is that an exit node which writes no member
  is **never asked**. A unit that implements none of this cannot be asked anything
  even by a person who tries. An empty list is the same answer said out loud.
- **Nothing is copied.** `commands` and the strings in it must be valid until the
  heartbeat has been posted, as `HeartbeatIdentity`'s strings are. The `command`
  of an ask, on the other hand, is a buffer of the reply's and is **yours to keep**
  — copy it before `onConsoleAsk` returns.
- **The ask is checked for shape and nothing else.** A `console` whose ask has no
  `id`, no `command`, an empty command, one over `mm::kMaxConsoleCommandLen` (32)
  or one holding a control character is **dropped with the rest of the reply still
  taken**, and a line says so: nothing that could not be shown in a log line
  reaches your provider. Whether the command is one of yours is yours to say — match
  it against your own list, whole.
- **`onConsoleAsk` is called from inside the heartbeat**, which on some consumers
  happens inside a running job. Keep the ask and run it from your own loop, as you
  would an update's — and not while a job is on the air, or you are reading
  counters that are moving under you.
- **The same `id` is never run twice.** The server carries the ask in every reply
  until it has a result, so you will be handed it again; keep the result you wrote
  and offer that one instead. One post goes out per heartbeat's turn.
- **Three answers end it and one does not.** 200 taken, 404 the server does not
  know the ask, 400 it will not store the result as it stands — each of those is an
  *answer*, earns no backoff and counts no failure, and the result is finished.
  Anything else is a call that did not go through, and the same bytes go again at
  the next heartbeat's turn.

The bound on the output is the server's: **8 192 bytes**, and a unit may send
less, saying so with `cut`. `mm::kMaxConsoleOutputLen` is that figure. What a
restart, if your list has one, must do is answer first and restart when the post
was taken — a 404 restarts nothing.

### 6.8 `ILogFollower` — your log, followed from the page (optional)

Since `0.7.15`. A person on meshmaster.dk may **follow an exit node's log**: the
lines the unit is printing arrive on its page while they watch. It lives inside
the console's own member (§6.7), so a consumer that gives no `IConsoleProvider`
writes no `console` at all and is never followed.

**This library reads no log line.** It does not know what a line is, where your
log is kept, how much of it you hold or what you lost. It carries three things
between you and the server and decides none of them — whether this build can
follow its log at all, what every reply said about somebody watching, and the
posts:

```cpp
class MyLog : public mm::ILogFollower {
 public:
  bool canFollowLog() override { return true; }   // the heartbeat's `console.log`
  void onFollowLog(bool following) override {
    following_ = following;                       // every answered heartbeat says so
  }
  bool logToPost(const char*& body, size_t& len) override {
    if (!following_) return false;                // nobody watching: nothing goes out
    body = body_;                                 // mm::writeConsoleLog wrote these
    len = len_;                                   //   bytes, out of your own ring
    return true;
  }
  void onLogPosted(bool taken, bool notFollowing, bool refused) override {
    if (taken) moveTheCursorOn();                 // 200: those lines arrived
    if (notFollowing) following_ = false;         // 409: nobody is watching any more
    if (refused) dropThemAndCountThemLost();      // 400: over a bound, named
  }                                               // none of the three: the same lines again
};

MyLog log;
agent.setLogFollower(&log);
// or never call it, and nothing changes
```

Five things to know:

- **The body is yours**, as the console's result is. `mm::writeConsoleLog(log,
  buffer, cap)` writes `mm::ConsoleLog{at, run, first, lost, text, textLen}` and
  returns 0 when it does not fit, which is what tells you to send fewer lines.
  Unlike a result, this body only has to survive **one call**, so the buffer the
  uplink lends you for the length of a call is the right place for it — the Heltec
  writes it in the tail of `mm::AgentClient::callScratch()` and keeps not one byte
  of its own.
- **`run`, `first` and `lost` are the stream's.** `run` is a 32-bit number you
  draw once at the start, so a reboot cannot be read as the same stream going on;
  `first` is the number of the post's first line counted from 1 since the start;
  `lost` is how many lines were overwritten before they could be sent, since the
  last post the server took. The text is whole lines, oldest first, at most
  `mm::kMaxConsoleLogTextLen` (8 192) bytes and fewer if you like.
- **At most `mm::kLogPostsPerHeartbeat` (4) posts follow one answered heartbeat**,
  one per pass, and they take their turn **after a claimed job's work** — a person
  watching a log can wait a pass and a job cannot. `logToPost` returning false ends
  the heartbeat's run of them, and so does any answer but 200.
- **Nothing is logged here, at any level.** A line written per post would be a
  line to post, and a unit at debug would follow its own following for ever. Not
  one line of the loop's is written for a post of any outcome; the two a person
  wants — *they stopped getting through*, *they are getting through again* — are
  yours to write once each, from `onLogPosted`, because you are the half that
  knows which of the two it is. If your own uplink logs a line per call, silence
  it for this one route.
- **Following starts at the oldest line you still hold** and a reply that stops
  saying `follow` ends it: forget where you had got to, because the next follow
  begins at the oldest line again.

## 7. `IJobExtension` — your own job types

`agent/IJobExtension.h`. A claimed job whose `type` is none of the fourteen is
offered to the extension you set (`jobs.setExtension(&ext)`) **before** it is
answered `unsupported`, and the heartbeat advertises your types after the
fourteen — which matters, because the server routes a type only to an agent that
advertised it. At most `kMaxExtensionTypes` (8).

```cpp
class MyJobs : public mm::IJobExtension {
  int typeCount() const override { return 1; }
  const char* type(int) const override { return "unit.telemetry"; }  // a static string
  bool run(const mm::ClaimedJob& job, mm::JobContext& ctx, mm::ResultWriter& out) override;
};
```

**The runner still does everything around the job**: the claim and the lease
check, the pacing against the airtime budget, the result envelope, its log, the
post, the offline buffer if the post failed, and wiping the credential when the
job ends. What is yours is the exchange and the verdict.

`JobContext` lends you, for the length of one job: `mesh()` with the job already
begun on it (the peer set, the server's path in place), `platform()`, `spend()` —
**call it before every send**: it waits for the airtime budget, counts one
transaction, and returns false when the lease ran out first, after which nothing
more may go on the air — `replyWaitMs()`, the wait to use for this job's path,
and `log(line)`, one line into the job's log, which is the result's `log`. Never
a password.

`ResultWriter` takes `data(json, len)` — the result's `data` object as JSON you
wrote, false when it does not fit — and `outcome(o)`, one of `ok`, `failed`,
`unreachable`, `unauthorized`, `unsupported`, `timeout`. Return `true` from
`run()` when you ran the job and set an outcome; return `false` to decline it,
and the runner reports `unsupported` as if you were not there.

You get no session: a login is your own business, through `IMesh`. Note also
that `canRun()`'s class rules are the fourteen's and are **skipped** for a job
offered to the extension — the type is yours, so the rules about which class may
run it are yours too.

**`JobContext` lends you no uplink**, deliberately: a job type of yours that
wants to post progress or ask for a longer lease calls your own `IUplink`
directly — you built that object, and `job.id` is right there in the claim. The
airtime gate is for the *radio*, so `spend()` is not what you call before a
server call, and the library will neither make those calls for you nor stop you
from making them. A long job — a firmware download in ranges across several
wakes — is exactly what `postProgress` and `extendLease` are in the interface
for.

### 7.1 What you cannot do from behind these interfaces

Two limits, stated plainly because each one is easier to find here than in a
test that fails for an unrelated-looking reason. Neither is a decision anybody
defends; each is what the one consumer this library has had did not need yet,
and the line that would change it is short:

- **You cannot change what one of the fourteen does.** Those handlers are the
  library's: their requests, their order, their retries, their result shapes and
  their rails. `IJobExtension` adds a fifteenth type; it does not replace a
  first. A different job type, through the extension, is the way.
- **You cannot report a drop that happened before the ring.** The heartbeat's
  `observationsDropped` is `ObservationRing::dropped()` — what *the ring* dropped
  when it was full, since `v0.3.0` what the kept image could not hold and since
  `0.3.1` what no clock could date (§5.1), each of which is also a drop of the
  ring's. Adverts your radio or your link lost before they reached `push()` have
  nowhere to go in the envelope.

Three limits that stood here at `v0.2.0` are gone at `v0.3.0`, and this is where
a reader of the older page finds out: you **can** say what your transport is
(`HeartbeatIdentity::transport`, §6 step 2), you **can** advertise fewer than the
fourteen and have the runner answer `unsupported` for a type your mesh cannot
carry (`IMesh::supports`, §3.2 — asked at the heartbeat and before the job, so
nothing is sent for it), and `MeshReply` no longer asks you for `viaPath` and
`snr` (§3.1). The fourth of the older list — all of them always advertised — was
the same limit as the second, seen from the heartbeat.

## 8. The rails you inherit, and must keep

These are this repository's promises — `README.md`'s *Rails that hold in every
task* — and a consumer of the library inherits all six. Each has a test here;
your half of each needs one of yours.

| The rail | What the library does, and the test that holds it here | Your half |
|---|---|---|
| **Nothing the mesh says is logged as text** | The library has no way to see a frame it did not ask for: the only way in is `reply()` after an `await*`, and nothing it logs carries a reply body — `Credential.ThePasswordIsNeverInTheJobsPrintableFields` and `RunnerTest.APasswordSetSendsTheLineOnceAndRecordsNoValueAnywhere`, which greps every captured log line and the whole result body for the value. A repeater's CLI reply *to our own command* is a job's result and is carried on purpose; the mesh's own chat is not | **The dropping is the mesh implementation's.** On this board `AgentMesh::onRecvPacket` counts a chat frame and releases it before anything is decrypted, and the only trace of it that travels is the `overheard` counter (`LoopTest.TheHeartbeatsBodyIsTheContractsShapeAndThisBoardsIdentity`). Yours must do the same and must not print one either |
| **A password is in RAM for the job and gone** | The claim is parsed in place and the credential lands in the job's own fixed buffer and nowhere else; it is wiped when the claim ends, whatever happened. `Credential.ThePasswordIsHeldInAFixedBufferAndWipedToZeros`, `Credential.TheRunnerWipesTheCredentialAfterEveryJob`, `Credential.NoModuleThePasswordPassesThroughNamesTheStoreOrAFileSystem` (a grep of every module it passes through for an NVS or file-system API), and `RunnerTest.TheCredentialBytesAreZeroAfterTheJob`, which reads the bytes back through the pointer the fake server was handed | Your `sendLogin` must wipe the plaintext as soon as the packet is encrypted and **keep no copy** — not in a link buffer, not in a retry cache, not in a log. At most 15 bytes of it are ever sent; a stored password longer than that is a lock-out, which the library says in a log line and reports `unreachable` |
| **One send per command** | A write is sent once, whatever comes back: an apply's commands in order with strictly increasing sender timestamps, stopped at the first refusal or silence, and a CLI line never retried. **Where the rail ends** (unreleased, task p1.21-71): it is a rail about **commands** — a line or a request that *changes* a repeater, where a second send is a second change. A **way back** ([§3.9](#39-the-way-back-and-how-a-reply-came-home)) is not one: it changes nothing but where that repeater addresses its replies, and told twice it is the same way back. So the library tells one before a job's first direct login and once more when a reply came home flooded, and that is not the rail broken but the rail's edge. **And a line the contract says may be repeated is not one either** (unreleased, task p1.36-102): `mm::cliLineMayBeRepeated` is that reading, and what it names is the lines running twice leaves the repeater as running once does - so a job the server marks `login: none` sends one of those three times, where a line that *changes* something still goes once whatever comes back. **Read against three tries in every job** (unreleased, task p1.38-105): a job that logs in now sends a **login**, a **request** and a console line that **only asks** or is one of the two adverts up to three times, where it was two, two and — for a `cli`, an advert or a clock — one. None of those is a command in this rail's sense: a login and a request change nothing, a line that only asks changes nothing, and an advert sent again is the advert that was asked for. **The rail is not loosened by it**: in a job that logs in a `set`, a `time` and a `setperm` go **once**, as does every line the table does not name, which is `mm::cliLineWritesAValue` and `RunnerTest.ASetAfterAnAnsweredLoginIsStillSentOnce` beside the three tests below, all of them unedited. A job the server marks `login: none` (§3.11, unreleased) tells one before its **first** send for the same reason — it makes no login, so no login can carry one — and under the same limit: still at most two a job, nothing awaited and nothing retried. What still holds of it there: nothing **awaits** a way back, nothing **retries** it on a silence, and it is at most two a job. `RunnerTest.ACliLineIsSentOnceAndNeverRetried`, `RunnerTest.AConfigApplySendsEachCommandOnceAndReadsBackWhatItTouched`, and `RunnerTest.OneSendPerCommandTheMinimumGapAndThePerMinuteCapAreHeldByTheClock`, which reads every send out of the fake with the clock's time against it | **The library's pacing assumes your mesh sends exactly what it was asked, once.** A transport that retries a datagram by itself turns one `set` into two changes. If your link has a retry, it must be a retry of the *link* frame and not of the mesh packet |
| **TLS is verified** | **The library cannot check this and does not try.** It has no socket. `test_tls_policy` greps this whole tree — `src/`, `test/`, `tools/`, `docs/`, `lib/`, the workflows, `platformio.ini` and `README.md` — for every way of skipping certificate verification, and the pinned root is held to ISRG Root X1 (`TlsPolicy.NothingInTheTreeSkipsCertificateVerification`, `TlsPolicy.ThePinnedRootIsIsrgRootX1`) | Your `IUplink` verifies the chain, against a root you ship. Write the same grep over your own tree; it is twenty lines and it is the only thing standing between a field unit and a man in the middle |
| **Path hashes are two bytes or more, never one** | The library never chooses a width for a flood — it passes through the width the claim carried — and since task p1.34-98 a way home of **one-byte** hashes is kept as evidence, reported, and told to no repeater: the way out reversed goes instead and the job's log says why (`RunnerTest.AFloodedReplyOfOneByteHashesEarnsTheWayOutReversedAndTheLogSaysWhy`). It refuses a three-byte path for a trace before a packet is built (`Trace.ThePathHashSizesATracePacketCanCarryAreThePowersOfTwo`, `RunnerTest.ATraceAlongThreeByteHashesIsUnsupportedAtNoTransaction`). The one width it does choose is **a trace to a direct neighbour**, where no hop was learned, and that one is **the board's own**: it asks `floodPathHashSize()` and uses the answer, which defaults to two bytes (`RunnerTest.ATraceToADirectNeighbourGoesAtTheBoardsWidth`, `Seams.TheMeshTellsTheLibraryTheWidthItFloodsAt`) | Every flood **your** mesh originates uses two-byte path hashes or wider (`AgentMesh::kFloodPathHashSize` is this board's), and `floodPathHashSize()` answers that same number. One-byte hashes let two repeaters that share a first byte both repeat a direct packet; the first bench showed a five-hop path of them, and job 20005 a trace hop that three repeaters could have sent (D-33) |
| **The contract is the .NET agent's** | Every envelope is held byte for byte against `MeshMaster.Contracts`' own fixtures — `test_contract_fixtures`, `test_envelopes`, `test_job_results`, `test_config_read`, `test_claim`. There is one dialect and a second one is a bug however well it works | Post the bytes the library wrote, unchanged (§4) |

## 9. The fixtures are the wire contract

Two sets, both copied and **never edited here**:

- [`tests/fixtures/contracts/`](../tests/fixtures/contracts/README.md) — the
  agent API's envelopes, generated by `MeshMaster.Contracts`' own round-trip
  tests in `twinoak/meshmaster.dk` and copied byte for byte.
  `MANIFEST.txt` names the commit they came from, with a sha256 and a size per
  file; at `v0.7.21` it is **`9282960`**, 141 files, which pile 1.39 reached from
  `d1fe99b` (109) in **one step that added thirty-two files and changed no
  existing file's bytes** (p1.39-106): the twenty-five that had waited in
  `contracts-ahead/` (§9.1), each the same bytes as the one that waited, and seven
  this library reads and writes nothing of or needs no new code for (§9.1). At
  `v0.7.9` it was **`d1fe99b`**, 109 files, which pile 1.25 reached from
  `v0.7.8`'s `28daabd` (95) in **one step that added fourteen files and changed no
  existing file's bytes** (p1.25-77): the settings' nine (§6.6), the four of
  meshmaster.dk's task p4.47-253 that had waited in `contracts-ahead/` since pile
  1.20 — the same bytes as the lines that waited — and a refused noise-scope
  result this firmware does not write. At `v0.7.1` it was **`461469e`**, 79 files, which pile 1.11 reached from
  `v0.7.0`'s `299df66` (78) in **one step that added one file and changed no
  existing file's bytes**: `JobResultReportWithClock.json`, the result envelope
  with the two members a login's reply pays for (p1.11-53, §6.4). At `v0.7.0` it
  was **`299df66`**, 78 files, which pile 1.10 reached from
  `v0.6.0`'s `42e4d45` (77) in two steps, neither of which takes a member away:
  **`cd872a7`** with the task that kept the owner-info reply whole (p1.10-45),
  which added `JobResultReportAtGuest.json` and put `nodeName` and `ownerInfo`
  into `StatusResult.json` and `JobResultReport.json`; and **`299df66`** with the
  task that takes this board's own key off a repeater (p1.10-50), which added no
  file and changed three — `JobTimeouts.json`, `ClaimedJob.json` and
  `ClaimResponse.json` now say `perHopMs: 8000` and `loginMs: 16000`, which is a
  **wait** and not a shape (`CHANGELOG.md`'s `v0.7.0`). At `v0.5.0` and `v0.6.0`
  alike that commit was **`42e4d45`**, 77 files (nothing of the wire moved in
  pile 1.9), and `v0.5.0`'s own bump from
  `v0.4.0`'s `67c2a4c` (75 files) **added two files and changed no existing
  file's bytes** — `AgentFlood.json` and `AgentHeartbeatFlood.json`, the
  heartbeat's `flood` object (`CHANGELOG.md`'s `v0.5.0`, and `floodScope()` in
  §3.2). `v0.4.0`'s own bump from `v0.3.0`'s `79b1e9c` (69 files) added six the
  same way — the `observer` object and `failedAt` (§6.1, §6.2), a sample of
  a unit whose radio has no identity yet, and the server's transport words as a
  list. The bump a consumer has to read twice is still `v0.3.0`'s, because the
  **dialect** moved with that one (§10, and
  `CHANGELOG.md`'s `v0.3.0`): meshmaster.dk writes its envelopes with .NET's
  relaxed JSON encoder now, so `+`, `>`, `&`, `'`, the backtick and every
  assigned character outside ASCII are **themselves** where they used to be
  `\uXXXX`. `agent/JsonWriter.h` writes that rule and
  `test/test_json_escaping` holds it clause by clause against `JsonEscaping.json`,
  a fixture that exists for exactly that: one string with a character per clause.
  A second writer of these envelopes is held to the same file. **The commit has
  not moved at `0.3.1`**, and neither has any fixture's bytes; what moved is
  clause 8, which the rule states for .NET's own input — a UTF-16 string, whose
  only ill-formed value is a lone surrogate — and which a writer reading **bytes**
  has to state more widely: an overlong form, a surrogate encoded as a character,
  a code point above U+10FFFF and the lead bytes F5–FF are ill-formed UTF-8, and
  each maximal subpart of such a sequence is one `\uFFFD` (Unicode 3.9, and what
  .NET makes of the same bytes). If your writer copies a character's source bytes
  through, do this: a document that is not UTF-8 is one System.Text.Json refuses,
  and a result the server refuses is retried at the head of your ordered queue.
- [`tests/fixtures/companion/`](../tests/fixtures/companion/README.md) — 46
  transcribed MeshCore frames, which is what `agent/ReplyCodec.h` is held to.
  **It has a manifest and a commit of its own** (at `v0.5.0`, `v0.6.0` and
  `v0.7.0` alike, still `f518ebd`): the two
  sets move for different reasons — the envelopes when the agent API changes, the
  frames when MeshCore does — and `tools/sync-fixtures.ps1 -Set contracts` or
  `-Set companion` moves one without the other.

A consumer that posts to the same server is bound by the same contract, and the
honest way to stay bound is the one this repository uses: run the same bytes
through the same writers and compare with the fixture. `test_envelopes`,
`test_job_results` and `test_claim` are the pattern — and `test/support/Fixtures.h`
is a reader for both sets, including `followsShapeOf`, which holds one object's
members against a fixture's *in the fixture's order*.

Syncing is one command, and it is a sync in one direction only:

```powershell
.\tools\sync-fixtures.ps1 -Commit master          # bring both sets across at that commit
.\tools\sync-fixtures.ps1 -Verify                 # what CI runs: the manifest against the files
```

A fixture sync is the moment the dialect moved, so it belongs in your upstream
watch (§10). If a fixture and a real server disagree, the server is the
reference and the fix starts in `twinoak/meshmaster.dk` — never in a local
edit here.

### 9.1 A fixture that waits

[`tests/fixtures/contracts-ahead/`](../tests/fixtures/contracts-ahead/README.md)
is a **third** directory and it is not a copy. The two repositories' piles run at
the same time, so a task here can need an envelope that meshmaster.dk has not put
on its `master` yet; rather than wait, the task writes the file from the one line
it carries, into that directory. The sync does not touch it, `MANIFEST.txt` does
not list it, and a test holds it to those bytes exactly
(`test_contract_fixtures`'s `WaitingFixtures`). When the other side lands,
`tools/sync-fixtures.ps1 -Commit master` brings the real file, the two **must be
the same bytes**, the tests are pointed at the copied tree and the waiting file
goes. The copied tree is the contract; this one is a promissory note, and a
difference between them is a wire the two ends do not agree on, found before a
release rather than after.

**Two wait there today**, task p1.39-107's (§3.12):
`ClaimedJobConfigReadNoFacts.json`, a claim of a `config.read` whose payload is
`{"keys":["name"],"facts":false}`, and `JobResultReportConfigReadNoFacts.json`,
the report of its result, which says no `firmware` and no `board`. The contract
names the two files and what each holds and **not their bytes**, so each side
wrote them in its own fixtures' form and the sync that follows meshmaster.dk's
task p4.74-337 is the first comparison; the README there says which bytes were
this side's own choice.

**Thirty-five have waited before them**, and all thirty-five came across as
the bytes that had waited: the neighbours result and the update's five in the
sync of 19 November (below); `0.7.6`'s four — `ClaimRequestLeft.json`,
`JobResultReplyWaiting.json`, `ClaimRequestHolding.json` and
`ClaimRequestHoldingNothing.json`, from meshmaster.dk's task 253 — in task
p1.25-77's sync of 4 December; and **twenty-five in task p1.39-106's sync of 27
December**, at meshmaster.dk's `9282960`: the console's six (§6.7), the followed
log's three (§6.8), the `route.flood` payload, the region load's five (§3.10),
the access list's four and the claim's firmware level (§3.11), the way home's two
and the job's paths' two (§3.9), and the result's firmware level (§6.4). Each was
compared with the copied file before the waiting one was deleted, and the
fixtures they extend are unchanged to the byte, because every member is left out
when there is nothing to say.
[`tests/fixtures/contracts-ahead/README.md`](../tests/fixtures/contracts-ahead/README.md)
is the table, set by set.

**Seven more came in that sync and had never waited**, and none asks anything of
the library: `RouteFloodPayloadOwnScope.json` is the `route.flood` payload that
names no scope, `{}`; `CliPayloadCloseRegionLoad.json` is the server's own tick on
a `cli` payload, which it sends to no board; and `FirmwareOfferPayloadBase.json`,
`FirmwareProvisionPayload.json`, `FirmwareProvisionPayloadCheck.json`,
`FirmwareProvisionResult.json` and `FirmwareSlotStateEmpty.json` are the Walter's
own job types (meshmaster.dk's task p4.68-305).

**The settings' nine came in the sync of 4 December** (task p1.25-77, meshmaster.dk's task
p4.52-271) and never waited here at all, because that side landed first:
`HeartbeatSettings.json` and `AgentHeartbeatSettings.json` for the heartbeat's
member, `SettingsReply.json`, `SettingsAsk.json`, `SettingValue.json` and
`HeartbeatReplySettings.json` for the member of its reply, `SettingsReport.json`
with `SettingDescription.json` for the report, and `SettingsResult.json` for the
result (§6.6). Nothing of yours stops compiling for them — they are an addition —
and the four that nest hold their member verbatim, which is the deepest nesting
the copied tree has: a key inside an ask inside a member inside a reply.

**The six below waited** for meshmaster.dk's tasks 239
and 244, the sync of 19 November brought every one of them byte for byte, and
they are ordinary contract fixtures now — read from `tests/fixtures/contracts/`
like all the rest, and listed in `MANIFEST.txt`.

**The neighbours result was the first of them** (task p1.15-56, meshmaster.dk's
task 239). A `neighbours` job reads the list nine to a page, and a
page that goes unanswered after an earlier one came back ends the *reading* and
not the job — the server gets what was heard. So the result carries `total`, the
count the repeater gave in the last page that was read, after the array and
always, 0 beside an empty list:

```json
{"neighbours":[{"prefix":"a1","lastHeardS":42,"snr":7.25}],"total":17}
```

`count` entries and a larger `total` is a list the reading did not finish — a
page lost, or the list cut at `kMaxNeighbours` — and without it nine neighbours
that are the whole list and nine that are where the list stopped are the same
bytes, which cost the server the other eight as *lost* at every short listing.
`mm::writeNeighboursResult` takes the count as its third argument; if you write
that result yourself, this is the one call of this release that stops compiling.

**The update's five were the rest of them** (task p1.15-61, meshmaster.dk's
task 244): `HeartbeatUpdate.json` and `AgentHeartbeatUpdate.json`
for the heartbeat's member, `UpdateAsk.json` and `HeartbeatReplyUpdate.json` for
the ask in its reply, and `UpdateResult.json` for the one result (§6.5). Nothing
of yours stops compiling for them — they are an addition — and the two files that
nest hold their member verbatim, as the copied tree's pairs do.

## 10. Versioning, pinning, and watching this upstream

**A tag `vX.Y.Z` of this repository is the library's version.** There is nothing
published anywhere — not the PlatformIO registry, not `components.espressif.com`
— because a tag is already a pin and a registry entry would be a second thing to
keep in step. `library.json`, `idf_component.yml` and `agent/Version.h` carry the
same number; a release moves them together and `test_library` fails if one of
them moves alone.

**How that tag is made**, because a consumer watching for one should know what it
means: somebody presses *Run workflow* on `release.yml`, and nothing is typed.
The number comes from `VERSION` at the root of this repository, which holds the
**next** release's version and which the three manifests above copy; the release
is cut from `master`'s head with CI green on it, the tag is created by the
release itself, and a pull request the workflow opens and merges then moves all
four to the next patch. A tag pushed by hand starts nothing, and no release is
made from a side branch. [`docs/release.md`](release.md) is the page; the
changelog's top section is headed with the version that is coming, so **at the
tag** the first heading of `CHANGELOG.md` is that release's own. Report both versions from your firmware: yours, and
`AGENT_CORE_VERSION`.

**What a bump may change**, by interface, and what it means for you:

| A release may | Consequence in your tree |
|---|---|
| add, remove or re-signature a method of `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut` | a **compile error**, which is the whole point of them being a contract. A minor version does this; this library does not promise source compatibility across a minor bump before 1.0 |
| move `kMeshReplyDataCap` or `kMeshPathCap` (MeshCore moved) | your `static_assert` fires, or it does not exist and you have an overrun. Write the `static_assert` |
| change what the library *writes* — an envelope, a result shape | the fixtures' manifest commit moves. Nothing of yours stops compiling, and that is the dangerous one |
| change what the library *reads* of a repeater's reply | the companion fixtures move, and the pinned MeshCore tag in `platformio.ini`'s `[meshcore]` with them |
| add a job type, a log line, a console report | nothing; new behaviour behind the same interfaces |
| add a defaulted argument to a method of `AgentLoop` — `restore()`'s `awayMs` (task p1.10-42) | **nothing stops compiling**, and what changed is the meaning of a call you already make: read the changelog's entry and pass the figure if you have it. A device that never sleeps has nothing to do |
| add a method to `IUplink` **with a body** — `postUpdateResult` (task p1.15-61), `postSettingsReport` and `postSettingsResult` (task p1.25-77), `postConsoleResult` (task p1.31-88) and `postConsoleLog` (task p1.31-89) | **nothing stops compiling.** It is the one way a call can be added to that seam without breaking every tree that pins it, and each is only ever called for a consumer that gave the loop the provider or the follower it belongs to (§6.5–§6.8). Override it when you want the call; ignore it and your unit is as it was |
| add an optional heartbeat member behind a provider — the `observer` (§6.1), the `update` (§6.5), the `settings` (§6.6), the `console` (§6.7) — or a **field inside one**, behind a second seam: `console.log` behind `ILogFollower` (§6.8) | **nothing stops compiling**, and the body does not move by a byte until you hand the loop a provider. The fixtures' manifest commit moves, which is the row above |
| **add a member to a struct the library fills for you** - `HeartbeatReply`'s `settings` and the `settingsStore` it is read into (task p1.25-77) | **nothing stops compiling, and no interface moves**: the struct is the library's to size and yours only to declare. It is **48 bytes larger** - 312 to 360, the same on a 64-bit host and on an ESP32 build - so a frame that holds one grows with it: on this firmware's boards those are `AgentLoop::doHeartbeat` (672 bytes) and `mm::parseHeartbeatReply` (928), both well inside the 1 024 its frame rail allows. The keys of an ask are **not** in it: they go in a `mm::SettingsAskKeys` of yours (2 248 bytes), handed over with the provider, so a consumer that gives none pays one pointer. The one field of the struct *you* may fill is `settingsStore`, and the loop fills it for you |
| **widen a bounded field of a struct the library fills, and add a flag beside it** - `OwnerInfoReply::firmware` from 24 to 64 characters and `firmwareCut` (task p1.23-75) | **nothing stops compiling, and no interface moves**: the struct is the library's to size and yours only to declare. Two things move with it. It is **40 characters and one `bool` larger** - 181 bytes to 222 - so a frame or a static that holds one grows with it: on the first consumer it is a local of the status job, whose frame goes from 384 bytes to 416 on both ESP32 builds. And the **status result** it is written into is up to 40 characters longer, so anything of yours that counts a result's bytes needs the room: the library's own figures are `JobRunner::kDataCap` (8 192) and `ResultBuffer::kCapacityBytes` (10 240, task p1.32-93), both unmoved, and the widest status result this library can write is 583 bytes. Size nothing of this by hand: `mm::kMaxFirmwareVersionLen` is the width, and it is the same constant as `mm::kMaxConfigTextLen`, the `ver` reply's - which is the point of the change, because an exit node that read one firmware at two widths told the server two firmwares |
| change `WakeState`'s layout | `WakeState::kVersion` goes up, and `restore()` refuses your stored blob rather than misreading it. You lose a backoff across one sleep, which is the right failure |
| change the kept image's layout (§5.1) | `kKeptImageVersion` goes up. A version this library knows is read — `0.7.2` reads version 1 as an image with no batch pending, so that update costs nothing — and any other is refused whole, counted, and written over by the next wake, which loses what one sleep kept, once, and says so |

**The changelog is [`CHANGELOG.md`](../CHANGELOG.md)** at the root of this
repository, and it is written for exactly this page's reader: one section per
tag, naming any change to the three interfaces, the `MeshReply` constants, the
fixtures' manifest commit and the library's version. It is a deliberate choice
over the GitHub release notes, which are generated by
`.github/workflows/release.yml` and are about flashing a Heltec, and over
`docs/upstream.md`, which moves when MeshCore moves and would make this watch
noisy.

**So a consumer's upstream watch is four things**, and nothing else in this
repository needs watching:

| Watch | Because |
|---|---|
| `CHANGELOG.md` | it says what moved, in these terms |
| `lib/agent-core/include/agent/IMesh.h`, `IUplink.h`, `IPlatform.h` (and `IJobExtension.h`) | they are your code's contract |
| `lib/agent-core/library.json` | the version, and ArduinoJson's exact version — the one dependency you also have to resolve |
| `tests/fixtures/contracts/MANIFEST.txt` | the dialect's commit |

A diff of those between two tags is the whole of what a bump costs you.

## 11. What the first consumer implements

The first consumer is the Walter of a repeater-v2 unit
(`twinoak.meshcore.walter-firmware`): an ESP32-S3 with an LTE-M modem and a
solar panel, whose mesh is a RAK on a serial link and whose platform is the
ESP-IDF. Its phase 4 is three implementations and a wiring, and this is the whole
of it, method by method.

**`IMesh` → one request of `LINK-PROTOCOL.md` §6** (and §7 for one of them). The
link was designed against this list (`SYSTEM.md` S-4), which is why the mapping is
this flat:

| `IMesh` | On the link |
|---|---|
| `setRing(ring)` | **§7 `OBS_PULL`** — the Walter pulls the RAK's advert ring into this one between jobs. Not §6 |
| `counters()` | §6.4 `MESH_COUNTERS`: `rx` ↔ `rx`, `tx` ↔ `client_tx` (one per send; the link's own `tx` counts forwards too, which an exit node on a repeater must not report as its own), `adverts` ↔ `adverts`, `advertsDropped` ↔ `adverts_dropped`. `client_tx` and the runner's transaction count must be **equal, exactly** — that equality is the one-send-per-command rail made checkable, and it is worth an assertion in every scenario |
| `overheard()` | **nothing carries it.** §6.4 has neither an `overheard` figure nor a count by type — the one open gap, in this pile's `FOLLOWUPS.md` for the design repository. One `u32` in §6.4 closes it |
| `loop()` | no request: read the link, dispatch its events |
| `supports(type)` | no request: the Walter answers from what the link carries. §6.2 has no `SEND_TRACE` the UART link can complete for the unit's own radio, so `"trace"` is `false` and the unit never advertises it — which is its p4-02 *local door*, settled this way: `unsupported` at no transaction with nothing sent, not `failed` on the air. Every other type `true` |
| `answersLocally()` | no request: true while the job in progress is for the unit's **own** repeater, the radio on the other end of this link (`LinkMesh::setOwnKey`), which §5.7's CLI and §5.8's `LPP_GET` serve without a packet on the mesh. Then the library paces the job by nothing but its lease and reports no transaction, which is what kept a 34-line `config.read` of that repeater from waiting eleven minutes — and, on 7 November 2026, from resetting the Walter at the first 40 s idle. It is also what makes the login the empty one at every class ([§3.5](#35-what-a-login-carries-and-why-a-local-one-carries-nothing)): `localLogin` answers it at admin whatever it carried, so the unit needs no admin password stored on meshmaster.dk for the radio it *is* |
| `answersLocallyFor(key)` | no request: the same comparison, asked for a key rather than for the job in progress — `own_key_known_ && sameKey(key, own_key_)`, which is exactly what `beginJob` below computes as *local*. It is how a **wake** knows to price such a job at its reply waits - 272 s for that same 34-line read - instead of at 34 × (20 s + 8 s) = 952 s, nearly all of it gaps the job will not wait for, against an exchange bound of 1 200 s |
| `beginJob(key, hashes, hops, hashSize)` | §6.1 `JOB_BEGIN` — `pubkey` 32 bytes from the hex, then a path: `path_mode` 2 with `hash_size`/`hop_count`/`hashes` when the claim carried one, 0 when it did not. The link ends any job in progress first, as this interface requires |
| `endJob()` | §6.1 `JOB_END` |
| `setDirectPath()` / `forgetPath()` | §6.1 `PATH_SET`, `path_mode` 1 / 0 |
| `hasPath()`, `pathHopCount()`, `describePath()` | §6.1 `PATH_GET` — and a reply that came back as a returned path changes it, which is how the Walter reads the route a flood discovered |
| `sendLogin(password, tag&)` | §6.2 `SEND_LOGIN`, `password` 0–15 bytes, blank for the ACL login. `tag` out is 0 |
| `sendRequest(type, data, len, tag&)` | §6.2 `SEND_REQUEST`; `tag` is the timestamp the RAK drew |
| `sendCli(text, sensitive, timestamp&)` | §6.2 `SEND_CLI`, `flags` bit 0 = `sensitive`; the response's `sender_ts` is what `timestamp` receives — **this is why the interface returns it** |
| `sendDiscovery(tag&)` | §6.2 `SEND_DISCOVERY`, always flooded |
| `sendTrace(hashes, bytes, hashSize, tag&)` | §6.2 `SEND_TRACE`, `hash_size` 1, 2, 4 or 8. The link's `ERR_RANGE` for 3 is this interface's `Failed`, and the library refuses a three-byte path before either |
| `awaitReply(tag, timeoutMs, pump)` | §6.2's `timeout_ms` at the send, then §6.3 `EV_MESH_REPLY` with `REPLY_GET` as the fallback for a lost event. **The one shape difference**: the link takes the timeout *at the send* and this interface takes it at the await. Pass a ceiling at the send — the longest the library ever waits, `perHopMs × 4` or `loginMs` — and run the real timer over the event here, dropping a late reply as the next send would. Worth a sentence in §6.2 (same `FOLLOWUPS.md` item) |
| `awaitText(timeoutMs, pump)` | the same, state 4 |
| `reply()` | §6.3's reply record: `kind` ↔ `state` 3 `Response`, 4 `Text`, 5 `Trace` (state 2, timed out, is `None` and a false return from the await), `tag`, `data`/`len` ↔ state 3's `data`, `text` ↔ state 4's `text`, the six `trace*` fields ↔ state 5's. The link carries four things `MeshReply` has no field for since `v0.3.0` — `via_path`, `snr_q4`, `elapsed_ms` and `rssi` — because nothing in the envelope takes them; print them if you want them, and the library times its own round trip |

**`IUplink` → an HTTPS call through the modem**, with `Authorization: Bearer` and
`X-Agent-Version` on every one (§4), and the chain verified against a root the
image ships:

| `IUplink` | The call |
|---|---|
| `fetchConfig()` | `GET /agent/v1/config` → `mm::parseAgentConfig` |
| `postHeartbeat(hb, reply&)` | `POST /agent/v1/heartbeat`, body from `mm::writeHeartbeat` → `mm::parseHeartbeatReply` |
| `postObservations(body, len, …)` | `POST /agent/v1/observations`, body from `mm::writeObservationBatch` → `mm::parseObservationsReply` |
| `claimJobs(jobs, max, count&, left)` | `POST /agent/v1/jobs/claim`, body from `mm::writeClaimRequest` → `mm::parseClaimResponse` |
| `postJobResult(id, body, len, waiting&)` | `POST /agent/v1/jobs/{id}/result`, body from `mm::writeJobResult`; 200 or keep it for later. `waiting` from `mm::resultReplySaysJobsWaiting` over the answer |
| `extendLease(id, seconds, until&)` | `POST /agent/v1/jobs/{id}/extend`, body from `mm::writeExtendRequest` → `mm::parseExtendReply`; 409 is false |
| `postProgress(id, body, len)` | `POST /agent/v1/jobs/{id}/progress`, body from `mm::writeProgressReport` → `mm::parseProgressReply` |
| `postUpdateResult(id, body, len, notFound&)` | `POST /agent/v1/updates/{id}/result`, body from `mm::writeUpdateResult`. **Defaulted**: implement it only with an `IUpdateProvider` (§6.5) |
| `postSettingsReport(body, len, refused&)` | `POST /agent/v1/settings/report`, body from `mm::writeSettingsReport`; `refused` is the 400. **Defaulted**: implement it only with an `ISettingsProvider` (§6.6) |
| `postSettingsResult(id, body, len, notFound&)` | `POST /agent/v1/settings/{id}/result`, body from `mm::writeSettingsResult`. **Defaulted**, as the two above |
| `postConsoleResult(id, body, len, notFound&, refused&)` | `POST /agent/v1/console/{id}/result`, body from `mm::writeConsoleResult`; `notFound` is the 404 and `refused` the 400. **Defaulted**: implement it only with an `IConsoleProvider` (§6.7) |
| `postConsoleLog(body, len, notFollowing&, refused&)` | `POST /agent/v1/console/log`, body from `mm::writeConsoleLog`; `notFollowing` is the 409 and `refused` the 400. **Defaulted**: implement it only with an `ILogFollower` (§6.8) |
| `configured()`, `link()`, `limiter()`, `last()`, `lastCall()` | the modem's own state, a `mm::RateLimiter` of 120 a minute, and the `Call` record of §4.1 |

**`IPlatform` → the ESP-IDF**, and in the Walter's case mostly onto interfaces it
already has (`components/interfaces/`, `components/platform/`):

| `IPlatform` | Its source |
|---|---|
| `millis()` | `esp_timer_get_time() / 1000`, which is `interfaces::Clock::nowMs()` already. It restarts at zero after a deep sleep — that is what `WakeState` is for, and the wake cycle's own measure of the sleep is what `restore()`'s second argument wants |
| `delayMs(ms)` | `vTaskDelay(pdMS_TO_TICKS(ms))`, which is `interfaces::Clock::delayMs()` |
| `random()` | `esp_random()` |
| `clock()` | `interfaces::WallClock` behind `mm::IClock`: `now(WallTime*)` gives the epoch and its source, `fromNetwork()` is source 1 (the cellular network) or 2 (the server), `sourceName()` is that as a word, and `takeServerTime()` is the heartbeat reply offering a time — which for a unit with no RTC fitted is often the first time it has |
| `freeHeap()`, `minFreeHeap()` | `esp_get_free_heap_size()`, `esp_get_minimum_free_heap_size()` |
| `rebootForHealth(why)` | `interfaces::Restart` (`esp_restart()`) — but in one-wake mode this is **never called**; the supervisor reads `report.rebootWanted` instead |
| `selfReboots()` | the health record in retained storage (`interfaces::Retained`, `RetainedSlot::kHealth`), which already counts boots and keeps the last reasons |

**`IRetained` → a flash region of the Walter's own** (§5.1), not a retained
slot: its RTC SLOW memory had 36 bytes free after phase 3 (its report 05, *What
RTC memory costs, again*), and the largest image is `mm::kMaxKeptImageLen`,
19 368 bytes. The three methods
map onto a partition the size of one image or a little more: `capacity()` is the
region's size, `write()` is an erase and a write of the image's bytes, `read()`
is a read of the whole region (the image says its own length and carries its own
CRC-32 — `esp_rom_crc32_le` computes the same one, should the Walter want to
check it itself). An NVS blob does as well at a few writes a day. The scratch is
the Walter's RAM, `mm::kMaxKeptImageLen` bytes at namespace scope; `restoreKept()` goes right after
`restore()` in step 8's set-up, and the write at the end of `wake()` needs
nothing of the Walter's. What the image never holds: the token, a password, a
message — nothing a result does not, and of the batch that is waiting only its
client id, which is a random one of this board's own making.

**And the wiring**: `AgentLoop::wake()` is step 8 of the Walter's `WakeCycle`
(`tasks/phase-3/05-the-wake-cycle.md`, `docs/ARCHITECTURE.md` §10) — the step that
task left as a `Backend` seam with a `NullBackend` behind it, deliberately,
because the server side was three proposals and not a decision. `WakeIntent`
comes from the interval policy of step 5 and the band; `Budget` from what is left
of the wake's seconds and the LTE plan; `WakeState` goes in a retained slot of
its own (76 bytes, inside the 128 a record may be) and comes back before the
wake.

What that mapping does *not* close, on the link's side: `overheard()` and the
awaited-reply timeout, both noted above and both items for the design
repository rather than library changes. Anything else the agent needs that §6
cannot carry is a specification gap for that repository too — the library is not
where it gets worked around. On *this* library's side the open list is §7.1's
two, and the same `FOLLOWUPS.md` holds both.

## 12. Testing yours

[`docs/host.md`](host.md) is the page, and the short version is that you do not
have to write a repeater, a server or a clock: `test/support/` holds all three
behind the same three interfaces — `FakeMesh` (a stock repeater at the MeshCore
pin, every answer cited to a fixture or to a firmware function with its line
range), `FakeUplink` (a scripted meshmaster.dk with faults), `FakePlatform` (a
clock that only moves when the test says, so a wake's bounds are asserted in
milliseconds nobody waited for), and since pile 1.6 `FakeRetained` (a store over
a vector, whose image a test can tear, flip a bit of, or count the writes to).
They are header-only and include nothing but the library, GoogleTest and the
standard library, and they are written to be copied into another tree.

Two things to know before you do: the two fixture directories come in as the
defines `FIXTURES_DIR` and `COMPANION_DIR`, which you point at your own synced
copy; and `FakeMesh` answers as the *in-process* mesh does, so a firmware whose
mesh is a link client has one more layer to fake — the link — with `FakeMesh` on
the far side of it rather than behind `IMesh`. The scenarios still apply; the
object under test changes.

The suite to read first if you write your own JSON is `test/test_json_escaping`
(14 cases: `JsonEscaping.json` byte for byte, then one case per clause of the
escaping rule — §9). After that `test/test_runner` (150 cases: all fourteen job
types, one send per command, the credential wiped, the lease, the offline buffer,
a type the mesh cannot carry) and `test/test_loop` (106: the loop, the heartbeat's
bytes and its `transport`, the advertised list less what the mesh declines, the
backoff, the reboot guard, every wake case, and what a sleep keeps — a sleep
there is the loop and the runner destroyed and built again from the state and
the image).
