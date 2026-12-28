#include <gtest/gtest.h>

#include <vector>

#include "BatteryPercentFilter.h"

namespace {
constexpr uint32_t INTERVAL = BatteryPercentFilter::INTERVAL_MS;

auto constant(const int percent) {
  return [percent] { return percent; };
}
}  // namespace

TEST(BatteryPercentFilter, FirstReadingIgnoresOutliers) {
  BatteryPercentFilter filter;
  const std::vector<int> readings = {80, 12, 81, 100, 80};
  size_t next = 0;
  EXPECT_EQ(filter.update(0, false, [&] { return readings[next++]; }), 80);
}

TEST(BatteryPercentFilter, PageTurnsWithinTheIntervalDoNotReadAgain) {
  BatteryPercentFilter filter;
  filter.update(1000, false, constant(80));
  int reads = 0;
  const auto sagging = [&reads] {
    ++reads;
    return 40;
  };
  for (uint32_t ms = 2000; ms < 1000 + INTERVAL; ms += 1000) EXPECT_EQ(filter.update(ms, false, sagging), 80);
  EXPECT_EQ(reads, 0);
}

TEST(BatteryPercentFilter, DropsOnePointPerInterval) {
  BatteryPercentFilter filter;
  filter.update(0, false, constant(80));
  EXPECT_EQ(filter.update(INTERVAL, false, constant(60)), 79);
  EXPECT_EQ(filter.update(2 * INTERVAL, false, constant(60)), 78);
}

TEST(BatteryPercentFilter, NoiseNeverRaisesTheValueOnBattery) {
  BatteryPercentFilter filter;
  filter.update(0, false, constant(50));
  uint8_t previous = 50;
  for (uint32_t i = 1; i <= 40; ++i) {
    const uint8_t shown = filter.update(i * INTERVAL, false, constant(i % 2 ? 51 : 49));
    EXPECT_LE(shown, previous);
    EXPECT_GE(shown, 49);
    previous = shown;
  }
}

TEST(BatteryPercentFilter, RecoversFromALowFirstReading) {
  BatteryPercentFilter filter;
  filter.update(0, false, constant(40));
  uint8_t shown = 0;
  for (uint32_t i = 1; i <= 20; ++i) shown = filter.update(i * INTERVAL, false, constant(50));
  EXPECT_EQ(shown, 48);
}

TEST(BatteryPercentFilter, CatchesUpAfterALongGapWithoutOvershooting) {
  BatteryPercentFilter filter;
  filter.update(0, false, constant(90));
  EXPECT_EQ(filter.update(100 * INTERVAL, false, constant(85)), 85);
}

TEST(BatteryPercentFilter, ChargingStateStartsFresh) {
  BatteryPercentFilter filter;
  filter.update(0, false, constant(50));
  EXPECT_EQ(filter.update(1, true, constant(62)), 62);
  EXPECT_EQ(filter.update(1 + INTERVAL, true, constant(64)), 63);
  EXPECT_EQ(filter.update(2 + INTERVAL, false, constant(55)), 55);
}

TEST(BatteryPercentFilter, SurvivesTheMillisWrap) {
  BatteryPercentFilter filter;
  filter.update(UINT32_MAX - 1000, false, constant(70));
  EXPECT_EQ(filter.update(5000, false, constant(60)), 70);
  EXPECT_EQ(filter.update(INTERVAL, false, constant(60)), 69);
}
