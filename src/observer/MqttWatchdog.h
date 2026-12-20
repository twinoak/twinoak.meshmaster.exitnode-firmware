// The observer's own reboot guard: every broker slot down for ten minutes.
//
// The uplink's guard (agent/AgentLoop.h, kRebootAfterFailures and kRebootAfterFailingMs) restarts
// a board whose server calls have gone unanswered for an hour and a half - and only while the link
// still says it is up. Sunds (exit node 11, a ThinkNode M7 on PoE) went silent on 20 December 2026
// at 08:29 UTC with both slots configured and neither connected, and was found that way forty
// minutes later and power-cycled by hand; on 17 December an outage on the same board lasted 106
// minutes. A board that is an observer and has no broker at all is doing nothing an observer is
// for, and ten minutes of that - whatever the link says - is worth a restart.
//
// What it counts: the time since the observer last had **at least one** slot connected, while it
// is enabled and has at least one slot configured. One slot up is enough to reset it; so is the
// observer being turned off, or every slot being turned off.
//
// What it does not do is reboot a board whose brokers are simply away for a long time over and
// over: each restart it causes, without a slot having connected since, doubles the next wait -
// 10, 20, 40 and then 80 minutes at most. The streak is the caller's to keep across the restart
// (RTC memory on the board, src/main.cpp) and goes back to 0 the moment a slot connects.
//
// Host-portable: no Arduino, no clock of its own. test/test_mqtt_watchdog holds it to the above.

#pragma once

#include <cstdint>

namespace mm {
namespace observer {

constexpr uint32_t kAllDownRebootMs = 10u * 60u * 1000u;
constexpr uint32_t kAllDownMaxDoublings = 3;  // 10, 20, 40, 80 minutes

// The wait before a restart, after `streak` restarts of this guard's own with no slot since.
uint32_t allDownRebootAfterMs(uint32_t streak);

class MqttWatchdog {
 public:
  // `streak` is the count the board kept across its last restart(s); 0 after a power cut.
  void begin(uint32_t nowMs, uint32_t streak);

  // One pass. True when the board should restart now; the caller restarts (and bumps the streak
  // it keeps by one, which is streak() + 1).
  bool step(uint32_t nowMs, bool enabled, int configured, int connected);

  // How long every slot has been down, in ms, or 0 when the guard is not counting.
  uint32_t downForMs(uint32_t nowMs) const;
  uint32_t streak() const { return streak_; }
  uint32_t limitMs() const { return allDownRebootAfterMs(streak_); }
  // True the moment a slot connected after a streak: the caller clears what it keeps.
  bool takeStreakCleared();

 private:
  uint32_t lastGoodMs_ = 0;
  uint32_t streak_ = 0;
  bool counting_ = false;
  bool cleared_ = false;
  bool fired_ = false;
};

}  // namespace observer
}  // namespace mm
