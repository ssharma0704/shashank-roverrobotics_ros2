#pragma once

#include "protocol_base.hpp"
#include "utilities.hpp"
#include "vesc_uart.hpp"
#include <atomic>
#include <chrono>
namespace RoverRobotics
{
  class Zero2ProtocolObject;
}
class RoverRobotics::Zero2ProtocolObject
    : public RoverRobotics::BaseProtocolObject
{
private:
  std::unique_ptr<Utilities::PersistentParams> persistent_params_;
  const std::string ROBOT_PARAM_PATH = Utilities::robot_param_path();
  Control::robot_geometry robot_geometry_ = {.intra_axle_distance = 0.2794,
                                             .wheel_base = 0.3683,
                                             .wheel_radius = 0.2667,
                                             .center_of_mass_x_offset = 0,
                                             .center_of_mass_y_offset = 0};
  const float MOTOR_RPM_TO_WHEEL_RPM_RATIO_ = 96 *2; 
  const float OPEN_LOOP_MAX_RPM_ = 17000 / MOTOR_RPM_TO_WHEEL_RPM_RATIO_;
  /* limit to the trim that can be applied; more than this means a robot issue*/
  const float MAX_CURVATURE_CORRECTION_ = .15;
  const int MOTOR_NEUTRAL_ = 0;
  const float MOTOR_MAX_ = 0.95;
  const float MOTOR_MIN_ = -0.95;
  const float LINEAR_JERK_LIMIT_ = 50;
  const double odom_angular_coef_ = 2.3;    
  const double odom_traction_factor_ = 0.7; 
  const double CONTROL_LOOP_TIMEOUT_MS_ = 200;
  const uint8_t PAYLOAD_BYTE_SIZE_ = 2;
  const uint8_t STOP_BYTE_ = 3;
  const uint8_t MSG_SIZE_ = 5;
  const uint8_t FORWARD_MSG_SIZE_ = 7;
  const int termios_baud_code_ = 4098; // THIS = baudrate of 115200
  const int RECEIVE_MSG_LEN_ = 1;
  float left_trim_ = 1;
  float right_trim_ = 1;
  float geometric_decay_ = .99;
  int robotmode_num_ = 0;
  const int ROBOT_MODES_ = 2;
  std::unique_ptr<Control::SkidRobotMotionController> skid_control_;
  std::unique_ptr<CommBase> comm_base_;
  std::string comm_type_;

  std::mutex robotstatus_mutex_;
  robotData robotstatus_;
  /* indexed by robot_motors: the VESC ids 1 and 8 */
  double motors_speeds_[9] = {};
  double trimvalue_ = 0;
  vesc_uart::FrameParser frame_parser_;
  /* last reply per VESC, left and right; silence stops the robot, the wheel
   * controller would otherwise drive on a frozen speed */
  std::chrono::steady_clock::time_point status_ts_[2];
  const int STATUS_STALE_MS_ = 250;
  /* signals the worker loops to exit */
  std::atomic<bool> stop_threads_{false};
  std::thread write_to_robot_thread_;
  std::thread slow_data_write_thread_;
  std::thread motor_speed_update_thread_;
  std::atomic<bool> estop_{false};
  bool closed_loop_;
  // Motor PID variables
  OdomControl motor1_control_;
  OdomControl motor2_control_;
  Control::robot_motion_mode_t robot_mode_;
  Control::angular_scaling_params angular_scaling_params_;
  Control::pid_gains pid_;

  enum robot_motors
  {
    LEFT_MOTOR = 1,
    RIGHT_MOTOR = 8
  };
  /*
   * @brief Thread Driven function that will send commands to the robot at set
   * interval to get its data
   * @param sleeptime sleep time between each cycle
   */
  void send_getvalues_command(int sleeptime);
  /*
   * @brief Helper function that will send motors commands to the robot at set
   * interval of the motor control loops thread
   */
  void send_motors_commands();
  /*
   * @brief Thread Driven function update the robot motors using pid
   * @param sleeptime sleep time between each cycle
   */
  void motors_control_loop(int sleeptime);

  /*
   * @brief loads the persistent parameters from a non-volatile config file
   * 
   */
  void load_persistent_params();

  unsigned short crc16(unsigned char *buf, unsigned int len);

public:
  Zero2ProtocolObject(const char *device, std::string new_comm_type,
                      Control::robot_motion_mode_t robot_mode,
                      Control::pid_gains pid, Control::angular_scaling_params angular_scale);
  /* stops and joins the worker threads, then stops the motors */
  ~Zero2ProtocolObject();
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
   * @brief Cycle through robot supported modes
   * @return int of the current mode enum
   */
  int cycle_robot_mode() override;
  /*
   * @brief Attempt to make connection to robot via device
   * @param device is the address of the device (ttyUSB0 , can0, ttyACM0)
   */
  void register_comm_base(const char *device) override;

  enum uart_param
  {
    COMM_GET_VALUES = 4,
    COMM_SET_DUTY = 5,
    COMM_CAN_FORWARD = 34
  };
};
