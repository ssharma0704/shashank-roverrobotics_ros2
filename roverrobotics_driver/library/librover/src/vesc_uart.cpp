#include "vesc_uart.hpp"

#include <algorithm>

namespace vesc_uart {

namespace {

/* start, length, 2 x CRC, stop */
constexpr size_t FRAME_OVERHEAD = 5;

int16_t read_i16(const std::vector<uint8_t> &b, size_t i) {
  return static_cast<int16_t>((static_cast<uint16_t>(b[i]) << 8) | b[i + 1]);
}

int32_t read_i32(const std::vector<uint8_t> &b, size_t i) {
  return static_cast<int32_t>(
      (static_cast<uint32_t>(b[i]) << 24) | (static_cast<uint32_t>(b[i + 1]) << 16) |
      (static_cast<uint32_t>(b[i + 2]) << 8) | static_cast<uint32_t>(b[i + 3]));
}

}  // namespace

uint16_t crc16(const uint8_t *data, size_t len) {
  uint16_t crc = 0;
  for (size_t i = 0; i < len; i++) {
    crc = static_cast<uint16_t>(crc ^ (data[i] << 8));
    for (int bit = 0; bit < 8; bit++) {
      crc = static_cast<uint16_t>((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
    }
  }
  return crc;
}

void FrameParser::push(const std::vector<uint8_t> &bytes,
                       const std::function<void(const std::vector<uint8_t> &)> &on_payload) {
  buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
  for (;;) {
    buffer_.erase(buffer_.begin(), std::find(buffer_.begin(), buffer_.end(), START_BYTE));
    if (buffer_.size() < 2) return;
    const size_t len = buffer_[1];
    if (len == 0 || len > MAX_PAYLOAD) {
      buffer_.erase(buffer_.begin());
      continue;
    }
    if (buffer_.size() < len + FRAME_OVERHEAD) return;
    const uint16_t crc = static_cast<uint16_t>((buffer_[len + 2] << 8) | buffer_[len + 3]);
    if (buffer_[len + 4] != STOP_BYTE || crc16(&buffer_[2], len) != crc) {
      buffer_.erase(buffer_.begin());  // not a frame: look for the next start byte
      continue;
    }
    const std::vector<uint8_t> payload(buffer_.begin() + 2, buffer_.begin() + 2 + len);
    buffer_.erase(buffer_.begin(), buffer_.begin() + len + FRAME_OVERHEAD);
    on_payload(payload);
  }
}

bool decode_values(const std::vector<uint8_t> &p, Values &out) {
  if (p.size() < 59 || p[0] != COMM_GET_VALUES_ID) return false;
  out.fet_temp = read_i16(p, 1) / 10.0;
  out.motor_temp = read_i16(p, 3) / 10.0;
  out.motor_current = read_i32(p, 5) / 100.0;
  out.input_current = read_i32(p, 9) / 100.0;
  out.duty = read_i16(p, 21) / 1000.0;
  out.erpm = read_i32(p, 23);
  out.input_voltage = read_i16(p, 27) / 10.0;
  /* 29..52: amp and watt hours, tachometer; 54..57: PID position */
  out.fault = p[53];
  out.vesc_id = p[58];
  return true;
}

}  // namespace vesc_uart
