# Keeping up with MeshCore

This firmware is built **against** MeshCore, not forked from it. The pin is two
lines of `platformio.ini`:

```ini
[meshcore]
pin = a2921870ce519bc05db29e1a8aa6d717ba19624c
tag = companion-v1.19.0
```

`a2921870` is `companion-v1.19.0`, the commit the field repeater runs (its `repeater-v1.19.0`
is the same commit; *The pin's history* below is where the one before it stays named). MeshCore
moves — a companion release every few weeks — and this page is how this
repository moves with it. Three tiers, and the first one is the common case.

## Why a dependency and not a fork

Because of this page. A fork has to be *merged*, and a merge of an upstream
release touches files that are not ours — and every one of those conflicts is a
question nobody can answer from here. A pin is a line: `pin = <sha>`, and the
only thing that can go wrong is that our own code no longer compiles against
theirs, which is exactly the thing CI can tell us by itself.

The price is that a consumer of the package does not get everything a checkout
of MeshCore's own tree gets, and nine things had to be arranged by hand. They
are the places a bump re-reads:

| What | Where | Why |
|---|---|---|
| the flag block | `platformio.ini`, `[esp32_base]`, `[env:heltec_v3]`, `[env:heltec_v4]` and `[env:thinknode_m7]` | MeshCore's `[arduino_base]`, `[esp32_base]`, `[sensor_base]` and `variants/heltec_v3/platformio.ini`, `variants/heltec_v4/platformio.ini` and `variants/thinknode_m7/platformio.ini` use paths relative to its own root, so they cannot be included from here; they are copied. The M7's block also names four `-I src/helpers/...` directories of upstream's, rewritten against `${meshcore.dir}`, and its `[ThinkNode_M7_ethernet]` section is task p1.28-83's |
| the library versions | `platformio.ini`, `[libs]` | pinned exactly, where upstream uses ranges |
| the CH390 Ethernet library's commit | `platformio.ini`, `[libs].ethernet` | the ThinkNode M7's Ethernet driver is `liamcottle/ESP32-CH390` at the commit **MeshCore** pins for it in `variants/thinknode_m7/platformio.ini`'s `[ThinkNode_M7_ethernet]` - a `lib_deps` line of upstream's, not a registry version, so a bump re-reads that line and moves this one with it. It is the one library here that is not permissive (LGPL-3.0-or-later; `README.md`'s *Licence*) and it is linked into that board's image alone, so a bump that moved it is also a licence to re-read. The five Ethernet pins of the same upstream section are in `[env:thinknode_m7]`'s `build_flags`, and `src/net/EthLink.cpp` configures the driver the way upstream's `CH390EthernetInterface::begin` does (task p1.28-83) |
| `lib/ed25519` | `tools/pio/meshcore_private_libs.py` | MeshCore keeps it as a *private* library of its project, which a package consumer does not get; the sources are compiled straight out of the pinned checkout and the include path is a `-I` in `platformio.ini`. Two things of ours depend on it now: the observer's sign-in token signs with it, and since task p1.15-58 `src/update/Release.cpp` **verifies a release's signature** with its `ed25519_verify` — Ed25519 as in RFC 8032, proven on the RFC's first test vector in `test/test_release_reader` before it is trusted with a release. A bump that moved or changed that function would be caught there |
| rweather/Crypto's `SHA256.cpp`, `Hash.cpp`, `Crypto.cpp` in `[env:native]` | the same script, and `[env:native]`'s `lib_ignore` | since task p1.8-32 a flood scope's transport key and code are SHA-256 and HMAC-SHA256 of **this** library — the one MeshCore hashes with — and the host build needs them, but the library's own `RNG.cpp` includes `<Arduino.h>` and a host has none. So the native environment ignores the library and these three translation units are added to its build; the boards get the whole library from `lib_deps` as before |
| `boards/heltec_v4.json` and `boards/thinknode_m7.json` | `boards/` here, unedited (`boards/README.md`) | PlatformIO reads `boards_dir` before it clones a dependency, so a `board =` cannot name a file inside one. The V3 needs none - its board is PlatformIO's own `esp32-s3-devkitc-1`. A bump re-copies both files and `diff`s them |
| the **UI flavour** of a board with a panel | `src/mesh/ui-flavour/UITask.h` and `tools/pio/meshcore_ui_flavour.py`, named by an `-I` in `[env:heltec_v3]` and `[env:heltec_v4]` | new with `companion-v1.19.0`, which moved MeshCore's four UI flavours out of `examples/companion_radio/ui-*` into `src/helpers/ui/{companion-new,companion-orig,companion-tiny,server}` and made every variant's `target.h` `#include <UITask.h>` and declare `extern UITask ui_task;` under `DISPLAY_CLASS`. One flavour is chosen by an `-I`, and **this firmware chooses none of them**: its screen is `src/ui/Oled.cpp` and no UITask of upstream's was ever in this image, so the header above is an empty class and the object the variant defines is constructed and never used. The script fails the build if anything in MeshCore's own `src/` ever mentions `ui_task` - the day that answer stops being safe - and drops `variants/heltec_v3/ui-companion/target.cpp`, which `build_as_lib.py` hands a consumer beside `ui-other/target.cpp` though the two define the same three globals. The V4's and the M7's variants have no such subdirectories |
| the variant's `pins_arduino.h`, for the Arduino core | `tools/pio/arduino_component.py` | since task p1.9-36 the Arduino core is compiled as an ESP-IDF component, which does not see `platformio.ini`'s `-I`; the script finds `variants/<build.variant>/pins_arduino.h` in the pinned checkout - and, since task p1.28-81, `variants/<MC_VARIANT>/pins_arduino.h` as well, because `thinknode_m7.json` says `"variant": "ELECROW-ThinkNode-M7"` and the directory is `variants/thinknode_m7` (the V4's two names agree; the V3 has no such header and the core's own serves) - and hands it to the core's compile, as the `-I` did before. A bump that renames the variant directory or moves the file is a core compiled with the wrong pins - the script prints which header the core got, and the build log is where to read it |
| the ThinkNode M7's ESP-IDF keys | `sdkconfig.thinknode_m7.defaults`, `CMakeLists.txt`, `tools/check-sdkconfig.py` | `sdkconfig.defaults` is every board's and is the Arduino core's **quad** build of this chip, which is the Heltecs'; the M7's module is octal (`boards/thinknode_m7.json`, `"psram_type": "qio_opi"`), so that board follows the core's **octal** build instead and the file holds every key on which the core's two builds of this chip differ (task p1.30-87; task p1.28-81 moved one of the three and 0.7.11's image for the board could not be provisioned because of the other two). `tools/check-sdkconfig.py` reads both of the core's per-module configurations - `tools/sdk/esp32s3/qio_qspi/include/sdkconfig.h` and `qio_opi/include/sdkconfig.h`, installed with the core - works out the keys they differ on, and refuses one this board neither follows nor excuses in `BOARD_CORE_BUILD`. **So a platform bump that moves either of those two files is read here by the rail itself**, in CI, on every board: a key the core's octal build gains is a red build until it is followed or excused. A bump whose M7 variant moves its pins or its PSRAM mode re-reads this file too |

Everything else — `src/`, `variants/` — the package gives us, and
`build_as_lib.py` in MeshCore's own tree is what selects from it (our
`MC_VARIANT` and `DISPLAY_CLASS` defines drive it; no example of upstream's is
built since task 01, the application is `src/`). Our sources reach MeshCore's
headers through `src/mesh/MeshCoreHeaders.h`, which declares them system
headers so that `-Werror` stays about our code: a bump that adds a header we
use adds it there.

### What of MeshCore this firmware actually uses

One file *includes* it, `src/mesh/AgentMesh.cpp`; three others are **ports** of
bytes of upstream's, cited line by line so that they compile on a host and are
held there by a test (`src/observer/Frame.cpp`, `src/mesh/TransportScope.cpp`
and, since task p1.24-76, `src/observer/Advert.cpp`). A bump re-reads these:

| Ours | MeshCore's | What would break it |
|---|---|---|
| `AgentMesh : mesh::Mesh` | `src/Mesh.h` | a change to the dispatch callbacks' signatures |
| the login | `Mesh::createAnonDatagram` + `PAYLOAD_TYPE_ANON_REQ`, read by `MyMesh::handleLoginReq` (`examples/simple_repeater/MyMesh.cpp:103-165`): a blank password is looked up in the ACL, a password rewrites the key's entry to that password's level. **1.19.0 added a third password and made a shared one transient** (`0b1713f8`, `50b7dd73`, `d6045b57`, #4014 and #3312): `ro_password` logs a key in at `PERM_ACL_READ_ONLY`, a guest or read-only login is marked `shared_login` and never saved, it no longer rewrites a role the access list already holds, and `ClientACL::putClient` answers NULL - so the login is met with silence - when every slot is an admin's or a saved entry's. The agent logs in with the **admin** password and is a saved entry, so none of the three touches it; what moved for us is the reading, in `test/support/FakeMesh.h`'s manifest | the layout of a login request or its reply; the 15-character password cap of `BaseChatMesh::sendLogin` (`src/helpers/BaseChatMesh.cpp:620-639`); which passwords make which role, and whether a login of ours can be refused by a full table |
| a request | `Mesh::createDatagram(PAYLOAD_TYPE_REQ, …)`, read by `MyMesh::handleRequest` (same file, 297-456); `REQ_TYPE_GET_ACCESS_LIST` (345-357) answers admin alone with `{pub_key[6], permissions}` per entry | a `REQ_TYPE_*` code, or the shape of a reply |
| a CLI line | `Mesh::createDatagram(PAYLOAD_TYPE_TXT_MSG, …)` with `TXT_TYPE_CLI_DATA`, read by `MyMesh::onPeerDataRecv` (same file, 830-893): admin only, the sender timestamp must be **above** the last one seen (equal is a retry that runs nothing), and the reply is a `TXT_MSG` of the repeater's own with its own timestamp. **1.19.0 put two tests in front of that** (`e296494d`, and the reply-echo guard of the same release): a text payload that is not valid UTF-8 followed by zero padding is dropped and counted in the new `ERR_EVENT_DIAG1` (`mesh::isValidUtf8TextAndPadding`, `src/helpers/UTF8Helpers.h`), and a text equal to the reply the repeater last sent is ignored as its own echo. It also **split the replay counter in two**: a `PAYLOAD_TYPE_REQ` counts against `last_req_timestamp` and a console line against `last_timestamp`, where 1.18 had one counter for both. Every line this agent sends is printable ASCII, zero-padded by the cipher, and carries a strictly increasing timestamp, so all three let it through | the text type's bits, the replay rule, the 160-byte reply buffer of `CommonCLI::handleCommand`; `setperm` (1377-1398), `get`/`ver`/`board` and `region` (`src/helpers/CommonCLI.cpp:284-363`, `902-1040`) |
| path discovery | the flooded base-telemetry request the companion's `CMD_SEND_PATH_DISCOVERY_REQ` makes (`examples/companion_radio/MyMesh.cpp:1642-1670`), answered as a returned path | the request's bytes, or a firmware that answers it (none has yet) |
| a flood's **scope** (task p1.8-32) | `Mesh::sendFlood(packet, transport_codes, …)` with the codes the companion's `sendFloodScoped` attaches (`examples/companion_radio/MyMesh.cpp:478-486`: code 0 the scope's over the packet, code 1 left 0), the key `TransportKeyStore::getAutoKeyFor` derives (SHA-256 over `#name`, first 16 bytes) and the code `TransportKey::calcTransportCode` computes (HMAC-SHA256 over the payload type and payload, two bytes, 0000 and FFFF reserved) — `src/helpers/TransportKeyStore.cpp`, read by `MyMesh::onRecvPacket` and `allowPacketForward` on the repeater side (`examples/simple_repeater/MyMesh.cpp:562-571`, `684-695`). Since 1.18 (`01f9293b`, #3568) a code of **0 is un-scoped** to a repeater — `RegionMap::findMatch` (`src/helpers/RegionMap.cpp:191`) answers its wildcard for it — which is why the reservation matters: `src/mesh/TransportScope.cpp`'s `reserveTransportCode` turns a 0 into 1, so no scoped flood of ours is forwarded as an unscoped one. The name's characters are `RegionMap::is_name_char`'s and its length `RegionEntry::name`'s `char[31]` (`src/helpers/RegionMap.{h,cpp}`) | any of those four: the two hash steps, the reservation, the name rule, or the `sendFlood` overload. `src/mesh/TransportScope.cpp` is the port and `test/test_flood_scope` holds it against **the pinned source on disk** as well as against the crypto, so a bump that moves one of them is a red test and not a silent change of scope |
| the **way back** (task p1.21-71) | `Mesh::createPathReturn(peer, secret, path, path_len, 0, NULL, 0)` + `sendDirect`, which is byte for byte the reciprocal path return upstream's own clients send for a flood (`src/Mesh.cpp:174-178`). The path is the job's **reversed**, and that order is three readings together: a direct packet is routed by `path[0]` and each hop calls `removeSelfFromPath` on itself (`src/Mesh.cpp:88-105`), a flood appends its hops at the end (`routeRecvPacket`, same file 344-356), and the repeater stores what it is sent with `Packet::copyPath` and answers along it (`MyMesh::onPeerPathRecv`, `examples/simple_repeater/MyMesh.cpp:901-917`; the two reply routes at 724-747 through `mesh::chooseReplyRoute` and at 812-825, and a flooded login forgetting the path at 151-153). The clearing time is `Radio::getEstAirtimeFor` (`src/Dispatcher.h:37`) and the repeater's own delay, `getRNG()->nextInt(0, 5*airtime*direct_tx_delay_factor + 1)` with `direct_tx_delay_factor` **0.3** by default (same file 679-682, 1030) | the path order at either end, `createPathReturn`'s signature, the repeater storing a path from anything but a client's PATH packet, or `d_txdelay`'s default - the time would then be short and the login would race the way back at the first hop, which is a flooded reply and a way back told once more rather than a failure |
| a trace | `Mesh::createTrace` + `sendDirect`, answered in `Mesh::onRecvPacket`'s `PAYLOAD_TYPE_TRACE` arm | the flags byte's meaning (`1 << (flags & 3)`, which task p3.5-42 got wrong once) |
| the replies | `onPeerDataRecv`, `onPeerPathRecv`, `onTraceRecv` | the arguments, or when they are called |
| the parsers | `lib/agent-core/src/ReplyCodec.cpp`, against `RepeaterStats` (`examples/simple_repeater/MyMesh.h:45-61`) and the request handlers above | a field added in the middle of `RepeaterStats` rather than at its end |
| a **regions request** (task p1.8-33) | the login's `createAnonDatagram` with the plaintext `{tag}{ANON_REQ_TYPE_REGIONS}{0x00}` (`0x01`, `examples/simple_repeater/MyMesh.cpp:68`; the `0x00` a zero-length reply path), sent `sendDirect` on an empty path - which is byte for byte `Mesh::sendZeroHop` (`src/Mesh.cpp:717-726`) and carries no transport code. The repeater answers it only on a direct route, through `anon_limiter(4, 180)` (`MyMesh::onAnonDataRecv`, same file 699-728), and `handleAnonRegionsReq` (167-183) writes `{sender_timestamp}{its clock}{names}` with `RegionMap::exportNamesTo(..., REGION_DENY_FLOOD)` (`src/helpers/RegionMap.cpp:319-348`): the regions it floods, comma-separated. `src/observer/Neighbours.cpp` builds the request and reads the reply | the request's two bytes, the direct-only rule, the reply's eight-byte prefix or the names' separator |
| a **node discovery** (task p1.8-33) | `Mesh::createControlData` with `CTL_TYPE_NODE_DISCOVER_REQ` (`0x80`) for repeaters, sent direct on an empty path; a repeater answers `CTL_TYPE_NODE_DISCOVER_RESP` (`0x90`) with `{type|node_type}{snr}{tag}{key}`, zero hop, after a random delay, through `discover_limiter(4, 120)`, only when forwarding is on - and, since 1.18 (`f19733e4`, #3538), **only when it is not a hidden node** (`isHiddenNode()`: both advert intervals 0; `MyMesh::onControlDataRecv`, same file 924-979). For the window the responses are let through `Mesh::onRecvPacket`'s control arm (`src/Mesh.cpp:70-76`) to `AgentMesh::onControlDataRecv` | the two type nibbles, the response's layout, or the control arm's conditions (direct, high bit, no hops) |
| the **receiver's timer** (task p1.18-66) | `Dispatcher::getAGCResetInterval()` (`src/Dispatcher.h:173`: 0 - disabled - unless the application overrides it), the timer in `Dispatcher::loop()` (`src/Dispatcher.cpp:122-136`, armed with `futureMillis(int)` so the interval is **milliseconds**), the radio's own `resetAGC()` (`src/helpers/radiolib/RadioLibWrappers.cpp:74-85`: never mid-receive, and `_noise_floor = 0` until the sampling has converged again), and upstream's companion turning it on from a setting (`examples/companion_radio/MyMesh.h:115`). `src/mesh/Receiver.h` holds the number and `AgentMesh::getAGCResetInterval()` is the one line of ours in it | the hook's name or unit, the `> 0` that means *never*, or a reset that stopped zeroing the floor - `test/test_receiver` holds all four against the pinned source on disk |
| the **MeshCore version this image reports** (task p1.28-85) | `build.sh`'s `FIRMWARE_VERSION_STRING="${FIRMWARE_VERSION}-${COMMIT_HASH}"` (~L130-150): the tag's version part, as `.github/actions/setup-build-environment/action.yml:24-38` takes it, and `git rev-parse --short HEAD`. `src/version.cpp`'s `meshcoreVersion()` composes the same string from `[meshcore].tag` and `[meshcore].pin` — the tag without its `companion-`, a dash, the first seven of the pin — and the observer's status message publishes it as `firmware_version`, so these maps show this board's radio firmware as they show a stock one's | upstream renaming a build (a different separator, a longer or shorter sha, a version taken from somewhere other than the tag): the string would then be spelled one way here and another on the release's own page, and the *Firmware* column would disagree with itself. `test/test_observer` holds the composition to a tag and a pin of its own and to the two defines |
| the **status message's figures** (task p1.8-33) | the radio's `getNoiseFloor()` (`src/helpers/radiolib/RadioLibWrappers.h:65`), the dispatcher's `getTotalAirTime()` and `getReceiveAirTime()` in milliseconds (`src/Dispatcher.h:184-185`), the board's `getBattMilliVolts()` (`variants/heltec_v3/HeltecV3Board.h:53`, `variants/heltec_v4/HeltecV4Board.cpp:43`) | a unit change, or a counter that stops being cumulative |
| the **node's own advert** (task p1.24-76) | the bytes `AdvertDataBuilder::encodeTo` (`src/helpers/AdvertDataHelpers.cpp:4-29`, with the masks and `ADV_TYPE_CHAT` of `AdvertDataHelpers.h:7-17`, the 32 of `MAX_ADVERT_DATA_SIZE` and the name cut by `mesh::validUtf8PrefixLength`, `src/helpers/UTF8Helpers.h`) and `Mesh::createAdvert` (`src/Mesh.cpp:404-438`: the key, the timestamp, the signature over those and the app data) put together, with the header and the `path_len` `Mesh::sendFlood` gives one (`src/Mesh.cpp:637-650`: `setPathHashSizeAndCount(path_hash_size, 0)`, encoded `((sz - 1) << 6) | n` by `Packet.h:83` - so the width is ours and the hop count zero) and the frame `Packet::writeTo` writes (`src/Packet.cpp:51-63`), hashed as `Packet::calculatePacketHash` hashes it (`src/Packet.cpp:41-50`: `path_len` goes into the digest for a TRACE and for nothing else, so the width does not move an advert's hash). `src/observer/Advert.cpp` is the port - the whole of `src/observer/` compiles on a host, and upstream's builder needs `Mesh.h`, a packet pool and Arduino - and the advert is published to the brokers only, never transmitted | the app data's order, a mask's value, the signed message's bytes, the flood header, the `path_len` encoding, or the 32 bytes an advert's app data has: `test/test_observer` reads the bytes back field by field and verifies the signature with MeshCore's own ed25519, so a bump that moved one of them is a red test. The width in that `path_len` is **two bytes** and comes from `mm::kFloodPathHashSize` (task p1.27-80), the number `AgentMesh` floods at: it is this project's choice (meshmaster.dk's D-33) and not upstream's default of one |

`BaseChatMesh` is deliberately **not** used: its contact table, its channels,
its message ACKs and its reciprocal path returns are all paths that put a packet
on the air, and this firmware sends one packet per transaction and nothing else.
The five calls it would have given us are three lines each of the primitives
above, which is what its own `sendLogin`, `sendRequest` and `sendMessage` are
made of.

## Tier one — the weekly pull request (automatic)

[`.github/workflows/upstream.yml`](../.github/workflows/upstream.yml), Monday
mornings and on demand:

1. `tools/upstream-check.ps1` reads `git ls-remote --tags` of
   `meshcore-dev/MeshCore` and compares the newest `companion-vX.Y.Z` with the
   pin. Nothing newer: it says so and stops.
2. Something newer: a branch `upstream/<tag>` that moves the pin, pushed, and a
   pull request **MeshCore \<tag\>** whose body is `git log --oneline
   <old>..<new>` of upstream's tree — what changed, in their words.
3. CI runs on it like any pull request. **Green means the bump compiled and
   every native test still passes.** A person merges it, or nobody does if
   auto-merge is ever turned on for the `meshcore` label.

This workflow runs on **GitHub's runners** (`ubuntu-latest`), like every job of
every workflow here, because this repository is **public**: hosted runners are
free in a public repository, and a self-hosted one would run a fork's pull
request on the Unraid host. The README's *Where CI runs* is the page for that,
and `tools/check-runners.py` — a step of `ci.yml` — is what holds it; the other
twinoak repositories, which are private, do run their CI at home. One thing
follows for anyone editing this workflow: the two files it writes outside its
workspace — the blobless clone of upstream and the pull request's body — go to
`$RUNNER_TEMP` and never to a fixed path in `/tmp`. `$RUNNER_TEMP` is per-job
and emptied when the job starts, so a second run cannot trip over the first's
leftovers on a runner that keeps its disk.

**One click before CI runs.** The pull request is opened by
`github-actions[bot]` with the workflow's own `GITHUB_TOKEN`, and GitHub holds
workflows on such a pull request as *action required* rather than starting them
— its guard against a workflow that sets itself off. So the run waits for
**Approve and run** on the Actions tab (or
`gh api -X POST repos/twinoak/twinoak.meshmaster.exitnode-firmware/actions/runs/<id>/approve`),
and that click is the same click as reading the bump. What would remove it is a
personal access token in a repository secret for `gh pr create` to use instead
of the built-in one; that is Thomas's to decide, and one button a month is
cheaper than a credential to rotate.

Only one bump is open at a time: if `upstream/<tag>` is already on `origin`,
the workflow leaves it alone.

You can ask the same question yourself, at any time:

```powershell
.\tools\upstream-check.ps1                          # against the pin
.\tools\upstream-check.ps1 -Tag companion-v1.16.0   # as if the pin were two tags back
```

And you can rehearse the whole workflow without waiting for upstream: *Run
workflow* with `pin_tag = companion-v1.17.0` pushes a throwaway base branch
pinned at that tag and opens the real pull request on top of it. Close it and
delete both branches afterwards.

## Tier two — a red bump is one command

CI red on such a pull request is the case that needs a session, and there is one
command for it:

```powershell
.\tools\new-sync-task.ps1 -Tag companion-v1.18.0 -Pr 12 -LogUrl <the failing job>
.\tasks\run-all.ps1 -Phase sync
```

It writes `tasks/sync/NN-meshcore-<tag>.md` from
[`tasks/sync/TEMPLATE.md`](../tasks/sync/TEMPLATE.md) — the tag, the pull
request, the failing log, and the standing instructions: read what upstream
changed, re-read every place this firmware cites a MeshCore line at the old pin
(a grep for the old sha finds the ones that say so out loud), bring the code to
the new API, re-run the fixture and frame tests **against the new tag's
source**, refresh the three copied things in the table above, and say in the
report what upstream changed that mattered. The session works on the branch the
workflow already pushed.

**The host fakes are one of the things that re-reading covers.** `test/support/`
holds a stock repeater behind the mesh seam (`FakeMesh.h`), and it is a
*reading* of `examples/simple_repeater/MyMesh.cpp` and
`src/helpers/CommonCLI.cpp` at the pin: the manifest at the top of that file
cites every answer it gives — to a transcribed fixture, or to a function with
its file and its line range — and a test walks the manifest against the pinned
checkout. A bump that moves or renames one of those functions fails that test; a
bump that changes what one of them *answers* does not, and that is the reading
the session has to do. [`docs/host.md`](host.md) is the page.

The template also lists the rails that must survive a bump, because a bump is
exactly when one gets quietly lost: verified TLS, secrets where they are,
nothing overheard logged as text, one send per command, and the contract
fixtures unchanged.

## Tier three — a change to the wire protocol

Rare, and not a firmware change first. If MeshCore changes a **frame** — a
field's width, a member's order, a new reply code — then the server's reading of
it changes too, and the server is the reference:

1. **meshmaster.dk first.** `MeshMaster.MeshCore` and the captures and fixtures
   under `tests/fixtures/companion/` are where the new reading is established
   and tested, and `tests/fixtures/contracts/` is regenerated if an envelope
   moved.
2. **Here second.** `tools/sync-fixtures.ps1 -Commit <that commit>` brings both
   fixture sets across — the envelopes of `tests/fixtures/contracts` and the
   transcribed frames of `tests/fixtures/companion`, which is what
   `lib/agent-core/src/ReplyCodec.cpp` is held to — and the firmware is brought to them.

The order is not negotiable: there is one dialect, it is the .NET agent's, and a
firmware that invents a second one is a bug however well it works. See
[`tests/fixtures/contracts/README.md`](../tests/fixtures/contracts/README.md).

### A fixture that waits

*There first, here second* is the order and it does not bend. What does bend is
the **waiting**: the two repositories' piles run at the same time, so a task here
can be written against an envelope that meshmaster.dk has not put on its `master`
yet. Such a task writes the file from the one line it carries, into
[`tests/fixtures/contracts-ahead/`](../tests/fixtures/contracts-ahead/README.md)
— a directory of its own, which `tools/sync-fixtures.ps1` does not touch and
`MANIFEST.txt` does not list — and `tests/fixtures/contracts/` is not edited and
no sync is run.

**The sync's copy is the one that holds.** When the other side is on its trunk,
`.\tools\sync-fixtures.ps1 -Commit master` brings the real file across and it
**must be the same bytes** as the one that waited; then the tests are pointed at
the copied tree and the waiting file is deleted. It is an item of the pile's
`FOLLOWUPS.md` and it is not optional: a difference is a wire the two ends do not
agree on, and the point of writing the line down twice is to find it before a
release and not after.

**It has happened once.** Six envelopes waited for meshmaster.dk's tasks 239 and
244 — the neighbours result with its count, and the update's five — and the sync
of 19 November brought all six, the same bytes as the lines that had waited. The
tests read them from the copied tree and the waiting directory is empty today;
its README says what to do with the next one.

## Reading the firmware you build against

After a build, the pinned MeshCore is on disk:

```bash
.pio/libdeps/heltec_v3/MeshCore/
```

That checkout — not a memory of it, not a transcription in a task file — is what
a claim about the companion firmware is checked against. `git log`, `git show`
and `grep` all work in it; it is a real clone at the pinned commit.

## The pin's history

The one place the old commits stay named. A row is a bump that landed; *how* says
who read it.

| Tag | Commit | Since | How |
|---|---|---|---|
| `companion-v1.17.1` | `d9296435` | the bootstrap (meshmaster.dk p4.2-65, 2 October 2026) | the commit the field repeater ran; every citation of piles 1 to 1.8 was written against it |
| `companion-v1.18.0` | `81dbae59` | 2 November 2026 (task p1.8-34) | the weekly workflow opened #26 on 19 October and nobody approved its CI; p1.8-34 brought the branch up to `master` over 29–33, read the 266 commits for the companion side (tier three: none found), re-cited every line of ours (138 edits in 36 files, `out/34-recite.py`) and merged it. `repeater-v1.18.0` is the same commit, so the repeater and the exit node build against one MeshCore again |
| `companion-v1.19.0` | `a2921870` | 11 December 2026 (task sync-01) | the weekly workflow opened #95 on 9 December and CI was red twice over: the variants' `target.h` asked for a `UITask.h` no `-I` named, and the branch's `VERSION` had been released while it waited. `tasks/sync/01` answered the first with a UI flavour of its own (*Why a dependency and not a fork* above), merged `master` for the second, re-cited every line of ours against the new tag, and read the login, the console line and the radio wrapper for what 1.19.0 changed under them. `repeater-v1.19.0` is the same commit, as `repeater-v1.18.0` was |

## This repository is an upstream too

Since pile 1.5 the portable half of the agent is a library of its own —
[`lib/agent-core/`](../lib/agent-core/library.json) — and a second firmware
takes it exactly the way this one takes MeshCore: at a commit, as a dependency,
with nothing of its tree edited. The first consumer is the Walter of a
repeater-v2 unit (`twinoak.meshcore.walter-firmware`), whose platform is the
ESP-IDF and whose mesh is a RAK on a serial link, which is why the library
stands on three interfaces and knows nothing of Arduino, WiFi, NVS or MeshCore.

So this page has a mirror image, and it is short.

**What a consumer pins.** A tag `vX.Y.Z` of this repository. **The tag is the
library's version too**: `lib/agent-core/library.json`,
`lib/agent-core/idf_component.yml` and `agent/Version.h`'s
`AGENT_CORE_VERSION` all carry the same number, a release moves them together,
and `test/test_library` fails if one of them moves alone. There is nothing
published anywhere — not the PlatformIO registry, not
`components.espressif.com` — because a tag of a git repository is a pin and a
registry entry is a second thing to keep in step. In PlatformIO that is a
`lib_deps` line; under the ESP-IDF component manager it is a `git` source with
a `path`:

```yaml
dependencies:
  twinoak/agent-core:
    git: https://github.com/twinoak/twinoak.meshmaster.exitnode-firmware.git
    path: lib/agent-core
    version: v0.3.0
```

**And a line like that cannot be fetched**, because this repository is private:
a build-time clone of it needs a credential the machine doing the build has to
be given, and a workflow's own `GITHUB_TOKEN` is not one.
[`docs/library.md`](library.md) §2 is the page for that — the checked copy at a
tag the first consumer took, and the read-only token that is the alternative,
with where such a token may and may not live.

**What a consumer must be told about.** Three things, and a release that
changes one of them says so in [`CHANGELOG.md`](../CHANGELOG.md) — which is
this repository's changelog *for the library*, written in a consumer's terms
(the interfaces, the `MeshReply` constants, the fixtures' manifest commit, the
version) rather than in a person-with-a-board's. A consumer's upstream watch is
that file and the three below; nothing else here needs watching.

That file's **top section is headed with the version this repository names next**
(`VERSION`, and [`docs/release.md`](release.md)), not with *Unreleased*, so a
consumer reading `CHANGELOG.md` **at the tag it pinned** finds that release's own
heading first — which is exactly what the Walter's weekly watch quotes into its
bump pull request.

| What | Where | Why a consumer cares |
|---|---|---|
| the three interfaces | `agent/IMesh.h`, `agent/IUplink.h`, `agent/IPlatform.h` (and `agent/IJobExtension.h`, `agent/TextOut.h`) | they are the consumer's own code: a method added, removed or re-signatured is a compile error in *their* tree, which is the whole point of them being a contract and not a convenience |
| the `MeshReply` constants | `kMeshReplyDataCap` and `kMeshPathCap` in `agent/IMesh.h` | they are MeshCore's `MAX_PACKET_PAYLOAD` and `MAX_PATH_SIZE` at this repository's pin, written as the library's own. A consumer whose mesh is a *different* MeshCore build must hold its own against them the way `src/mesh/AgentMesh.h` does, with a `static_assert` — a reply that does not fit is an overrun and not a truncation |
| the fixtures' manifest commit | `tests/fixtures/contracts/MANIFEST.txt` | the envelopes the library writes are meshmaster.dk's at that commit. A consumer that posts to the same server is bound by the same contract, and a fixture sync here (`tools/sync-fixtures.ps1`) is the moment the dialect moved |

**What a consumer does not get.** This repository's board: `src/` is the
Heltec, and none of it is the library's. A consumer writes its own `IMesh`,
`IUplink` and `IPlatform` — [`docs/library.md`](library.md) is the page that
says how, method by method — and sets `logSetSink` to put a log line wherever
its platform puts one.

**What is not built here.** `lib/agent-core/CMakeLists.txt` and
`lib/agent-core/idf_component.yml` are the library's ESP-IDF face, and there is
no ESP-IDF in this repository's toolchain. CI parses the CMake file and holds
the sources it registers against the ones on disk
(`tools/check-idf-component.cmake`) and compiles the library with an ESP-IDF
consumer's strictness on the host, in both dialects and at both optimisation
levels (`tools/check-library-host.py`, and
[`docs/library.md`](library.md)'s §2 for which five configurations those are);
the first real ESP-IDF build of it is the Walter's, and until that has happened
once, *the component is unverified*.
