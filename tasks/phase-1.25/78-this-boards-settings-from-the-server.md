# 78 — This board's settings, from the server

**Depends on:** 77
**Spec:** read only, in `meshmaster.dk`: `docs/dev/exit-node-settings.md`. Here: `src/settings/Keys.h` (`ValueKind` ~L35, `KeyDef` ~L55) and `Keys.cpp` (the table ~L34–90, `findKey`, `explainKey`); `src/settings/Store.h`; `src/console/Console.cpp` and `Parser.cpp` (how `set` checks, normalises and stores a value, and what `get` prints); `src/main.cpp` (`onSettingChanged` ~L1034–1064; where the loop is handed its providers); `src/update/Ask.h` (this firmware's `IUpdateProvider`, the model); `docs/console.md` (the keys ~L58–80); `docs/observer.md` (~L13–24: *no field, no form and no job in MeshMaster … and there is not going to be one*); `docs/field.md`; `test/test_console_parser`.
**Size:** one session.
**Model:** claude-opus-5

## Goal

77 gave the library a way to carry settings. This task is this firmware's provider: the
board reports its keys as `get` prints them and takes an ask as if its lines had been
typed.

Thomas, 3 December: *Wifi is purely CLI and so is the token+serverurl. Makes no sense to
change them remotely. Safety first, no reading secrets. Write-only in case of secrets.*

## Deliverables

1. **Three classes in the table,** one word a key in `KeyDef`: *set from the server*;
   *secret* (set from the server, never told; every `ValueKind::Secret` that is not the
   console's own); *the console's own*: `wifi.ssid`, `wifi.pass`, `meshmaster.url`,
   `meshmaster.token`. A test holds that those four are the console's own and that a new
   key cannot be added without a class.
2. **The report:** every key that is not the console's own, in the table's order: its
   name, the contract's kind for its `ValueKind`, its bounds or its choices, its
   fallback, its help line, and its value exactly as `get` prints it. A secret: set or
   not, and nothing of it. A key whose fallback the table cannot say (`mqtt.origin`)
   reports the one it runs on.
3. **The revision** changes when anything in the report changes, by whatever hand: a
   `set` on the console, `erase confirm`, an ask applied. It does not change otherwise,
   across a restart included.
4. **An ask is its lines typed:** each key through the console's own check and
   normalising; **all are checked before any is stored**, and one refusal refuses the
   ask with that key's reason in the console's own words. Stored, then
   `onSettingChanged` as the console calls it, so each takes effect at once. A key that
   is the console's own, or no key at all, refuses the ask. The same `id` again changes
   nothing.
5. **Not in the middle of a job.** An ask is applied between jobs, as an update's is
   started elsewhere than inside the heartbeat. Say in the report where.
6. **What the console shows:** `status` says when settings were last set from the server
   and which keys; a secret by its name only. The log says the same and never a secret's
   value.
7. **Host tests:** the report against the fixture's shape for this table; the four
   console keys absent from it and refused in an ask; a secret reported as set and never
   by value, and absent from the log after an ask; an ask of three keys with the second
   bad stores none; `radio.freq`, `radio.bw` and `radio.sf` in one ask are in force
   together; the revision's three movers and a restart; `lat` and `lon` if phase 1.24
   has merged.
8. **The words:** `docs/console.md` (a column or a mark for the class of each key),
   `docs/observer.md` (the paragraph that says MeshMaster has no form and will not get
   one is replaced: it may now set these keys, by meshmaster.dk's D-56), `docs/field.md`
   (what an owner without a cable can and cannot do), a line in
   `release-notes/unreleased/78.md`.

## Acceptance criteria

- [ ] The report holds every key but `wifi.ssid`, `wifi.pass`, `meshmaster.url` and `meshmaster.token`, each value as `get` prints it, and no secret's value (the tests' names).
- [ ] An ask naming one of those four, or an unknown key, is refused and stores nothing (the test's name).
- [ ] An ask with one bad value stores none of its keys (the test's name).
- [ ] A key set by an ask is in force at once, as when typed (the test's name).
- [ ] The revision moves on a console `set`, on `erase confirm` and on an ask applied, and on nothing else (the tests' names).
- [ ] A secret's value is in no log line and no report (the test's name).
- [ ] `pio test -e native` green, both boards build, the frame rail and the library's host rail (`tools/check-library-host.py`) green, CI green.

## Out of scope

WiFi, the server's address and the token from the server, now or with a way back. The
Walter. The page (meshmaster.dk's 272). New keys.
