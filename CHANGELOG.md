# Changelog

This file is for a **consumer of `lib/agent-core/`** — a second firmware that
pins this repository at a tag ([`docs/library.md`](docs/library.md)). One section
per tag, and each one answers the four questions a pin has to ask:

- did any method of `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`,
  `JobContext`, `ResultWriter` or `TextOut` move? (a compile error in your tree)
- did `kMeshReplyDataCap` or `kMeshPathCap` move? (your `static_assert`)
- did the contract fixtures' manifest commit move? (the wire dialect moved, and
  **nothing of yours stops compiling** — this is the dangerous one)
- what is the library's version, and the MeshCore pin it reads a repeater's
  replies against?

It is not a changelog of the Heltec firmware. What a release flashes, and what
flashing it does to a provisioned board, is in the GitHub release notes that
[`.github/workflows/release.yml`](.github/workflows/release.yml) writes; what
this repository changed and why is in `tasks/phase-*/reports/`.

A task that moves one of the four things above adds its line here in the same
pull request, as `docs/` moves with code. It is **not** the release note a task
leaves for a person with a board - that is one line in `release-notes/unreleased/`
([`docs/release.md`](docs/release.md)) - and most tasks write one of the two and
not both.

**The top section is headed with the version `VERSION` names**, which is the
release that comes next, so that this file reads right *at the tag*: at `v0.7.1`
the first heading says `v0.7.1` and not *Unreleased*, which is what a consumer
reading it at its pin wants and what the Walter's upstream watch quotes. The
release workflow opens the next section when it moves the version on, and
`tools/release.ps1 -Action check` fails in CI when the heading and `VERSION`
disagree.

## v0.7.22

Nothing yet.

## v0.7.21

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the library reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.20 did. Nothing here stops your tree
compiling, and nothing the library sends or accepts moved.

- **Did the fixtures' manifest commit move?** **Yes**, `d1fe99b` → `9282960`, 109
  files to 141 (task p1.39-106), and **no existing file's bytes changed**.
  Twenty-five of the thirty-two are the ones that had waited in
  `tests/fixtures/contracts-ahead/`, each the same bytes as the file that waited:
  if your tests read one from there, read it from `tests/fixtures/contracts/` now.
  The other seven ask nothing of the library, and five of those are the Walter's
  own job types ([`docs/library.md`](docs/library.md) §9.1).

**A `config.read` may be claimed with `"facts": false`, and then it asks its keys
and neither `ver` nor `board`** (task p1.39-107; meshmaster.dk's task p4.74-337,
[`docs/library.md`](docs/library.md) §3.12). This is the one thing of this
version the library **accepts** that it did not, and it changes what it sends only
for a claim that says so:

**`clock.sync` sets a repeater's clock only when `IClock::fromNetwork()` is true**
(task p1.39-108), where it asked `hasTime()`. No method moved and nothing of yours
stops compiling, but **what your `IClock` answers now decides more**:

- while `fromNetwork()` is false a `clock.sync` is `failed` with nothing sent - no
  login, no `time` line - exactly as with no time, and its log says
  `this board's time is not the network's yet (<sourceName()>)`;
- the result's `repeaterClock`/`agentClock` pair is left out on the same answer,
  where it was left out only with no time;
- the leases and the dating of kept adverts ask `hasTime()` as they did.

If your clock can hold a time kept across a reset or a sleep, make sure
`fromNetwork()` turns true once the network or the server has confirmed it, or
such a board never syncs a clock. `AgentClock` now counts a kept time found within
five seconds of the server's as the server's.

- **`ClaimedJob::configFacts`** is new, `true` unless the payload's `facts` is the
  boolean `false`. Nothing of yours stops compiling; `sizeof(mm::ClaimedJob)` is
  what it was.
- **`sendCli` is called for the keys alone** in such a read: one line for a read
  of one key, where it was three. A claim without the member, or with `true`, is
  the read it was, line for line.
- **The result then has no `firmware` and no `board` member.**
  `writeConfigReadResult` is unchanged — it always left out a member nothing
  filled.
- **The price does not know the member.** `configReadTransactions` and
  `jobTransactions` count both lines for every read, as the server's lease does.
- **Two fixtures wait** in `tests/fixtures/contracts-ahead/`:
  `ClaimedJobConfigReadNoFacts.json` and `JobResultReportConfigReadNoFacts.json`.
  The manifest commit did not move for them.

## v0.7.20

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the contract fixtures' manifest commit is unchanged. The
library is **0.7.20** and reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.19 did. Nothing here stops your tree
compiling. What moved is **how often your `IMesh` is asked to send** in a job that
logs in, which a mesh that counts its own airtime will see.

**A job that logs in tries as often as one that does not** (task p1.38-105).
`mm::kMaxTries` is 3 and is the one number of tries a login, a request and a
console line that may be repeated have, in every job; `mm::kNoLoginMaxTries` is
still there and is the same number.

- **`sendLogin` is called up to three times a job**, where it was two
  (`mm::loginSequence`). `LoginExchange::login(attempt)` is handed 1, 2 or 3, and
  the blank probe of an unverified rotation still goes once, after the first
  silence.
- **`sendRequest` is called up to three times** in a job that logs in, where it
  was two.
- **`sendCli` is called up to three times** in a job that logs in for a line that
  only asks or is one of the two adverts - `get …`, `ver`, `clock`, `neighbors`,
  `board`, the forms of `region` that read, `advert`, `advert.zerohop`. A `cli`,
  an `advert.request` and a `clock.sync` sent such a line **once** until now. A
  line that writes still goes once there: `mm::cliLineWritesAValue` (new, in
  `agent/CliReplies.h`) names `set …`, `time …` and `setperm …`.
- **`tellTheWayBack` is called once a job before a login**, where it was called
  before every try of one. The call a flooded reply buys, once a job, is where it
  was.
- **`SessionStore::put` takes two more arguments, both defaulted**:
  `hasFirmwareLevel` and `firmwareLevel`, kept on `RepeaterSession` so that a job
  on a reused session sends its console lines with the prefix of
  [`docs/library.md`](docs/library.md) §3.8. `sizeof(mm::RepeaterSession)` is
  unchanged.
- **The job's log says the try of how many**: `login (acl) try 2 of 3: no reply`
  where it said `try 2`. A packet that goes once still says `try 1`. If you match
  on a job's log, this is the line that moved; the result's members did not.

Your server's lease arithmetic may be the thing to read twice: a job that logs in
can now spend three slots of the airtime budget on one exchange.

## v0.7.19

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the contract fixtures' manifest commit is unchanged. The
library is **0.7.19** and reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.18 did. What moved is **one member of a
job's result**, which your mesh does not fill and your tree does not have to know
about — and which is the other half of the claim member 0.7.18 added.

**A result says the level its login's answer carried** (task p1.37-104;
meshmaster.dk's task p4.66-301). `mm::JobReport` gained **`hasFirmwareLevel`** and
**`firmwareLevel`**, written as `firmwareLevel` — a number or absent, the **last**
member of the envelope, after `air`, and MeshCore's `FIRMWARE_VER_LEVEL` as this
job's own answered login carried it. The ninth byte of a login reply, which
`mm::parseLoginReply` has read for several releases and which went no further than
the job it was read in.

- **0.7.18 could not work.** Its `ClaimedJob::firmwareLevel` lets a job the server
  marks `login: none` send its console lines with the reflected prefix of
  [`docs/library.md`](docs/library.md) §3.8 — and the server fills that claim from
  a result's `firmwareLevel`, which nothing had ever written. So every claim
  carried none and every such job went on sending its lines bare. This is the
  write that makes the read possible; one answered login of a pair is what buys
  the prefix for that pair's `none` jobs.
- **Absent** from a job that made no login of its own (a reused session, a
  `trace`, a `none` job — whose level came from the claim and is the server's own
  reading handed back, not an answer this job read), from a login nobody answered,
  and from an answer that carried **no level at all**, which is the legacy
  repeater's two letters `OK` and nothing else — a reply is zero-padded to the
  cipher block, so a reply of the nine bytes less the last one is read as a level
  of 0 and not as no level. It rides where
  `repeaterClockS` does — the reading of a login's answer — and is not held to it:
  a reply may carry one and not the other, so the flag is its own.
- **Nothing of your tree stops compiling**, nothing of your `IMesh` is asked for,
  and an exit node that leaves `hasFirmwareLevel` false writes the result it wrote
  before. A `JobReport` you build yourself sets it only for a login of that job's
  own that came back with the byte: a level you were told by somebody else is not
  a reading.
- **The envelope grew a member**, at most 20 bytes
  (`,"firmwareLevel":255`): `JobResultReportFirmwareLevel.json` is the fixture and
  it **waits** (§9.1), being `JobResultReport.json` with `,"firmwareLevel":2`
  before the closing brace. `kJobResultPrefixCap` did not move, because the member
  goes after the result's `data` and not in front of it.

## v0.7.18

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the contract fixtures' manifest commit is unchanged. The
library is **0.7.18** and reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.17 did. What did move is one **contract**
on a field your mesh fills, two free functions that each gained a **defaulted**
parameter, and a good deal of the air (task p1.36-102; meshmaster.dk's tasks 298
and 301, which amend the contracts of its 294 and 296). **v0.7.17 answered all
four questions exactly as 0.7.16 did** — its section says so — so every *where it
was* below is 0.7.16's and is also what a board in the field is running.

**What your `IMesh` is now asked for, and it is one line.** Set `MeshReply::tag`
to the **repeater's clock** on a *text* reply. A CLI reply carries that clock in
its leading four bytes exactly as a login's answer does, and `tag` was unused for
a text reply — so `mm::parseCliReply` reads it out and the runner fills
`repeaterClockS` and `agentClockS` of a job that made **no login** from the first
console reply it gets ([`docs/library.md`](docs/library.md) §3.11). A mesh that
leaves `tag` at 0 loses nothing it had: the clock is simply absent from such a
result, as it was before. `AgentMesh` in this repository does it in `takeText`.

**Two free functions gained a defaulted parameter**, so nothing of your tree
stops compiling and both old calls still mean what they meant:

- `mm::parseCliReply(data, len, text, cap, uint32_t* clock = nullptr)` — the
  repeater's clock behind a CLI reply, written once the bytes are known to be
  one. Pass `nullptr` and the function is exactly 0.7.16's.
- `mm::entryMeetsTheNeed(job, const char* ownKeyHex = nullptr)` — this exit
  node's own public key in hex. **Call it with the key.** An `acl.set` claimed
  `login: none` is allowed only where it is the **removal of that key**
  (`setperm <own key> 0`); with no key passed, every `acl.set` is refused the
  word, which is 0.7.16's behaviour and the safe default.

**Two readings are new** in `agent/CliReplies.h`: `mm::cliLineMayBeRepeated`, the
contract's own table of the console lines that running twice leaves the repeater
as running once does, and `mm::kNoLoginMaxTries` (**3**).
`mm::cliSilenceIsTheAnswer` is still there and still public — the library now
asks it of nothing, and it stays because it is a reading of the firmware a
consumer composing its own console lines needs.

**And the air moved, which is the point.** A job is its own packet, and the same
packet again on silence:

- a job the server marks `login: none` whose packet goes unanswered sends **the
  same packet again**, three times at most and each try its own transaction,
  where 0.7.16 made a **blank login** to learn why and then sent the packet once
  more. A console line goes three times where `cliLineMayBeRepeated` says it may
  and **once** where it says it may not. `JobReport::login` is now `"none"` or
  absent and **`"afterSilence"` is never written** — `mm::kJobLoginAfterSilence`
  stays as the word this end reads from an *older agent* and never writes. Such a
  job no longer ends `unauthorized` on a silence: a silence is `unreachable`.
- a console line that went unanswered is **no longer followed by the line that
  ends a region load**. 0.7.16 sent it once a job after such a silence, with
  three lines exempt; that is gone. A claim that says `closeRegionLoad` still
  sends it up to three times **before** the job's first console line, and now
  sends **the job's own lines whatever came of it** — where 0.7.16's
  `regionLoad.state` of `unanswered` stopped the job dead, the ACL restore
  included. The member's bytes are unchanged (§3.10).
- `mm::levelNeededOnTheEntry` puts **`clock.sync`** and **`acl.set`** at *admin*
  where they were *nothing is enough*, so those two types may now be claimed
  `login: none` — `acl.set` only as the removal of this exit node's own key, per
  `entryMeetsTheNeed` above. `password.set`, `discover` and `route.flood` are
  still refused.
- the way back a `none` job tells is told **when it is owed**, and a third reason
  is new: three jobs in a row to that repeater in which nothing at all was heard.
  `sizeof(mm::WayBackTold)` is **92** and `sizeof(mm::WayBackStore)` **745**, one
  byte a row more than 0.7.16, for that count; anything heard puts it back to
  zero. A consumer that holds either number in a `static_assert` reads eight
  bytes more of static RAM.

**And a claim may say the repeater's firmware level** (task p1.36-103;
meshmaster.dk's task 301, which amends the same contract its 296 wrote).
`mm::ClaimedJob` gained **`hasFirmwareLevel`** and **`firmwareLevel`**, read from
the claim's `firmwareLevel` — a number or absent, the last member of the envelope
and MeshCore's `FIRMWARE_VER_LEVEL` as the repeater's last answered login carried
it. Nothing of a consumer's tree stops compiling and nothing of its `IMesh` is
asked for; what moves is what the library does with a claim it used to ignore:

- a job the server marks `login: none` takes that level **for what a login would
  have told it**, so its console lines now carry the reflected prefix of
  [`docs/library.md`](docs/library.md) §3.8 where 0.7.17 sent every one of them
  bare. A claim that says no level is exactly 0.7.17: the lines go bare. A job
  that **logs in** reads the member not at all — its own login's answer is the
  level of the firmware now.
- the prefix is counted **one per line** and no longer one per try, so **the
  reply to any try of a line is that line's answer**. A line only goes out again
  where `cliLineMayBeRepeated` says running it twice leaves the repeater as
  running it once does, so an answer to try 1 arriving while try 2 is awaited is
  the answer the job wants; 0.7.17 dropped it as another line's. Two separate
  sends of the same text still draw two prefixes, which is what §3.7's two rounds
  stand on.
- the job's log gained a sentence and kept the one it had: *this repeater's
  firmware is level N, below 1, so this job's console lines carry no prefix* for
  a job that **was** told a level under the bar, where *this job has not been told
  the repeater's firmware level* is now said only for a job nothing told at all.

## v0.7.17

Nothing yet.

## v0.7.16

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the contract fixtures' manifest commit is unchanged. The
library is **0.7.16** and reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.15 did. `IMesh` has **four new methods
with bodies** (`wayHome`, `describeWayHome`, `setClaimWayHome`, `relayHeard`,
below): a mesh that overrides none of them behaves exactly as it did. One **free
function's** signature did move, `mm::writeDiscoverResult`, and it is the only
one. Two **bounds grew**, and neither is one of the four above:
`mm::ResultBuffer::kCapacityBytes` and `JobRunner::kBodyCap` are 11 264 bytes
where they were 10 240, because the job's log is 2 048 bytes where it was 1 024
(task p1.34-99, below) and a result carrying the widest `data` this library
writes beside a full log must still fit rather than be refused whole. A consumer
that holds either number in a `static_assert` of its own reads one kilobyte more
of static RAM; nothing of the wire moves for it.

And **two envelope members, additive, and one behaviour that is not**
(task p1.33-96):

- **`ClaimedJob::closeRegionLoad` and `JobReport::regionLoad`** — a repeater
  whose console is in `region load` reads **every** line it hears as a region
  name and answers none of them, and one blank line ends the mode
  ([`docs/library.md`](docs/library.md) §3.10). This library read that silence as
  a repeater off the air. It now sends that blank line in three places: where a
  `config.apply`'s own sequence always sent it, before a job's first console line
  when the claim's new `closeRegionLoad` says a load may be open, and once after
  a console line went unanswered in a job the repeater otherwise answered. Up to
  three tries, each a transaction of its own with its own sender timestamp and
  sent whatever the lease says. The result's new `regionLoad`
  (`mm::RegionLoadReport` — `state` of `closed`, `none` or `unanswered`, `tries`,
  and `regions` where a load really was open) says what the line came to, and
  `unanswered` means nothing more is sent to that console at all, the ACL restore
  included. **Both members are left out of the wire when there is nothing to
  say**, so a consumer that neither sets nor reads them posts and parses the
  bytes it posted and parsed before (`test/test_envelopes`,
  `test/test_contract_fixtures`), and nothing of its tree stops compiling: both
  are new members at the end of their struct with a default.
- **What does change is the air.** A console line that goes unanswered in a job
  this repeater has answered now costs **one** line more — the blank one, once a
  job — and a load that really was open costs the unanswered line one more send
  after it. Three lines of this repeater's own console are exempt because their
  silence *is* their answer (`mm::cliSilenceIsTheAnswer` in
  `agent/CliReplies.h`): `reboot`, `region load`, and `setperm <own key>`. The
  new symbols are that one and, in `agent/ConfigApply.h`, `mm::RegionLoadState`,
  `mm::RegionLoadReport`, `mm::kRegionLoadMaxTries`, `mm::regionLoadClosedBy` and
  `mm::regionLoadStateName`. **One existing enum grew**: `mm::ApplyRun` has a
  fourth enumerator, `Unreachable`, for an apply whose console went that way - so
  a `switch` over it in your own tree that covers every case has one more to
  cover, and `-Wswitch` will say so.

And **three envelope members, additive, and a table in RAM** (task p1.33-97):

- **`Heartbeat::accessList`, `ClaimedJob::loginNone` and `JobReport::login`** — a
  repeater answers a request from **any key its access list holds** with no login
  at all, and runs a console line from a key that list holds at admin the same
  way, so meshmaster.dk marks such a claim `login: "none"` and this library then
  sends the request, or the line, and **nothing before it**
  ([`docs/library.md`](docs/library.md) §3.11). The heartbeat's `accessList` says
  the runner can do it (written as `true`, left out when false, and last of all
  the heartbeat's members); the claim's `login` is read into
  `ClaimedJob::loginNone`, and **every word but `"none"` — one this release does
  not know included — is read as *log in as you always did***; the result's
  `login` says `"none"` or `"afterSilence"` and is absent from every job that
  logged in. **All three are left out of the wire when there is nothing to say**,
  so a consumer that neither sets nor reads them posts and parses the bytes it
  posted and parsed before (`test/test_envelopes`,
  `test/test_contract_fixtures`), and nothing of its tree stops compiling: three
  new members at the end of their struct, each with a default.
- **The new symbols** are `mm::levelNeededOnTheEntry` and `mm::entryMeetsTheNeed`
  (`agent/JobEnvelopes.h` — the server's own table of what a job type needs on the
  entry, weighed against the claim's `acl` as a number), `mm::kJobLoginNone` and
  `mm::kJobLoginAfterSilence`, `mm::blankLoginAtAdmin` (`agent/LoginSequence.h`),
  and `mm::WayBackTold`, `mm::WayBackStore` and `mm::kWayBackPathCap`
  (`agent/Sessions.h`). `JobRunner` gained `waysBack()`, and `JobRunner::Context`
  three fields. **No method of any interface moved**, and nothing of `IMesh` is
  asked for that §3.9 did not already ask for.
- **What changes where a login is not made.** `loginMaterialFor` now hands
  `sendLogin` a **blank** password where the class is `admin`, the claim carries
  no admin password **and** the claim holds this key at admin on the repeater's
  access list: that pair used to be `unauthorized` at no transaction, and a
  blank password from a key the list holds at admin is the admin door there. A
  job marked `none` whose claim is **short** of what its type needs is
  `unauthorized` at no transaction instead, with nothing sent. And because a
  login is what used to tell a repeater the way back, the runner now keeps a
  table of the last **eight** repeaters told, by key and by path (737 bytes of
  RAM, printed by `sessions`): such a job tells one only where that table does
  not already hold its repeater at that path, and a reply that came home flooded
  takes the row off again. A `none` request nobody answered costs **one** packet
  more than it did — a blank login that reads this key's level off the entry —
  and then either one more send, or `unauthorized` with the tier on
  `loggedInAs`, or `unreachable`.

And **one envelope member and three interface methods, all additive — and one
free function whose signature moved** (task p1.34-98):

- **`PathInfo.home`, read from a claim's `path` and written into a `discover`'s
  and a `route.flood`'s** — the reply to a flooded request carries **two** paths,
  and this library kept one of them. Its payload names the hops the request went
  **out** by; the packet itself arrives with the hops it came **home** by, in the
  order travelled, which is the order a repeater sends along and is **not** to be
  reversed ([`docs/library.md`](docs/library.md) §3.9). So the way out was proven
  by the flood and the way home was assumed to be the same hops backwards. It now
  tells the way home a flood proved, and the one a claim named in `path.home`,
  as it is. `ClaimedJob` has two new members (`hasPathHome`, `pathHomeCount`,
  with the hops in `pathHomeHops`) and `DiscoverResult`'s `path` a new `home`,
  **last** of that record — `hops`, `source`, `learnedAt`, `home` — because
  `PathInfo` declares it after its positional parameters. Both are left out of
  the wire when there is nothing to say, so a consumer that neither sets nor
  reads them posts and parses the bytes it posted and parsed before.
- **Three new methods of `IMesh`, all with bodies**: `wayHome()`,
  `describeWayHome(hops, max)` and `setClaimWayHome(hashes, hopCount, hashSize)`.
  A mesh that overrides none of them answers *nothing proved a way home* and
  tells the way out reversed exactly as it did, which is what the repeater-v2
  unit's Walter and a host's own mesh are. `IMesh::WayBack` gained four fields
  (`from`, `narrowHomeIgnored`, `pathLen`, `path`), and the new free symbols are
  `mm::WayHome`, `mm::wayHomeName` and `mm::kWayBackPathBytes` (`agent/IMesh.h`).
- **`mm::writeDiscoverResult` takes three parameters it did not** — `hasHome`,
  `home` and `homeCount`, after `hopCount` — so a consumer that calls that
  function directly has a compile error and one line to fix. It is the only
  signature in the library that moved.
- **What changes on the air.** Where a reply came home flooded by hops other than
  the request went out by, the way back told is now those hops and the replies
  that follow come home along them. A way home of **one-byte** hashes is kept as
  evidence, reported, and told to no repeater (D-33): the way out reversed goes
  instead and the job's log says why. And the table of ways back told (§3.11) now
  holds the path that really went out rather than the claim's own, so a claim
  whose `path.home` changes earns one more packet and one whose `home` is the
  same earns none.

And **three envelope members and one interface method, all additive — and a job's
log of two kilobytes** (task p1.34-99):

- **`JobReport::pathHome`, `pathHomeFrom` and `air`** — a job that told a way
  back now says which way back it told, and a job that sent through a hop says
  what it heard of its own packets
  ([`docs/library.md`](docs/library.md) §3.9). `pathHome` is the hops in the order
  travelled and `pathHomeFrom` is `reversed`, `flood` or `claim`; the two are
  **stored together or not at all**. `air` is `mm::JobAir`
  (`{sent, relayHeard, asked, answered}`), the packets sent direct through one hop
  or more with the ways back among them, those this exit node then heard its first
  hop send on, those that expect an answer, and the answers that came. All three
  are left out of the wire when there is nothing to say, so a consumer that
  neither sets nor reads them posts the bytes it posted before; `JobReport` gained
  five members at the end of the struct, each with a default, and
  `mm::JobAir` is the one new type (`agent/JobEnvelopes.h`).
- **One new method of `IMesh`, with a body**: `relayHeard(AirSend)`, answering a
  `mm::IMesh::RelayHeard` (`listened`, `heard`, `afterMs`). Two sends at most are
  asked about, `AirSend::WayBack` and `AirSend::Command`, which is every send the
  library has in flight at once; the **window** is the library's, so an
  implementation keeps a time and never a verdict. A mesh that does not override
  it answers *not watched*, and every job of it carries no `air` at all - which is
  what the repeater-v2 unit's Walter and a host's own mesh are. `MeshReply` gained
  `home` and `homeLen`, the hops a **flooded** reply itself came home by, read for
  the job's log and nothing else; a mesh that leaves them 0 logs what it logged
  before. The new free symbol is `mm::kWayBackRelayWindowMs` (5 000), the one
  window the library chooses rather than being given.
- **The job's log is 2 048 bytes** where it was 1 024 (`mm::JobLog`,
  `mm::kMaxJobLogChars`), because naming the hops at every send is what had
  already cost a job of 17 December its beginning: whole entries fall off the
  front of a full log, and the beginning is what falls. The two bounds that moved
  with it are in the paragraph above. `JobLog::add` also **drops the front rather
  than cut the newest entry in half**: it measures the line first, and where it
  will not fit and there is a front to drop, the front goes. *Whole entries go,
  not bytes* was only ever true of the oldest line before this; a 22-transaction
  read whose last line was half a sentence is what it was not true of. An entry
  longer than half the buffer is still cut at the end, because there is nothing
  better to do with it.
- **What changes on the air: nothing.** The listening is evidence only - nothing
  waits, is sent again or fails because a relay was or was not heard, and no
  packet is sent for it: a direct packet's hop takes itself off the front of the
  path and sends the rest on, so the frame is one the radio already takes in. What
  changes is the job's **log**, which now names the hops of the way back and of
  every send and says at each whether the hop was heard with it.

## v0.7.15

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the contract fixtures' manifest commit is unchanged. The
library is **0.7.15** and reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.14 did. Two interfaces are **new and
additive** (`mm::IConsoleProvider` and `mm::ILogFollower`, below) and `IUplink`
has **two new methods with bodies** (`postConsoleResult`, `postConsoleLog`): a
consumer that never calls the setters compiles, overrides nothing new and sends
exactly the heartbeat it sent before.

And **one new seam, additive** (task p1.31-88):

- **`mm::IConsoleProvider`, with `AgentLoop::setConsoleProvider(IConsoleProvider*)`**
  — the heartbeat's new `console` member (a list of the console lines your unit
  will print for the server), the `console` member of its reply (an ask: an `id`
  and one of those lines) and a result posted on a route of its own. Four new
  constants (`mm::kMaxConsoleCommands` 24, `mm::kMaxConsoleCommandLen` 32,
  `mm::kMaxConsoleOutputLen` 8 192), two new structs (`mm::HeartbeatConsole`,
  `mm::ConsoleResult`), two more on the reply (`mm::ConsoleReply`,
  `mm::ConsoleAsk`) and one new writer, `mm::writeConsoleResult`. **A consumer
  that never calls the setter sends the heartbeat it sent before, byte for byte**
  (`test/test_envelopes`), and is never asked anything: the server's own rule is
  that an exit node writing no member is not asked. `docs/library.md` §6.7 is the
  whole of it; the output's bytes are yours to capture and yours to keep until the
  server has taken them, and the library writes neither.
- **`IUplink::postConsoleResult(askId, body, len, notFound, refused)`** is new and
  **has a body** that answers *the call did not go through*, as `postUpdateResult`
  and the settings' two do: a consumer that implements no console never has it
  called, and one that does overrides it with
  `POST /agent/v1/console/{id}/result`. 200 is taken, 404 is an ask the server
  does not know, 400 one it will not store, and each of the three ends the
  posting.

And **one more new seam, additive** (task p1.31-89):

- **`mm::ILogFollower`, with `AgentLoop::setLogFollower(ILogFollower*)`** — the
  lines of your unit's own log, sent to the server while a person is watching
  them on its page. Four methods: `canFollowLog()` (which writes the heartbeat's
  new `console.log`), `onFollowLog(following)` (what every reply said),
  `logToPost(body, len)` (the bytes of one post, yours to write) and
  `onLogPosted(taken, notFollowing, refused)`. One new constant,
  `mm::kLogPostsPerHeartbeat` (4), which is how many posts one answered heartbeat
  earns, and they take their turn **after** a claimed job's work so that no job
  waits for one. **This library reads no log line and knows nothing of rings,
  cursors or what was lost**; it writes nothing about a post at any level, which
  is deliberate — a line per post is a line to post. It is seen **through the
  console's own member**, so a consumer that gives a follower but no
  `IConsoleProvider` writes no `console` at all and is never followed. A consumer
  that calls neither setter sends the heartbeat it sent before, byte for byte
  (`test/test_envelopes`).
- **`IUplink::postConsoleLog(body, len, notFollowing, refused)`** is new and
  **has a body**, as `postConsoleResult` does: a consumer with no follower never
  has it called, and one that has a follower overrides it with
  `POST /agent/v1/console/log`. 200 is taken, 409 is nobody following any more
  and ends the follow, 400 is a body over a bound, and anything else is the same
  lines again at the next heartbeat's turn.
- **Three fields and one struct more on the envelopes.** `mm::HeartbeatConsole`
  has `bool log`, `mm::ConsoleReply` has `bool follow`, and
  `mm::writeConsoleLog(const ConsoleLog&, out, cap)` writes the post's body from
  the new `mm::ConsoleLog{at, run, first, lost, text, textLen}`. New constant
  `mm::kMaxConsoleLogTextLen` (8 192). **Both new fields are written and read
  only when they are true or present**, so a consumer that sets neither sends
  and parses what it did before.
- **`mm::LogRing` takes its storage and numbers its lines.** `attach(buf, cap)`
  hands it a buffer of your own — PSRAM on a board that has it — and carries the
  lines it already held across; `capacity()` says how much it holds,
  `firstHeldLine()` the number of the oldest line it still has, counted from 1
  since the start, and `copyLinesFrom(from, out, cap, firstLine, lines)` copies
  whole lines out of it. **The default is what it always was**: 4 096 bytes of
  its own, so a `LogRing` nobody attaches anything to behaves exactly as before.

## v0.7.14

**No method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are
where they were, and the contract fixtures' manifest commit is unchanged. The
library is **0.7.14** and reads a repeater's replies against MeshCore
`companion-v1.19.0` (`a2921870`), as 0.7.13 did. One interface is **new and
additive** (`mm::IExtraCounters`, below): a consumer that never calls its setter
compiles and sends exactly what it sent before.

Three of the library's own figures moved, all of them to give a Heltec V3 back
the static RAM it has lost since `v0.6.0` (task p1.32-93). **Nothing of yours
stops compiling** unless it names `JobRunner::Scratch::data`:

- **`ResultBuffer::kCapacityBytes` is 10 240, where it was 12 288.** It is now
  `JobRunner::kBodyCap` exactly, which is the invariant that matters: a body
  longer than the arena is refused and counted as a drop, so the arena holds the
  largest result this library can write, whole. `mm::kMaxKeptImageLen` is 2 048
  bytes smaller with it, so a consumer that sizes its `IRetained` store or its
  image scratch by that constant — which is what `docs/library.md` asks you to
  do — now needs 2 048 fewer bytes and keeps 2 048 fewer of them across a sleep.
  A store you sized by hand still works; it is simply larger than it has to be.
- **`JobRunner::Scratch::data` is a function, `data()`, and the buffer is gone.**
  The result's data lives in the last `kDataCap` bytes of `Scratch::body`, which
  already had to hold the data plus the envelope plus the log. `kDataCap` (8 192)
  and `kBodyCap` (10 240) are unmoved, and so is everything a `ResultWriter` or a
  `JobContext` sees: `ResultWriter::data(json, len)` takes the same bytes and
  bounds them the same way. Only code reaching into the scratch itself is
  affected, and nothing outside the runner has reason to.
- **`writeJobResult` refuses a report whose envelope would reach a `data` that
  lives inside `out`.** New constant `mm::kJobResultPrefixCap` (512) is the
  longest envelope it writes before the data, and a caller keeping the data in
  `out`'s tail must leave at least that much in front of it. A caller whose data
  is in a buffer of its own is unaffected, which is every caller that is not
  `JobRunner`.

And **one new seam, additive** (task p1.32-94):

- **`mm::IExtraCounters`, with `AgentLoop::setExtraCounters(IExtraCounters*)`** —
  counters of your own in the heartbeat's `errors` object, beside the six this
  library keeps itself (`mm::kHeartbeatCounters`, 6, and `mm::kExtraCounterCap`,
  4, are the two new constants). You fill `mm::ExtraCounter{name, value, note}`
  and the library writes the name you give it after its own six and prints it
  under the same heading of `errors` at the console; it validates nothing, knows
  nothing of what you are counting, and copies nothing — every `name` and `note`
  must outlive the heartbeat. **A consumer that never calls it sends the
  heartbeat it sent before, byte for byte** (`test/test_envelopes`). The server
  keeps a row for a counter it has never seen exactly as it keeps one for the
  six, and shows it in the *Counters* list of the exit node's page, so a name is
  a thing a person will read: pick it as you would a wire field.

## v0.7.13

The sync pile's first task (`tasks/sync/01`). **The MeshCore pin moved**:
`companion-v1.18.0` (`81dbae59`) -> **`companion-v1.19.0` (`a2921870`)**. **No
method of any interface moved**, `kMeshReplyDataCap` and `kMeshPathCap` are 184
and 64, and the contract fixtures' manifest commit is unmoved. The four
questions:

- **Did a method move?** **No.** Not one signature of `IMesh`, `IUplink`,
  `IPlatform`, `IClock`, `IJobExtension`, `JobContext`, `ResultWriter`,
  `TextOut` or `ISettingsProvider` changed, and nothing was added. The whole of
  this entry is citations and a dependency.
- **Did `kMeshReplyDataCap` or `kMeshPathCap` move?** **No.** `src/MeshCore.h`
  is byte for byte the same at the new tag - `MAX_PACKET_PAYLOAD` 184,
  `MAX_PATH_SIZE` 64, `CIPHER_MAC_SIZE` 2, `CIPHER_BLOCK_SIZE` 16 - so the two
  caps and your `static_assert` stand, and so does the 167-byte plaintext limit
  of `Mesh::createDatagram`.
- **Did the fixtures' manifest commit move?** **No.** No envelope of
  meshmaster.dk's changed, and MeshCore changed no frame this agent sends or
  reads: the login request and its reply, a `REQ`, a `TXT_MSG` CLI line, a
  trace, a regions request, a node discovery and an advert are all the same
  bytes. 1.19.0 added two **new** request types, `REQ_TYPE_SUBSCRIBE` 0x08 and
  `REQ_TYPE_UNSUBSCRIBE` 0x09, appended after `REQ_TYPE_GET_OWNER_INFO` 0x07
  with nothing renumbered; this agent sends neither.
- **The library's version and the MeshCore pin?** `agent-core` **0.7.13** in the
  three manifests, against MeshCore **`companion-v1.19.0`** (`a2921870`).

**What a consumer that drives a real repeater should read twice**, because none
of it is a compile error and all of it is in `examples/simple_repeater` at the
new tag (`docs/upstream.md` has the file-and-line reading):

- **A third password, and a shared one is now transient.** `ro_password` logs a
  key in at `PERM_ACL_READ_ONLY`; a guest or read-only login is marked
  `shared_login`, is never written to the access list, and **no longer rewrites
  a role the list already holds**. A login whose table is full of admins and
  saved entries is answered with silence. An agent that logs in with the
  **admin** password - which is what `LoginSequence` does - is a saved entry and
  is untouched by all three.
- **The replay counter split in two.** A `PAYLOAD_TYPE_REQ` now counts against
  `last_req_timestamp` and a console line against `last_timestamp`, where 1.18
  had one counter for both. Timestamps that are strictly increasing across every
  send - which is what `AgentMesh` draws from one series - satisfy either
  reading.
- **A console line is checked before it is run.** A text payload that is not
  valid UTF-8 followed by zero padding is dropped and counted in the new
  `ERR_EVENT_DIAG1`, and a text equal to the reply the repeater last sent is
  ignored as its own echo. A line of printable text zero-padded by the cipher
  passes both; a command carrying a byte that is not valid UTF-8 now times out
  rather than running.
- **`password` and `set guest.password` can be refused**, with
  `Error, must differ from guest and ro passwords` and
  `Error, must differ from admin and ro passwords`. The runner reports the
  repeater's own words, as it does for every other refusal.

## v0.7.12

Nothing yet.

## v0.7.11

Pile 1.29 (`tasks/phase-1.29/`), in progress. **One method was added to `IMesh`,
with a body**, and there is a **fourteenth job type**. MeshCore is still
**`companion-v1.18.0`, `81dbae59`**, `kMeshReplyDataCap` and `kMeshPathCap` are
184 and 64, and the contract fixtures' manifest commit is unmoved. The four
questions:

- **Did a method move?** **No.** `IMesh` gained
  `scopeTheNextFloodAs(region)` — *one flood in a region a job named* — with a
  body that answers `false`, so a tree that overrides nothing compiles and
  behaves exactly as it did (p1.29-86).
- **Did `kMeshReplyDataCap` or `kMeshPathCap` move?** **No.** One **new
  constant** in `agent/FloodScope.h`: `mm::kFloodScopeNameCap`, 30, the longest
  region name a scope can be — the only way a tree can notice it is a name of
  its own called that in namespace `mm`.
- **Did the fixtures' manifest commit move?** **No** — and the wire **did**
  gain an envelope all the same, which is this entry's one thing to read twice.
  `mm::kJobTypeCount` is **14**: `route.flood` is appended to `mm::kJobTypes`,
  so **your heartbeat advertises it from this pin on** and meshmaster.dk may
  ask your exit node for one. Its payload
  (`tests/fixtures/contracts-ahead/RouteFloodPayload.json`) is one optional
  member, `scope`, and its result is a `discover`'s. The runner handles the
  whole job; what it needs of **your** mesh is the seam above, and only for a
  job whose payload names a scope — such a job is reported `unsupported` with
  nothing on the air while you do not implement it, and one that names none
  floods in your own `floodScope()` and needs nothing new. If you would rather
  not be asked at all, answer `false` from `IMesh::supports("route.flood")` and
  the type is not advertised.
- **The library's version and the MeshCore pin?** `agent-core` 0.7.11 in the
  three manifests, against MeshCore `companion-v1.18.0` (`81dbae59`).

## v0.7.10

Pile 1.27 (`tasks/phase-1.27/`), in progress. **No method of any interface
moved**, `kMeshReplyDataCap` and `kMeshPathCap` are 184 and 64, the contract
fixtures' manifest commit is unmoved and MeshCore is still
**`companion-v1.18.0`, `81dbae59`**. One **new constant** in `agent/IMesh.h`:
`mm::kFloodPathHashSize`, 2, which is what `IMesh::floodPathHashSize()` has
always returned and is now written once instead of in each caller (p1.27-80).
A tree that pins this library compiles and behaves exactly as it did; the only
way it can notice is a name of its own called `kFloodPathHashSize` in namespace
`mm`.

## v0.7.9

Piles 1.24 and 1.25 (`tasks/phase-1.24/`, `tasks/phase-1.25/`), in progress.
**`agent-core` 0.7.9** in the three manifests; MeshCore is still
**`companion-v1.18.0`, `81dbae59`** and `kMeshReplyDataCap` 184 and
`kMeshPathCap` 64 are unmoved. **No method of any interface moved**, and the
contract fixtures' manifest commit did: `28daabd` → **`d1fe99b`**, 14 files added
and no existing file's bytes changed. One **optional** interface is new,
`mm::ISettingsProvider` — an exit node's settings seen and set from its page on
meshmaster.dk (p1.25-77, its D-56) — and it costs a consumer that does not want
it nothing at all. The four questions:

- **Did a method move?** **No.** `IUplink` gained **two methods with bodies**,
  `postSettingsReport(body, len, refused&)` and
  `postSettingsResult(askId, body, len, notFound&)`, which is the one way a call
  can be added to that seam without breaking every tree that pins it — the same
  way `postUpdateResult` was added at `0.7.2`. **Neither is ever called for a
  consumer that gave the loop no `ISettingsProvider`**, so a tree that overrides
  neither compiles and behaves exactly as it did. `AgentLoop` gained
  `setSettingsProvider(provider, store, body, bodyLen)`; nothing of `IMesh`,
  `IPlatform`, `IClock`, `IJobExtension`, `JobContext`, `ResultWriter`,
  `TextOut`, `Backoff`, `WakeState` or `IRetained` moved.
- **Did `kMeshReplyDataCap` or `kMeshPathCap` move?** **No**: 184 and 64.
- **Did the fixtures' manifest commit move?** **Yes**, `28daabd` → `d1fe99b`,
  **95 files to 109**, and **no existing file's bytes changed** — so nothing of
  yours stops compiling and nothing of what you already write moves. What is new:
  the settings' nine (`HeartbeatSettings.json`, `AgentHeartbeatSettings.json`,
  `SettingsReply.json`, `SettingsAsk.json`, `SettingValue.json`,
  `HeartbeatReplySettings.json`, `SettingsReport.json`,
  `SettingDescription.json`, `SettingsResult.json`); the four of meshmaster.dk's
  task p4.47-253 that had waited in `tests/fixtures/contracts-ahead/` since
  `0.7.6` and came across the same bytes as the lines that waited
  (`ClaimRequestLeft.json`, `JobResultReplyWaiting.json`,
  `ClaimRequestHolding.json`, `ClaimRequestHoldingNothing.json`); and
  `NoiseScopeSessionResultRefused.json`, a shape this library does not write.
- **The version, and the MeshCore pin:** `agent-core` **0.7.9**, read against
  MeshCore **`companion-v1.18.0`** (`81dbae59`).

**What the new interface is for, in one paragraph** — the whole of it is
[`docs/library.md`](docs/library.md) §6.6. A person on meshmaster.dk may now see
an exit node's settings on its page and change one. It is **not a job**: it
travels in the heartbeat's new `settings` member and in the reply's, and the unit
posts a report of its own table of keys and the result of an ask on two routes of
their own. The library knows **what a setting is not**: it writes the member a
provider fills, hands the reply's member over as it came, writes the bytes of a
report from what the provider enumerates (`mm::SettingsKeys`,
`mm::writeSettingsReport`) and of a result from four strings
(`mm::writeSettingsResult`), and decides nothing else. Three things are worth a
consumer's attention. **Writing no member is a lock**: the server never asks an
exit node that writes none, so a unit that implements none of this cannot be set
from the server at all. **A secret is write-only**: a report says whether one is
set and never its value, and the ask's values are handed over once and wiped from
the library's store the moment the call returns. And the RAM is yours, as a kept
image's is: a `mm::SettingsAskKeys` (2 248 bytes) for the keys of an ask and a
buffer for the two bodies, sized from `mm::kMaxSettingsReportLen` (16 384), which
is the longest report meshmaster.dk will store. One struct the library fills grew
with it: `HeartbeatReply` is 48 bytes larger, 312 to 360 - the same on a 64-bit host and on
an ESP32 build.

## v0.7.8

Nothing yet.

## v0.7.7

Nothing yet.

## v0.7.6

Piles 1.20 and 1.21 (`tasks/phase-1.20/`, `tasks/phase-1.21/`), in progress.
**`agent-core` 0.7.6** in the three manifests; the contract fixtures are still
meshmaster.dk's **`28daabd`** and MeshCore is still **`companion-v1.18.0`,
`81dbae59`**; `kMeshReplyDataCap` 184 and `kMeshPathCap` 64, unmoved. **Two
methods of `IUplink` moved, and your tree will not compile until you follow
them** — both of them gained parameters and neither changed what it does.
`IMesh` gained one method with a default, which costs a consumer nothing until it
wants what the method buys. The four questions:

- **Did a method move?** **Yes**, two of `IUplink` (p1.20-69, p1.20-70) — and
  `IMesh` gained one, `tellTheWayBack()` (p1.21-71), **with a default that tells
  nothing**, so a mesh that overrides nothing compiles and behaves exactly as it
  did. Nothing else of `IMesh`, `IPlatform`, `IClock`, `IJobExtension`,
  `JobContext`, `ResultWriter`, `TextOut`, `Backoff`, `WakeState` or `IRetained`
  moved:
  - `claimJobs(jobs, max, count&, int transactionsLeft, const long long* holding,
    int holdingCount)`. Pass all four on to
    `mm::writeClaimRequest(max, out, cap, transactionsLeft, holding, holdingCount)`
    and write neither new member yourself. `transactionsLeft` is the claim's new
    optional member after `max` and **is left out when the value is below 0**;
    `holding` is the ids this exit node keeps a result for and the library fills
    it for **every** claim, `[]` when it holds nothing. One more thing is asked
    of this method and it costs no line in a client that was already honest:
    **`lastCall()` must say what really came back** — `reachable` false with
    `httpStatus` 0 for no reply, `httpStatus` 200 with `ok` false for a 200 whose
    body did not parse — because that is how a wake tells a lost answer from a
    refusal (`mm::answerWasLost`, new in `agent/ServerPolicy.h`) and decides
    whether to claim once more.
  - `postJobResult(jobId, body, len, bool& jobsWaiting)`. Set it from the answer
    with the new `mm::resultReplySaysJobsWaiting(body, len)` — the answer's own
    optional `jobsWaiting` — and `false` whenever you return false. A client that
    sets it false always is correct and loses only the new behaviour.
  Both are **one line each** in an existing implementation, and a tree that does
  neither still claims once a wake exactly as it did.
- **What it buys, 1:** `WakeIntent::maxClaimsThisWake`. A claim takes two jobs at
  most, so a wake used to do two jobs an hour however much was queued; above 1,
  a wake that has finished what it was handed claims again while the server says
  more waits and it has the time, the transactions and the claims for it.
  **0 and 1 are one claim**, which is every caller's behaviour until it sets the
  field. `WakeReport` gained `claimsMade` and `claimsEndedBy`, and `jobsClaimed`,
  `jobsRun` and `jobsNotRun` now count over the whole wake.
- **What it buys, 2:** a lost claim costs nothing, and **needs no field set**.
  The server leases a claim's jobs in the moment it answers, so a claim whose
  answer did not come back whole has left it holding leases this end knows
  nothing of. Every claim now says what this end holds (`holding`), and a claim
  whose answer was lost is made **once** more in the same wake with the same
  `max` — one, not a loop; a refusal is not asked again, a second failure ends
  the wake's jobs as a failure always did, and the pair counts one
  `claimFailures`. A job handed over again whose result this end keeps is **not
  run twice**: the kept result is posted. `WakeReport` gained `claimsLost` and
  `jobsHandedOverAgain`, `JobRunner` gained `holding(out, cap)`,
  `holdsResultFor(id)` and `handedOverAgain()`, and `mm::kClaimHoldingMax` and
  `mm::kMaxClaimRequestLen` are the two bounds a client sizes its request buffer
  by. **`loop()` gained `holding` and nothing else**: its next poll's claim is
  the second claim already.
- **What it buys, 3: a reply comes home the way the request went out**
  (p1.21-71). A repeater answers a direct request along the `out_path` it has
  stored for that client and **floods** the reply when it has none, and it stores
  one only from a PATH packet the client sends it — so until now **every** reply
  to an exit node was a flood, and a trace said nothing about the way an answer
  would take. Implement `IMesh::tellTheWayBack()` and the library tells your
  repeater the way home before every login that goes out direct, once more when a
  reply came home flooded all the same, and before the first send of a job that
  reuses a session whose claim named another path:
  `docs/library.md` §3.9 is what to send (the job's path reversed, at its own
  width; the empty path for a pair of no hops) and `WayBack::clearMs` is your own
  figure for how long it needs to clear the hops. It is one packet inside the
  login's own slot of the airtime budget, counts **no transaction** and is **not
  a command**: nothing awaits it and nothing retries it. `MeshReply` gained
  `route` (`mm::ReplyRoute`: `NotKnown`, `Direct`, `Flood`) — fill it at every
  reply you hand over and the job's log says how each one came; `NotKnown` is the
  default and is never read as *flooded*. `RepeaterSession` gained the path a
  session was opened along (`hasPath`, `pathLen`, `path`, `samePathAs`) and
  `SessionStore::put` gained three **defaulted** parameters for it, so a caller
  that passes nothing still compiles. **Nothing of the wire moved**, and how a
  reply came is in the job's log only.
- **Did a `MeshReply` constant move?** **No.** `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, at the same MeshCore pin. `MeshReply` gained the `route`
  field above, which is one byte after `traceFinalSnr` and is not a size anybody
  asserts on.
- **Did the fixtures' manifest commit move?** **No**, still `28daabd`, and no
  existing fixture's bytes changed. Four envelopes **wait** in
  `tests/fixtures/contracts-ahead/` (§9.1) for meshmaster.dk's pile 4.47:
  `ClaimRequestLeft.json`, `JobResultReplyWaiting.json`,
  `ClaimRequestHolding.json` and `ClaimRequestHoldingNothing.json`. The wire
  moved only by three optional members, each left out when it has nothing to
  say, so **a server that has never heard of them answers an older exit node
  exactly as before** and this library reads a reply without `jobsWaiting` as
  *nothing waits*. One caveat that is the server's and not the library's: a
  server from before meshmaster.dk's task p4.47-254 reads `holding` and hands
  nothing back on it, which is today's behaviour and not a regression.
- **The version and the pin:** `agent-core` 0.7.6; MeshCore
  `companion-v1.18.0`, `81dbae59`.

## v0.7.5

Nothing yet.

## v0.7.4

Nothing yet.

## v0.7.3

Pile 1.16 (`tasks/phase-1.16/`), in progress. **`agent-core` 0.7.3** in the three
manifests; the contract fixtures moved to meshmaster.dk **`28daabd`** (95 files,
from `v0.7.2`'s `461469e`, 79) and the companion frame fixtures are the same 46
files, byte for byte, at that same commit; MeshCore is still
**`companion-v1.18.0`, `81dbae59`**; `kMeshReplyDataCap` 184 and `kMeshPathCap`
64, unmoved. **Nothing of yours stops compiling and nothing of yours has to
change.** The four questions:

- **Did a method move?** **No.** Nothing of `IMesh`, `IUplink`, `IPlatform`,
  `IClock`, `IJobExtension`, `JobContext`, `ResultWriter`, `TextOut`, `Backoff`,
  `WakeState` or `IRetained` moved.
- **Did a `MeshReply` constant move?** **No.** `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, at the same MeshCore pin.
- **Did the fixtures' manifest commit move?** **Yes**, `461469e` → `28daabd`
  (the sync of 19 November, and p1.16-62, which pointed the tests at what it
  brought), and **no record lost a member and no existing file's bytes changed**.
  Sixteen files were added. Six of them are envelopes this repository had already
  written for itself from the lines of meshmaster.dk's tasks 239 and 244, and
  every one came across **byte for byte**: `NeighboursResultTotal.json`,
  `HeartbeatUpdate.json`, `AgentHeartbeatUpdate.json`, `UpdateAsk.json`,
  `HeartbeatReplyUpdate.json` and `UpdateResult.json` — the wire of v0.7.2's
  neighbours count and of the update, the contract now rather than a promissory
  note. The other ten belong to a unit of meshmaster.dk's and nothing of this
  library reads them. The **companion** frame fixtures and the firmware-manifest
  fixtures are the same bytes at the new commit: no MeshCore bump in this pile.
- **The version and the pin:** `agent-core` 0.7.3; MeshCore
  `companion-v1.18.0`, `81dbae59`.

## v0.7.2

Piles 1.13 and 1.15 (`tasks/phase-1.13/`, `tasks/phase-1.15/`). **`agent-core`
0.7.2** in the three manifests; the contract fixtures and the companion frame
fixtures are unmoved, and so is MeshCore (**`companion-v1.18.0`, `81dbae59`**).
What moved is the kept image (`docs/library.md` §5.1), in the one direction that
costs you nothing — **`kKeptImageVersion` is 2, and version 1 is still read** —
and **the neighbours result, which now carries the repeater's own count**. That
second one is the only thing in this release that can stop your tree compiling,
and only if you write that result yourself.

- **Did a method move?** **No.** Nothing of `IMesh`, `IUplink`, `IPlatform`,
  `IClock`, `IJobExtension`, `JobContext`, `ResultWriter`, `TextOut`, `Backoff`,
  `WakeState` or `IRetained` moved. **One method was added to `IUplink`, with a
  body** (p1.15-61): `postUpdateResult(updateId, body, len, notFound&)`, which is
  `POST /agent/v1/updates/{id}/result`. It has a default that answers false, so
  **nothing of yours stops compiling** and the loop only ever calls it for a
  consumer that gave it an `IUpdateProvider` — the one way a call can be added to
  that seam without breaking every tree that pins it (`docs/library.md` §10).
  Three reads were **added**:
  `AgentLoop::pendingBatchCount()` and `pendingBatchId()` — the batch that has
  gone out and is still waiting for an answer — and `ObservationRing::oldestSeq()`.
  A fourth is added by p1.15-60: **`AgentLoop::postWhatWaits()`**, which gives the
  results the buffer holds and one observation batch their one try before a
  restart this firmware asks for on purpose, and returns an `AgentLoop::Posted`
  saying what went out (`docs/library.md` §6). A fifth is added by p1.15-61:
  **`AgentLoop::setUpdateProvider()`**, beside `setHeartbeatObserver()` — a
  consumer that can be updated from the server hands the loop an
  **`mm::IUpdateProvider`** and the loop carries three things between it and the
  server: the heartbeat's new optional `update` member, the ask a reply may carry,
  and the one result it posts until it is taken (`docs/library.md` §6.5). A
  consumer that calls none of these is unaffected.
  **One free function of `agent/JobResults.h` did move**, and it is not one of the
  interfaces: `writeNeighboursResult(neighbours, count, out, cap)` is now
  `writeNeighboursResult(neighbours, count, total, out, cap)` (p1.15-56). The
  runner fills it in for you, so a consumer that runs `neighbours` through
  `JobRunner` gets the new member for nothing; one that writes the result itself
  passes the count the repeater gave in the last page it read.
- **Did a `MeshReply` constant move?** **No.** `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, at the same pin, and no airtime arithmetic moved.
- **Did the fixtures' manifest commit move?** **No, and the wire grew a member
  all the same.** An observation batch is the bytes it always was, and the
  `clientId` the server de-duplicates on is the one it always was; what changed
  is that a **sleep no longer loses it** (p1.13-55): a batch that went out and was
  not answered now goes out again under the id it was built with after a deep
  sleep, which is what keeps the server from storing the same adverts at every
  wake. The **neighbours result carries `total`** (p1.15-56), the count the
  repeater says it has, so that a listing which stopped at a lost page can be told
  from a whole one — the server took the short one for all there were and counted
  the rest as gone. The manifest commit is unmoved because meshmaster.dk's own
  side of it (its task 239) may land after this release; the sample is
  `tests/fixtures/contracts-ahead/NeighboursResultTotal.json` until the next sync
  brings the real file, which must be the same bytes (`docs/library.md` §9.1).
  `NeighboursResult.json` itself is untouched: a result with no `total` is what
  every exit node sent before this release, and the server still reads it.
  **The heartbeat grew its second optional member and the protocol grew a route**
  (p1.15-61): `update`, last of all, written only for a consumer that gave the
  loop an `IUpdateProvider`, and `POST /agent/v1/updates/{id}/result` with the
  bytes `mm::writeUpdateResult` makes. A consumer that gives no provider sends the
  heartbeat it sent before, **byte for byte**, reads no ask and makes no call.
  Two more structs and one more small interface came with it —
  `mm::HeartbeatUpdate`, `mm::UpdateAsk` on `HeartbeatReply`, `mm::UpdateResult`
  and `mm::UpdateJournal` — all additive. The five samples are
  `tests/fixtures/contracts-ahead/` until the next sync brings the real files
  (`docs/library.md` §9.1).
- **The version, and the MeshCore pin.** `agent-core` **0.7.2** against MeshCore
  **`companion-v1.18.0`** (`81dbae59`).

**The kept image is version 2** (p1.13-55). It appends one block — 40 bytes of
the pending batch's client id, last of all — and uses version 1's `reserved`
header field for how many of the adverts that batch holds. Two things follow for
a consumer that keeps images across an update:

- **The image in your store is read, not refused.** A version 1 image is taken
  as an image with no batch pending, so the update costs you neither the result
  it kept nor the adverts it held. Any *other* version is still refused whole,
  counted in `keptImagesRefused()`, and written over by the next wake.
- **`mm::kMaxKeptImageLen` is the figure to size your scratch and your store by**
  — the largest image this library can write, **19 368** bytes: a full result
  buffer, a full ring and a pending batch's id. It is a constant so that it moves
  when the library moves; `docs/library.md` §6 step 8 uses it in place of the
  "about 19.5 kB" a reader used to have to add up.

## v0.7.1

Pile 1.11 (`tasks/phase-1.11/`), in progress. **`agent-core` 0.7.1** in the three
manifests; the contract fixtures moved to meshmaster.dk **`461469e`** (79 files,
from `v0.7.0`'s `299df66`, 78) and the companion frame fixtures are still
**`f518ebd`** (46); MeshCore is still **`companion-v1.18.0`, `81dbae59`**;
`kMeshReplyDataCap` 184 and `kMeshPathCap` 64, unmoved. **Nothing of yours stops
compiling and nothing of yours has to change**: one struct grew three members,
each with a default, and the wire grew two optional ones. The four questions:

- **Did a method move?** **No.** Nothing of `IMesh`, `IUplink`, `IPlatform`,
  `IClock`, `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut` moved, and
  neither did `Backoff` or `WakeState`. **Three members were added to
  `mm::JobReport`** and nothing of yours has to know about them:
  `hasClock`, `repeaterClockS` and `agentClockS` (p1.11-53, `docs/library.md`
  §6.4) — the four bytes a login reply begins with, which are the repeater's own
  clock, and this board's own time at the same moment. `JobRunner` fills them for
  every job that made a login of its own and was answered, so **you get them for
  nothing**; a `JobReport` you write yourself sends neither number unless you set
  `hasClock`, which is what every consumer built before this does.
  Two things your mesh already decides now decide a reading as well:
  `IMesh::answersLocally()` true means the door at your end answered the login,
  so there is no repeater's clock to report, and `IClock::hasTime()` false means
  there is no second number to put beside the first.
- **Did a `MeshReply` constant move?** **No.** `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, at the same MeshCore pin, and no airtime arithmetic
  moved: the pair costs **no request and no airtime**, because the four bytes
  were already in every login reply this library read.
- **Did the fixtures' manifest commit move?** **Yes**, `299df66` → `461469e`
  (p1.11-53, the commit that has meshmaster.dk's p4.37-210), and **no record lost
  a member and no existing file's bytes changed**. One file was added,
  `JobResultReportWithClock.json`: the result envelope with `repeaterClockS` and
  `agentClockS` last of all, after `loggedInAs`. Both are optional, both are
  `long?` on the server, and they are accepted **together or not at all** — one
  alone is a `400` on `repeaterClockS`, and either outside `0..4294967295` is a
  `400` too. A result that carries neither is read exactly as it was. The
  **companion** frame fixtures did not move: no MeshCore bump in this pile.
- **The version and the pin:** `agent-core` 0.7.1; MeshCore
  `companion-v1.18.0`, `81dbae59`.

## v0.7.0 — only a login reply answers a login, a line that cannot be asked twice, and nothing of ours left behind

Pile 1.10, tasks 38 to 50 (`tasks/phase-1.10/`), released by task 51.
**`agent-core` 0.7.0** in the three manifests; the contract fixtures moved to
meshmaster.dk **`299df66`** (78 files, from `v0.6.0`'s `42e4d45`, 77, by way of
`cd872a7`) and the companion frame fixtures are still at **`f518ebd`** (46);
MeshCore is still **`companion-v1.18.0`, `81dbae59`**; `kMeshReplyDataCap` 184
and `kMeshPathCap` 64, unmoved. **This is a bump to read before taking**: the
manifest moved, four free functions changed shape, three names were removed and
one airtime constant changed its value. The four questions:

- **Did a method move?** **Yes**, in five ways, and only the third and fourth
  can stop your tree compiling:
  - **`IMesh` gained three methods**, every one `virtual` **with a body**, so a
    consumer's tree compiles untouched and a mesh that overrides nothing behaves
    exactly as it did: `floodPathHashSize()`, the width this mesh's floods go
    out at, defaulting to **2** (task p1.10-39); `answersLocally()`, true from a
    `beginJob` for a repeater your mesh reaches by something other than the mesh
    until that job's `endJob`, defaulting to **false** (p1.10-40); and
    `answersLocallyFor(const char* publicKeyHex)`, the same door asked for a key
    before any job has begun, so that a wake can price what it has not started,
    also **false** (p1.10-43). The two local-door methods must agree. Nothing of
    `IMesh` was removed or changed shape.
  - **`AgentLoop::restore` took a second argument, with a default**:
    `bool restore(const WakeState&, uint32_t awayMs = 0)` (p1.10-42), the
    milliseconds between that `state()` and this `restore()` on a clock that ran
    through the sleep. `restore(s)` with one argument is **exactly** the call it
    was. `WakeState` did not move: same 76 bytes, same `kVersion` 1, so the blob
    in your NVS still restores.
  - **Four free functions changed shape.** `mm::parseOwnerInfoFirmware(data,
    len, char*, cap)` is gone and `mm::parseOwnerInfo(data, len,
    mm::OwnerInfoReply&)` is in its place; `mm::writeStatusResult` takes
    `const mm::OwnerInfoReply* owner` where it took `const char* firmware`; and
    `mm::readsFirmwareVersion(job)` is now `mm::readsOwnerInfo(job)`, with the
    credential class no longer part of the answer (all three p1.10-45).
    `mm::loginMaterialFor` took a second parameter, `bool answeredLocally`
    (p1.10-41). Each is a compile error only if you call it yourself, which a
    consumer has no reason to: `JobRunner` is the one caller of all four.
  - **Three names of `agent/LoginSequence.h` were removed** (p1.10-47):
    `mm::ProbeAnswer::Refused`, `mm::LoginVerdict::probeRefused` and
    `mm::kProbeAnsweredRefused`. Nothing of MeshCore at the pin refuses a login
    — `handleLoginReq` answers `RESP_SERVER_LOGIN_OK` or `return 0` — so the
    blank login of the rotation path is **answered or silent**, and what used to
    make the third value was a response that is not a login reply, which is now
    dropped. The **wire** is unchanged: `LoginSilentResult.probeAnsweredAs` still
    admits `refused` for an agent whose companion emits `PUSH_CODE_LOGIN_FAIL`.
  - **One member and five free functions were added**, and nothing of yours has
    to know about any of them: `mm::JobReport::loggedInAs`, written **last** in
    the envelope and absent on the wire when it is nullptr (p1.10-46);
    `mm::servedWholeAtGuest` and `mm::guestIsEnough` (`agent/JobEnvelopes.h`,
    p1.10-46); and `mm::cliPrefixFor`, `mm::cliLineTakesPrefix` and
    `mm::cliReplyBehindPrefix` (`agent/CliReplies.h`, p1.10-49), whose only
    caller is the library.

  **Nothing of `IUplink`, `IPlatform`, `IClock`, `IJobExtension`, `JobContext`,
  `ResultWriter` or `TextOut` moved**, and neither did `Backoff` or `WakeState`.
- **Did a `MeshReply` constant move?** **No.** `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, at the same MeshCore pin. **Two pieces of airtime
  arithmetic did move**, which a consumer that prices a wake sees in its own
  numbers rather than in a compile error: `mm::kTransactionsForAclRestore` is
  **2** and not 1, and `mm::transactionsFor("acl.set", …)` answers 2 — both out
  of the new `mm::kTransactionsForOwnEntryWrite`, the line and the blank login
  that checks it (p1.10-48) — and `mm::transactionsFor("status", class)` is **2
  at every class** where it was 1 below `acl` (p1.10-45). So
  `mm::transactionsOf()` prices any job that may write this key's own entry one
  transaction higher than before; if your wake refuses jobs by that figure, give
  it one more.
- **Did the fixtures' manifest commit move?** **Yes**, twice — `42e4d45` →
  `cd872a7` → `299df66` — and **no record lost a member**. `cd872a7`
  (p1.10-45) added `JobResultReportAtGuest.json` and put `nodeName` and
  `ownerInfo` into `StatusResult.json` and `JobResultReport.json`, both optional;
  `299df66` (p1.10-50) added no file and changed three, and changed no shape:
  `JobTimeouts.json`, `ClaimedJob.json` and `ClaimResponse.json` now say
  `perHopMs: 8000` and `loginMs: 16000`, which is meshmaster.dk's own p4.32-187
  doubling the two timeouts a claim carries. The library reads both off the claim
  and always has, and `ClaimedJob`'s defaults for a claim with no `timeouts`
  member are unchanged (4 000 and 8 000) — so what moved for you is **the wait**
  and not the code: a flood waits 32 s against meshmaster.dk now, and a lease
  estimate built on the old numbers is half of what a job will take. The
  **companion** frame fixtures did not move: no MeshCore bump in this pile.
- **The version and the pin:** `agent-core` 0.7.0; MeshCore
  `companion-v1.18.0`, `81dbae59`.

What a consumer changes: **nothing it must**, unless it calls one of the four
free functions above or drives `loginSequence()` itself. What it should read
first is the three doors this pile opened for a consumer that is **not** this
board — a local door (p1.10-40, 41, 43) and a sleep (p1.10-42) — and, if it
implements `IMesh` at all, the paragraph on `answersLocallyFor`. The thirteen
tasks, each with what it moves and why:

- **Nothing of ours left behind** (task p1.10-50; meshmaster.dk's p4.33-191 is
  the server's half). **The fixture manifest moved**, which is the dangerous one
  of the four: `tests/fixtures/contracts/MANIFEST.txt` now names meshmaster.dk
  `299df66` rather than `cd872a7`, the commit that has 191. **No record changed
  shape** - what moved in those bytes is meshmaster.dk's own task p4.32-187,
  which doubled the two timeouts a claim carries: `JobTimeouts.json`,
  `ClaimedJob.json` and `ClaimResponse.json` now say `perHopMs: 8000` and
  `loginMs: 16000`. The library reads both off the claim and always has, and
  `ClaimedJob`'s own defaults are unchanged (4 000 and 8 000, for a claim that
  carries no `timeouts` member at all) - so what this moves for you is the
  **wait**, not the code: a flood waits 32 s against meshmaster.dk now, and a
  lease estimate built on the old numbers is half of what a job will take.
  Nothing else of a pin moved - not a method of `IMesh`, `IUplink`, `IPlatform`,
  `IClock`, `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut`, not
  `kMeshReplyDataCap` or `kMeshPathCap`, and **no constant changed its value**.

  **What moved behind it**: the claim's `acl` level may now be **0**, and that is
  not a level to put an entry back to but *this key should hold nothing here*. An
  admin-password login writes this unit's key into the repeater's access list at
  **admin** and saves it to flash, so where there is no grant of ours to put back
  nothing had ever taken that entry off - a guest association whose exit node
  carries the daily configuration read at admin, a flow that stopped before its
  grant, a one-off admin job through an exit node with no association. The
  session's last command is now `setperm <own key> 0` instead of a restore, sent
  once and checked with the same blank login (task p1.10-48, where a check
  answered at **guest** is the confirmation that the key is off), and then the
  session is **gone with the entry**: the entry *is* the session on stock
  firmware, so there is none left to keep. A `config.read` says what became of it
  in the same `aclRestored` the restore uses.

  **What it costs you**: nothing new in the estimate -
  `mm::transactionsOf()` asks whether the claim carried a level and not what the
  level was, so it has always priced this - but **one transaction more on the air**
  for an admin job through a pair that holds no grant, where that job sent no
  `setperm` at all before. At the default schedules that is one more transaction a
  day per repeater whose primary is a guest pair.

  **Three types send nothing**, and the reasons are the restore's own: a job that
  ended in silence (a line sent now would go into the same silence, and no login
  takes an entry off, so the log says the key may still be at admin and names the
  job that will take it), a `reboot` (no session after it, and a line before it
  would make the command unanswerable) and an `acl.set` on our own key, where the
  command **is** the level. **Two claims are refused**, and both are a claim
  meshmaster.dk does not send: a level of 0 on a job of any class but `admin`
  (a blank login answered above the grant is put back by the job that made it,
  and that is no evidence this key should hold nothing), and a level of 0 on a
  job your mesh answers **locally** - a unit logs in to its own repeater as the
  repeater it is, so taking that key off would be the repeater forgetting itself,
  with nothing on the other side of the line to put it back. So if your `IMesh`
  has a local door, `answersLocally()` is now read by the restore as well as by
  the pacing: it must be true for the whole of a local job, as it already had to
  be. [`docs/library.md` §3.5 and §3.7](docs/library.md) are the pages.

- **A console reply belongs to its line** (task p1.10-49). **Nothing of a pin
  moved** - not a method of `IMesh`, `IUplink`, `IPlatform`, `IClock`,
  `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut`, not
  `kMeshReplyDataCap` or `kMeshPathCap`, not the fixture manifest (still
  meshmaster.dk `cd872a7`), and no constant changed its value. **Nothing of
  yours stops compiling, and nothing is asked of your `IMesh`** - three
  functions were *added* to `agent/CliReplies.h` (`cliPrefixFor`,
  `cliLineTakesPrefix`, `cliReplyBehindPrefix`) and the library is their only
  caller.

  **What moved behind it**: a CLI reply carries no tag, so the first text of CLI
  data from the peer while one was awaited was the answer - whatever it
  answered. The library now puts the **two-character prefix `handleCommand`
  reflects** on every console line, counted out per line and per try, and only a
  reply that carries this line's own is its answer; another prefix or none is a
  late reply, dropped with a line in the job's log while the wait goes on. The
  reply reaches the rest of the library with its prefix taken off, so
  `cliReplyValue`, `cliReplyIsConfirmed`, the apply engine and the password echo
  see exactly what they saw before.

  **The one thing to know if you call `IMesh::sendCli` yourself** (an
  `IJobExtension` that sends console lines, or a mesh that logs what it sends):
  the text handed to `sendCli` may now begin with three characters that are not
  part of the command, and the reply it is matched against begins with the same
  three. A repeater whose login reply named no `FIRMWARE_VER_LEVEL`, or a level
  below 1, gets its lines exactly as it got them before - the level is in that
  reply only since `repeater-v1.9.0`, seven months after the prefix, so any
  level at all means the prefix is reflected and none cannot be told from an
  older repeater that would run it. Four kinds of line still go bare, and each is
  a reading of the firmware: a line of two characters or fewer
  (`strlen(command) > 4` is the firmware's own condition, and the region
  loader's terminator is one space), `region` and `region def …` (their reply is
  `RegionMap::exportTo(reply, 160)`, the whole of the repeater's reply window),
  a line nobody awaits a reply for (the reflected prefix alone is a non-empty
  reply) and an escape line that ends a mode the firmware reads before it reads
  a prefix. [`docs/library.md` §3.8](docs/library.md) is the page and the table.

- **A line that cannot be asked twice** (task p1.10-48; meshmaster.dk's
  p4.32-188 and p4.32-189 are the server's half). **Nothing of a pin moved** -
  not a method of `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`,
  `JobContext`, `ResultWriter` or `TextOut`, not `kMeshReplyDataCap` or
  `kMeshPathCap`, not the fixture manifest (still meshmaster.dk `cd872a7`) - and
  nothing of yours stops compiling. **One constant of `agent/Airtime.h` changed
  its value**, which a consumer that prices a wake will see in its arithmetic:

  - `mm::kTransactionsForAclRestore` is **2**, not 1, and
    `mm::transactionsFor("acl.set", ...)` answers 2 rather than 1. The new
    `mm::kTransactionsForOwnEntryWrite` is where both come from: the line, and
    the blank login that checks it when the line is not answered. So
    `transactionsOf()` prices any job that may send that line - every job
    through a pair with a grant, which is where the restore is counted - **one**
    transaction higher than before. If your wake refuses jobs by
    `transactionsOf()`, give it one more. A repeater that answers the line still
    spends the one transaction EXIT-NODES §7 prices, and the second round a
    check answered at admin leads to is beyond the estimate exactly as the
    login's second try always has been.

  **What moved behind it**: `setperm <own key> <level>` is the session's own
  level on stock firmware (the login table *is* the access list), so once the
  line has run this key is no longer admin and `onPeerDataRecv` drops every
  further console line from it without a word - the retry cannot be answered. The
  library now sends that line **once**, in the grant (`acl.set` on our own key)
  and in the restore alike, and reads back what it did with a **blank login**:
  answered at the level asked for is *confirmed, by the login and not by an
  "OK"*; answered at admin means the line never arrived, so it goes once more and
  is checked once more (two rounds at most); a level-0 line answered at guest is
  the confirmation that the key is off; and a silence confirms nothing. A
  confirmed grant of our own key now **keeps no session**, so the verify that
  follows logs in by key - the restore keeps its session as before. meshmaster.dk
  lost 20 of 52 grants and found one association *elevated* seven times in 39
  days for want of this. [`docs/library.md` §3.7](docs/library.md) is the page.

- **Only a login reply answers a login** (task p1.10-47; meshmaster.dk's
  p4.32-186 is the server's half). **Nothing of a pin moved** - not a method of
  `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`, `JobContext`,
  `ResultWriter` or `TextOut`, not `kMeshReplyDataCap` or `kMeshPathCap`, not the
  fixture manifest (still meshmaster.dk `cd872a7`). **Two things of
  `agent/LoginSequence.h` are gone**, and both are a compile error in your tree
  only if you drive `loginSequence()` yourself:

  - `mm::ProbeAnswer::Refused` and `mm::LoginVerdict::probeRefused`. The blank
    login of the rotation path is **answered or silent**, because nothing of
    MeshCore at the pin refuses a login (`handleLoginReq` answers
    `RESP_SERVER_LOGIN_OK` or `return 0`, and so do `simple_room_server` and
    `simple_sensor`); what used to produce the third value was a response that is
    not a login reply, which is now dropped.
  - `mm::kProbeAnsweredRefused`. `mm::probeAnsweredAs(verdict)` is the role's
    `permissionName` and nothing else. The **wire** is unchanged:
    `LoginSilentResult.probeAnsweredAs` still admits `refused` for an agent whose
    companion emits `PUSH_CODE_LOGIN_FAIL`, and `writeLoginSilentResult` still
    writes whatever string it is given.

  **What moved behind them**: a login is awaited with tag 0 - *the next response
  from this peer* - because `handleLoginReq` stamps its reply with the repeater's
  own clock where `handleRequest` reflects ours, so on that wait your mesh hands
  the runner the late reply to the request that had just timed out. The runner
  now **drops a response that is not a login reply and waits on** - by a tag this
  job sent, which is how an empty neighbour page (four zero bytes, which
  `parseLoginReply` reads as *login ok, permissions 0*) is caught, and by the
  parse otherwise - and the login is then *no reply*, with the second try as for
  any silence. So no login the repeater did not answer is reported
  `unauthorized` any more: `LoginTry::Refused` is a login answered **below the
  class it was for** and nothing else. Nothing is asked of your `IMesh`: the rule
  is in the library precisely so that a mesh which filters nothing is as safe as
  one that does. meshmaster.dk parked ten working ACL associations as *the ACL
  entry is gone* for want of it on 12 November 2026.
  [`docs/library.md` §3.6](docs/library.md) is the page.

- **A guest answer the job can use** (task p1.10-46). **Nothing of a pin moved**
  - not a method of `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`,
  `JobContext`, `ResultWriter` or `TextOut`, not `kMeshReplyDataCap` or
  `kMeshPathCap`, not the fixture manifest (still meshmaster.dk `cd872a7`) - and
  nothing of yours stops compiling. **What a result can now carry is one member
  more**, and two free functions are new:

  - `mm::JobReport::loggedInAs` (`agent/JobEnvelopes.h`), written **last** in the
    envelope after `failedAt`, as `JobResultReport`'s own parameter order has it.
    `JobRunner` fills it; the fixture is `JobResultReportAtGuest.json`. nullptr -
    absent on the wire - is every result that ran at the class it asked for,
    which is what an exit node built before this sends and what the server reads
    exactly as it did.
  - `mm::servedWholeAtGuest(type)` and
    `mm::guestIsEnough(type, credentialClass, grantedRole)`
    (`agent/JobEnvelopes.h`): `JobTypes.ServedWholeAtGuest` and
    `GuestIsEnough.Covers` of `MeshMaster.Contracts`, so the firmware, the .NET
    agent and the server read one rule.

  **What moved behind them**: a login at class **`acl`** answered **below
  `read-only`** - on stock firmware *guest*, which is what the repeater answers
  when the ACL entry this exit node's key was granted is gone or demoted - no
  longer loses the reading along with the login for the two types a guest login
  serves **whole**. `MyMesh::handleRequest` checks no permission at all for the
  status request ("guests can also access this now") or for the neighbour
  request, so a `status` or a `neighbours` job runs on the session it was given
  and reports `ok` with the data and the tier. The login is still the evidence it
  was: the server moves the association exactly as it moves it for the
  `unauthorized` carrying the same tier. **Everything else is judged as before** -
  `telemetry` is masked to the base channels for a guest sender and stays
  `unauthorized` with `writeLoginBelowClassResult`, a `get` is admin's, and every
  class but `acl` is what it was. The session is still never held above its
  level, so the `telemetry` grouped with such a read logs in afresh and a
  grouped pair costs two logins where one at the class it asked for costs one.
  [`docs/library.md` §6.3](docs/library.md) is the page.

- **The owner-info reply is kept whole, and asked for at every class** (task
  p1.10-45). **The fixture manifest moved** - `tests/fixtures/contracts` is now
  copied from meshmaster.dk `cd872a7` - and **three free functions of the library
  changed shape**, which is a compile error in your tree if you call them
  directly (no method of `IMesh`, `IUplink`, `IPlatform`, `IClock`,
  `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut` moved, and neither
  `kMeshReplyDataCap` nor `kMeshPathCap` did):

  - `mm::parseOwnerInfoFirmware(data, len, char*, cap)` is gone, replaced by
    `mm::parseOwnerInfo(data, len, mm::OwnerInfoReply&)` (`agent/ReplyCodec.h`),
    which splits `REQ_TYPE_GET_OWNER_INFO`'s reply at its **first two** newlines:
    the firmware version, the node name, and the owner info as the rest of the
    reply verbatim - `set owner.info a|b` stores a line break, so the third line
    may carry newlines of its own. `kMaxNodeNameLen` (31) and `kMaxOwnerInfoLen`
    (119) are the firmware's own `node_name[32]` and `owner_info[120]`; a longer
    line is kept, cut, with `nodeNameCut` / `ownerInfoCut` set.
  - `mm::writeStatusResult(…, const char* firmware, …)` now takes
    `const OwnerInfoReply* owner` in that place (`agent/JobResults.h`).
    **nullptr** is a read that made no owner-info request and writes none of the
    three fields; a line the reply carried **empty** is written as `""` rather
    than left out, because at the other end an empty reading is stored and an
    absent one is not.
  - `mm::readsFirmwareVersion(job)` is now `mm::readsOwnerInfo(job)`
    (`agent/JobEnvelopes.h`) and **the credential class is no longer part of the
    answer**: the claim's `StatusPayload.version` is the whole of it.
    `mm::transactionsFor("status", class)` is therefore **2 at every class** and
    not 1 below `acl`, so a guest-class status read is priced one transaction
    higher than it was; `transactionsOf` still takes it back to 1 for a claim
    that said the reply is not wanted.

  **What moved behind them**: a `status` read makes the owner-info request at
  **any** class the job goes at, because `MyMesh::handleRequest` checks no
  permission at all for that request and its reply carries the node name and the
  owner info as well as the version - which meshmaster.dk now shows on every
  repeater page (its task p4.30-181). The result carries `nodeName` and
  `ownerInfo` beside `firmware`. **One repeater is not asked**: a login reply
  that said `FIRMWARE_VER_LEVEL` below 2 (`kOwnerInfoVerLevel`) does not know the
  request and would answer it with silence, so it is skipped and the job's log
  says why; a job that reused an earlier job's session was told no level, and not
  knowing is not a reason to skip. A job your mesh answers locally
  (`answersLocally`) follows the same rule and spends no airtime on it.

- **An empty `get` reply is a value, not a raw line** (task p1.10-44). **Nothing
  of a pin moved** - not a method of `IMesh`, `IUplink`, `IPlatform`, `IClock`,
  `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut`, not
  `kMeshReplyDataCap` or `kMeshPathCap`, not a fixture, not the version - and
  nothing of yours stops compiling. What moved is **what one free function
  reads**: `mm::cliReplyValue` (`agent/ConfigRead.h`) now reads a **bare `>` as
  the empty value** rather than as "not a `get` reply". `CommonCLI::handleGetCmd`
  prints every key it knows with one `sprintf(reply, "> %s", ...)`, so a key
  whose value *is* the empty string - an unset `guest.password`, an unset
  `owner.info` - answers `"> "`, which `JobRunner`'s `trimInPlace` makes `">"`;
  that used to be kept as a `raw` line and the key left out of the snapshot.
  `">"`, `"> "` and `">  "` now all give `""`, a value keeps every space inside
  it, and `">240"` with no space at all is still nullptr. **Where you will see
  it**: a `config.read` or a `config.apply` re-read of a key with an empty value
  carries that key in `values` (or `reRead`) as `""` instead of in `raw` (or
  `reReadRaw`) - the same thing the .NET agent carries since meshmaster.dk's task
  p4.23-165 (`CliReplies.ValueOf`), so the two agents' snapshots of one repeater
  agree. It matters because meshmaster.dk reads an **empty** `guest.password` as
  *this repeater has no guest password* and clears the stored one: through this
  library that answer never arrived as a value, so a guest password taken off a
  repeater stayed stored on the server until somebody cleared it by hand. Nothing
  was ever stored *wrongly* - absent was read as "not known", never as "none" -
  so this closes a gap and does not fix a fault.

- **A job your mesh answers locally is *priced* as local by a wake, not as air**
  (task p1.10-43). **One method was added to `IMesh`**, `virtual` **with a body**
  — `bool answersLocallyFor(const char* publicKeyHex) const`, defaulting to
  **false** — so a consumer's tree compiles untouched and a mesh that overrides
  nothing is priced exactly as it was. It is the door of `answersLocally()` (the
  entry below) asked for a **key**, before any job has begun, because the caller
  that needs the answer is the one which prices a claimed job before it runs it:
  `answersLocally()` is true only from a `beginJob` to its `endJob`, so the wake
  could not ask it. The two must agree — `answersLocallyFor(k)` is true exactly
  when a job begun for `k` would make `answersLocally()` true — and on the first
  consumer both are the one comparison `beginJob` already makes. What changed
  behind it: `AgentLoop::wakeJobs` prices a job the mesh answers locally at **its
  reply waits**, with no airtime gaps and at **0 transactions**, and reports that
  figure (*… needs about 272 s, answered without the air*) when the wake is too
  small even for that; a job that is **not** local is priced exactly as before,
  to the second. `AgentMesh` keeps the default: the Heltec has no local door.
  **For the first consumer this is the fix of a refusal that had not happened
  yet**: a 34-line `config.read` of a repeater-v2 unit's own repeater was priced
  at 34 × (20 s + 8 s) = **952 s** of air it was never going to use, against an
  exchange bound of 1 200 s — 248 s of margin on the dearest job that unit runs,
  so a shorter bound, a longer key list or a larger `minGapSeconds` from the
  server would have refused in seconds, at no transaction, the very job task
  p1.10-40 made fast. The same read is now priced at 272 s, and its transaction
  price is 0, so a wake with no air left in its cap can still run it. **Nothing
  else of a pin moved**: not `IUplink`, `IPlatform`, `IClock`, `IJobExtension`,
  `JobContext`, `ResultWriter` or `TextOut`, not `JobReport`, not
  `kMeshReplyDataCap` or `kMeshPathCap`, not a fixture, not the version. A
  consumer that overrides `answersLocally()` should override this one too and
  from the same state: left at the default, its local jobs keep being *priced* as
  air (and still **run** off it), which is the behaviour it has today.

- **A wait counts the sleep: `restore()` is told how long the board was away**
  (task p1.10-42). **No method of `IMesh`, `IUplink`, `IPlatform`, `IClock`,
  `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut` moved**, and nothing
  of yours stops compiling: what moved is `AgentLoop::restore()`, which took a
  **second argument with a default** - `bool restore(const WakeState&, uint32_t
  awayMs = 0)`. `awayMs` is the milliseconds between that `state()` and this
  `restore()`, on a clock that ran through the sleep; **you** measure it, because
  the only clock this library has is `millis()` and the sleep kills it. Every
  duration of a `WakeState` is now re-based against the new clock *after* that
  time is taken off it: the hold is what is left of `holdForMs` and never less
  than nothing - a backoff or a Retry-After alike, since either way the server
  asked for a number of seconds of **real** time - and `failingForMs` is longer
  by it. `restore(s)` with one argument still means *no time passed* and is
  **exactly** the behaviour it had before, which is what a power-on wants and
  what a consumer that cannot measure its sleep should keep passing. `WakeState`
  itself did not move: same 76 bytes, same `kVersion` 1, so the blob in your NVS
  still restores. **For a consumer that sleeps this is the fix of a silence**: on
  8 November 2026 the first repeater-v2 unit woke every fifteen minutes all night
  and meshmaster.dk heard it on about every sixth wake, because a 30 s hold was
  spent five or six seconds at a time - one failed call bought about ninety
  minutes of quiet at fifteen-minute wakes, six hours at hourly ones, and a whole
  day at the backoff's two-minute ceiling. One consequence to know about: with
  the time away counted, `failingForMs` can now reach the reboot guard's ninety
  minutes on a board that sleeps, so `report.rebootWanted` and `rebootWhy` will
  be set where they never were. **Nothing restarts because of it** - in one-wake
  mode the guard is told and not taken, as it always was - but if you act on that
  flag, this is the release in which it starts arriving. Nothing else of a pin
  moved: not `kMeshReplyDataCap` or `kMeshPathCap`, not a fixture, not the
  version.
- **A job your mesh answers locally logs in with no password, at every class**
  (task p1.10-41). **No method of `IMesh` moved**; what moved is one free
  function of a public header, `loginMaterialFor`
  (`agent/LoginSequence.h`), which took a new second parameter — `bool
  answeredLocally` — and is a **compile error in your tree only if you call it
  yourself**, which a consumer has no reason to: `JobRunner` is its one caller
  and asks `IMesh::answersLocally()` for the argument. The decision it makes is
  now the door's first: for a job your mesh answers without the air the material
  is the **empty string at every class**, `admin` included, where a claim with no
  password used to answer *nothing to log in with* and the job was `unauthorized`
  **unsent**. A password the claim did carry is not sent either — the door would
  ignore it — and the job's log says *answered by the board, no password needed*.
  For a job that is **not** local nothing changes at all, down to the log line:
  `admin` with no admin password still refuses, at no transaction. The ACL
  restore is untouched and still gated on the level the claim carried, so a local
  job that carried none restores nothing. **For the first consumer this is the
  fix of a refusal**: every CLI job of a unit's own repeater (`cli`, `reboot`,
  `config.apply`, `clock.sync`, `advert.request`, `acl.set`, `password.set`) is
  `admin`-class, and on 7 November 2026 meshmaster.dk refused a scheduled
  `config.read` of the first repeater-v2 unit's own radio with *no admin password
  stored* — the radio's settings had been lost, so its admin password was a
  random one nobody knows. A unit now configures its own repeater with no
  password stored anywhere, and meshmaster.dk hands none at any class for such a
  pair (`AgentProtocol.DecideAsync`, its task p4.27-175, keyed to the consumer's
  reported version). **Nothing else of a pin moved**: not `IUplink`,
  `IPlatform`, `IClock`, `IJobExtension`, `JobContext`, `ResultWriter` or
  `TextOut`, not `kMeshReplyDataCap` or `kMeshPathCap`, not a fixture, not the
  version. A consumer whose mesh answers `answersLocally()` true must expect the
  **blank** login at any class, including `admin`.
- **A job your mesh answers locally is not on the air, and is no longer paced
  like it** (task p1.10-40). **One method was added to `IMesh`**, `virtual`
  **with a body** — `bool answersLocally() const`, true from a `beginJob` for a
  repeater your mesh reaches by something other than the mesh until that job's
  `endJob`, defaulting to **false** — so a consumer's tree compiles untouched
  and a mesh that overrides nothing is paced exactly as it was. `AgentMesh`
  keeps the default: the Heltec's radio is its own and it has no local door.
  `JobRunner::spend` now skips the airtime gate for such a job: **no wait, no
  slot spent and no transaction counted**, because a transaction is an exchange
  with a repeater *over the mesh* (EXIT-NODES §7) and the budget exists to share
  one radio channel (§8). The lease is unchanged and still ends the job. **For
  the first consumer this is the fix of a reset**: a 34-line `config.read` of a
  repeater-v2 unit's own repeater, served over the UART through `LinkMesh`'s
  local door, was paced at the server's *2 a minute, gap 20 s* and waited about
  40 s before its third line — which outlived the Walter's 30 s task watchdog on
  7 November 2026 — and would have taken eleven minutes for air it never used.
  **Nothing else of a pin moved**: not `IUplink`, `IPlatform`, `IClock`,
  `IJobExtension`, `JobContext`, `ResultWriter` or `TextOut`, not `JobReport`,
  not `kMeshReplyDataCap` or `kMeshPathCap`, not a fixture, not the version.
  What a consumer sees on the wire is a local job's `transactions` falling to
  **0** where it used to count its exchanges, and a result's log carrying one
  more line, *this mesh answers for this repeater without the air*; a consumer
  whose own tests assert a transaction count for a mesh that overrides the new
  method is the one thing to look at. A consumer that implements it must make it
  true for the **whole** of such a job — the library reads it per `spend`, not
  once per job — and false again between jobs.
- **A trace to a direct neighbour goes at the board's width, not one byte**
  (task p1.10-39). **One method was added to `IMesh`**, `virtual`
  **with a body** — `uint8_t floodPathHashSize() const`, the path-hash width
  every flood of that mesh originates, defaulting to **2** — so a consumer's
  tree compiles untouched and a mesh that overrides nothing traces no narrower
  than the rail allows. `AgentMesh` answers `kFloodPathHashSize`. The library
  chooses a width in exactly one place, a trace to a *direct neighbour* (the
  claim carried a path of zero hops, so no hop was learned and the only hash is
  one the library computes from the repeater's key), and it now asks this
  instead of filling in `1`; every other path still keeps the width the claim
  carried, because the library never widens one. **Nothing else of a pin
  moved**: not `IUplink`, `IPlatform`, `IClock`, `IJobExtension`, `JobContext`,
  `ResultWriter` or `TextOut`, not `JobReport`, not `kMeshReplyDataCap` or
  `kMeshPathCap`, not a fixture, not the version. What a consumer sees on the
  wire is a `TraceResult` whose `prefix` fields are **four hex digits** for a
  direct neighbour where they were two — the same thing MeshMaster's .NET agent
  sends (`TraceHandler`: a direct path takes the companion's own mode, D-33) —
  so a consumer whose mesh floods wider than two bytes should override the
  method, and one whose tests assert a two-character prefix for a direct
  neighbour is the one thing to look at.
- **A result's log is one entry per line** (task p1.10-38). `JobLog::add` joins
  its entries with a `'\n'` instead of a `"; "`, as MeshMaster.Agent's own
  `JobLog.Append` does, and when the kilobyte buffer fills it now drops whole
  entries — the cut is the first line break at or after the half, so the log
  never starts mid-sentence. **Nothing moved that a pin asks about**: not a
  method of `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`,
  `JobContext`, `ResultWriter` or `TextOut`, not `JobReport`, not
  `kMeshReplyDataCap` or `kMeshPathCap`, not a fixture, not the version. What
  changed is the **text** inside `JobReport::log`, which is free text the server
  only displays: *The agent's log* on a job's page is a `<pre>` with
  `whitespace-pre-wrap`, so it reads line by line. A consumer whose own tests
  assert on the joined text is the one thing to look at; API §3's 4 000-character
  bound is unchanged, and so is the width on the wire, because the JSON writer
  escapes the byte as `\n`.

## v0.6.0 — a lighter TLS, and two broker slots on both boards

Pile 1.9, tasks 36 and 37 (`tasks/phase-1.9/`), released by task 37.
**`agent-core` 0.6.0** in the three manifests. Nothing else of a pin moved: the
contract fixtures are still meshmaster.dk **`42e4d45`** (77 files) and the
companion frame fixtures still **`f518ebd`** (46); MeshCore is still
**`companion-v1.18.0`, `81dbae59`**; `kMeshReplyDataCap` 184 and `kMeshPathCap`
64, unmoved. **The build underneath moved and nothing above it did.** The four
questions:

- **Did a method move?** **No.** Not one method of `IMesh`, `IUplink`,
  `IPlatform`, `IClock`, `IJobExtension`, `JobContext`, `ResultWriter` or
  `TextOut`, and nothing of `JobRunner`, `JobReport` or `Backoff`: nothing was
  added, nothing changed shape and nothing was removed. A consumer's tree
  compiles against 0.6.0 exactly as it compiled against 0.5.0.
- **Did a `MeshReply` constant move?** **No.** `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, at the same MeshCore pin task p1.8-34 read them at.
- **Did the fixtures' manifest commit move?** **No.** `42e4d45`, 77 files, byte
  for byte — no `tools/sync-fixtures.ps1` ran in this pile. The wire this
  library writes and reads is the wire `v0.5.0` wrote and read.
- **The version and the pin:** `agent-core` 0.6.0; MeshCore
  `companion-v1.18.0`, `81dbae59`.

What a consumer changes: **nothing**. What a consumer who builds the *Heltec*
firmware of this repository should know, since it is the one thing this release
is:

- **The ESP-IDF is compiled from source under the same Arduino core** (task
  p1.9-36): `framework = arduino, espidf` in `platformio.ini`, core 2.0.17 on
  ESP-IDF 4.4.7 — the pair `espressif32@6.11.0` picks itself — with a committed
  `sdkconfig.defaults` that is the core's own configuration but for ten mbedTLS
  keys, held there by `tools/check-sdkconfig.py` on every CI build. The TLS
  content buffers are allocated while a record is in flight and freed after it
  (`CONFIG_MBEDTLS_DYNAMIC_BUFFER`, 16 KB in and 4 KB out), and the certificates
  are freed after the handshake. The first `pio run` on a machine compiles the
  ESP-IDF; nothing of `lib/agent-core/` is involved, and it still builds and
  tests on a host with no ESP-IDF at all.
- **What that cost, measured on a Heltec V3 on 2 November 2026** (task p1.9-37,
  `src/observer/Board.h`): a broker connection costs **19 468** bytes of
  internal heap where it cost 63 564, and the MeshMaster uplink's handshake dips
  **26 404** where it dipped 81 116 — so **both boards now open two broker
  slots**, where a V3 opened one. The gate, the floor (16 384) and the margin
  (4 096) are unchanged; `src/observer/Connection.h` is the arithmetic and
  `get mqtt.status`'s `memory` line prints it. Two slots on a V4 are expected,
  not walked: no V4 was at hand, so its figures are the V3's measured ones.

## v0.5.0 — the uplink's one connection, an observer that fits, a flood with a scope, and the neighbours

Pile 1.8, tasks 30 to 34 (`tasks/phase-1.8/`), released by task 35.
**`agent-core` 0.5.0** in the three manifests; the contract fixtures moved to
meshmaster.dk **`42e4d45`** (77 files, from `v0.4.0`'s `67c2a4c`, 75) and the
companion frame fixtures are still at `f518ebd` (46); MeshCore
**`companion-v1.18.0`, `81dbae59`** (from `companion-v1.17.1`, `d9296435`);
`kMeshReplyDataCap` 184 and `kMeshPathCap` 64, unmoved. The four questions:

- **Did a method move?** Two additions to **`IMesh`**, both `virtual` **with a
  body**, so a second implementation compiles untouched and sends the heartbeat
  it sent: `floodScope()` — the region every flood of that mesh goes out in, a
  name, `*` for *no transport code at all*, or **`nullptr` for a mesh that says
  nothing about scope** — and `setFloodMode(FloodMode)`, told per send. A mesh
  that overrides neither is the mesh it was. `JobRunner::gate()` gained a
  **non-const** overload beside the const one (additive; the board's neighbour
  sweep shares the one airtime budget through it), and `JobRunner` gained
  `setFloodRetry`, `floodCounts`, `floodUnscopedRetry` and `describeFlood`.
  `JobReport` and `JobContext` are unchanged. Nothing of `IUplink`,
  `IPlatform`, `IClock`, `IJobExtension`, `ResultWriter` or `TextOut` moved, and
  **nothing was removed**.
- **Did a `MeshReply` constant move?** No. `kMeshReplyDataCap` is 184 and
  `kMeshPathCap` is 64, and they are MeshCore's `MAX_PACKET_PAYLOAD` and
  `MAX_PATH_SIZE` at the **new** pin too — task 34 read them there
  (`tasks/phase-1.8/reports/34.md`), which is the point of holding a
  `static_assert` against them.
- **Did the fixtures' manifest commit move?** **Yes** — `67c2a4c` → `42e4d45`
  (task p1.8-32, `tools/sync-fixtures.ps1 -Commit master -Set contracts`).
  **The wire moved by addition and by addition only**: two files appeared,
  `AgentFlood.json` and `AgentHeartbeatFlood.json`, and **not one existing
  fixture's bytes changed** — the sync's `git diff` touches `MANIFEST.txt` and
  nothing else. So the heartbeat's new `flood` object is the whole of the
  change, it is optional, and a consumer that writes none of it is on the wire
  it was on. The companion frame fixtures did not move with the MeshCore bump:
  task 34 found **no change to any frame this library decodes** (tier three,
  *none found*).
- **The version and the pin:** `agent-core` 0.5.0; MeshCore
  `companion-v1.18.0`, `81dbae59`.

What a consumer changes: **nothing**. The one addition, in a few lines:

- **A flood carries its region's transport code** (meshmaster.dk's D-47, task
  p1.8-32). A flood used to be a plain `ROUTE_TYPE_FLOOD` with no codes, which a
  repeater that follows the Danish standard's region map forwards only as a
  wildcard. `agent/FloodScope.h` is the rule and the counting, and it knows
  nothing of hashes or transport codes: `FloodMode` (`Scoped` | `Unscoped`),
  `UnscopedRetry` (`Retry` | `Never`), `kFloodScopeUnscoped` (`*`, the word the
  contract's `AgentFloodScopes.Unscoped` has), `floodModeFor(flood, retry)` —
  the whole decision — `FloodCounts`, and `FloodPolicy`, which holds one
  transaction at a time and is **nestable**, because a request that lost its
  session logs in again inside its own retry loop. `JobRunner` marks a
  transaction over each retry loop (the login's two tries with the probe
  between them, a request or a CLI line and its retry, and the whole of
  `discover`) and asks the policy before every send, so **the second flood of a
  transaction goes unscoped** while the setting is `retry` and a repeater with
  no region map is still found. The arithmetic — the scope's key and the code —
  is the *consumer's*, not this library's: on this board it is
  `src/mesh/TransportScope.h`, SHA-256 over `#name` for the key and
  HMAC-SHA256 over the payload for the code, read off MeshCore's own
  `TransportKeyStore` and `TransportKey::calcTransportCode`. A mesh that
  overrides neither new method floods exactly as it did.
- **The heartbeat's `flood` object**, written after `observer` as the record has
  it: `scope` (left out when the mesh's is `nullptr` — *the companion's own* on
  the wire), `unscopedRetry`, and the three counts `answeredScoped`,
  `answeredUnscoped` and `unanswered`, which are the record's non-nullable longs
  and are always written. `AgentLoop` fills it from the mesh's scope and the
  runner's counts, and **writes nothing at all for a mesh that reports no
  scope** — so an older consumer's heartbeat is byte for byte the one it sent.

Two things of **this firmware's** moved with it, for a consumer who reads this
repository's sources as a worked example:

- **One TLS connection to the server, kept between calls** (task p1.8-30).
  `src/agent/KeepAlive.h` is the policy — reuse while the client sees the
  connection alive and the root has not changed, remake a kept connection once
  inside the call when the request over it got no reply and no TLS error, never
  retry a fresh connection's failure — and `src/agent/AgentClient.cpp` is the
  wire under it. It is deliberately **not** in this library: it is about
  `HTTPClient`'s codes and `WiFiClientSecure`'s probe, which is a board's
  uplink and not the `IUplink` seam. meshmaster.dk holds an idle connection for
  **128 s**, measured; the idle heartbeat is at 120 s.
- **The clock's plausibility floor is 1 November 2026**, not 1 January 2025
  (`src/net/Clock.h`, task p1.8-34). MeshCore 1.18's `ESP32RTCClock` seeds
  itself with its build date and keeps a backup across a reset in `RTC_NOINIT`
  memory; with the old floor a fresh power-on would have read that seed as a
  time kept by the RTC and dated the first heartbeat and every result by it. A
  consumer with its own `IClock` over a radio whose clock does the same has the
  same floor to raise.

## v0.4.0 — the observer in the heartbeat, and where a failed job failed

Pile 1.7, task 28 (`tasks/phase-1.7/`), which closes the pile. Two optional
fields of the agent protocol, one interface addition and nothing else:
**`agent-core` 0.4.0** in the three manifests; the contract fixtures moved to
meshmaster.dk **`67c2a4c`** (75 files, from `79b1e9c`'s 69) and the companion
frame fixtures still at `f518ebd` (46); MeshCore `companion-v1.17.1`,
`d9296435`, unmoved; `kMeshReplyDataCap` 184 and `kMeshPathCap` 64, unmoved.
The four questions:

- **Did a method move?** `AgentLoop::setHeartbeatObserver(IHeartbeatObserver*)`
  is new and **additive**: a consumer that never calls it sends the heartbeat it
  sent before, byte for byte. `JobReport` gained a member, `failedAt`, which
  defaults to `nullptr` and is left out when it is - so a consumer that fills
  the struct field by field compiles and writes what it wrote. Nothing of
  `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`, `JobContext`,
  `ResultWriter` or `TextOut` moved, and nothing was removed.
- **Did a `MeshReply` constant move?** No.
- **Did the fixtures' manifest commit move?** **Yes** - `79b1e9c` →
  `67c2a4c`. **The wire moved by addition and by addition only**: six files
  appeared and **not one existing fixture's bytes changed**, which is worth
  saying plainly because this is the question that breaks a consumer silently.
  The six are `AgentHeartbeatObserver.json`, `AgentObserver.json` and
  `AgentObserverSlot.json` (the observer, below), `JobResultReportFailed.json`
  (`failedAt`, below), `AgentHeartbeatNoKey.json` (a unit whose radio has no
  identity yet - the Walter's sample, nothing of this firmware's) and
  `AgentTransportList.json` (the server's four transport words as a list). So
  the two new members are the whole of the change, both are optional, and a
  consumer that writes neither is on the wire it was on.
- **The version and the pin:** `agent-core` 0.4.0; MeshCore `d9296435`.

What a consumer changes: **nothing, if it has no observer**. The two additions,
in two lines each:

- **The observer in the heartbeat** (meshmaster.dk's D-46). An exit node may
  also be an *observer*, publishing every packet its radio hears to the
  community's MQTT brokers; MeshMaster shows the **state** of that and
  configures none of it. The heartbeat's new `observer` member carries the
  region and, per slot, the preset, the broker, a state word, since when, how
  many messages were published, how many were dropped and the last error. This
  library **does not know what an observer is** - not a broker, not a topic, not
  a key, not a packet - and is not going to: a consumer that has one implements
  `IHeartbeatObserver` (one method, `describeObserver`) and hands it to
  `AgentLoop::setHeartbeatObserver`, and the loop asks it at every heartbeat and
  writes what it says. Giving none, or answering `false`, leaves the member out
  altogether. The strings and the slot array are yours and are not copied: they
  have to outlive the call that posts the heartbeat, as `HeartbeatIdentity`'s
  do. The server bounds each field (preset 32, host 64, state 32, lastError 120
  characters, six slots) and **refuses an over-long one by name while still
  taking the rest of the heartbeat**, because a bad observer object must not
  take an exit node off the air; this library bounds nothing, so a provider that
  sends more than that loses the object and keeps its exit node. The state words
  are a contract: `off`, `waiting-for-wifi`, `waiting-for-clock`,
  `waiting-for-heap`, `connecting`, `connected`, `backing-off`.
- **`failedAt` on a failed result** (meshmaster.dk's task p4.17-136).
  `unreachable` was two things - a login nobody answered, which on stock
  firmware is also a wrong password, and a request lost twice after a login that
  *was* answered - and the page that says *the stored guest password is probably
  wrong* must say it for the first alone. `JobReport::failedAt` is `login`,
  `request` or `nullptr`, and `JobRunner` fills it for every job it runs: the
  step the job last reached. It is **absent** on an `ok` result, on a
  `CredentialClass::None` job (a trace logs in to nobody) and on a job that put
  nothing on the air at all - a type your mesh declines, a lease that had
  already run out, a wake with no room for it - because naming a login that
  never went out would point an owner at a password on the strength of a packet
  nobody sent. A result without the field is read by the server exactly as
  before, so an older consumer is unaffected. If you write `JobReport` yourself
  rather than letting `JobRunner` do it, this is the field to decide about.

One number of **this firmware's** moved with it, for a consumer who sizes
buffers from this repository's: the heartbeat body buffer in
`src/agent/AgentClient.cpp` is **2 048 bytes**, not 1 024. Two slots at the
bounds the server accepts are about 700 bytes of `observer` on top of the ~720
this board's own fields come to, and a heartbeat that does not fit is an exit
node that is offline.

## v0.3.1 — the strings are UTF-8

Pile 1.7, task 25 (`tasks/phase-1.7/`): three defects the review of pile 1.6
found, each in this library and each with a test that failed first.
**`agent-core` 0.3.1** in the three manifests; the contract fixtures **still** at
meshmaster.dk `79b1e9c` (69 files) and the companion frame fixtures still at
`f518ebd` (46); MeshCore `companion-v1.17.1`, `d9296435`, unmoved;
`kMeshReplyDataCap` 184 and `kMeshPathCap` 64, unmoved. The four questions:

- **Did a method move?** No. `JobRunner::meshDeclines(job)` is new and
  **additive** - a `const` predicate that answers the question `runClaimed()`
  already asked itself - and nothing was removed or changed shape. Nothing of
  `IMesh`, `IUplink`, `IPlatform`, `IClock`, `IJobExtension`, `JobContext`,
  `ResultWriter` or `TextOut` moved.
- **Did a `MeshReply` constant move?** No.
- **Did the fixtures' manifest commit move?** No - **and the wire moved all the
  same**, which is why this section exists. It moved for strings that were
  **ill-formed UTF-8 before, and for those only**: `JsonWriter::string()` is now
  the decoder between a stranger's bytes and the wire. Since `v0.3.0` clause 5
  copies a character's own source bytes through, and the decoder behind it
  accepted an overlong form, a surrogate encoded as a character, a code point
  above U+10FFFF and the lead bytes F5-FF - so a repeater whose name carried
  such bytes (`E0 83 85` for an `Å`) sent a result **System.Text.Json
  refuses**, and a result the server refuses is kept and retried at the head of
  the ordered queue, blocking the results behind it until the buffer evicts it.
  The rule is Table 3-7 of the standard now, and each **maximal subpart** of an
  ill-formed sequence is one `\uFFFD` (Unicode 3.9, and what .NET makes of the
  same bytes): a cut `E2 82 41` is one `\uFFFD` and an `A`. Nothing a
  well-formed string makes of this writer changed, `JsonEscaping.json` still
  matches byte for byte, and `test/test_json_escaping` carries a case per
  ill-formed form plus two seeded fuzz tests - **no output of this writer is
  ill-formed UTF-8, whatever the input was**. If your own writer copies source
  bytes through, this is the paragraph to read twice.
- **The version and the pin:** `agent-core` 0.3.1; MeshCore `d9296435`.

What a consumer changes: **nothing, to compile**. What a consumer that
deep-sleeps should know, in two lines:

- **An advert nothing can date is dropped at the write and counted.** A wake
  that keeps adverts is the wake whose heartbeat failed; on a unit with no RTC
  that is also a wake with no clock, and an advert heard on it has no moment to
  write - `millis()` dies with the sleep and the sleep's length is unknown.
  `keepAcrossSleep()` used to store epoch 0 and `restoreKept()` then stamped the
  advert with the moment of the restore, wrong by the whole outage. Both ends
  now drop such an advert and count it in `observationsDropped` (the read end
  too, for an image a build before this one left behind), and
  `WakeReport::observationsNotKept` counts it beside what the store was too
  small for. The log line says which it was.
- **A type your mesh declines is declined before it is priced.** `wake()` prices
  each claimed job against the wake's transaction cap; it now asks
  `jobs_->meshDeclines(job)` first. A type you answer `false` for costs no
  transaction, so there was no budget for it to be too large for - and a job of
  it **bound** to your agent came back `failed`, *wake budget*, where `loop()`
  answered `unsupported` for the same job. It is `unsupported` at no transaction
  in both now.

**There is no `v0.3.1` tag yet, and there may never be one:** pile 1.7 tags
`v0.4.0` when its task 28 has merged (`tasks/phase-1.7/README.md`), and a tag is
a person pushing it either way. A consumer that wants the UTF-8 fix before that
takes this library at the commit, as `docs/library.md` §2.1 describes.

## v0.3.0 — a wake that keeps its budget, a sleep that keeps its results, and a new wire dialect

Pile 1.6, tasks 20–24 (`tasks/phase-1.6/`): opened by task 22, filled by 23,
closed by 24. **`agent-core` 0.3.0** in the three manifests (p1.6-23); the
contract fixtures at meshmaster.dk **`79b1e9c`** (69 files, p1.6-24, moved from
`0595dc2`) and the companion frame fixtures still at `f518ebd` (46); MeshCore
`companion-v1.17.1`, `d9296435`, unmoved; `kMeshReplyDataCap` 184 and
`kMeshPathCap` 64, unmoved. The four questions, answered for the whole section:

- **Did a method move?** `IMesh` gained `supports(jobType)` with a default of
  `true` — **additive**, a mesh that does not override it compiles and behaves
  as before. `MeshReply` lost `viaPath` and `snr` — a **compile error** in a mesh
  that assigned them, and the fix is to delete the two lines. `JobRunner::
  flushResults(size_t&, int&)` is gone (p1.6-21, below). Nothing of `IUplink`,
  `IPlatform`, `IClock`, `IJobExtension`, `JobContext`, `ResultWriter` or
  `TextOut` moved.
- **Did a `MeshReply` constant move?** No.
- **Did the fixtures' manifest commit move?** **Yes — `0595dc2` → `79b1e9c`, and
  this is the dangerous one** (p1.6-24). Nothing of yours stops compiling and the
  **bytes on the wire changed**: meshmaster.dk writes its envelopes with .NET's
  *relaxed* JSON encoder now, so `+`, `<`, `>`, `&`, `'`, the backtick, `/` and
  every assigned character outside ASCII are written as **themselves** where they
  used to be `\uXXXX` — a version with build metadata is `0.3.0+abc1234` and not
  `0.3.0\u002Babc1234`, and a Danish repeater name is UTF-8. A reader must still
  unescape every JSON escape (a quote, a backslash and a control still take one,
  and the server reads either form); a **writer** held to these fixtures byte for byte
  has to move. `agent/JsonWriter.h` has, its header states the rule clause by
  clause, and `test/test_json_escaping` holds it against the new
  `JsonEscaping.json` — a fixture whose one string carries a character per
  clause, which is the file to write your own writer against. The one place this
  writer differs from the encoder on purpose is an *unassigned* code point,
  which needs Unicode's table: it is written as itself, and the same string is
  read either way.
- **The version and the pin:** `agent-core` 0.3.0; MeshCore `d9296435`.

What a consumer changes, in one paragraph: fill `HeartbeatIdentity::transport`
(`"native"` for a unit that is its repeater; leave it for `onboard`); override
`IMesh::supports()` if your mesh cannot carry one of the thirteen (return `false`
for `"trace"` on a UART link and the unit neither advertises it nor is sent one —
a job of it anyway is `unsupported` at no transaction, nothing sent); delete the
two assignments to `reply.viaPath` and `reply.snr`; sync the contract fixtures to
`79b1e9c` **and move your writer to the relaxed rule in the same change**, because
the two are one fact; and, if you sleep, take the store of p1.6-22 and the budget
rule of p1.6-21 below.

- **The wire dialect is the relaxed encoder's** (p1.6-24), answered in full above
  because it is the question a pin exists to ask. What is in the tree for it:
  `JsonWriter::string()` writes the rule of
  `tests/fixtures/contracts/README.md` (*How a string is escaped*) and of
  meshmaster.dk's `docs/dev/unit-protocol.md` §8; `test/test_json_escaping` is a
  suite of its own, the fixture written byte for byte and then a case per clause,
  so a failure names the clause; `AgentHeartbeatNoWake.json` is the second
  heartbeat fixture and `test_envelopes` reads it whole instead of cutting the
  first; and `JobCredential.json`'s sample passwords are fifteen characters and
  fewer (meshmaster.dk's p4.15-131, the length a repeater can actually keep), so
  the tests of the cut path build their own long one. What it saves on the air:
  five bytes per `+`, five per `>`, four per Danish letter — a CLI reply that
  starts `> ` is 19 bytes where it was 24, and `Grenå` is 8 where it was 12.
  **Nothing of the Heltec's behaviour changed** but those bytes.
- **The interface says what it is** (p1.6-23). `HeartbeatIdentity` gained
  `transport`, defaulted to `"onboard"` and read at every heartbeat: the unit of
  D-45 sends `native`, the Heltec's bytes are unchanged. `IMesh::supports(type)`
  is new, defaulted `true`: asked for each of the thirteen when the heartbeat is
  built — a type answered `false` is **not advertised**, the extension's types
  follow as before — and once more before a job of one of them is run, so a job
  the mesh declines is reported `unsupported` with nothing sent and `beginJob`
  never called. The Heltec's `AgentMesh` overrides nothing and advertises the
  thirteen as before. `MeshReply::viaPath` and `MeshReply::snr` are **gone**:
  every mesh filled them and nothing read them (`hasPath()` is how the discover
  job reads a returned path; the SNR a trace result carries is `traceFinalSnr`).
  `docs/library.md` §3 and §7.1 say what is now possible, and §7.1 keeps the two
  limits that remain.
- **`agent/IRetained.h` is a new, optional interface** (p1.6-22): a store for
  the one image a sleep keeps — `capacity()`, `write(image, len)`,
  `read(out, cap)`. `AgentLoop::setRetained(store, scratch, len)` hands it in
  and `AgentLoop::restoreKept()` reads the image back after a boot; the end of
  every `wake()` writes the next one, only when it would differ. The image's
  layout, version (`kKeptImageVersion` 1) and CRC-32 are `agent/KeptImage.h`'s,
  and a torn, short, foreign or corrupt image is refused whole and counted
  (`keptImagesRefused()`). Nothing of a consumer that passes none changes.
- **`HeardAdvert` gained `heardAtEpoch`** (p1.6-22), 0 unless the advert came
  back from a kept image; the batch prefers it when set. Additive — a mesh that
  fills the struct as before is unchanged — but `sizeof(HeardAdvert)` grew by
  four, so the 64-entry ring is 256 bytes larger.
- **`WakeReport` gained `keptImageWritten`, `resultsNotKept` and
  `observationsNotKept`** (p1.6-22); `ResultBuffer` gained `at()`,
  `dropNewest()` and `addDropped()`, `ObservationRing` gained `dropNewest()`
  and `addDropped()`, and `JobRunner::results()` has a non-const overload for
  the loop's use. All additive.
- **`agent/UplinkMeter.h` is a new public header** and `AgentLoop` owns one
  (p1.6-21): every call to the server goes through it. `JobRunner::flushResults
  (size_t&, int&)` is **gone** and `flushResults()` returns `int`;
  `JobRunner::setMeter` is new and `AgentLoop::begin` calls it, so a consumer
  that drives both objects needs no change. `WakeReport` gained `uplinkMs` and
  `resultsKept`. The behaviour to know: `Budget::postBytes` and
  `uplinkSeconds` now cover the claim and every job result, so a wake with a
  tight cap keeps results it used to post.
- **`agent/Json.h` is a new public header** (p1.6-20): ArduinoJson reached
  through it, with the one warning the dependency raises under a sanitised
  `-O2` turned off for its code alone. And `ConfigReply.cpp`'s parameter named
  `unix` is `epoch`, so the library builds in a `gnu++` dialect on a Linux host.

## v0.2.0 — the agent core as a library

**The library's first release.** `agent-core` 0.2.0; contract fixtures at
meshmaster.dk `0595dc2` (47 files) and companion frame fixtures at `f518ebd`
(46); MeshCore `companion-v1.17.1`, `d9296435`.

The portable half of the agent — the job runner, the agent loop, the envelopes
and results, the reply codec, the config read and apply engines, the login
sequence, the sessions, the airtime budget, the observation ring, the offline
result buffer, the rate limiter, the backoff, the server policy and the log's
formatting — moved out of `src/` into `lib/agent-core/` and now stands on three
interfaces. Pile 1.5, tasks 15–19 (`tasks/phase-1.5/`).

For a consumer, everything is new, so the list is of what exists rather than of
what changed:

| | |
|---|---|
| interfaces | `agent/IMesh.h`, `agent/IUplink.h`, `agent/IPlatform.h` (with `mm::IClock`), `agent/IJobExtension.h` (with `JobContext` and `ResultWriter`), `agent/TextOut.h` |
| `MeshReply` constants | `kMeshReplyDataCap` 184, `kMeshPathCap` 64 — MeshCore's `MAX_PACKET_PAYLOAD` and `MAX_PATH_SIZE` at the pin above |
| driving it | `AgentLoop::loop()` as before, and `AgentLoop::wake(intent, budget)` for a device that sleeps, with `state()` / `restore()` across the sleep (a 76-byte POD, `WakeState::kVersion` 1) |
| the heartbeat | two optional fields, `nextCheckInS` and `maxTransactionsThisWake` (EXIT-NODES §6, *An agent that paces itself*), written only when set. An agent that sets neither writes the bytes it always wrote |
| the ESP-IDF face | `lib/agent-core/CMakeLists.txt` and `lib/agent-core/idf_component.yml`, **never built in this repository** — the first real IDF build is the first consumer's |
| the fakes | `test/support/FakeMesh.h`, `FakeUplink.h`, `FakePlatform.h`, header-only and written to be copied ([`docs/host.md`](docs/host.md)) |

**The Heltec's behaviour did not change** — that is the whole claim of the pile,
and every task asserted it: no existing native test's assertion changed through
any of the five, and the board images moved only for reasons each report names
byte by byte.

Two things a consumer should know that are not in the list:

- **`IMesh::uniqueTime()` was proposed and is not there.** Every send draws its
  own timestamp and hands it back (`sendCli`'s `timestamp&` out-parameter is the
  shape this took), so nothing in the library asks a mesh for one.
- **`overheard()` has nothing behind it on a link client yet.** The repeater-v2
  link protocol's `MESH_COUNTERS` carries no `overheard` figure and no count by
  payload type; until it does, an implementation over that link reports what it
  can. It is an open item for the design repository, not a library change.

## v0.1.4 and earlier

Firmware-only releases of the Heltec exit node, from a board that boots
(`v0.1.0`) to the guest door (`v0.1.4`). **The library did not exist**, so there
is nothing for a consumer to pin at those tags; `v0.2.0` is the first.
