#pragma once

#ifdef USE_H6022_SEGMENTS
#include "bar_controls.h"

namespace esphome::govee_h6076 {

class H6022Segments final : public SegmentController {
 public:
  void bind(size_t index, BarSegment *entity) {
    this->entities_[index] = entity;
    entity->bind(this, index);
  }

  void request_segment(size_t index, const protocol::Segment &segment) override {
    if (this->locked_)
      return;
    this->requested_[index] = segment;
    this->colors_ |= 1U << index;
    this->levels_ |= 1U << index;
  }

  void cancel_pending() { this->colors_ = this->levels_ = 0; }

  void set_locked(bool locked) {
    this->locked_ = locked;
    if (locked)
      this->cancel_pending();
    for (auto *entity : this->entities_) {
      if (entity != nullptr)
        entity->restore_report();
    }
  }

  void observe(const uint8_t *data, size_t length) {
    if (length < 33 || (length - 13) % 20 != 0 || data[2] > 1 || data[3] > 100)
      return;
    bool active = data[2] && data[13] == 0xAA && data[14] == 5 && data[15] == 0x15;
    for (auto *entity : this->entities_) {
      if (entity == nullptr)
        continue;
      entity->report_bar_power(active);
      if (!entity->has_report() && !active)
        entity->report({0, 0, 0, 100});
    }
    for (size_t offset = 13; offset < length; offset += 20) {
      const uint8_t *frame = data + offset;
      if (frame[1] != 0xA5 || !bar_protocol::valid_report(frame) || frame[2] < 1 || frame[2] > 5)
        continue;
      for (size_t i = 0; i < 3; ++i) {
        auto *entity = this->entities_[(frame[2] - 1) * 3 + i];
        const auto *fields = frame + 3 + 4 * i;
        if (entity != nullptr && fields[0] <= 100)
          entity->report({fields[1], fields[2], fields[3], fields[0]});
      }
    }
  }

  protocol::Packet next(uint32_t now, protocol::Controller &controller) {
    if (!(this->colors_ | this->levels_) || controller.busy() || uint32_t(now - this->last_write_) < 150)
      return {};
    if (!controller.connected(now)) {
      this->colors_ = this->levels_ = 0;
      return {};
    }
    for (size_t i = 0; i < this->entities_.size(); ++i) {
      const uint16_t mask = 1U << i;
      if (!((this->colors_ | this->levels_) & mask))
        continue;
      const auto &s = this->requested_[i];
      if (!controller.state().power) {
        if (s.red || s.green || s.blue) {
          controller.request_power_and_brightness(true, controller.state().brightness);
        } else {
          this->colors_ &= ~mask;
          this->levels_ &= ~mask;
        }
        return {};
      }
      this->last_write_ = now;
      if (this->colors_ & mask) {
        this->colors_ &= ~mask;
        return protocol::encode_segment_color(mask, s.red, s.green, s.blue);
      }
      this->levels_ &= ~mask;
      return protocol::control_packet({0x33, 5, 0x15, 2, s.brightness, uint8_t(mask), uint8_t(mask >> 8)});
    }
    return {};
  }

 protected:
  std::array<BarSegment *, 15> entities_{};
  std::array<protocol::Segment, 15> requested_{};
  uint16_t colors_{0}, levels_{0};
  uint32_t last_write_{0};
  bool locked_{false};
};

}  // namespace esphome::govee_h6076
#endif
