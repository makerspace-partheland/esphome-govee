#pragma once

#if defined(USE_NUMBER) && (defined(USE_GOVEE_DREAMVIEW_BRIGHTNESS) || defined(USE_GOVEE_DREAMVIEW_MUSIC))

#include <cstdint>

#include "esphome/components/number/number.h"
#ifdef USE_CONTROLLER_REGISTRY
#include "esphome/core/controller_registry.h"
#endif

namespace esphome::govee_h6076 {

class GoveeLight;

class DreamViewNumberBase : public number::Number {
 public:
  void set_parent(GoveeLight *parent) { this->parent_ = parent; }
  void publish_native_state(bool known, uint8_t value) {
    if (known) {
      if (!this->has_state() || this->state != value)
        this->publish_state(value);
    } else if (this->has_state()) {
      this->set_has_state(false);
#ifdef USE_CONTROLLER_REGISTRY
      ControllerRegistry::notify_number_update(this);
#endif
    }
  }

 protected:
  GoveeLight *parent_{nullptr};
};

#ifdef USE_GOVEE_DREAMVIEW_BRIGHTNESS
class GoveeDreamViewNumber final : public DreamViewNumberBase {
 public:
  void set_member_index(uint8_t index) { this->member_index_ = index; }

 protected:
  void control(float value) override;
  uint8_t member_index_{0};
};
#endif

#ifdef USE_GOVEE_DREAMVIEW_MUSIC
class GoveeDreamViewSensitivityNumber final : public DreamViewNumberBase {
 protected:
  void control(float value) override;
};
#endif

}  // namespace esphome::govee_h6076

#endif
