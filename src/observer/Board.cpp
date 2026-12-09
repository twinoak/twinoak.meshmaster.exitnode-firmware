#include "Board.h"

#include <cstring>

#include "version.h"

namespace mm {
namespace observer {

namespace {

// Every profile this firmware has, in the order a reader meets them. A board is found here by
// the name its build gives MESHMASTER_BOARD, and a board that is not here is given the V3's -
// the least of everything, no PSRAM and two slots - because a wrong guess that is too small
// costs a slot and a wrong guess that is too large costs a boot.
const BoardProfile* const kProfiles[] = {&kHeltecV3, &kHeltecV4, &kThinkNodeM7};

const BoardProfile* g_override = nullptr;

}  // namespace

const BoardProfile& profileForName(const char* name) {
  if (name != nullptr) {
    for (const BoardProfile* p : kProfiles) {
      if (std::strcmp(p->name, name) == 0) return *p;
    }
  }
  return kHeltecV3;
}

// The profile this image is built for. **The board's name decides it** (task p1.28-81): until
// then it was BOARD_HAS_PSRAM, which is a property of two different boards and would have given
// the ThinkNode M7 - octal PSRAM, no panel, another radio - a Heltec V4's profile and a Heltec
// V4's name in `get mqtt.status`. On the host MESHMASTER_BOARD is undefined and
// mm::boardName() answers `unknown`, which no profile is called; the answer there is the V4's,
// the board with PSRAM, so that the tests written for both heaps in pile 1.7 run as written and
// a test of the V3's internal-only gate switches to kHeltecV3 by hand.
const BoardProfile& boardProfile() {
  if (g_override != nullptr) return *g_override;
#if defined(MESHMASTER_BOARD)
  return profileForName(mm::boardName());
#else
  return kHeltecV4;
#endif
}

void useBoardProfile(const BoardProfile* profile) { g_override = profile; }

const char* slotRefusal(int slot, const BoardProfile& board) {
  if (slot < board.slots) return nullptr;
  // Since task p1.9-37 every profile here has every slot kSlots has, so nothing a board of this
  // repository is given reaches this line; it is what a board with room for one broker would
  // say, and the tests say it through a profile of their own.
  return "this board has memory for one broker only";
}

}  // namespace observer
}  // namespace mm
