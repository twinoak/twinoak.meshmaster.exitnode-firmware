# MeshCore's UI flavour, and the one variant file that comes with the flavour this image does not
# take. Both are new with companion-v1.19.0, which moved the four UI flavours out of the companion
# example's tree into src/helpers/ui/ and made every variant's target.h ask for one:
#
#     #ifdef DISPLAY_CLASS
#       #include <UITask.h>   // needs -I(nclude) path setting
#       extern UITask ui_task;
#     #endif
#
# This firmware's answer is src/mesh/ui-flavour/UITask.h - an empty class, because the exit
# node's screen is src/ui/Oled.cpp and no UITask of upstream's was ever in this image. That header
# says why at length. This script is the part of the answer that cannot be a header:
#
# 1. **The guard.** An empty UITask is a safe answer only while `ui_task` is the application's
#    object and nobody else's. So every build greps MeshCore's own src/ for the name, and a pin
#    that starts using it from inside the library fails here, loudly, rather than quietly running
#    a no-op. Upstream's examples and variants are not grepped: the examples are not built here,
#    and the variants only define the object.
#
# 2. **The variant file this image does not want.** build_as_lib.py, MeshCore's build script for a
#    package consumer, turns MC_VARIANT into `+<../variants/heltec_v3>` - a whole directory - and
#    at this tag that directory holds two mutually exclusive definitions of the same three
#    globals: ui-other/target.cpp, with the server flavour's `UITask ui_task(&board, &display)`,
#    and ui-companion/target.cpp, with the companion's `UITask ui_task(&board)`. Upstream's own
#    platformio.ini picks exactly one per environment; a consumer gets both and the second is a
#    duplicate symbol. ui-companion is dropped below, which leaves the file upstream's own
#    repeater, room-server and sensor builds of that board compile. The V4 and the M7 have no such
#    subdirectories and the pattern simply matches nothing there.
#
# docs/upstream.md lists this file among the places a bump re-reads.

import os

Import("env")  # noqa: F821  (SCons injects it)

libdeps = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"))
meshcore = os.path.join(libdeps, "MeshCore")
upstream_src = os.path.join(meshcore, "src")

if not os.path.isdir(upstream_src):
    raise Exception(
        "MeshCore's src/ is not at %s - has the pin moved it? (docs/upstream.md)" % upstream_src
    )

# 1. The guard: nothing of MeshCore's own src/ may reach for the application's `ui_task`.
offenders = []
for root, _dirs, files in os.walk(upstream_src):
    for name in files:
        if os.path.splitext(name)[1] not in (".h", ".hpp", ".c", ".cpp"):
            continue
        path = os.path.join(root, name)
        with open(path, "rb") as fh:
            if b"ui_task" in fh.read():
                offenders.append(os.path.relpath(path, meshcore).replace(os.sep, "/"))

if offenders:
    raise Exception(
        "MeshCore's own sources now mention `ui_task`: %s. This firmware answers the variant's "
        "`#include <UITask.h>` with an empty class (src/mesh/ui-flavour/UITask.h) because its "
        "screen is src/ui/Oled.cpp, and that is only safe while `ui_task` is the application's "
        "object. Read those files and decide whether this image now has to take one of "
        "upstream's flavours. (docs/upstream.md)" % ", ".join(sorted(offenders))
    )


# 2. The variant's companion-flavour target.cpp, which this image does not want beside the other.
def drop_from_build(node):
    return None


env.AddBuildMiddleware(drop_from_build, "*/variants/*/ui-companion/target.cpp")
