#pragma once

#ifdef USE_H6022_PROGRAM_SELECT
#include <algorithm>
#include <optional>
#include <vector>

#include "esphome/components/select/select.h"
#include "esphome/core/log.h"
#include "protocol.h"
#ifdef USE_H6022_PROGRAM_STATUS
#include "esphome/components/text_sensor/text_sensor.h"
#endif
#ifdef USE_H6022_MUSIC_VARIANT
#include "esphome/components/switch/switch.h"
#endif
#ifdef USE_H6022_SENSITIVITY
#include "esphome/components/number/number.h"
#endif
#ifdef USE_CONTROLLER_REGISTRY
#include "esphome/core/controller_registry.h"
#endif

namespace esphome::govee_h6076 {

class H6022ProgramSelect;
#ifdef USE_H6022_MUSIC_VARIANT
class H6022CalmSwitch final : public switch_::Switch {
 public:
  void set_parent(H6022ProgramSelect *parent) { this->parent_ = parent; }

 protected:
  void write_state(bool calm) override;
  H6022ProgramSelect *parent_{nullptr};
};
#endif
#ifdef USE_H6022_SENSITIVITY
class H6022SensitivityNumber final : public number::Number {
 public:
  void set_parent(H6022ProgramSelect *parent) { this->parent_ = parent; }

 protected:
  void control(float value) override;
  H6022ProgramSelect *parent_{nullptr};
};
#endif

class H6022ProgramSelect final : public select::Select {
 public:
  void set_codes(const std::vector<uint32_t> &codes) {
    this->codes_ = codes;
    const auto last_music = std::find_if(codes.rbegin(), codes.rend(), [](uint32_t code) { return code >> 16 == 0x13; });
    this->settings_.resize(last_music.base() - codes.begin());
  }
  void add_scene_upload(uint16_t code, const uint8_t *data, size_t size, uint16_t matrix_parameter_size = 0) {
    this->scene_uploads_.push_back({code, data, size, matrix_parameter_size});
  }
#ifdef USE_H6022_SCENE_PRESETS
  struct MatrixParameter {
    const uint8_t *upload;
    uint16_t size;

    uint8_t operator[](size_t index) const {
      // Skip the staged body header (01, packet count, 58, 5A).
      const size_t offset = index + 4;
      return this->upload[9 + offset / 17 * 20 + offset % 17];
    }
  };

  MatrixParameter matrix_parameter(uint16_t code) const {
    for (const auto &scene : this->scene_uploads_)
      if (scene.code == code)
        return {scene.data, scene.matrix_parameter_size};
    return {nullptr, 0};
  }
#endif
  bool scene_transfer_pending() const { return this->stage_ == Stage::WAITING || this->stage_ == Stage::CONFIRMED; }
  void set_locked(bool locked) {
    this->locked_ = locked;
    if (locked)
      this->cancel_pending();
  }
  void cancel_pending() {
    this->pending_.reset();
    this->palette_dirty_ = false;
    this->requested_level_.reset();
    this->requested_variant_.reset();
    this->staged_scene_ = 0;
    this->confirming_scene_ = 0;
  }
#ifdef USE_H6022_SENSITIVITY
  void set_sensitivity_entity(H6022SensitivityNumber *entity) { this->sensitivity_entity_ = entity; }
  void request_sensitivity(uint8_t level) {
    if (!this->locked_ && this->has_state() && (this->codes_[this->active_index().value()] >> 16) == 0x13) {
      this->requested_level_ = level;
      this->pending_ = this->active_index().value();
    }
  }
#endif

#ifdef USE_H6022_MUSIC_VARIANT
  void set_calm_switch(H6022CalmSwitch *entity) { this->calm_switch_ = entity; }
  void request_calm(bool calm) {
    if (this->has_state() && this->codes_[this->active_index().value()] == 0x130038) {
      this->request_music_variant(calm);
    }
  }
#endif

#ifdef USE_H6022_PROGRAM_STATUS
  void set_status_sensor(text_sensor::TextSensor *sensor) { this->status_sensor_ = sensor; }
  void add_scene_name(uint16_t code, const char *name) { this->scene_names_.emplace_back(code, name); }
#endif

  bool request_music_variant(bool enabled) {
    if (this->locked_ || !this->editable_music_())
      return false;
    this->requested_variant_ = enabled;
    this->queue_palette_();
    return true;
  }

  void set_palette(const protocol::ActivePalette &palette) {
    if (this->locked_)
      return;
    this->palette_ = palette;
    if (this->editable_music_())
      this->queue_palette_();
  }

  void receive(const uint8_t *data, size_t length) {
    if (length < 33 || data[2] > 1 || data[3] > 100 || data[13] != 0xAA || data[14] != 5)
      return;
    uint8_t checksum = 0;
    for (size_t i = 13; i < 33; ++i)
      checksum ^= data[i];
    if (checksum != 0)
      return;
    uint32_t code = uint32_t(data[15]) << 16 | data[16];
    if (data[15] == 0x0D)
      code = 0x0D0000;
    if (data[15] == 4)
      code |= uint32_t(data[17]) << 8;
    auto found = std::find(this->codes_.begin(), this->codes_.end(), code);
#ifdef USE_H6022_PROGRAM_STATUS
    if (this->status_sensor_ != nullptr) {
      char unknown[24]{};
      const char *name = nullptr;
      if (!data[2])
        name = "Aus";
      else if (found != this->codes_.end())
        name = this->option_at(found - this->codes_.begin());
      else if (data[15] == 4) {
        for (const auto &entry : this->scene_names_)
          if (entry.first == uint16_t(code)) {
            name = entry.second;
            break;
          }
      } else if (data[15] == 0x15)
        name = "Segmente";
      else if (data[15] == 0x0A)
        name = "DIY";
      if (name == nullptr) {
        std::snprintf(unknown, sizeof(unknown), "%02X/%02X%02X", data[15], data[17], data[16]);
        name = unknown;
      }
      if (!this->status_sensor_->has_state() || this->status_sensor_->state != name)
        this->status_sensor_->publish_state(name);
    }
#endif
    if (this->stage_ == Stage::WAITING || this->stage_ == Stage::CONFIRMED)
      return;
    if (this->confirming_scene_ != 0) {
      if (data[2] != 0 && code != this->confirming_scene_)
        return;
      this->confirming_scene_ = 0;
    }
    if (found != this->codes_.end() && data[2] != 0) {
      size_t index = found - this->codes_.begin();
      if (data[15] == 0x13 && data[17] <= 99) {
        std::copy_n(data + 13, 20, this->settings_[index].begin());
        this->confirmed_level_ = data[17];
#ifdef USE_H6022_MUSIC_VARIANT
        if (this->calm_switch_ != nullptr && code == 0x130038 && data[18] <= 1)
          this->calm_switch_->publish_state(data[18] != 0);
#endif
#ifdef USE_H6022_SENSITIVITY
        if (this->sensitivity_entity_ != nullptr &&
            (!this->sensitivity_entity_->has_state() || this->sensitivity_entity_->state != data[17]))
          this->sensitivity_entity_->publish_state(data[17]);
#endif
      }
      if (!this->has_state() || this->active_index() != index)
        this->publish_state(index);
    } else
      this->invalidate_selection_();
  }

  bool receive_scene_reply(const uint8_t *data, size_t length, uint32_t now) {
    if ((this->stage_ != Stage::WAITING && this->stage_ != Stage::DRAINING) || length % 20 != 0)
      return false;
    for (size_t offset = 0; offset < length; offset += 20) {
      const auto *record = data + offset;
      if (record[0] != 0xA3 || record[1] != this->stage_opcode_)
        continue;
      uint8_t checksum = 0;
      for (size_t i = 0; i < 20; ++i)
        checksum ^= record[i];
      if (checksum != 0)
        continue;
      if (this->stage_ == Stage::DRAINING || now - this->stage_started_at_ >= protocol::ACK_TIMEOUT_MS) {
        this->stage_ = Stage::IDLE;
      } else if (record[2] != 0) {
        ESP_LOGW("govee_h6076", "H6022 scene upload rejected (status %02X)", record[2]);
        this->stage_ = Stage::IDLE;
      } else {
        this->stage_ = Stage::CONFIRMED;
      }
      return true;
    }
    return false;
  }

  template<typename Sink>
  bool service(uint32_t now, const protocol::State &state, bool connected, bool controller_busy, Sink &&send) {
    const bool can_select = !this->locked_ && connected && state.power;
    if (!can_select || now - this->scene_selected_at_ >= protocol::POLL_INTERVAL_MS + protocol::ACK_TIMEOUT_MS)
      this->confirming_scene_ = 0;
    if (this->stage_ == Stage::WAITING) {
      if (!can_select)
        this->staged_scene_ = 0;
      if (now - this->stage_started_at_ < protocol::ACK_TIMEOUT_MS)
        return true;
      ESP_LOGW("govee_h6076", "H6022 scene upload timed out");
      this->stage_ = Stage::DRAINING;
      this->stage_started_at_ = now;
    }
    if (this->stage_ == Stage::DRAINING) {
      // Upload acknowledgements carry the opcode but no scene ID.
      if (now - this->stage_started_at_ < protocol::ACK_TIMEOUT_MS)
        return false;
      this->stage_ = Stage::IDLE;
    }
    if (controller_busy)
      return false;
    if (this->stage_ == Stage::CONFIRMED) {
      this->stage_ = Stage::IDLE;
      if (can_select && this->staged_scene_ != 0 &&
          (!this->pending_.has_value() || this->codes_[*this->pending_] == (0x040000U | this->staged_scene_))) {
        const auto code = this->staged_scene_;
        this->pending_.reset();
        this->confirming_scene_ = 0x040000U | code;
        this->scene_selected_at_ = now;
        const auto packet = protocol::control_packet({0x33, 5, 4, uint8_t(code), uint8_t(code >> 8)});
        send(packet.bytes.data(), packet.size);
        return true;
      }
    }
    if (can_select && this->pending_.has_value()) {
      const auto code = this->codes_[*this->pending_];
      const auto upload = std::find_if(this->scene_uploads_.begin(), this->scene_uploads_.end(),
                                       [code](const auto &item) { return code == (0x040000U | item.code); });
      if (upload != this->scene_uploads_.end()) {
        this->pending_.reset();
        this->confirming_scene_ = 0;
        this->invalidate_selection_();
        this->staged_scene_ = upload->code;
        this->stage_opcode_ = upload->data[11];
        this->stage_started_at_ = now;
        this->stage_ = Stage::WAITING;
        send(upload->data, upload->size);
        return true;
      }
      this->confirming_scene_ = 0;
    }
    const auto packet = this->take_command_(state, can_select);
    if (packet.size == 0)
      return false;
    send(packet.bytes.data(), packet.size);
    return true;
  }

 protected:
  void invalidate_selection_() {
    if (!this->has_state())
      return;
    this->set_has_state(false);
#ifdef USE_CONTROLLER_REGISTRY
    ControllerRegistry::notify_select_update(this);
#endif
  }

  protocol::Packet take_command_(const protocol::State &state, bool can_select) {
    if (!this->pending_.has_value())
      return {};
    size_t index = *this->pending_;
    uint32_t code = this->codes_[index];
    this->pending_.reset();
    if (!can_select) {
      this->palette_dirty_ = false;
      this->requested_level_.reset();
      this->requested_variant_.reset();
      return {};
    }
    const uint8_t level = this->requested_level_.value_or(this->confirmed_level_);
    if (code == 0x0D0000) {
      const uint8_t channels[]{state.red, state.green, state.blue, uint8_t(state.temperature >> 8),
                               uint8_t(state.temperature)};
      return protocol::encode(0x88, channels, sizeof(channels));
    }
    uint8_t kind = code >> 16;
    uint8_t id = code;
    if (kind == 4)
      return protocol::control_packet({0x33, 5, kind, id, uint8_t(code >> 8)});
    auto frame = this->settings_[index];
    if (this->palette_dirty_) {
      this->palette_dirty_ = false;
      // Sensitivity is a separate controller command.
      if (this->requested_level_.has_value())
        this->pending_ = index;
      const bool variant = this->requested_variant_.value_or(frame[5] != 0);
      this->requested_variant_.reset();
      const uint8_t count = std::max<uint8_t>(1, this->palette_.size);
      uint8_t payload[5 + 3 * protocol::MUSIC_COLOR_COUNT + 1]{1, 2, 0x41, id, count};
      std::copy_n(this->palette_.colors.begin(), this->palette_.size * 3, payload + 5);
      payload[5 + count * 3] = variant;
      return protocol::encode_music_palette(payload, 6 + count * 3);
    }
    this->requested_level_.reset();
    if (frame[0] != 0xAA)
      frame = {0x33, 5, kind, id, level, uint8_t(id != 0x55 && id != 0x65), 1, 255};
    frame[0] = 0x33;
    frame[4] = level;
    frame.back() = 0;
    return protocol::control_packet(frame);
  }

  void control(size_t index) override {
    if (!this->locked_ && index < this->codes_.size()) {
      this->palette_dirty_ = false;
      this->requested_variant_.reset();
      this->requested_level_.reset();
      this->pending_ = index;
    }
  }

  bool editable_music_() const {
    if (!this->has_state())
      return false;
    switch (this->codes_[this->active_index().value()]) {
      case 0x130038:  // Rhythmus
      case 0x130039:  // Energie
      case 0x130054:  // Spektrum
      case 0x130055:  // Farbmalerei
      case 0x130065:  // Meteorregen: rechts/links
      case 0x130033:  // Hüpfen
        return true;
      default:
        return false;
    }
  }

  void queue_palette_() {
    this->palette_dirty_ = true;
    this->pending_ = this->active_index().value();
  }

  std::optional<bool> requested_variant_;
  std::vector<uint32_t> codes_;
  struct SceneUpload {
    uint16_t code;
    const uint8_t *data;
    size_t size;
    uint16_t matrix_parameter_size;
  };
  enum class Stage : uint8_t { IDLE, WAITING, CONFIRMED, DRAINING };
  std::vector<SceneUpload> scene_uploads_;
  Stage stage_{Stage::IDLE};
  uint8_t stage_opcode_{0};
  uint16_t staged_scene_{0};
  uint32_t stage_started_at_{0};
  uint32_t confirming_scene_{0}, scene_selected_at_{0};
#ifdef USE_H6022_PROGRAM_STATUS
  text_sensor::TextSensor *status_sensor_{nullptr};
  std::vector<std::pair<uint16_t, const char *>> scene_names_;
#endif
  std::optional<size_t> pending_;
#ifdef USE_H6022_MUSIC_VARIANT
  H6022CalmSwitch *calm_switch_{nullptr};
#endif
  std::vector<std::array<uint8_t, 20>> settings_;
  uint8_t confirmed_level_{99};
  protocol::ActivePalette palette_{protocol::RAINBOW, 7};
  bool palette_dirty_{false}, locked_{false};
  std::optional<uint8_t> requested_level_;
#ifdef USE_H6022_SENSITIVITY
  H6022SensitivityNumber *sensitivity_entity_{nullptr};
#endif
};
#ifdef USE_H6022_SENSITIVITY
inline void H6022SensitivityNumber::control(float value) {
  this->parent_->request_sensitivity(static_cast<uint8_t>(std::lround(value)));
}
#endif
#ifdef USE_H6022_MUSIC_VARIANT
inline void H6022CalmSwitch::write_state(bool calm) { this->parent_->request_calm(calm); }
#endif
}  // namespace esphome::govee_h6076
#endif
