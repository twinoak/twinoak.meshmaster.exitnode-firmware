// The one place the version comes from (src/version.cpp).

#pragma once

#include <cstddef>

extern "C" const char* meshmaster_agent_version(void);

namespace mm {

// "meshmaster-agent <version> on MeshCore <tag>" - what `status` prints and, from task 02, what
// the heartbeat's companionFirmware and agentVersion are cut from.
const char* firmwareString();

// The MeshCore commit the build is pinned at (platformio.ini's [meshcore].pin), full length.
const char* meshcorePin();

// The MeshCore release the pin names ("companion-v1.18.0"): what the heartbeat sends as
// `companionFirmware`, because on this board the companion firmware is the one it is built from.
const char* meshcoreTag();

// The MeshCore version a stock build of the pin names itself - "v1.18.0-81dbae5" today - which is
// what the observer's status message publishes as `firmware_version` (task p1.28-85), because on
// this board the radio's firmware is the one it is built from. MeshCore's own build.sh writes
// "${FIRMWARE_VERSION}-${COMMIT_HASH}" (~L130-150 at the pin) from the tag's version part and
// `git rev-parse --short HEAD`, so this is the tag without its "companion-", a dash, and the
// first seven of the pin. Made from the two defines above: a pin bump moves it and nobody types
// it. Not the boot line and not `status`'s firmware line, which are firmwareString() still.
const char* meshcoreVersion();

// The same composition over a given tag and pin, so a test can hold it to a tag and a pin of its
// own rather than to today's.
void formatMeshcoreVersion(const char* tag, const char* pin, char* out, size_t cap);

// The board this image is for, as the heartbeat's `board` field names it ("heltec_v3").
const char* boardName();

}  // namespace mm
