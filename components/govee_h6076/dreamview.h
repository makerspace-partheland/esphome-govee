#pragma once

#include <optional>

#ifdef USE_GOVEE_DREAMVIEW
// Included by protocol.h after the UART packet encoder.
namespace esphome::govee_h6076::protocol {

constexpr uint8_t DREAMVIEW_LIGHTSHOW_COUNT = 12;
constexpr uint8_t DREAMVIEW_CARNIVAL_COUNT = 10;
constexpr uint8_t DREAMVIEW_CARNIVAL_FIRST = 0x20;

using DreamViewMembers = std::array<std::array<uint8_t, 6>, 5>;

enum class DreamViewStoredState : uint8_t { GROUP_INVALID, GROUP_APPLIED, GROUP_REMOVED };
struct DreamViewStoredGroup {
  uint8_t version{1};
  DreamViewStoredState state{DreamViewStoredState::GROUP_INVALID};
  uint8_t count{0};
  DreamViewMembers members{};
};

struct DreamViewStoredPowerPause {
  uint8_t version{1};
  bool paused{false};
  uint8_t count{0};
  DreamViewMembers members{};
  bool matches(const DreamViewMembers &expected, size_t expected_count) const {
    return this->version == 1 && this->count == expected_count && this->members == expected;
  }
};

struct DreamViewStoredBrightness {
  uint8_t version{1};
  bool valid{false};
  uint8_t count{0};
  DreamViewMembers members{};
  std::array<uint8_t, 6> levels{};
};

inline Packet dreamview_command(uint8_t prefix, uint8_t subcommand, uint8_t value = 0) {
  uint8_t data[20]{prefix, 0x60, subcommand, value};
  for (size_t i = 0; i < 19; ++i)
    data[19] ^= data[i];
  return encode(0x83, data, sizeof(data));
}

inline Packet dreamview_group(const DreamViewMembers &members, size_t count) {
  if (count == 0 || count > members.size())
    return {};
  // H6076 app profile: mark=1, MAC identity, command version 11, six native areas.
  // These native areas are distinct from the seven ESPHome segments.
  // A3 header is version, frame count, type; its body starts with the member count.
  uint8_t body[54]{1, 0, 0x60, uint8_t(count)};
  for (size_t i = 0; i < count; ++i) {
    auto *record = body + 4 + i * 10;
    record[0] = 1;
    record[1] = 0;
    record[2] = 11;
    std::reverse_copy(members[i].begin(), members[i].end(), record + 3);
    record[9] = 6;
  }
  const size_t length = 4 + count * 10;
  // The last data frame is the terminator; the app sends at least two frames.
  const size_t count_frames = std::max<size_t>(2, (length + 16) / 17);
  body[1] = count_frames;
  uint8_t frames[100]{};
  for (size_t i = 0; i < count_frames; ++i) {
    auto *frame = frames + i * 20;
    frame[0] = 0xA3;
    frame[1] = i + 1 == count_frames ? 0xFF : uint8_t(i);
    if (i * 17 < length)
      std::copy(body + i * 17, body + std::min(length, (i + 1) * 17), frame + 2);
    for (size_t j = 0; j < 19; ++j)
      frame[19] ^= frame[j];
  }
  return encode(0x83, frames, count_frames * 20);
}

// Music DreamView uses its own palette upload, separate from ordinary music.
// The FR applies it when the group/program is activated, not upon upload alone.
inline Packet dreamview_palette(const Palette &palette, uint8_t palette_size = 7) {
  if (palette_size > MUSIC_COLOR_COUNT)
    return {};
  // A single black entry is the dark transport representation of an empty selection.
  const uint8_t color_count = std::max<uint8_t>(1, palette_size);
  const size_t length = 4 + color_count * 3;
  const size_t count = (length + 16) / 17 + 1;
  uint8_t body[28]{1, uint8_t(count), 0x51, color_count};
  if (palette_size != 0)
    std::copy_n(palette.begin(), color_count * 3, body + 4);
  uint8_t frames[60]{};
  for (size_t i = 0; i < count; ++i) {
    auto *frame = frames + i * 20;
    frame[0] = 0xA3;
    frame[1] = i + 1 == count ? 0xFF : uint8_t(i);
    if (i * 17 < length)
      std::copy(body + i * 17, body + std::min(length, (i + 1) * 17), frame + 2);
    for (size_t j = 0; j < 19; ++j)
      frame[19] ^= frame[j];
  }
  return encode(0x83, frames, count * 20);
}

// One transaction shares the Controller's UART command slot. No background writer,
// unbounded retry, allocation, or optimistic membership/connection confirmation.
class DreamView {
 public:
  enum class Operation : uint8_t {
    NONE,
    CREATE,
    ENABLE,
    DISABLE,
    REMOVE,
    MUSIC,
    RESTORE_BRIGHTNESS,
    BRIGHTNESS,
    BRIGHTNESS_MODE
  };
  enum class Step : uint8_t {
    IDLE,
    READ_ENABLED,
    READ_MEMBERS,
    DISABLE,
    VERIFY_DISABLED,
    VERIFY_DISCONNECTED,
    UPLOAD,
    READ_CONFIG,
    READ_STORED_CONFIG,
    ENABLE,
    VERIFY_ENABLED,
    REMOVE,
    VERIFY_REMOVED,
    READ_MUSIC,
    WRITE_PALETTE,
    WRITE_MUSIC,
    VERIFY_MUSIC,
    VERIFY_MUSIC_ENABLED,
    READ_BRIGHTNESS,
    WRITE_BRIGHTNESS,
    VERIFY_BRIGHTNESS,
    READ_GROUP_BRIGHTNESS,
    WRITE_GROUP_BRIGHTNESS,
    VERIFY_GROUP_BRIGHTNESS,
    READ_BRIGHTNESS_MODE,
    WRITE_BRIGHTNESS_MODE,
    VERIFY_BRIGHTNESS_MODE
  };

  void set_manage_group(bool manage_group) { this->manage_group_ = manage_group; }
  void set_members(const DreamViewMembers &members, size_t count, const DreamViewStoredGroup &stored = {},
                   const DreamViewStoredBrightness &brightness = {}) {
    this->members_ = members;
    this->count_ = count;
    this->tracking_ = this->startup_pending_ = true;
    this->startup_palette_captured_ = false;
    this->stored_ = stored;
    this->stored_matches_ = stored.version == 1 && stored.count == count &&
                            (stored.state == DreamViewStoredState::GROUP_REMOVED ||
                             (count != 0 && stored.state == DreamViewStoredState::GROUP_APPLIED));
    for (size_t i = 0; this->stored_matches_ && i < count; ++i)
      this->stored_matches_ = stored.members[i] == members[i];
    this->removed_ =
        this->manage_group_ && this->stored_matches_ && stored.state == DreamViewStoredState::GROUP_REMOVED;
    if (brightness.version == 1 && brightness.valid && brightness.count == count && brightness.members == members &&
        std::all_of(brightness.levels.begin(), brightness.levels.end(), [](uint8_t value) { return value <= 100; }))
      this->brightness_ = brightness;
    this->step_ = Step::READ_ENABLED;
  }
  bool tracking() const { return this->tracking_; }
  void enable_music_control() { this->music_tracking_ = true; }
  void enable_brightness_control() { this->group_brightness_tracking_ = true; }
  void enable_brightness_mode_control() {
    this->enable_brightness_control();
    this->brightness_mode_tracking_ = true;
  }
  bool brightness_mode_known() const { return this->brightness_mode_known_; }
  bool brightness_mode_control() const { return this->brightness_mode_tracking_; }
  bool same_brightness() const { return this->same_brightness_; }
  bool requested_same_brightness() const {
    return this->brightness_mode_pending_                   ? this->requested_same_brightness_
           : this->operation_ == Operation::BRIGHTNESS_MODE ? this->sent_same_brightness_
                                                            : this->same_brightness_;
  }
  uint32_t brightness_mode_revision() const { return this->brightness_mode_revision_; }
  bool group_brightness_known() const { return this->group_brightness_known_ || this->brightness_.valid; }
  uint8_t member_brightness(uint8_t index) const {
    if (index > this->count_)
      return 0;
    return this->brightness_.valid ? this->brightness_.levels[index] : this->group_levels_[index];
  }
  uint8_t group_brightness() const { return this->member_brightness(0); }
  uint32_t group_brightness_revision() const { return this->group_brightness_revision_; }
  bool brightness_control_available(bool power_paused) const {
    return this->enabled_known_ && (this->enabled_ || power_paused) && this->group_uploaded_;
  }
  bool request_brightness(uint8_t level, uint8_t index = 0, bool power_paused = false) {
    if (!this->group_brightness_tracking_ || !this->accepts_control_(power_paused) || level > 100 ||
        index > this->count_ ||
        (index != 0 && (!this->brightness_mode_known_ || this->same_brightness_ || this->brightness_mode_pending_ ||
                        this->operation_ == Operation::BRIGHTNESS_MODE)))
      return false;
    this->requested_group_levels_[index] = level;
    this->group_brightness_pending_ |= uint8_t(1U << index);
    return true;
  }
  bool request_same_brightness(bool same, bool power_paused = false) {
    if (!this->brightness_mode_tracking_ || !this->accepts_control_(power_paused) || !this->group_brightness_known())
      return false;
    this->requested_same_brightness_ = same;
    this->brightness_mode_pending_ = true;
    if (!same)
      this->group_brightness_pending_ &= ~1U;
    return true;
  }

  void set_palette(const Palette &palette, uint8_t palette_size = 7) {
    if (this->palette_ != palette || this->palette_size_ != palette_size) {
      this->palette_ = palette;
      this->palette_size_ = palette_size;
      this->palette_ready_ = false;
      this->palette_edit_pending_ = true;
      ++this->palette_generation_;
    }
  }
  bool music_known() const { return this->music_known_; }
  uint8_t music_effect() const {
    return this->music_[0] == 2 ? this->music_[1] - DREAMVIEW_CARNIVAL_FIRST + DREAMVIEW_LIGHTSHOW_COUNT
                                : this->music_[1];
  }
  bool music_variant() const { return this->music_[3] != 0; }
  uint8_t music_sensitivity() const { return this->music_[4]; }
  bool request_music_sensitivity(uint8_t sensitivity, bool power_paused = false) {
    if (!this->music_tracking_ || !this->accepts_control_(power_paused) || sensitivity > 100 || !this->music_known_)
      return false;
    this->queued_music_sensitivity_ = sensitivity;
    this->queued_music_sensitivity_change_ = true;
    return this->request(Operation::MUSIC, power_paused);
  }
  bool request_music_effect(uint8_t effect) {
    if (!this->music_tracking_ || !this->accepts_control_(false) ||
        effect >= DREAMVIEW_LIGHTSHOW_COUNT + DREAMVIEW_CARNIVAL_COUNT)
      return false;
    this->queued_music_effect_ = effect;
    this->queued_music_effect_change_ = true;
    return this->request(Operation::MUSIC);
  }
  bool request_music_variant(uint8_t variant) {
    if (!this->music_tracking_ || !this->accepts_control_(false) || variant > 1 || !this->music_known_)
      return false;
    this->queued_music_variant_ = variant;
    this->queued_music_variant_change_ = true;
    return this->request(Operation::MUSIC);
  }
  bool busy() const { return this->step_ != Step::IDLE || this->storage_pending_ || this->brightness_storage_pending_; }
  bool has_packet() const {
    return this->step_ != Step::IDLE && !this->storage_pending_ && !this->brightness_storage_pending_;
  }
  bool startup_pending() const { return this->startup_pending_; }
  bool automatic_configuration() const { return this->automatic_configuration_; }
  bool storage_pending() const { return this->storage_pending_; }
  const DreamViewStoredGroup &stored_group() const { return this->stored_; }
  void storage_complete(bool success) {
    this->storage_pending_ = false;
    if (!success) {
      this->group_uploaded_ = this->stored_matches_ = false;
      this->fail();
    }
  }
  bool brightness_storage_pending() const { return this->brightness_storage_pending_; }
  const DreamViewStoredBrightness &stored_brightness() const { return this->brightness_; }
  void brightness_storage_complete(bool success) {
    this->brightness_storage_pending_ = false;
    if (this->group_saved_update_) {
      if (!success) {
        this->brightness_.levels = this->previous_saved_levels_;
        this->error_ = this->command_failed_ = true;
      }
      this->group_saved_update_ = false;
      ++this->group_brightness_revision_;
      return;
    }
    if (!success) {
      if (!this->brightness_restoring_)
        this->brightness_.valid = false;
      this->fail();
    } else if (!this->brightness_.valid) {
      this->step_ = this->after_brightness_restore_;
      if (this->step_ == Step::IDLE)
        this->finish_();
    }
  }
  bool take_power_restore() {
    const bool restore = this->restore_power_;
    this->restore_power_ = false;
    return restore;
  }
  bool connection_known() const {
    if (!this->enabled_known_ || !this->members_known_)
      return false;
    if (!this->enabled_)
      return !this->members_connected_();
    const auto preserves_connection = [](Operation op) {
      return op == Operation::NONE || op == Operation::MUSIC || op == Operation::BRIGHTNESS ||
             op == Operation::BRIGHTNESS_MODE;
    };
    return this->group_uploaded_ && preserves_connection(this->operation_) &&
           preserves_connection(this->queued_operation_);
  }
  bool failed() const { return this->error_; }
  bool take_command_failure() {
    const bool failed = this->command_failed_;
    this->command_failed_ = false;
    return failed;
  }
  bool enabled() const { return this->enabled_known_ && this->enabled_; }
  bool operation_pending() const {
    return this->operation_ != Operation::NONE || this->queued_operation_ != Operation::NONE ||
           this->group_brightness_pending_ || this->brightness_mode_pending_;
  }
  bool enabled_known() const { return this->enabled_known_; }

  std::optional<bool> participant_selection() const {
    if (!this->enabled_known_)
      return std::nullopt;
    if (this->enabled_)
      return true;
    if (!this->members_known_)
      return std::nullopt;
    return this->members_connected_();
  }
  bool protects_static() const {
    return this->tracking_ && (this->startup_pending_ || !this->enabled_known_ || !this->members_known_ ||
                               this->enabled_ || this->members_connected_() || this->operation_pending());
  }
  uint8_t connected_members() const {
    uint8_t mask = 0;
    if (this->enabled_known_ && this->members_known_) {
      for (size_t i = 0; i < this->count_; ++i) {
        if (this->connections_[i] == 2)
          mask |= uint8_t(1U << i);
      }
    }
    return mask;
  }
  bool connected() const {
    if (!this->enabled_known_ || !this->enabled_ || !this->members_known_ || !this->group_uploaded_ ||
        (this->queued_operation_ != Operation::NONE && this->queued_operation_ != Operation::MUSIC &&
         this->queued_operation_ != Operation::BRIGHTNESS))
      return false;
    for (size_t i = 0; i < this->count_; ++i) {
      if (this->connections_[i] != 2)
        return false;
    }
    return this->count_ != 0;
  }
  const char *status() const {
    if (this->error_)
      return "error";
    if (this->startup_pending_ || this->operation_ != Operation::NONE)
      return "pending";
    if (!this->enabled_known_)
      return "unknown";
    if (this->removed_)
      return "removed";
    if (!this->enabled_)
      return this->group_uploaded_ ? "configured" : "disabled";
    if (!this->group_uploaded_)
      return "unverified_group";
    if (!this->members_known_)
      return "unknown";
    return this->connected() ? "connected" : "connecting";
  }
  bool request(Operation operation, bool power_paused = false) {
    if (!this->tracking_ || operation == Operation::NONE ||
        (this->count_ == 0 && (operation == Operation::ENABLE || operation == Operation::CREATE)))
      return false;
    if (!this->manage_group_ && (operation == Operation::CREATE || operation == Operation::REMOVE ||
                                 (operation == Operation::ENABLE && !this->group_uploaded_)))
      return false;
    const bool sensitivity_only = this->queued_music_sensitivity_change_ && !this->queued_music_effect_change_ &&
                                  !this->queued_music_variant_change_;
    if (operation == Operation::MUSIC &&
        ((!this->enabled() && !(power_paused && sensitivity_only && this->enabled_known_)) || !this->group_uploaded_))
      return false;
    if ((operation == Operation::BRIGHTNESS || operation == Operation::BRIGHTNESS_MODE) &&
        !this->brightness_control_available(power_paused))
      return false;
    if ((operation == Operation::DISABLE || operation == Operation::REMOVE) &&
        (this->step_ == Step::WRITE_MUSIC || this->step_ == Step::WRITE_PALETTE) && this->sent_step_ == Step::IDLE)
      this->finish_();
    if (operation == Operation::DISABLE && this->step_ == Step::ENABLE && this->sent_step_ == Step::IDLE)
      this->finish_();
    if (interrupts_group_control(operation)) {
      this->group_brightness_pending_ = false;
      this->brightness_mode_pending_ = false;
      this->queued_music_effect_change_ = this->queued_music_variant_change_ = this->queued_music_sensitivity_change_ =
          false;
    }
    if (this->busy()) {
      this->queued_operation_ = operation;
      return true;
    }
    if (operation == Operation::BRIGHTNESS) {
      this->error_ = false;
      if (this->brightness_.valid && this->palette_size_ == 0) {
        // An empty palette stays dark; persist only the level restored when a color returns.
        this->previous_saved_levels_ = this->brightness_.levels;
        for (size_t i = 0; i <= this->count_; ++i) {
          if (this->group_brightness_pending_ & (1U << i))
            this->brightness_.levels[i] = this->requested_group_levels_[i];
        }
        this->group_brightness_pending_ = 0;
        this->group_saved_update_ = this->brightness_storage_pending_ = true;
      } else {
        this->operation_ = operation;
        this->sent_group_levels_ = this->requested_group_levels_;
        this->sent_brightness_mask_ = this->group_brightness_pending_;
        this->group_brightness_pending_ = 0;
        this->brightness_index_ = 0;
        while (this->brightness_index_ <= this->count_ &&
               !(this->sent_brightness_mask_ & (1U << this->brightness_index_)))
          ++this->brightness_index_;
        this->step_ = Step::WRITE_GROUP_BRIGHTNESS;
      }
      return true;
    }
    if (operation == Operation::BRIGHTNESS_MODE) {
      this->operation_ = operation;
      this->error_ = false;
      this->sent_same_brightness_ = this->requested_same_brightness_;
      this->brightness_mode_pending_ = false;
      this->step_ = Step::WRITE_BRIGHTNESS_MODE;
      return true;
    }
    if (operation == Operation::MUSIC) {
      this->music_effect_target_ = this->queued_music_effect_;
      this->music_variant_target_ = this->queued_music_variant_;
      this->music_sensitivity_target_ = this->queued_music_sensitivity_;
      this->music_enabled_target_ = this->enabled_ && !power_paused;
      this->music_sensitivity_change_target_ = this->queued_music_sensitivity_change_;
      this->music_effect_change_target_ = this->queued_music_effect_change_;
      this->music_variant_change_target_ = this->queued_music_variant_change_;
      this->queued_music_effect_change_ = this->queued_music_variant_change_ = this->queued_music_sensitivity_change_ =
          false;
      this->operation_ = operation;
      this->error_ = false;
      this->step_ = Step::READ_MUSIC;
      return true;
    }
    if (operation == Operation::ENABLE && !this->group_uploaded_) {
      this->queued_operation_ = Operation::ENABLE;
      operation = Operation::CREATE;
    }
    if (operation == Operation::CREATE || operation == Operation::REMOVE) {
      this->startup_pending_ = false;
      this->group_uploaded_ = false;
      // Persist an invalid receipt before modifying native membership. A reset
      // during the transaction must not adopt a partially replaced group.
      this->store_(DreamViewStoredState::GROUP_INVALID);
    }
    this->error_ = false;
    this->removed_ = false;
    this->members_known_ = false;
    this->operation_ = operation;
    if (operation == Operation::ENABLE) {
      this->prepare_palette_();
    } else {
      this->step_ = Step::DISABLE;
    }
    return true;
  }
  void service(uint32_t now, bool link, bool can_configure = true, bool can_restore_brightness = true,
               bool power_paused = false) {
    if (!this->tracking_)
      return;
    if (!link && this->operation_pending())
      this->fail();
    if (!link || (this->enabled_known_ && uint32_t(now - this->last_read_) >= LINK_TIMEOUT_MS)) {
      this->enabled_known_ = this->members_known_ = false;
      this->music_known_ = false;
      this->group_brightness_known_ = false;
      this->brightness_mode_known_ = false;
      this->palette_ready_ = false;
      this->brightness_applied_ = false;
    }
    if (!this->busy() && link && this->queued_operation_ != Operation::NONE) {
      const auto operation = this->queued_operation_;
      this->queued_operation_ = Operation::NONE;
      this->request(operation, power_paused);
    }
    if (this->enabled_known_ && !this->enabled_ && !power_paused) {
      this->group_brightness_pending_ = false;
      this->brightness_mode_pending_ = false;
    }
    if (!this->busy() && link && this->brightness_mode_pending_ && !this->startup_pending_ &&
        this->brightness_control_available(power_paused))
      this->request(Operation::BRIGHTNESS_MODE, power_paused);
    if (!this->busy() && link && this->group_brightness_pending_ && !this->startup_pending_ &&
        this->brightness_control_available(power_paused)) {
      this->request(Operation::BRIGHTNESS, power_paused);
    }
    if (!this->busy() && link && this->startup_pending_) {
      const bool kept_removed =
          this->removed_ && !this->enabled_ && this->members_known_ &&
          std::all_of(this->connections_.begin(), this->connections_.end(), [](uint8_t status) { return status == 0; });
      if (!this->manage_group_ || (this->stored_matches_ && (this->group_uploaded_ || kept_removed))) {
        this->startup_pending_ = false;
      } else if (can_configure && this->enabled_known_ && this->members_known_) {
        this->request(this->count_ == 0 ? Operation::REMOVE : Operation::CREATE);
        this->automatic_configuration_ = true;
      }
    }
    if (!this->busy() && link && !this->startup_pending_ && !this->error_ && this->enabled_known_ && !this->enabled_ &&
        this->group_uploaded_ && this->brightness_.valid && can_restore_brightness) {
      this->operation_ = Operation::RESTORE_BRIGHTNESS;
      this->restore_brightness_(Step::IDLE);
    }
    // Explicit palette edits are applied to the running program. An active
    // native session adopted at startup is left untouched below.
    if (!this->busy() && link && !this->startup_pending_ && !this->error_ && this->enabled() && this->group_uploaded_ &&
        this->palette_edit_pending_ && !this->palette_ready_) {
      this->request(Operation::MUSIC);
    }
    if (!this->busy() && link && uint32_t(now - this->last_poll_) >= POLL_INTERVAL_MS) {
      this->last_poll_ = now;
      this->step_ = Step::READ_ENABLED;
    }
    if (this->waiting_for_members_ && uint32_t(now - this->started_at_) >= 30000) {
      this->waiting_for_members_ = false;
      this->error_ = true;
    }
  }
  Packet packet(uint32_t now) {
    if (this->startup_pending_ && this->step_ == Step::READ_ENABLED && !this->startup_palette_captured_) {
      this->startup_palette_generation_ = this->palette_generation_;
      this->startup_palette_captured_ = true;
    }
    // The selection may change after preparation but before this UART slot is sent.
    if ((this->step_ == Step::WRITE_PALETTE && this->palette_size_ == 0 && !this->brightness_applied_) ||
        ((this->step_ == Step::ENABLE || (this->step_ == Step::WRITE_MUSIC && !this->sensitivity_only_operation_() &&
                                          (this->music_effect_change_target_ || this->palette_edit_pending_))) &&
         !this->palette_ready_))
      this->prepare_palette_();
    this->sent_step_ = this->step_;
    if (this->automatic_configuration_ &&
        (this->step_ == Step::DISABLE || this->step_ == Step::REMOVE || this->step_ == Step::UPLOAD))
      this->automatic_write_sent_ = true;
    switch (this->step_) {
      case Step::UPLOAD:
        return dreamview_group(this->members_, this->count_);
      case Step::DISABLE:
        return dreamview_command(0x33, 1, 0);
      case Step::ENABLE:
        this->started_at_ = now;
        this->waiting_for_members_ = true;
        return dreamview_command(0x33, 1, 1);
      case Step::REMOVE:
        return dreamview_command(0x33, 7, 0xFF);
      case Step::READ_BRIGHTNESS:
      case Step::VERIFY_BRIGHTNESS:
      case Step::READ_GROUP_BRIGHTNESS:
      case Step::VERIFY_GROUP_BRIGHTNESS:
        return dreamview_command(0xAA, 3);
      case Step::WRITE_GROUP_BRIGHTNESS: {
        uint8_t data[20]{0x33, 0x60, 3, this->sent_group_levels_[this->brightness_index_], this->brightness_index_};
        for (size_t i = 0; i < 19; ++i)
          data[19] ^= data[i];
        return encode(0x83, data, sizeof(data));
      }
      case Step::READ_BRIGHTNESS_MODE:
      case Step::VERIFY_BRIGHTNESS_MODE:
        return dreamview_command(0xAA, 4);
      case Step::WRITE_BRIGHTNESS_MODE:
        return dreamview_command(0x33, 4, this->sent_same_brightness_);
      case Step::WRITE_BRIGHTNESS: {
        const uint8_t level = this->brightness_restoring_ ? this->brightness_.levels[this->brightness_index_] : 0;
        uint8_t data[20]{0x33, 0x60, 3, level, this->brightness_index_};
        for (size_t i = 0; i < 19; ++i)
          data[19] ^= data[i];
        return encode(0x83, data, sizeof(data));
      }
      case Step::WRITE_PALETTE:
        this->sent_palette_ = this->palette_;
        this->sent_palette_size_ = this->palette_size_;
        return dreamview_palette(this->sent_palette_, this->sent_palette_size_);
      case Step::WRITE_MUSIC: {
        uint8_t data[20]{0x33, 0x60, 2};
        std::copy(this->music_target_.begin(), this->music_target_.end(), data + 3);
        for (size_t i = 0; i < 19; ++i)
          data[19] ^= data[i];
        return encode(0x83, data, sizeof(data));
      }
      case Step::READ_MUSIC:
      case Step::VERIFY_MUSIC:
        return dreamview_command(0xAA, 2);
      case Step::READ_CONFIG:
      case Step::READ_STORED_CONFIG:
        return dreamview_command(0xAA, 6);
      case Step::READ_MEMBERS:
      case Step::VERIFY_DISCONNECTED:
      case Step::VERIFY_REMOVED:
        return dreamview_command(0xAA, 5);
      default:
        return dreamview_command(0xAA, 1);
    }
  }
  // Caller validates the entire ptReal batch before dispatching individual frames.
  bool receive(const uint8_t *data, uint32_t now) {
    const auto step = this->sent_step_;
    if (step == Step::IDLE)
      return false;
    if (step == Step::WRITE_BRIGHTNESS_MODE) {
      if (data[0] != 0x33 || data[1] != 0x60 || data[2] != 4)
        return false;
      if (data[3] != 0) {
        this->fail();
      } else {
        this->step_ = Step::VERIFY_BRIGHTNESS_MODE;
      }
    } else if (step == Step::READ_BRIGHTNESS_MODE || step == Step::VERIFY_BRIGHTNESS_MODE) {
      if (data[0] != 0xAA || data[1] != 0x60 || data[2] != 4 || data[3] > 1)
        return false;
      if (!this->brightness_mode_known_ || this->same_brightness_ != (data[3] != 0))
        ++this->brightness_mode_revision_;
      this->same_brightness_ = data[3] != 0;
      this->brightness_mode_known_ = true;
      if (step == Step::VERIFY_BRIGHTNESS_MODE && this->same_brightness_ != this->sent_same_brightness_) {
        this->fail();
      } else {
        // The native flag selects the shared master level. Retain each
        // participant's stored individual level for the next deliberate switch.
        this->finish_();
      }
    } else if (step == Step::READ_GROUP_BRIGHTNESS || step == Step::VERIFY_GROUP_BRIGHTNESS) {
      if (data[0] != 0xAA || data[1] != 0x60 || data[2] != 3)
        return false;
      for (size_t i = 0; i <= this->count_; ++i) {
        if (data[3 + i] > 100)
          return false;
      }
      if (!this->group_brightness_known_ ||
          !std::equal(data + 3, data + 4 + this->count_, this->group_levels_.begin())) {
        std::copy_n(data + 3, this->count_ + 1, this->group_levels_.begin());
        ++this->group_brightness_revision_;
      }
      this->group_brightness_known_ = true;
      bool matches = true;
      for (size_t i = 0; i <= this->count_; ++i) {
        if (this->sent_brightness_mask_ & (1U << i))
          matches &= data[3 + i] == this->sent_group_levels_[i];
      }
      if (step == Step::VERIFY_GROUP_BRIGHTNESS && !matches) {
        this->fail();
      } else if (this->brightness_mode_tracking_) {
        this->step_ = Step::READ_BRIGHTNESS_MODE;
      } else {
        this->finish_();
      }
    } else if (step == Step::WRITE_GROUP_BRIGHTNESS) {
      if (data[0] != 0x33 || data[1] != 0x60 || data[2] != 3)
        return false;
      if (data[3] != 0) {
        this->fail();
      } else {
        do {
          ++this->brightness_index_;
        } while (this->brightness_index_ <= this->count_ &&
                 !(this->sent_brightness_mask_ & (1U << this->brightness_index_)));
        if (this->brightness_index_ > this->count_)
          this->step_ = Step::VERIFY_GROUP_BRIGHTNESS;
      }
    } else if (step == Step::READ_BRIGHTNESS || step == Step::VERIFY_BRIGHTNESS) {
      if (data[0] != 0xAA || data[1] != 0x60 || data[2] != 3)
        return false;
      for (size_t i = 0; i <= this->count_; ++i) {
        if (data[3 + i] > 100)
          return false;
      }
      if (!this->group_brightness_known_ ||
          !std::equal(data + 3, data + 4 + this->count_, this->group_levels_.begin())) {
        std::copy_n(data + 3, this->count_ + 1, this->group_levels_.begin());
        ++this->group_brightness_revision_;
      }
      this->group_brightness_known_ = true;
      if (step == Step::READ_BRIGHTNESS) {
        if (this->queued_operation_ == Operation::DISABLE || this->queued_operation_ == Operation::REMOVE) {
          this->finish_();
        } else if (this->palette_size_ != 0) {
          this->step_ = Step::WRITE_PALETTE;
        } else {
          this->brightness_ = {1, true, uint8_t(this->count_), this->members_, {}};
          std::copy_n(data + 3, this->count_ + 1, this->brightness_.levels.begin());
          this->brightness_storage_pending_ = true;  // Durable recovery before dimming any member.
          this->brightness_restoring_ = false;
          this->brightness_index_ = 0;
          this->step_ = Step::WRITE_BRIGHTNESS;
        }
      } else {
        bool matches = true;
        for (size_t i = 0; i <= this->count_; ++i)
          matches &= data[3 + i] == (this->brightness_restoring_ ? this->brightness_.levels[i] : 0);
        if (!matches) {
          this->fail();
        } else if (this->brightness_restoring_) {
          if (this->palette_size_ == 0 &&
              (this->operation_ == Operation::MUSIC || this->operation_ == Operation::ENABLE) &&
              this->queued_operation_ != Operation::DISABLE && this->queued_operation_ != Operation::REMOVE) {
            this->brightness_restoring_ = false;
            this->brightness_index_ = 0;
            this->step_ = Step::WRITE_BRIGHTNESS;
          } else {
            this->brightness_.valid = false;
            this->brightness_applied_ = false;
            this->brightness_storage_pending_ = true;
          }
        } else {
          this->brightness_applied_ = true;
          if (this->queued_operation_ == Operation::DISABLE || this->queued_operation_ == Operation::REMOVE) {
            this->finish_();
          } else {
            this->step_ = Step::WRITE_PALETTE;
          }
        }
      }
    } else if (step == Step::WRITE_BRIGHTNESS) {
      if (data[0] != 0x33 || data[1] != 0x60 || data[2] != 3)
        return false;
      if (data[3] != 0) {
        this->fail();
      } else if (++this->brightness_index_ > this->count_) {
        this->step_ = Step::VERIFY_BRIGHTNESS;
      } else {
        this->step_ = Step::WRITE_BRIGHTNESS;
      }
    } else if (step == Step::WRITE_PALETTE) {
      if (data[0] != 0xA3 || data[1] != 0x51)
        return false;
      if (data[2] != 0) {
        this->fail();
      } else if (this->queued_operation_ == Operation::DISABLE || this->queued_operation_ == Operation::REMOVE) {
        this->finish_();
      } else {
        this->palette_ready_ = this->palette_ == this->sent_palette_ && this->palette_size_ == this->sent_palette_size_;
        if (!this->palette_ready_) {
          this->prepare_palette_();
        } else {
          this->step_ = this->operation_ == Operation::ENABLE ? Step::ENABLE : Step::WRITE_MUSIC;
        }
      }
    } else if (step == Step::WRITE_MUSIC) {
      if (data[0] != 0x33 || data[1] != 0x60 || data[2] != 2)
        return false;
      // The H6076 acknowledges an applied sensitivity edit while paused with 1.
      // The complete native programme is still read back and compared below.
      const bool paused_sensitivity = this->sensitivity_only_operation_() && !this->music_enabled_target_;
      const bool accepted = data[3] == 0 || (paused_sensitivity && data[3] == 1);
      if (!accepted) {
        this->fail();
      } else {
        this->step_ = Step::VERIFY_MUSIC;
      }
    } else if (step == Step::READ_MUSIC || step == Step::VERIFY_MUSIC) {
      if (data[0] != 0xAA || data[1] != 0x60 || data[2] != 2 || data[3] < 1 || data[3] > 3 || data[7] > 100)
        return false;
      std::copy(data + 3, data + 8, this->music_.begin());
      this->music_known_ =
          this->music_[2] == 0 && ((this->music_[0] == 1 && this->music_[1] < DREAMVIEW_LIGHTSHOW_COUNT) ||
                                   (this->music_[0] == 2 && this->music_[1] >= DREAMVIEW_CARNIVAL_FIRST &&
                                    this->music_[1] < DREAMVIEW_CARNIVAL_FIRST + DREAMVIEW_CARNIVAL_COUNT));
      if (step == Step::VERIFY_MUSIC) {
        if (this->music_ != this->music_target_) {
          this->fail();
        } else {
          this->step_ = Step::VERIFY_MUSIC_ENABLED;
        }
      } else if (this->operation_ == Operation::MUSIC &&
                 (this->queued_operation_ == Operation::NONE || this->queued_operation_ == Operation::MUSIC)) {
        if (!this->music_known_ && !this->music_effect_change_target_) {
          // A variant/palette update must not invent a selector for an unknown native mode.
          this->fail();
        } else {
          this->music_target_ = this->music_;
          if (this->music_effect_change_target_) {
            const bool carnival = this->music_effect_target_ >= DREAMVIEW_LIGHTSHOW_COUNT;
            this->music_target_[0] = carnival ? 2 : 1;
            this->music_target_[1] =
                carnival ? this->music_effect_target_ - DREAMVIEW_LIGHTSHOW_COUNT + DREAMVIEW_CARNIVAL_FIRST
                         : this->music_effect_target_;
            this->music_target_[2] = 0;
          }
          if (this->music_variant_change_target_)
            this->music_target_[3] = this->music_variant_target_;
          if (this->music_sensitivity_change_target_)
            this->music_target_[4] = this->music_sensitivity_target_;
          if (!this->music_effect_change_target_ &&
              ((this->music_sensitivity_change_target_ && !this->music_variant_change_target_) ||
               (this->music_variant_change_target_ && !this->palette_edit_pending_))) {
            this->step_ = Step::WRITE_MUSIC;
          } else {
            this->prepare_palette_();
          }
        }
      } else {
        this->finish_palette_operation_();
      }
    } else if (step == Step::UPLOAD) {
      if (data[0] != 0xA3 || data[1] != 0x60)
        return false;
      if (data[2] != 0) {
        this->fail();
      } else {
        this->step_ = Step::READ_CONFIG;
      }
    } else if (step == Step::DISABLE || step == Step::ENABLE || step == Step::REMOVE) {
      if (data[0] != 0x33 || data[1] != 0x60 || data[2] != (step == Step::REMOVE ? 7 : 1))
        return false;
      if (data[3] != 0) {
        this->fail();
      } else {
        this->step_ = step == Step::REMOVE   ? Step::VERIFY_REMOVED
                      : step == Step::ENABLE ? Step::VERIFY_ENABLED
                                             : Step::VERIFY_DISABLED;
      }
    } else {
      const uint8_t sub =
          (step == Step::READ_CONFIG || step == Step::READ_STORED_CONFIG)                                     ? 6
          : (step == Step::READ_MEMBERS || step == Step::VERIFY_REMOVED || step == Step::VERIFY_DISCONNECTED) ? 5
                                                                                                              : 1;
      if (data[0] != 0xAA || data[1] != 0x60 || data[2] != sub)
        return false;
      if (sub == 6) {
        if (step == Step::READ_STORED_CONFIG) {
          if (data[3] > 1)
            return false;
          // The flag proves that a group exists, but does not identify members.
          // An app-managed profile explicitly mirrors the native slot order.
          this->group_uploaded_ = data[3] == 1;
          if (this->startup_pending_ && this->group_uploaded_ && this->enabled_ && this->palette_size_ != 0 &&
              !this->brightness_.valid && this->startup_palette_captured_ &&
              this->startup_palette_generation_ == this->palette_generation_) {
            // The FR keeps its output, palette and programme through an ESP
            // restart. A matching receipt is not permission to replay them.
            this->palette_ready_ = true;
            this->palette_edit_pending_ = false;
          }
          this->step_ = Step::READ_MEMBERS;
        } else if (data[3] != 1) {
          this->fail();
        } else {
          // Configuration flag plus the matching upload ACK, never a member count.
          this->group_uploaded_ = true;
          this->store_(DreamViewStoredState::GROUP_APPLIED);
          this->finish_();
        }
      } else if (sub == 5) {
        for (size_t i = 0; i < 5; ++i) {
          if (data[3 + i] > 2)
            return false;
        }
        std::copy(data + 3, data + 8, this->connections_.begin());
        this->members_known_ = true;
        if (step == Step::VERIFY_DISCONNECTED) {
          // The enable flag can clear before peers leave synchronization. Keep
          // local modes blocked until every native slot has disconnected.
          if (this->members_connected_())
            return false;
          if (this->brightness_.valid) {
            this->restore_brightness_(Step::IDLE);
          } else {
            this->finish_();
          }
        } else if (step == Step::VERIFY_REMOVED) {
          if (std::any_of(this->connections_.begin(), this->connections_.end(), [](uint8_t v) { return v != 0; })) {
            return false;  // Let the existing bounded query retry wait for disconnection.
          } else {
            this->group_uploaded_ = false;
            if (this->operation_ == Operation::CREATE) {
              this->step_ = Step::UPLOAD;
            } else {
              this->removed_ = true;
              this->store_(DreamViewStoredState::GROUP_REMOVED);
              this->finish_();
            }
          }
        } else {
          if (this->connected()) {
            this->waiting_for_members_ = false;
            this->error_ = false;
          }
          if (this->sensitivity_only_operation_()) {
            this->finish_();
          } else if (this->music_tracking_ &&
                     (this->operation_ == Operation::NONE || this->operation_ == Operation::ENABLE)) {
            this->step_ = Step::READ_MUSIC;
          } else {
            this->finish_palette_operation_();
          }
        }
      } else {
        if (data[3] > 1 || data[4] > 1)
          return false;
        if (this->enabled_ != (data[3] != 0))
          this->members_known_ = false;
        this->enabled_ = data[3] != 0;
        this->enabled_known_ = true;
        this->last_read_ = now;
        if (step == Step::VERIFY_DISABLED) {
          if (this->enabled_) {
            this->fail();
          } else {
            this->waiting_for_members_ = false;
            this->step_ = (this->operation_ == Operation::CREATE || this->operation_ == Operation::REMOVE)
                              ? Step::REMOVE
                              : Step::VERIFY_DISCONNECTED;
            if (this->brightness_.valid && this->step_ == Step::REMOVE)
              this->restore_brightness_(this->step_);
          }
        } else if ((step == Step::VERIFY_ENABLED && (!this->enabled_ || data[4] != 0)) ||
                   (step == Step::VERIFY_MUSIC_ENABLED &&
                    (this->enabled_ != this->music_enabled_target_ || data[4] != 0))) {
          this->fail();
        } else {
          const bool read_app_group = !this->manage_group_ && step == Step::READ_ENABLED;
          const bool read_stored_group = this->startup_pending_ && this->stored_matches_ &&
                                         this->stored_.state == DreamViewStoredState::GROUP_APPLIED;
          this->step_ = read_app_group || read_stored_group ? Step::READ_STORED_CONFIG : Step::READ_MEMBERS;
        }
      }
    }
    this->sent_step_ = Step::IDLE;
    return true;
  }
  void fail() {
    const auto queued = this->queued_operation_;
    const bool keep_stop = queued == Operation::DISABLE || queued == Operation::REMOVE;
    if (this->operation_ == Operation::CREATE || this->operation_ == Operation::REMOVE)
      this->group_uploaded_ = false;
    this->enabled_known_ = this->members_known_ = false;
    this->music_known_ = false;
    this->queued_music_effect_change_ = this->queued_music_variant_change_ = this->queued_music_sensitivity_change_ =
        false;
    this->group_brightness_pending_ = this->group_brightness_known_ = false;
    this->brightness_mode_known_ = this->brightness_mode_pending_ = false;
    this->startup_pending_ = this->storage_pending_ = this->brightness_storage_pending_ = false;
    this->brightness_applied_ = false;
    this->waiting_for_members_ = false;
    this->queued_operation_ = Operation::NONE;
    this->error_ = true;
    this->palette_ready_ = false;
    this->command_failed_ = true;
    this->finish_();
    if (keep_stop)
      this->queued_operation_ = queued;
  }

 protected:
  static bool interrupts_group_control(Operation op) {
    return op == Operation::CREATE || op == Operation::DISABLE || op == Operation::REMOVE;
  }
  bool accepts_control_(bool power_paused) const {
    return this->brightness_control_available(power_paused) && !this->startup_pending_ &&
           !interrupts_group_control(this->operation_) && !interrupts_group_control(this->queued_operation_);
  }
  bool members_connected_() const {
    return std::any_of(this->connections_.begin(), this->connections_.end(),
                       [](uint8_t status) { return status == 2; });
  }
  void prepare_palette_() {
    if (this->palette_size_ != 0 || this->brightness_applied_) {
      this->step_ = Step::WRITE_PALETTE;
    } else if (!this->brightness_.valid) {
      this->step_ = Step::READ_BRIGHTNESS;
    } else {
      this->brightness_restoring_ = false;
      this->brightness_index_ = 0;
      this->step_ = Step::WRITE_BRIGHTNESS;
    }
  }
  void restore_brightness_(Step next) {
    this->after_brightness_restore_ = next;
    this->brightness_restoring_ = true;
    this->brightness_index_ = 0;
    this->step_ = Step::WRITE_BRIGHTNESS;
  }
  bool sensitivity_only_operation_() const {
    return this->operation_ == Operation::MUSIC && this->music_sensitivity_change_target_ &&
           !this->music_effect_change_target_ && !this->music_variant_change_target_;
  }
  void finish_palette_operation_() {
    if (this->palette_ready_ && (this->operation_ == Operation::MUSIC || this->operation_ == Operation::ENABLE)) {
      this->palette_edit_pending_ = false;
      if (this->brightness_.valid && this->palette_size_ != 0) {
        this->restore_brightness_(Step::IDLE);
        return;
      }
    }
    if (this->operation_ == Operation::NONE && this->group_brightness_tracking_) {
      this->step_ = Step::READ_GROUP_BRIGHTNESS;
    } else {
      this->finish_();
    }
  }
  void store_(DreamViewStoredState state) {
    this->stored_ = {1, state, uint8_t(this->count_), this->members_};
    this->storage_pending_ = true;
  }
  void finish_() {
    if (this->automatic_configuration_) {
      this->restore_power_ = this->automatic_write_sent_;
      this->automatic_configuration_ = this->automatic_write_sent_ = false;
    }
    this->step_ = this->sent_step_ = Step::IDLE;
    this->operation_ = Operation::NONE;
  }
  std::array<uint8_t, 6> group_levels_{}, previous_saved_levels_{}, requested_group_levels_{}, sent_group_levels_{};
  uint32_t group_brightness_revision_{0};
  uint8_t group_brightness_pending_{0}, sent_brightness_mask_{0};
  bool group_brightness_tracking_{false}, group_brightness_known_{false};
  bool group_saved_update_{false};
  bool brightness_mode_tracking_{false}, brightness_mode_known_{false}, same_brightness_{true};
  bool brightness_mode_pending_{false}, requested_same_brightness_{true}, sent_same_brightness_{true};
  uint32_t brightness_mode_revision_{0};
  Palette palette_{RAINBOW}, sent_palette_{};
  uint8_t palette_size_{7}, sent_palette_size_{0};
  bool palette_ready_{false}, palette_edit_pending_{false};
  uint32_t palette_generation_{0}, startup_palette_generation_{0};
  bool startup_palette_captured_{false};
  DreamViewStoredGroup stored_{};
  DreamViewStoredBrightness brightness_{};
  bool brightness_storage_pending_{false}, brightness_applied_{false}, brightness_restoring_{false};
  uint8_t brightness_index_{0};
  Step after_brightness_restore_{Step::IDLE};
  std::array<uint8_t, 5> music_{}, music_target_{};
  bool music_tracking_{false}, music_known_{false};
  uint8_t music_effect_target_{0}, queued_music_effect_{0};
  uint8_t music_variant_target_{0}, queued_music_variant_{0};
  uint8_t music_sensitivity_target_{0}, queued_music_sensitivity_{0};
  bool music_sensitivity_change_target_{false}, queued_music_sensitivity_change_{false};
  bool music_enabled_target_{false};
  bool music_effect_change_target_{false}, queued_music_effect_change_{false};
  bool music_variant_change_target_{false}, queued_music_variant_change_{false};
  DreamViewMembers members_{};
  bool manage_group_{true}, stored_matches_{false}, startup_pending_{false}, storage_pending_{false};
  bool automatic_configuration_{false}, automatic_write_sent_{false}, restore_power_{false};
  std::array<uint8_t, 5> connections_{};
  size_t count_{0};
  Operation operation_{Operation::NONE}, queued_operation_{Operation::NONE};
  Step step_{Step::IDLE}, sent_step_{Step::IDLE};
  bool tracking_{false}, enabled_known_{false}, enabled_{false}, members_known_{false};
  bool group_uploaded_{false}, removed_{false}, error_{false}, waiting_for_members_{false};
  bool command_failed_{false};
  uint32_t last_read_{0}, last_poll_{0}, started_at_{0};
};

}  // namespace esphome::govee_h6076::protocol
#endif
