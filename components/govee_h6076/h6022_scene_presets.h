#pragma once

#ifdef USE_H6022_SCENE_PRESETS
#include <algorithm>
#include <array>
#include <vector>

#include "esphome/components/button/button.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "h6022_program_select.h"

namespace esphome::govee_h6076 {

class H6022ScenePresets;

class H6022ScenePresetSelect final : public select::Select {
 public:
  void bind(H6022ScenePresets *presets, uint8_t slot) {
    this->presets_ = presets;
    this->slot_ = slot;
  }
  void invalidate() {
    if (this->has_state()) {
      this->set_has_state(false);
#ifdef USE_CONTROLLER_REGISTRY
      ControllerRegistry::notify_select_update(this);
#endif
    }
  }

 protected:
  void control(size_t index) override;
  H6022ScenePresets *presets_{nullptr};
  uint8_t slot_{0};
};

class H6022ScenePresetRefresh final : public button::Button {
 public:
  void bind(H6022ScenePresets *presets) { this->presets_ = presets; }

 protected:
  void press_action() override;
  H6022ScenePresets *presets_{nullptr};
};

class H6022ScenePresets {
 public:
  static constexpr uint8_t SLOT_COUNT = 6;

  void set_program(H6022ProgramSelect *program) { this->program_ = program; }
  void set_status(text_sensor::TextSensor *status) { this->status_ = status; }
  void set_scene_codes(const std::vector<uint16_t> &codes) { this->scene_codes_ = codes; }
  void bind(uint8_t index, H6022ScenePresetSelect *entity) {
    this->entities_[index] = entity;
    entity->bind(this, index + 1);
  }
  bool enabled() const { return this->status_ != nullptr; }

  bool request_refresh() {
    if (this->step_ != Step::IDLE)
      return this->reject_("Szenenliste wird bereits bearbeitet");
    this->begin_read_(AfterRead::REFRESH);
    return true;
  }

  bool replace_option(uint8_t slot, size_t index) {
    if (index >= this->scene_codes_.size())
      return this->reject_("Bitte eine unterstützte Szene auswählen");
    return this->replace(slot, this->scene_codes_[index]);
  }

  bool replace(int slot, int code) {
    if (this->step_ != Step::IDLE)
      return this->reject_("Szenenliste wird bereits bearbeitet");
    if (slot < 1 || slot > SLOT_COUNT || code <= 0 || code >= 0xFFFF || !this->supported_(uint16_t(code)))
      return this->reject_("Dieser Platz oder diese Szene wird nicht unterstützt");
    if (!this->known_)
      return this->reject_("Szenenliste zuerst vom Gerät lesen");
    this->slot_ = slot - 1;
    this->replacement_ = code;
    this->original_ = this->actual_;
    this->begin_read_(AfterRead::BEFORE_WRITE);
    return true;
  }

  bool receive(const uint8_t *data, size_t length) {
    if (!this->waiting_ || length % 20 != 0)
      return false;
    for (size_t offset = 0; offset < length; offset += 20) {
      const auto *record = data + offset;
      const uint8_t opcode = this->step_ == Step::COUNT ? 0x72 : 0x74;
      if (record[0] != 0xAA || record[1] != opcode || (opcode == 0x74 && record[2] != this->page_))
        continue;
      uint8_t checksum = 0;
      for (size_t i = 0; i < 20; ++i)
        checksum ^= record[i];
      if (checksum != 0)
        continue;

      this->waiting_ = false;
      if (this->step_ == Step::COUNT) {
        if (record[3] > this->reading_.codes.size()) {
          this->read_failed_("Zu viele gespeicherte Szenen für die Abfrage");
          return true;
        }
        this->reading_.count = record[3];
        if (this->reading_.count == 0) {
          this->finish_read_();
        } else {
          this->page_ = 1;
          this->step_ = Step::PAGE;
        }
      } else {
        const size_t first = (this->page_ - 1) * 4;
        for (size_t index = first; index < std::min<size_t>(first + 4, this->reading_.count); ++index) {
          const auto *entry = record + 3 + 4 * (index - first);
          this->reading_.codes[index] = uint16_t(entry[0]) | uint16_t(entry[1]) << 8;
        }
        if (first + 4 >= this->reading_.count) {
          this->finish_read_();
        } else {
          ++this->page_;
        }
      }
      return true;
    }
    return false;
  }

  template<typename Sink> bool service(uint32_t now, bool connected, bool locked, bool controller_busy, Sink &&send) {
    if (!connected) {
      if (this->step_ != Step::IDLE || this->known_)
        this->read_failed_("Verbindung zum Lampencontroller fehlt");
      this->was_connected_ = false;
      return false;
    }
    if (!this->was_connected_ && this->step_ == Step::IDLE)
      this->request_refresh();
    this->was_connected_ = true;
    if (this->step_ == Step::IDLE)
      return false;
    if (this->waiting_) {
      if (now - this->sent_at_ < protocol::ACK_TIMEOUT_MS)
        return true;
      this->read_failed_(this->changed_ ? "Änderung am Gerät nicht bestätigt" : "Szenenliste antwortet nicht");
      return false;
    }
    if (this->step_ == Step::SETTLE) {
      if (now - this->sent_at_ < 200)
        return true;
      this->begin_read_(this->after_read_);
    }
    if (controller_busy)
      return false;
    if (this->step_ == Step::COUNT || this->step_ == Step::PAGE) {
      const auto packet =
          protocol::control_packet(this->step_ == Step::COUNT ? std::array<uint8_t, 20>{0xAA, 0x72}
                                                              : std::array<uint8_t, 20>{0xAA, 0x74, this->page_});
      this->waiting_ = true;
      this->sent_at_ = now;
      send(packet.bytes.data(), packet.size);
      return true;
    }
    if (locked) {
      this->finish_(this->changed_ ? "DreamView aktiv. Szenenliste nur teilweise geändert"
                                   : "DreamView sperrt Änderungen an den Szenentasten");
      return false;
    }

    if (this->step_ == Step::ADD) {
      if (!this->send_add_(this->write_code_, send)) {
        this->finish_("Szenendaten fehlen. Szenenliste prüfen");
        return false;
      }
    } else {
      std::array<uint8_t, 20> record{0x33};
      if (this->step_ == Step::REMOVE) {
        record[1] = 0x77;
        record[2] = uint8_t(this->write_code_);
        record[3] = uint8_t(this->write_code_ >> 8);
      } else {
        record[1] = 0x78;
        record[2] = this->order_.count;
        for (size_t i = 0; i < this->order_.count; ++i) {
          record[3 + 2 * i] = uint8_t(this->order_.codes[i]);
          record[4 + 2 * i] = uint8_t(this->order_.codes[i] >> 8);
        }
      }
      const auto packet = protocol::control_packet(record);
      send(packet.bytes.data(), packet.size);
    }
    this->changed_ = true;
    this->sent_at_ = now;
    this->step_ = Step::SETTLE;
    return true;
  }

 protected:
  static constexpr size_t MAX_MATRIX_BYTES = 384;
  enum class Step : uint8_t { IDLE, COUNT, PAGE, REMOVE, ADD, ORDER, SETTLE };
  enum class AfterRead : uint8_t { REFRESH, BEFORE_WRITE, REMOVED, ADDED, ORDERED, RESTORED, ORDER_RESTORED };

  struct SceneList {
    std::array<uint16_t, 8> codes{};
    uint8_t count{0};

    bool operator==(const SceneList &other) const { return this->count == other.count && this->codes == other.codes; }
    bool contains(uint16_t code) const {
      return std::find(this->codes.begin(), this->codes.begin() + this->count, code) !=
             this->codes.begin() + this->count;
    }
    bool complete() const {
      for (size_t index = 0; index < this->count; ++index) {
        if (this->codes[index] == 0 || std::find(this->codes.begin(), this->codes.begin() + index,
                                                 this->codes[index]) != this->codes.begin() + index)
          return false;
      }
      return true;
    }
  };

  bool supported_(uint16_t code) const {
    if (this->program_ == nullptr ||
        std::find(this->scene_codes_.begin(), this->scene_codes_.end(), code) == this->scene_codes_.end())
      return false;
    if (code <= 0xFF)
      return true;
    const auto matrix = this->program_->matrix_parameter(code);
    return matrix.size != 0 && matrix.size <= MAX_MATRIX_BYTES;
  }
  void report_(const char *message) {
    if (this->status_ != nullptr)
      this->status_->publish_state(message);
  }
  bool reject_(const char *message) {
    this->report_(message);
    return false;
  }
  void finish_(const char *message) {
    this->step_ = Step::IDLE;
    this->waiting_ = this->changed_ = false;
    this->report_(message);
  }
  void read_failed_(const char *message) {
    this->known_ = false;
    for (auto *entity : this->entities_) {
      if (entity != nullptr)
        entity->invalidate();
    }
    this->finish_(message);
  }
  void begin_read_(AfterRead after_read) {
    this->reading_ = {};
    this->step_ = Step::COUNT;
    this->after_read_ = after_read;
  }

  void schedule_(Step step, AfterRead after_read, uint16_t code = 0) {
    this->step_ = step;
    this->after_read_ = after_read;
    this->write_code_ = code;
  }

  void publish_actual_() {
    for (size_t i = 0; i < this->entities_.size(); ++i) {
      auto *entity = this->entities_[i];
      if (entity == nullptr)
        continue;
      const auto code = this->actual_.codes[i];
      const auto found = std::find(this->scene_codes_.begin(), this->scene_codes_.end(), code);
      const size_t index = code == 0                           ? this->scene_codes_.size()
                           : found == this->scene_codes_.end() ? this->scene_codes_.size() + 1
                                                               : found - this->scene_codes_.begin();
      if (!entity->has_state() || entity->active_index() != index)
        entity->publish_state(index);
    }
  }

  void finish_read_() {
    this->actual_ = this->reading_;
    this->known_ = true;
    this->publish_actual_();
    switch (this->after_read_) {
      case AfterRead::REFRESH: {
        char summary[80]{};
        std::snprintf(summary, sizeof(summary), "%u Szenen gespeichert (%04X %04X %04X %04X %04X %04X)",
                      unsigned(this->actual_.count), unsigned(this->actual_.codes[0]), unsigned(this->actual_.codes[1]),
                      unsigned(this->actual_.codes[2]), unsigned(this->actual_.codes[3]),
                      unsigned(this->actual_.codes[4]), unsigned(this->actual_.codes[5]));
        this->finish_(summary);
        break;
      }
      case AfterRead::BEFORE_WRITE:
        this->prepare_replace_();
        break;
      case AfterRead::REMOVED:
        if (this->actual_ == this->remaining_) {
          this->schedule_(Step::ADD, AfterRead::ADDED, this->replacement_);
        } else {
          this->finish_("Entfernen nicht bestätigt. Szenenliste prüfen");
        }
        break;
      case AfterRead::ADDED:
        if (this->actual_ == this->desired_) {
          this->finish_("Szenentaste gespeichert");
        } else if (this->actual_ == this->appended_(this->replacement_)) {
          this->order_ = this->desired_;
          this->schedule_(Step::ORDER, AfterRead::ORDERED);
        } else if (this->removed_ != 0 && this->actual_ == this->remaining_) {
          this->schedule_(Step::ADD, AfterRead::RESTORED, this->removed_);
        } else {
          this->finish_("Hinzufügen nicht bestätigt. Szenenliste prüfen");
        }
        break;
      case AfterRead::ORDERED:
        if (this->actual_ == this->desired_) {
          this->finish_("Szenentaste gespeichert");
        } else if (this->actual_ == this->appended_(this->replacement_)) {
          this->finish_("Szene hinzugefügt. Reihenfolge nicht bestätigt");
        } else {
          this->finish_("Szenenliste weicht nach dem Umordnen ab");
        }
        break;
      case AfterRead::RESTORED:
        if (this->actual_ == this->original_) {
          this->finish_("Änderung fehlgeschlagen. Ursprüngliche Szenenliste wiederhergestellt");
        } else if (this->actual_ == this->appended_(this->removed_)) {
          this->order_ = this->original_;
          this->schedule_(Step::ORDER, AfterRead::ORDER_RESTORED);
        } else {
          this->finish_("Wiederherstellung nicht bestätigt. Szenenliste prüfen");
        }
        break;
      case AfterRead::ORDER_RESTORED:
        if (this->actual_ == this->original_) {
          this->finish_("Änderung fehlgeschlagen. Ursprüngliche Szenenliste wiederhergestellt");
        } else if (this->actual_ == this->appended_(this->removed_)) {
          this->finish_("Szene wiederhergestellt. Ursprüngliche Reihenfolge nicht bestätigt");
        } else {
          this->finish_("Szenenliste weicht nach der Wiederherstellung ab");
        }
        break;
    }
  }

  void prepare_replace_() {
    if (!(this->actual_ == this->original_)) {
      this->finish_("Szenenliste wurde zwischenzeitlich geändert");
      return;
    }
    if (this->actual_.count > SLOT_COUNT || this->slot_ > this->actual_.count || !this->actual_.complete()) {
      this->finish_("Szenenliste kann in diesem Zustand nicht bearbeitet werden");
      return;
    }
    this->removed_ = this->actual_.codes[this->slot_];
    if (this->removed_ == this->replacement_) {
      this->finish_("Szenentaste ist bereits so belegt");
      return;
    }
    if (this->actual_.contains(this->replacement_)) {
      this->finish_("Die Szene belegt bereits eine andere Szenentaste");
      return;
    }
    if (this->removed_ != 0 && !this->supported_(this->removed_)) {
      this->finish_("Belegte Szenenvariante kann nicht sicher wiederhergestellt werden");
      return;
    }
    this->remaining_ = this->original_;
    this->desired_ = this->original_;
    this->desired_.codes[this->slot_] = this->replacement_;
    if (this->removed_ == 0) {
      ++this->desired_.count;
      this->schedule_(Step::ADD, AfterRead::ADDED, this->replacement_);
      return;
    }
    for (size_t index = this->slot_; index + 1 < this->remaining_.count; ++index)
      this->remaining_.codes[index] = this->remaining_.codes[index + 1];
    this->remaining_.codes[--this->remaining_.count] = 0;
    this->schedule_(Step::REMOVE, AfterRead::REMOVED, this->removed_);
  }

  SceneList appended_(uint16_t code) const {
    auto result = this->remaining_;
    result.codes[result.count++] = code;
    return result;
  }

  template<typename Sink> bool send_add_(uint16_t code, Sink &send) const {
    const auto matrix = this->program_->matrix_parameter(code);
    if ((code > 0xFF && matrix.size == 0) || matrix.size > MAX_MATRIX_BYTES)
      return false;
    const uint8_t entry[]{1,
                          0,
                          0x0B,
                          1,
                          uint8_t(code),
                          uint8_t(code >> 8),
                          0,
                          uint8_t(matrix.size ? 0 : 0xFF),
                          5,
                          uint8_t(matrix.size),
                          uint8_t(matrix.size >> 8)};
    const size_t size = matrix.size ? sizeof(entry) + matrix.size : 8;
    const size_t records = std::max<size_t>(2, (size + 16) / 17);
    const size_t payload_size = records * 20;
    std::array<uint8_t, ((MAX_MATRIX_BYTES + sizeof(entry) + 16) / 17) * 20 + 8> packet{};
    packet[0] = 0x55;
    packet[1] = 1;
    packet[2] = uint8_t(payload_size);
    packet[3] = uint8_t(payload_size >> 8);
    packet[6] = 0x83;
    for (size_t index = 0; index < records; ++index) {
      auto *record = packet.data() + 7 + 20 * index;
      record[0] = 0xA3;
      record[1] = index + 1 == records ? 0xFF : uint8_t(index);
      for (size_t byte = 0; byte < 17 && index * 17 + byte < size; ++byte) {
        const size_t offset = index * 17 + byte;
        record[2 + byte] = offset >= sizeof(entry) ? matrix[offset - sizeof(entry)]
                           : offset == 1           ? uint8_t(records)
                                                   : entry[offset];
      }
      for (size_t byte = 0; byte < 19; ++byte)
        record[19] ^= record[byte];
    }
    packet[7 + payload_size] = protocol::checksum(packet.data(), 7 + payload_size);
    send(packet.data(), payload_size + 8);
    return true;
  }

  H6022ProgramSelect *program_{nullptr};
  text_sensor::TextSensor *status_{nullptr};
  std::array<H6022ScenePresetSelect *, SLOT_COUNT> entities_{};
  std::vector<uint16_t> scene_codes_;
  SceneList actual_, reading_, original_, remaining_, desired_, order_;
  Step step_{Step::IDLE};
  AfterRead after_read_{AfterRead::REFRESH};
  uint32_t sent_at_{0};
  uint16_t replacement_{0}, removed_{0}, write_code_{0};
  uint8_t page_{0}, slot_{0};
  bool waiting_{false}, known_{false}, changed_{false}, was_connected_{false};
};

inline void H6022ScenePresetSelect::control(size_t index) { this->presets_->replace_option(this->slot_, index); }
inline void H6022ScenePresetRefresh::press_action() { this->presets_->request_refresh(); }

}  // namespace esphome::govee_h6076
#endif
