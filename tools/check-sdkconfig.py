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
                                                            that is, a forbidden key and a board that does not
                                                            follow the core's build for its PSRAM module, and
                                                            expects every one but the second to be refused

**One board may need a key of its own** (task p1.28-81). sdkconfig.defaults is every board's and
not a line of it moves for one of them; a board whose module the configuration cannot describe -
the ThinkNode M7's PSRAM is octal where every other board here is quad - names a second defaults
file beside it, which the ESP-IDF reads after it for that environment alone (CMakeLists.txt,
tools/pio/arduino_component.py). ``BOARD_DEFAULTS`` below is that file's whole allowance: a key it
sets without a reason here is a red build, a reason here the file does not set is a red build, and
``--built <env>`` holds the generated configuration against the keys as well.

**And a board follows one of the core's two builds of this chip, whole** (task p1.30-87). The core
is shipped built twice for the ESP32-S3, once for a quad PSRAM module and once for an octal one
(``tools/sdk/esp32s3/qio_qspi/include/sdkconfig.h`` and ``qio_opi/include/sdkconfig.h``), and
everything those two differ on is a key the module decides. Task p1.28-81 moved one of them for the
ThinkNode M7 and left two behind, and 0.7.11's image for that board could not be provisioned
because of it: the flash driver was left clocking the flash at twice its rate and handing back
bytes that were not on it. So ``--built <env>`` also reads both of the core's builds, works out
every key they differ on, and holds the generated configuration against the one side this board
follows - ``BOARD_CORE_BUILD`` below says which, and is where a key a board does *not* follow has
its reason. A difference without a reason there is a red build, and so is a key in that list that
no longer differs.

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
            "SPIRAM_BOOT_INIT": ("y", True,
                "the key task p1.28-81 did not move and 0.7.11's M7 could not be provisioned without "
                "(task p1.30-87). Octal PSRAM is sampled at both clock edges, so the ESP-IDF runs the clock "
                "the flash and the PSRAM share at 160 MHz and halves the flash's divider to keep the flash "
                "at 80; started late by the Arduino core's psramInit() instead, the esp_flash driver has "
                "already cached the old divider and re-applies it before every read and write, so it clocks "
                "the flash at twice its rate and hands back bytes that are not on it, with no error, while "
                "the code keeps running from the cache on the other SPI port - no NVS, no file system, no "
                "identity and no partition table. The core's own octal build sets it"),
            "SPIRAM_MEMTEST": ("y", False,
                "and the one key the two above turn on by themselves: kconfgen's default for it is y and it "
                "depends on SPIRAM_BOOT_INIT (components/esp_hw_support/Kconfig.spiram.common ~L44), so the "
                "file below does not set it and the generated configuration still reads it. It is the "
                "rudimentary memory test of cpu_start.c - one word written and read back every 32 bytes over "
                "the whole module - which this board already runs today, late, inside the Arduino core's "
                "psramInit(); from here it runs early instead and a board that fails it abort()s rather than "
                "carrying on with a module that answers wrongly. The core's own octal build has it off; "
                "task p1.30-87's report says why this one does not, and `CONFIG_SPIRAM_MEMTEST=n` in the file "
                "below is the one line that turns it off again"),
            "SPIRAM_IGNORE_NOTFOUND": ("y", True,
                "and a board whose module does not answer still boots: with SPIRAM_BOOT_INIT alone the "
                "ESP-IDF abort()s and the board restarts for ever, where this logs one line and carries on "
                "with the TLS buffers in the internal heap, as a V3 does (src/platform/TlsHeap.cpp counts "
                "them). The ESP-IDF allows it only together with the key above "
                "(components/esp_hw_support/Kconfig.spiram.common)"),
        },
    ),
}

# The core's two builds of this chip, as lib-builder shipped them: the same ESP-IDF compiled once for
# a quad PSRAM module and once for an octal one. Everything the two differ on is a key the module
# decides, and a board follows one of them whole (task p1.30-87).
CORE_BUILD_HEADERS: dict[str, tuple[str, ...]] = {
    "quad": ("tools", "sdk", "esp32s3", "qio_qspi", "include", "sdkconfig.h"),
    "oct": ("tools", "sdk", "esp32s3", "qio_opi", "include", "sdkconfig.h"),
}

# Which of those two each board environment follows, and - as {key: (what the generated configuration
# must read instead, why)} - the keys it does not follow. An empty table is a board that follows its
# build on every key the two differ on, which is what all three boards do today: the ThinkNode M7's
# module is octal (boards/thinknode_m7.json, "psram_type": "qio_opi") and both Heltecs' are quad,
# which is also what sdkconfig.defaults is.
BOARD_CORE_BUILD: dict[str, tuple[str, dict[str, tuple[str | None, str]]]] = {
    "heltec_v3": ("quad", {}),
    "heltec_v4": ("quad", {}),
    "thinknode_m7": ("oct", {}),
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


def parse_header(path: Path) -> dict[str, str | None]:
    """The core's own sdkconfig.h, as lib-builder writes it: `#define CONFIG_X value`, and a key that
    is not there is not set. Values are left as the header spells them, which is `1` for a bool."""
    out: dict[str, str | None] = {}
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line.startswith("#define CONFIG_"):
            continue
        parts = line[len("#define "):].split(None, 1)
        key = parts[0][len("CONFIG_"):]
        out[key] = parts[1].strip() if len(parts) > 1 else "1"
    if not out:
        raise ConfigError(f"{path.name}: no #define CONFIG_ lines")
    return out


def as_header_value(v: str | None) -> str | None:
    """A kconfgen value in the spelling sdkconfig.h uses: a bool's `y` is 1 and its `n` is not there."""
    if v is None or v == "n":
        return None
    return "1" if v == "y" else v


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


def core_build_differences() -> dict[str, dict[str, str | None]]:
    """Every key the core's quad and octal builds of this chip differ on, as {key: {build: value}}."""
    builds = {name: parse_header(core_build_header(name)) for name in CORE_BUILD_HEADERS}
    keys: set[str] = set()
    for cfg in builds.values():
        keys |= set(cfg)
    out: dict[str, dict[str, str | None]] = {}
    for key in sorted(keys):
        values = {name: cfg.get(key) for name, cfg in builds.items()}
        if len(set(values.values())) > 1:
            out[key] = values
    return out


def check_core_build(board: str, built: dict[str, str | None]) -> tuple[list[str], list[str]]:
    """The generated configuration against the core's build this board follows, over exactly the keys
    the core's two builds of this chip differ on (task p1.30-87). (problems, notes)."""
    if board not in BOARD_CORE_BUILD:
        return ([
            f"{board} is not in BOARD_CORE_BUILD: which of the core's two builds of this chip a board "
            f"follows is its PSRAM module's to decide, and it has to be written down"
        ], [])
    which, excused = BOARD_CORE_BUILD[board]
    other = next(name for name in CORE_BUILD_HEADERS if name != which)
    try:
        differ = core_build_differences()
    except (ConfigError, OSError) as e:
        return ([str(e)], [])
    if not differ:
        return ([
            "the core's quad and octal builds of this chip differ on no key at all - the two headers are "
            "the same file, or the pair has moved"
        ], [])
    problems: list[str] = []
    notes: list[str] = []
    for key, values in differ.items():
        want = values[which]
        have = as_header_value(built.get(key))
        if key in excused:
            instead, why = excused[key]
            if have != as_header_value(instead):
                problems.append(
                    f"CONFIG_{key} is excused from the core's {which} build as {show(as_header_value(instead))}, "
                    f"but the generated configuration reads {show(have)}"
                )
            else:
                notes.append(
                    f"CONFIG_{key}: {show(have)} where the core's {which} build says {show(want)}  ({why})"
                )
            continue
        if have != want:
            problems.append(
                f"CONFIG_{key} is {show(have)} in the generated configuration and {show(want)} in the core's "
                f"{which} build, which {board} follows (its {other} build says {show(values[other])}): follow it "
                f"in sdkconfig.{board}.defaults, or give the difference a reason in BOARD_CORE_BUILD"
            )
        else:
            notes.append(f"CONFIG_{key}: {show(have)}, the core's {which} build's own")
    for key in excused:
        if key not in differ:
            problems.append(
                f"CONFIG_{key} has a reason in BOARD_CORE_BUILD for {board} and the core's two builds no longer "
                f"differ on it: the reason is stale"
            )
    if not problems:
        notes.append(
            f"the core's two builds of this chip differ on {len(differ)} keys, and {board} follows its {which} "
            f"build on every one of them"
        )
    return problems, notes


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


def core_build_header(name: str) -> Path:
    """One of the core's two per-module configurations of this chip, on disk after a build."""
    pkg = core_package_dir()
    if not (pkg / "package.json").is_file():
        raise ConfigError(f"{pkg} is not on disk (no package.json): run pio run -e heltec_v3 first, the core is installed by the build")
    path = pkg.joinpath(*CORE_BUILD_HEADERS[name])
    if not path.is_file():
        raise ConfigError(f"{path} is not in the installed core: the {name} build of this chip is where a board's PSRAM keys come from")
    return path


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
            b = None
            more = [str(e)]
            print(f"built     {built}")
        for p in more:
            print(f"FAIL  {p}")
        if not more:
            print(f"ok    the generated configuration carries all {len(ALLOWED)} allowed values and none of the forbidden keys")
        problems += more
        # And the keys a board's PSRAM module decides: the core's two builds of this chip, and the
        # one side this board follows (task p1.30-87).
        if b is not None and board is not None:
            core_problems, core_notes = check_core_build(board, b)
            for n in core_notes:
                print(f"ok    {n}")
            for p in core_problems:
                print(f"FAIL  {p}")
            problems += core_problems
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
    # Which of the core's two builds of this chip a board follows (task p1.30-87), planted as a
    # generated configuration: the core's own build read back as kconfgen would have written it.
    def as_generated(cfg: dict[str, str | None]) -> dict[str, str | None]:
        return {k: ("y" if v == "1" else v) for k, v in cfg.items()}

    def core_case(what: str, board: str, cfg: dict[str, str | None], must_pass: bool, word: str = "") -> None:
        nonlocal failures
        problems, _ = check_core_build(board, cfg)
        passed = not problems
        ok = passed == must_pass and (passed or any(word in p for p in problems))
        failures += 0 if ok else 1
        print(f"{'ok  ' if ok else 'FAIL'}  {what}")
        for p in problems:
            print(f"        {'refused: ' if not must_pass else 'unexpected: '}{p}")

    try:
        quad = as_generated(parse_header(core_build_header("quad")))
        octal = as_generated(parse_header(core_build_header("oct")))
    except (ConfigError, OSError) as e:
        print(f"FAIL  {e}")
        failures += 1
        quad, octal = {}, {}
    if quad and octal:
        core_case("a board built as the core's octal build is passes for the M7", "thinknode_m7", octal, True)
        core_case("a board built as the core's quad build is passes for a Heltec", "heltec_v3", quad, True)
        core_case(
            "the M7 built as the core's quad build is - 0.7.11's own fault - is refused",
            "thinknode_m7", quad, False, "SPIRAM_MODE_OCT")
        planted = dict(octal)
        del planted["SPIRAM_BOOT_INIT"]  # exactly the key task p1.28-81 left behind
        core_case(
            "the M7 with CONFIG_SPIRAM_BOOT_INIT missing is refused",
            "thinknode_m7", planted, False, "SPIRAM_BOOT_INIT")
        planted = dict(octal)
        planted["SPIRAM_IGNORE_NOTFOUND"] = "n"
        core_case(
            "the M7 with a key of that list turned off is refused",
            "thinknode_m7", planted, False, "SPIRAM_IGNORE_NOTFOUND")
        core_case(
            "an environment nobody wrote down is refused",
            "a_fourth_board", octal, False, "BOARD_CORE_BUILD")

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
