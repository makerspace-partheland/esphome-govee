#pragma once

#include "protocol.h"

namespace esphome::govee_h6076::bar_protocol {

constexpr size_t BAR_COUNT = 2;
constexpr size_t SEGMENTS_PER_BAR = 6;
constexpr size_t SEGMENT_COUNT = BAR_COUNT * SEGMENTS_PER_BAR;
constexpr size_t SEGMENTS_PER_REPORT = 4;
constexpr uint8_t REPORT_COUNT = SEGMENT_COUNT / SEGMENTS_PER_REPORT;
constexpr uint8_t POWER_REPORT = 0;
constexpr std::array<uint8_t, BAR_COUNT> BAR_POWER_BITS{0x01, 0x10};
constexpr uint8_t BAR_POWER_MASK = BAR_POWER_BITS[0] | BAR_POWER_BITS[1];

using Frame = std::array<uint8_t, 20>;

inline protocol::Packet wrap(Frame frame) {
  return protocol::control_packet(frame);
}

inline bool valid_report(const uint8_t *data) {
  if (data[0] != 0xAA || (data[1] != 0x33 && data[1] != 0xA5))
    return false;
  uint8_t checksum = 0;
  for (size_t i = 0; i < Frame{}.size(); ++i)
    checksum ^= data[i];
  return checksum == 0;
}

inline protocol::Packet query(uint8_t report) {
  return wrap({0xAA, uint8_t(report == POWER_REPORT ? 0x33 : 0xA5), report});
}

inline protocol::Packet power(uint8_t current, uint8_t changed, uint8_t requested) {
  const uint8_t power = (current & ~changed) | (requested & changed);
  return wrap({0x33, 0x33, power});
}

// The app orders the 12 mask bits by bar and from base to tip within each bar.
inline protocol::Packet segment_color(size_t index, const protocol::Segment &segment) {
  if (index >= SEGMENT_COUNT)
    return {};
  return protocol::encode_segment_color(1U << index, segment.red, segment.green, segment.blue);
}

inline protocol::Packet segment_brightness(size_t index, uint8_t brightness) {
  if (index >= SEGMENT_COUNT || brightness < 1 || brightness > 100)
    return {};
  const uint16_t mask = 1U << index;
  return wrap({0x33, 0x05, 0x15, 2, brightness, uint8_t(mask), uint8_t(mask >> 8)});
}

}  // namespace esphome::govee_h6076::bar_protocol
