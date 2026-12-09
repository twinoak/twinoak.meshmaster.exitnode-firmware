# The release: one press of a button

*Thomas pressed Run workflow on `release` twice on the morning of 13 November
2026. Both runs went green and published nothing — here a run by hand was a dry
run, and a release was a pushed tag. On meshmaster.dk the same button deploys.*
(Pile 1.11's README, task p1.11-52.)

So the firmware repositories release the way meshmaster.dk does. **The button
publishes.** Nothing is typed into it. A *dry run* box is there for a rehearsal,
and a tag pushed by hand starts nothing at all.

| | Where | Who moves it |
|---|---|---|
| the version | [`VERSION`](../VERSION), one line, at the root | a task, or the release's own pull request |
| a change somebody will notice | `release-notes/unreleased/<task>.md`, one or two sentences | the task that makes the change |
| what a release did | `release-notes/vX.Y.Z.md`, the GitHub release, and `WHATSNEW.md` beside its images | the release workflow |
| what a *library consumer* must know | [`CHANGELOG.md`](../CHANGELOG.md) | the task that moves an interface |
| the decisions, with their tests | [`tools/release.ps1`](../tools/release.ps1) | — |
| the build, the images, the publish | [`.github/workflows/release.yml`](../.github/workflows/release.yml) | — |

## 1. The version is in the repository, and it names the next release

`VERSION` holds one line, `X.Y.Z`, and it is the **release that comes next** —
not the one that was last made. Today it says `0.7.1`, and the next press
publishes `v0.7.1`.

Three manifests carry a copy of that number, because a consumer of
`lib/agent-core/` reads them rather than this file:

- `lib/agent-core/include/agent/Version.h` (`AGENT_CORE_VERSION`, which the
  firmware can print),
- `lib/agent-core/library.json`,
- `lib/agent-core/idf_component.yml`.

**A copy that disagrees is a red build**, twice over: `test/test_library`'s
`TheVersionIsTheOneTheRepositoryNames` holds the number the library was
*compiled* with against the file on disk, and `tools/release.ps1 -Action check`
— a step of CI's native job — holds all three plus `CHANGELOG.md`'s top heading.
The release workflow reads the version from `VERSION` and from nowhere else.

**And a number that has already been released is a red build as well**, because
this one names the release that comes *next*: a `VERSION` whose tag exists means
the pull request the last release opened is still open, and that is §6 below.

**A bigger step than a patch** — `0.8.0`, `1.0.0` — is one line edited
beforehand, in a pull request of its own, moving all four together. After a
release the workflow moves them to the next **patch** by itself.

The version the *board* reports is still the release's and comes from the build
(`-D MESHMASTER_AGENT_VERSION="X.Y.Z+<sha7>"`, `src/version.cpp`), with the
commit beside it, as it always has.

## 2. A task leaves a line

**A change somebody will notice has a line. A change nobody will has none.**

```
release-notes/unreleased/52.md
```

`<id>` is the task number, or any short name for a change made by hand. The file
holds **one paragraph** — one or two sentences, at most 400 characters:

- about **what a person who runs an exit node will notice**, not about what was
  done. *A repeater that answers slowly is no longer reported as having lost its
  access-list entry.* — not *`LoginSequence` drops a non-login response*;
- plain words. No heading, no list marker, no quote: the release makes the
  bullet. `**Bold**` and a `` `code span` `` are fine — and the lines of a
  release read better when the first few words are bold — but **nothing else of
  Markdown**: no link, no table, no tag, no `_underscore_`. The lines travel as
  a file of the release (§4) and are drawn on meshmaster.dk by something that
  knows those two and shows everything else as the characters it is made of, so
  a link there would be read as its own brackets. Anything at all is allowed
  *inside* a code span;
- it **stands on its own**. It is read in a GitHub release by somebody who will
  never see the task.

A test, a refactoring, a workflow, a document, a dependency bump that changes no
behaviour: **no file**. If you are not sure, ask what a person with a board would
do differently after flashing it. If the answer is *nothing*, there is no line.

`release-notes/unreleased/.gitkeep` keeps the directory through a release that
empties it; leave it alone. `tools/release.ps1 -Action check` holds every waiting
file to the format on every pull request — and holds what they compile into to
the shape of `WHATSNEW.md` below — so a line that breaks either is a red check
and not a surprise during a release.

This is **not** `CHANGELOG.md`. That file is for the *other* consumer of this
repository — a second firmware that pins `lib/agent-core/` at a tag — and it
answers four questions about interfaces, constants and fixtures. Most tasks write
one of the two, and some write neither.

## 3. The press, and what it refuses

*Actions → release → Run workflow.* Two boxes, and neither needs filling:

| | |
|---|---|
| **dry run** | the same build, published nowhere, `0.0.0-dryrun+<sha7>`. The images are the run's artifacts |
| **ref** | a dry run's commit or branch. A real release is always `master`'s head and refuses anything else |

Before anything is built, the run refuses in one sentence when:

- **no line is waiting.** *There is nothing to release.* A release with nothing
  to say is not made;
- **the tag of the version already exists.** That means the version was not moved
  on after the last release — the pull request below is still open — and the
  sentence says how to finish it. Since task p1.26-79 `check` refuses the same
  tree on every pull request, which is where it is cheap (§6);
- **a release is asked for from a ref that is not `master`.**

A dry run refuses none of them and prints what a real release *would* have
refused, so that a rehearsal rehearses that too.

Then the gate it has always had: **nothing is released whose `ci` is red or
unknown**, waited for with the same twenty minutes as before.

## 4. What it publishes

| | |
|---|---|
| `meshmaster-agent-<board>-vX.Y.Z.bin` | the application image: the upgrade for a board already running this firmware |
| `meshmaster-agent-<board>-vX.Y.Z-merged.bin` | bootloader, partitions and application in one file: a first install. [`README.md`](../README.md)'s *Which of the two* |
| `SHA256SUMS` | every file above, and `WHATSNEW.md`, one line each |
| `WHATSNEW.md` | this release's bullets and nothing else (below) |
| `manifest.json`, `manifest.json.sig` | what a board and a catalogue read, and one signature over it (§5) |

Two files a board, for **every board the release publishes** — three since task
p1.28-84: `heltec_v3`, `heltec_v4` and `thinknode_m7`. Adding a board is five
places and no more:

- the `env:` matrix of [`ci.yml`](../.github/workflows/ci.yml) and the one of
  [`release.yml`](../.github/workflows/release.yml);
- `BOARDS` in [`build_release.py`](../tools/release/build_release.py), which is what
  the manifest's images are made from;
- a descriptor offset and a filler seed in
  [`make_test_release.py`](../tools/release/make_test_release.py), and the fixture
  release generated again ([`tests/fixtures/release`](../tests/fixtures/release));
- the name a person reads it by, `$script:BoardLabels` in
  [`release.ps1`](../tools/release.ps1).

The script's self-test holds that last list against `BOARDS`, name for name and in
order, and a release carrying a file for a board with no name there **stops before
anything is published**.

The release is created with its tag on `master`'s head, as **Latest**.

### The notes, on the page and as a file

The release's **page** is two halves:

- ***What's new in vX.Y.Z*** — the waiting lines, as bullets, **in the order the
  tasks merged**. That order is read off git: the commit that added each file
  along `master`'s first parent, which for a `--no-ff` merge of a task branch is
  the merge itself;
- **everything else** — the flashing table, the first-install and upgrade
  paragraphs, the console lines that set up WiFi, the token, the observer and the
  flood scope. That is *standing text*, it lives in `release.yml`, and a task
  that changes what a person types edits it there. The one part of it that is not
  typed in the workflow is the **flashing table and the lines under it**, which
  `tools/release.ps1 -Action boards` writes from the files the build really left
  and from the two lists below; the workflow reads that file into the page.

**Two lines are a board's and not a version's** (task p1.28-84), under the
flashing table, for each board they are true of:

- **a board nobody who releases this firmware has run** says so, in one line.
  `$script:BoardsNobodyHasRun` in `tools/release.ps1` is the list, and **taking a
  board off it is deleting one line** — which follows somebody's log from the
  bench ([`field.md` §11](field.md#11-a-thinknode-m7-from-the-box) is the sheet
  they work down), and is a reviewer's to do, not a task's. An empty list is the
  ordinary state and prints nothing;
- **what a board's image links that this repository's MIT licence does not
  cover** — today the ThinkNode M7's Ethernet driver, which is
  LGPL-3.0-or-later — named with the library's own commit, for the files of that
  board and of no other. `$script:BoardLinks` is that list, and
  [`README.md`](../README.md)'s *Licence* is the long form of it.

Neither is in `WHATSNEW.md`: that file is **this release's news**, and both of
these are standing facts about a board that hold until somebody changes them.

`WHATSNEW.md` is the **first half alone**, as a file: the bullets, no heading, no
version, and none of the standing text. It is there because a page on GitHub is
not where an owner is asked to update — meshmaster.dk is, and it keeps this file
with the release it imports and draws it on the Firmware tab of a board, where
the update is offered. Its shape is what that drawer can read, and both
repositories hold to it:

- UTF-8 without a byte-order mark, LF, **at most 16 384 bytes**;
- every line a bullet (`- `) or a bullet's continuation (indented two spaces);
- `**bold**` and `` `code` `` and **nothing else of Markdown**.

`tools/release.ps1 -Action whatsnew` holds the file to it in the release run,
before anything is uploaded, and **a release whose notes break it stops with the
line that broke it**. `-Action check` holds the same shape on every pull request
(§2), so it is a red check first and a stopped release never.

`SHA256SUMS` lists it. **`manifest.json` does not, and must not:** the manifest
is what a *board* trusts — the files it will flash, with their sizes, hashes and
load addresses — its format is the hardware repository's `FIRMWARE-MANIFEST.md`
and not ours to extend, and the notes are text *about* a release and no part of
what a board verifies before it boots an image. Nothing about the manifest or
its signature changes because this file is published beside it, and
`tools/release/test_release.py` holds that byte for byte.

## 5. Signed where it is built

A person flashing a board reads a file's name. A board that fetches its own
firmware has no person reading names, and neither has MeshMaster's firmware
catalogue — so a release carries three things more, all of them the hardware
repository's `FIRMWARE-MANIFEST.md`, schema 1, which
[`tests/fixtures/firmware/`](../tests/fixtures/firmware) holds a copy of
(task p1.15-58):

| | |
|---|---|
| `manifest.json` | what every published **image** is: its size, its SHA-256, the board, the band, the address it loads at. Written by [`tools/release/build_release.py`](../tools/release/build_release.py) **from the files themselves** — no size and no hash is ever typed. `WHATSNEW.md` (§4) is not in it and must not be |
| `manifest.json.sig` | one line, `ed25519 <key id> <base64>`: one Ed25519 signature over the manifest's bytes. One signature covers the whole release, because the manifest carries every file's hash |
| the descriptor | 96 bytes **inside** each image saying what it is — the role `exit-node`, the board, the band, the version. Placed by the build and held by `tools/check-descriptor.py` on every CI build of every board |

### The key, and the secret

The private half lives in **one place**: the `RELEASE_SIGNING_KEY` secret of the
release workflow. It is never in this repository, in a log, in an artifact or in
a report. The public half is the one line of
[`keys/release-keys.txt`](../keys/release-keys.txt), which is also what a build
of the firmware trusts: `tools/gen-trust-table.py` turns that file into the
table compiled into every image, so the gate below and a board in the field read
the same file by the same rules. There is room for three keys, so that a key can
be replaced by shipping a release that trusts both the old and the new one and
then one that trusts only the new.

**Until the secret is set, a release is refused** — with the sentence that says
how to make a key (`python tools/release/manifest.py keygen`) and where its two
halves go. That is the safe state and not a fault: a board whose build trusts no
key takes no update at all, and `update` on the console says *no release key in
this build*.

The specification's test key (`tests/fixtures/firmware/TEST-KEY.txt`) is public
on purpose. It signs a **dry run** and the fixture release the tests read, and
nothing else: the signing tool refuses to put it on a release's version or tag,
the trust-table generator refuses to compile it into a board build, and
`build_release.py` refuses to publish an image whose bytes carry it.

### The last gate, before anything is published

```
python tools/release/verify_release.py out/release
```

Every check of `FIRMWARE-MANIFEST.md` §5 that applies to this product, over the
files that are about to be published, with the keys a firmware build would trust
and nothing else:

1. the signature names a trusted key and verifies over `manifest.json`'s bytes;
2. the manifest validates and its product is this firmware's;
3. there is an image for each board, `exit-node.<board>.868`;
4. every file's size and SHA-256 are the manifest's — and `SHA256SUMS` agrees
   (it may list more, and it does: `WHATSNEW.md`, which the manifest never
   names);
5. every file holds **exactly one** descriptor and it agrees with its entry.

A release that cannot pass it is not published. **A dry run runs the same gate**
against the test key, so the gate is rehearsed and never met for the first time
on a release; its `manifest.json` and `manifest.json.sig` are among the run's
artifacts and nothing is published.

The firmware makes the same five checks on an image it has fetched
(`src/update/Release.h`), and every refusal carries its check's number — so what
meshmaster.dk is told and what the console prints are the same five words.

## 6. Afterwards: one pull request, opened by the workflow and merged by you

With the release out, the run opens `release/vX.Y.Z`:

- the lines move from `release-notes/unreleased/` into `release-notes/vX.Y.Z.md`,
  as published;
- the version moves to the next patch in all four places of §1;
- `CHANGELOG.md`'s next section opens above the released one.

**The commit touches the release's own files and nothing else.** That is not
tidiness: it is what lets the *next* release trust it. A commit that a workflow
run puts on `master` with the job's own token gets no `ci` run — GitHub starts no
workflow from an event raised with that token — so the next press could wait
twenty minutes for a run that is never coming. The gate therefore asks
`tools/release.ps1 -Action ci-commit` which commit to read `ci`'s verdict from:
it walks `master`'s head back over commits that are **the `github-actions` bot's**
*and* touch **nothing but** `VERSION`, `CHANGELOG.md`, `release-notes/` and the
three manifests, and stops at the first commit that is anything else. Nothing
that can change what is built is ever walked over; the build and the tag still
use `master`'s head.

### You merge that pull request, and the run is green

**Expect to merge it by hand**, at every release, for as long as `master`
requires a check. `master` requires `build (heltec_v3)` and `native tests`
before a merge; GitHub *does* start a `ci` run for the pull request the job
opened, but **holds it for a maintainer's approval** (*1 workflow awaiting
approval* on the pull request), so until somebody approves it neither check
reports and the job's three attempts to merge are answered *2 of 2 required
status checks are expected*. A run left unapproved ends as a failure.

So the release's last step ends **green**, and the first line of the run's
summary names the pull request that is left for a person to merge. **A release
that published is not a failing run.** Either way of finishing it is right:

- **approve the run** on the pull request and merge it when it is green;
- **merge it without waiting** — the commit touches the release's own files and
  nothing else, which is also what the gate above reads it as.

Two endings are still red, because nothing is then waiting for anybody and
something really failed: the branch could not be **pushed**, or the pull request
could not be **opened**. The second one is where *Settings → Actions → General
→ Allow GitHub Actions to create and approve pull requests* belongs — switched
off, that is the press that cannot open it.

Whatever the ending, the release stands and nothing needs undoing, and the next
press refuses — *the tag of the version already exists* — until the pull request
lands or the version is moved by hand. Which ending it is, and what the summary
says first, is decided in one place with a test: `tools/release.ps1 -Action
outcome` (pushed or not, opened or not, merged or not, in; the exit code and the
summary's first line, out).

### And you merge it before the next task merges

**That pull request goes in before anything else does.** Until it lands, `VERSION`
names a release that has already been made, and §1's rule — *the version names
the release that comes next* — is simply untrue of the repository. Every task
that merges meanwhile reads that number and files its work under it.

That is what happened after **v0.7.8**: its pull request stayed open for nine
days while four tasks merged, so `CHANGELOG.md` came to hold two piles' worth of
answers under `## v0.7.8` — a section that, *at the tag*, says *Nothing yet.* —
and `docs/library.md` dated a new interface to a release it was not in. Nothing
was wrong with the firmware and nothing had to be released again; the notes were
moved to the section they belonged in by hand (task p1.26-79). What it cost was
the one thing §7 is for: the Walter's upstream watch, quoting the top section at
the next tag, would have quoted *Nothing yet.*

**CI says so now.** `tools/release.ps1 -Action check` refuses, on every pull
request, a tree whose `VERSION` is a version that is **already tagged**, in one
sentence that names the pull request to merge first and the number to move to:

```
VERSION says 0.7.8 and v0.7.8 is already tagged, so the pull request the release
of v0.7.8 opened - VERSION and the three manifests to 0.7.9, CHANGELOG.md's next
section - has to be merged before this one (docs/release.md, section 6).
```

The release's **own** pull request passes it, because its `VERSION` is the next
one; so does a tree with no tags at all, and so does a dry run, which refuses
nothing and prints what a real release would have. The question is asked of the
tags **git knows in the checkout**, and a checkout fetches none — so CI's native
job fetches them in a step of its own before the rail runs, as `release.yml`'s
plan job already did for the refusal above. Without that step the rail would
answer *no* to everything and pass the very tree it is there to catch.

## 7. The changelog at the tag

`CHANGELOG.md`'s top section is headed with the version `VERSION` names, so that
the file **reads right at the tag**: at `v0.7.1` the first heading says `v0.7.1`.
It used to say *Unreleased* there, which is what a consumer pinning the tag would
have read.

Two things read that file by machine, and both keep working:

| Reader | What it reads | After this |
|---|---|---|
| the Walter's upstream watch (`twinoak.meshcore.walter-firmware`, `.github/workflows/upstream.yml`) | `git show <tag>:CHANGELOG.md`, the **first** `## ` section, into the bump's pull request body | it quotes `## v0.7.1` and that release's four answers, where it used to quote *Unreleased* |
| the Walter's `tools/upstream-check.ps1` | not this file at all — `AGENT_CORE_VERSION` in its copy, against this repository's `v*` tags | unchanged |

`tools/new-sync-task.ps1` in **this** repository reads nothing from
`CHANGELOG.md`: it reads `[meshcore].pin` out of `platformio.ini` and the tag it
is given. Nothing there changed either.

## 8. The script, and its self-test

Every decision above is in [`tools/release.ps1`](../tools/release.ps1) and not in
shell inside the workflow, so that it can be run twice and tested:

```powershell
.\tools\release.ps1 -Action check        # the rails; CI runs this on every pull request
.\tools\release.ps1 -SelfTest            # the whole of a release, against a scratch repository
.\tools\release.ps1 -Action notes        # what this release's What's new would say, now
.\tools\release.ps1 -Action whatsnew -File out\release\WHATSNEW.md   # and whether it holds its shape
.\tools\release.ps1 -Action boards -Dir out\release -Tag v0.7.11      # the flashing table, from the files
```

`-SelfTest` builds throwaway repositories in the temporary directory and walks
every case: the rails, the format of a line, a `VERSION` that is already tagged
and the three trees that are not it — no tag at all, a tag that is another
version's, the release's own pull request — each of the three refusals, a dry
run that refuses nothing, two lines compiling in merge order, the shape of
`WHATSNEW.md` — a line that is not a bullet, a file past the bound, markup
beyond bold and code, a file that is not LF — the flashing table and the two
lines that are a board's own (§4: a row a board in the matrix's order, the
M7's two lines, a board the release does not carry getting neither, a file for a
board nobody named stopping the run, and the two lists held against
`build_release.py`'s `BOARDS`) — the move after a release, the commit the
`ci is green` gate reads, and how the step that files the notes ends — green
with the pull request named, red for a branch that was not pushed or a pull
request that was not opened. CI runs it in the native job.
