#include "MqttWatchdog.h"

namespace mm {
namespace observer {

uint32_t allDownRebootAfterMs(uint32_t streak) {
  const uint32_t doublings = streak < kAllDownMaxDoublings ? streak : kAllDownMaxDoublings;
  return kAllDownRebootMs << doublings;
}

void MqttWatchdog::begin(uint32_t nowMs, uint32_t streak) {
  lastGoodMs_ = nowMs;
  streak_ = streak;
  counting_ = false;
  cleared_ = false;
  fired_ = false;
}

bool MqttWatchdog::step(uint32_t nowMs, bool enabled, int configured, int connected) {
  if (!enabled || configured <= 0) {
    // Nothing an observer is asked to reach: nothing to be down. The clock starts again from the
    // moment there is.
    counting_ = false;
    lastGoodMs_ = nowMs;
    return false;
  }
  if (connected > 0) {
    counting_ = false;
    lastGoodMs_ = nowMs;
    if (streak_ != 0) {
      streak_ = 0;
      cleared_ = true;
    }
    fired_ = false;
    return false;
  }
  counting_ = true;
  if (fired_) return false;  // asked once; the caller restarts
  if (nowMs - lastGoodMs_ >= allDownRebootAfterMs(streak_)) {
    fired_ = true;
    return true;
  }
  return false;
}

uint32_t MqttWatchdog::downForMs(uint32_t nowMs) const { return counting_ ? nowMs - lastGoodMs_ : 0; }

bool MqttWatchdog::takeStreakCleared() {
  const bool c = cleared_;
  cleared_ = false;
  return c;
}

}  // namespace observer
}  // namespace mm
