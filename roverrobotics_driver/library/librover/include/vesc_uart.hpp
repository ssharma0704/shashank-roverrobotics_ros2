#pragma once

/* VESC serial (UART / USB) framing, shared by the robots that talk to a VESC
 * over a serial port. A short frame is
 *   0x02, payload length, payload, CRC16 high, CRC16 low, 0x03 */

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace vesc_uart {

constexpr uint8_t START_BYTE = 2;
constexpr uint8_t STOP_BYTE = 3;
constexpr uint8_t COMM_GET_VALUES_ID = 4;
/* COMM_GET_VALUES is 59 to ~75 bytes depending on the VESC firmware. A longer
 * length byte is corruption; waiting for that many bytes would only delay the
 * resync */
constexpr size_t MAX_PAYLOAD = 128;

/* CRC16/XMODEM */
uint16_t crc16(const uint8_t *data, size_t len);

/* Cuts frames out of a byte stream. Only a frame with the right length, CRC and
 * stop byte is delivered; anything else is dropped a byte at a time until the
 * stream lines up again. */
class FrameParser {
 public:
  void push(const std::vector<uint8_t> &bytes,
            const std::function<void(const std::vector<uint8_t> &)> &on_payload);
  size_t pending() const { return buffer_.size(); }

 private:
  std::vector<uint8_t> buffer_;
};

/* the COMM_GET_VALUES fields the drivers use */
struct Values {
  double fet_temp = 0;       // C
  double motor_temp = 0;     // C
  double motor_current = 0;  // A
  double input_current = 0;  // A
  double duty = 0;           // -1..1
  int32_t erpm = 0;
  double input_voltage = 0;  // V
  uint8_t fault = 0;
  uint8_t vesc_id = 0;
};

/* false when the payload is not a COMM_GET_VALUES reply or is too short */
bool decode_values(const std::vector<uint8_t> &payload, Values &out);

}  // namespace vesc_uart
