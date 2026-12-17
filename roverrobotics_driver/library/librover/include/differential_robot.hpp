#pragma once
#include "protocol_base.hpp" 
#include "vesc.hpp"
#include "vesc_uart.hpp"
#include "utilities.hpp"
#include <atomic>
#include <deque>

#define VESC_RPM_SCALING_FACTOR 1.0 / 15.0

namespace RoverRobotics {
class DifferentialRobot;

enum VESC_IDS{
  FRONT_LEFT = 1,
  FRONT_RIGHT = 2,
  BACK_LEFT = 3,
  BACK_RIGHT = 4
};

enum uart_param
{
  COMM_GET_VALUES = 4,
  COMM_SET_DUTY = 5,
  COMM_CAN_FORWARD = 34
};

}

class RoverRobotics::DifferentialRobot
    : public RoverRobotics::BaseProtocolObject {
 public:
  DifferentialRobot(const char *device,
                     std::string new_comm, 
                     float wheel_radius,
                     float wheel_base,
                     float robot_length,
                     Control::pid_gains pid,
                     Control::angular_scaling_params angular_scale,
                     float gear_ratio,
                     float motor_pole_pairs,
                     Control::robot_motion_mode_t control_mode =
                         Control::INDEPENDENT_WHEEL,
                     float rest_wheel_rpm = 8.0f,
                     float brake_band_duty = 0.0f,
                     float brake_band_rpm = 0.0f,
                     float rpm_per_duty = 330.0f,
                     float release_hold_s = 0.0f);

  /* stops and joins the worker threads */
  ~DifferentialRobot();

  void set_wheel_trims(double fl, double fr, double rl, double rr);
  /*
   * @brief Trim Robot Velocity
   * Modify robot velocity differential (between the left side/right side) with
   * the input parameter. Useful to compensate if the robot tends to drift
   * either left or right while commanded to drive straight.
   * @param double of velocity offset
   */
  void update_drivetrim(double) override;
  /*
   * @brief Handle Estop Event
   * Send an estop event to the robot
   * @param bool accept a estop state
   */
  void send_estop(bool) override;
  /* feedforward + PID feedback smoothing; see SkidRobotMotionController */
  void setDriveTuning(float ff_rpm_per_duty, float ff_static_duty,
                      float ff_turn_duty, float wheel_speed_filter);
  /* wheel speed from the status-5 tachometer instead of the status-1 eRPM estimate */
  void setUseTachometer(bool use);
  void setLowSpeedTrust(float rpm);
  void setFeedforwardVoltage(float calibration_voltage);
  void setFeedforwardCorrectionDecay(float decay);
  void setFeedforwardCorrectionRelease(bool enable);
  void setLinearAccelerationUp(float accel);
  void setAngularAccelerationUp(float accel);
  void setBrakeMomentumCarry(bool enable);
  /*
   * @brief Request Robot Status
   * @return structure of statusData
   */
  robotData status_request() override;
  /*
   * @brief Request Robot Unique Infomation
   * @return structure of statusData
   */
  robotData info_request() override;
  /*
   * @brief Cycle through robot supported modes
   * @return int of the current mode enum
   */
  int cycle_robot_mode() override;
  /*
   * @brief Set Robot velocity
   * Set Robot velocity: IF robot_mode_ TRUE, this function will attempt a
   * speed PID loop which uses all the available sensor data (wheels, IMUs, etc)
   * from the robot to produce the commanded velocity as best as possible. IF
   * robot_mode_ FALSE, this function simply translates the commanded
   * velocities into motor duty cycles and there is no expectation that the
   * commanded velocities will be realized by the robot. In robot_mode_ FALSE
   * mode, motor power is roughly proportional to commanded velocity.
   * @param controllarray an double array of control in m/s
   */
  void set_robot_velocity(double *controllarray) override;
  /*
   * @brief Unpack bytes from the robot
   * This is meant to use as a callback function when there are bytes available
   * to process
   * @param std::vector<uin32_t> Bytes stream from the robot
   * @return structure of statusData
   */
  void unpack_comm_response(std::vector<uint8_t>) override;
  /*
   * @brief Check if Communication still exist
   * @return bool
   */
  bool is_connected() override;
  /*
   * @brief Attempt to make connection to robot via device
   * @param device is the address of the device (ttyUSB0 , can0, ttyACM0, etc)
   */
  void register_comm_base(const char *device) override;

 private:
  /*
   * @brief Thread Driven function that will send commands to the robot at set
   * interval
   * @param sleeptime sleep time between each cycle
   * @param datalist list of data to request
   */
  void send_command(int sleeptime);
  void send_motors_commands();
  /*
   * @brief Thread Driven function update the robot motors using pid
   * @param sleeptime sleep time between each cycle
   */
  void motors_control_loop(int sleeptime);

  /* metric units (meters) */
  Control::robot_geometry robot_geometry_;

  const int MOTOR_NEUTRAL_ = 0;

  /* max: 1.0, min: 0.0  */
  const float MOTOR_MAX_ = .97;
  const float MOTOR_MIN_ = .02;
  float geometric_decay_ = .989;
  float left_trim_ = 1;
  float right_trim_ = 1;

  /* derivative of acceleration */
  const float LINEAR_JERK_LIMIT_ = 5;

  /* empirically measured */
  const float OPEN_LOOP_MAX_RPM_ = 600;

  /* limit to the trim that can be applied; more than this means a robot issue*/

  int robotmode_num_ = Control::INDEPENDENT_WHEEL;

  const double CONTROL_LOOP_TIMEOUT_MS_ = 400;

  std::unique_ptr<Control::SkidRobotMotionController> skid_control_;
  std::unique_ptr<CommBase> comm_base_;
  std::string comm_type_;

  std::thread write_to_robot_thread_;
  std::thread motor_speed_update_thread_;
  std::mutex robotstatus_mutex_;

  /* main data structure */
  robotData robotstatus_;

  double motors_speeds_[5];  /* indexed by VESC_IDS 1..4 */
  bool trim_warned_ = false;
  
  std::atomic<bool> estop_{false};

  /* last status frame per VESC; a wheel whose feedback goes silent stops the robot */
  std::chrono::steady_clock::time_point status_ts_[5];
  const int STATUS_STALE_MS_ = 250;
  /* tachometer speed: window grows until TACH_MIN_STEPS_ steps or TACH_MAX_WINDOW_S_ */
  std::atomic<bool> use_tach_{false};
  std::deque<std::pair<std::chrono::steady_clock::time_point, int32_t>> tach_hist_[5];
  std::chrono::steady_clock::time_point tach_ts_[5];
  const float TACH_STEPS_PER_EREV_ = 6.0f;
  const int TACH_MIN_STEPS_ = 12;
  const float TACH_MIN_WINDOW_S_ = 0.04f;
  const float TACH_MAX_WINDOW_S_ = 0.3f;
  const int TACH_STALE_MS_ = 200;
  float tachRpm_(int vid, std::chrono::steady_clock::time_point now, int32_t tach);

  /* keep SET_DUTY 0 this long after the wheels read still before SET_CURRENT 0; 0 = release at once */
  float release_hold_s_ = 0.0f;
  const float RELEASE_HOLD_MAX_RPM_ = 40.0f;
  std::chrono::steady_clock::time_point moving_ts_;
  float moving_rpm_ = 0.0f;

  /* signals the worker loops to exit */
  std::atomic<bool> stop_threads_{false};

  Control::robot_motion_mode_t robot_mode_;
  Control::pid_gains pid_;
  Control::angular_scaling_params angular_scaling_params_;
  vesc::BridgedVescArray vescArray_;

  vesc_uart::FrameParser frame_parser_;

  // UART Settings
  const uint8_t PAYLOAD_BYTE_SIZE_ = 2;
  const uint8_t STOP_BYTE_ = 3;
  const uint8_t MSG_SIZE_ = 5;
  const uint8_t FORWARD_MSG_SIZE_ = 7;
  const int termios_baud_code_ = 4098; // THIS = baudrate of 115200
  const int RECEIVE_MSG_LEN_ = 1;

  unsigned short crc16(unsigned char *buf, unsigned int len);

  float gear_ratio_;

  /* VESCs report electrical RPM; mechanical RPM = eRPM / pole pairs */
  float motor_pole_pairs_;
};
