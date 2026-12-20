// The observer's all-slots-down reboot guard (src/observer/MqttWatchdog.h).
#include <gtest/gtest.h>

#include "observer/MqttWatchdog.h"

using mm::observer::MqttWatchdog;
using mm::observer::allDownRebootAfterMs;

namespace {
constexpr uint32_t kMin = 60u * 1000u;
}

TEST(MqttWatchdog, TenMinutesWithEverySlotDownAsksForARestartOnce) {
  MqttWatchdog w;
  w.begin(0, 0);
  EXPECT_FALSE(w.step(1000, true, 2, 2));
  EXPECT_FALSE(w.step(2000, true, 2, 0));
  EXPECT_FALSE(w.step(1000 + 10 * kMin - 1, true, 2, 0));
  EXPECT_TRUE(w.step(1000 + 10 * kMin, true, 2, 0));
  EXPECT_FALSE(w.step(1000 + 11 * kMin, true, 2, 0)) << "asked once";
}

TEST(MqttWatchdog, OneSlotUpIsEnough) {
  MqttWatchdog w;
  w.begin(0, 0);
  for (uint32_t t = 0; t <= 60 * kMin; t += kMin) EXPECT_FALSE(w.step(t, true, 2, 1));
  EXPECT_EQ(0u, w.downForMs(60 * kMin));
}

TEST(MqttWatchdog, AReconnectStartsTheTenMinutesAgain) {
  MqttWatchdog w;
  w.begin(0, 0);
  EXPECT_FALSE(w.step(9 * kMin, true, 2, 0));
  EXPECT_FALSE(w.step(9 * kMin + 1, true, 2, 1));
  EXPECT_FALSE(w.step(18 * kMin, true, 2, 0));
  EXPECT_TRUE(w.step(19 * kMin + 1, true, 2, 0));
}

TEST(MqttWatchdog, TheTenMinutesCountFromBootWhenNothingEverConnects) {
  MqttWatchdog w;
  w.begin(5000, 0);
  EXPECT_FALSE(w.step(5000 + 10 * kMin - 1, true, 1, 0));
  EXPECT_TRUE(w.step(5000 + 10 * kMin, true, 1, 0));
}

TEST(MqttWatchdog, AnObserverThatIsOffOrHasNoSlotIsNeverDown) {
  MqttWatchdog w;
  w.begin(0, 0);
  EXPECT_FALSE(w.step(30 * kMin, false, 2, 0));
  EXPECT_FALSE(w.step(60 * kMin, true, 0, 0));
  EXPECT_EQ(0u, w.downForMs(60 * kMin));
  // And the clock starts when a slot is configured, not at boot.
  EXPECT_FALSE(w.step(60 * kMin + 10 * kMin - 1, true, 1, 0));
  EXPECT_TRUE(w.step(60 * kMin + 10 * kMin, true, 1, 0));
}

TEST(MqttWatchdog, EachRestartWithNoSlotSinceDoublesTheWaitUpToEightyMinutes) {
  EXPECT_EQ(10 * kMin, allDownRebootAfterMs(0));
  EXPECT_EQ(20 * kMin, allDownRebootAfterMs(1));
  EXPECT_EQ(40 * kMin, allDownRebootAfterMs(2));
  EXPECT_EQ(80 * kMin, allDownRebootAfterMs(3));
  EXPECT_EQ(80 * kMin, allDownRebootAfterMs(50));

  MqttWatchdog w;
  w.begin(0, 2);
  EXPECT_FALSE(w.step(40 * kMin - 1, true, 2, 0));
  EXPECT_TRUE(w.step(40 * kMin, true, 2, 0));
}

TEST(MqttWatchdog, ASlotConnectingClearsTheStreakAndSaysSoOnce) {
  MqttWatchdog w;
  w.begin(0, 3);
  EXPECT_FALSE(w.takeStreakCleared());
  EXPECT_FALSE(w.step(kMin, true, 2, 1));
  EXPECT_EQ(0u, w.streak());
  EXPECT_TRUE(w.takeStreakCleared());
  EXPECT_FALSE(w.takeStreakCleared());
  EXPECT_FALSE(w.step(kMin + 10 * kMin - 1, true, 2, 0));
  EXPECT_TRUE(w.step(kMin + 10 * kMin, true, 2, 0));
}

TEST(MqttWatchdog, MillisWrappingDoesNotFireEarly) {
  MqttWatchdog w;
  const uint32_t start = 0xFFFFFFFFu - 2 * kMin;
  w.begin(start, 0);
  EXPECT_FALSE(w.step(start + 1, true, 2, 0));
  EXPECT_FALSE(w.step(start + 9 * kMin, true, 2, 0));  // wrapped past 0
  EXPECT_TRUE(w.step(start + 10 * kMin, true, 2, 0));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
