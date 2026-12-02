#pragma once

#include <array>
#include <cmath>
#include <optional>
#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_effect.h"
#include "esphome/components/uart/uart.h"
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
#include "h6076_running_light.h"
#endif
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_NUMBER
#include "esphome/components/number/number.h"
#endif
#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif
#ifdef USE_TEXT_SENSOR
#include "esphome/components/text_sensor/text_sensor.h"
#endif
#ifdef USE_TIME
#include "esphome/components/time/real_time_clock.h"
#endif
#include "esphome/core/preferences.h"
#include "esphome/core/log.h"
#include "protocol.h"
#include "uart_diagnostics.h"
#include "h6022_program_select.h"
#include "h6022_scene_presets.h"
#include "h6022_segments.h"
#ifdef USE_GOVEE_H6056
#include "bar_controls.h"
#endif
#ifdef USE_GOVEE_DREAMVIEW_STATUS
#include "dreamview_status.h"
#include "esphome/components/udp/udp_component.h"
#endif
#ifdef USE_GOVEE_DREAMVIEW
#include "dreamview_switch.h"
#include "dreamview_number.h"
#if defined(USE_GOVEE_DREAMVIEW_MUSIC) && defined(USE_SELECT)
#include "dreamview_select.h"
#endif
#ifdef USE_BUTTON
#include "esphome/components/button/button.h"
#endif
#endif

namespace esphome::govee_h6076 {

#ifdef USE_NUMBER
class GoveeSleepNumber;
#endif

#ifdef USE_GOVEE_DREAMVIEW
class GoveeDreamViewSwitch;
#endif

#ifdef USE_GOVEE_MUSIC_COLORS
class GoveeMusicColorLight;
#endif

class GoveeLight final : public Component, public light::LightOutput, public uart::UARTDevice {
 public:
#ifdef USE_GOVEE_H6022
#ifdef USE_H6022_PROGRAM_SELECT
  void set_program_select(H6022ProgramSelect *entity) {
    this->program_select_ = entity;
#ifdef USE_H6022_SCENE_PRESETS
    this->scene_presets_.set_program(entity);
#endif
  }
#endif
#ifdef USE_H6022_SCENE_PRESETS
  void set_scene_preset_status(text_sensor::TextSensor *sensor) { this->scene_presets_.set_status(sensor); }
  void set_scene_preset_codes(const std::vector<uint16_t> &codes) { this->scene_presets_.set_scene_codes(codes); }
  void bind_scene_preset_slot(uint8_t index, H6022ScenePresetSelect *entity) {
    this->scene_presets_.bind(index, entity);
  }
  void bind_scene_preset_refresh(H6022ScenePresetRefresh *entity) { entity->bind(&this->scene_presets_); }
  bool request_h6022_scene_presets() {
    return this->scene_presets_.enabled() && this->scene_presets_.request_refresh();
  }
  bool replace_h6022_scene_preset(int slot, int scene) {
    return this->scene_presets_.enabled() && this->scene_presets_.replace(slot, scene);
  }
#endif
  bool set_h6022_touch(bool enabled, int start_hour, int start_minute, int end_hour, int end_minute,
                       int sensitivity, int brightness) {
    if (!this->is_h6022_() || this->participant_locked() || !this->controller_.connected(millis()))
      return false;
    const auto packet = this->controller_.h6022_touch_packet(enabled, start_hour, start_minute, end_hour,
                                                             end_minute, sensitivity, brightness);
    if (!packet.size)
      return false;
    this->write_array(packet.bytes.data(), packet.size);
    return true;
  }
  bool set_h6022_wake(bool enabled, int hour, int minute, int repeat_mask, int fade, int brightness) {
    if (!this->is_h6022_() || this->participant_locked() || !this->controller_.connected(millis()))
      return false;
    const auto packet = this->controller_.h6022_wake_packet(enabled, hour, minute, repeat_mask, fade, brightness);
    if (packet.size == 0)
      return false;
    this->write_array(packet.bytes.data(), packet.size);
    return true;
  }
  bool set_h6022_timer(int slot, bool enabled, bool power, int hour, int minute, int repeat_mask) {
    if (!this->is_h6022_() || this->participant_locked() || !this->controller_.connected(millis()) ||
        slot < 1 || slot > 4 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59 || repeat_mask < 0 || repeat_mask > 128)
      return false;
    const auto packet = protocol::control_packet({0x33, 0x23, uint8_t(slot - 1), uint8_t((enabled ? 0x80 : 0) | power),
                                                  uint8_t(hour), uint8_t(minute), uint8_t(0x80 | repeat_mask)});
    this->write_array(packet.bytes.data(), packet.size);
    return true;
  }
#ifdef USE_H6022_SEGMENTS
  void bind_table_segment(size_t index, BarSegment *entity) { this->table_segments_.bind(index, entity); }
#endif
  void set_h6022() { this->h6022_ = true; }
#endif
#ifdef USE_GOVEE_H6056
  void set_h6056() { this->h6056_ = true; }
#ifdef USE_SWITCH
  void bind_bar_switch(size_t index, BarSwitch *entity) { this->bars_.bind_switch(index, entity); }
#endif
  void bind_bar_segment(size_t index, BarSegment *entity) { this->bars_.bind_segment(index, entity); }
#ifdef USE_BINARY_SENSOR
  void set_local_music_sensor(binary_sensor::BinarySensor *entity) { this->local_music_sensor_ = entity; }
#endif
#endif
  void setup() override;
  void loop() override;
  void dump_config() override;
  void setup_state(light::LightState *state) override { this->state_ = state; }
  bool participant_locked() const { return this->controller_.participant_locked(); }
#ifdef USE_GOVEE_DREAMVIEW_STATUS
  void set_status_key(const protocol::DreamViewStatusKey &key) { this->status_auth_.set_key(key); }
  void set_status_transport(udp::UDPComponent *transport) { this->status_transport_ = transport; }
#ifdef USE_BINARY_SENSOR
  void set_participant_participant(binary_sensor::BinarySensor *entity) { this->participant_sensor_ = entity; }
  void set_participant_running(binary_sensor::BinarySensor *entity) { this->participant_running_sensor_ = entity; }
#endif
#ifdef USE_TEXT_SENSOR
  void set_fr_address_sensor(text_sensor::TextSensor *entity) { this->fr_address_sensor_ = entity; }
#endif
#endif

  light::LightTraits get_traits() override;
  void update_state(light::LightState *state) override;
  void write_state(light::LightState *) override {}
#ifdef USE_GOVEE_DREAMVIEW
  void set_dreamview_enabled(bool enabled) {
    this->dreamview_enabled_ = enabled;
    if (enabled)
      this->controller_.dreamview().enable_brightness_mode_control();
  }
  void set_dreamview_manage_group(bool manage_group) {
    this->controller_.dreamview().set_manage_group(manage_group);
  }
  void add_dreamview_member(uint64_t address) {
    for (size_t i = 0; i < 6; ++i)
      this->dreamview_members_[this->dreamview_member_count_][i] = address >> ((5 - i) * 8);
    ++this->dreamview_member_count_;
  }
  void set_dreamview_switch(GoveeDreamViewSwitch *entity) { this->dreamview_switch_ = entity; }
#ifdef USE_GOVEE_DREAMVIEW_BRIGHTNESS
  void set_dreamview_same_brightness(GoveeDreamViewBrightnessSwitch *entity) {
    this->dreamview_same_brightness_ = entity;
  }
  void control_dreamview_same_brightness(bool same_brightness);
#ifdef USE_NUMBER
  void set_dreamview_member_brightness(uint8_t index, GoveeDreamViewNumber *entity) {
    if (index == 0 || index > this->dreamview_member_brightness_.size())
      return;
    this->dreamview_member_brightness_[index - 1] = entity;
  }
  void control_dreamview_member_brightness(uint8_t index, uint8_t level);
#endif
#endif
  void set_dreamview_connection(binary_sensor::BinarySensor *entity) { this->dreamview_connection_ = entity; }
  void set_dreamview_problem(binary_sensor::BinarySensor *entity) { this->dreamview_problem_ = entity; }
#ifdef USE_GOVEE_DREAMVIEW_MUSIC
#ifdef USE_SELECT
  void set_dreamview_music_effect(GoveeDreamViewSelect *entity) {
    this->dreamview_music_effect_ = entity;
    this->controller_.dreamview().enable_music_control();
  }
#endif
#ifdef USE_NUMBER
  void set_dreamview_music_sensitivity(GoveeDreamViewSensitivityNumber *entity) {
    this->dreamview_music_sensitivity_ = entity;
    this->controller_.dreamview().enable_music_control();
  }
  void control_dreamview_music_sensitivity(uint8_t sensitivity);
#endif
#ifdef USE_SELECT
  void set_dreamview_music_variant(GoveeDreamViewSelect *entity) {
    this->dreamview_music_variant_ = entity;
    this->controller_.dreamview().enable_music_control();
  }
  void control_dreamview_music_variant(uint8_t variant) {
    if (!this->controller_.request_dreamview_music_variant(variant, millis()))
      ESP_LOGW("govee_h6076", "DreamView variant request rejected: native music state must be known and active");
  }
  void control_dreamview_music(uint8_t effect) {
    if (!this->controller_.request_dreamview_music(effect, millis()))
      ESP_LOGW("govee_h6076", "DreamView music request rejected: synchronization must be active and controller idle");
  }
#endif
#endif
#ifdef USE_TEXT_SENSOR
  void set_dreamview_status(text_sensor::TextSensor *entity) { this->dreamview_status_ = entity; }
#endif
  void control_dreamview(protocol::DreamView::Operation operation) {
    if (!this->controller_.request_dreamview(operation, millis()))
      ESP_LOGW("govee_h6076", "DreamView request rejected: controller busy, sleep active, or no members configured");
  }
#endif
  void set_native_sleep(bool enabled) { this->native_sleep_enabled_ = enabled; }
#ifdef USE_TIME
  void set_time_source(time::RealTimeClock *source) { this->time_source_ = source; }
#endif
  int native_timer_count() const { return this->controller_.active_timer_count(); }
  int native_wake_enabled() const { return this->controller_.wake_enabled(); }
  int native_wake_status() const { return this->controller_.wake_raw_status(); }
  bool start_native_sleep(int minutes);
  void cancel_native_sleep() {
    if (this->native_sleep_enabled_)
      this->controller_.cancel_sleep();
  }
  const char *native_sleep_state() const {
    if (!this->native_sleep_enabled_)
      return "disabled";
    if (this->controller_.sleep_cancel_failed() || this->controller_.failed())
      return "error";
    if (this->controller_.clock_sync_failed())
      return "clock_error";
    if (this->controller_.active_timer_count() < 0 || this->controller_.wake_enabled() < 0)
      return "waiting_for_timer_inventory";
    if (!this->is_h6022_() && !this->controller_.clock_inventory_clear())
      return "stored_schedule_active";
#ifdef USE_TIME
    if (this->time_source_ == nullptr || !this->time_source_->now().is_valid())
      return "waiting_for_time_source";
    if (!this->is_h6022_() && !this->controller_.clock_synced())
      return "waiting_for_clock";
#endif
    if (!this->controller_.sleep_status_known())
      return "unknown";
    if (this->controller_.busy())
      return "pending";
    return this->controller_.sleep_status().enabled ? "running" : "idle";
  }
  float native_sleep_remaining() const {
    if (!this->native_sleep_enabled_ || !this->controller_.sleep_status_known())
      return NAN;
    return this->controller_.sleep_status().enabled ? this->controller_.sleep_status().remaining_minutes : 0;
  }
#ifdef USE_NUMBER
  void set_sleep_timer(GoveeSleepNumber *timer) { this->sleep_timer_ = timer; }
#endif
#ifdef USE_SENSOR
  void set_sleep_remaining_sensor(sensor::Sensor *entity) { this->sleep_remaining_sensor_ = entity; }
  void set_native_timer_count_sensor(sensor::Sensor *entity) { this->native_timer_count_sensor_ = entity; }
  void set_native_wake_status_sensor(sensor::Sensor *entity) { this->native_wake_status_sensor_ = entity; }
#endif
#ifdef USE_TEXT_SENSOR
  void set_sleep_status_text_sensor(text_sensor::TextSensor *entity) { this->sleep_status_text_sensor_ = entity; }
#ifdef USE_GOVEE_H6022
  void set_touch_summary_text_sensor(text_sensor::TextSensor *entity) { this->touch_summary_sensor_ = entity; }
  void set_wake_summary_text_sensor(text_sensor::TextSensor *entity) { this->wake_summary_sensor_ = entity; }
#endif
  void set_native_timer_summary_text_sensor(text_sensor::TextSensor *entity) {
    this->native_timer_summary_text_sensor_ = entity;
  }
#endif
  void start_music(uint8_t mode, const protocol::MusicSettings &settings = {}) {
    this->music_settings_ = settings;
    this->music_mode_ = mode;
    this->controller_.start_music(this->music_sensitivity_, this->music_mode_, this->music_settings_);
  }
  void set_music_sensitivity(uint8_t sensitivity) {
    this->music_sensitivity_ = std::min<unsigned>(sensitivity, 99);
    if (this->controller_.music_requested())
      this->controller_.start_music(this->music_sensitivity_, this->music_mode_, this->music_settings_);
  }
  bool set_custom_brightness_shape(int shape) {
    if (shape < 0 || shape > 5 || this->music_mode_ != 0xFF || !this->controller_.music_requested())
      return false;
    this->music_settings_.custom_brightness_shape = static_cast<uint8_t>(shape);
    this->controller_.start_music(this->music_sensitivity_, this->music_mode_, this->music_settings_);
    return true;
  }
  void set_music_gradient(bool gradient) {
    if (this->music_mode_ != 0x32 && this->music_mode_ != 0x34 && this->music_mode_ != 0x37)
      return;
    this->music_settings_.gradient = gradient;
    if (this->controller_.music_requested())
      this->controller_.start_music(this->music_sensitivity_, this->music_mode_, this->music_settings_);
  }
  void set_music_background(uint32_t rgb, uint8_t brightness) {
    if ((this->music_mode_ != 0x33 && this->music_mode_ != 0x98) || brightness > 50)
      return;
    this->music_settings_.has_background = true;
    this->music_settings_.background_color = rgb;
    this->music_settings_.background_brightness = brightness;
    if (this->controller_.music_requested())
      this->controller_.start_music(this->music_sensitivity_, this->music_mode_, this->music_settings_);
  }
  void set_music_color(uint8_t index, uint32_t rgb, bool enabled = true);
#ifdef USE_GOVEE_MUSIC_COLORS
  void set_music_color_light(size_t index, GoveeMusicColorLight *output) { this->music_colors_[index] = output; }
#endif
  void start_scene(uint16_t scene, const std::vector<uint8_t> &body) {
    this->start_scene(scene, body.data(), body.size());
  }
  void start_scene(uint16_t scene, const uint8_t *body, size_t size) {
#ifdef GOVEE_H6056_DIRECT_SCENES
    static constexpr uint16_t DIRECT[] = GOVEE_H6056_DIRECT_SCENES;
    const bool direct =
        this->is_h6056_() && std::find(std::begin(DIRECT), std::end(DIRECT), scene) != std::end(DIRECT);
    this->controller_.start_scene(scene, body, size, direct);
#else
    this->controller_.start_scene(scene, body, size);
#endif
  }
  void start_segments(const protocol::Segments &segments) { this->controller_.start_segments(segments); }
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  void start_running_light(protocol::Controller::RunningLightRenderer renderer);
#endif
  void stop_music() { this->controller_.stop_music(); }
  float get_setup_priority() const override { return setup_priority::LATE; }

 protected:
  bool is_h6022_() const {
#ifdef USE_GOVEE_H6022
    return this->h6022_;
#else
    return false;
#endif
  }
  uint16_t warm_white_kelvin_() const { return this->is_h6022_() ? H6022_WHITE_TEMPERATURE : WHITE_TEMPERATURE; }
  bool is_h6056_() const {
#ifdef USE_GOVEE_H6056
    return this->h6056_;
#else
    return false;
#endif
  }
  void service_uart_(uint32_t now);
#ifdef USE_GOVEE_H6056
  void update_h6056_state_(light::LightState *state);
  protocol::State h6056_color_(light::LightState *state) const;
#ifdef USE_BINARY_SENSOR
  void receive_h6056_music_status_(const uint8_t *data, size_t length, uint32_t now);
  void publish_h6056_music_status_(uint32_t now);
#endif
#endif
#ifdef USE_GOVEE_DREAMVIEW_STATUS
  bool service_fr_address_(uint32_t now);
  void service_dreamview_status_(uint32_t now);
  udp::UDPComponent *status_transport_{nullptr};
  protocol::FrAddress fr_address_{};
  protocol::DreamViewParticipant participant_;
  void setup_status_generation_();
  void reserve_status_generation_(uint64_t generation);
  bool next_status_nonce_(protocol::DreamViewNonce &nonce);
  protocol::DreamViewStatusAuth status_auth_;
#ifdef USE_GOVEE_DREAMVIEW
  protocol::DreamViewStatusMaster status_master_;
#endif
  uint64_t status_boot_{0}, status_sequence_{0};
  ESPPreferenceObject status_boot_preference_, participant_preference_;
  bool status_waiting_for_time_{false};
#if defined(USE_GOVEE_H6022) && defined(USE_TIME)
  uint32_t status_epoch_{0}, status_epoch_at_{0};
#endif
  protocol::DreamViewStoredParticipant saved_participant_{};
  protocol::DreamViewStoredParticipant attempted_participant_{};
  uint32_t last_participant_save_{0};
  bool participant_save_failed_{false};
  uint32_t fr_query_at_{0}, status_started_at_{0};
  bool fr_address_known_{false}, fr_query_waiting_{false}, fr_query_attempted_{false};
#ifdef USE_BINARY_SENSOR
  binary_sensor::BinarySensor *participant_sensor_{nullptr}, *participant_running_sensor_{nullptr};
#endif
#ifdef USE_TEXT_SENSOR
  text_sensor::TextSensor *fr_address_sensor_{nullptr};
#endif
#endif
  bool participant_rejected_{false};
#ifdef USE_GOVEE_DREAMVIEW
  void publish_dreamview_();
  void service_dreamview_brightness_();
  void queue_group_brightness_(uint8_t brightness);
  bool dreamview_enabled_{false};
  ESPPreferenceObject dreamview_preference_, dreamview_brightness_preference_, dreamview_power_preference_;
  bool saved_dreamview_power_pause_{false};
  protocol::DreamViewMembers dreamview_members_{};
  size_t dreamview_member_count_{0};
  uint32_t published_group_brightness_revision_{0};
  uint32_t published_brightness_mode_revision_{0};
  uint8_t published_shared_brightness_{0};
  bool shared_brightness_observed_{false};
  bool published_group_enabled_{false};
  uint8_t pending_group_brightness_{100};
  bool group_brightness_pending_{false};
  bool initial_native_state_published_{false};
  GoveeDreamViewSwitch *dreamview_switch_{nullptr};
#ifdef USE_GOVEE_DREAMVIEW_BRIGHTNESS
  GoveeDreamViewBrightnessSwitch *dreamview_same_brightness_{nullptr};
#ifdef USE_NUMBER
  std::array<GoveeDreamViewNumber *, 5> dreamview_member_brightness_{};
#endif
#endif
#ifdef USE_GOVEE_DREAMVIEW_MUSIC
#ifdef USE_SELECT
  GoveeDreamViewSelect *dreamview_music_effect_{nullptr};
  GoveeDreamViewSelect *dreamview_music_variant_{nullptr};
#endif
#ifdef USE_NUMBER
  GoveeDreamViewSensitivityNumber *dreamview_music_sensitivity_{nullptr};
#endif
#endif
  binary_sensor::BinarySensor *dreamview_connection_{nullptr};
  binary_sensor::BinarySensor *dreamview_problem_{nullptr};
#ifdef USE_TEXT_SENSOR
  text_sensor::TextSensor *dreamview_status_{nullptr};
#endif
#endif
  void publish_controller_state_(bool cancel_music = false);
  void publish_sleep_entities_();
#ifdef USE_SENSOR
  sensor::Sensor *sleep_remaining_sensor_{nullptr};
  sensor::Sensor *native_timer_count_sensor_{nullptr};
  sensor::Sensor *native_wake_status_sensor_{nullptr};
#endif
#ifdef USE_TEXT_SENSOR
  text_sensor::TextSensor *sleep_status_text_sensor_{nullptr};
  text_sensor::TextSensor *native_timer_summary_text_sensor_{nullptr};
#ifdef USE_GOVEE_H6022
  text_sensor::TextSensor *wake_summary_sensor_{nullptr}, *touch_summary_sensor_{nullptr};
#endif
#endif
#ifdef USE_NUMBER
  GoveeSleepNumber *sleep_timer_{nullptr};
#endif
  uint32_t last_sleep_publish_{0};
  light::LightState *state_{nullptr};
  protocol::Palette palette_{protocol::RAINBOW};
  uint8_t palette_enabled_{0x7F};
#ifdef USE_GOVEE_MUSIC_COLORS
  std::array<GoveeMusicColorLight *, protocol::MUSIC_COLOR_COUNT> music_colors_{};
#endif
#ifdef USE_GOVEE_H6056
  BarControls bars_;
  protocol::State h6056_light_color_;
  bool h6056_{false}, h6056_color_known_{false};
#ifdef USE_BINARY_SENSOR
  binary_sensor::BinarySensor *local_music_sensor_{nullptr};
  std::optional<bool> published_local_music_;
  uint32_t local_music_report_at_{0};
  bool local_music_known_{false}, local_music_active_{false};
#endif
#endif
  protocol::Parser parser_;
  protocol::Controller controller_;
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  std::optional<light::LightColorValues> running_light_color_;
  uint32_t clear_running_effect_{0};
#endif
  protocol::StaticRgbBrightness static_rgb_brightness_;
  static constexpr uint16_t WHITE_TEMPERATURE = 2200;
  static constexpr uint16_t MAX_WHITE_TEMPERATURE = 6500;
  static constexpr uint16_t H6022_WHITE_TEMPERATURE = 2700;
#ifdef USE_GOVEE_H6022
  bool h6022_{false};
#ifdef USE_H6022_SEGMENTS
  H6022Segments table_segments_;
#endif
#ifdef USE_H6022_PROGRAM_SELECT
  H6022ProgramSelect *program_select_{nullptr};
#endif
#ifdef USE_H6022_SCENE_PRESETS
  H6022ScenePresets scene_presets_;
#endif
#ifdef USE_TIME
  bool clock_reply_pending_{false};
#endif
#endif
  bool publishing_{false}, initial_state_synced_{false};
  bool native_sleep_enabled_{false};
#ifdef USE_TIME
  time::RealTimeClock *time_source_{nullptr};
#endif
  uint32_t last_sleep_poll_{0};
  uint8_t music_sensitivity_{99}, music_mode_{0x00};
  protocol::MusicSettings music_settings_{};
};

#ifdef USE_GOVEE_MUSIC_COLORS
class GoveeMusicColorLight final : public light::LightOutput {
 public:
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void set_color_index(size_t index) { this->color_index_ = index; }
  void setup_state(light::LightState *state) override { this->state_ = state; }
  light::LightTraits get_traits() override {
    light::LightTraits traits;
    traits.set_supported_color_modes({light::ColorMode::RGB});
    return traits;
  }
  void update_state(light::LightState *state) override;
  void write_state(light::LightState *) override {}
  void publish_color(uint32_t rgb, bool enabled);

 protected:
  GoveeLight *parent_{nullptr};
  light::LightState *state_{nullptr};
  size_t color_index_{0};
  bool publishing_{false}, controlling_{false};
};
#endif

#if defined(USE_GOVEE_DREAMVIEW) && defined(USE_BUTTON)
class GoveeDreamViewButton : public button::Button {
 public:
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }

 protected:
  void press_action() override {
    this->parent_->control_dreamview(protocol::DreamView::Operation::REMOVE);
  }
  GoveeLight *parent_{nullptr};
};
#endif

class GoveeMusicEffect final : public light::LightEffect {
 public:
  explicit GoveeMusicEffect(const char *name) : LightEffect(name) {}
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void set_mode(uint8_t mode) { this->mode_ = mode; }
  void set_color(uint32_t rgb) {
    this->settings_.configured = this->settings_.fixed_color = true;
    this->settings_.red = rgb >> 16;
    this->settings_.green = rgb >> 8;
    this->settings_.blue = rgb;
  }
  void set_gradient(bool gradient) { this->settings_.gradient = gradient; }
  void set_custom_action_type(uint8_t value) { this->settings_.custom_action_type = value; }
  void set_custom_direction(uint8_t value) { this->settings_.custom_direction = value; }
  void set_custom_idle_brightness(uint8_t value) { this->settings_.custom_idle_brightness = value; }
  void set_custom_decay_speed(uint8_t value) { this->settings_.custom_decay_speed = value; }
  void set_custom_brightness_min(uint8_t value) { this->settings_.custom_brightness_min = value; }
  void set_custom_brightness_max(uint8_t value) { this->settings_.custom_brightness_max = value; }
  void set_custom_brightness_shape(uint8_t value) { this->settings_.custom_brightness_shape = value; }
  void set_custom_spot_length(uint8_t value) { this->settings_.custom_spot_length = value; }
  void set_piano_bars(uint8_t value) { this->settings_.piano_bars = value; }
  void set_custom_color_order(uint8_t value) { this->settings_.custom_color_order = value; }
  void set_custom_color_change(uint8_t value) { this->settings_.custom_color_change = value; }
  void set_custom_color_distribution(uint8_t value) { this->settings_.custom_color_distribution = value; }
  void set_background_color(uint32_t rgb) {
    this->settings_.has_background = true;
    this->settings_.background_color = rgb;
  }
  void set_background_brightness(uint8_t value) { this->settings_.background_brightness = value; }
  void set_calm(bool calm) {
    this->settings_.configured = true;
    this->settings_.calm = calm;
  }
  void start() override { this->parent_->start_music(this->mode_, this->settings_); }
  void stop() override { this->parent_->stop_music(); }
  void apply() override {}  // Audio and animation run entirely on the FR8018H.

 protected:
  GoveeLight *parent_{nullptr};
  uint8_t mode_{0x00};
  protocol::MusicSettings settings_{};
};

class GoveeSceneEffect final : public light::LightEffect {
 public:
  explicit GoveeSceneEffect(const char *name) : LightEffect(name) {}
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void set_scene(uint16_t scene) { this->scene_ = scene; }
  void set_body(const std::vector<uint8_t> &body) {
    this->owned_body_ = body;
    this->set_body(this->owned_body_.data(), this->owned_body_.size());
  }
  void set_body(const uint8_t *body, size_t size) {
    this->body_ = body;
    this->body_size_ = size;
  }
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  void set_running_light(protocol::Controller::RunningLightRenderer renderer) { this->running_light_ = renderer; }
#endif
  void start() override {
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
    if (this->running_light_ != nullptr) {
      this->parent_->start_running_light(this->running_light_);
      return;
    }
#endif
    this->parent_->start_scene(this->scene_, this->body_, this->body_size_);
  }
  void stop() override { this->parent_->stop_music(); }
  void apply() override {}

 protected:
  GoveeLight *parent_{nullptr};
  uint16_t scene_{0};
  const uint8_t *body_{nullptr};
  size_t body_size_{0};
  std::vector<uint8_t> owned_body_;
#ifdef USE_GOVEE_H6076_RUNNING_LIGHT
  protocol::Controller::RunningLightRenderer running_light_{nullptr};
#endif
};

#ifdef USE_GOVEE_SEGMENT_LIGHTS
class GoveeSegmentsEffect;

class GoveeSegmentLight final : public light::LightOutput {
 public:
  void set_parent(GoveeSegmentsEffect *parent) { this->parent_ = parent; }
  void set_segment_index(size_t index) { this->segment_index_ = index; }
  void setup_state(light::LightState *state) override { this->state_ = state; }
  light::LightTraits get_traits() override {
    light::LightTraits traits;
    traits.set_supported_color_modes({light::ColorMode::RGB});
    return traits;
  }
  void update_state(light::LightState *state) override;
  void write_state(light::LightState *) override;
  void publish_segment(const protocol::Segment &segment, bool active);

 protected:
  GoveeSegmentsEffect *parent_{nullptr};
  light::LightState *state_{nullptr};
  size_t segment_index_{0};
  protocol::Segment published_segment_{};
  bool initialized_{false}, publishing_{false}, controlling_{false}, has_published_{false}, published_active_{false};
};
#endif

class GoveeSegmentsEffect final : public light::LightEffect
#ifdef USE_GOVEE_SEGMENT_LIGHTS
    , public light::LightRemoteValuesListener
#endif
{
 public:
  explicit GoveeSegmentsEffect(const char *name) : LightEffect(name) {}
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void set_segment(size_t index, uint32_t color, uint8_t brightness) {
    if (this->parent_->participant_locked() || index >= this->segments_.size() || brightness > 100)
      return;
    this->segments_[index] = {uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color), brightness};
    if (this->active_)
      this->parent_->start_segments(this->segments_);
#ifdef USE_GOVEE_SEGMENT_LIGHTS
    this->publish_segments_();
#endif
  }
#ifdef USE_GOVEE_SEGMENT_LIGHTS
  void init() override;
  void set_segment_light(size_t index, GoveeSegmentLight *output) { this->segment_lights_[index] = output; }
  bool participant_locked() const { return this->parent_->participant_locked(); }
  void control_segment(size_t index, uint32_t color, uint8_t brightness);
  void on_light_remote_values_update() override { this->publish_segments_(); }
#endif
  void start() override {
    this->active_ = true;
    this->parent_->start_segments(this->segments_);
  }
  void stop() override {
    this->active_ = false;
    this->parent_->stop_music();
#ifdef USE_GOVEE_SEGMENT_LIGHTS
    this->publish_segments_();
#endif
  }
  void apply() override {}

 protected:
#ifdef USE_GOVEE_SEGMENT_LIGHTS
  void publish_segments_();
  std::array<GoveeSegmentLight *, 7> segment_lights_{};
#endif
  GoveeLight *parent_{nullptr};
  protocol::Segments segments_{};
  bool active_{false};
};

#ifdef USE_NUMBER
class GoveeSleepNumber final : public number::Number {
 public:
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void publish_minutes(uint8_t minutes) {
    if (!this->has_state() || this->state != minutes)
      this->publish_state(minutes);
  }

 protected:
  void control(float value) override {
    if (!std::isfinite(value) || value < 0 || value > 240 || std::floor(value) != value)
      return;
    if (value == 0) {
      this->parent_->cancel_native_sleep();
    } else if (!this->parent_->start_native_sleep(static_cast<int>(value))) {
      ESP_LOGW("govee_h6076",
               "Sleep mode: 10 to 240 minutes, the light must be on, and brightness must be at least 10%%");
    }
    // The lamp controller feedback is the only confirmation of the new duration.
  }
  GoveeLight *parent_{nullptr};
};

class GoveeMusicSensitivityNumber final : public number::Number, public Component {
 public:
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void set_initial_value(uint8_t value) { this->initial_value_ = value; }
  void setup() override {
    this->preference_ = this->make_entity_preference<uint8_t>();
    uint8_t value = this->initial_value_;
    uint8_t restored;
    if (this->preference_.load(&restored) && restored <= 99)
      value = restored;
    this->parent_->set_music_sensitivity(value);
    this->publish_state(value);
  }

 protected:
  void control(float value) override {
    if (!std::isfinite(value))
      return;
    const auto setting = static_cast<uint8_t>(std::lround(std::clamp(value, 0.0f, 99.0f)));
    this->parent_->set_music_sensitivity(setting);
    this->preference_.save(&setting);
    this->publish_state(setting);
  }
  GoveeLight *parent_{nullptr};
  ESPPreferenceObject preference_;
  uint8_t initial_value_{99};
};
#endif

}  // namespace esphome::govee_h6076

#include "automation.h"
