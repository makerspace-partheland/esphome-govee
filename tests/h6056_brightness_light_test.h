#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <vector>

#include "esphome/components/light/light_state.h"
#include "esphome/components/uart/uart.h"
// Use the same UART sender as loop(), without first publishing a pending FR status.
#define protected public
#include "govee_h6076/govee_h6076.h"
#undef protected

class H6056TestUart : public esphome::uart::UARTComponent {
 public:
  void write_array(const uint8_t *data, size_t size) override { this->writes.emplace_back(data, data + size); }
  bool peek_byte(uint8_t *data) override {
    if (this->incoming.empty())
      return false;
    *data = this->incoming.front();
    return true;
  }
  bool read_array(uint8_t *data, size_t size) override {
    if (this->incoming.size() < size)
      return false;
    for (size_t index = 0; index < size; ++index) {
      data[index] = this->incoming.front();
      this->incoming.pop_front();
    }
    return true;
  }
  size_t available() override { return this->incoming.size(); }
  void check_logger_conflict() override {}
  esphome::uart::UARTFlushResult flush() override { return esphome::uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS; }
  void receive(const esphome::govee_h6076::protocol::Packet &packet) {
    this->incoming.insert(this->incoming.end(), packet.bytes.begin(), packet.bytes.begin() + packet.size);
  }
  std::vector<std::vector<uint8_t>> writes;

 private:
  std::deque<uint8_t> incoming;
};

template<typename Check> void run_h6056_segment_write_tests(const Check &check) {
  using namespace esphome;
  using namespace esphome::govee_h6076;
  BarControls bars;
  BarSegment segment;
  light::LightState state(&segment);
  state.set_save_enabled(false);
  state.set_default_transition_length(0);
  bars.bind_segment(0, &segment);
  segment.setup_state(&state);
  const auto report = [&bars](bar_protocol::Frame data) {
    for (size_t i = 0; i + 1 < data.size(); ++i)
      data.back() ^= data[i];
    bars.receive(0x63, data.data(), data.size());
  };
  const auto read_segment = [&report](uint8_t brightness, uint8_t red, uint8_t green, uint8_t blue) {
    report({0xAA, 0xA5, 1, brightness, red, green, blue});
  };
  report({0xAA, 0x33, 0x11});
  read_segment(27, 1, 25, 63);

  uint32_t now = 0;
  const auto next = [&bars, &now]() {
    protocol::Packet packet;
    bars.next(now, true, packet);
    now += 180;
    return packet;
  };
  const auto expect = [&next, &check](uint8_t group, uint8_t action, uint8_t value, const char *message) {
    const auto packet = next();
    check(packet.size != 0 && packet.bytes[6] == 0x83 && packet.bytes[8] == group &&
              ((group == 0x05 && packet.bytes[10] == action && packet.bytes[11] == value) ||
               (group == 0xA5 && packet.bytes[9] == value)),
          message);
  };
  const auto expect_idle_or_query = [&next, &check](const char *message) {
    const auto packet = next();
    check(packet.size == 0 || packet.bytes[7] == 0xAA, message);
  };

  bars.request_segment(0, {55, 4, 33, 72});
  expect(0x05, 1, 55, "send the first segment color command");
  expect(0x05, 2, 72, "send the first segment brightness command");
  expect(0xA5, 0, 1, "request native feedback for the first segment");
  read_segment(72, 1, 25, 63);
  expect(0x05, 1, 55, "repeat only the color that the device failed to apply");
  expect(0xA5, 0, 1, "verify the color retry without resending confirmed brightness");
  read_segment(72, 55, 4, 33);
  expect_idle_or_query("a confirmed write must not run again");

  bars.request_segment(0, {86, 42, 12, 33});
  expect(0x05, 1, 86, "send the next requested color");
  expect(0x05, 2, 33, "send the next requested brightness");
  expect(0xA5, 0, 1, "request feedback for the next change");
  bars.request_segment(0, {92, 22, 14, 48});
  read_segment(33, 86, 42, 12);
  expect(0x05, 1, 92, "send the newest color after the prior readback");
  expect(0x05, 2, 48, "send the newest brightness after the prior readback");
  expect(0xA5, 0, 1, "check the newest change");
  read_segment(48, 70, 140, 100);
  expect_idle_or_query("respect an independent native color change");

  bars.request_segment(0, {102, 30, 9, 61});
  expect(0x05, 1, 102, "send the color the device repeatedly ignores");
  expect(0x05, 2, 61, "send brightness with the ignored color");
  expect(0xA5, 0, 1, "read back the initially ignored color");
  read_segment(61, 70, 140, 100);
  expect(0x05, 1, 102, "retry the ignored color exactly once");
  expect(0xA5, 0, 1, "read back the ignored color after retry");
  read_segment(61, 70, 140, 100);
  expect_idle_or_query("give up after one unsuccessful retry");
  check(std::abs(state.remote_values.get_brightness() - 0.61f) < 0.001f && state.remote_values.get_green() > 0.999f,
        "the segment entity must publish the actual native values after a failed write");

  bars.request_segment(0, {120, 90, 70, 24});
  expect(0x05, 1, 120, "send color before the device reports two native changes");
  expect(0x05, 2, 24, "send brightness before the device reports two native changes");
  expect(0xA5, 0, 1, "read back the change before the app updates the color");
  read_segment(24, 70, 140, 100);
  read_segment(24, 40, 65, 124);
  expect_idle_or_query("cancel a queued retry when a newer native color arrives");

  bars.request_segment(0, {220, 80, 11, 71});
  expect(0x05, 1, 220, "send the color before the report goes missing");
  expect(0x05, 2, 71, "send the brightness before the report goes missing");
  expect(0xA5, 0, 1, "request the report that will go missing");
  expect_idle_or_query("do not write again while waiting for feedback");
  now += 500;
  expect_idle_or_query("do not repeat the write without a valid report after timeout");
}

inline void check_h6056_music_status(const auto &check) {
  using namespace esphome;
  using namespace esphome::govee_h6076;
  H6056TestUart uart;
  GoveeLight parent;
  binary_sensor::BinarySensor local_music;
  parent.set_h6056();
  parent.set_local_music_sensor(&local_music);
  parent.set_uart_parent(&uart);
  parent.setup();

  const auto report = [&](uint8_t command, const auto &payload) {
    uart.receive(protocol::encode(command, payload.data(), payload.size()));
    parent.loop();
  };
  // Live H6056 C1 header bytes, with the unused tail zero-filled.
  const std::array<uint8_t, 213> color_status{0, 0, 1, 100, 0, 0, 0, 5, 0, 255, 0, 0, 0};
  const std::array<uint8_t, 153> music_status{0, 0, 1, 100, 0, 0, 0, 4, 0, 255, 0, 0, 0};
  check(!local_music.has_state(), "the music sensor is unknown before the first FR mode report");
  report(0xC1, color_status);
  check(local_music.has_state() && !local_music.state, "static RGB must report local music inactive");
  uart.writes.clear();
  report(0xC1, music_status);
  check(local_music.state && uart.writes.empty(), "observing native music must not send an effect command");
  report(0xC2, std::array<uint8_t, 2>{0, 100});
  check(local_music.state, "a partial gain status must not clear native music");

  const uint32_t now = App.get_loop_component_start_time();
  const protocol::FrAddress own{0x10, 1, 2, 3, 4, 5}, master{0x20, 1, 2, 3, 4, 5};
  const std::array<protocol::FrAddress, 5> members{own};
  protocol::DreamViewStatusAuth auth;
  auth.set_key({1});  // Synthetic group key.
  protocol::DreamViewStatusMaster sender;
  parent.participant_.set_address(own);
  uint8_t generation = 0;
  const auto update = [&](uint8_t flags) {
    auto offer = sender.offer(auth, master, {++generation}, flags, members, 1, now);
    auto query =
        parent.participant_.request(auth, offer.bytes.data(), offer.size, now, [&](protocol::DreamViewNonce &nonce) {
          nonce = {++generation};
          return true;
        });
    auto reply = sender.answer(auth, query.bytes.data(), query.size, now);
    return parent.participant_.confirm(auth, reply.bytes.data(), reply.size, now);
  };
  check(update(3), "the DreamView test receipt must be valid");
  parent.loop();
  check(local_music.has_state() && !local_music.state, "DreamView participants must not report active local music");
  check(update(0), "the DreamView release receipt must be valid");

  auto scene_status = music_status;
  scene_status[7] = 1;
  report(0xC1, scene_status);
  check(local_music.has_state() && !local_music.state, "a scene with the same status length as music is inactive");
  auto off_status = music_status;
  off_status[2] = 0;
  report(0xC1, off_status);
  check(local_music.has_state() && !local_music.state, "the stored music mode is inactive when the main light is off");
  auto unknown_status = music_status;
  unknown_status[7] = 0xFE;
  report(0xC1, unknown_status);
  check(!local_music.has_state(), "an unconfirmed native mode must stay unknown");
  report(0xC1, music_status);
  parent.publish_h6056_music_status_(now + protocol::LINK_TIMEOUT_MS);
  check(!local_music.has_state(), "native music state must expire without a fresh full status");
  report(0xC1, color_status);
  check(local_music.has_state() && !local_music.state, "returning to RGB must clear the native music status");
}

inline void check_h6056_minimum_gain(const auto &check) {
  using namespace esphome;
  using namespace esphome::govee_h6076;
  H6056TestUart uart;
  GoveeLight parent;
  parent.set_h6056();
  parent.set_uart_parent(&uart);
  light::LightState lamp(&parent);
  lamp.set_save_enabled(false);
  lamp.set_default_transition_length(0);
  parent.setup_state(&lamp);
  parent.setup();

  const auto report = [&](uint8_t command, const auto &payload) {
    uart.receive(protocol::encode(command, payload.data(), payload.size()));
    parent.loop();
  };
  report(0xC1, std::array<uint8_t, 13>{0, 0, 1, 50, 0, 0, 0, 5, 255, 0, 0, 0, 0});
  uart.writes.clear();
  lamp.make_call().set_brightness(1.0f / 255.0f).perform();
  parent.service_uart_(App.get_loop_component_start_time());
  const std::vector<uint8_t> minimum_gain{0x55, 0x01, 0x01, 0, 0, 0, 0x87, 1, 0xDF};
  const bool correct_write = uart.writes == std::vector<std::vector<uint8_t>>{minimum_gain};
  check(correct_write, "HA brightness 1/255 must write only a 1% global gain");
  if (!correct_write)
    return;
  report(0xC2, std::array<uint8_t, 2>{0, 1});
  check(lamp.remote_values.is_on() && std::abs(lamp.remote_values.get_brightness() - 0.01f) < 0.001f,
        "the acknowledged 1% gain must remain on");
  report(0xC2, std::array<uint8_t, 2>{0, 0});
  check(lamp.remote_values.is_on() && lamp.remote_values.get_brightness() == 0.0f && uart.writes.size() == 1,
        "an unsolicited native zero must remain a readable gain and must not cause a write");
}

inline void check_h6056_segment_gamma(const esphome::light::LightState &gamma_source, const auto &check) {
  using namespace esphome;
  using namespace esphome::govee_h6076;
  light::GammaTable gamma_two{};
  const auto *table = gamma_source.get_gamma_table();
  check(table != nullptr, "the ESPHome profile must generate a gamma table for the fixture");
  if (table == nullptr)
    return;
  std::copy_n(table, std::size(gamma_two.lut), gamma_two.lut);
  gamma_two.gamma_x100 = 200;

  BarControls bars;
  BarSegment segment;
  light::LightState state(&segment);
  state.set_save_enabled(false);
  state.set_default_transition_length(0);
  state.set_gamma_table(&gamma_two);
  bars.bind_segment(0, &segment);
  segment.setup_state(&state);
  const auto report = [&](bar_protocol::Frame data) {
    for (size_t i = 0; i + 1 < data.size(); ++i)
      data.back() ^= data[i];
    bars.receive(0x63, data.data(), data.size());
  };
  report({0xAA, 0x33, 0x11});
  report({0xAA, 0xA5, 1, 75, 20, 80, 125});
  state.make_call().set_rgb(1, 0.5f, 0).set_color_brightness(0.5f).set_brightness(0.5f).perform();

  protocol::Packet packet;
  check(bars.next(0, true, packet) && packet.bytes[6] == 0x83 && packet.bytes[10] == 1 && packet.bytes[11] == 64 &&
            packet.bytes[12] == 16 && packet.bytes[13] == 0,
        "gamma 2.0 must correct segment RGB amplitudes on the wire");
  check(bars.next(180, true, packet) && packet.bytes[6] == 0x83 && packet.bytes[10] == 2 && packet.bytes[11] == 25,
        "gamma 2.0 must correct the separate segment gain on the wire");
  check(bars.next(360, true, packet) && packet.bytes[7] == 0xAA && packet.bytes[8] == 0xA5 && packet.bytes[9] == 1,
        "the segment changes must be read back from the device");
  report({0xAA, 0xA5, 1, 25, 64, 16, 0});
  const auto &values = state.remote_values;
  check(values.is_on() && std::abs(values.get_brightness() - 0.5f) < 0.005f &&
            std::abs(values.get_color_brightness() - 0.5f) < 0.005f && std::abs(values.get_green() - 0.5f) < 0.005f,
        "segment feedback must undo gamma correction of the gain and RGB amplitudes");
  check(!bars.next(540, true, packet), "confirmed segment gamma values must not cause a write loop");
}

inline void run_h6056_brightness_light_tests(const esphome::light::LightState &gamma_source) {
  using namespace esphome;
  using namespace esphome::govee_h6076;
  const auto check = [](bool ok, const char *message) {
    if (!ok) {
      std::fprintf(stderr, "FAIL: %s\n", message);
      std::exit(1);
    }
  };
  H6056TestUart uart;
  GoveeLight parent;
  parent.set_h6056();
  parent.set_uart_parent(&uart);
  light::LightState lamp(&parent);
  lamp.set_save_enabled(false);
  lamp.set_default_transition_length(0);
  parent.setup_state(&lamp);
  parent.setup();

  const uint8_t full_status[]{0, 0, 1, 100, 0, 0, 0, 5, 255, 36, 7, 0, 0};
  uart.receive(protocol::encode(0xC1, full_status, sizeof(full_status)));
  parent.loop();
  check(lamp.remote_values.is_on() && lamp.remote_values.get_brightness() == 1.0f,
        "the H6056 must publish its initial UART status to the main light");

  // The controller can receive a different RGB representative of the current pattern before HA sees it.
  const uint8_t color_status[]{0, 43, 91, 196, 0, 0};
  const uint32_t now = App.get_loop_component_start_time();
  parent.controller_.receive(0xC3, color_status, sizeof(color_status), now);
  check(parent.controller_.state().blue == 196 && lamp.remote_values.get_blue() < 0.1f,
        "the fixture must leave the main light with its earlier RGB value");
  uart.writes.clear();
  lamp.make_call().set_brightness(143.0f / 255.0f).perform();
  parent.service_uart_(now);
  const std::vector<uint8_t> gain{0x55, 0x01, 0x01, 0, 0, 0, 0x87, 56, 0x16};
  check(uart.writes == std::vector<std::vector<uint8_t>>{gain},
        "brightness-only calls must emit only global gain and never repaint the segments");

  const uint8_t gain_confirmation[]{0, 56};
  uart.receive(protocol::encode(0xC2, gain_confirmation, sizeof(gain_confirmation)));
  parent.loop();
  parent.service_uart_(now);
  check(uart.writes.size() == 1, "gain confirmation must not trigger a delayed color write");

  const uint8_t physical_gain[]{0, 14};
  uart.receive(protocol::encode(0xC2, physical_gain, sizeof(physical_gain)));
  parent.loop();
  check(std::abs(lamp.remote_values.get_brightness() - 0.14f) < 0.001f && lamp.remote_values.get_blue() > 0.999f,
        "C2 alone must update HA brightness independently of the maximum RGB channel");
  check(!parent.controller_.busy() && uart.writes.size() == 1,
        "physical gain readback must not cause any UART light command");

  lamp.make_call().set_rgb(0, 1, 0).set_color_brightness(1).perform();
  parent.service_uart_(now);
  check(uart.writes.size() == 2 && uart.writes.back()[6] == 0x88 && uart.writes.back()[8] == 255,
        "an explicitly changed color must still emit the RGB command");

  run_h6056_segment_write_tests(check);
  check_h6056_music_status(check);
  unsigned failures = 0;
  const auto check_review = [&](bool ok, const char *message) {
    if (!ok) {
      ++failures;
      std::fprintf(stderr, "FAIL: %s\n", message);
    }
  };
  check_h6056_minimum_gain(check_review);
  check_h6056_segment_gamma(gamma_source, check_review);
  check(failures == 0, "H6056 minimum gain and segment gamma regressions");
  std::puts("H6056 minimum gain, segment gamma, native music, C2 feedback, and confirmed segment writes passed");
  std::exit(0);
}
