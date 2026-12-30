# Topics and units

All values are SI, following standard ROS message conventions. The message types carry no unit metadata, so they are listed here.

## `/joint_states` (`sensor_msgs/JointState`)

One entry per driven wheel, named after the URDF joints ``fl_wheel_to_chassis``, ``fr_wheel_to_chassis``, ``rl_wheel_to_chassis``, ``rr_wheel_to_chassis``. Published at ``odometry_frequency``.

| field | unit | meaning |
| --- | --- | --- |
| ``position`` | radians | Cumulative angle that wheel has rotated since the driver started. It is not wrapped to one revolution, and it resets when the node restarts. Multiply by ``wheel_radius`` for distance that wheel has covered. |
| ``velocity`` | radians/second | Current rotational speed of that wheel. Multiply by ``wheel_radius`` for that wheel's ground speed in m/s. |

``position`` is integrated from ``velocity`` inside the driver rather than read from the VESC tachometer, so it accumulates drift and any lost CAN frame is lost distance. Use ``velocity`` when you want an instantaneous measurement, for example when balancing wheel trims.

Only robots with four driven wheels publish this (Mini, MITI, MAX, MEGA). The Rover Pro and Zero have different joints in their URDFs and are not covered.

## `/odometry/wheels` (`nav_msgs/Odometry`)

| field | unit |
| --- | --- |
| ``pose.pose.position`` | metres |
| ``pose.pose.orientation`` | quaternion |
| ``twist.twist.linear.x`` | metres/second |
| ``twist.twist.angular.z`` | radians/second |

The pose is integrated from the **instantaneous** wheel velocity. The rolling mean is used only for the published twist, because integrating a smoothed velocity makes the pose lag the robot by half the averaging window and turns every acceleration into position error.

Yaw is wrapped to [-pi, pi] rather than accumulating without bound.

Covariance is a row-major 6x6 over (x, y, z, roll, pitch, yaw), so the diagonal is at indices 0, 7, 14, 21, 28, 35. Pose x/y/yaw and twist vx/vyaw come from the parameters above. Lateral velocity is structurally zero on a differential drive, so its covariance is near zero rather than being given the forward-velocity value. z, roll and pitch are not observable on a planar drive and are published as 1e6 so a fusion node ignores them instead of trusting a zero.

**The pose is not corrected by anything.** It drifts, and on a skid-steer the yaw drifts fastest because turning requires the wheels to scrape. Fuse it with an IMU or a scan matcher for anything that needs absolute position.

### Resetting the pose

```bash
ros2 topic pub --once /roverrobotics_driver/reset_odometry std_msgs/msg/Empty "{}"
```

Zeroes x, y and yaw without restarting the driver. Useful at the start of a measured test run.

## `/cmd_vel` (`geometry_msgs/Twist`, subscribed)

| field | unit | meaning |
| --- | --- | --- |
| ``linear.x`` | metres/second | Forward speed. Positive is forward. |
| ``angular.z`` | radians/second | Yaw rate. Positive is counter-clockwise (turning left). |

``linear.y``, ``linear.z``, ``angular.x`` and ``angular.y`` are ignored on a differential drive.

The teleop ceiling comes from the controller config, not the driver. In ``ps4_controller_config.yaml`` and ``ps5_controller_config.yaml`` the ``scale`` entry sets the value at full stick deflection, so ``LEFT_JOY_VERT: scale: 1.25`` means full forward stick publishes ``linear.x = 1.25`` m/s, and ``RIGHT_JOY_HORIZ: scale: 2.5`` means full sideways stick publishes ``angular.z = 2.5`` rad/s. Raise or lower those to change the robot's top teleop speed.

To change the teleop feel for one robot type without editing those shared files, add a ``joy_manager`` block to that robot's config; its ``*_teleop.launch.py`` passes it to the controller launch. The Rover Pro, the MAX 130 and the MITI use this. The MAX 130 block starts at 1.25 m/s and 1.25 rad/s at full stick, adds 0.3125 per D-pad press and stops at 1.875 on both axes:

```yaml
joy_manager:
  ros__parameters:
    start_lin_throttle: 1.0     # x the stick scale 1.25 = 1.25 m/s
    lin_increment: 0.25
    max_lin_speed: 1.875
    start_ang_throttle: 0.5     # x the stick scale 2.5 = 1.25 rad/s
    ang_increment: 0.125
    max_ang_speed: 1.875
```

``topics.yaml`` sets a fleet-wide ``max_lin_speed`` of 2.5 m/s and ``max_ang_speed`` of 5.0 rad/s under ``throttle``, which applies to every robot that does not define its own ``joy_manager`` block. A robot's own block overrides it.

``max_lin_speed`` and ``max_ang_speed`` also stop the D-pad: a press that would take full stick past the cap sets the multiplier so that full stick lands exactly on it, and a press made at the cap is refused with two taps on the controller. Full stick therefore always reaches the cap and never goes past it, however the D-pad was pressed before. ``max_teleop.launch.py`` reads the same config file as ``max.launch.py``; if you switch ``max.launch.py`` to ``max_130_config.yaml``, switch ``max_teleop.launch.py`` too.

## `rover_<robot_type>/battery_status` (`sensor_msgs/BatteryState`)

| field | unit | notes |
| --- | --- | --- |
| ``voltage`` | volts | bus voltage measured at the motor controller; on the Rover Pro, battery section A (register 24) times ``battery_volts_per_count_a``, NaN (unknown) while the reading is stale, while the board boots or while register 24 reads 0 |
| ``current`` | amps | input current of one motor controller, **not the battery current**; see the note below |
| ``percentage`` | **percent, 0 to 100** | estimated from voltage; see the notes below |
| ``present`` | bool | true whenever the driver has a live connection to the robot |
| ``power_supply_status`` | enum | UNKNOWN on the CAN robots; on the Rover Pro, from the dock state (register 38); see the note below |

``header.stamp`` is set from the node clock on every publish.

**``percentage`` is deliberately 0 to 100, not the 0 to 1 that the message definition specifies.** Rover Robotics publishes the state of charge directly because it is what customers already read and it is easier to interpret in a terminal. A generic battery widget that assumes the ROS convention will therefore read it 100 times too high. Divide by 100 if you are feeding a tool that expects the standard range.

**``current`` does not measure the battery.** The robots have no battery current sensor. The value is the input current reported by one motor controller (the VESC with CAN ID 1, the only one that sends its input-current status), so it covers one of four motors and excludes the other three, the computer and accessories. It is positive while that motor drives and negative while it regenerates during braking. Use it as a rough indication of that motor's load, not of the battery.

**``percentage`` is an estimate from voltage,** mapped linearly from ``battery_min_cell_voltage`` to ``battery_max_cell_voltage`` times ``battery_cells`` after applying ``battery_voltage_multiplier`` (see [Battery](configuration.md#battery)); on a 10-cell pack that is 34 V (0%) to 42 V (100%). There is no load compensation: it drops while the motors draw current and rises again at rest, so read it with the robot idle.

**On the Rover Pro with firmware 20007 or later, ``percentage`` is the packs' own state of charge** (SMBus RelativeStateOfCharge of battery A and B, registers 34 and 36): the mean of the two when both are valid, the one that is valid otherwise. A reading counts as valid at 0–100 % and less than 10 s old; battery A is not used while the I2C2 bus is stuck, because the board then keeps its last value. Only when neither pack reports does the driver fall back to the voltage map (register 24, 750–970 counts), which swings with load (6–89 % was seen while driving). The driver logs the source when it starts and whenever it changes ("battery percentage source: smbus_soc_a+b …"), and ``/diagnostics`` shows it as ``percentage_source`` in ``rover_pro: battery``. Older Pro firmware always uses the voltage map.

**``power_supply_status``** is UNKNOWN on the CAN robots (Mini, MITI, MAX and MEGA). Detecting charging needs a current sensor on the battery, which these robots do not have: a charger connected to the battery never passes through a motor controller, and the only negative current a motor controller sees is its own motor regenerating. On the Rover Pro it comes from the dock: the board reads the docking station's charger and register 38 holds 0xDADA while the robot sits on the dock (the board then powers the robot from one battery section at a time, alternating). Off the dock it reads 0xFFFF (no charger device answers); only 0xDADA counts as docked. On the dock it is CHARGING, or FULL at 100%; off the dock (any other non-zero value) it is DISCHARGING, because the robot then runs from its packs; UNKNOWN until register 38 has answered, while it reads 0 (the board has not read the charger yet), while the board boots, or when its last reading is more than a few poll periods (at least 5 s) old. The voltage follows the same rule: NaN rather than a stale value or the 0 V a booting board reports, and the voltage-map ``percentage`` is then NaN too. No current reading is used: the board's battery current registers do not change while the robot charges on the dock (they only measure discharge). ``/diagnostics`` shows ``on_dock_charging`` and ``charger_state_raw`` in ``rover_pro: battery``; ``on_dock_charging`` is empty (unknown) while register 38 reads 0 or its reading is old.

**Rover Pro ``voltage`` calibration.** The two battery sections are in parallel on one bus; ``voltage`` is section A (register 24) times ``battery_volts_per_count_a``, and ``/diagnostics`` shows both sections (``battery_a_volts`` / ``battery_b_volts`` with their raw counts and scales). The nominal divider gives 0.01708 V per count, which read about 1 % low against a meter at the battery terminals; the measured scale was constant at rest and under load. ``pro_config.yaml`` carries the values measured in the acceptance test of one robot (0.01724 for A, 0.01719 for B); measure each robot and set its own. Values outside 0.0160–0.0185 are refused with an ERROR and the default is used. ``voltage`` is published on every identified firmware build (NaN until register 24 answers).

Fields the VESCs do not report are left at their defaults: ``temperature``, ``charge``, ``capacity``, ``design_capacity``, ``power_supply_health``, ``power_supply_technology``, ``location``, ``cell_voltage`` and ``cell_temperature``.

## `rover_<robot_type>/serial_number` (`std_msgs/String`)

The unit's serial number, taken from the ``serial_number`` parameter in the robot config. It is free text, so any scheme works: digits, letters, dashes, any length.

Published **once at startup with transient-local (latched) durability**, so a subscriber that starts later still receives it without the driver republishing. Read it with:

```bash
ros2 topic echo /rover_miti/serial_number --once
```

The parameter defaults to an empty string. When it is unset the driver still publishes, and logs a warning at startup so a missing serial is visible rather than silent. To set it, edit the robot's config file and restart the driver:

```yaml
roverrobotics_driver:
  ros__parameters:
    serial_number: "MITI-2024-0042"
```

## `/soft_estop/status` (`std_msgs/Bool`)

``true`` while the software emergency stop is engaged, ``false`` when it is released. Latched (transient-local), published at startup and on every change. See [Emergency stop](configuration.md#emergency-stop).

## `/robot_info` (`std_msgs/Float32MultiArray`)

Five values: robot GUID, firmware version, speed limit, fan speed and fault flag.

Two caveats. It is **not published periodically**: it publishes only when a ``std_msgs/Bool`` of ``true`` arrives on ``robot_info_request_topic`` (default ``/robot_info/request``). And because the message is ``Float32MultiArray``, any value above 16,777,216 loses precision silently, so it is not a suitable place for a serial number. Use ``serial_number`` above instead.

## `/robot_status` (`std_msgs/Float32MultiArray`)

A flat, unlabelled array. Indices 0-19 are five values per motor in the order id, rpm, current, temperature, MOSFET temperature, for motors 1 to 4. So per-wheel RPM sits at indices 1, 6, 11 and 16. RPM here is **wheel** RPM, after the pole-pair and gear-ratio conversion. Prefer ``/joint_states`` for per-wheel work.

## `/diagnostics` (`diagnostic_msgs/DiagnosticArray`, 5 Hz)

Why the robot will or will not move, in the standard ROS diagnostics format, so ``rqt_robot_monitor`` and the usual tooling read it without any extra work. One status, named ``roverrobotics_driver: drivetrain``.

``level`` is **OK** when the robot is ready, **WARN** for an engaged software emergency stop, and **ERROR** when something is wrong that an operator cannot clear from the controller: a motor controller that has stopped answering, or no data at all.

| Key | Meaning |
| --- | --- |
| ``motion_blocked_by`` | ``none``, ``soft_estop``, ``stale_vesc`` or ``cmd_timeout`` — why the control loop is refusing to move |
| ``soft_estop`` | ``true`` while the **software** emergency stop is engaged |
| ``stale_vesc`` | 0 when every motor controller is fresh, else the id of the stalest |
| ``vesc1_age_ms`` … ``vesc4_age_ms`` | How long since each motor controller last reported, in ms. Capped at 100000, reported as "none received" in the log |
| ``cmd_age_ms`` | Age of the last velocity command when the control loop last looked |

The driver holds every motor stopped while any motor controller's feedback is stale, and before this topic existed it said so only on its standard error stream: a robot with a dead wheel looked healthy on every topic. The per-wheel ages matter because one unplugged connector often silences two motor controllers, which a single id would not tell you.

**This reports the software emergency stop only.** The hardware emergency stops are not wired to the computer, and nothing in this message speaks for them.

## Timestamps

Every message type that has a header carries a stamp set from the node clock: ``/odometry/wheels``, ``/joint_states``, ``rover_<type>/battery_status`` and the ``odom`` transform.

``/robot_status``, ``/robot_info`` and ``rover_<type>/serial_number`` use ``std_msgs`` types, which have **no header field at all**, so they cannot carry a timestamp. A timestamp also cannot be smuggled into the ``Float32MultiArray`` payload, because a ROS epoch time needs 31 bits and ``float32`` holds only 24 bits of mantissa, so the value would be silently rounded. Giving those topics a stamp would mean changing their message types.

Per-wheel RPM and battery state are both available on stamped topics already: use ``/joint_states`` and ``rover_<type>/battery_status`` when you need to correlate readings in time.
