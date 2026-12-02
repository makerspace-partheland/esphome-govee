#include "bar_controls.h"

#if defined(USE_GOVEE_H6056) || defined(USE_H6022_SEGMENTS)

#include "esphome/components/light/light_state.h"
#include "esphome/core/log.h"

namespace esphome::govee_h6076 {

#ifdef USE_GOVEE_H6056
static const char *const TAG = "govee_h6056";

#ifdef USE_SWITCH
void BarControls::bind_switch(size_t index, BarSwitch *entity) {
  this->switches_[index] = entity;
  entity->bind(this, index);
  this->active_ = true;
}
#endif

void BarControls::bind_segment(size_t index, BarSegment *entity) {
  this->segments_[index] = entity;
  entity->bind(this, index);
  this->active_ = this->have_segments_ = true;
}

void BarControls::request_bar(size_t index, bool on) {
  if (this->locked_)
    return;
  const uint8_t mask = bar_protocol::BAR_POWER_BITS[index];
  if (on)
    this->desired_bars_ |= mask;
  else
    this->desired_bars_ &= ~mask;
  this->bar_dirty_ |= mask;
  // Read both bits before a read-modify-write, including changes made by the app or buttons.
  this->bars_known_ = false;
  this->bar_query_attempts_ = 0;
}

void BarControls::request_segment(size_t index, const protocol::Segment &segment) {
  if (this->locked_)
    return;
  const size_t bar = index / bar_protocol::SEGMENTS_PER_BAR;
  const auto mask = bar_protocol::BAR_POWER_BITS[bar];
  if ((segment.red | segment.green | segment.blue) != 0 && (!this->bars_known_ || !(this->bars_ & mask)))
    this->request_bar(bar, true);
  this->requested_segments_[index] = segment;
  const uint16_t segment_mask = 1U << index;
  this->color_dirty_ |= segment_mask;
  this->brightness_dirty_ |= segment_mask;
  this->segment_retries_ |= segment_mask;
  this->awaiting_readback_ &= ~segment_mask;
  this->readback_segments_ &= ~segment_mask;
}

void BarControls::clear_requests_() {
  this->bar_dirty_ = 0;
  this->color_dirty_ = this->brightness_dirty_ = 0;
  this->awaiting_readback_ = this->readback_segments_ = this->segment_retries_ = 0;
}

void BarControls::set_locked(bool locked) {
  this->locked_ = locked;
  if (locked)
    this->clear_requests_();
}

void BarControls::observe_segment_(size_t index, const protocol::Segment &segment, bool check_readback) {
  const uint16_t mask = 1U << index;
  const bool confirming = check_readback && (this->readback_segments_ & mask) != 0;
  const bool can_retry = (this->segment_retries_ & mask) != 0;
  const bool retry_pending = !can_retry && ((this->color_dirty_ | this->brightness_dirty_) & mask) != 0;
  if (!confirming && !retry_pending)
    return;
  const auto &requested = this->requested_segments_[index];
  const auto &previous = this->previous_segments_[index];
  const auto same_color = [](const protocol::Segment &a, const protocol::Segment &b) {
    return a.red == b.red && a.green == b.green && a.blue == b.blue;
  };
  const bool color_matches = same_color(segment, requested);
  const bool brightness_matches = segment.brightness == requested.brightness;
  const bool native_change = (!color_matches && !same_color(segment, previous)) ||
                             (!brightness_matches && segment.brightness != previous.brightness);
  if (retry_pending) {
    if (native_change || color_matches)
      this->color_dirty_ &= ~mask;
    if (native_change || brightness_matches)
      this->brightness_dirty_ &= ~mask;
    return;
  }
  this->readback_segments_ &= ~mask;
  this->segment_retries_ &= ~mask;
  if (color_matches && brightness_matches)
    return;
  // Retry an unchanged field. A new native value may have come from the app or controls.
  if (native_change)
    return;
  if (!can_retry) {
    ESP_LOGW(TAG, "Segment %u did not apply local changes", static_cast<unsigned>(index + 1));
    return;
  }
  if (!color_matches)
    this->color_dirty_ |= mask;
  if (!brightness_matches)
    this->brightness_dirty_ |= mask;
}

void BarControls::receive_report_(const uint8_t *data, bool check_readback) {
  if (!bar_protocol::valid_report(data))
    return;
  if (data[1] == 0x33) {
    if (data[2] & ~bar_protocol::BAR_POWER_MASK)
      return;
    this->bars_ = data[2];
    this->bars_known_ = true;
    for (size_t bar = 0; bar < bar_protocol::BAR_COUNT; ++bar) {
      const bool on = (this->bars_ & bar_protocol::BAR_POWER_BITS[bar]) != 0;
#ifdef USE_SWITCH
      if (this->switches_[bar] != nullptr)
        this->switches_[bar]->publish_state(on);
#endif
      const size_t first = bar * bar_protocol::SEGMENTS_PER_BAR;
      for (size_t index = first; index < first + bar_protocol::SEGMENTS_PER_BAR; ++index) {
        if (this->segments_[index] != nullptr)
          this->segments_[index]->report_bar_power(on);
      }
    }
    return;
  }
  const uint8_t report = data[2];
  if (report < 1 || report > bar_protocol::REPORT_COUNT)
    return;
  const size_t first = (report - 1) * bar_protocol::SEGMENTS_PER_REPORT;
  for (size_t offset = 0; offset < bar_protocol::SEGMENTS_PER_REPORT; ++offset) {
    const uint8_t *entry = data + 3 + offset * 4;
    auto *segment = this->segments_[first + offset];
    if (segment != nullptr && entry[0] <= 100) {
      const uint8_t brightness = entry[0] == 0 ? 100 : entry[0];
      const protocol::Segment reported{entry[1], entry[2], entry[3], brightness};
      this->observe_segment_(first + offset, reported, check_readback);
      segment->report(reported);
    }
  }
}

void BarControls::receive(uint8_t command, const uint8_t *data, size_t size) {
  if (!this->active_)
    return;
  constexpr size_t report_size = bar_protocol::Frame{}.size();
  if (command == 0x63 && size % report_size == 0) {
    for (size_t offset = 0; offset < size; offset += report_size)
      this->receive_report_(data + offset, true);
  } else if (command == 0xC1) {
    // Full-state replies can carry power and segment reports after the shared state fields.
    for (size_t offset = 13; offset + report_size <= size; ++offset) {
      if (data[offset] == 0xAA)
        this->receive_report_(data + offset, false);
    }
  }
}

bool BarControls::next(uint32_t now, bool connected, protocol::Packet &packet) {
  if (!this->active_)
    return false;
  if (!connected) {
    this->clear_requests_();
    this->bars_known_ = false;
    return false;
  }
  if (this->waiting(now))
    return false;
  if (this->readback_segments_ != 0) {
    ESP_LOGW(TAG, "Segment changes could not be confirmed");
    this->segment_retries_ &= ~this->readback_segments_;
    this->readback_segments_ = 0;
  }
  if (this->bar_dirty_ != 0) {
    if (!this->bars_known_) {
      if (this->bar_query_attempts_ >= 3) {
        this->clear_requests_();
        this->urgent_reports_ |= this->have_segments_ ? (1U << (bar_protocol::REPORT_COUNT + 1)) - 1 : 1U;
        ESP_LOGW(TAG, "Bar selection unavailable; ignoring local bar changes");
        return false;
      }
      ++this->bar_query_attempts_;
      packet = bar_protocol::query(bar_protocol::POWER_REPORT);
    } else {
      packet = bar_protocol::power(this->bars_, this->bar_dirty_, this->desired_bars_);
      this->bar_dirty_ = 0;
      this->urgent_reports_ |= 1U << bar_protocol::POWER_REPORT;
    }
  } else if (const uint16_t dirty = this->color_dirty_ | this->brightness_dirty_) {
    size_t index = 0;
    while ((dirty & (1U << index)) == 0)
      ++index;
    const uint16_t mask = 1U << index;
    const auto &segment = this->requested_segments_[index];
    if ((this->color_dirty_ & mask) != 0) {
      if ((this->segment_retries_ & mask) != 0)
        this->previous_segments_[index] = this->segments_[index]->reported_segment();
      packet = bar_protocol::segment_color(index, segment);
      this->color_dirty_ &= ~mask;
    } else {
      packet = bar_protocol::segment_brightness(index, segment.brightness);
      this->brightness_dirty_ &= ~mask;
    }
    if (((this->color_dirty_ | this->brightness_dirty_) & mask) == 0)
      this->awaiting_readback_ |= mask;
    this->urgent_reports_ |= 1U << (1 + index / bar_protocol::SEGMENTS_PER_REPORT);
  } else if (this->urgent_reports_ != 0) {
    uint8_t report = 0;
    while ((this->urgent_reports_ & (1U << report)) == 0)
      ++report;
    this->urgent_reports_ &= ~(1U << report);
    if (report != bar_protocol::POWER_REPORT) {
      const uint16_t report_mask = ((1U << bar_protocol::SEGMENTS_PER_REPORT) - 1)
                                  << ((report - 1) * bar_protocol::SEGMENTS_PER_REPORT);
      this->readback_segments_ = this->awaiting_readback_ & report_mask;
      this->awaiting_readback_ &= ~report_mask;
    }
    packet = bar_protocol::query(report);
  } else {
    if (uint32_t(now - this->last_poll_) < 1250)
      return false;
    this->last_poll_ = now;
    packet = bar_protocol::query(this->poll_report_);
    if (this->have_segments_)
      this->poll_report_ = (this->poll_report_ + 1) % (bar_protocol::REPORT_COUNT + 1);
  }
  this->sent_at_ = now;
  this->sent_ = true;
  return true;
}

#endif  // USE_GOVEE_H6056

light::LightTraits BarSegment::get_traits() {
  light::LightTraits traits;
  traits.set_supported_color_modes({light::ColorMode::RGB});
  return traits;
}

void BarSegment::update_state(light::LightState *state) {
  if (!this->known_ || !this->bar_power_known_ || this->publishing_)
    return;
  const auto &values = state->current_values;
  const auto channel = [state, &values](float value) -> uint8_t {
    return values.is_on() ? std::lround(state->gamma_correct_lut(value * values.get_color_brightness()) * 255) : 0;
  };
  const uint8_t brightness =
      std::clamp<int>(std::lround(state->gamma_correct_lut(values.get_brightness()) * 100), 1, 100);
  this->parent_->request_segment(this->index_,
                                 {channel(values.get_red()), channel(values.get_green()), channel(values.get_blue()),
                                  brightness});
  this->refresh_ = true;
}

void BarSegment::report_bar_power(bool on) {
  if (this->bar_power_known_ && this->bar_on_ == on)
    return;
  this->bar_power_known_ = true;
  this->bar_on_ = on;
  this->refresh_ = true;
  if (this->known_)
    this->report(this->reported_);
}

void BarSegment::report(const protocol::Segment &segment) {
  if (this->state_ == nullptr ||
      (this->known_ && !this->refresh_ && this->reported_.red == segment.red &&
       this->reported_.green == segment.green && this->reported_.blue == segment.blue &&
       this->reported_.brightness == segment.brightness))
    return;
  this->known_ = true;
  this->refresh_ = false;
  this->reported_ = segment;
  if (!this->bar_power_known_)
    return;
  const auto maximum = std::max({segment.red, segment.green, segment.blue});
  this->publishing_ = true;
  auto call = this->state_->make_call();
  call.set_state(this->bar_on_ && maximum != 0);
  call.set_color_mode(light::ColorMode::RGB);
  if (maximum != 0) {
    const float red = this->state_->gamma_uncorrect_lut(segment.red / 255.0f);
    const float green = this->state_->gamma_uncorrect_lut(segment.green / 255.0f);
    const float blue = this->state_->gamma_uncorrect_lut(segment.blue / 255.0f);
    call.set_rgb(red, green, blue);
    call.set_color_brightness(std::max({red, green, blue}));
  }
  call.set_brightness(this->state_->gamma_uncorrect_lut(segment.brightness / 100.0f));
  call.set_transition_length(0);
  call.set_save(false);
  call.perform();
  this->publishing_ = false;
}

}  // namespace esphome::govee_h6076

#endif
