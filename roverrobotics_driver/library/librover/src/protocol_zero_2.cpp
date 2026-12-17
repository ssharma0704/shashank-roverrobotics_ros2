#include "protocol_zero_2.hpp"

namespace RoverRobotics {

Zero2ProtocolObject::Zero2ProtocolObject(
    const char *device, std::string new_comm_type,
    Control::robot_motion_mode_t robot_mode, Control::pid_gains pid,
    Control::angular_scaling_params angular_scale) {
  /* create object to load/store persistent parameters (ie trim) */
  persistent_params_ =
      std::make_unique<Utilities::PersistentParams>(ROBOT_PARAM_PATH);
  /* set comm mode: can vs serial vs other */
  comm_type_ = new_comm_type;
  /* set drive mode: open loop, traction control, independent wheel */
  robot_mode_ = robot_mode;
  /* scaling of angular command vs linear speed; useful for teleop */
  angular_scaling_params_ = angular_scale;
  /* clear main data structure for holding robot status and commands */
  robotstatus_ = {};
  /* clear estop and zero out all motors */
  estop_ = false;
  motors_speeds_[LEFT_MOTOR] = MOTOR_NEUTRAL_;
  motors_speeds_[RIGHT_MOTOR] = MOTOR_NEUTRAL_;
  /* register the pid gains for closed-loop modes */
  pid_ = pid;

  /* make and initialize the motion logic object */
  skid_control_ = std::make_unique<Control::SkidRobotMotionController>(
      Control::OPEN_LOOP, robot_geometry_, pid_, MOTOR_MAX_, MOTOR_MIN_,
      left_trim_, right_trim_, geometric_decay_);

  /* MUST be done after skid control is constructed */
  load_persistent_params();

  /* set some default params */
  skid_control_->setOpenLoopMaxRpm(OPEN_LOOP_MAX_RPM_);
  skid_control_->setAngularScaling(angular_scaling_params_);

  /* set mode specific limits */
  if (robot_mode_ != Control::OPEN_LOOP) {
    closed_loop_ = true;
    skid_control_->setOperatingMode(Control::INDEPENDENT_WHEEL);
    skid_control_->setAccelerationLimits(
        {LINEAR_JERK_LIMIT_, std::numeric_limits<float>::max()});
    robotmode_num_ = 1;
  } else {
    closed_loop_ = false;
    skid_control_->setOperatingMode(Control::OPEN_LOOP);
    skid_control_->setAccelerationLimits(
        {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()});
    robotmode_num_ = 0;
  }
    
  /* set up the comm port */
    
  /*
  
  std::cerr << "establishing connection to rover zero..." << std::endl;
  try{
  
  */
    
  register_comm_base(device);
    
    /*
  }
  catch{
      std::cerr << "error establishing connection to Rover Zero, please check cabling and power to the motor controller (VESC)" << std::endl;
  }
  
  */
    
    
  /* create a dedicated write thread to send commands to the robot on fixed
   * interval */
 /* std::cerr << "creating thread to communicate with rover zero..." << std::endl; */
  write_to_robot_thread_ =
  
      std::thread([this]() { this->send_getvalues_command(10); });
    
  /* create a dedicate thread to compute the desired robot motion, runs on fixed
   * interval */
  motor_speed_update_thread_ =
      std::thread([this]() { this->motors_control_loop(30); });
  std::cerr << "protocol is running..." << std::endl;
}

Zero2ProtocolObject::~Zero2ProtocolObject() {
  stop_threads_ = true;
  if (write_to_robot_thread_.joinable()) write_to_robot_thread_.join();
  if (motor_speed_update_thread_.joinable()) motor_speed_update_thread_.join();

  /* the VESCs hold the last duty until their own timeout, so stop explicitly on exit */
  motors_speeds_[LEFT_MOTOR] = MOTOR_NEUTRAL_;
  motors_speeds_[RIGHT_MOTOR] = MOTOR_NEUTRAL_;
  for (int burst = 0; burst < 3; burst++) {
    send_motors_commands();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  /* joins the reader, which calls back into this object */
  comm_base_.reset();
}

void Zero2ProtocolObject::load_persistent_params() {
  /* trim (aka curvature correction) */
  if (auto param = persistent_params_->read_param("trim")) {
    update_drivetrim(param.value());
    std::cout << "Loaded trim from persistent param file: " << param.value()
              << std::endl;
  }
}

void Zero2ProtocolObject::update_drivetrim(double delta) {
  if (-MAX_CURVATURE_CORRECTION_ < (trimvalue_ + delta) &&
      (trimvalue_ + delta) < MAX_CURVATURE_CORRECTION_) {
    trimvalue_ += delta;

    /* reduce power to right wheels */
    if (trimvalue_ >= 0) {
      left_trim_ = 1;
      right_trim_ = 1 - trimvalue_;
    }
    /* reduce power to left wheels */
    else {
      right_trim_ = 1;
      left_trim_ = 1 + trimvalue_;
    }
    skid_control_->setTrim(left_trim_, right_trim_);
    std::cout << "writing trim " << trimvalue_ << " to file " << std::endl;
    persistent_params_->write_param("trim", trimvalue_);
  }
}

void Zero2ProtocolObject::send_estop(bool estop) {
  robotstatus_mutex_.lock();
  estop_ = estop;
  robotstatus_mutex_.unlock();
}

robotData Zero2ProtocolObject::status_request() {
  std::lock_guard<std::mutex> lock(robotstatus_mutex_);
  return robotstatus_;
}

robotData Zero2ProtocolObject::info_request() { return status_request(); }

void Zero2ProtocolObject::set_robot_velocity(double *controlarray) {
  robotstatus_mutex_.lock();
  robotstatus_.cmd_linear_vel = controlarray[0];
  robotstatus_.cmd_angular_vel = controlarray[1];
  robotstatus_.cmd_ts = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch());
  robotstatus_mutex_.unlock();
}

void Zero2ProtocolObject::motors_control_loop(int sleeptime) {
  float linear_vel_target, angular_vel_target, rpm_FL, rpm_FR, rpm_BL, rpm_BR;
  std::chrono::milliseconds time_from_msg;
  auto last_stale_log = std::chrono::steady_clock::time_point();

  while (!stop_threads_) {
    std::chrono::milliseconds time_now =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch());

    /* collect user commands and various status */
    robotstatus_mutex_.lock();
    linear_vel_target = robotstatus_.cmd_linear_vel;
    angular_vel_target = robotstatus_.cmd_angular_vel;
    /* Convert from motors to wheels RPM based on the robot geometry and gear
     * ratio */
    rpm_FL = robotstatus_.motor1_rpm / MOTOR_RPM_TO_WHEEL_RPM_RATIO_;
    rpm_FR = robotstatus_.motor2_rpm / MOTOR_RPM_TO_WHEEL_RPM_RATIO_;
    rpm_BL = robotstatus_.motor1_rpm / MOTOR_RPM_TO_WHEEL_RPM_RATIO_;
    rpm_BR = robotstatus_.motor2_rpm / MOTOR_RPM_TO_WHEEL_RPM_RATIO_;
    time_from_msg = robotstatus_.cmd_ts;
    /* a VESC that stopped answering, or whose replies no longer parse */
    int stale_vesc = 0;
    long stale_ms = 0;
    const auto steady_now = std::chrono::steady_clock::now();
    const int ids[2] = {LEFT_MOTOR, RIGHT_MOTOR};
    for (int i = 0; i < 2; i++) {
      const long age = std::chrono::duration_cast<std::chrono::milliseconds>(
                           steady_now - status_ts_[i]).count();
      if (age > STATUS_STALE_MS_ && age > stale_ms) {
        stale_vesc = ids[i];
        stale_ms = age;
      }
    }
    robotstatus_.stale_vesc = static_cast<unsigned short int>(stale_vesc);
    const long cmd_age = (time_now - time_from_msg).count();
    robotstatus_.cmd_age_ms = static_cast<float>(cmd_age > 100000 ? 100000 : cmd_age);
    if (estop_) {
      robotstatus_.motion_blocked = MOTION_SOFT_ESTOP;
    } else if (stale_vesc) {
      robotstatus_.motion_blocked = MOTION_VESC_STALE;
    } else if (cmd_age > CONTROL_LOOP_TIMEOUT_MS_) {
      robotstatus_.motion_blocked = MOTION_CMD_TIMEOUT;
    } else {
      robotstatus_.motion_blocked = MOTION_OK;
    }
    robotstatus_mutex_.unlock();

    if (stale_vesc && steady_now - last_stale_log > std::chrono::seconds(2)) {
      std::cerr << "VESC " << stale_vesc << " feedback stale ("
                << (stale_ms > 100000 ? std::string("none received")
                                      : std::to_string(stale_ms) + " ms")
                << "): holding all motors stopped" << std::endl;
      last_stale_log = steady_now;
    }

    /* compute motion targets if no estop and data is not stale */
    if (!estop_ && !stale_vesc &&
        (time_now - time_from_msg).count() <= CONTROL_LOOP_TIMEOUT_MS_) {
      /* compute motion targets (not using duty cycle input ATM) */
      auto duty_cycles = skid_control_->runMotionControl(
          (Control::robot_velocities){.linear_velocity = linear_vel_target,
                                      .angular_velocity = angular_vel_target},
          (Control::motor_data){.fl = 0, .fr = 0, .rl = 0, .rr = 0},
          (Control::motor_data){
              .fl = rpm_FL, .fr = rpm_FR, .rl = rpm_BL, .rr = rpm_BR});

      /* compute velocities of robot from wheel rpms */
      auto velocities =
          skid_control_->getMeasuredVelocities((Control::motor_data){
              .fl = rpm_FL, .fr = rpm_FR, .rl = rpm_BL, .rr = rpm_BR});

      /* update the main data structure with both commands and status */
      robotstatus_mutex_.lock();
      motors_speeds_[LEFT_MOTOR] = duty_cycles.fl;
      motors_speeds_[RIGHT_MOTOR] = duty_cycles.fr;
      robotstatus_.linear_vel = velocities.linear_velocity;
      robotstatus_.angular_vel = velocities.angular_velocity;
      robotstatus_mutex_.unlock();
      send_motors_commands();
    } else {
      /* COMMAND THE ROBOT TO STOP */
      skid_control_->runMotionControl(
          {0, 0}, {0, 0, 0, 0}, {rpm_FL, rpm_FR, rpm_BL, rpm_BR});
      /* leave the stop with no leftover duty or integral */
      skid_control_->resetStopState();
      auto velocities = skid_control_->getMeasuredVelocities(
          {rpm_FL, rpm_FR, rpm_BL, rpm_BR});

      /* update the main data structure with both commands and status */
      robotstatus_mutex_.lock();
      motors_speeds_[LEFT_MOTOR] = MOTOR_NEUTRAL_;
      motors_speeds_[RIGHT_MOTOR] = MOTOR_NEUTRAL_;
      robotstatus_.linear_vel = velocities.linear_velocity;
      robotstatus_.angular_vel = velocities.angular_velocity;
      robotstatus_mutex_.unlock();
      send_motors_commands();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(sleeptime));
  }
}
void Zero2ProtocolObject::unpack_comm_response(std::vector<uint8_t> robotmsg) {
  std::lock_guard<std::mutex> lock(robotstatus_mutex_);
  frame_parser_.push(robotmsg, [this](const std::vector<uint8_t> &payload) {
    vesc_uart::Values v;
    if (!vesc_uart::decode_values(payload, v)) return;
    const auto now = std::chrono::steady_clock::now();
    if (v.vesc_id == LEFT_MOTOR) {
      status_ts_[0] = now;
      robotstatus_.motor1_id = v.vesc_id;
      robotstatus_.motor1_current = v.input_current;
      robotstatus_.motor1_rpm = v.erpm;
      robotstatus_.motor1_temp = v.motor_temp;
      robotstatus_.motor1_mos_temp = v.fet_temp;
    } else if (v.vesc_id == RIGHT_MOTOR) {
      status_ts_[1] = now;
      robotstatus_.motor2_id = v.vesc_id;
      robotstatus_.motor2_current = v.input_current;
      robotstatus_.motor2_rpm = v.erpm;
      robotstatus_.motor2_temp = v.motor_temp;
      robotstatus_.motor2_mos_temp = v.fet_temp;
    }
    /* the fields this robot does not have stay at their initial zero */
    robotstatus_.battery1_voltage = v.input_voltage;
    robotstatus_.battery1_current = v.input_current;
    if(robotstatus_.battery1_voltage >= 16.5) {
      robotstatus_.battery1_SOC = 100;
    } else if (robotstatus_.battery1_voltage <= 13.5){
      robotstatus_.battery1_SOC = 0.0;
    } else {
      robotstatus_.battery1_SOC = 33.3333 * robotstatus_.battery1_voltage - 450;
    }
    robotstatus_.robot_fault_flag = v.fault;
  });
}

bool Zero2ProtocolObject::is_connected() { return comm_base_->is_connected(); }

int Zero2ProtocolObject::cycle_robot_mode() {
  robotmode_num_ = (robotmode_num_ + 1) % ROBOT_MODES_;

  switch (robotmode_num_) {
    case Control::OPEN_LOOP:
      skid_control_->setOperatingMode(Control::OPEN_LOOP);
      skid_control_->setAccelerationLimits({std::numeric_limits<float>::max(),
                                            std::numeric_limits<float>::max()});
      break;
    case Control::TRACTION_CONTROL:
      skid_control_->setOperatingMode(Control::INDEPENDENT_WHEEL);
      skid_control_->setAccelerationLimits(
          {LINEAR_JERK_LIMIT_, std::numeric_limits<float>::max()});
      break;
  }
  std::cout << "robot_mode: " << robotmode_num_ << std::endl;
  return robotmode_num_;
}
void Zero2ProtocolObject::register_comm_base(const char *device) {
  if (comm_type_ == "serial") {
    std::vector<uint8_t> setting;
    setting.push_back(static_cast<uint8_t>(termios_baud_code_ >> 24));
    setting.push_back(static_cast<uint8_t>(termios_baud_code_ >> 16));
    setting.push_back(static_cast<uint8_t>(termios_baud_code_ >> 8));
    setting.push_back(static_cast<uint8_t>(termios_baud_code_));
    setting.push_back(RECEIVE_MSG_LEN_);
    try {
      comm_base_ = std::make_unique<CommSerial>(
          device, [this](std::vector<uint8_t> c) { unpack_comm_response(c); },
          setting);
    } catch (int i) {
      std::cerr << "error";
      throw(i);
    }
  } else {  // not supported device
    std::cerr << "not supported";
    throw(-2);
  }
}

void Zero2ProtocolObject::send_getvalues_command(int sleeptime) {
  while (!stop_threads_) {
    if (comm_type_ == "serial") {
      unsigned char *payloadptr;
      uint16_t crc;
      std::vector<uint8_t> write_buffer;
      uint8_t MSG_SIZE = 1;
      robotstatus_mutex_.lock();
      uint8_t payload[1];
      payload[0] = COMM_GET_VALUES;
      payloadptr = payload;
      write_buffer = {PAYLOAD_BYTE_SIZE_, MSG_SIZE, COMM_GET_VALUES};
      crc = crc16(payloadptr, MSG_SIZE);
      write_buffer.push_back(static_cast<uint8_t>(crc >> 8));
      write_buffer.push_back(static_cast<uint8_t>(crc & 0xFF));
      write_buffer.push_back(STOP_BYTE_);
      comm_base_->write_to_device(write_buffer);
      robotstatus_mutex_.unlock();

      robotstatus_mutex_.lock();
      uint8_t payload2[3];
      payload2[0] = COMM_CAN_FORWARD;
      payload2[1] = RIGHT_MOTOR;
      payload2[2] = COMM_GET_VALUES;
      payloadptr = payload2;
      MSG_SIZE = 3;
      write_buffer.clear();
      write_buffer = {PAYLOAD_BYTE_SIZE_, MSG_SIZE, COMM_CAN_FORWARD,
                      RIGHT_MOTOR, COMM_GET_VALUES};
      crc = crc16(payloadptr, MSG_SIZE);
      write_buffer.push_back(static_cast<uint8_t>(crc >> 8));
      write_buffer.push_back(static_cast<uint8_t>(crc & 0xFF));
      write_buffer.push_back(STOP_BYTE_);
      comm_base_->write_to_device(write_buffer);
      robotstatus_mutex_.unlock();
    } else if (comm_type_ == "can") {
      return;
    } else {   //! How did you get here?
      return;  // TODO: Return error ?
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(sleeptime));
  }
}

void Zero2ProtocolObject::send_motors_commands() {
  robotstatus_mutex_.lock();
  int32_t v = static_cast<int32_t>(motors_speeds_[LEFT_MOTOR] * 100000.0);
  unsigned char *payloadptr;
  uint8_t payload[5];
  payload[0] = COMM_SET_DUTY;
  payload[1] = static_cast<uint8_t>((static_cast<uint32_t>(v) >> 24) & 0xFF);
  payload[2] = static_cast<uint8_t>((static_cast<uint32_t>(v) >> 16) & 0xFF);
  payload[3] = static_cast<uint8_t>((static_cast<uint32_t>(v) >> 8) & 0xFF);
  payload[4] = static_cast<uint8_t>((static_cast<uint32_t>(v)) & 0xFF);
  payloadptr = payload;
  std::vector<uint8_t> write_buffer = {
      PAYLOAD_BYTE_SIZE_,
      MSG_SIZE_,
      COMM_SET_DUTY,
      static_cast<uint8_t>((static_cast<uint32_t>(v) >> 24) & 0xFF),
      static_cast<uint8_t>((static_cast<uint32_t>(v) >> 16) & 0xFF),
      static_cast<uint8_t>((static_cast<uint32_t>(v) >> 8) & 0xFF),
      static_cast<uint8_t>(static_cast<uint32_t>(v) & 0xFF)};

  uint16_t crc = crc16(payloadptr, write_buffer[1]);
  write_buffer.push_back(static_cast<uint8_t>(crc >> 8));
  write_buffer.push_back(static_cast<uint8_t>(crc & 0xFF));
  write_buffer.push_back(STOP_BYTE_);
  comm_base_->write_to_device(write_buffer);
  robotstatus_mutex_.unlock();
  write_buffer.clear();
  robotstatus_mutex_.lock();
  // WIP
  v = static_cast<int32_t>(motors_speeds_[RIGHT_MOTOR] * 100000.0);
  unsigned char payload2[7];
  payload2[0] = COMM_CAN_FORWARD;
  payload2[1] = RIGHT_MOTOR;
  payload2[2] = COMM_SET_DUTY;
  payload2[3] = static_cast<uint8_t>((static_cast<uint32_t>(v) >> 24) & 0xFF);
  payload2[4] = static_cast<uint8_t>((static_cast<uint32_t>(v) >> 16) & 0xFF);
  payload2[5] = static_cast<uint8_t>((static_cast<uint32_t>(v) >> 8) & 0xFF);
  payload2[6] = static_cast<uint8_t>((static_cast<uint32_t>(v)) & 0xFF);
  payloadptr = payload2;
  write_buffer = {PAYLOAD_BYTE_SIZE_,
                  FORWARD_MSG_SIZE_,
                  COMM_CAN_FORWARD,
                  RIGHT_MOTOR,
                  COMM_SET_DUTY,
                  static_cast<uint8_t>((static_cast<uint32_t>(v) >> 24) & 0xFF),
                  static_cast<uint8_t>((static_cast<uint32_t>(v) >> 16) & 0xFF),
                  static_cast<uint8_t>((static_cast<uint32_t>(v) >> 8) & 0xFF),
                  static_cast<uint8_t>(static_cast<uint32_t>(v) & 0xFF)};
  crc = crc16(payload2, FORWARD_MSG_SIZE_);
  write_buffer.push_back(static_cast<uint8_t>(crc >> 8));
  write_buffer.push_back(static_cast<uint8_t>(crc & 0xFF));
  write_buffer.push_back(STOP_BYTE_);
  comm_base_->write_to_device(write_buffer);
  robotstatus_mutex_.unlock();
}
unsigned short Zero2ProtocolObject::crc16(unsigned char *buf, unsigned int len) {
  return vesc_uart::crc16(buf, len);
}
}  // namespace RoverRobotics
