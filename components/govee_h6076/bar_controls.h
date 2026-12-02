#pragma once

#include "esphome/core/defines.h"

#if defined(USE_GOVEE_H6056) || defined(USE_H6022_SEGMENTS)

#include "esphome/components/light/light_output.h"
#ifdef USE_SWITCH
#include "esphome/components/switch/switch.h"
#endif
#include "bar_protocol.h"

namespace esphome::govee_h6076 {

class SegmentController {
 public:
  virtual void request_segment(size_t index, const protocol::Segment &segment) = 0;
};
class BarSegment;
#ifdef USE_GOVEE_H6056
#ifdef USE_SWITCH
class BarSwitch;
#endif

class BarControls : public SegmentController {
 public:
#ifdef USE_SWITCH
  void bind_switch(size_t index, BarSwitch *entity);
#endif
  void bind_segment(size_t index, BarSegment *entity);
  void request_bar(size_t index, bool on);
  void request_segment(size_t index, const protocol::Segment &segment) override;
  void set_locked(bool locked);
  void receive(uint8_t command, const uint8_t *data, size_t size);
  bool next(uint32_t now, bool connected, protocol::Packet &packet);
  bool waiting(uint32_t now) const {
    return this->sent_ && uint32_t(now - this->sent_at_) < (this->readback_segments_ != 0 ? 500U : 180U);
  }

 protected:
  void clear_requests_();
  void receive_report_(const uint8_t *data, bool check_readback);
  void observe_segment_(size_t index, const protocol::Segment &segment, bool check_readback);
#ifdef USE_SWITCH
  std::array<BarSwitch *, bar_protocol::BAR_COUNT> switches_{};
#endif
  std::array<BarSegment *, bar_protocol::SEGMENT_COUNT> segments_{};
  std::array<protocol::Segment, bar_protocol::SEGMENT_COUNT> requested_segments_{};
  std::array<protocol::Segment, bar_protocol::SEGMENT_COUNT> previous_segments_{};
  uint16_t color_dirty_{0}, brightness_dirty_{0};
  uint16_t awaiting_readback_{0}, readback_segments_{0}, segment_retries_{0};
  uint8_t bars_{0}, desired_bars_{0}, bar_dirty_{0};
  uint8_t poll_report_{0}, urgent_reports_{0}, bar_query_attempts_{0};
  bool bars_known_{false}, sent_{false}, have_segments_{false}, active_{false}, locked_{false};
  uint32_t sent_at_{0}, last_poll_{0};
};

#ifdef USE_SWITCH
class BarSwitch final : public switch_::Switch {
 public:
  void bind(BarControls *parent, size_t index) {
    this->parent_ = parent;
    this->index_ = index;
  }

 protected:
  void write_state(bool state) override { this->parent_->request_bar(this->index_, state); }
  BarControls *parent_{nullptr};
  size_t index_{0};
};
#endif

#endif  // USE_GOVEE_H6056

class BarSegment final : public light::LightOutput {
 public:
  void bind(SegmentController *parent, size_t index) {
    this->parent_ = parent;
    this->index_ = index;
  }
  void setup_state(light::LightState *state) override { this->state_ = state; }
  light::LightTraits get_traits() override;
  void update_state(light::LightState *state) override;
  void write_state(light::LightState *) override {}
  void report_bar_power(bool on);
  void report(const protocol::Segment &segment);
#ifdef USE_H6022_SEGMENTS
  void restore_report() {
    if (this->known_) {
      this->refresh_ = true;
      this->report(this->reported_);
    }
  }
#endif
  bool has_report() const { return this->known_; }
  const protocol::Segment &reported_segment() const { return this->reported_; }

 protected:
  SegmentController *parent_{nullptr};
  light::LightState *state_{nullptr};
  size_t index_{0};
  protocol::Segment reported_{};
  bool bar_power_known_{false}, bar_on_{false};
  bool known_{false}, publishing_{false}, refresh_{false};
};

}  // namespace esphome::govee_h6076

#endif
