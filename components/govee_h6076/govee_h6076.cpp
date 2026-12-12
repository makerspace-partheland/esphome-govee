#include "govee_h6076.h"

#include <algorithm>
#include <cmath>
#include "esphome/core/hal.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#if defined(USE_GOVEE_H6022) && defined(USE_LIBRETINY)
#include <Serial.h>
#include <cmsis_compiler.h>
#endif
#ifdef USE_GOVEE_DREAMVIEW_STATUS
#include "esphome/components/network/util.h"
#endif

#ifdef USE_ESP32
#include "sdkconfig.h"
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG || CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG || CONFIG_ESP_CONSOLE_USB_CDC
#error "GPIO18/19 must be reserved for the FR8018H UART, not a USB console."
#endif
#endif

namespace esphome::govee_h6076 {

static const char *const TAG = "govee_h6076";

void GoveeLight::set_music_color(uint8_t index, uint32_t rgb, bool enabled) {
  if (index >= protocol::MUSIC_COLOR_COUNT || (this->is_h6022_() && this->participant_locked()))
    return;
  this->palette_[index * 3] = rgb >> 16;
  this->palette_[index * 3 + 1] = rgb >> 8;
  this->palette_[index * 3 + 2] = rgb;
  this->palette_enabled_ = enabled ? this->palette_enabled_ | (1U << index) : this->palette_enabled_ & ~(1U << index);
  this->controller_.set_palette(this->palette_, this->palette_enabled_);
#ifdef USE_H6022_PROGRAM_SELECT
  if (this->program_select_ != nullptr)
    this->program_select_->set_palette(protocol::active_palette(this->palette_, this->palette_enabled_));
#endif
#ifdef USE_GOVEE_MUSIC_COLORS
  if (this->music_colors_[index] != nullptr)
    this->music_colors_[index]->publish_color(rgb, enabled);
#endif
}

#ifdef USE_GOVEE_MUSIC_COLORS
void GoveeMusicColorLight::update_state(light::LightState *state) {
  if (this->publishing_)
    return;
  const auto &values = state->current_values;
  // Preserve the color independently of the requested switch state. During an
  // off transition the slot must disappear, not fade into an extra black entry.
  const auto channel = [state, &values](float value) {
    return static_cast<uint8_t>(
        std::lround(state->gamma_correct_lut(value * values.get_brightness() * values.get_color_brightness()) * 255));
  };
  this->controlling_ = true;
  this->parent_->set_music_color(this->color_index_,
                                 (uint32_t(channel(values.get_red())) << 16) |
                                     (uint32_t(channel(values.get_green())) << 8) | channel(values.get_blue()),
                                 state->remote_values.is_on());
  this->controlling_ = false;
}

void GoveeMusicColorLight::publish_color(uint32_t rgb, bool enabled) {
  if (this->state_ == nullptr || this->controlling_)
    return;
  this->publishing_ = true;
  auto call = this->state_->make_call();
  call.set_state(enabled);
  if (rgb != 0) {
    const float red = this->state_->gamma_uncorrect_lut(((rgb >> 16) & 0xFF) / 255.0f);
    const float green = this->state_->gamma_uncorrect_lut(((rgb >> 8) & 0xFF) / 255.0f);
    const float blue = this->state_->gamma_uncorrect_lut((rgb & 0xFF) / 255.0f);
    call.set_rgb(red, green, blue);
    call.set_color_brightness(1.0f);
    call.set_brightness(std::max({red, green, blue}));
  } else {
    call.set_rgb(0, 0, 0);
    call.set_color_brightness(0);
  }
  call.set_transition_length(0);
  call.perform();
  this->publishing_ = false;
}
#endif

#ifdef USE_GOVEE_SEGMENT_LIGHTS
void GoveeSegmentLight::update_state(light::LightState *state) {
  // LightState restores itself during setup; only later user commands select a pattern.
  if (this->publishing_ || !this->initialized_)
    return;
  if (this->parent_->participant_locked()) {
    this->has_published_ = false;
    this->publish_segment(this->published_segment_, this->published_active_);
    return;
  }
  const auto &values = state->current_values;
  const auto channel = [state, &values](float value) {
    return static_cast<uint8_t>(std::lround(state->gamma_correct_lut(value * values.get_color_brightness()) * 255));
  };
  const uint32_t color = (uint32_t(channel(values.get_red())) << 16) | (uint32_t(channel(values.get_green())) << 8) |
                         channel(values.get_blue());
  const uint8_t brightness =
      values.is_on() ? static_cast<uint8_t>(std::lround(state->gamma_correct_lut(values.get_brightness()) * 100)) : 0;
  this->controlling_ = true;
  this->parent_->control_segment(this->segment_index_, color, brightness);
  this->controlling_ = false;
}

void GoveeSegmentLight::write_state(light::LightState *) { this->initialized_ = true; }

void GoveeSegmentLight::publish_segment(const protocol::Segment &segment, bool active) {
  if (!this->initialized_)
    return;
  const bool on = active && segment.brightness != 0;
  const auto &previous = this->published_segment_;
  if (this->has_published_ && this->published_active_ == on && previous.red == segment.red &&
      previous.green == segment.green && previous.blue == segment.blue && previous.brightness == segment.brightness)
    return;
  this->published_segment_ = segment;
  this->published_active_ = on;
  this->has_published_ = true;
  // Preserve an in-flight transition, but do not cache a power state that was not published.
  if (this->controlling_) {
    if (on != this->state_->remote_values.is_on())
      this->has_published_ = false;
    return;
  }
  this->publishing_ = true;
  auto call = this->state_->make_call();
  call.set_state(on);
  const float red = this->state_->gamma_uncorrect_lut(segment.red / 255.0f);
  const float green = this->state_->gamma_uncorrect_lut(segment.green / 255.0f);
  const float blue = this->state_->gamma_uncorrect_lut(segment.blue / 255.0f);
  // LightCall normalizes RGB channels; retain their intensity separately, including black.
  call.set_rgb(red, green, blue);
  call.set_color_brightness(std::max({red, green, blue}));
  // Keep the last nonzero brightness available for the next turn-on command.
  if (segment.brightness != 0)
    call.set_brightness(this->state_->gamma_uncorrect_lut(segment.brightness / 100.0f));
  call.set_transition_length(0);
  call.set_save(false);
  call.perform();
  this->publishing_ = false;
}

void GoveeSegmentsEffect::init() { this->state_->add_remote_values_listener(this); }

void GoveeSegmentsEffect::control_segment(size_t index, uint32_t color, uint8_t brightness) {
  this->set_segment(index, color, brightness);
  if (this->state_ == nullptr || (brightness == 0 && !this->active_))
    return;
  const bool any_on = std::any_of(this->segments_.begin(), this->segments_.end(),
                                  [](const protocol::Segment &segment) { return segment.brightness != 0; });
  auto call = this->state_->make_call();
  call.set_state(any_on);
  if (any_on)
    call.set_effect(this->get_index());
  call.set_transition_length(0);
  call.perform();
}

void GoveeSegmentsEffect::publish_segments_() {
  const bool active = this->active_ && this->state_ != nullptr && this->state_->remote_values.is_on();
  for (size_t i = 0; i < this->segment_lights_.size(); ++i) {
    if (this->segment_lights_[i] != nullptr)
      this->segment_lights_[i]->publish_segment(this->segments_[i], active);
  }
}
#endif

#ifdef USE_GOVEE_DREAMVIEW_STATUS
void GoveeLight::reserve_status_generation_(uint64_t generation) {
  if (generation != 0 && this->status_boot_preference_.save(&generation) && global_preferences->sync()) {
    this->status_boot_ = generation;
  } else {
    ESP_LOGE(TAG, "Could not reserve a DreamView boot generation; status transport is unavailable");
  }
}

void GoveeLight::setup_status_generation_() {
  // This counter is device-wide, independent of entity names. Subsequent
  // nonces use RAM only. A normal restart never needs a network clock.
  this->status_boot_preference_ = global_preferences->make_preference<uint64_t>(0x476F764EU);
  uint64_t previous;
  if (this->status_boot_preference_.load(&previous)) {
    this->reserve_status_generation_(previous + 1);
    return;
  }
  if (this->is_h6022_()) {
#if defined(USE_GOVEE_H6022) && defined(USE_TIME)
    if (this->time_source_ != nullptr) {
      this->status_waiting_for_time_ = true;
      this->time_source_->add_on_time_sync_callback([this] {
        if (!this->status_waiting_for_time_ || this->status_epoch_ != 0)
          return;
        // Capture the authenticated HA time in its own synchronization callback.
        const auto stamp = this->time_source_->utcnow();
        if (stamp.is_valid() && uint64_t(stamp.timestamp) <= UINT32_MAX) {
          this->status_epoch_ = static_cast<uint32_t>(stamp.timestamp);
          this->status_epoch_at_ = App.get_loop_component_start_time();
        }
      });
    }
#endif
    return;
  }
  uint64_t seed;
  if (random_bytes(reinterpret_cast<uint8_t *>(&seed), sizeof(seed)))
    this->reserve_status_generation_(seed + 1);
}
#endif

void GoveeLight::setup() {
  this->controller_.begin(millis());
#ifdef USE_GOVEE_DREAMVIEW_STATUS
  if (this->status_transport_ != nullptr) {
    this->participant_preference_ = global_preferences->make_preference<protocol::DreamViewStoredParticipant>(
        this->state_->get_object_id_hash() ^ 0x476F7654U);
    this->status_started_at_ = millis();
    this->setup_status_generation_();
    this->status_transport_->add_listener([this](std::span<const uint8_t> data) {
      if (this->status_boot_ == 0 || !this->fr_address_known_)
        return;
      const uint32_t now = millis();
#ifdef USE_GOVEE_DREAMVIEW
      if (this->dreamview_enabled_) {
        // Revoke a stale offer before answering if native state changed.
        this->service_dreamview_status_(now);
        auto response = this->status_master_.answer(this->status_auth_, data.data(), data.size(), now);
        if (response.size != 0)
          this->status_transport_->send_packet(response.bytes.data(), response.size);
        return;
      }
#endif
      if (this->participant_.confirm(this->status_auth_, data.data(), data.size(), now)) {
        this->service_dreamview_status_(now);
        return;
      }
      const auto request = this->participant_.request(
          this->status_auth_, data.data(), data.size(), now,
          [this](protocol::DreamViewNonce &nonce) { return this->next_status_nonce_(nonce); });
      if (request.size != 0)
        this->status_transport_->send_packet(request.bytes.data(), request.size);
    });
    this->service_dreamview_status_(millis());
  }
#endif
#ifdef USE_GOVEE_DREAMVIEW
  if (this->dreamview_enabled_) {
    // Separate the group receipt from the light's own restore preference.
    this->dreamview_preference_ = global_preferences->make_preference<protocol::DreamViewStoredGroup>(
        this->state_->get_object_id_hash() ^ 0x476F7644U);
    protocol::DreamViewStoredGroup stored;
    this->dreamview_preference_.load(&stored);
    this->dreamview_brightness_preference_ = global_preferences->make_preference<protocol::DreamViewStoredBrightness>(
        this->state_->get_object_id_hash() ^ 0x476F7642U);
    protocol::DreamViewStoredBrightness brightness;
    this->dreamview_brightness_preference_.load(&brightness);
    this->controller_.dreamview().set_members(this->dreamview_members_, this->dreamview_member_count_, stored,
                                              brightness);
    this->dreamview_power_preference_ = global_preferences->make_preference<protocol::DreamViewStoredPowerPause>(
        this->state_->get_object_id_hash() ^ 0x476F7650U);
    protocol::DreamViewStoredPowerPause power;
    if (this->dreamview_power_preference_.load(&power) &&
        power.matches(this->dreamview_members_, this->dreamview_member_count_)) {
      this->saved_dreamview_power_pause_ = power.paused;
      this->controller_.restore_dreamview_power_pause(power.paused);
    }
  }
#endif
  if (this->native_sleep_enabled_) {
    this->controller_.enable_sleep_support(!this->is_h6022_());
    if (!this->is_h6022_())
      this->controller_.request_timer_inventory();
  }
  this->status_set_warning();
}

bool GoveeLight::start_native_sleep(int minutes) {
  if (this->participant_locked() || !this->native_sleep_enabled_ || !this->controller_.connected(millis()) ||
      minutes < 10 || minutes > 240)
    return false;
  const auto &state = this->controller_.state();
  const uint8_t brightness =
      !this->is_h6022_() && state.temperature == 0 && !this->controller_.effect_requested()
          ? static_cast<uint8_t>(
                std::lround(this->state_->gamma_correct_lut(
                                this->static_rgb_brightness_.brightness_percent(
                                    state, [this](float value) { return this->state_->gamma_uncorrect_lut(value); }) /
                                100.0f) *
                            100))
          : state.brightness;
  if (brightness < 10 || brightness > 100)
    return false;
  protocol::SleepSettings settings;
  settings.minutes = minutes;
  settings.brightness = brightness;
  if (!this->controller_.start_sleep(settings))
    return false;
  this->publish_controller_state_(true);
  return true;
}

light::LightTraits GoveeLight::get_traits() {
  light::LightTraits traits;
  if (this->is_h6056_() || this->is_h6022_()) {
    traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::COLOR_TEMPERATURE});
    traits.set_min_mireds(1000000.0f / MAX_WHITE_TEMPERATURE);
    traits.set_max_mireds(1000000.0f / this->warm_white_kelvin_());
  } else {
    // The H6076 has a fixed warm-white light source (2200 K).
    traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::WHITE});
  }
  return traits;
}

#ifdef USE_GOVEE_DREAMVIEW
void GoveeLight::queue_group_brightness_(uint8_t brightness) {
  const auto &group = this->controller_.dreamview();
  if (!group.brightness_mode_control() || group.requested_same_brightness()) {
    this->pending_group_brightness_ = brightness;
    this->group_brightness_pending_ = true;
  }
}
#endif

#ifdef USE_GOVEE_H6056
protocol::State GoveeLight::h6056_color_(light::LightState *state) const {
  const auto &values = state->current_values;
  if (values.get_color_mode() == light::ColorMode::COLOR_TEMPERATURE) {
    const auto temperature =
        std::clamp<int>(std::lround(values.get_color_temperature_kelvin()), WHITE_TEMPERATURE, MAX_WHITE_TEMPERATURE);
    return {false, 0, 0, 0, 0, uint16_t(temperature)};
  }
  const auto channel = [state, &values](float value) -> uint8_t {
    return std::lround(state->gamma_correct_lut(value * values.get_color_brightness()) * 255);
  };
  return {false, 0, channel(values.get_red()), channel(values.get_green()), channel(values.get_blue()), 0};
}

void GoveeLight::update_h6056_state_(light::LightState *state) {
  if (!this->h6056_color_known_)
    return;
  const auto &values = state->current_values;
  if (!values.is_on()) {
    this->controller_.request_power_and_brightness(false, this->controller_.state().brightness);
    return;
  }
  const uint8_t brightness =
      std::clamp<int>(std::lround(state->gamma_correct_lut(values.get_brightness()) * 100), 1, 100);
  auto color = this->h6056_color_(state);
  const bool effect_requested = this->controller_.effect_requested();
  // Compare against the color presented to ESPHome. An FR report may have already changed the
  // controller's RGB shadow without having reached HA when a brightness-only call arrives.
  if (effect_requested || protocol::same_color(color, this->h6056_light_color_)) {
    this->controller_.request_power_and_brightness(true, brightness);
#ifdef USE_GOVEE_DREAMVIEW
    if (!effect_requested && this->controller_.dreamview_selected())
      this->queue_group_brightness_(brightness);
#endif
    return;
  }
  this->h6056_light_color_ = color;
  color.power = true;
  color.brightness = brightness;
  this->controller_.request(color);
}

#ifdef USE_BINARY_SENSOR
void GoveeLight::receive_h6056_music_status_(const uint8_t *data, size_t length, uint32_t now) {
  if (this->local_music_sensor_ == nullptr || length < 13 || data[2] > 1 || data[3] > 100)
    return;

  // The native C1 main-mode byte changed when the App applied a local music program.
  // Opening the music tab alone left the static color mode unchanged.
  static constexpr uint8_t SCENE_MODE = 0x01;
  static constexpr uint8_t LOCAL_MUSIC_MODE = 0x04;
  static constexpr uint8_t COLOR_MODE = 0x05;
  this->local_music_report_at_ = now;
  const uint8_t mode = data[7];
  this->local_music_known_ = data[2] == 0 || mode == SCENE_MODE || mode == LOCAL_MUSIC_MODE || mode == COLOR_MODE;
  this->local_music_active_ = data[2] != 0 && mode == LOCAL_MUSIC_MODE;
}

void GoveeLight::publish_h6056_music_status_(uint32_t now) {
  if (this->local_music_sensor_ == nullptr)
    return;
  if (!this->local_music_known_ || uint32_t(now - this->local_music_report_at_) >= protocol::LINK_TIMEOUT_MS) {
    if (this->published_local_music_.has_value()) {
      this->published_local_music_.reset();
      this->local_music_sensor_->invalidate_state();
    }
    return;
  }
  bool active = this->local_music_active_;
#ifdef USE_GOVEE_DREAMVIEW_STATUS
  active &= !this->participant_.selected(now);
#endif
#ifdef USE_GOVEE_DREAMVIEW
  active &= !this->controller_.dreamview_selected();
#endif
  if (this->published_local_music_ == active)
    return;
  this->published_local_music_ = active;
  this->local_music_sensor_->publish_state(active);
}
#endif
#endif

void GoveeLight::update_state(light::LightState *state) {
  if (this->publishing_)
    return;
  if (this->participant_locked()) {
    this->participant_rejected_ = true;
    return;
  }
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  if (this->controller_.running_light_requested()) {
    auto color = state->remote_values;
    color.set_state(true);
    color.set_brightness(1.0f);
    if (this->running_light_color_ && *this->running_light_color_ != color) {
      this->controller_.stop_music();
      this->clear_running_effect_ = state->get_current_effect_index();
    }
    this->running_light_color_ = color;
  }
#endif
  const auto &values = state->current_values;
  const auto correct = [state](float value) { return state->gamma_correct_lut(value); };
  const protocol::RgbLightValues rgb_values{values.get_brightness(), values.get_color_brightness(), values.get_red(),
                                            values.get_green(), values.get_blue()};
  bool native_state_ready = this->controller_.ready();
#ifdef USE_GOVEE_DREAMVIEW
  const auto &native_group = this->controller_.dreamview();
  native_state_ready &=
      !this->dreamview_enabled_ || (this->initial_native_state_published_ &&
                                    this->controller_.dreamview_selection_known() && !native_group.startup_pending() &&
                                    (!this->controller_.dreamview_selected() ||
                                     !native_group.brightness_mode_control() || native_group.brightness_mode_known()));
#endif
  if (!native_state_ready) {
    // Associate restore values only; this does not switch the running FR.
    if (!this->is_h6056_() && !this->is_h6022_() && values.get_color_mode() == light::ColorMode::RGB &&
        !this->controller_.effect_requested())
      this->static_rgb_brightness_.restore(rgb_values, correct);
    return;
  }
#ifdef USE_GOVEE_H6056
  if (this->is_h6056_()) {
    this->update_h6056_state_(state);
    return;
  }
#endif
  auto target = this->controller_.state();
  target.power = values.is_on();
  if (!target.power) {
    // Color writes can switch on the FR. Preserve its confirmed color and brightness when switching off.
    this->controller_.request(target);
    return;
  }
  target.brightness = static_cast<uint8_t>(std::lround(correct(values.get_brightness()) * 100));
  if (this->controller_.effect_requested()) {
    // Brightness and power remain controllable without stopping music by setting a color.
#ifdef USE_GOVEE_DREAMVIEW
  } else if (this->controller_.dreamview_selected() &&
             ((values.get_color_mode() == light::ColorMode::RGB &&
               this->static_rgb_brightness_.matches_logical_color(
                   target, rgb_values, correct,
                   [state](float channel) { return state->gamma_uncorrect_lut(channel); })) ||
              (values.get_color_mode() == light::ColorMode::WHITE && target.temperature != 0))) {
    // The master's LED gain and the participants' shared gain are separate
    // UART controls. A brightness edit preserves the master's RGB channels.
    const float brightness = values.get_color_mode() == light::ColorMode::WHITE
                                 ? values.get_brightness() * values.get_white()
                                 : values.get_brightness();
    target.brightness = uint8_t(std::lround(correct(brightness) * 100));
    this->queue_group_brightness_(target.brightness);
#endif
  } else if (this->is_h6022_() && values.get_color_mode() == light::ColorMode::COLOR_TEMPERATURE) {
    target.red = target.green = target.blue = 0;
    target.temperature = std::clamp<int>(std::lround(values.get_color_temperature_kelvin()), H6022_WHITE_TEMPERATURE,
                                         MAX_WHITE_TEMPERATURE);
  } else if (values.get_color_mode() == light::ColorMode::WHITE) {
    target.brightness = static_cast<uint8_t>(std::lround(correct(values.get_brightness() * values.get_white()) * 100));
    target.red = target.green = target.blue = 0;
    target.temperature = this->warm_white_kelvin_();
  } else if (this->is_h6022_()) {
    // The H6022 carries brightness and RGB amplitudes in separate fields.
    const auto channel = [&](float value) {
      return static_cast<uint8_t>(std::lround(correct(value * values.get_color_brightness()) * 255));
    };
    target.red = channel(values.get_red());
    target.green = channel(values.get_green());
    target.blue = channel(values.get_blue());
    target.temperature = 0;
  } else {
    target = this->static_rgb_brightness_.request(target, rgb_values, correct);
  }
  this->controller_.request(target);
}

void GoveeLight::publish_controller_state_(bool cancel_music) {
  if (this->state_ == nullptr)
    return;
#ifdef USE_GOVEE_DREAMVIEW
  const auto &group = this->controller_.dreamview();
  if (this->dreamview_enabled_ &&
      (!this->controller_.dreamview_selection_known() || group.startup_pending() ||
       (this->controller_.dreamview_selected() && group.brightness_mode_control() && !group.brightness_mode_known())))
    return;
  cancel_music |= this->controller_.dreamview_selected();
#endif
  const auto &value = this->controller_.state();
  this->publishing_ = true;
  auto call = this->state_->make_call();
  call.set_state(value.power);
  // On an off-state, ESPHome clears the effect through its explicit turn-off path.
  // An explicit effect parameter there would be discarded while retaining the old effect.
  if (cancel_music && value.power)
    call.set_effect("None");
  call.set_brightness(this->state_->gamma_uncorrect_lut(value.brightness / 100.0f));
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  // Segment status can change RGB during playback, without a new color request.
  if (cancel_music || !this->controller_.running_light_requested()) {
#endif
    if (value.temperature != 0) {
      if (this->is_h6056_() || this->is_h6022_()) {
        call.set_color_mode(light::ColorMode::COLOR_TEMPERATURE);
        call.set_color_temperature(1000000.0f / value.temperature);
      } else {
        call.set_color_mode(light::ColorMode::WHITE);
        call.set_white(1.0f);
      }
    } else if (this->is_h6056_() || this->is_h6022_()) {
      const auto uncorrect = [this](uint8_t channel) { return this->state_->gamma_uncorrect_lut(channel / 255.0f); };
      const float red = uncorrect(value.red), green = uncorrect(value.green), blue = uncorrect(value.blue);
      call.set_color_mode(light::ColorMode::RGB);
      call.set_color_brightness(std::max({red, green, blue}));
      if ((value.red | value.green | value.blue) != 0)
        call.set_rgb(red, green, blue);
    } else {
      bool native_brightness = this->controller_.effect_requested() || this->controller_.sleep_may_be_active();
#ifdef USE_GOVEE_DREAMVIEW
      native_brightness |= this->controller_.dreamview_selected();
#endif
      const auto rgb = this->static_rgb_brightness_.for_publication(
          value, native_brightness, [this](float channel) { return this->state_->gamma_uncorrect_lut(channel); });
      call.set_color_mode(light::ColorMode::RGB);
      call.set_brightness(rgb.brightness);
      call.set_color_brightness(rgb.color_brightness);
      call.set_rgb(rgb.red, rgb.green, rgb.blue);
    }
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  }
#endif
  call.set_transition_length(0);
  call.set_publish(true);
  call.set_save(true);
  call.perform();
#ifdef USE_GOVEE_H6056
  if (this->is_h6056_()) {
    this->h6056_light_color_ = this->h6056_color_(this->state_);
    this->h6056_color_known_ = true;
  }
#endif
  this->publishing_ = false;
#ifdef USE_GOVEE_DREAMVIEW
  this->initial_native_state_published_ = true;
#endif
}

#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
void GoveeLight::start_running_light(protocol::Controller::RunningLightRenderer renderer) {
  if (this->is_h6022_() || this->is_h6056_() || this->participant_locked())
    return;
  this->running_light_color_.reset();
  this->clear_running_effect_ = 0;
  this->controller_.start_running_light(renderer, App.get_loop_component_start_time());
}
#endif

void GoveeLight::service_uart_(uint32_t now) {
#ifdef USE_H6022_PROGRAM_SELECT
  const auto service_program = [this, now]() {
    return this->program_select_->service(now, this->controller_.state(), this->controller_.connected(now),
                                          this->controller_.busy(),
                                          [this](const uint8_t *data, size_t size) { this->write_array(data, size); });
  };
  if (this->program_select_ != nullptr && this->program_select_->scene_transfer_pending() && service_program())
    return;
#endif
#ifdef USE_H6022_SCENE_PRESETS
  if (this->scene_presets_.enabled() &&
      this->scene_presets_.service(now, this->controller_.connected(now), this->participant_locked(),
                                   this->controller_.busy(),
                                   [this](const uint8_t *data, size_t size) { this->write_array(data, size); }))
    return;
#endif
#ifdef USE_H6022_SEGMENTS
  if (this->is_h6022_()) {
    const auto packet = this->table_segments_.next(now, this->controller_);
    if (packet.size != 0) {
      this->write_array(packet.bytes.data(), packet.size);
      return;
    }
  }
#endif
#ifdef USE_H6022_PROGRAM_SELECT
  if (this->program_select_ != nullptr && service_program())
    return;
#endif
#ifdef USE_GOVEE_H6056
  if (this->is_h6056_() && this->bars_.waiting(now))
    return;
#endif
#ifdef USE_GOVEE_DREAMVIEW_STATUS
  if (this->service_fr_address_(now))
    return;
#endif
#ifdef USE_GOVEE_H6056
  if (this->is_h6056_() && !this->controller_.busy()) {
    protocol::Packet packet;
    if (this->bars_.next(now, this->controller_.connected(now), packet)) {
      this->write_array(packet.bytes.data(), packet.size);
      return;
    }
  }
#endif
  this->controller_.tick(
      now, [this](const protocol::Packet &packet) { this->write_array(packet.bytes.data(), packet.size); });
}

void GoveeLight::loop() {
  const uint32_t now = App.get_loop_component_start_time();
  this->parser_.expire(now);
  // Wi-Fi and the API still get regular time to run, even with continuous input.
  const auto read_uart_byte = [this](uint8_t *byte) {
#if defined(USE_GOVEE_H6022) && defined(USE_LIBRETINY)
    if (this->is_h6022_()) {
      // The UART ISR increments the same Arduino ring-buffer count that read decrements.
      // Read the configured Serial0 directly so only the nonblocking ring read runs with IRQs masked.
      const uint32_t irq_mask = __get_PRIMASK();
      __disable_irq();
      const int value = Serial0.read();
      __set_PRIMASK(irq_mask);
      if (value < 0)
        return false;
      *byte = static_cast<uint8_t>(value);
      return true;
    }
#endif
    return this->read_byte(byte);
  };
  for (size_t budget = 0; budget < 256 && this->available(); ++budget) {
    uint8_t byte;
    if (!read_uart_byte(&byte))
      break;
    this->parser_.feed(byte, now, [this, now](uint8_t command, const uint8_t *data, size_t length) {
#ifdef USE_GOVEE_DREAMVIEW_STATUS
      if (command == 0x63 && this->fr_query_waiting_ && protocol::decode_fr_address(data, length, this->fr_address_)) {
        this->fr_address_known_ = true;
        this->fr_query_waiting_ = false;
        this->participant_.set_address(this->fr_address_);
        protocol::DreamViewStoredParticipant stored;
        if (this->participant_preference_.load(&stored) && this->participant_.restore(stored, this->status_auth_))
          this->saved_participant_ = stored;
        char address[18];
        std::snprintf(address, sizeof(address), "%02X:%02X:%02X:%02X:%02X:%02X", this->fr_address_[0],
                      this->fr_address_[1], this->fr_address_[2], this->fr_address_[3], this->fr_address_[4],
                      this->fr_address_[5]);
        ESP_LOGI(TAG, "FR Bluetooth address: %s", address);
#ifdef USE_TEXT_SENSOR
        if (this->fr_address_sensor_ != nullptr)
          this->fr_address_sensor_->publish_state(address);
#endif
        return;
      }
#endif
#ifdef USE_GOVEE_H6056
      if (this->is_h6056_())
        this->bars_.receive(command, data, length);
#endif
#if defined(USE_GOVEE_H6022) && defined(USE_TIME)
      if (this->is_h6022_() && command == 0xCA && length == 0 && this->time_source_ != nullptr) {
        this->clock_reply_pending_ = true;
        return;
      }
#endif
#ifdef USE_H6022_PROGRAM_SELECT
      if (this->program_select_ != nullptr) {
        if (command == 0x63 && this->program_select_->receive_scene_reply(data, length, now))
          return;
        if (command == 0xC1)
          this->program_select_->receive(data, length);
      }
#endif
#ifdef USE_H6022_SCENE_PRESETS
      if (command == 0x63 && this->scene_presets_.enabled() && this->scene_presets_.receive(data, length))
        return;
#endif
#ifdef USE_GOVEE_H6022
      if (this->is_h6022_() && command == 0xC1)
        this->controller_.observe_h6022_inventory(data, length);
#endif
#ifdef USE_H6022_SEGMENTS
      if (this->is_h6022_() && command == 0xC1)
        this->table_segments_.observe(data, length);
#endif
      this->controller_.receive(command, data, length, now);
#if defined(USE_GOVEE_H6056) && defined(USE_BINARY_SENSOR)
      if (this->is_h6056_() && command == 0xC1)
        this->receive_h6056_music_status_(data, length, now);
#endif
    });
  }
#ifdef USE_GOVEE_DREAMVIEW
  auto &dreamview = this->controller_.dreamview();
  if (this->group_brightness_pending_) {
    const bool ready = (this->controller_.state().power || this->controller_.dreamview_power_paused()) &&
                       (!dreamview.brightness_mode_control() || dreamview.brightness_mode_known());
    if (!this->controller_.dreamview_selected() ||
        (ready && this->controller_.request_dreamview_brightness(this->pending_group_brightness_, now, 0))) {
      this->group_brightness_pending_ = false;
    }
  }
  if (dreamview.brightness_storage_pending()) {
    const bool saved =
        this->dreamview_brightness_preference_.save(&dreamview.stored_brightness()) && global_preferences->sync();
    dreamview.brightness_storage_complete(saved);
    if (!saved) {
      ESP_LOGW(TAG, "DreamView brightness recovery state could not be saved");
    }
  }
  if (dreamview.storage_pending()) {
    const bool saved = this->dreamview_preference_.save(&dreamview.stored_group()) && global_preferences->sync();
    dreamview.storage_complete(saved);
    if (!saved) {
      ESP_LOGW(TAG, "DreamView group state could not be saved");
    }
  }
#endif
  // A participant's FR survives an ESP restart. Never replay a local static restore
  // later merely because a status lease expires or the master releases the group.
  if (this->participant_locked() && this->controller_.ready())
    this->initial_state_synced_ = true;
  if (!this->is_h6056_() && !this->is_h6022_() && this->controller_.ready() && !this->initial_state_synced_ &&
      !this->controller_.native_mode_protected() &&
      (!this->native_sleep_enabled_ || this->controller_.sleep_status_known())) {
    this->initial_state_synced_ = true;
    // The FR keeps running through an ESP reboot. Without a saved effect,
    // confirm its last static color once without changing power.
    if (!this->native_sleep_enabled_ || !this->controller_.sleep_status().enabled)
      this->controller_.sync_static_mode();
  }
  if (!this->is_h6022_() && this->native_sleep_enabled_ && uint32_t(now - this->last_sleep_poll_) >= 5000 &&
      !this->controller_.busy()) {
    this->last_sleep_poll_ = now;
    if (this->controller_.active_timer_count() < 0 || this->controller_.wake_enabled() < 0 ||
        this->controller_.clock_sync_failed()) {
      this->controller_.request_timer_inventory();
    } else {
      this->controller_.refresh_sleep_status();
    }
  }
  if ((this->native_sleep_enabled_ || this->is_h6022_()) && uint32_t(now - this->last_sleep_publish_) >= 1000) {
    this->last_sleep_publish_ = now;
    this->publish_sleep_entities_();
  }
#ifdef USE_GOVEE_DREAMVIEW_STATUS
  this->service_dreamview_status_(now);
#endif
#if defined(USE_GOVEE_H6056) && defined(USE_BINARY_SENSOR)
  if (this->is_h6056_())
    this->publish_h6056_music_status_(now);
#endif
#if defined(USE_GOVEE_H6022) && defined(USE_TIME)
  if (this->clock_reply_pending_ && !this->controller_.busy()) {
    const auto current = this->time_source_->now();
    if (current.is_valid()) {
      const uint8_t stamp[]{current.second,
                            current.minute,
                            current.hour,
                            current.day_of_month,
                            current.month,
                            uint8_t(current.year),
                            uint8_t(current.year >> 8),
                            uint8_t(current.day_of_week - 1)};
      const auto reply = protocol::encode(0xAA, stamp, sizeof(stamp));
      this->write_array(reply.bytes.data(), reply.size);
      this->clock_reply_pending_ = false;
    }
  }
#endif
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  if (this->clear_running_effect_ != 0 && !this->state_->is_transformer_active()) {
    const uint32_t index = this->clear_running_effect_;
    this->clear_running_effect_ = 0;
    if (this->state_->get_current_effect_index() == index)
      this->state_->make_call().set_effect(uint32_t{0}).perform();
  }
#endif
  this->service_uart_(now);
  if (this->participant_rejected_) {
    this->participant_rejected_ = false;
    ESP_LOGW(TAG, "Local light command rejected: controlled by DreamView master");
    this->publish_controller_state_(true);
  }
#ifdef USE_TIME
  if (!this->is_h6022_() && this->native_sleep_enabled_ && this->time_source_ != nullptr &&
      !this->controller_.clock_synced() && !this->controller_.busy()) {
    const auto current = this->time_source_->now();
    if (current.is_valid())
      this->controller_.sync_clock(current.hour, current.minute, current.second, current.day_of_week);
  }
#endif
#ifdef USE_GOVEE_DREAMVIEW
  this->publish_dreamview_();
  this->service_dreamview_brightness_();
#endif
  if (this->controller_.take_music_cancelled())
    this->publish_controller_state_(true);
  if (this->controller_.take_music_failure()) {
    ESP_LOGW(TAG, "Effect command failed; restoring static light");
    this->publish_controller_state_(true);
  }
  if (this->controller_.take_update())
    this->publish_controller_state_();
  if (this->controller_.connected(now) && !this->controller_.failed()) {
    this->status_clear_warning();
  } else {
    this->status_set_warning();
  }
}

void GoveeLight::publish_sleep_entities_() {
#ifdef USE_NUMBER
  if (this->sleep_timer_ != nullptr && this->controller_.sleep_status_known() && !this->controller_.busy()) {
    const auto &status = this->controller_.sleep_status();
    this->sleep_timer_->publish_minutes(status.enabled ? status.settings.minutes : 0);
  }
#endif
#ifdef USE_SENSOR
  const auto publish_sensor = [](sensor::Sensor *entity, float value) {
    if (entity != nullptr && (!entity->has_state() || entity->state != value) &&
        !(entity->has_state() && std::isnan(entity->state) && std::isnan(value)))
      entity->publish_state(value);
  };
#endif
#ifdef USE_TEXT_SENSOR
  const auto publish_text = [](text_sensor::TextSensor *entity, const char *value) {
    if (entity != nullptr && (!entity->has_state() || entity->state != value))
      entity->publish_state(value);
  };
#endif
#ifdef USE_SENSOR
  publish_sensor(this->sleep_remaining_sensor_, this->native_sleep_remaining());
  const int timer_count = this->native_timer_count();
  publish_sensor(this->native_timer_count_sensor_, timer_count < 0 ? NAN : timer_count);
  const int wake_status = this->native_wake_status();
  publish_sensor(this->native_wake_status_sensor_, wake_status < 0 ? NAN : wake_status);
#endif
#ifdef USE_TEXT_SENSOR
  publish_text(this->sleep_status_text_sensor_, this->native_sleep_state());
#ifdef USE_GOVEE_H6022
  if (this->touch_summary_sensor_ != nullptr) {
    const auto &touch = this->controller_.h6022_touch_record();
    if (touch[0] == 0xAA) {
      char summary[96];
      std::snprintf(summary, sizeof(summary), "%s %02u:%02u–%02u:%02u, Helligkeit %u %%, Empfindlichkeit %u %%",
                    touch[2] ? "Ein" : "Aus", touch[3], touch[4], touch[5], touch[6], touch[8], touch[7]);
      publish_text(this->touch_summary_sensor_, summary);
    }
  }
  if (this->wake_summary_sensor_ != nullptr) {
    const auto &wake = this->controller_.h6022_wake_record();
    if (wake[0] == 0xAA) {
      char summary[80];
      std::snprintf(summary, sizeof(summary), "%s %02u:%02u, %u min, %u %%, Tage %u", wake[2] == 1 ? "Ein" : "Aus",
                    wake[4], wake[5], wake[7], wake[3], wake[6] & 0x7F);
      publish_text(this->wake_summary_sensor_, summary);
    }
  }
#endif
  if (this->native_timer_summary_text_sensor_ != nullptr) {
    if (this->controller_.active_timer_count() < 0) {
      publish_text(this->native_timer_summary_text_sensor_, "unknown");
    } else {
      const auto summary = protocol::format_timer_summary(this->controller_.native_timers());
      publish_text(this->native_timer_summary_text_sensor_, summary.data());
    }
  }
#endif
}

#ifdef USE_GOVEE_DREAMVIEW
void GoveeDreamViewSwitch::write_state(bool state) {
  this->parent_->control_dreamview(state ? protocol::DreamView::Operation::ENABLE
                                         : protocol::DreamView::Operation::DISABLE);
}

void GoveeLight::service_dreamview_brightness_() {
  const auto &group = this->controller_.dreamview();
  if (!group.tracking())
    return;
  if (!group.enabled_known() || !group.group_brightness_known() ||
      (group.brightness_mode_control() && !group.brightness_mode_known())) {
    this->shared_brightness_observed_ = false;
    return;
  }
  if (this->group_brightness_pending_ || group.operation_pending() || group.busy() || this->controller_.busy())
    return;
  if (this->published_group_brightness_revision_ == group.group_brightness_revision() &&
      this->published_brightness_mode_revision_ == group.brightness_mode_revision() &&
      this->shared_brightness_observed_ && this->published_group_enabled_ == group.enabled())
    return;
  const auto shared = group.group_brightness();
  const bool common = !group.brightness_mode_control() || group.same_brightness();
  const bool changed_shared = this->shared_brightness_observed_ && shared != this->published_shared_brightness_;
  const bool changed_mode = this->shared_brightness_observed_ &&
                            group.brightness_mode_revision() != this->published_brightness_mode_revision_;
  const bool activated = this->shared_brightness_observed_ && group.enabled() && !this->published_group_enabled_;
  this->published_group_brightness_revision_ = group.group_brightness_revision();
  this->published_brightness_mode_revision_ = group.brightness_mode_revision();
  this->published_shared_brightness_ = shared;
  this->published_group_enabled_ = group.enabled();
  this->shared_brightness_observed_ = true;
  // Live App edits to the shared gain also need the master's separate local
  // gain. The first read adopts the running FR state without changing output.
  if (common && shared != 0 && (changed_shared || changed_mode || activated) && group.enabled() &&
      this->controller_.state().power && !this->controller_.sleep_may_be_active() &&
      this->controller_.state().brightness != shared) {
    auto target = this->controller_.state();
    target.brightness = shared;
    this->controller_.request(target);
  }
  if (!this->controller_.busy())
    this->publish_controller_state_();
}

void GoveeLight::publish_dreamview_() {
  const auto &dreamview = this->controller_.dreamview();
  if (!dreamview.tracking())
    return;
  if (this->controller_.ready()) {
    const bool paused = this->controller_.dreamview_power_paused();
    if (paused != this->saved_dreamview_power_pause_) {
      const protocol::DreamViewStoredPowerPause power{1, paused, uint8_t(this->dreamview_member_count_),
                                                      this->dreamview_members_};
      if (this->dreamview_power_preference_.save(&power) && global_preferences->sync()) {
        this->saved_dreamview_power_pause_ = paused;
      } else {
        ESP_LOGW(TAG, "DreamView power pause could not be saved");
      }
    }
  }
  // Activation and peer connectivity are independent hardware states. An enabled
  // session must remain switchable off even when a member cannot connect.
  if (this->dreamview_switch_ != nullptr) {
    this->dreamview_switch_->publish_native_state(this->controller_.dreamview_selection_known(),
                                                  this->controller_.dreamview_selected());
  }
#ifdef USE_GOVEE_DREAMVIEW_BRIGHTNESS
  const bool brightness_ready = !dreamview.busy() && !dreamview.operation_pending();
  if (this->dreamview_same_brightness_ != nullptr && brightness_ready)
    this->dreamview_same_brightness_->publish_native_state(dreamview.brightness_mode_known(),
                                                           dreamview.same_brightness());
#ifdef USE_NUMBER
  if (brightness_ready)
    for (size_t i = 0; i < this->dreamview_member_count_; ++i)
      if (this->dreamview_member_brightness_[i] != nullptr) {
        const auto level = dreamview.member_brightness(i + 1);
        // A zero register is not a confirmed participant brightness.
        this->dreamview_member_brightness_[i]->publish_native_state(dreamview.group_brightness_known() && level != 0,
                                                                    level);
      }
#endif
#endif
#ifdef USE_GOVEE_DREAMVIEW_MUSIC
#ifdef USE_SELECT
  if (this->dreamview_music_effect_ != nullptr)
    this->dreamview_music_effect_->publish_native_state(dreamview.music_known(), dreamview.music_effect());
  if (this->dreamview_music_variant_ != nullptr)
    this->dreamview_music_variant_->publish_native_state(dreamview.music_known(), dreamview.music_variant());
#endif
#ifdef USE_NUMBER
  if (this->dreamview_music_sensitivity_ != nullptr)
    this->dreamview_music_sensitivity_->publish_native_state(dreamview.music_known(), dreamview.music_sensitivity());
#endif
#endif
  if (this->dreamview_connection_ != nullptr) {
    if (dreamview.connection_known()) {
      this->dreamview_connection_->publish_state(dreamview.connected());
    } else if (this->dreamview_connection_->has_state()) {
      this->dreamview_connection_->invalidate_state();
    }
  }
  if (this->dreamview_problem_ != nullptr) {
    if (dreamview.enabled_known() || dreamview.failed()) {
      this->dreamview_problem_->publish_state(dreamview.failed());
    } else if (this->dreamview_problem_->has_state()) {
      this->dreamview_problem_->invalidate_state();
    }
  }
#ifdef USE_TEXT_SENSOR
  if (this->dreamview_status_ != nullptr &&
      (!this->dreamview_status_->has_state() || this->dreamview_status_->state != dreamview.status()))
    this->dreamview_status_->publish_state(dreamview.status());
#endif
}
#ifdef USE_GOVEE_DREAMVIEW_BRIGHTNESS
void GoveeLight::control_dreamview_same_brightness(bool same_brightness) {
  if (!this->controller_.request_dreamview_same_brightness(same_brightness, millis())) {
    ESP_LOGW(TAG, "DreamView brightness mode rejected: group must be selected and its brightness known");
    return;
  }
  this->group_brightness_pending_ = same_brightness;
  if (same_brightness)
    this->pending_group_brightness_ = this->controller_.requested_brightness();
}

void GoveeDreamViewBrightnessSwitch::write_state(bool state) {
  this->parent_->control_dreamview_same_brightness(state);
}
#ifdef USE_NUMBER
void GoveeLight::control_dreamview_member_brightness(uint8_t index, uint8_t level) {
  if (!this->controller_.request_dreamview_brightness(level, millis(), index))
    ESP_LOGW(TAG, "DreamView member brightness rejected: individual control must be selected");
}

void GoveeDreamViewNumber::control(float value) {
  if (!std::isfinite(value) || value < 1 || value > 100 || value != std::floor(value))
    return;
  this->parent_->control_dreamview_member_brightness(this->member_index_, uint8_t(value));
}
#endif
#endif
#ifdef USE_GOVEE_DREAMVIEW_MUSIC
#ifdef USE_NUMBER
void GoveeLight::control_dreamview_music_sensitivity(uint8_t sensitivity) {
  if (!this->controller_.request_dreamview_music_sensitivity(sensitivity, millis()))
    ESP_LOGW(TAG, "DreamView sensitivity request rejected: group and native program must be known and selected");
}

void GoveeDreamViewSensitivityNumber::control(float value) {
  if (!std::isfinite(value) || value < 0 || value > 100 || value != std::floor(value))
    return;
  this->parent_->control_dreamview_music_sensitivity(uint8_t(value));
}
#endif

#ifdef USE_SELECT
void GoveeDreamViewSelect::control(size_t index) {
  if (this->variant_control_)
    this->parent_->control_dreamview_music_variant(index);
  else
    this->parent_->control_dreamview_music(index);
}
#endif
#endif
#endif

#ifdef USE_GOVEE_DREAMVIEW_STATUS
bool GoveeLight::service_fr_address_(uint32_t now) {
  if (this->status_transport_ == nullptr || this->fr_address_known_)
    return false;
  if (this->fr_query_waiting_) {
    if (uint32_t(now - this->fr_query_at_) < 1500)
      return true;
    this->fr_query_waiting_ = false;
    ESP_LOGW(TAG, "FR address query timed out; retrying after five seconds");
  }
  if ((this->fr_query_attempted_ && uint32_t(now - this->fr_query_at_) < 5000) || !this->controller_.connected(now) ||
      this->controller_.busy())
    return false;
#ifdef USE_GOVEE_DREAMVIEW
  if (this->controller_.dreamview().busy())
    return false;
#endif
  const uint8_t payload[20]{0xAA, 0x07, 0x06, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xAB};
  const auto packet = protocol::encode(0x83, payload, sizeof(payload));
  this->write_array(packet.bytes.data(), packet.size);
  this->fr_query_at_ = now;
  this->fr_query_waiting_ = this->fr_query_attempted_ = true;
  return true;
}

bool GoveeLight::next_status_nonce_(protocol::DreamViewNonce &nonce) {
  if (this->status_boot_ == 0 || this->status_sequence_ == UINT64_MAX)
    return false;
  ++this->status_sequence_;
  for (size_t i = 0; i < 8; ++i) {
    nonce[i] = static_cast<uint8_t>(this->status_boot_ >> (i * 8));
    nonce[8 + i] = static_cast<uint8_t>(this->status_sequence_ >> (i * 8));
  }
  return true;
}

void GoveeLight::service_dreamview_status_(uint32_t now) {
  if (this->status_transport_ == nullptr)
    return;
#ifdef USE_GOVEE_DREAMVIEW
  if (this->dreamview_enabled_) {
    if (this->status_boot_ == 0 || !this->status_auth_.configured())
      return;
    const auto selection = this->controller_.dreamview_participant_selection();
    if (!this->fr_address_known_ || !this->controller_.connected(now) || !network::is_connected() ||
        !selection.has_value()) {
      this->status_master_.cancel();
      return;
    }
    const auto &dreamview = this->controller_.dreamview();
    const bool running = *selection && dreamview.enabled() && this->controller_.state().power;
    const uint8_t flags = uint8_t(*selection) | (running ? dreamview.connected_members() << 1 : 0);
    protocol::DreamViewNonce nonce;
    if (this->status_master_.due(flags, now) && this->next_status_nonce_(nonce)) {
      const auto offer = this->status_master_.offer(this->status_auth_, this->fr_address_, nonce, flags,
                                                    this->dreamview_members_, this->dreamview_member_count_, now);
      if (offer.size != 0)
        this->status_transport_->send_packet(offer.bytes.data(), offer.size);
    }
    return;
  }
#endif
#if defined(USE_GOVEE_H6022) && defined(USE_TIME)
  if (this->status_waiting_for_time_ && this->status_epoch_ != 0 && now - this->status_epoch_at_ >= 2000) {
    // At least two seconds separate this initial sample from any later erase
    // and initialization. Normal restarts increment within this epoch's range.
    this->status_waiting_for_time_ = false;
    this->reserve_status_generation_(uint64_t(this->status_epoch_) << 32);
  }
#endif
  this->participant_.expire(now);
  const auto stored = this->participant_.stored();
  bool needs_save =
      this->participant_.assigned() && (this->participant_save_failed_ || !(stored == this->saved_participant_));
  if (needs_save && (!this->participant_save_failed_ || !(stored == this->attempted_participant_) ||
                     now - this->last_participant_save_ >= 5000)) {
    this->attempted_participant_ = stored;
    this->last_participant_save_ = now;
    this->participant_save_failed_ = !(this->participant_preference_.save(&stored) && global_preferences->sync());
    if (this->participant_save_failed_) {
      ESP_LOGW(TAG, "Could not save DreamView participant binding; retrying");
    } else {
      this->saved_participant_ = stored;
      needs_save = false;
    }
  }
  // Suppress local restore writes until identity and a master's heartbeat can arrive.
  const bool starting = uint32_t(now - this->status_started_at_) < protocol::DREAMVIEW_STATUS_STARTUP_MS &&
                        !this->participant_.known(now);
  const bool selected = this->participant_.selected(now);
  // H6056 and H6022 can operate standalone without a master assignment.
  const bool generation_failed = this->status_boot_ == 0 && !this->status_waiting_for_time_;
  const bool locked =
      generation_failed || !this->status_auth_.configured() || needs_save || starting || selected ||
      (!this->is_h6056_() && !this->is_h6022_() && (!this->fr_address_known_ || !this->participant_.assigned()));
  if (locked != this->participant_locked()) {
#ifdef USE_GOVEE_H6056
    if (this->is_h6056_())
      this->bars_.set_locked(locked);
#endif
    this->controller_.set_participant_locked(locked);
#ifdef USE_GOVEE_H6022
    if (this->is_h6022_()) {
#ifdef USE_H6022_SEGMENTS
      this->table_segments_.set_locked(locked);
#endif
#ifdef USE_H6022_PROGRAM_SELECT
      if (this->program_select_ != nullptr)
        this->program_select_->set_locked(locked);
#endif
      if (!locked && this->controller_.ready()) {
        // Cancel ESPHome transitions started while local control was blocked.
        this->publish_controller_state_();
#ifdef USE_GOVEE_MUSIC_COLORS
        for (size_t i = 0; i < this->music_colors_.size(); ++i) {
          if (this->music_colors_[i] != nullptr) {
            const uint32_t color = (uint32_t(this->palette_[i * 3]) << 16) |
                                   (uint32_t(this->palette_[i * 3 + 1]) << 8) | this->palette_[i * 3 + 2];
            this->music_colors_[i]->publish_color(color, (this->palette_enabled_ & (1U << i)) != 0);
          }
        }
#endif
      }
    }
#endif
    ESP_LOGI(TAG, "DreamView participant: locked=%u selected=%u running=%u", locked, selected,
             this->participant_.running(now));
  }
#ifdef USE_BINARY_SENSOR
  const auto publish = [](binary_sensor::BinarySensor *sensor, bool value) {
    if (sensor != nullptr && (!sensor->has_state() || sensor->state != value))
      sensor->publish_state(value);
  };
  publish(this->participant_sensor_, locked);
  if (this->participant_.running_known(now)) {
    publish(this->participant_running_sensor_, this->participant_.running(now));
  } else if (this->participant_running_sensor_ != nullptr && this->participant_running_sensor_->has_state()) {
    this->participant_running_sensor_->invalidate_state();
  }
#endif
}
#endif

void GoveeLight::dump_config() {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_DEBUG
  ESP_LOGCONFIG(TAG, "Component version: " GOVEE_H6076_VERSION);
  const char *model = this->is_h6022_() ? "H6022" : this->is_h6056_() ? "H6056" : "H6076";
  ESP_LOGCONFIG(TAG, "Govee UART light (%s)", model);
  if (this->is_h6056_() || this->is_h6022_()) {
    ESP_LOGCONFIG(TAG, "White temperature: %u-%u K", this->warm_white_kelvin_(), MAX_WHITE_TEMPERATURE);
  } else {
    ESP_LOGCONFIG(TAG, "Warm white command: %u K", this->warm_white_kelvin_());
  }
#endif
}

}  // namespace esphome::govee_h6076
