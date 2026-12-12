#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "esphome/components/light/light_state.h"
#include "esphome/components/uart/uart.h"
// Access the component's publication path without adding a production test API.
#define protected public
#include "govee_h6076/govee_h6076.h"
#undef protected

inline void run_dreamview_brightness_light_tests() {
  using namespace esphome;
  using namespace esphome::govee_h6076;
  const auto check = [](bool ok, const char *message) {
    if (!ok) {
      std::fprintf(stderr, "FAIL: %s\n", message);
      std::exit(1);
    }
  };
  GoveeLight parent;
  light::LightState lamp(&parent);
  lamp.set_save_enabled(false);
  lamp.set_default_transition_length(0);
  lamp.call();
  lamp.call();
  lamp.turn_on().set_rgb(1, 0.5f, 0.05f).set_brightness(0.14f).perform();
  auto &controller = parent.controller_;
  controller.begin(0);
  const uint8_t c1[]{0, 0, 1, 100, 0, 0, 0, 0, 36, 19, 2, 0, 0};
  controller.receive(0xC1, c1, sizeof(c1), 500);
  auto &group = controller.dreamview();
  parent.dreamview_enabled_ = true;
  group.startup_pending_ = true;
  group.enabled_known_ = false;
  // Restore callbacks can arrive after C1 but before the DreamView startup reads.
  lamp.turn_on().set_rgb(1, 0.5f, 0.05f).set_brightness(0.14f).perform();
  check(!controller.busy() && !parent.group_brightness_pending_,
        "a restore callback before native mode discovery must not queue a light write");
  group.startup_pending_ = false;
  group.enabled_known_ = group.enabled_ = true;
  group.group_brightness_known_ = false;
  // The master's own C1 gain is independent of the participants' shared gain.
  parent.publish_controller_state_(true);
  check(std::abs(lamp.remote_values.get_brightness() - 1.0f) < 0.001f,
        "the master's actual gain must not be replaced by a participant value");
  check(lamp.remote_values.is_on(), "waiting for brightness must retain the confirmed power update");
  group.group_brightness_known_ = true;
  group.group_levels_[0] = 3;
  parent.publish_controller_state_();
  check(std::abs(lamp.remote_values.get_brightness() - 1.0f) < 0.001f,
        "a changed participant shared gain alone must not fake the master's gain");
  group.group_levels_[1] = 80;
  parent.publish_controller_state_();
  check(std::abs(lamp.remote_values.get_brightness() - 1.0f) < 0.001f,
        "a participant's brightness must not replace the master's brightness");
  const uint8_t own_gain[]{0, 3};
  controller.receive(0xC2, own_gain, sizeof(own_gain), 501);
  parent.publish_controller_state_();
  check(std::abs(lamp.remote_values.get_brightness() - 0.03f) < 0.001f,
        "the native C2 acknowledgement must update the master's true gain");
  check(controller.state().brightness == 3 && controller.state().red == 36 && controller.state().green == 19,
        "state publication must not alter the local hardware shadow");
  group.tracking_ = true;
  group.group_brightness_revision_ = 1;
  parent.service_dreamview_brightness_();
  check(!controller.busy(), "the first native snapshot must not align or rewrite output");
  group.group_levels_[0] = 20;
  ++group.group_brightness_revision_;
  parent.service_dreamview_brightness_();
  check(controller.busy(), "a live shared App edit must also update the master's separate gain");
  protocol::Packet emitted;
  controller.tick(502, [&](const protocol::Packet &packet) { emitted = packet; });
  check(emitted.size == 9 && emitted.bytes[6] == 0x87 && emitted.bytes[7] == 20,
        "shared App feedback must use the native master brightness command only");
  const uint8_t own_twenty[]{0, 20};
  controller.receive(0xC2, own_twenty, sizeof(own_twenty), 503);
  parent.service_dreamview_brightness_();
  check(!controller.busy(), "a confirmed gain must not create a feedback loop");
  group.enable_brightness_mode_control();
  group.brightness_mode_known_ = true;
  group.same_brightness_ = false;
  ++group.brightness_mode_revision_;
  group.group_levels_[0] = 30;
  ++group.group_brightness_revision_;
  parent.service_dreamview_brightness_();
  check(!controller.busy() && controller.state().brightness == 20,
        "individual mode must not copy participant gain into the master");
  group.same_brightness_ = true;
  ++group.brightness_mode_revision_;
  parent.service_dreamview_brightness_();
  controller.tick(504, [&](const protocol::Packet &packet) { emitted = packet; });
  check(emitted.size == 9 && emitted.bytes[6] == 0x87 && emitted.bytes[7] == 30,
        "returning to shared mode adopts its confirmed native gain");
  const uint8_t own_thirty[]{0, 30};
  controller.receive(0xC2, own_thirty, sizeof(own_thirty), 505);
  parent.publish_controller_state_();
  group.group_levels_[0] = 0;
  ++group.group_brightness_revision_;
  parent.service_dreamview_brightness_();
  check(!controller.busy() && controller.state().brightness == 30,
        "an unqualified zero shared register must not switch the master off");
  group.group_levels_[0] = 30;
  ++group.group_brightness_revision_;
  parent.service_dreamview_brightness_();
  lamp.turn_on().set_brightness(0.4f).perform();
  check(parent.group_brightness_pending_ && parent.pending_group_brightness_ == 40 &&
            controller.requested_brightness() == 40,
        "a shared main-light edit must request both master and participant gains");
  parent.group_brightness_pending_ = false;
  group.same_brightness_ = false;
  lamp.turn_on().set_brightness(0.15f).perform();
  check(!parent.group_brightness_pending_ && controller.requested_brightness() == 15,
        "an individual main-light edit must only request the master's local gain");
  controller.tick(506, [&](const protocol::Packet &packet) { emitted = packet; });
  check(emitted.size == 9 && emitted.bytes[6] == 0x87 && emitted.bytes[7] == 15,
        "brightness-only edits must not send a color, programme or group-disable command");
  GoveeLight white_parent;
  light::LightState white_state(&white_parent);
  white_state.set_save_enabled(false);
  white_state.set_default_transition_length(0);
  white_state.call();
  white_state.call();
  white_parent.set_dreamview_enabled(true);
  auto &white_group = white_parent.controller_.dreamview();
  white_group.enabled_known_ = white_group.enabled_ = white_group.brightness_mode_known_ = true;
  white_parent.initial_native_state_published_ = true;
  const uint8_t white_status[]{0, 0, 1, 100, 0, 0, 0, 0, 0, 0, 0, 0x08, 0x98};
  white_parent.controller_.receive(0xC1, white_status, sizeof(white_status), 500);
  white_state.turn_on().set_color_mode(light::ColorMode::WHITE).set_white(0.5f).set_brightness(0.4f).perform();
  check(white_parent.controller_.requested_brightness() == 20 && white_parent.group_brightness_pending_ &&
            white_parent.pending_group_brightness_ == 20,
        "white channel intensity must be included in both shared brightness targets");
  std::puts("Real ESPHome LightState DreamView brightness publication passed");
  std::exit(0);
}
