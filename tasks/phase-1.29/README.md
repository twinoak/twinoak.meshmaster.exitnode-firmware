# Phase 1.29 — one flood, when it is asked for

Written on 9 December.

**What Thomas asked, 9 December.** After a day of trying to read TwinOak Nr Snede through
three exit nodes: *Can we make some sort of system to determine best routing? Say we have
a set of possible exit nodes, like Sunds, Grindsted and OV3T, and a target like Nr. Snede,
and I'd like to establish the best possible routing for this.* His design: for 24 hours
each exit node floods once an hour to learn a route, and traces the routes it knows in
between. meshmaster.dk builds that as a *route survey* (its pile 4.58).

**What a survey needs of an exit node.**

- **A trace along a route it is given.** That is there: `runTrace` builds its round trip
  from the path the claim carries (`JobRunner.cpp` ~L1289–1375), and the server will put a
  candidate route there. Nothing to build.
- **One flood on request.** That is not there. A `discover` tries the claim's path first
  and floods only when that is not answered, and when it floods it floods twice: the
  login, then a path-discovery request, the second one unscoped while `flood.unscoped` is
  `retry` (`runDiscover` ~L1414–1490).

**What he decided, 9 December.** A survey's floods go out in the exit node's own scope. A
survey may name another, **on the survey only**: *Say the Nr. Snede repeater, I would
choose "dk-jylland" as that is the smallest scope that covers all exitnodes well.*

**What was read that day** (MeshCore's `simple_repeater` at `repeater-v1.17.0`, `v1.17.1`
and this repository's pin):

- A repeater does not forward a flood whose scope is not in its region map
  (`allowPacketForward`). So a named scope reaches only through relays that carry it.
- The repeater a flood is addressed to answers whatever the scope. It answers in the
  request's scope when it carries that scope; otherwise unscoped (1.17.0) or in its own
  default (1.17.1 and the pin).
- A flooded login makes a repeater forget its way back to that client. A path packet from
  a client it knows sets it again.

**Chosen by me, his to change before the run:**

- **A job type of its own,** `route.flood`, and not a member of a `discover`'s payload.
  The server asks only an exit node that lists the type, so a board on an older release
  is never asked to do something it would do differently.
- **The session the flood opens is not kept,** and one held for that repeater is dropped.
  The next job for it then logs in along its own path, with the way back before the
  login, and the repeater's replies do not flood.
- **A scope the board cannot send in is `unsupported`,** and nothing goes on the air.
- **The flood is in none of the three flood counts.** They say whether this board's own
  unscoped try still earns its airtime, and a flood somebody else scoped says nothing
  about that.

## Order and dependencies

| # | Task | Depends on | What it leaves behind |
|---|---|---|---|
| 86 | [one-flood-when-asked](86-one-flood-when-asked.md) | — | the job type `route.flood`: one flooded login, in the scope the payload names or the board's own; a discover's result; nothing kept, nothing counted; the board's own scope as it was |

```powershell
.\tasks\run-all.ps1 -Phase '1.29'
```

## Models

- **Opus**: 86.

## Afterwards (Thomas)

- **Release,** and merge the pull request it opens before the next pile runs.
- **The boards are updated by a person,** as always. A survey takes a board that is not
  on this release with traces only, and its form says so.
- **The server's half** is meshmaster.dk's pile 4.58. Neither waits for the other: the
  server asks only a board that lists the type.

## Follow-ups

Review findings go into [FOLLOWUPS.md](FOLLOWUPS.md).
