#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

// Steady battery percentage for boards that only have a voltage reading.
//
// A page refresh or Wi-Fi pulls the voltage down for a moment, so readings taken
// while drawing jump around although the charge does not. This takes the median
// of a burst, looks at most every INTERVAL_MS, and then moves the shown value
// one point at a time. Moving against the expected direction (up on battery,
// down while charging) needs a clearly different reading, so noise around one
// value never makes the number flicker.
class BatteryPercentFilter {
 public:
  static constexpr uint32_t INTERVAL_MS = 30000;
  static constexpr int BURST = 5;
  static constexpr int REVERSAL_MARGIN = 3;

  // readPercent() returns one raw reading, 0..100.
  template <typename ReadPercent>
  uint8_t update(const uint32_t nowMs, const bool charging, ReadPercent readPercent) {
    // Charge current lifts the voltage, so the two states share no history.
    if (!seeded || charging != wasCharging) {
      shown = burstMedian(readPercent);
      seeded = true;
      wasCharging = charging;
      lastReadMs = nowMs;
      return shown;
    }
    const uint32_t intervals = (nowMs - lastReadMs) / INTERVAL_MS;
    if (intervals == 0) return shown;
    lastReadMs = nowMs;

    const int difference = static_cast<int>(burstMedian(readPercent)) - shown;
    const bool expected = charging ? difference > 0 : difference < 0;
    if (difference == 0 || (!expected && std::abs(difference) < REVERSAL_MARGIN)) return shown;
    // A long idle gap may have used several points.
    const int step = static_cast<int>(std::min<uint32_t>(intervals, std::abs(difference)));
    shown = static_cast<uint8_t>(shown + (difference > 0 ? step : -step));
    return shown;
  }

 private:
  template <typename ReadPercent>
  static uint8_t burstMedian(ReadPercent& readPercent) {
    std::array<uint8_t, BURST> samples;
    for (auto& sample : samples) sample = static_cast<uint8_t>(std::min<int>(readPercent(), 100));
    std::nth_element(samples.begin(), samples.begin() + BURST / 2, samples.end());
    return samples[BURST / 2];
  }

  uint32_t lastReadMs = 0;
  uint8_t shown = 0;
  bool seeded = false;
  bool wasCharging = false;
};
