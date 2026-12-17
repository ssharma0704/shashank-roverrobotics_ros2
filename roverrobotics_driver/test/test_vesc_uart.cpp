// VESC serial framing, and the two robots that use it against a fake VESC pair on a pty
#include <gtest/gtest.h>

#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <termios.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "protocol_mini_2wd_serial.hpp"
#include "protocol_zero_2.hpp"
#include "vesc_uart.hpp"

using Bytes = std::vector<uint8_t>;
using namespace std::chrono_literals;

namespace {

void put(Bytes &b, int64_t v, int bytes) {
  for (int i = bytes - 1; i >= 0; i--) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

Bytes frame(const Bytes &payload) {
  Bytes f{2, static_cast<uint8_t>(payload.size())};
  f.insert(f.end(), payload.begin(), payload.end());
  put(f, vesc_uart::crc16(payload.data(), payload.size()), 2);
  f.push_back(3);
  return f;
}

/* a COMM_GET_VALUES reply, 73 bytes as firmware 5 sends it */
Bytes values(uint8_t id, int erpm) {
  Bytes p{4};
  put(p, 251, 2);     // fet 25.1 C
  put(p, -32, 2);     // motor -3.2 C
  put(p, -150, 4);    // motor current -1.5 A
  put(p, 250, 4);     // input current 2.5 A
  put(p, 0, 4);
  put(p, 0, 4);
  put(p, -500, 2);    // duty -0.5
  put(p, erpm, 4);
  put(p, 158, 2);     // 15.8 V
  for (int i = 0; i < 6; i++) put(p, 0, 4);
  put(p, 7, 1);       // fault
  put(p, 0, 4);
  put(p, id, 1);
  put(p, 0, 6);
  put(p, 0, 8);
  return p;
}

std::vector<Bytes> parse(const Bytes &stream, size_t chunk) {
  vesc_uart::FrameParser parser;
  std::vector<Bytes> out;
  for (size_t i = 0; i < stream.size(); i += chunk) {
    parser.push(Bytes(stream.begin() + i, stream.begin() + std::min(stream.size(), i + chunk)),
                [&](const Bytes &p) { out.push_back(p); });
  }
  return out;
}

}  // namespace

TEST(VescUart, Crc16KnownValue) {
  const std::string s = "123456789";  // CRC16/XMODEM check value
  EXPECT_EQ(vesc_uart::crc16(reinterpret_cast<const uint8_t *>(s.data()), s.size()), 0x31C3);
}

TEST(VescUart, DecodesValues) {
  vesc_uart::Values v;
  ASSERT_EQ(values(8, -4000).size(), 73u);
  ASSERT_TRUE(vesc_uart::decode_values(values(8, -4000), v));
  EXPECT_DOUBLE_EQ(v.fet_temp, 25.1);
  EXPECT_DOUBLE_EQ(v.motor_temp, -3.2);
  EXPECT_DOUBLE_EQ(v.motor_current, -1.5);
  EXPECT_DOUBLE_EQ(v.input_current, 2.5);
  EXPECT_DOUBLE_EQ(v.duty, -0.5);
  EXPECT_EQ(v.erpm, -4000);
  EXPECT_DOUBLE_EQ(v.input_voltage, 15.8);
  EXPECT_EQ(v.fault, 7);
  EXPECT_EQ(v.vesc_id, 8);
  Bytes brief = values(8, 0);
  brief.resize(58);
  EXPECT_FALSE(vesc_uart::decode_values(brief, v));
  Bytes other = values(8, 0);
  other[0] = 5;
  EXPECT_FALSE(vesc_uart::decode_values(other, v));
  EXPECT_FALSE(vesc_uart::decode_values({}, v));
}

TEST(VescUart, FramesSurviveAnyChunking) {
  Bytes stream;
  for (int i = 0; i < 5; i++) {
    const Bytes f = frame(values(i % 2 ? 8 : 1, 1000 + i));
    stream.insert(stream.end(), f.begin(), f.end());
  }
  for (size_t chunk : {1u, 2u, 7u, 78u, 1000u}) EXPECT_EQ(parse(stream, chunk).size(), 5u) << chunk;
}

TEST(VescUart, RecoversFromEveryCorruption) {
  const Bytes good = frame(values(1, 0x020302));  // start and stop bytes inside the payload
  auto stream_after = [&](const Bytes &first) {
    Bytes s = first;
    for (int i = 0; i < 4; i++) s.insert(s.end(), good.begin(), good.end());
    return s;
  };
  const Bytes payload = values(1, 0x020302);
  for (size_t i = 0; i < good.size(); i++) {
    for (int bit = 0; bit < 8; bit++) {
      Bytes bad = good;
      bad[i] ^= static_cast<uint8_t>(1 << bit);
      const auto got = parse(stream_after(bad), 1);
      ASSERT_GE(got.size(), 3u) << "bit " << bit << " of byte " << i;
      for (const auto &p : got) ASSERT_EQ(p, payload);
    }
    Bytes dropped = good;
    dropped.erase(dropped.begin() + i);
    ASSERT_GE(parse(stream_after(dropped), 1).size(), 3u) << "byte " << i << " dropped";
    ASSERT_GE(parse(stream_after(Bytes(good.begin() + i, good.end())), 1).size(), 3u)
        << "started at byte " << i;
  }
}

TEST(VescUart, GarbageDoesNotAccumulate) {
  vesc_uart::FrameParser parser;
  int frames = 0;
  for (int i = 0; i < 1000; i++) {
    parser.push(Bytes(8, 0), [&](const Bytes &) { frames++; });
    parser.push({2, 255, 9}, [&](const Bytes &) { frames++; });
    ASSERT_LT(parser.pending(), vesc_uart::MAX_PAYLOAD + 5);
  }
  EXPECT_EQ(frames, 0);
}

/* both VESCs behind one serial port; records the last duty sent to each */
class FakeVescs {
 public:
  FakeVescs() {
    int slave;
    char name[128];
    if (openpty(&master_, &slave, name, nullptr, nullptr) != 0) throw std::runtime_error("openpty");
    termios t;
    tcgetattr(slave, &t);
    cfmakeraw(&t);
    tcsetattr(slave, TCSANOW, &t);
    slave_ = slave;
    name_ = name;
    reader_ = std::thread([this] { read_loop(); });
    writer_ = std::thread([this] { write_loop(); });
  }
  ~FakeVescs() {
    stop_ = true;
    reader_.join();
    writer_.join();
    close(slave_);
    close(master_);
  }
  const char *name() const { return name_.c_str(); }
  void send(const Bytes &b) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    if (write(master_, b.data(), b.size()) < 0) ADD_FAILURE() << "pty write";
  }
  std::atomic<int> erpm{0};
  std::atomic<bool> left{true}, right{true};
  std::atomic<double> duty_left{NAN}, duty_right{NAN};
  std::atomic<int> duty_frames{0};

 private:
  void read_loop() {
    vesc_uart::FrameParser parser;
    while (!stop_) {
      pollfd p{master_, POLLIN, 0};
      if (poll(&p, 1, 20) <= 0) continue;
      uint8_t buf[512];
      const ssize_t n = read(master_, buf, sizeof(buf));
      if (n <= 0) continue;
      parser.push(Bytes(buf, buf + n), [this](const Bytes &m) {
        auto duty = [&](size_t i) {
          return static_cast<int32_t>((uint32_t(m[i]) << 24) | (uint32_t(m[i + 1]) << 16) |
                                      (uint32_t(m[i + 2]) << 8) | m[i + 3]) / 100000.0;
        };
        if (m.size() == 5 && m[0] == 5) {
          duty_left = duty(1);
          duty_frames++;
        }
        if (m.size() == 7 && m[0] == 34 && m[1] == 8 && m[2] == 5) duty_right = duty(3);
      });
    }
  }
  void write_loop() {
    while (!stop_) {
      if (left) send(frame(values(1, erpm)));
      if (right) send(frame(values(8, erpm)));
      std::this_thread::sleep_for(10ms);
    }
  }
  int master_ = -1, slave_ = -1;
  std::string name_;
  std::mutex write_mutex_;
  std::atomic<bool> stop_{false};
  std::thread reader_, writer_;
};

template <typename Robot>
class SerialRobot : public ::testing::Test {
 protected:
  void SetUp() override {
    setenv("HOME", ::testing::TempDir().c_str(), 1);
    robot_ = std::make_unique<Robot>(vescs_.name(), "serial", Control::INDEPENDENT_WHEEL,
                                     Control::pid_gains{0.0011, 0, 0},
                                     Control::angular_scaling_params{0, 0, 1, 1, 1});
  }
  /* the node re-sends its command every 50 ms */
  void drive(double linear, std::chrono::milliseconds time) {
    double cmd[3] = {linear, 0, 0};
    const auto end = std::chrono::steady_clock::now() + time;
    while (std::chrono::steady_clock::now() < end) {
      robot_->set_robot_velocity(cmd);
      std::this_thread::sleep_for(20ms);
    }
  }
  FakeVescs vescs_;
  std::unique_ptr<Robot> robot_;
};

using Robots = ::testing::Types<RoverRobotics::Zero2ProtocolObject,
                                RoverRobotics::Mini2WDProtocolObject>;
TYPED_TEST_SUITE(SerialRobot, Robots);

TYPED_TEST(SerialRobot, DrivesBothWheels) {
  this->drive(0.5, 500ms);
  EXPECT_GT(this->vescs_.duty_left, 0.0);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_left, this->vescs_.duty_right);
  const auto s = this->robot_->status_request();
  EXPECT_EQ(s.stale_vesc, 0);
  EXPECT_NEAR(s.battery1_voltage, 15.8, 1e-4);
}

TYPED_TEST(SerialRobot, CorruptFrameDoesNotFreezeFeedback) {
  this->vescs_.erpm = 4000;
  this->drive(0.3, 300ms);
  Bytes bad = frame(values(1, 4000));
  bad[1] ^= 0x80;
  this->vescs_.send(bad);
  this->vescs_.send(Bytes(300, 0));  // no start byte at all: used to lock up the driver
  this->vescs_.erpm = 0;
  this->drive(0.0, 600ms);
  const auto s = this->robot_->status_request();
  EXPECT_EQ(s.motor1_rpm, 0);
  EXPECT_EQ(s.motor2_rpm, 0);
  EXPECT_NEAR(this->vescs_.duty_left, 0.0, 1e-6);
  const int before = this->vescs_.duty_frames;
  this->drive(0.0, 200ms);
  EXPECT_GT(this->vescs_.duty_frames, before);
}

TYPED_TEST(SerialRobot, SilentVescStopsBothWheelsAndRecovers) {
  this->drive(0.5, 400ms);
  ASSERT_GT(this->vescs_.duty_left, 0.0);
  this->vescs_.right = false;
  this->drive(0.5, 600ms);
  EXPECT_EQ(this->robot_->status_request().stale_vesc, 8);
  EXPECT_EQ(this->robot_->status_request().motion_blocked, RoverRobotics::MOTION_VESC_STALE);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_left, 0.0);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_right, 0.0);
  this->vescs_.right = true;
  this->drive(0.5, 400ms);
  EXPECT_EQ(this->robot_->status_request().stale_vesc, 0);
  EXPECT_GT(this->vescs_.duty_left, 0.0);
}

TYPED_TEST(SerialRobot, EstopStopsBothWheels) {
  this->drive(0.5, 400ms);
  this->robot_->send_estop(true);
  this->drive(0.5, 200ms);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_left, 0.0);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_right, 0.0);
}

TYPED_TEST(SerialRobot, DestructorStopsTheMotors) {
  this->drive(0.5, 400ms);
  ASSERT_GT(this->vescs_.duty_left, 0.0);
  this->robot_.reset();  // used to abort the process
  std::this_thread::sleep_for(100ms);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_left, 0.0);
  EXPECT_DOUBLE_EQ(this->vescs_.duty_right, 0.0);
}
