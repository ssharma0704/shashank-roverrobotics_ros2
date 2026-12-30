# Changelog

## Lyrical (under development)

- **The driver package is split.** ``roverrobotics_driver`` keeps the driver node. Robots start from the new ``roverrobotics_bringup`` package and SLAM and Nav2 from the new ``roverrobotics_navigation`` package:

  | Before | Now |
  | --- | --- |
  | ``ros2 launch roverrobotics_driver <robot>.launch.py`` | ``ros2 launch roverrobotics_bringup <robot>.launch.py`` |
  | ``ros2 launch roverrobotics_driver <robot>_teleop.launch.py`` | ``ros2 launch roverrobotics_bringup <robot>_teleop.launch.py`` |
  | ``ros2 launch roverrobotics_driver imu.launch.py`` or ``gps.launch.py`` | ``ros2 launch roverrobotics_bringup imu.launch.py`` or ``gps.launch.py`` |
  | ``ros2 launch roverrobotics_driver navigation_launch.py`` or ``slam_launch.py`` | ``ros2 launch roverrobotics_navigation navigation.launch.py`` or ``slam.launch.py`` |
  | ``ros2 launch roverrobotics_driver ps5_controller.launch.py`` or ``ps4_controller.launch.py`` | ``ros2 launch roverrobotics_input_manager ps5_controller.launch.py`` or ``ps4_controller.launch.py`` |

- **Settings moved with them:** robot configs to ``roverrobotics_bringup/config/robots``, ``accessories.yaml`` to ``roverrobotics_bringup/config``, button maps and ``topics.yaml`` to ``roverrobotics_input_manager/config``, Nav2, SLAM and robot_localization settings to ``roverrobotics_navigation/config``.
- **The robot launch files share one ``common/robot.launch.py``,** and the PS4 and PS5 ones one ``controller.launch.py``. A ``joy_manager`` block now works in every robot's config; before, only the MAX and the Rover Pro read it. The MITI's turn speed moved from ``miti_teleop.launch.py`` to ``miti_config.yaml``, with the same value.
- **Nav2 plans with your robot's size** when you pass ``robot:=<name>`` to ``navigation.launch.py``. See [Navigation and SLAM](docs/navigation.md).
- **``display.launch.py robot:=<model>``** shows any robot model and replaces the ``display_<robot>.launch.py`` files. The models are grouped by family, for example ``urdf/max/max_150.urdf``.
- **``save_map.sh``** saves a map from the command line: ``ros2 run roverrobotics_navigation save_map.sh <name>``.
- **New ``roverrobotics`` metapackage** that depends on all the others, so ``colcon build --packages-up-to roverrobotics`` builds everything for a robot.
- **[CONTRIBUTING.md](CONTRIBUTING.md) and pre-commit checks** for anyone changing the code. CI runs the same checks.
- **The README is split** into ``docs/`` and this changelog.

## December 2026

This release brings full support for the Rover Pro's power board, firmware 2.0.4 to 2.0.9 (BuildNO 20004 to 20009), and makes the Rover Pro use the board's own closed-loop speed control on firmware 2.0.9. It adds detailed Rover Pro status on ``/diagnostics`` and a one-command health check, a battery voltage that is right and a charging status from the dock, PS5 flipper control, and a set of safety changes: the robot no longer drives off on an old command after a link loss or a board restart, a NaN or out-of-range command stops the robot instead of driving it, and protection limits are never changed without permission. Firmware 2.0.9 itself is released in the [roverpro-firmware](https://github.com/RoverRobotics/roverpro-firmware/releases) repository. Every change was tested in unit tests against a simulated power board and on a Rover Pro on a stand, on concrete and on a rubber mat.

### Highlights

- **Firmware closed loop on 2.0.9, automatically.** ``control_mode: auto`` (the shipped value) runs the board's own speed controller on firmware 2.0.9 and keeps open loop on 2.0.8 and older. Slow driving and slow turns in place are smooth: on concrete at 0.2 rad/s the tracks no longer stick or read zero, and no reading passes 0.09 m/s. See [Control modes](docs/rover-pro.md#control-modes) under [Rover Pro](docs/rover-pro.md).
- **Know which firmware a robot runs.** The startup log, the read-only parameters ``firmware_build`` and ``firmware_version`` (for example ``"2.0.9"``), the ``~/get_robot_info`` service and ``/diagnostics`` all report it. See [Which firmware does my robot run?](docs/rover-pro.md#which-firmware-does-my-robot-run).
- **One-command health check.** ``ros2 run roverrobotics_driver rover_pro_doctor`` prints every Rover Pro subsystem (link, board, firmware, controller, each track, flipper, battery, thermal, safety, teleop, odometry, polling), worst first, with what to check.
- **No drive-off after a link loss or a board restart.** After the serial link drops, the board restarts, a firmware setting is written or the control mode changes, commands are ignored until a zero command arrives or the command stream goes quiet. A held stick or a queued command can no longer move the robot by surprise.
- **Battery voltage you can trust.** The Rover Pro voltage was about twice the real value; it is now measured per battery section with calibration values from a multimeter check, and reports unknown instead of a stale or start-up value. The charging status comes from the dock's own signal.
- **PS5 flipper control** on L2/R2, with the speed step shown on the controller's LEDs.
- **Shipping limits on.** 1.5 m/s and 4.84 rad/s top speed on every command source; the PS5 reaches 1.10 m/s and 4.84 rad/s.

### Bug fixes

- **Fixed a NaN or very large command driving at full power.** The motor command was converted to an integer before it was limited, so NaN or a huge value became full reverse (and a huge flipper command full lift). It is now limited first, and a non-finite command stops the robot.
- **Fixed a factory reset of the firmware parameters relaxing protection limits.** A reset also loaded the default protection limits into the board, and the driver later wrote them back after a restart, without ``allow_firmware_protection_params``. A factory reset now needs that permission, and protection limits are never written without it.
- **Fixed a sign typo in the host feed-forward settings reversing the robot.** Start-up values are now range-checked the same way as values set at run time; a bad value is refused with an error and the default is used.
- **Fixed the Rover Pro battery voltage reading about twice the real value.**
- **Fixed charging being guessed from a current reading that never sees the charger.** The charging status now comes from the dock register.
- **Fixed a partly sent serial frame being left on the line** after a write timed out; it is now discarded, and dropped frames are counted on ``/diagnostics``.
- **Fixed the controller drop-out stop dying silently** on an unexpected error in its reader; it now logs and keeps running.
- **Fixed rejected commands counting as silence** for the emergency stop, the stall hold and the post-recovery hold, so a NaN stream or commands sent before the first board reply can no longer release a hold.

### Improvements

- **Rover Pro firmware 2.0.4 to 2.0.9 supported,** each identified at every connection by its build number and parameter layout. The firmware parameters in ``pro_config.yaml`` are written to the board and range-checked against that firmware's limits.
- **Detailed Rover Pro ``/diagnostics``:** 13 statuses with the firmware's own telemetry, the reason when the robot holds still, and an aggregator configuration.
- **``fw.cl_flags`` 15 on firmware 2.0.9** (low-speed stick-slip handling and the direction-signal filter); 2.0.8 keeps 3.
- **Optional setpoint dither** (``pro_setpoint_dither``, off by default): the board takes speed in steps of 0.02 m/s per side, so a slow turn is rounded; the dither makes the average match the command.
- **Per-robot battery calibration** parameters (``battery_volts_per_count_a`` / ``_b``).
- **Tests on every pull request:** 159 protocol tests against a simulated power board, 58 diagnostics tests, the config checks, and all input-manager tests now run in CI.

### Upgrading a Rover Pro

Update the firmware and this driver together. Robots on firmware 1.0.9 or 2.0.0 lose the flipper calibration when 2.0.9 is flashed with a PICkit and need the flipper recalibrated afterwards; see [Updating the firmware](docs/rover-pro.md#updating-the-firmware) under [Rover Pro](docs/rover-pro.md) and the firmware repository's [upgrade guide](https://github.com/RoverRobotics/roverpro-firmware/blob/release/2.1/docs/upgrading-to-2.0.9.md). Other robots are not affected by the Rover Pro changes; the shared emergency-stop and serial-link changes behave as before for them.

## November 2026

This release follows the October release. It adds test worlds for the robots and then moves the simulation into its own repository, Rover Land, fixes the MAX model and the driver's declared dependencies, and runs a CI workflow with unit tests on every pull request.

### Highlights

- **Simulation now lives in its own repository, [Rover Land](https://github.com/RoverRobotics/rover_land).** The ``roverrobotics_gazebo`` package moved there with its history and the same package name; Rover Land fetches this repository for the robot models. See [Simulation with Gazebo](docs/simulation.md).
- **Rover Land test worlds:** a proving ground, a farm, a warehouse, an apartment and a city, with a world launcher, a world generator and moving tracks on the Rover Pro model.
- **CI on every pull request.** A GitHub Actions workflow builds the packages and runs the unit tests: drive kinematics, the PID, the VESC protocol, motion control, the config checks and the teleop.

### Bug fixes

- **Fixed ``max.urdf``.** It held an early copy of the MITI model (robot name ``rover_miti``) and pointed at a mesh that does not exist. It now includes ``max_150.urdf``, the MAX with 15 in wheels, so the old file name still loads the right robot.
- **Fixed missing run-time dependencies.** The launch files use ``robot_state_publisher``, ``joint_state_publisher``, ``xacro``, ``joy_linux``, ``roverrobotics_input_manager`` and PyYAML, but ``package.xml`` did not list them, so rosdep did not install them. They are now declared.

### Improvements

- **Navigation2 install command** in [Navigation2 and Slam Toolbox](docs/navigation.md): Navigation2, SLAM Toolbox and robot_localization are optional and not installed by rosdep, and ``navigation_launch.py`` fails without them.
- **LICENSE and NOTICE name the copyright owner,** Rover Robotics Inc.

## October 2026

This release follows the September release. It reports the robot's state on the controller's light bar and rumble, publishes why the robot will or will not move on ``/diagnostics``, stops the robot when the controller goes out of range, fixes a driver freeze on ROS 2 Jazzy, corrects the battery current reading, moves the controller emergency stop to Cross, verifies the MAX 130 drive update on ROS 2 Jazzy, adds GPS to the jazzy branch and adds a beginner guide to this README. It also stops the controller's D-pad at the speed limit and keeps load sag from setting off the battery warning. Every change listed here was tested on hardware before release.

### Highlights

- **The controller shows what the robot is doing.** Its light bar and rumble report driving, both emergency stops, a lost link, a silent motor controller, and both batteries, so an operator can watch the robot instead of a screen. See [What the controller tells you](docs/usage.md#what-the-controller-tells-you).
- **The robot now says why it will not move,** on ``/diagnostics`` in the standard ROS format. A motor controller that stops answering used to be visible only in the driver's standard error stream, so a robot with a dead wheel looked healthy on every topic.
- **The robot stops when the controller goes out of range.** Within 0.5 s of the controller's last report, instead of driving on for up to 15 s.
- **No driver freeze on ROS 2 Jazzy.** The driver now runs on the single-threaded executor.
- **MAX 130 drive update verified on ROS 2 Jazzy,** with the same stand and ground results as on Humble. See [MAX 130 drive update](#max-130-drive-update) under [Release Notes — September 2026](#september-2026).
- **GPS on the jazzy branch,** a u-blox ZED-F9P run by its own service.
- **The IMU keeps itself running, and never stops the robot.** It has its own service, which clears its serial port before every start, waits for it at boot, restarts it if it goes quiet and says when the sensor needs its power removed.
- **A sensor that dies no longer stops the robot driving.** The LiDAR and camera are restarted in place instead of shutting the robot software down.
- **Steadier IMU timing.** The longest gap between IMU messages drops from 0.72 s to 0.096 s, so anything that reads the IMU sees a far more even stream.
- **Releasing the emergency stop no longer re-applies a held command.** The robot waits for the control to return to neutral, or for the command stream to stop, before it will drive again.
- **An engaged emergency stop now holds the wheels** instead of letting them turn freely once they have stopped.
- **The driver no longer shuts down at startup** when the motor controllers have not sent their first data yet.
- **Beginner guide** for installing, driving and changing a setting without prior ROS knowledge.
- **The D-pad stops at the speed limit.** A press past the limit is refused with two taps, and full stick always reaches the limit exactly.
- **Driving no longer sets off the battery warning.** The controller reads the robot battery with the motors at rest, so load sag on a battery that is only low no longer looks critical.

### Bug fixes

- **Fixed a dead sensor taking the robot down with it.** Any accessory that exited used to shut the whole robot software down, so losing the IMU cost about 10 s with no driving. The LiDAR and camera are now restarted in place, and the IMU has its own service.
- **Fixed the IMU driver never recovering a sensor that goes away while running.** It caught every read failure and carried on publishing nothing, so a sensor unplugged or wedged mid-run left the topic silent indefinitely. It now gives up after about 3 s of failed reads and lets its service restart it, with the serial port cleared first.
- **Fixed the IMU driver's startup retry, which could never succeed.** Its second and later attempts failed on an unrelated error that also hid the real cause in the log. A sensor whose port is not ready yet now gets six real attempts, two seconds apart.
- **Fixed the emergency stop release re-applying a held command at full torque.** Releasing the stop cleared the stop but left the previously commanded velocity in place, and the acceleration ramp only ever ramps down, so the next control cycle applied the full pre-stop command. An emergency stop does not make an operator let go of the stick. The release now clears the stored command and waits for the operator to let go, which is accepted either as a command near neutral or as the command stream stopping - covering a keyboard, a gamepad, and a controller attached to the robot alike.
- **Fixed an engaged emergency stop letting the wheels turn freely.** On the CAN robots the stop braked the wheels and then, as soon as they read zero, switched the motors to a released state, while the stop stayed latched so the operator could not brake with the motors either. A robot stopped on a slope could roll away. The brake is now held for as long as the stop is engaged. This costs nothing: a stationary motor generates no voltage, so holding draws no current.
- **Fixed the driver shutting down when it had no data yet at startup.** The driver comes up with the machine, and a check that found no motor-controller data would log a fatal error and shut the whole robot software down, costing a restart cycle on boots where the timing went the wrong way. It now waits ``boot_grace_sec`` for the first message. A loss of data after the robot has started talking is still reported immediately, so nothing about the stale-data protection changed. The same change also fixed four places that shut the node down and then carried on to use the data anyway.
- **Fixed ``battery_status.current`` decoding.** The motor controller's input current was read as unsigned with ten times too small a scale; it is now signed and correctly scaled, so it reads negative while the motor regenerates.
- **Removed false charging reports.** The CAN robots derived CHARGING from that motor current, which a charger never passes through; ``power_supply_status`` is now UNKNOWN on them.
- **Fixed the robot driving on when the controller goes out of range.** The joystick driver kept repeating the last stick position after the Bluetooth link stalled, for 14.6 s in a test at 1.25 m/s, until Linux declared the controller disconnected. The input manager now stops the robot 0.5 s after the controller's reports stop, and waits for centred sticks before driving again. See [When the controller goes out of range](docs/usage.md#when-the-controller-goes-out-of-range).
- **Fixed a silent motor controller being invisible outside the robot.** The control loop already held every motor stopped when a motor controller's feedback went stale, and reported it only on its standard error stream. Two disconnected motor controllers left the robot refusing to move while every ROS topic looked normal. It is now on ``/diagnostics``, with the age of each motor controller's last report, and the controller goes magenta.
- **Fixed the out-of-range stop re-arming itself.** Driving resumed once the sticks read centred, but after a controller powers off and on, the joystick driver reports a stick that is still held as centred until it next moves. A controller held forward through a dropout therefore satisfied the check, and the robot would take the full command the moment the stick twitched. Re-arming now requires a deliberate press of the reset button.
- **Fixed a crash on a short joystick message.** A ``/joy`` message with fewer axes or buttons than the controller mapping expects killed the input manager, which also stops the out-of-range protection. Out-of-range entries now hold their last value and warn once.
- **Fixed the driver freezing on ROS 2 Jazzy.** Jazzy's multi-threaded executor can permanently stop running a callback group ([ros2/rclcpp#3240](https://github.com/ros2/rclcpp/issues/3240)); the driver then stays alive but publishes nothing and ignores ``/cmd_vel``. It happened within a minute on every start under ``rmw_zenoh``, and is rarer with Fast DDS. The driver now uses the single-threaded executor. All its callbacks were already in one callback group, which runs them one at a time, so nothing ran in parallel before either and the robot drives the same.
- **Fixed the D-pad raising the speed past its limit.** ``max_lin_speed`` and ``max_ang_speed`` capped the published command but not the D-pad multiplier, so once the robot was at its limit each further press raised the multiplier with nothing to show for it, and the operator then had to press down several times before the robot slowed. A press that would go past the limit is now refused with two taps on the controller. A clipped turn command now reports itself too; only a clipped speed command did.
- **Fixed full stick getting stuck below the speed limit.** The D-pad moves the multiplier in fixed steps and stops at zero, so pressing it all the way down and back up put the multiplier on a different set of steps, and the step that would have reached the limit then overshot it and was refused. On a MITI limited to 1.5 m/s, full stick stayed at 1.25 m/s. A press that would overshoot now lands exactly on the limit, and only a press made at the limit is refused.
- **Fixed driving setting off the critical battery warning.** The robot battery level comes from the pack voltage, which dips under load, so on a battery just under the 25% warning, driving read below 10% and the controller switched to the critical buzz every 10 s, then back once the robot stopped. Braking does the opposite and can briefly hide a low battery. The controller now reads the level only after the sticks have been still for 3 s and holds the last reading while driving.

### Improvements

- **GPS on the jazzy branch.** A u-blox ZED-F9P switched on and off in ``accessories.yaml`` (``ublox_gps_node``) and run by its own service, so a GPS that drops out never stops the robot. See [GPS (jazzy branch)](docs/sensors.md#gps-jazzy-branch) under [Adding Sensors](docs/sensors.md).
- **Beginner guide.** [New here? Start with this](docs/getting-started.md) walks through installing, driving, everyday commands and changing a setting without prior ROS knowledge, and [Adding Sensors](docs/sensors.md) gives step-by-step setup and checks for the BNO055 IMU, RPLIDAR S2, SICK multiScan136, GPS and RealSense.
- **Lower processor load from the controller.** The joystick driver published about 311 messages a second, which cost the input manager 72% of a processor core for no benefit, since the control loop runs every 30 ms. Coalescing them to 50 Hz more than halves it, to 32%, and nothing about driving changes.
- **Package version 1.1.0** on every package, with a current maintainer.
- **Removed the unused ``diagnostics_frequency`` setting** from every robot config.
- **No build warnings on Jazzy** from the deprecated ``rcppmath`` rolling-mean name; Humble keeps the name it supports.

### Steadier IMU timing

The IMU was asking the sensor for a reading every 10 ms while each reading took about 20 ms, so the read loop had no spare time at all. A single serial read that timed out cost 100 ms and the loop could never catch up, so those timeouts accumulated: the worst gap measured between IMU messages was **0.72 s**, with 279 gaps over 0.1 s in a 150 s sample, on a robot with nothing wrong with it.

``data_query_frequency`` is now **40** instead of 100, which leaves the loop time to recover, and ``uart_timeout`` is **0.03** instead of 0.1, which is still about five times what the reading actually needs. Measured afterwards on two robots: **worst gap 0.096 s, and no gap over 0.1 s** across 11,636 messages, with no failed reads and no driver restarts.

The trade is deliberate and worth understanding. The published rate falls from about 49 to about 39 messages per second and the typical gap doubles from 16 ms to 32 ms, in exchange for the worst case improving roughly sevenfold. For anything that fuses the IMU, the occasional 0.72 s hole was the problem, not the average rate.

Two warnings if you are tempted to tune these. Raising ``data_query_frequency`` back up does not give you a faster IMU: it removes the loop's spare time and brings the long gaps back. And lowering ``uart_timeout`` to 0.02 **breaks the sensor** - measured at 6.3 messages per second, gaps over 8 s, repeated read failures and the IMU node restarting itself. 0.03 is close to the floor.

Validated on two MITI robots with the same sensor and cabling. The cause is in the read loop rather than in any particular robot, so the same settings should suit the others, but they have not been measured there.

### Changes to be aware of

- **The controller emergency stop moved to Cross (✕),** and Circle (○) now releases it; Triangle no longer does anything. Tell anyone who drives the robots.
- **The IMU no longer starts with the robot software.** It has its own launch file, ``imu.launch.py``, started by ``rover-bno055.service``. It is still switched on and off in ``accessories.yaml`` as before. If you launch the robot software by hand without that service, start the IMU with ``ros2 launch roverrobotics_driver imu.launch.py``.
- **Releasing the emergency stop no longer drives immediately if a control is still held.** The robot waits for the control to be centred, or for the command stream to stop, and says so in its log. Tell anyone who drives the robots: after releasing the stop, let go and push again.
- **An engaged emergency stop now holds the wheels.** They can no longer be pushed by hand, or roll on a slope, while the stop is latched. Releasing the stop releases the wheels as before.
- **Releasing an out-of-range stop needs a button press.** After the controller comes back, the robot stays stopped until the reset button (Circle) is pressed. Centred sticks are no longer accepted, because a held stick can read as centred after the controller power-cycles. Tell anyone who drives the robots.
- **New topic ``/diagnostics``.** Published at 5 Hz by the driver. If you already run a diagnostics aggregator, the driver's status appears under ``roverrobotics_driver: drivetrain``.
- **The controller light bar and rumble need write access to the controller,** granted by the install scripts' udev rules to the ``plugdev`` group. On a robot set up before this release, re-run ``setup_rover.sh`` or the feature stays off with one line in the log.
- **``power_supply_status`` is UNKNOWN on the CAN robots,** instead of FULL, DISCHARGING or NOT_CHARGING derived from one motor's current. Monitoring that keyed on those values should use ``percentage`` and ``voltage``.
- **The D-pad stops at the speed limit.** Every robot has a limit, from its own ``joy_manager`` block or from ``topics.yaml``. Pressing D-pad up at the limit now only gives two taps, and partial stick can no longer be made faster by pressing past it.
- **The battery warning on the controller lags while driving.** The level is held from the last time the robot rested for 3 s, so a battery that drops during a long continuous drive shows it at the next pause rather than immediately.

### Known issues

- Charging is not reported on the CAN robots, which have no battery current sensor: ``power_supply_status`` is UNKNOWN, and ``battery_status.current`` is one motor controller's input current, not the battery's (see the ``battery_status`` section).
- With Fast DDS, or with Cyclone DDS set up by hand, losing the WiFi can stop all ROS traffic on the robot until the WiFi returns. Cyclone DDS set up by ``setup_rover.sh --with-cyclone`` does not have this problem; Fast DDS has not been tested for it.

### Development timeline

A dated record of the work in this release, for reference.

| Date | Work | Verified on |
| --- | --- | --- |
| 2026-10-01 | Verified the MAX 130 drive update on ROS 2 Jazzy: stand speed sweep and pivot, ground speed hold with tape measure, pivots, arcs, forward-to-pivot, and two recorded controller drives, one with the commands logged. Added the beginner guide and the step-by-step sensor setup to this README. | MAX 130 on an Orin Nano, JetPack 7: stand 99.6 to 100.2% at 0.1 to 0.8 m/s; tape 3.02 m for 3.0 m commanded, odometry −0.5%; pivot 102%; arc 99%; stops after a quick stick release 0.46 to 0.86 s from up to 1.87 m/s; top speed held at the 1.875 m/s controller limit |
| 2026-10-01 | Fixed the ``battery_status.current`` decoding (signed, correct scale) and set ``power_supply_status`` to UNKNOWN on the CAN robots, which cannot detect charging. Removed the unused ``diagnostics_frequency`` setting from every robot config. Set every package to version 1.1.0 with a current maintainer. Removed the build warnings on Jazzy from the deprecated ``rcppmath`` rolling-mean name, keeping Humble on the name it supports. Moved the controller emergency stop to Cross, with Circle to release it. | MAX 130 on a stand, ROS 2 Jazzy: published ``current`` equal to the motor controller's own report, +0.4 to +0.5 A driving and −0.1 A while braking (the old decoding turned that −0.1 A into 655 A); ``power_supply_status`` UNKNOWN throughout. Controller emergency stop on a PS4 controller: Cross engaged and Circle released it on every press, within 10 ms. Driver builds without warnings on ROS 2 Humble and Jazzy |
| 2026-10-02 | Added the GPS (jazzy branch) and verified on hardware: a cold power-up with the driver answering its first command, a stop when motor controllers go silent, the wheel revolution count, the turn settling after a pivot, and the robot software surviving a loss of WiFi with Cyclone DDS set up by the install scripts. | MAX 130 and MITI on ROS 2 Jazzy, Orin Nano: driver moving the wheels 0.14 to 0.16 s after its first command after power-up; with two motor controllers disconnected all wheels held stopped within 0.75 s; tachometer 10.00 to 10.02 revolutions for 10 counted by eye; 0.55 degree settle after a pivot; no gap in controller or odometry messages with the WiFi off for 20 s (ROS 2 Humble too) |
| 2026-10-05 | Reproduced the ROS 2 Jazzy executor freeze (ros2/rclcpp#3240) and fixed it by moving the driver to the single-threaded executor. | MITI on a stand, Orin Nano, ROS 2 Jazzy: with commands at 100 Hz, the multi-threaded driver froze in 4 of 4 runs under rmw_zenoh, the single-threaded driver in none; Fast DDS and Cyclone DDS unaffected either way; the same scripted drive with both executors gave the same starts, stops (0.14 to 0.34 s, no reverse duty), steady speed (100.7 to 101.5%) and currents |
| 2026-10-06 | Measured the robot driving on with a controller out of range and added the controller link check to the input manager. Added ``pairable on`` to the controller pairing steps, after a PS5 paired without its pairing being saved and was refused. | MITI on a stand, Orin Nano, ROS 2 Jazzy: before, 14.6 s of driving at 1.25 m/s after the last controller report (PS4); after, the wheels stopped 0.84 to 0.90 s after the last report with a PS4 and a PS5 going out of Bluetooth range, and 0.72 s after a PS5 was unplugged from USB (0.5 s detection plus braking), with no stick command passed on while the link was down and no false stop in idle pauses of up to 149 s |
| 2026-10-08 | Moved the IMU out of the accessories launch into its own launch file and service, with the serial port cleared before every start, a wait for an IMU that appears late, a restart if the topic goes quiet and a plain message when only removing the sensor's power can help. Fixed the IMU driver's startup retry, which could never succeed, and made it give up and let the service restart it after a run of failed reads instead of publishing nothing. Changed the remaining accessories to restart in place rather than shut the robot software down. | MITI on an Orin AGX, ROS 2 Humble: killing the IMU process cost 10 s with no driving before and none after, the driver's restart count unchanged. Cold boot twice: IMU configured once, ``/imu/data`` 45 to 54 Hz, odometry 15.000 Hz, camera 14.99 Hz. Booted with the IMU unplugged: driver 0 restarts, odometry 15.001 Hz, robot fully drivable, retry bounded to one attempt per 30 s. Plugged the IMU in with the robot running and gave no command: publishing 2 s later. Serial port taken away under the running driver: it gave up 3.0 s later and was publishing again 11.1 s after the port vanished, with one restart. Against a port that never answers: six retries two seconds apart, each reporting the real cause |
| 2026-10-09 | Fixed three faults in the emergency stop and startup paths. Releasing the stop no longer re-applies a command the operator is still holding: the stored command is cleared and driving waits for the control to be centred or for the command stream to stop. An engaged stop now holds the wheels instead of releasing them once they read zero. The driver no longer shuts the robot software down when the motor controllers have not sent their first data yet, with a new ``boot_grace_sec`` window that applies only before the first message ever arrives. | MITI on an Orin AGX, ROS 2 Humble, wheels clear of the ground. Release gate, driven from a remote operator's gamepad through a cloud dashboard: across 14 stop-and-release cycles it refused 12 commands that would previously have been applied at full torque, and both of its release conditions occurred in normal use - 5 cleared by a centred command, 7 by the command stream stopping; the longest refusal was 3.0 s while the stick was held, and 5 to 50 ms when it was not; the wheels were confirmed stopped throughout; 0 driver restarts. Held brake: the motor controllers' indicators stay lit while the stop is engaged and go out when it is released. Startup window: a cold power cycle showed the first data arriving 16 ms after the check, with no fatal error and no restart, where previously that timing lost about 8 s and a restart cycle; with no motor-controller data at all it still reported the fault after 5.0 s and behaved exactly as before; a late connection 3 s after start recovered with 0 restarts. |
| 2026-10-09 | Steadied the IMU's timing: ``data_query_frequency`` 100 to 40 and ``uart_timeout`` 0.1 to 0.03 in ``accessories.yaml``, so the read loop has time to absorb a slow reading instead of falling permanently behind. | Two MITI robots, measured by differencing the timestamps the IMU itself puts on each message, cross-checked against arrival times. Before: 49.4 messages per second, worst gap 720 ms, 279 gaps over 100 ms in 150 s. After: 38.8 per second, worst gap 96 ms, no gap over 100 ms across 11,636 messages, no failed reads and no restarts; the second robot agreed to within 0.1 ms on every percentile. Intermediate settings were measured too: leaving the timeout at 0.1 and only lowering the rate halved the worst gap to 240 ms, so the timeout is the dominant term; and 50 with a 0.02 timeout broke the sensor outright at 6.3 per second with gaps over 8 s. |
| 2026-10-14 | Added the controller light bar and rumble: driving and idle, both emergency stops, the out-of-range stop, a dead driver, both batteries and a stack that is no longer running, with a matching set of taps and buzzes. Hardened the out-of-range stop to require the reset button rather than centred sticks, after measuring that a held stick reads as centred once the controller has power-cycled. Guarded the controller mapping against a short ``/joy`` message, which used to kill the input manager and with it the out-of-range protection. | MITI on a jack, Orin Nano, ROS 2 Jazzy, PS4 controller over Bluetooth: every state seen or felt on the pad. Held stick through a controller power-cycle reported ``+0.00`` for 4.7 and 7.0 s in two runs before jumping back to ``+0.97``; after the change the robot stayed stopped for 16 s until the reset button was pressed, with no command published in between. Link quality measured while walking out of range: 50 to 175 ms report gaps for about 30 s before the link dropped |
| 2026-10-15 | Published why the robot will or will not move on ``/diagnostics``, including the age of every motor controller's last report and a single field naming what is blocking motion. Removed the stop-gap ``/robot_health`` topic it replaced. Coalesced the joystick driver's output to 50 Hz. Added the controller's own battery to the light bar, read from the kernel's power-supply entry. | MITI on a jack, Orin Nano, ROS 2 Jazzy: one motor controller unplugged, ``level`` ERROR with ``motion_blocked_by=stale_vesc`` in the same second as the driver's own decision, the controller magenta until it was reconnected, then OK again; the per-motor ages showed two controllers silent (372 and 376 ms) where the summary named one. ``/robot_status`` unchanged at 33 values. ``/joy`` 311 to 34 Hz and the input manager 72% to 32% of a processor core. Controller battery warning fired on its own at 15%. Adaptive triggers confirmed on a DualSense; the emergency stop reset was re-tested and does not re-apply a stored command |
| 2026-10-19 | Stopped the D-pad at the speed limit: a press that would raise the multiplier past ``max_lin_speed`` or ``max_ang_speed`` is refused, with two taps on the controller, and a clipped turn command now reports itself as a clipped speed command did. | MITI on an Orin Nano, ROS 2 Jazzy, limits 1.5 m/s and 2.5 rad/s, driven on 2026-10-20: full stick reached 1.5 m/s and 2.5 rad/s, a D-pad up press at the limit was refused with two taps, 0 driver restarts |
| 2026-10-23 | Made a D-pad press that would overshoot the speed limit land on it instead of being refused, after full stick was found stuck at 1.25 m/s on a robot limited to 1.5 m/s. Made the controller read the robot battery level only with the motors at rest, after driving set off the critical battery buzz on a battery just under the low warning. | MITI on a jack, AGX Thor, ROS 2 Jazzy with rmw_zenoh, PS5 controller over Bluetooth, limits 1.5 m/s and 2.5 rad/s. D-pad: before, full stick peaked at 1.25 m/s in four of four pushes after the D-pad had been pressed to zero and back; after, with the D-pad pressed down six times and then up until refused, full stick gave 1.50 m/s in three of three pushes and full turn 2.50 rad/s in three of three, with no command mixing speed and turn. Battery, pack at 36.0 V (24.7%): before, the critical buzz every 10 s while driving; after, only the low buzz every 30 s. Both changes also checked against a simulated press sequence and clock. The input manager is the same Python on Humble but has not been run on a Humble robot |

## September 2026

This release is a reliability and driving-quality update for every CAN robot (Mini, MITI, MAX and MEGA). It makes wheel speed and odometry correct, fixes a runaway-wheel defect, makes stops smooth and battery-safe, adds a controller emergency stop and battery calibration, and brings the Humble and Jazzy branches to the same driver code. The MITI also gains accurate low-speed driving with feedforward wheel control. Every change listed here was tested on hardware before release.

### Highlights

- **Correct speed and odometry on every robot.** Wheel speed was under-reported by 10% on the Mini and MITI and by 40% on the MAX and MEGA. It is now exact, and odometry measures true distance.
- **Accurate, smooth low-speed driving on the MITI.** Low-speed wheel speed is now read correctly, and feedforward wheel control gives launches without overshoot, faster pivots and the quietest drive of all settings tested. See [MITI drive update](#miti-drive-update) below.
- **Smooth, battery-safe stopping.** A new braking band removes the jolt at the end of a stop and keeps regenerative braking within what the battery accepts, including from full speed.
- **Emergency stop on the controller.** Circle stops the robot; Triangle resets it. Works on PS4 and PS5 controllers. The buttons moved to Cross and Circle in October; see [Release Notes — October 2026](#october-2026).
- **Retuned motor control.** New PID gains for the Mini, MITI and MAX, tuned on hardware with the corrected speed feedback.
- **Battery percentage from a calibrated voltage,** configurable per pack, with 0% set above the battery protection cut-off.
- **One driver for Humble and Jazzy.** Both branches carry identical driver code and configs.

### MITI drive update

These changes are opt-in per robot. They are enabled on the MITI, and can be enabled on other robots after the same calibration.

- **Low-speed speed reading.** Below their *Hall Interpolation ERPM* setting (default 500) the VESCs reported about half the real wheel speed, so the MITI drove up to 2.2 times too fast at low speed and odometry came up 32% short. With the setting at 50, odometry is within 0.5% of a tape measure at 0.2 m/s. See [Speed feedback at low speed](docs/configuration.md#speed-feedback-at-low-speed).
- **Feedforward wheel control** with battery-voltage compensation, a turn assist, a launch hold and low-speed handling. On the ground it held steady speed to about 1% of the command and launched with at most 2% overshoot. See [Feedforward and launch control](docs/configuration.md#feedforward-and-launch-control).
- **Turn rates that match the command.** ``wheel_base`` is now the effective track width, 0.60 m, so pivots and arcs reach about 90% of the commanded rate (66% before) and wheel odometry yaw matches the IMU. See [Kinematics](docs/configuration.md#kinematics).
- **Required on every MITI:** set *Hall Interpolation ERPM* to 50 and enable CAN status 5 on each VESC in VESC Tool, then write the configuration. The new MITI gains are tuned for this setting.

### MAX 130 drive update

These changes are opt-in and enabled only in ``max_130_config.yaml``; the MAX 150 and every other robot drive as before. All values were measured on a MAX 130 without payload.

- **Calibrated geometry.** Effective wheel radius 0.155 and effective track width 0.90 m: the robot now drives 3.015 m on the tape for 3.0 m commanded, and pivots and arcs reach 98 to 103% of the commanded turn rate (53% and 49% before). See [Kinematics](docs/configuration.md#kinematics).
- **Feedforward with lower gains.** Calibrated at 40.3 V; steady speed at 100% of the command, with about half the duty ripple of the PID alone. See [Feedforward and launch control](docs/configuration.md#feedforward-and-launch-control).
- **Arcs and pivots that hold their rate.** The PID correction no longer leaks away (``ff_correction_decay``), and a stale correction is cleared at once (``ff_correction_release``): no forward creep before a pivot and no speed dip after a turn.
- **Firm, consistent stops.** ``brake_band_duty`` 0.20 with ``brake_momentum_carry``: every stop now follows the band, about 0.9 s from 2.2 m/s, where before some stops were soft (1.8 s) and others hard. See [Stopping and braking](docs/configuration.md#stopping-and-braking).
- **Gentle starts and turns.** ``max_linear_acceleration`` 1.5 and ``max_angular_acceleration`` 4.0: launch current fell from about 30 A to 16 A (median) and pivot-start current from 37 A to 21 A. Stops are unchanged. See [Velocity handling](docs/configuration.md#velocity-handling).
- **Controller limits.** Full stick gives 1.25 m/s and 1.25 rad/s, and the D-pad raises both to at most 1.875 in two presses. See ``/cmd_vel`` under [Published Topics and Units](docs/topics.md).
- **Required:** *Hall Interpolation ERPM* 50 on every VESC, and ``max.launch.py`` and ``max_teleop.launch.py`` both pointing at ``max_130_config.yaml``.
- **Same on Jazzy (October).** The Jazzy branch carries identical MAX 130 code and settings, and was verified on a MAX 130 with an Orin Nano on JetPack 7: the same stand and ground results as on Humble.

### What's new

- **Braking band** (``brake_band_duty``, ``brake_band_rpm``, ``rpm_per_duty``). Bounds how hard the wheel controller may brake a rolling wheel. Enabled on the MAX 130 and MAX 150; off by default elsewhere. See [Stopping and braking](docs/configuration.md#stopping-and-braking).
- **Feedforward** (``ff_rpm_per_duty``, ``ff_static_duty``, ``ff_turn_duty``, ``ff_calibration_voltage``, ``low_speed_trust_rpm``) and **speed smoothing for the PID** (``wheel_speed_filter``). Enabled on the MITI. See [Feedforward and launch control](docs/configuration.md#feedforward-and-launch-control).
- **Tachometer speed source** (``use_tachometer_speed``), an optional fallback that reads wheel speed from the VESC tachometer (CAN status 5).
- **Battery calibration** (``battery_cells``, ``battery_max_cell_voltage``, ``battery_min_cell_voltage``, ``battery_voltage_multiplier``) and ``power_supply_status`` on ``battery_status`` (Rover Pro only; UNKNOWN on the CAN robots). See [Battery](docs/configuration.md#battery).
- **Configurable rest release** (``rest_wheel_rpm``). The speed below which a stopped wheel is released, previously fixed in code.
- **Optional release hold** (``release_hold_s``). Keeps the motors braked briefly after the wheels read zero; off by default.
- **Controller emergency stop.** ``topics.yaml`` maps Circle to ``/soft_estop/trigger`` and Triangle to ``/soft_estop/reset`` (Cross and Circle since October). The input manager gained a button-to-``std_msgs/Bool`` topic type to support it.
- **Estop status topic.** ``/soft_estop/status`` publishes the current estop state as a latched ``std_msgs/Bool``.
- **Per-wheel joint states.** ``/joint_states`` now publishes each wheel's angle and true angular velocity.
- **Odometry reset.** Publish to ``/roverrobotics_driver/reset_odometry`` to zero the pose without restarting the driver.
- **Unit serial number.** A new ``serial_number`` parameter is published once, latched, on ``rover_<robot_type>/serial_number``.
- **Per-wheel trims** (``wheel_trim_fl`` / ``fr`` / ``rl`` / ``rr``) to balance a wheel that runs fast or slow.
- **Pose covariance parameters** (``pose_linear_covariance``, ``pose_yaw_covariance``) so sensor-fusion nodes weight wheel odometry correctly.
- **Command timeout and deceleration limit** (``cmd_vel_timeout_sec``, ``max_velocity_step``). The robot stops by itself if its velocity publisher goes quiet.
- **Controller speed overrides.** The PS5 launch accepts ``lin_increment``, ``ang_increment``, ``max_lin_speed``, ``max_ang_speed``, ``start_lin_throttle`` and ``start_ang_throttle`` so a robot can adjust its teleop feel without editing shared files.
- **Feedforward correction options** (``ff_correction_decay``, ``ff_correction_release``). Enabled on the MAX 130. See [Feedforward and launch control](docs/configuration.md#feedforward-and-launch-control).
- **Gentle start limits** (``max_linear_acceleration``, ``max_angular_acceleration``). Limit how fast forward speed and turn rate build up, without changing stops. Enabled on the MAX 130. See [Velocity handling](docs/configuration.md#velocity-handling).
- **Braking momentum carry** (``brake_momentum_carry``). Keeps a stop on the braking band when the robot is released while still speeding up. Enabled on the MAX 130. See [Stopping and braking](docs/configuration.md#stopping-and-braking).
- **Per-robot controller limits.** ``max_teleop.launch.py`` reads a ``joy_manager`` block from the MAX config, as ``pro_teleop.launch.py`` does for the Pro. See ``/cmd_vel`` under [Published Topics and Units](docs/topics.md).
- **Launch supervision.** Every robot launch ends when the driver or an accessory node exits, so the service restarts the whole stack cleanly instead of respawning one node in a half-working stack.

### Bug fixes

- **Fixed a wheel that could run away.** The driver stored motor commands in a four-element array indexed by VESC IDs 1 to 4, so the rear-right wheel's command was written past the end of the array. This could corrupt neighbouring data, send a wheel an unintended command, and trigger a false "no data from robot" shutdown.
- **Fixed wheel speed and odometry scale.** Electrical-to-mechanical RPM conversion was hardcoded for one motor type. It now uses the new ``motor_pole_pairs`` parameter (15.0 on the Mini and MITI, 10.0 on the MAX and MEGA) and was verified at a 1.000 ratio against measured distance on hardware.
- **Fixed the jolt and rocking at the end of a stop.** On most stops the wheel controller briefly commanded reverse duty to a wheel that was still turning, which plugged the motor. With the braking band enabled this no longer happens: in ground testing, reverse commands to a rolling wheel dropped from 54% of stops to none.
- **Fixed battery over-voltage when stopping from high speed.** Hard regenerative braking could open the battery's protection circuit and drive the bus from 42 V to over 72 V, after which the motors cut out and the robot coasted. With the braking band, stops from full speed peaked at 42 V in testing.
- **Fixed a stop being ignored when a planner sends a near-zero command.** A command such as ``1e-9`` from a navigation stack was not recognised as a stop, which disabled the release at rest. Commands below 0.001 are now treated as stops.
- **Fixed duty wind-up.** The accumulated wheel duty is now clamped to the motor limit, so a wheel that slipped or stalled can no longer build up seconds of hidden full-power command.
- **Fixed a clean restart after an emergency stop or command timeout.** Controller state is now cleared while stopped, so the robot does not jump when it resumes.
- **Fixed the command timeout depending on the wall clock.** It now uses a monotonic clock, so a time correction after boot can neither trigger nor disable it.
- **Invalid velocity commands are rejected.** ``NaN`` or infinite values are ignored and logged instead of being sent to the motors.
- **The driver now shuts down cleanly.** Worker threads are stopped and joined, the CAN socket is closed, and CAN reads time out, so stopping or restarting the service no longer hangs.
- **Fixed an undefined result from the VESC message parser** for unrecognised frames.
- **Fixed ``gear_ratio`` of zero** causing division by zero; values of zero or less are now treated as 1.0.
- **Fixed the control mode setting being ignored.** ``control_mode`` is now honoured, and ``OPEN_LOOP``, which would command full duty on the CAN robots, is refused with a warning.
- **Fixed odometry pose lag and yaw drift.** The pose is now integrated from instantaneous wheel speed, and yaw is wrapped to [-pi, pi].
- **Fixed the wheels running on after the driver stops.** The driver's last command was a driving command, so the motor controllers kept driving for about a second and then coasted. It now sends a brake to all four controllers on exit: on a stand at 1 m/s the wheels stopped in 0.26 s instead of 1.7 s.
- **Fixed ``estop_state`` being ignored.** The driver logged "Estop state is currently active" but the robot still drove. The configured state is now applied at startup.
- **Fixed a robot running on stale feedback.** If one motor controller stopped reporting, its wheel was controlled from a frozen speed reading. The driver now stops the robot when any controller is silent for 250 ms.
- **Fixed crash loops from configuration.** A whole number such as ``8`` instead of ``8.0`` in a robot config made the driver crash and restart continuously; numeric parameters now accept both.
- **Fixed a wrong CAN interface being reported as connected.** A ``device_port`` that does not exist is now reported as an error instead of a silent "Connected" with no motor commands sent.
- **Fixed ``/robot_info`` requests.** Requests on ``robot_info_request_topic`` now work; previously the estop reset triggered it instead.
- **Removed log flooding.** The command-timeout warning was printed every 2 seconds while idle (about 43,000 lines a day); it is now logged once per stop.
- **Removed the unused trim file on CAN robots.** ``/trim_event`` and ``~/robot.config`` had no effect on the Mini, MITI, MAX and MEGA wheel control; a malformed file could crash the driver, and building its path wrote into the ``HOME`` environment string. The per-wheel ``wheel_trim_*`` parameters replace it. The Rover Pro keeps its trim.
- **Hardened the VESC and CAN layer.** An unknown command type no longer terminates the driver, CAN write failures are reported, and the ``SET_CURRENT`` command is scaled in milliamps as the VESC expects.

### Improvements

- **Stable CAN interface naming.** All CAN configs now use ``rovercan``, a fixed name given to the USB-CAN adapter by a udev rule, so the driver can no longer bind to an unused onboard CAN controller after a reboot.
- **PS5 is the default controller** in every teleop launch. PS4 remains fully supported.
- **Deceleration tuned on hardware.** ``max_velocity_step`` is 0.75 on every robot; the earlier 0.05 made the robot coast after the stick was released.
- **Clearer startup logging.** The driver logs its gear ratio, pole pairs, control mode, braking settings and serial number at startup, and warns about invalid settings.

### Changes to be aware of

- **Retune custom gains.** Correcting the speed feedback changed the effective loop gain by about +11% on the Mini and MITI and +67% on the MAX and MEGA. Gains tuned against the old feedback should be retuned; the shipped gains already are.
- **MITI: set *Hall Interpolation ERPM* to 50 before using the new gains.** Do not combine it with the previous MITI gains (P 0.0007, D 0.00009): on a stand they produced large current swings.
- **MITI: ``wheel_base`` is now 0.60,** the effective track width rather than the 0.387 m between wheel centers. It depends on tyres and floor, so navigation should still fuse IMU yaw.
- **MAX 6.5 inch and 10 inch variants are no longer supported.** Their configs and URDFs were removed. The MAX is supported with 13 inch and 15 inch wheels.
- **``device_port`` is now ``rovercan``.** Manual installs must install the udev rule described under [Connection](docs/configuration.md#connection).
- **Re-run ``setup_rover.sh --with-service`` on existing robots.** The brake-on-exit needs the service to stop gracefully (``KillMode=mixed``, ``KillSignal=SIGINT``), which the updated install script sets; see [Troubleshooting](docs/troubleshooting.md). The service also restarts the stack when a node exits: a manual ``ros2 launch`` now ends instead of respawning the driver.
- **CAN robots now refuse to drive on stale feedback.** A motor controller that stops reporting brings the robot to a stop instead of letting it drive on.
- **Battery percentage is now configurable per pack** (see [Battery](docs/configuration.md#battery)). With the defaults a 10-cell pack still reads 0% at 34 V and 100% at 42 V. The MITI applies a 1.025 correction to the reported voltage, measured against a meter, so it reads slightly higher than before at the same pack voltage.
- **With the BNO055 enabled, use a ``bno055`` package with the startup-retry fix** (flynneva/bno055 pull request 85). Without it the IMU node can exit at boot before its serial port appears, and the stack restarts until the port is ready.
- **MAX 130: new gains assume feedforward.** P 0.0005 / D 0.000025 are tuned together with the MAX 130 feedforward. If you turn feedforward off, go back to P 0.0012 / D 0.00006.
- **MAX 130: the controller is slower by default.** Full stick is now 1.25 m/s and 1.25 rad/s (1.25 m/s and 2.5 rad/s before), with a ceiling of 1.875 on both.
- **Stopping from 160 to 215 rpm takes 0.1 to 0.25 s longer on the MAX** with the braking band enabled, and stops from full speed take about 2.1 to 2.9 s. This is the cost of keeping regenerative braking within what the battery accepts.

### Known issues

- An emergency stop at full speed brakes as hard as the motors allow and briefly raised the bus to about 55 V in testing. It is safe to use, but it should not be the routine way to stop at top speed.
- On some JetPack 6 systems, Fast DDS can stop delivering messages between processes shortly after start. Use Cyclone DDS as described under [Troubleshooting](docs/troubleshooting.md).
- The braking band's default values were measured on a MAX 130. Confirm ``rpm_per_duty`` on the first MAX 150 before relying on it for hard stops.
- Below about 0.07 m/s on the MITI the VESC speed reading is still unreliable (too few hall edges), so a small bump can remain when starting at a crawl.
- Feedforward is calibrated for the MITI and the MAX 130 only. Other robots use the PID alone until calibrated.
- The MAX 130 values were measured without payload. With a heavy payload, check the feedforward and the stop distance.
- On the MAX 130, a hard turn while driving at 2.2 m/s or faster can still draw 40 to 50 A for a moment as the inner wheels are braked through zero. The controller limits keep the robot below that speed from the pad.
- The controller's D-pad multiplier is not capped: pressing past ``max_lin_speed`` or ``max_ang_speed`` makes partial stick faster until the D-pad is pressed back down. Fixed in October 2026: the D-pad now stops at the cap.

### Development timeline

A dated record of the work in this release, for reference.

| Date | Work | Verified on |
| --- | --- | --- |
| 2026-09-16 | Fixed the runaway-wheel defect (out-of-range motor command array). Added clean driver shutdown: thread stop and join, CAN read timeout, virtual destructors, and a safe default in the VESC message parser. | Drive-tested on an AGX Thor test rover |
| 2026-09-17 | Corrected wheel speed and odometry scale with the new ``motor_pole_pairs`` parameter. Standardised CAN naming on ``rovercan``. Removed the MAX 6.5 and 10 inch variants. Made PS5 the default controller. Set ``max_velocity_step`` to 0.75 on every robot. Added the command timeout, per-wheel trims, serial number and pose covariance parameters. | Odometry ratio 1.000 on a MITI and a MEGA; full change set validated on a freshly installed MITI |
| 2026-09-21 | Brought up a Mini on an Orin Nano Super with ROS 2 Jazzy from this release; CAN communication verified. | Mini |
| 2026-09-22 | Tuned the Mini's PID gains (P 0.0008, D 0.00006) and verified the PS5 controller over Bluetooth. Tuned the MAX 130 with a 50 to 70 lb payload across nine recorded runs (P 0.0012, D 0.00006). Identified that the remaining stop jolt was not caused by the gains. | Mini; MAX 130 |
| 2026-09-23 | Traced the stop jolt to reverse duty sent to still-rolling wheels, and found that hard stops from high speed were tripping the battery protection. Built a simulator from recorded CAN data to evaluate fixes, rejected a first design that failed at speed, and developed the braking band. Added the controller emergency stop. | Stand tests and ground tests on the MAX 130 with payload |
| 2026-09-24 | Traced intermittent loss of controller input to the Fast DDS shared-memory transport and moved the test robot to Cyclone DDS. Tested the emergency stop from speed. Finalised and cleaned up the driver code, applied the MAX 130 settings to the MAX 150, merged the release into the Humble and Jazzy branches, and updated this documentation. Verified the remaining open defects one by one on a stand and fixed them: brake on driver exit, ``estop_state`` at startup, the ``/soft_estop/status`` topic, stale-feedback stop, configuration crash loops, CAN interface errors, ``/robot_info`` requests, log flooding, the unused trim file and the VESC codec. | MAX 130 on a stand and on the ground |
| 2026-09-25 | Traced the MITI's low-speed speed and odometry error to the VESC *Hall Interpolation ERPM* setting, confirmed with the VESC tachometer and by counting wheel revolutions, and set it to 50. Added the tachometer speed source. Measured the effective track width (``wheel_base`` 0.60). Developed feedforward with a turn assist, launch hold and low-speed handling, fixing each defect found on the stand, and calibrated it on the ground against true wheel speed. | MITI: odometry within 0.5% of tape at 0.2 m/s; pivots 91% and arcs 90% of commanded turn rate; launches at 0.3 and 0.6 m/s without overshoot |
| 2026-09-28 | Compared feedforward against the PID alone, with low gains and with the previous MITI gains, on a stand and in 12 ground runs with the robot reset between runs; feedforward gave the steadiest drive and the smallest launch overshoot. Added battery-voltage compensation. Confirmed steady speed at about 101% of the command in a 10 s hold. | MITI: straight-line odometry −1.0% with feedforward, −1.2% with low gains, −8.7% with the previous gains; launch peak 102% |
| 2026-09-29 | Added battery calibration, set 0% to 3.4 V per cell, and verified the release on two MITIs, including a cold power cycle. | Two MITIs |
| 2026-09-29 | Calibrated the MAX 130 without payload: *Hall Interpolation ERPM* 50, effective wheel radius 0.155 and track width 0.90, and feedforward from stand and ground holds in both directions. | MAX 130: tape 3.015 m for 3.0 m commanded, odometry −0.5%; pivot 104%, arc 98% |
| 2026-09-30 | Lowered the MAX 130 gains for feedforward and added ``ff_correction_decay``. Traced the forward creep before a pivot to a correction frozen by the launch hold and added ``ff_correction_release``. Traced inconsistent stops to the braking band handing a still-accelerating wheel to the PID; set ``brake_momentum_carry`` and ``brake_band_duty`` 0.20. Added the gentle start limits, then moved them from the measured speed to the command after a speed dip while weaving, and extended ``ff_correction_release`` to corrections left over from a turn. Added the MAX controller limits. Each change was tested on a stand and then in a recorded pad drive. | MAX 130: arc 103%, pivot 102%; forward drift before a pivot 0.16 → 0.08 m; 35 of 35 stops on the band; launch current median 31 → 16 A; weaving speed dip median 20% → 4%; pivot-start current median 37 → 21 A |
