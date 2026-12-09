#!/usr/bin/env python3
"""The sdkconfig check: the committed ESP-IDF configuration is the Arduino core's own, but for the TLS keys.

Since task p1.9-36 the boards are built with the ESP-IDF compiled from source under
sdkconfig.defaults, so that mbedtls's buffer sizes are this repository's to set - and so that
every other key is this repository's to get wrong. This holds the committed file against the
configuration the Arduino core was built with (framework-arduinoespressif32's
tools/sdk/esp32s3/sdkconfig, on disk after a build), in CI, on every build of every board
(.github/workflows/ci.yml):

  * every key of either file that differs - a changed value, a key that is in one file and not the
    other - is in ALLOWED below, with the core's value, this repository's value and the reason, and
    differs exactly that way; anything else is a red build.
  * no key of FORBIDDEN is set: the ways esp-tls and mbedtls can be told not to verify a
    certificate, which test/test_tls_policy greps the tree for and which this file is not
    walked for (it is at the root, where the test does not look, and it contains those names
    as "is not set" lines by the core's own writing).
  * the core on disk is the version the file was copied from; a platform bump that moves the core
    is a red build, which is right, because the file is derived from it (re-derive it then:
    out/36-make-sdkconfig.py in task p1.9-36's evidence is how it was made).

    python tools/check-sdkconfig.py                         sdkconfig.defaults against the core's
    python tools/check-sdkconfig.py --built heltec_v3       and sdkconfig.heltec_v3, the generated one,
                                                            carries every allowed value (the build used them)
    python tools/check-sdkconfig.py --built thinknode_m7    the same, and this board's own
                                                            sdkconfig.thinknode_m7.defaults holds no key
                                                            but the ones BOARD_DEFAULTS gives a reason
    python tools/check-sdkconfig.py --self-test             plants one difference that is not allowed, one
                                                            that is, and one forbidden key, and expects the
                                                            first and the last to be refused

**One board may need a key of its own** (task p1.28-81). sdkconfig.defaults is every board's and
not a line of it moves for one of them; a board whose module the configuration cannot describe -
the ThinkNode M7's PSRAM is octal where every other board here is quad - names a second defaults
file beside it, which the ESP-IDF reads after it for that environment alone (CMakeLists.txt,
tools/pio/arduino_component.py). ``BOARD_DEFAULTS`` below is that file's whole allowance: a key it
sets without a reason here is a red build, a reason here the file does not set is a red build, and
``--built <env>`` holds the generated configuration against the keys as well.

A key is read as kconfgen writes it: ``CONFIG_X=value`` or ``# CONFIG_X is not set``; a key that is
in neither form is absent, which for a bool is the same as not set and is compared as such. Python 3
and nothing else.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
DEFAULTS = ROOT / "sdkconfig.defaults"

# The core the committed file was copied from: platformio/espressif32@6.11.0's Arduino core 2.0.17,
# built on ESP-IDF 4.4.7. The check reads its package.json; a different version is a stop.
CORE_VERSION = "3.20017.241212"
CORE_SDKCONFIG = ("tools", "sdk", "esp32s3", "sdkconfig")

# The keys that may differ, and how: (the core's value, this repository's value, why).
# None is "not set" / absent. tasks/phase-1.9/36-lighter-tls.md is where they were asked for.
ALLOWED: dict[str, tuple[str | None, str | None, str]] = {
    "MBEDTLS_DYNAMIC_BUFFER": (None, "y",
        "the TLS content buffers are allocated while a record is in flight and freed after it, not held for the life of the connection"),
    "MBEDTLS_DYNAMIC_FREE_PEER_CERT": (None, "y",
        "the peer's certificate chain is freed once the handshake has verified it"),
    "MBEDTLS_DYNAMIC_FREE_CONFIG_DATA": (None, "y",
        "the handshake's key and DHM data are freed after use (a client has none, but the option gates the next one)"),
    "MBEDTLS_DYNAMIC_FREE_CA_CERT": (None, "y",
        "the parsed CA store is freed after the handshake; safe because both clients here parse their CA again for every connection (the report of p1.9-36 reads WiFiClientSecure and esp-tls for it)"),
    "MBEDTLS_ASYMMETRIC_CONTENT_LEN": (None, "y",
        "in and out buffers sized apart, which MBEDTLS_DYNAMIC_BUFFER selects"),
    "MBEDTLS_SSL_IN_CONTENT_LEN": (None, "16384",
        "a server may send a full 16 KB record and a client cannot refuse it"),
    "MBEDTLS_SSL_OUT_CONTENT_LEN": (None, "4096",
        "nothing this firmware sends needs a record over 4 KB; mbedtls fragments larger writes"),
    "MBEDTLS_SSL_MAX_CONTENT_LEN": ("16384", None,
        "the symmetric size, which the asymmetric pair above replaces (the key is invisible once ASYMMETRIC is set)"),
    "MBEDTLS_SSL_KEEP_PEER_CERTIFICATE": ("y", None,
        "off, as MBEDTLS_DYNAMIC_FREE_PEER_CERT requires; nothing here reads the peer's certificate after the handshake (no fingerprint or DN check: src/ has no verify() call)"),
    "MBEDTLS_SSL_PROTO_DTLS": ("y", None,
        "MBEDTLS_DYNAMIC_BUFFER is not available with DTLS compiled in, and nothing here speaks TLS over UDP"),
    # Task p1.15-57. One Kconfig choice, so two keys move together: the core takes the default
    # (ABORTS) and this firmware takes ALLOWED. tasks/phase-1.15/57-a-second-slot.md asked for it.
    "SPI_FLASH_DANGEROUS_WRITE_ABORTS": ("y", None,
        "the guard that aborts a write landing in the bootloader, the partition table or the running app; the firmware adds a board's second application slot by writing the partition table's own sector, which it refuses"),
    # Task p1.17-65. The one key that decides whether this firmware starts at all: the Arduino
    # core's loop task, which is the task setup() and loop() run on and therefore the task the TLS
    # handshake, a release's signature and a 1.4 MB fetch run on. 0.7.3 overran the core's 8 192 and
    # restarted for ever. The core takes the number from its own Kconfig.projbuild
    # (`config ARDUINO_LOOP_STACK_SIZE`, default 8192) and gives it to xTaskCreateUniversal through
    # the weak getArduinoLoopTaskStackSize() of cores/esp32/main.cpp, in bytes on this port.
    "ARDUINO_LOOP_STACK_SIZE": ("8192", "16384",
        "the loop task is the task everything this firmware does runs on, nested - the console's command, the agent's call, the TLS handshake, a release's signature - and 8 192 bytes is what 0.7.3 did not start in; nobody has measured what 16 384 leaves, which is why the boot and `status` now print the least that was ever free (src/platform/LoopStack.h)"),
    "SPI_FLASH_DANGEROUS_WRITE_ALLOWED": (None, "y",
        "the other half of that one choice; what the guard used to do is done instead by three files of src/ and lib/ and no fourth - src/platform/TableFlash.cpp, which holds the address and the length of the partition table's own sector as constants of its own and refuses anything outside it, src/platform/OtaSlot.cpp, which holds the framework's OTA writer and is bounded by the application partition that is not running, and src/platform/BootChoice.cpp, which holds the boot choice and the two rollback marks (task p1.15-60) - and test/test_flash_writes fails the build when one of those calls is anywhere but the file named for it"),
}

# A board that needs an ESP-IDF key of its own (task p1.28-81), as
# {env: (the file beside sdkconfig.defaults, {key: (what the generated configuration must read,
# whether that file itself sets it, why)})}. A key the ESP-IDF derives rather than reads - the
# other half of a Kconfig choice - is `False`: the file must not set it and the generated
# configuration must still read what is said here.
BOARD_DEFAULTS: dict[str, tuple[str, dict[str, tuple[str | None, bool, str]]]] = {
    "thinknode_m7": (
        "sdkconfig.thinknode_m7.defaults",
        {
            "SPIRAM_MODE_OCT": ("y", True,
                "the ThinkNode M7's PSRAM module is the octal one - boards/thinknode_m7.json says "
                '"memory_type"/"psram_type" qio_opi - where sdkconfig.defaults says quad for every other '
                "board here; built quad, this board finds no PSRAM at all and the large TLS buffers "
                "quietly stay in the internal heap (src/platform/TlsHeap.h)"),
            "SPIRAM_MODE_QUAD": (None, False,
                "the other half of the ESP-IDF's one choice (components/esp32s3/Kconfig, choice SPIRAM_MODE): "
                "the file above does not set it and kconfgen must deselect it"),
        },
    ),
}

# Never set, whatever the core says: each is a way of not verifying a certificate. The first is
# spelt in two pieces for the same reason test/test_tls_policy spells its patterns so: that test
# greps tools/ for the word, and this file must not be the one place in the tree that has it.
FORBIDDEN = (
    "ESP_TLS_" + "INSE" + "CURE",
    "ESP_TLS_SKIP_SERVER_CERT_VERIFY",
    "MBEDTLS_SSL_PROTO_SSL3",
)


class ConfigError(Exception):
    pass


def parse(path: Path) -> dict[str, str | None]:
    """kconfgen's format: CONFIG_X=value, or '# CONFIG_X is not set' (None)."""
    return parse_text(path.read_text(encoding="utf-8"), path.name)


def parse_text(text: str, name: str) -> dict[str, str | None]:
    """The same, from a string: a board's own defaults file, and the self-test's planted ones."""
    path = type("_Named", (), {"name": name})()  # only .name is read below
    out: dict[str, str | None] = {}
    for n, raw in enumerate(text.splitlines(), start=1):
        line = raw.strip()
        if not line:
            continue
        if line.startswith("#"):
            body = line[1:].strip()
            if body.startswith("CONFIG_") and body.endswith(" is not set"):
                key = body[len("CONFIG_"):-len(" is not set")].strip()
                if key in out and out[key] is not None:
                    raise ConfigError(f"{path.name}:{n}: CONFIG_{key} appears twice with different values")
                out[key] = None
            continue
        if not line.startswith("CONFIG_") or "=" not in line:
            raise ConfigError(f"{path.name}:{n}: not a config line: {raw!r}")
        key, value = line[len("CONFIG_"):].split("=", 1)
        key, value = key.strip(), value.strip()
        if not key:
            raise ConfigError(f"{path.name}:{n}: empty key")
        # The core's own file repeats CONFIG_USB_DEBUG_LEVEL=0 (a lib-builder artefact); a repeat
        # that agrees is let through, as kconfgen lets it, and one that disagrees is refused.
        if key in out and out[key] != value:
            raise ConfigError(f"{path.name}:{n}: CONFIG_{key} appears twice with different values")
        out[key] = value
    if not out:
        raise ConfigError(f"{path.name}: no config lines")
    return out


def show(v: str | None) -> str:
    return "not set" if v is None else v


def compare(core: dict[str, str | None], ours: dict[str, str | None]) -> tuple[list[str], list[str]]:
    """(problems, notes). Problems are one line each; an empty list is a pass."""
    problems: list[str] = []
    notes: list[str] = []
    for key in sorted(set(core) | set(ours)):
        a, b = core.get(key), ours.get(key)
        if a == b:
            continue
        if key not in ALLOWED:
            problems.append(f"CONFIG_{key} differs from the core's and is not an allowed key: core {show(a)}, ours {show(b)}")
            continue
        want_core, want_ours, why = ALLOWED[key]
        if a != want_core or b != want_ours:
            problems.append(
                f"CONFIG_{key} is allowed to differ as {show(want_core)} -> {show(want_ours)}, "
                f"but reads core {show(a)}, ours {show(b)}"
            )
            continue
        notes.append(f"CONFIG_{key}: {show(a)} -> {show(b)}  ({why})")
    for key, (want_core, want_ours, _) in ALLOWED.items():
        if core.get(key) == ours.get(key):
            problems.append(
                f"CONFIG_{key} is in the allowed list ({show(want_core)} -> {show(want_ours)}) but does not differ: "
                f"both read {show(core.get(key))} - the change is not in the file, or the list is stale"
            )
    for key in FORBIDDEN:
        if ours.get(key) not in (None, "n"):
            problems.append(f"CONFIG_{key} is set to {ours[key]}: a way of not verifying a certificate, and never allowed")
    return problems, notes


def check_built(built: dict[str, str | None], board: str | None = None) -> list[str]:
    """The generated sdkconfig.<env> carries every allowed value: the build really used them.

    And, for a board with a defaults file of its own, the keys BOARD_DEFAULTS names for it: a
    default that did not take - a dependency unmet, a file the ESP-IDF never read - is seen here
    and not on a board."""
    problems: list[str] = []
    for key, (_, want_ours, _) in ALLOWED.items():
        have = built.get(key)
        if have != want_ours:
            problems.append(f"the generated configuration has CONFIG_{key} {show(have)}, the committed one {show(want_ours)}")
    for key, (want, _sets, _why) in board_keys(board).items():
        have = built.get(key)
        if have != want:
            problems.append(
                f"the generated configuration has CONFIG_{key} {show(have)}, and {board}'s own defaults "
                f"ask for {show(want)} - did the ESP-IDF read {BOARD_DEFAULTS[board][0]}?"
            )
    for key in FORBIDDEN:
        if built.get(key) not in (None, "n"):
            problems.append(f"the generated configuration has CONFIG_{key} set to {built[key]}")
    return problems


def board_keys(board: str | None) -> dict[str, tuple[str | None, bool, str]]:
    if board is None or board not in BOARD_DEFAULTS:
        return {}
    return BOARD_DEFAULTS[board][1]


def check_board_defaults(board: str, text: str) -> tuple[list[str], list[str]]:
    """A board's own defaults file: every key it sets has a reason here, and nothing else is in it.

    (problems, notes). `text` is the file's contents, so the self-test can plant one."""
    problems: list[str] = []
    notes: list[str] = []
    wanted = board_keys(board)
    try:
        got = parse_text(text, BOARD_DEFAULTS[board][0])
    except ConfigError as e:
        return ([str(e)], [])
    for key, value in got.items():
        if key not in wanted:
            problems.append(
                f"CONFIG_{key} is in {BOARD_DEFAULTS[board][0]} and not in BOARD_DEFAULTS: a key a board is "
                f"built under needs a reason written down beside it"
            )
            continue
        want, sets, why = wanted[key]
        if not sets:
            problems.append(
                f"CONFIG_{key} is set in {BOARD_DEFAULTS[board][0]}, and BOARD_DEFAULTS says the ESP-IDF "
                f"derives it rather than reading it"
            )
        elif value != want:
            problems.append(
                f"{BOARD_DEFAULTS[board][0]} sets CONFIG_{key} to {show(value)} where BOARD_DEFAULTS says {show(want)}"
            )
        else:
            notes.append(f"CONFIG_{key}: {show(value)} for this board alone  ({why})")
    for key, (want, sets, _why) in wanted.items():
        if sets and key not in got:
            problems.append(f"CONFIG_{key} has a reason in BOARD_DEFAULTS but {BOARD_DEFAULTS[board][0]} does not set it")
    for key in FORBIDDEN:
        if got.get(key) not in (None, "n") and key in got:
            problems.append(f"{BOARD_DEFAULTS[board][0]} sets CONFIG_{key}: a way of not verifying a certificate, and never allowed")
    return problems, notes


# ---- where the core is ------------------------------------------------------------------------


def core_package_dir() -> Path:
    core = os.environ.get("PLATFORMIO_CORE_DIR") or str(Path.home() / ".platformio")
    return Path(core) / "packages" / "framework-arduinoespressif32"


def core_sdkconfig() -> Path:
    pkg = core_package_dir()
    manifest = pkg / "package.json"
    if not manifest.is_file():
        raise ConfigError(f"{pkg} is not on disk (no package.json): run pio run -e heltec_v3 first, the core is installed by the build")
    version = json.loads(manifest.read_text(encoding="utf-8")).get("version", "")
    if not version.startswith(CORE_VERSION):
        raise ConfigError(
            f"the installed core is {version}, and sdkconfig.defaults was copied from {CORE_VERSION}: "
            f"re-derive it from the new core's tools/sdk/esp32s3/sdkconfig and update CORE_VERSION here"
        )
    path = pkg.joinpath(*CORE_SDKCONFIG)
    if not path.is_file():
        raise ConfigError(f"{path} is not in the installed core")
    return path


# ---- the entry points -------------------------------------------------------------------------


def run_check(defaults: Path, built: Path | None, board: str | None = None) -> int:
    try:
        core_path = core_sdkconfig()
        core = parse(core_path)
        ours = parse(defaults)
    except (ConfigError, OSError) as e:
        print(f"FAIL  {e}")
        return 1
    print(f"core      {core_path} ({len(core)} keys, {CORE_VERSION})")
    print(f"ours      {defaults} ({len(ours)} keys)")
    problems, notes = compare(core, ours)
    for n in notes:
        print(f"ok    {n}")
    for p in problems:
        print(f"FAIL  {p}")
    if board is not None and board in BOARD_DEFAULTS:
        name = BOARD_DEFAULTS[board][0]
        path = ROOT / name
        if not path.is_file():
            problems.append(f"{name}: BOARD_DEFAULTS says {board} reads it and it is not on disk")
        else:
            print(f"board     {path}")
            more, board_notes = check_board_defaults(board, path.read_text(encoding="utf-8"))
            for n in board_notes:
                print(f"ok    {n}")
            for pr in more:
                print(f"FAIL  {pr}")
            problems += more
    elif board is not None:
        print(f"board     {board} reads sdkconfig.defaults and nothing else")
    if built is not None:
        try:
            b = parse(built)
            more = check_built(b, board)
            print(f"built     {built} ({len(b)} keys)")
        except (ConfigError, OSError) as e:
            more = [str(e)]
            print(f"built     {built}")
        for p in more:
            print(f"FAIL  {p}")
        if not more:
            print(f"ok    the generated configuration carries all {len(ALLOWED)} allowed values and none of the forbidden keys")
        problems += more
    if not problems:
        print(f"ok    sdkconfig.defaults is the core's configuration but for the {len(notes)} keys above; none of {', '.join('CONFIG_' + k for k in FORBIDDEN)} is set")
    return 1 if problems else 0


def self_test() -> int:
    """The planted cases: a disallowed difference, an allowed one, a forbidden key."""
    try:
        core_path = core_sdkconfig()
        core = parse(core_path)
        ours = parse(DEFAULTS)
    except (ConfigError, OSError) as e:
        print(f"FAIL  {e}")
        return 1
    failures = 0

    def case(what: str, cfg: dict[str, str | None], must_pass: bool, word: str = "") -> None:
        nonlocal failures
        problems, _ = compare(core, cfg)
        passed = not problems
        ok = passed == must_pass and (passed or any(word in p for p in problems))
        failures += 0 if ok else 1
        print(f"{'ok  ' if ok else 'FAIL'}  {what}")
        for p in problems:
            print(f"        {'refused: ' if not must_pass else 'unexpected: '}{p}")

    case("the committed sdkconfig.defaults passes", ours, True)
    planted = dict(ours)
    planted["FREERTOS_HZ"] = "100"  # a key that is not allowed to move (and the core's own CMake would refuse it too)
    case("a changed key that is not in the allowed list is refused", planted, False, "FREERTOS_HZ")
    planted = dict(ours)
    del planted["ESP_WIFI_SOFTAP_SUPPORT"]  # a key the core sets, dropped
    case("a key of the core's that went missing is refused", planted, False, "not an allowed key")
    planted = dict(ours)
    planted["MBEDTLS_SSL_OUT_CONTENT_LEN"] = "2048"  # allowed to differ, but not that way
    case("an allowed key with a value other than the listed one is refused", planted, False, "allowed to differ as")
    planted = dict(ours)
    planted["ARDUINO_LOOP_STACK_SIZE"] = "8192"  # the core's own, which is what 0.7.3 did not start in
    case("the loop task's stack back at the core's 8192 is refused", planted, False, "ARDUINO_LOOP_STACK_SIZE")
    planted = dict(ours)
    planted[FORBIDDEN[0]] = "y"
    case("a forbidden key set is refused", planted, False, FORBIDDEN[0])
    case("the core's own file is refused: the allowed keys must differ", dict(core), False, "does not differ")

    # A board's own defaults file (task p1.28-81): what BOARD_DEFAULTS must refuse, planted as
    # text so that nothing on disk is touched.
    def board_case(what: str, board: str, text: str, must_pass: bool, word: str = "") -> None:
        nonlocal failures
        problems, _ = check_board_defaults(board, text)
        passed = not problems
        ok = passed == must_pass and (passed or any(word in p for p in problems))
        failures += 0 if ok else 1
        print(f"{'ok  ' if ok else 'FAIL'}  {what}")
        for p in problems:
            print(f"        {'refused: ' if not must_pass else 'unexpected: '}{p}")

    for board, (name, keys) in BOARD_DEFAULTS.items():
        on_disk = (ROOT / name).read_text(encoding="utf-8") if (ROOT / name).is_file() else ""
        board_case(f"{name} as committed passes", board, on_disk, True)
        board_case(
            f"a key {name} sets without a reason in BOARD_DEFAULTS is refused",
            board, on_disk + "\nCONFIG_FREERTOS_HZ=100\n", False, "FREERTOS_HZ")
        board_case(
            f"a forbidden key in {name} is refused",
            board, on_disk + "\nCONFIG_%s=y\n" % FORBIDDEN[0], False, FORBIDDEN[0])
        board_case(
            f"a reason in BOARD_DEFAULTS that {name} does not set is refused",
            board, "CONFIG_COMPILER_OPTIMIZATION_SIZE=y\n", False, "does not set it")
        derived = [k for k, (_w, sets, _why) in keys.items() if not sets]
        if derived:
            board_case(
                f"a key the ESP-IDF derives, set in {name} by hand, is refused",
                board, on_disk + "\nCONFIG_%s=y\n" % derived[0], False, "derives it rather than reading it")
    with tempfile.TemporaryDirectory() as d:
        p = Path(d) / "sdkconfig.planted"
        p.write_text(DEFAULTS.read_text(encoding="utf-8") + "CONFIG_FREERTOS_HZ=100\n", encoding="utf-8")
        try:
            parse(p)
            print("FAIL  a file that sets a key twice, differently, is accepted by the parser")
            failures += 1
        except ConfigError as e:
            print(f"ok    a file that sets a key twice, differently, is refused by the parser ({e})")
    print(f"{failures} failed")
    return 1 if failures else 0


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--defaults", type=Path, default=DEFAULTS, help="the committed configuration (sdkconfig.defaults)")
    ap.add_argument("--built", metavar="ENV", help="also check the generated sdkconfig.<ENV> of a build")
    ap.add_argument("--board", metavar="ENV", help="check only this environment's own sdkconfig.<ENV>.defaults, with no build")
    ap.add_argument("--self-test", action="store_true", help="run the script's own planted cases")
    args = ap.parse_args(argv)
    if args.self_test:
        return self_test()
    built = (ROOT / f"sdkconfig.{args.built}") if args.built else None
    if built is not None and not built.is_file():
        print(f"FAIL  {built}: no generated configuration - run pio run -e {args.built} first")
        return 2
    return run_check(args.defaults, built, args.built or args.board)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
