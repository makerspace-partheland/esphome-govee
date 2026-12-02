#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace esphome::govee_h6076 {

inline std::array<uint32_t, 7> render_running_light(uint32_t elapsed_ms) {
  constexpr uint32_t PERIOD_MS = 12000;
  constexpr float RUNNING_LIGHT_PI = 3.14159265f;
  const float phase = static_cast<float>(elapsed_ms % PERIOD_MS) / PERIOD_MS;
  const float position = 3.0f * (1.0f - std::cos(2.0f * RUNNING_LIGHT_PI * phase));
  const int left = static_cast<int>(std::floor(position));
  const float fraction = position - left;
  // A nearly linear handoff limits the slope in the middle. Both ends meet the steady color with zero slope.
  constexpr float SHOULDER = 0.12f;
  constexpr float SCALE = 1.0f / (1.0f - SHOULDER);
  float right_weight = (fraction - 0.5f * SHOULDER) * SCALE;
  if (fraction < SHOULDER) {
    right_weight = fraction * fraction * SCALE / (2.0f * SHOULDER);
  } else if (fraction > 1.0f - SHOULDER) {
    const float remaining = 1.0f - fraction;
    right_weight = 1.0f - remaining * remaining * SCALE / (2.0f * SHOULDER);
  }
  std::array<uint32_t, 7> colors;
  for (int i = 0; i < static_cast<int>(colors.size()); ++i) {
    const float weight = i == left ? 1.0f - right_weight : (i == left + 1 ? right_weight : 0.0f);
    const auto channel = [weight](int floor, int peak) {
      return static_cast<uint32_t>(std::lround(floor + (peak - floor) * weight));
    };
    colors[i] = (channel(24, 184) << 16) | (channel(40, 202) << 8) | channel(58, 125);
  }
  return colors;
}

}  // namespace esphome::govee_h6076
