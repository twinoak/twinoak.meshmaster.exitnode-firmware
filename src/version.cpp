// The version this build reports, and the one place it comes from.
//
// .github/workflows/release.yml bakes the tag into every board build as
// -D MESHMASTER_AGENT_VERSION="X.Y.Z+<sha7>"; a local build says 0.0.0-dev. The `status`
// command and, from task 02, the heartbeat's agentVersion read this string and nothing else.
// The MeshCore tag and pin come from platformio.ini's [meshcore] section through two defines,
// so that a bump of the pin moves the firmware string with it.

#include "version.h"

#include <cstdio>
#include <cstring>

#ifndef MESHMASTER_AGENT_VERSION
#define MESHMASTER_AGENT_VERSION "0.0.0-dev"
#endif

#ifndef MESHMASTER_MESHCORE_TAG
#define MESHMASTER_MESHCORE_TAG "unpinned"
#endif

#ifndef MESHMASTER_MESHCORE_PIN
#define MESHMASTER_MESHCORE_PIN "0000000000000000000000000000000000000000"
#endif

#ifndef MESHMASTER_BOARD
#define MESHMASTER_BOARD "unknown"
#endif

extern "C" const char* meshmaster_agent_version(void) { return MESHMASTER_AGENT_VERSION; }

namespace mm {

const char* firmwareString() { return "meshmaster-agent " MESHMASTER_AGENT_VERSION " on MeshCore " MESHMASTER_MESHCORE_TAG; }

const char* meshcorePin() { return MESHMASTER_MESHCORE_PIN; }

const char* meshcoreTag() { return MESHMASTER_MESHCORE_TAG; }

namespace {

// MeshCore's build.sh at the pin: FIRMWARE_VERSION_STRING="${FIRMWARE_VERSION}-${COMMIT_HASH}",
// the commit hash `git rev-parse --short HEAD`'s seven characters. FIRMWARE_VERSION is the tag's
// version part, which its own workflow takes as everything after the tag name's last dash
// (.github/actions/setup-build-environment/action.yml:24-38) - "v1.18.0" of "companion-v1.18.0";
// here the prefix is stripped instead, which is the same answer for every tag of that shape and a
// safer one for a tag that carries more dashes than upstream's do.
constexpr char kTagPrefix[] = "companion-";
constexpr int kShortShaLen = 7;

}  // namespace

void formatMeshcoreVersion(const char* tag, const char* pin, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return;
  if (tag == nullptr) tag = "";
  if (pin == nullptr) pin = "";
  if (std::strncmp(tag, kTagPrefix, sizeof kTagPrefix - 1) == 0) tag += sizeof kTagPrefix - 1;
  std::snprintf(out, cap, "%s-%.*s", tag, kShortShaLen, pin);
}

const char* meshcoreVersion() {
  // "v1.18.0-81dbae5" is fifteen characters; the buffer is a tag's worth over that.
  static char composed[48];
  if (composed[0] == '\0') formatMeshcoreVersion(MESHMASTER_MESHCORE_TAG, MESHMASTER_MESHCORE_PIN, composed, sizeof composed);
  return composed;
}

const char* boardName() { return MESHMASTER_BOARD; }

}  // namespace mm
