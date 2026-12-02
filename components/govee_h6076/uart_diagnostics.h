#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "esphome/core/log.h"

namespace esphome::govee_h6076 {

// Passive observer for UART debug callbacks. Accept every header flag so the
// diagnostic view also includes frames the production parser does not accept.
class UartDiagnostics {
 public:
  void consume(bool transmit, const uint8_t *bytes, size_t length) {
    auto &buffer = this->buffers_[transmit ? 1 : 0];
    for (size_t i = 0; i < length; ++i) {
      if (buffer.size == buffer.bytes.size())
        this->discard_(buffer, 1);
      buffer.bytes[buffer.size++] = bytes[i];
      this->parse_(buffer, transmit);
    }
  }

 protected:
  struct Buffer {
    std::array<uint8_t, 1032> bytes{};
    size_t size{0};
  };

  static void discard_(Buffer &buffer, size_t count) {
    buffer.size -= count;
    std::memmove(buffer.bytes.data(), buffer.bytes.data() + count, buffer.size);
  }

  void parse_(Buffer &buffer, bool transmit) {
    while (buffer.size != 0) {
      if (buffer.bytes[0] != 0x55) {
        ++this->discarded_bytes_;
        this->discard_(buffer, 1);
        continue;
      }
      if (buffer.size < 7)
        return;
      const uint32_t length = uint32_t(buffer.bytes[2]) | (uint32_t(buffer.bytes[3]) << 8) |
                              (uint32_t(buffer.bytes[4]) << 16) | (uint32_t(buffer.bytes[5]) << 24);
      if (length > buffer.bytes.size() - 8) {
        ++this->discarded_bytes_;
        this->discard_(buffer, 1);
        continue;
      }
      const size_t total = length + 8;
      if (buffer.size < total)
        return;
      uint8_t checksum = 0;
      for (size_t i = 0; i < total - 1; ++i)
        checksum += buffer.bytes[i];
      if (checksum != buffer.bytes[total - 1]) {
        ++this->invalid_frames_;
        this->discard_(buffer, 1);
        continue;
      }
      this->log_(transmit, buffer.bytes[1], buffer.bytes[6], buffer.bytes.data() + 7, length);
      this->discard_(buffer, total);
    }
  }

  void log_(bool transmit, uint8_t header, uint8_t command, const uint8_t *data, size_t length) {
    // Provisioning, credentials and membership uploads are never dumped.
    const bool state = command == 0xC1 || command == 0xC2 || command == 0xC3;
    const bool group_status = (command == 0x63 || command == 0x83) && length == 20 &&
                              (data[0] == 0xAA || data[0] == 0x33) && data[1] == 0x60;
    char payload[97]{};
    if (state || group_status) {
      for (size_t i = 0; i < std::min<size_t>(length, 32); ++i)
        std::snprintf(payload + i * 3, sizeof(payload) - i * 3, "%02X ", data[i]);
    }
    ESP_LOGI("govee_uart_diag", "n=%u %s h=%02X cmd=%02X len=%u bad=%u skipped=%u data=%s",
             unsigned(++this->frames_), transmit ? "TX" : "RX", header, command, unsigned(length),
             unsigned(this->invalid_frames_), unsigned(this->discarded_bytes_), payload);
    // H6076 full light status includes seven further 20-byte state records.
    // Split these into bounded lines so the logger cannot truncate the tail.
    if (!transmit && command == 0xC1 && length == 153) {
      for (size_t offset = 32; offset < length; offset += 32) {
        payload[0] = '\0';
        for (size_t i = 0; i < std::min<size_t>(length - offset, 32); ++i)
          std::snprintf(payload + i * 3, sizeof(payload) - i * 3, "%02X ", data[offset + i]);
        ESP_LOGI("govee_uart_diag", "n=%u RX h=%02X cmd=C1 off=%u data=%s", unsigned(this->frames_), header,
                 unsigned(offset), payload);
      }
    }
  }

  std::array<Buffer, 2> buffers_{};
  uint32_t frames_{0}, invalid_frames_{0}, discarded_bytes_{0};
};

}  // namespace esphome::govee_h6076
