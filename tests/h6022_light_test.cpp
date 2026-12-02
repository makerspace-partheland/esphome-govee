#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <numeric>
#include <vector>

// Use a simulated loop clock for the idle interval.
#define protected public
#include "esphome/core/application.h"
#include "esphome/components/udp/udp_component.h"
#include "govee_h6076/govee_h6076.h"
#undef protected

namespace {

using namespace esphome;
using namespace esphome::govee_h6076;

class TestUart final : public uart::UARTComponent {
 public:
  void write_array(const uint8_t *data, size_t length) override { this->writes.emplace_back(data, data + length); }
  bool peek_byte(uint8_t *data) override {
    if (this->incoming_.empty())
      return false;
    *data = this->incoming_.front();
    return true;
  }
  bool read_array(uint8_t *data, size_t length) override {
    if (this->incoming_.size() < length)
      return false;
    for (size_t index = 0; index < length; ++index) {
      data[index] = this->incoming_.front();
      this->incoming_.pop_front();
    }
    return true;
  }
  size_t available() override { return this->incoming_.size(); }
  void check_logger_conflict() override {}
  uart::UARTFlushResult flush() override { return uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS; }

  void receive(uint8_t command, std::initializer_list<uint8_t> data) {
    this->receive(command, std::span(data));
  }
  void receive(uint8_t command, std::span<const uint8_t> data) {
    const auto frame = protocol::encode(command, data.data(), data.size());
    this->incoming_.insert(this->incoming_.end(), frame.bytes.begin(), frame.bytes.begin() + frame.size);
  }

  std::vector<std::vector<uint8_t>> writes;

 private:
  std::deque<uint8_t> incoming_;
};

void check(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

constexpr uint8_t MATRIX_UPLOAD_OPCODE = 0x58;
constexpr uint8_t PRESET_UPLOAD_OPCODE = 0x04;

// Generate synthetic scene bytes and wrap them in a staged upload for the host UART.
std::vector<uint8_t> scene_parameters(size_t size) {
  std::vector<uint8_t> parameters(size);
  for (size_t index = 0; index < size; ++index)
    parameters[index] = uint8_t(11 + 37 * index);
  return parameters;
}

std::vector<uint8_t> scene_upload_fixture(std::initializer_list<uint8_t> opcodes,
                                          const std::vector<uint8_t> &parameters) {
  const size_t records = (2 + opcodes.size() + parameters.size() + 16) / 17;
  std::vector<uint8_t> body{1, uint8_t(records)};
  body.insert(body.end(), opcodes.begin(), opcodes.end());
  body.insert(body.end(), parameters.begin(), parameters.end());
  body.resize(records * 17);

  const size_t payload_size = records * 20;
  std::vector<uint8_t> frame{0x55, 1, uint8_t(payload_size), uint8_t(payload_size >> 8), 0, 0, 0x83};
  for (size_t index = 0; index < records; ++index) {
    const size_t start = frame.size();
    frame.push_back(0xA3);
    frame.push_back(index + 1 == records ? 0xFF : uint8_t(index));
    const auto chunk = body.begin() + index * 17;
    frame.insert(frame.end(), chunk, chunk + 17);
    uint8_t checksum = 0;
    for (size_t offset = start; offset < frame.size(); ++offset)
      checksum ^= frame[offset];
    frame.push_back(checksum);
  }
  frame.push_back(uint8_t(std::accumulate(frame.begin(), frame.end(), 0U)));
  return frame;
}

void test_scene_selection() {
  constexpr uint16_t DIRECT_SCENE = 0x15;
  constexpr uint16_t MATRIX_SCENE = 0x315C;
  constexpr uint16_t SHORT_SCENE = 0x479A;
  TestUart uart;
  GoveeLight output;
  H6022ProgramSelect program;
  light::LightState lamp(&output);
  lamp.set_save_enabled(false);
  output.set_h6022();
  output.set_uart_parent(&uart);
  output.setup_state(&lamp);
  output.set_program_select(&program);
  output.setup();
  program.set_codes({0x040000 | DIRECT_SCENE, 0x040000 | MATRIX_SCENE, 0x040000 | SHORT_SCENE});
  program.traits.set_options({"Direct", "Matrix", "Short preset"});
  const auto matrix = scene_upload_fixture({MATRIX_UPLOAD_OPCODE, 0x5A}, scene_parameters(361));
  const auto preset = scene_upload_fixture({PRESET_UPLOAD_OPCODE}, scene_parameters(19));
  check(matrix.size() > protocol::Packet{}.bytes.size(), "the matrix fixture must exceed the normal packet capacity");
  program.add_scene_upload(MATRIX_SCENE, matrix.data(), matrix.size());
  program.add_scene_upload(SHORT_SCENE, preset.data(), preset.size());

  const uint32_t start = millis();
  const auto step = [&](uint32_t elapsed) {
    App.set_loop_component_start_time_(start + elapsed);
    output.loop();
  };
  const auto status = [&](uint16_t code) {
    std::array<uint8_t, 33> data{0, 0, 1, 50, 0, 0, 0, 0, 255, 0, 0, 0, 0,
                                 0xAA, 5, 4, uint8_t(code), uint8_t(code >> 8)};
    data.back() = 0xAA ^ 5 ^ 4 ^ uint8_t(code) ^ uint8_t(code >> 8);
    uart.receive(0xC1, data);
  };
  const auto reply = [&](uint8_t opcode, uint8_t result, bool valid = true) {
    std::array<uint8_t, 20> data{0xA3, opcode, result};
    data.back() = 0xA3 ^ opcode ^ result ^ !valid;
    uart.receive(0x63, data);
  };
  const auto expect_upload = [&](const auto &upload) {
    check(uart.writes.size() == 1 && uart.writes.front() == upload,
          "the scene upload must be sent intact in one UART frame");
    uart.writes.clear();
  };
  const auto expect_select = [&](uint16_t code) {
    const std::array<uint8_t, 5> payload{0x33, 5, 4, uint8_t(code), uint8_t(code >> 8)};
    check(uart.writes.size() == 1 && uart.writes[0].size() == 28 && uart.writes[0][6] == 0x83 &&
              std::equal(payload.begin(), payload.end(), uart.writes[0].begin() + 7),
          "the UART must select exactly the expected scene");
    uart.writes.clear();
  };

  status(DIRECT_SCENE);
  step(10);
  check(program.has_state() && program.active_index() == 0, "the current scene must come from controller status");
  program.make_call().set_option("Matrix").perform();
  step(20);
  expect_upload(matrix);
  check(!program.has_state(), "the upload must invalidate the unconfirmed selection");
  uart.receive(0x63, {});
  reply(PRESET_UPLOAD_OPCODE, 0);
  reply(MATRIX_UPLOAD_OPCODE, 0, false);
  status(DIRECT_SCENE);
  step(30);
  check(uart.writes.empty() && !program.has_state(), "foreign or corrupt replies must not activate a scene");
  reply(MATRIX_UPLOAD_OPCODE, 0);
  step(40);
  expect_select(MATRIX_SCENE);
  status(DIRECT_SCENE);
  step(50);
  check(!program.has_state(), "an old report must not confirm the new selection");
  status(MATRIX_SCENE);
  step(60);
  check(program.has_state() && program.active_index() == 1, "only the new scene report confirms the selection");
  step(460);
  check(uart.writes.empty(), "a confirmed scene must run without further writes before the next status poll");

  program.make_call().set_option("Matrix").perform();
  step(470);
  expect_upload(matrix);
  program.make_call().set_option("Short preset").perform();
  reply(MATRIX_UPLOAD_OPCODE, 0);
  step(480);
  expect_upload(preset);
  reply(PRESET_UPLOAD_OPCODE, 1);
  step(490);
  check(uart.writes.empty(), "a rejected upload must not activate the scene");

  program.make_call().set_option("Short preset").perform();
  step(491);
  expect_upload(preset);
  check(!program.has_state(), "sending the short upload must not confirm the selection");
  reply(MATRIX_UPLOAD_OPCODE, 0);
  reply(PRESET_UPLOAD_OPCODE, 0, false);
  status(MATRIX_SCENE);
  step(492);
  check(uart.writes.empty() && !program.has_state(), "unrelated or corrupt replies must not activate the short scene");
  reply(PRESET_UPLOAD_OPCODE, 0);
  step(493);
  expect_select(SHORT_SCENE);
  check(!program.has_state(), "the short upload ACK must not confirm the resulting scene");
  status(MATRIX_SCENE);
  step(494);
  check(!program.has_state(), "a stale report must not confirm the short scene");
  status(SHORT_SCENE);
  step(495);
  check(program.has_state() && program.active_index() == 2, "the matching C1 report must confirm the short scene");

  program.make_call().set_option("Matrix").perform();
  step(500);
  expect_upload(matrix);
  program.make_call().set_option("Matrix").perform();
  step(500 + protocol::ACK_TIMEOUT_MS);
  check(std::all_of(uart.writes.begin(), uart.writes.end(), [](const auto &frame) { return frame[6] == 0x82; }),
        "the timeout must not activate or immediately send another upload");
  if (!uart.writes.empty())
    status(MATRIX_SCENE);
  uart.writes.clear();
  reply(MATRIX_UPLOAD_OPCODE, 0);
  step(510 + protocol::ACK_TIMEOUT_MS);
  expect_upload(matrix);
  program.set_locked(true);
  program.set_locked(false);
  reply(MATRIX_UPLOAD_OPCODE, 0);
  step(520 + protocol::ACK_TIMEOUT_MS);
  check(uart.writes.empty(), "locking must discard the in-flight activation");

  program.make_call().set_option("Direct").perform();
  step(530 + protocol::ACK_TIMEOUT_MS);
  expect_select(DIRECT_SCENE);
}

void test_scene_presets() {
  constexpr uint16_t MATRIX_SCENE = 0x315C;
  constexpr uint16_t LAST_DIRECT_SCENE = 0xA1;
  constexpr uint16_t SECOND_DIRECT_SCENE = 0x31;
  H6022ProgramSelect program;
  H6022ScenePresets presets;
  text_sensor::TextSensor status;
  presets.set_program(&program);
  presets.set_status(&status);
  presets.set_scene_codes({0x15, SECOND_DIRECT_SCENE, 0x49, 0x63, 0x87, LAST_DIRECT_SCENE, MATRIX_SCENE});
  const auto parameters = scene_parameters(181);
  const auto staged_matrix = scene_upload_fixture({MATRIX_UPLOAD_OPCODE, 0x5A}, parameters);
  program.add_scene_upload(MATRIX_SCENE, staged_matrix.data(), staged_matrix.size(), parameters.size());

  uint32_t now = 0;
  std::vector<uint8_t> wire;
  auto advance = [&](uint32_t elapsed = 1, bool locked = false) {
    wire.clear();
    now += elapsed;
    return presets.service(now, true, locked, false, [&](const uint8_t *data, size_t size) {
      wire.assign(data, data + size);
    });
  };
  auto receive_record = [&](std::array<uint8_t, 20> data) {
    for (size_t i = 0; i < 19; ++i)
      data[19] ^= data[i];
    return presets.receive(data.data(), data.size());
  };
  auto read = [&](const std::vector<uint16_t> &codes, uint32_t elapsed = 1, bool locked = false) {
    advance(elapsed, locked);
    check(wire.size() == 28 && wire[6] == 0x83 && wire[7] == 0xAA && wire[8] == 0x72,
          "readback must start with the independent device count");
    check(receive_record({0xAA, 0x72, 8, uint8_t(codes.size())}), "valid count must be accepted");
    for (size_t start = 0; start < codes.size(); start += 4) {
      const uint8_t page = start / 4 + 1;
      advance(1, locked);
      check(wire.size() == 28 && wire[7] == 0xAA && wire[8] == 0x74 && wire[9] == page,
            "readback must query each populated scene page");
      check(!receive_record({0xAA, 0x74, uint8_t(page ^ 3)}), "a response from the wrong page must be ignored");
      std::array<uint8_t, 20> response{0xAA, 0x74, page};
      for (size_t i = 0; i < 4 && start + i < codes.size(); ++i) {
        response[3 + 4 * i] = uint8_t(codes[start + i]);
        response[4 + 4 * i] = uint8_t(codes[start + i] >> 8);
      }
      check(receive_record(response), "valid page must be accepted");
    }
  };
  auto expect_control = [&](std::initializer_list<uint8_t> expected) {
    advance();
    check(wire.size() == 28 && wire[6] == 0x83 && std::equal(expected.begin(), expected.end(), wire.begin() + 7),
          "the operation must issue exactly the planned control command");
  };
  auto expect_add = [&](uint16_t code) {
    advance();
    const bool matrix = code == MATRIX_SCENE;
    const auto prefix = std::array<uint8_t, 9>{0xA3, 0, 1, uint8_t(matrix ? 12 : 2), 0x0B, 1,
                                              uint8_t(code), uint8_t(code >> 8), 0};
    check(wire.size() == (matrix ? 248 : 48) && wire[6] == 0x83 &&
              std::equal(prefix.begin(), prefix.end(), wire.begin() + 7),
          "the operation must upload exactly one scene entry");
    if (!matrix)
      return;
    check(wire[16] == 0 && wire[17] == 5 && wire[18] == parameters.size() && wire[19] == 0,
          "matrix entry metadata must include the original parameter length");
    for (size_t i = 0; i < parameters.size(); ++i) {
      const size_t offset = i + 11;
      check(wire[9 + offset / 17 * 20 + offset % 17] == parameters[i], "matrix bytes must survive re-framing");
    }
  };

  const std::vector<uint16_t> original{0x15, SECOND_DIRECT_SCENE, 0x49, 0x63, 0x87, LAST_DIRECT_SCENE};
  const std::vector<uint16_t> first_five{0x15, SECOND_DIRECT_SCENE, 0x49, 0x63, 0x87};
  const std::vector<uint16_t> matrix_last{0x15, SECOND_DIRECT_SCENE, 0x49, 0x63, 0x87, MATRIX_SCENE};
  read(original);
  check(presets.replace(6, MATRIX_SCENE) && !presets.replace(2, MATRIX_SCENE), "only one replacement may be pending");
  read(original);
  expect_control({0x33, 0x77, LAST_DIRECT_SCENE, 0});
  read(first_five, 201);
  expect_add(MATRIX_SCENE);
  read(matrix_last, 201);
  check(status.state == "Szenentaste gespeichert" && !advance() && wire.empty(),
        "a confirmed replacement at the end must not reorder");

  const std::vector<uint16_t> without_second{0x15, 0x49, 0x63, 0x87, MATRIX_SCENE};
  const std::vector<uint16_t> direct_appended{0x15, 0x49, 0x63, 0x87, MATRIX_SCENE, LAST_DIRECT_SCENE};
  const std::vector<uint16_t> direct_second{0x15, LAST_DIRECT_SCENE, 0x49, 0x63, 0x87, MATRIX_SCENE};
  check(presets.replace(2, LAST_DIRECT_SCENE), "an unused scene must be replaceable in the middle");
  read(matrix_last);
  expect_control({0x33, 0x77, SECOND_DIRECT_SCENE, 0});
  read(without_second, 201);
  expect_add(LAST_DIRECT_SCENE);
  read(direct_appended, 201);
  expect_control({0x33, 0x78, 6, 0x15, 0, LAST_DIRECT_SCENE, 0, 0x49, 0, 0x63, 0, 0x87, 0, 0x5C, 0x31});
  read(direct_second, 201);
  check(status.state == "Szenentaste gespeichert", "the new order must be read back before reporting success");

  check(presets.replace(2, SECOND_DIRECT_SCENE), "replacement must start with a fresh read");
  auto external = direct_second;
  external[1] = 0x9D23;
  read(external);
  check(!advance() && wire.empty() && status.state == "Szenenliste wurde zwischenzeitlich geändert",
        "an external change must stop the local transaction");
  check(presets.replace(2, SECOND_DIRECT_SCENE), "the source variant must be checked against live inventory");
  read(external);
  check(!advance() && wire.empty() && status.state == "Belegte Szenenvariante kann nicht sicher wiederhergestellt werden",
        "an unknown source variant must never be removed");
  check(presets.replace(6, SECOND_DIRECT_SCENE), "locking must be checked at write time");
  read(external, 1, true);
  check(!advance(1, true) && wire.empty() && status.state == "DreamView sperrt Änderungen an den Szenentasten",
        "DreamView must block even the first write");

  check(presets.request_refresh(), "recovery test must start from a fresh inventory");
  read(original);
  check(presets.replace(6, MATRIX_SCENE), "prepare failed addition after removal");
  read(original);
  expect_control({0x33, 0x77, LAST_DIRECT_SCENE, 0});
  read(first_five, 201);
  expect_add(MATRIX_SCENE);
  read(first_five, 201);
  expect_add(LAST_DIRECT_SCENE);
  read(original, 201);
  check(status.state == "Änderung fehlgeschlagen. Ursprüngliche Szenenliste wiederhergestellt",
        "restoration must be confirmed and must not report replacement success");
}

class TestClock final : public time::RealTimeClock {
 public:
  time_t epoch{0};
  time_t timestamp_now() override { return this->epoch; }
  void update() override {}
};

void test_dreamview_participant() {
  TestUart uart;
  udp::UDPComponent udp;
  binary_sensor::BinarySensor locked, running;
  GoveeLight output;
  H6022ProgramSelect program;
  BarSegment segment;
  GoveeMusicColorLight palette;
  light::LightState lamp(&output), segment_light(&segment), palette_light(&palette);
  lamp.set_save_enabled(false);
  segment_light.set_save_enabled(false);
  palette_light.set_save_enabled(false);
  TestClock clock;
  output.set_time_source(&clock);
  output.set_h6022();
  output.set_uart_parent(&uart);
  output.set_status_key({1});  // Synthetic group key.
  output.set_status_transport(&udp);
  output.set_participant_participant(&locked);
  output.set_participant_running(&running);
  output.set_program_select(&program);
  program.set_codes({0x0D0000, 0x130038});
  program.traits.set_options({"Static", "Rhythm"});
  output.bind_table_segment(0, &segment);
  output.set_music_color_light(0, &palette);
  palette.set_parent(&output);
  palette.set_color_index(0);
  output.setup_state(&lamp);
  segment.setup_state(&segment_light);
  palette.setup_state(&palette_light);
  output.setup();

  const uint32_t start = millis();
  const auto step = [&](uint32_t elapsed) {
    App.set_loop_component_start_time_(start + elapsed);
    output.loop();
  };
  const auto status = [&](bool rhythm) {
    std::vector<uint8_t> body{0, 0, 1, 42, 0, 0, 0, 0, 0, 255, 51, 0, 0};
    const auto record = [&](std::array<uint8_t, 20> data) {
      for (size_t i = 0; i + 1 < data.size(); ++i)
        data.back() ^= data[i];
      body.insert(body.end(), data.begin(), data.end());
    };
    if (rhythm)
      record({0xAA, 0x05, 0x13, 0x38, 49, 0, 1, 255});
    else
      record({0xAA, 0x05, 0x15});
    record({0xAA, 0xA5, 1, 70, 5, 12, 220});
    record({0xAA, 0x30, 1, 20, 0, 6, 0, 45, 55});
    record({0xAA, 0x12, 0});
    uart.receive(0xC1, body);
  };
  const auto check_no_control = [&](const char *message) {
    check(std::all_of(uart.writes.begin(), uart.writes.end(), [](const auto &frame) { return frame[6] == 0x82; }),
          message);
    uart.writes.clear();
  };

  status(false);
  step(10);
  check(locked.has_state() && locked.state && !running.has_state(), "participant startup must wait for a master");
  check(uart.writes.size() == 1 && uart.writes.front()[6] == 0x83 && uart.writes.front()[7] == 0xAA &&
            uart.writes.front()[8] == 0x07 && uart.writes.front()[9] == 0x06,
        "the participant must query the controller's address");
  uart.writes.clear();
  uart.receive(0x63, {0xAA, 7, 6, 0x10, 0x44, 0x33, 0x22, 0x11, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFD});
  status(true);
  step(15010);
  check(locked.has_state() && !locked.state && !running.has_state(), "an unassigned H6022 must allow standalone use");
  if (output.status_waiting_for_time_) {
    protocol::DreamViewNonce unavailable;
    check(!output.next_status_nonce_(unavailable), "fresh flash must not use the status channel before time sync");
    clock.time_sync_callback_.call();
    check(output.status_epoch_ == 0, "an invalid time sample must not initialize the generation");
    clock.epoch = 1800000000;
    clock.time_sync_callback_.call();
    const auto synced_at = App.get_loop_component_start_time();
    output.service_dreamview_status_(synced_at + 1999);
    check(!output.next_status_nonce_(unavailable), "two initializations cannot share the same wall-clock second");
    output.service_dreamview_status_(synced_at + 2000);
    if (std::getenv("GOVEE_TEST_UNWRITABLE_PREFS") != nullptr) {
      check(locked.state && !output.next_status_nonce_(unavailable),
            "a failed boot-generation save must prevent status exchanges and keep local controls locked");
      return;
    }
    check(output.status_boot_ == (uint64_t(clock.epoch) << 32), "first synchronization must reserve the epoch range");
  } else {
    check(output.status_boot_ != 0, "a normal restart must reserve its next generation without time sync");
  }
  check_no_control("standalone startup must not replay local control");
  program.make_call().set_option("Static").perform();
  status(true);
  step(15160);
  check(uart.writes.size() == 1 && uart.writes.front()[6] == 0x88, "a standalone program request must work");
  uart.writes.clear();

  const protocol::FrAddress own{0x02, 0x11, 0x22, 0x33, 0x44, 0x10}, master{0x02, 0x11, 0x22, 0x33, 0x44, 0x20};
  const std::array<protocol::FrAddress, 5> members{own};
  protocol::DreamViewStatusAuth auth;
  auth.set_key({1});
  protocol::DreamViewStatusMaster sender;
  uint8_t generation = 0;
  const auto receive_group = [&](bool selected, bool active) {
    const auto offer = sender.offer(auth, master, {++generation}, uint8_t(selected) | (uint8_t(active) << 1),
                                   members, 1, millis());
    udp.packet_listeners_.call(std::span(offer.bytes.data(), offer.size));
    const auto &request = output.participant_.request_;
    const auto reply = sender.answer(auth, request.bytes.data(), request.size, millis());
    check(reply.size != 0, "a fresh offer must prompt an authenticated participant request");
    udp.packet_listeners_.call(std::span(reply.bytes.data(), reply.size));
  };
  lamp.make_call().set_transition_length(0).set_brightness(0.8f).perform();
  segment_light.make_call().set_transition_length(0).set_rgb(1, 0, 0).perform();
  program.make_call().set_option("Static").perform();
  receive_group(true, true);
  check(locked.state && running.has_state() && running.state, "a selected and connected H6022 must be locked and running");
  step(15180);
  check_no_control("joining DreamView must discard all queued local controls");

  lamp.make_call().set_transition_length(2000).set_rgb(1, 0, 0).perform();
  segment_light.make_call().set_transition_length(2000).set_rgb(1, 0, 0).perform();
  palette_light.make_call().set_transition_length(2000).set_rgb(0, 0, 1).perform();
  check(lamp.is_transitioning() && segment_light.is_transitioning() && palette_light.is_transitioning(),
        "the locked outputs must have pending ESPHome transitions for the release test");
  program.make_call().set_option("Static").perform();
  program.request_sensitivity(12);
  check(!program.request_music_variant(true), "a locked participant must reject a variant or palette write");
  // The direct schedule methods read the host clock rather than the loop clock.
  status(true);
  App.set_loop_component_start_time_(millis());
  output.loop();
  check(!output.set_h6022_touch(true, 20, 0, 6, 0, 45, 55) &&
            !output.set_h6022_wake(true, 7, 15, 2, 3, 55) && !output.set_h6022_timer(1, true, true, 12, 0, 1),
        "a locked participant must reject direct scheduling writes");
  step(15350);
  check_no_control("requests during DreamView must not write to the UART");
  receive_group(true, false);
  check(locked.state && running.has_state() && !running.state, "pausing the group must preserve the lock");
  status(true);
  step(196000);
  check(locked.state && !running.has_state(), "loss of fresh group status must preserve the lock");
  check_no_control("losing group status must not release queued controls");
  const auto working_preference = output.participant_preference_;
  output.participant_preference_ = {};
  receive_group(false, false);
  check(locked.state && !running.state, "an unsaved release must keep local controls locked");
  output.participant_preference_ = working_preference;
  output.service_dreamview_status_(output.last_participant_save_ + 5000);
  check(!locked.state && running.has_state() && !running.state, "an explicit release must unlock local controls");
  check(!lamp.is_transitioning() && !segment_light.is_transitioning() && !palette_light.is_transitioning(),
        "release must cancel blocked ESPHome transitions");
  lamp.loop();
  segment_light.loop();
  palette_light.loop();
  step(196200);
  check_no_control("release must not send controls or transitions attempted during the lock");

  program.make_call().set_option("Static").perform();
  step(196380);
  check(uart.writes.size() == 1 && uart.writes.front()[6] == 0x88,
        "a fresh program request must work after release");

}

}  // namespace

void run_h6022_light_tests() {
  TestUart uart;
  GoveeLight output;
  output.set_h6022();
  output.set_uart_parent(&uart);
  light::LightState lamp(&output);
  lamp.set_save_enabled(false);
  lamp.set_default_transition_length(0);
  output.setup_state(&lamp);
  output.setup();
  const uint32_t start = millis();
  const auto step = [&](uint32_t elapsed = 0) {
    App.set_loop_component_start_time_(start + elapsed);
    output.loop();
  };

  uart.receive(0xC1, {0, 0, 1, 70, 0, 0, 0, 0, 255, 0, 0, 0, 0});
  step();
  check(lamp.remote_values.get_red() == 1.0f && uart.writes.empty(), "startup must adopt the reported color");

  const auto expect_command = [&](uint8_t command, std::initializer_list<uint8_t> payload) {
    step();
    check(uart.writes.size() == 1, "expected exactly one UART command");
    const auto &frame = uart.writes.front();
    check(frame.size() == payload.size() + 8 && frame[6] == command &&
              std::equal(payload.begin(), payload.end(), frame.begin() + 7),
          "unexpected UART command or payload");
    uart.writes.clear();
  };
  check(!output.set_h6022_timer(5, true, true, 12, 0, 1) && uart.writes.empty(),
        "an out-of-range timer slot must not write to the device");
  check(output.set_h6022_timer(4, true, false, 17, 4, 2), "a valid weekly timer must be accepted");
  expect_command(0x83, {0x33, 0x23, 3, 0x80, 17, 4, 0x82, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x04});

  TestClock clock;
  output.set_time_source(&clock);
  uart.receive(0xCA, {});
  step();
  check(uart.writes.empty(), "the clock request must wait for a valid time");
  clock.epoch = 1680817209;  // Thursday, 2023-04-06 21:40:09 UTC.
  expect_command(0xAA, {9, 40, 21, 6, 4, 0xE7, 7, 4});
  uart.receive(0xCA, {1});
  step();
  check(uart.writes.empty(), "a malformed request must not send another time reply");

  lamp.make_call().set_rgb(0, 0, 1).set_brightness(0.15f).perform();
  expect_command(0x88, {0, 0, 255, 0, 0});
  uart.receive(0xC3, {0, 0, 0, 255, 0, 0});
  expect_command(0x87, {15});
  uart.receive(0xC2, {0, 15});
  step();
  check(lamp.remote_values.get_blue() == 1.0f && std::abs(lamp.remote_values.get_brightness() - 0.15f) < 0.001f,
        "blue must retain its hue at 15 percent");

  lamp.make_call().set_color_mode(light::ColorMode::COLOR_TEMPERATURE).set_color_temperature(1000000.0f / 2700).perform();
  expect_command(0x88, {0, 0, 0, 0x0A, 0x8C});
  uart.receive(0xC3, {0, 0, 0, 0, 0x0A, 0x8C});
  step();
  check(lamp.remote_values.get_color_mode() == light::ColorMode::COLOR_TEMPERATURE, "2700 K must be published as tunable white");

  lamp.make_call().set_color_temperature(1000000.0f / 6500).perform();
  expect_command(0x88, {0, 0, 0, 0x19, 0x64});
  uart.receive(0xC3, {0, 0, 0, 0, 0x19, 0x64});
  step();
  check(std::abs(lamp.remote_values.get_color_temperature() - 1000000.0f / 6500) < 0.01f,
        "the H6022 must report the cool end of the color-temperature range");
  lamp.turn_off().perform();
  expect_command(0x86, {0});
  uart.receive(0xC1, {0, 0, 0, 15, 0, 0, 0, 0, 0, 0, 0, 0x0A, 0x8C});
  step();
  check(!lamp.remote_values.is_on(), "off must be confirmed");
  lamp.turn_on().perform();
  expect_command(0x86, {1});
  uart.receive(0xC1, {0, 0, 1, 15, 0, 0, 0, 0, 0, 0, 0, 0x0A, 0x8C});
  step();
  check(lamp.remote_values.is_on(), "on must be confirmed");

  uart.receive(0xC1, {0, 0, 1, 42, 0, 0, 0, 0, 0, 255, 51, 0, 0});
  step();
  check(lamp.remote_values.get_green() == 1.0f && std::abs(lamp.remote_values.get_blue() - 0.2f) < 0.001f,
        "an unsolicited status must publish its mixed RGB color");
  for (uint32_t elapsed = 5000; elapsed <= 180000; elapsed += 5000) {
    step(elapsed);
    check(uart.writes.size() == 1 && uart.writes.front()[6] == 0x82, "idle must only request status");
    uart.writes.clear();
    uart.receive(0xC1, {0, 0, 1, 42, 0, 0, 0, 0, 0, 255, 51, 0, 0});
    step(elapsed);
    check(lamp.remote_values.is_on() && lamp.remote_values.get_green() == 1.0f &&
              std::abs(lamp.remote_values.get_brightness() - 0.42f) < 0.001f,
          "idle polling must keep the confirmed color and brightness");
  }
  test_scene_selection();
  test_scene_presets();
  test_dreamview_participant();
  std::puts("H6022 lighting, timers, idle polling and DreamView participant lock passed");
  std::exit(0);
}
