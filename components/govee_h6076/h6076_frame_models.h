#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace esphome::govee_h6076 {
namespace h6076_frame_detail {

constexpr double MODEL_PI = 3.14159265358979323846;

constexpr uint32_t rgb(uint32_t red, uint32_t green, uint32_t blue) { return red << 16 | green << 8 | blue; }
constexpr uint32_t channel(uint32_t color, unsigned shift) { return (color >> shift) & 255U; }

inline uint32_t round_channel(double value) {
  const auto lower = static_cast<uint32_t>(value);
  const auto fraction = value - lower;
  return lower + (fraction > 0.5 || (fraction == 0.5 && (lower & 1U)));
}

inline uint32_t tint(uint32_t dark, uint32_t light, double strength) {
  const auto blend = [=](unsigned shift) {
    const double from = channel(dark, shift);
    return round_channel(from + (channel(light, shift) - from) * strength);
  };
  return rgb(blend(16), blend(8), blend(0));
}

inline double smooth(double value) {
  value = std::clamp(value, 0.0, 1.0);
  return value * value * (3.0 - 2.0 * value);
}

inline double window(double value, double attack, double release) {
  return smooth(value / attack) * smooth((1.0 - value) / release);
}

inline double lobe(double offset, double radius) {
  return std::abs(offset) < radius ? (1.0 + std::cos(MODEL_PI * offset / radius)) * 0.5 : 0.0;
}

inline double phase(uint32_t elapsed_ms, uint32_t period_ms) {
  const double seconds = elapsed_ms / 1000.0;
  const double period = period_ms / 1000.0;
  return std::fmod(seconds, period) / period;
}

template<typename Render> inline std::array<uint32_t, 7> render_zones(Render render) {
  std::array<uint32_t, 7> colors{};
  for (size_t zone = 0; zone < colors.size(); ++zone)
    colors[zone] = render(static_cast<double>(zone) / (colors.size() - 1));
  return colors;
}

struct Tongue {
  double onset;
  double lifetime;
  double height;
  double radius;
  uint32_t color;
};

constexpr std::array<Tongue, 9> TONGUES{{
    {0.5, 6.7, .74, .36, rgb(189, 82, 24)},
    {2.8, 7.5, .99, .33, rgb(155, 55, 15)},
    {5.9, 5.2, .60, .30, rgb(174, 66, 17)},
    {8.3, 7.7, .86, .38, rgb(205, 98, 31)},
    {11.4, 6.6, .69, .31, rgb(168, 60, 16)},
    {13.9, 6.0, .92, .35, rgb(188, 81, 25)},
    {17.2, 7.0, .82, .33, rgb(208, 103, 37)},
    {20.1, 5.8, .70, .31, rgb(157, 56, 14)},
    {22.8, 6.2, .89, .35, rgb(178, 73, 21)},
}};

struct Ember {
  double center;
  double radius;
  double flame;
  double wake;
  uint32_t color;
};

}  // namespace h6076_frame_detail

inline std::array<uint32_t, 7> render_tidal_drift(uint32_t elapsed_ms) {
  using namespace h6076_frame_detail;
  const double progress = phase(elapsed_ms, 21000);
  const double travel = (1.0 - std::cos(2.0 * MODEL_PI * progress)) * .5;
  const double center = -.20 + 1.32 * travel;
  const double exposure = window(progress, .17, .17);
  return render_zones([=](double position) {
    const auto base = tint(rgb(6, 25, 30), rgb(8, 21, 28), position);
    const auto daylight = tint(rgb(57, 141, 146), rgb(97, 161, 130), position);
    return tint(base, daylight, lobe(position - center, .47) * exposure);
  });
}

inline std::array<uint32_t, 7> render_copper_glow(uint32_t elapsed_ms) {
  using namespace h6076_frame_detail;
  constexpr double DESIGN_PERIOD = 24.0;
  const double time = phase(elapsed_ms, 35000) * DESIGN_PERIOD;
  std::array<Ember, TONGUES.size()> embers{};
  size_t count = 0;
  for (const auto &tongue : TONGUES) {
    double since_onset = time - tongue.onset;
    if (since_onset < 0.0)
      since_onset += DESIGN_PERIOD;
    const double age = since_onset / tongue.lifetime;
    if (age >= 1.0)
      continue;
    embers[count++] = {-.13 + (tongue.height + .13) * smooth(age), tongue.radius,
                       .82 * window(age, .27, .49), .25 * window(age, .45, .35), tongue.color};
  }
  return render_zones([&](double position) {
    const uint32_t base = tint(rgb(42, 13, 5), rgb(21, 7, 5), position);
    std::array<double, 3> unlit{1.0, 1.0, 1.0};
    constexpr std::array<unsigned, 3> SHIFTS{16, 8, 0};
    for (size_t i = 0; i < count; ++i) {
      const auto &ember = embers[i];
      const double offset = position - ember.center;
      const double energy = ember.flame * lobe(offset, ember.radius) +
                            ember.wake * lobe(offset + .19, ember.radius + .08);
      for (size_t ch = 0; ch < SHIFTS.size(); ++ch)
        unlit[ch] *= 1.0 - energy * channel(ember.color, SHIFTS[ch]) / 255.0;
    }
    uint32_t color = 0;
    for (size_t ch = 0; ch < SHIFTS.size(); ++ch) {
      const double floor = channel(base, SHIFTS[ch]);
      color |= round_channel(floor + (255.0 - floor) * (1.0 - unlit[ch])) << SHIFTS[ch];
    }
    return color;
  });
}

inline std::array<uint32_t, 7> render_colour_signal(uint32_t elapsed_ms) {
  using namespace h6076_frame_detail;
  const double time = phase(elapsed_ms, 24000) * 16.8;
  return render_zones([=](double position) {
    const auto base = tint(rgb(14, 11, 19), rgb(11, 12, 21), position);
    const double warm_phase = (time - .65 - 3.2 * position) / 3.45;
    const double echo_phase = (time - 7.5 - 2.55 * (1.0 - position)) / 2.8;
    const double warm = window(warm_phase, .43, .48);
    const double echo = .48 * window(echo_phase, .44, .45);
    const auto glow = tint(rgb(181, 82, 40), rgb(163, 104, 57), position);
    const auto reflection = tint(rgb(48, 108, 157), rgb(44, 128, 163), position);
    return tint(tint(base, glow, warm), reflection, echo);
  });
}

}  // namespace esphome::govee_h6076
