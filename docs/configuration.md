# Driver configuration

Each robot has a config file in ``roverrobotics_bringup/config/robots`` (for example ``mega_config.yaml``) that is loaded by its launch file. The parameters below control the drivetrain.

## Connection

**CAN robots require the ``rovercan`` udev rule.** Kernel CAN numbering is not stable: a host with onboard CAN controllers claims ``can0`` through ``can3``, so a USB-CAN adapter can enumerate as ``can4`` on one boot and something else on the next. A hardcoded ``can0`` then configures an onboard controller that has nothing attached, and the driver reports a healthy connection on a bus that carries no traffic. The udev rule pins the adapter to the fixed name ``rovercan`` regardless of enumeration order.

``setup_rover.sh`` installs the rule. If you build manually ([Option 2](installation.md#option-2-manually-build-no-service-creation-you-can-run-setup_roversh-and-only-create-the-service-if-you-wish)), install it yourself before running the driver, or the interface will not exist:

```bash
cd ~/rover_install_scripts_ros2/udev
sudo cp 99-can-usb.rules /etc/udev/rules.d/99-can-usb.rules
sudo udevadm control --reload-rules
sudo udevadm trigger
```

Confirm with ``ip -br link``, which should list ``rovercan``.

| Parameter | Description |
| --- | --- |
| ``robot_type`` | Robot model: ``zero``, ``pro``, ``mini``, ``miti``, ``max``, ``mega``. |
| ``comm_type`` | ``can`` or ``serial``. |
| ``device_port`` | CAN interface or serial device. All CAN configs ship with ``rovercan``, the persistent name given to the USB-CAN adapter by the udev rule that ``setup_rover.sh`` installs. See the note below if you are building manually. |

## Identification

| Parameter | Description |
| --- | --- |
| ``serial_number`` | Free text identifying this unit. Published latched on ``rover_<robot_type>/serial_number``. Any format works: digits, letters, dashes, any length. Defaults to empty, in which case the driver logs a warning at startup. |

## Kinematics

| Parameter | Description |
| --- | --- |
| ``wheel_radius`` | Wheel radius in meters. Must match the fitted wheel, as it scales both odometry and commanded velocity. |
| ``wheel_base`` | Distance between left and right wheel centers, in meters. |
| ``robot_length`` | Distance between front and rear wheel centers, in meters. |
| ``motor_pole_pairs`` | Pole pairs in the drive motor, i.e. half the pole count. A VESC reports electrical RPM, and mechanical RPM is electrical RPM divided by this. **Mini and MITI are 30-pole, so 15.0; MAX and MEGA are 20-pole, so 10.0.** Getting it wrong scales every wheel speed and all of wheel odometry by the same factor. |
| ``gear_ratio`` | Motor revolutions per wheel revolution on geared drivetrains. Applied to the RPM feedback to convert motor RPM to wheel RPM. The MEGA and MAX are geared; the Mini and MITI are direct drive and must stay at ``1.0``, which makes the conversion a no-op. Values of zero or less are rejected and treated as ``1.0``. |

The MAX is supported with 13 inch (``max_130_config.yaml``, nominal radius 0.1651, calibrated effective radius 0.155) and 15 inch (``max_150_config.yaml``, radius 0.1905) wheels. The 6.5 inch and 10 inch variants are no longer supported and their configs and URDFs have been removed. Selecting the wrong config silently scales odometry and commanded velocity, so confirm the radius matches the wheels actually fitted.

**Effective track width on skid-steer robots.** The tyres slide sideways in a turn, so the robot rotates less than its wheel speeds imply. Setting ``wheel_base`` to the *effective* track width instead of the measured distance between wheel centers corrects both sides at once: a commanded turn rate produces that turn rate, and wheel odometry reports the rotation that actually happens. To measure it, command a pivot (for example 1.0 rad/s), record the true wheel speed and the IMU yaw rate once settled, and compute ``2 × wheel surface speed ÷ IMU yaw rate``. On a MITI (measured wheel base 0.387 m) this gave **0.60 m**: pivots went from 66% to 91% of the commanded rate and odometry yaw matched the IMU within 1% in arcs. On a MAX 130 (measured wheel base 0.4953 m) it gave **0.90 m**: pivots went from 53% to 99% and arcs from 49% to 98% of the commanded rate. The value depends on tyres and floor, so navigation should still fuse IMU yaw.

**Effective wheel radius.** A loaded tyre rolls on a slightly smaller radius than its nominal size. Drive a measured straight line, compare the tape distance with the wheel revolutions counted by the VESC tachometer, and set ``wheel_radius`` to the result. On the MAX 130 this gave 0.155 instead of the nominal 0.1651, and moved odometry from +5.8% to within 1% of the tape.

## Wheel trim

| Parameter | Description |
| --- | --- |
| ``wheel_trim_fl`` | Scale factor applied to the front-left wheel target speed. |
| ``wheel_trim_fr`` | Front-right scale factor. |
| ``wheel_trim_rl`` | Rear-left scale factor. |
| ``wheel_trim_rr`` | Rear-right scale factor. |

All four default to ``1.0``. Use them to compensate for a wheel that runs fast or slow relative to the others, for example after replacing a single motor. Reduce the fast wheel rather than increasing the slow one, so the robot keeps its commanded top speed.

## Velocity handling

| Parameter | Description |
| --- | --- |
| ``max_velocity_step`` | Maximum reduction in linear velocity per 50 ms cycle, applied to forward motion only. Limits how sharply the robot decelerates when a command drops. **0.75 on every CAN robot**, chosen by testing on hardware (the Rover Pro uses 0.2 and applies it to reversing too; see [Configuring ``pro_config.yaml``](rover-pro.md#configuring-pro_configyaml) under [Rover Pro](rover-pro.md)): the earlier 0.05 made the robot coast noticeably after the stick was released. On the CAN robots the motor library also caps acceleration at 5 m/s^2 relative to the measured speed, and that cap is the one in effect at any value above about 0.25, so small changes here have no effect. |
| ``cmd_vel_timeout_sec`` | If no new message arrives on the velocity topic within this period, the velocity targets are zeroed and the robot ramps to a stop. The same silence also releases the hold after an emergency-stop release, a stall stop and (Rover Pro) a link recovery. Defaults to ``0.3``. Must be 0.2 to 5.0 s: at least two periods of a 10 Hz publisher, the slowest rate supported, so a continuous command stream never looks like silence; a value outside that range (or not a number) gives an ERROR at start-up and the default. |
| ``boot_grace_sec`` | How long after the driver starts it waits for the robot's first data before treating silence as a fault. Defaults to ``5.0``; ``0`` restores the old behaviour of failing immediately. The driver starts with the machine, while the motor controllers are still powering on, and it used to shut the whole robot software down if its first check found no data yet. This window applies **only before the first message ever arrives** - once the robot has sent data, a later loss is still reported immediately. |
| ``estop_release_deadband`` | After the software emergency stop is released, commands are ignored until the control is back near neutral, and this is the threshold for "near neutral" in m/s and rad/s. Defaults to ``0.1``, below any deliberate stick input. Prevents a release from re-applying a command the operator is still holding. The Rover Pro's resume gate (after a link loss or board restart) uses the same threshold. Must be 0.001 to 0.3: at 0 no command counts as centred, a large value would let a deliberate command count as one; a value outside that range gives an ERROR at start-up and the default. |
| ``max_linear_acceleration`` | Gentle start, CAN robots, opt-in (``0`` = off, the default). While the commanded forward speed is rising, the command given to the wheel controller climbs at this rate in m/s^2 instead of the built-in 5 m/s^2. Slowing down and stopping are not affected. The command is ramped, not the measured speed, so a speed dip caused by turning is corrected at the normal rate. **1.5 on the MAX 130.** |
| ``max_angular_acceleration`` | The same for turning, in rad/s^2 (``0`` = off, built-in 30 rad/s^2). Applies while a turn builds up; easing off a turn is immediate, and reversing the turn direction goes through zero first. **4.0 on the MAX 130**, where it lowered the peak motor current at the start of a pivot from standstill from 37 A to 21 A (median). |

The timeout is a safety stop for a lost or stalled publisher. Any node commanding the robot must publish continuously, not once per change of speed.

The timeout is measured on a monotonic clock, so a wall-clock jump (for example NTP correcting the time shortly after boot) can neither trigger it falsely nor disable it. Velocity commands containing ``NaN`` or infinity are rejected, logged and treated as a stop (the robot ramps down). They still count as activity, so a stream of them does not release the hold after an emergency-stop release, a stall stop or a link recovery; they never count as a zero command either, so only a real zero or silence releases those holds. A command smaller than 0.001 in both ``linear.x`` and ``angular.z`` is treated as a stop, so a planner that publishes a tiny residual such as ``1e-9`` still brings the robot fully to rest.

The timeout is logged once, as ``cmd_vel timeout ... HALT.``, when commands stop arriving after the robot has been driven; it is not repeated while the robot sits idle.

## Stopping and braking

These parameters shape how a CAN robot comes to rest when the commanded speed drops. The braking band is off unless a config enables it, so a robot without these keys behaves exactly as before.

| Parameter | Description |
| --- | --- |
| ``rest_wheel_rpm`` | Below this wheel speed, a wheel on a commanded stop is released: its duty is zeroed and its PID reset, so leftover duty cannot rock it back and forth. Default ``8.0``. Accepted range (0, 30]. |
| ``brake_band_duty`` | Enables the braking band (``0.0`` = off). While a wheel is rolling faster than its target, its duty is not allowed to fall more than this far below the duty that would hold its current speed. This bounds the braking current, and with it the energy pushed back into the battery. Valid 0.0 to 0.5. |
| ``brake_band_rpm`` | Above this wheel speed the band narrows in proportion to 1/rpm, so braking current stays roughly constant as speed rises instead of growing with it. |
| ``rpm_per_duty`` | Wheel rpm produced by one unit of duty with no load, i.e. the motor's back-EMF constant expressed at the wheel. The band is computed from it. With the band enabled, values outside 300 to 340 are rejected as a likely typo and the band is switched off. |
| ``release_hold_s`` | Optional. Keeps the motors actively braked for this many seconds after the wheels read zero before releasing them, which can help hold the robot on a slope. ``0.0`` (default) releases immediately. Accepted range 0 to 1. |
| ``brake_momentum_carry`` | Opt-in (default ``false``). The band hands a wheel back to the PID when its speed rises during braking, which is how a downhill roll is detected. A robot released in the middle of a short push keeps speeding up for about 0.1 to 0.2 s from momentum, which that rule mistook for a hill, so some stops were firm and others soft. With this on, a rise within the first 200 ms of a stop is followed rather than treated as a hill; a real downhill roll is still handed to the PID, at most 200 ms later. **On for the MAX 130.** |

**Why the braking band exists.** The wheel controller accumulates duty and lowers it gradually on a stop. Without the band it overshoots through zero and briefly commands the opposite direction while the wheel is still turning, which on a VESC means plugging the motor: the robot stops with a sharp kick and can rock. At high speed the same controller can brake hard enough to push the battery's regenerative current past what its protection circuit accepts, which opens the charge path and lets the bus voltage climb far above the pack voltage. The band removes both: duty lands on zero at low speed and the motor's own short-circuit brake finishes the stop, and braking current is capped at speed.

**Shipped values.** Only the MAX configs enable the band:

```yaml
    rest_wheel_rpm: 8.0
    brake_band_duty: 0.10         # MAX 150; 0.20 on the MAX 130
    brake_band_rpm: 160.0
    brake_momentum_carry: false   # true on the MAX 130
    rpm_per_duty: 325.0
    release_hold_s: 0.0
```

**Choosing ``brake_band_duty``.** The band sets how firmly the robot stops. On an unloaded MAX 130, 0.10 gave about 1.1 m/s^2 (1.8 s from 2.2 m/s) and 0.20 gave about 2.4 m/s^2 (0.9 s from 2.2 m/s). With 0.20 and ``brake_momentum_carry`` on, all 35 pad stops in a recorded drive stayed on the band with a peak motor current of 15 to 31 A, and the bus voltage stayed within 1.7 V of the pack voltage.

**Calibrating ``rpm_per_duty``.** Put the robot on a stand with the wheels clear of the ground, drive it at three or four steady speeds (for example 1, 2, 3 and 3.8 m/s) and read the wheel rpm and duty from the VESC status frames. Divide rpm by duty at each speed and use the value measured at the higher speeds. On the MAX 130 this measured 322 to 329, so 325 is used. Stay within 320 to 335 unless you have measured otherwise: higher values brake harder and can trip the battery protection, lower values brake more softly and can let the robot roll further downhill.

The band applies in ``INDEPENDENT_WHEEL`` mode only. It does not act during an emergency stop, which always brakes as hard as the motors allow.

## Speed feedback at low speed

On CAN robots the driver takes each wheel's speed from the VESC status message (electrical RPM). With hall-sensored motors, the VESC reports roughly **half the real speed below its *Hall Interpolation ERPM* setting** (VESC Tool, Motor Settings → FOC → Hall Sensors; default 500) and the correct speed above it. Everything built on that value is then wrong at low speed: the wheel controller holds the under-reading at target, so the robot drives too fast, and odometry under-reports distance by the same factor.

Measured on a MITI (direct-drive hub motors, 15 pole pairs), true speed from the VESC tachometer ÷ reported speed:

| Command | True eRPM | Interp. 500 | Interp. 150 | Interp. 50 |
| --- | --- | --- | --- | --- |
| 0.05 m/s | 57 | – | 2.1 | 1.2 |
| 0.1 m/s | 113 | 2.2–2.6 | 2.1 | 1.03–1.09 |
| 0.2 m/s | 228 | 1.5–2.3 | 1.00 | 1.00 |
| 0.4 m/s | 452 | 1.01–1.11 | 0.99 | 1.00 |
| 0.8 m/s | 905 | 0.99 | 0.99 | 0.99 |

**Fix: set *Hall Interpolation ERPM* to 50 on every VESC** and write the configuration. On the MITI this brought odometry within 0.5% of a tape measurement at 0.2 m/s (it was 32% short before). Below about 100 eRPM (≈0.07 m/s on a MITI) the reported speed is still unreliable because too few hall edges arrive. The setting lives in the VESCs, not in this repository, so it must be applied to each robot. Direct-drive robots are the most affected; geared robots spin their motors faster at the same ground speed, but a MAX with hall sensors at the default setting is still affected below about 0.18 m/s.

``use_tachometer_speed`` (default ``false``) is a fallback that computes each wheel's speed from the VESC tachometer (CAN status 5) instead. It is correct at every speed but updates more slowly at low speed, so it is best left off once the VESC setting above is applied. It requires status 5 to be enabled on every VESC; a wheel whose tachometer goes quiet falls back to the status value.

**Where to see the tachometer.** No topic carries the tachometer on its own. With ``use_tachometer_speed: true`` the tachometer speed *replaces* the wheel speed everywhere the driver publishes it: ``/joint_states`` ``velocity``, ``/robot_status`` indices 1, 6, 11 and 16, and the wheel odometry. With it ``false`` (the default) the driver still decodes the tachometer but publishes nothing from it. To compare the two sources directly, read the CAN bus:

```bash
candump -ta rovercan,1B00:1FF00   # status 5 frames, ID 0x1B0N for VESC N
```

Bytes 0-3 are the tachometer, a signed 32-bit count that grows by 6 per electrical revolution (on a MITI, 6 × 15 = 90 counts per wheel revolution); bytes 4-5 are the bus voltage × 10. Wheel rpm = change in count ÷ 6 ÷ seconds × 60 ÷ ``motor_pole_pairs`` ÷ ``gear_ratio``. VESC Tool shows the same counter as *Tachometer* in its realtime data. Status 5 must be enabled on each VESC (VESC Tool, App Settings → General → CAN Status Message Rate).

## Feedforward and launch control

Feedforward gives each wheel the duty its target speed needs straight away, from a calibrated model of the motor, so the PID only has to correct the small remainder. The result is faster response without overshoot and a quieter drive at low gains. It applies to ``INDEPENDENT_WHEEL`` mode, is opt-in per robot, and is enabled on the MITI and the MAX 130. Every parameter defaults to off; with ``ff_rpm_per_duty`` at 0 the controller behaves exactly as without it.

| Parameter | Description |
| --- | --- |
| ``ff_rpm_per_duty`` | Enables feedforward. Each wheel is given ``ff_static_duty + abs(target rpm) / ff_rpm_per_duty`` immediately, and the PID only corrects the remainder. Measured under load on the ground, not on a stand. |
| ``ff_static_duty`` | Duty needed just to keep the wheels rolling (friction). |
| ``ff_turn_duty`` | Extra duty that helps a pivot break the tyres free. It acts only on the turning part of a command, so it adds no forward push in an arc, and fades out as each wheel reaches its target. |
| ``ff_calibration_voltage`` | Battery voltage at which the feedforward was calibrated (0 = off). The feedforward is scaled by ``calibration voltage ÷ battery voltage`` (limited to 0.7–1.4), so the same duty-per-speed holds as the battery drains or on a fuller pack. Uses the voltage the VESCs report. |
| ``low_speed_trust_rpm`` | Below this wheel speed the speed feedback is treated as unreliable: after a command change the PID stays out for the full launch window and then runs at 25% strength. Around 100 eRPM expressed in wheel rpm (7.0 on a MITI). |
| ``wheel_speed_filter`` | Smoothing of the speed the PID sees (0 = off, 0.5 = moderate). Does not affect odometry. |
| ``ff_correction_decay`` | Per-cycle decay applied to the PID's correction on top of the feedforward (``0`` = the standard output decay of 0.989; ``1.0`` = no decay; otherwise 0.9 to 1.0). With the standard decay the correction leaks away, which leaves a steady speed error; on the MAX 130 the inner wheels of an arc ran 11 to 17% fast. ``1.0`` removed that error and halved the current at the start of an arc (34.7 A to 18.9 A). |
| ``ff_correction_release`` | Opt-in (default ``false``). The launch hold keeps the PID out after a command change, which also froze a correction that no longer fits. With this on, a stale correction is cleared at once: when a wheel still rolling one way must reverse (driving forward, then pivoting), and when a correction points away from the wheel's new target (after a turn ends). On the MAX 130 it shortened the forward drift before a pivot from 0.16 m to 0.08 m, and the dip in forward speed after a turn while weaving from 20% (up to 49%) to 4% (up to 8%). |

With feedforward on, the controller also: ramps the feedforward toward the command at the acceleration limits; keeps the PID out after each command change until that wheel reaches 85% of its target (at most 0.6 s), which removes the launch overshoot; never drives a rolling wheel backwards on a stop; and only cuts small duties to zero (a VESC brake) for wheels meant to be stopped, which removes the stop-go jerk when crawling. Emergency stop, stale feedback and the command timeout bypass all of it. Odometry and ``/joint_states`` are never affected by these parameters.

**Calibration.** On the ground, drive steady speeds in both directions (for example ±0.1, 0.2, 0.4 and 0.6 m/s), record the settled duty and true wheel rpm from the VESC status frames, and fit ``duty = static + rpm / rpm_per_duty``. The values depend on the robot model, its tyres and the floor; set ``ff_calibration_voltage`` to the battery voltage during calibration. After calibrating, retune the gains lower (see [Motor control gains](#motor-control-gains)). The complete MITI settings, calibrated at 39.4 V:

```yaml
    wheel_base: 0.60              # effective track width, see Kinematics
    motor_control_p_gain: 0.0002
    motor_control_i_gain: 0.00002
    motor_control_d_gain: 0.00002
    ff_rpm_per_duty: 877.0
    ff_static_duty: 0.0072
    ff_turn_duty: 0.06
    ff_calibration_voltage: 39.4
    wheel_speed_filter: 0.5
    low_speed_trust_rpm: 7.0
    use_tachometer_speed: false
```

The MAX 130 settings, calibrated at 40.3 V without payload (*Hall Interpolation ERPM* 50 on every VESC):

```yaml
    wheel_radius: 0.155           # effective radius, see Kinematics
    wheel_base: 0.90              # effective track width, see Kinematics
    motor_control_p_gain: 0.0005
    motor_control_i_gain: 0.0
    motor_control_d_gain: 0.000025
    ff_rpm_per_duty: 322.0
    ff_static_duty: 0.021
    ff_turn_duty: 0.0
    ff_calibration_voltage: 40.3
    ff_correction_decay: 1.0
    ff_correction_release: true
    low_speed_trust_rpm: 2.0
```

On the ground this drove 3.015 m on the tape for 3.0 m commanded, with odometry within 0.5%, pivots at 102% and arcs at 103% of the commanded turn rate.

## Diagnostics

| Parameter | Description |
| --- | --- |
| ``odometry_frequency`` | Publish rate for the wheel odometry topic, in Hz. |
| ``linear_covariance`` / ``yaw_covariance`` | Uncertainty published on the odometry **twist**, i.e. the measured velocity. |
| ``pose_linear_covariance`` / ``pose_yaw_covariance`` | Uncertainty published on the odometry **pose**. The pose is dead reckoned from wheel rotation, so it drifts and these must not be zero. A fusion node reads an all-zero covariance as "no uncertainty" and will trust wheel odometry over every other sensor. |
| ``robot_status_frequency`` | Publish rate for the robot status topic, in Hz. |

## Battery

| Parameter | Description |
| --- | --- |
| ``battery_cells`` | Cells in series in the battery pack: 10 on the Mini, MITI, MAX and MEGA (36 V nominal, 42 V full), 4 on the Zero. |
| ``battery_max_cell_voltage`` | Cell voltage reported as 100%. Default ``4.2``. |
| ``battery_min_cell_voltage`` | Cell voltage reported as 0%. Default ``3.4``: 34 V on the standard 10-cell (36 V nominal) pack, which leaves a small reserve above the battery protection cut-off. |
| ``battery_voltage_multiplier`` | Correction for the voltage the motor controller reports, measured against a meter. ``1.025`` on the MITI, ``1.0`` elsewhere. |

The percentage these produce is described under ``battery_status``.

## Motor control gains

| Parameter | Description |
| --- | --- |
| ``motor_control_p_gain`` | On the CAN robots the controller output is **added** to the previous duty every cycle, so this gain behaves as the integral term: it sets how quickly duty ramps toward the target and how small the steady-state speed error is. |
| ``motor_control_i_gain`` | Because the output is accumulated, this acts as a double integrator. Keep it at zero unless feedforward is enabled; with feedforward the MITI uses a small value to remove the last steady-state error. Larger values cause overshoot. |
| ``motor_control_d_gain`` | On the CAN robots this behaves as the proportional term, and provides the damping. Too low and the wheels overshoot and ring after a speed change; too high and turning in place goes unstable. |

Retune the gains if you change ``motor_pole_pairs``, ``gear_ratio``, wheel size, motors or the VESC *Hall Interpolation ERPM*. The controller's feedback is the measured wheel speed, so anything that changes that number changes the effective loop gain.

Shipped gains, tuned on hardware:

| Robot | ``p_gain`` | ``i_gain`` | ``d_gain`` | Notes |
| --- | --- | --- | --- | --- |
| Mini | 0.0008 | 0.0 | 0.00006 | Tuned on a Mini, Orin Nano, ROS 2 Jazzy |
| MITI | 0.0002 | 0.00002 | 0.00002 | With feedforward. Requires *Hall Interpolation ERPM* 50 on every VESC; see [Speed feedback at low speed](#speed-feedback-at-low-speed) |
| MAX 130 | 0.0005 | 0.0 | 0.000025 | With feedforward, tuned without payload. Without feedforward use 0.0012 / 0.0 / 0.00006 (tuned with a 50 to 70 lb payload) |
| MAX 150 | 0.0012 | 0.0 | 0.00006 | PID only, no feedforward; same drivetrain as the MAX 130, verify on the first unit |
| MEGA | 0.0012 | 0.0 | 0.000005 | |

## Control mode

| Parameter | Description |
| --- | --- |
| ``control_mode`` | ``INDEPENDENT_WHEEL`` (also accepted as ``closed_loop``) runs the per-wheel PID against measured wheel speed and is the default. ``TRACTION_CONTROL`` runs one PID per side and cuts power to the faster wheel on that side; it is experimental, and on a MITI it doubled speed ripple when turning in place, so it is not recommended. On the Mini, MITI, MAX and MEGA any other value is treated as ``INDEPENDENT_WHEEL``, because ``OPEN_LOOP`` would command full duty on those robots; the driver logs a warning. The mode in use is logged at startup. |

## Speed limits and steering response

| Parameter | Description |
| --- | --- |
| ``linear_top_speed`` | Upper bound on commanded forward speed, m/s. Applies to every source of ``cmd_vel``, the gamepad included. Defaults to 0, which means no bound. |
| ``angular_top_speed`` | Upper bound on commanded yaw rate, rad/s. Defaults to 0, which means no bound. |
| ``angular_a_coef``, ``angular_b_coef``, ``angular_c_coef`` | Coefficients of a quadratic that scales the commanded yaw rate by the robot's measured forward speed: ``scale = a*v^2 + b*v + c``. Use it to reduce steering authority as the robot speeds up. All three default to 0. |
| ``angular_min_scale``, ``angular_max_scale`` | Clamp on that scale factor. Both default to 1.0, which makes the quadratic inert: **leave them at 1.0 unless you are deliberately tuning steering response**, because with the coefficients at 0 the raw scale would otherwise clamp to zero and the robot would not turn. |

## Topics and frames

| Parameter | Description |
| --- | --- |
| ``speed_topic`` | Velocity command topic the driver subscribes to. Defaults to ``/cmd_vel/managed``; the shipped configs set ``/cmd_vel``. |
| ``odom_topic`` | Odometry publish topic, ``/odometry/wheels`` on the shipped configs. |
| ``odom_frame_id`` / ``odom_child_frame_id`` | Frame names in the odometry message, normally ``odom`` and ``base_link``. |
| ``publish_tf`` | Whether the driver broadcasts the odom to base_link transform. **False on every shipped config**, because the transform is normally published by a localisation node fusing wheel odometry with other sensors. Setting it true while such a node runs gives two publishers of the same transform. |
| ``robot_status_topic`` / ``robot_info_topic`` | Where the status and info arrays are published. |
| ``trim_topic`` | Rover Pro only: runtime steering trim, ``/trim_event``. On the Mini, MITI, MAX and MEGA it is ignored (the driver logs once); use ``wheel_trim_fl`` / ``fr`` / ``rl`` / ``rr`` instead. |

## Emergency stop

| Parameter | Description |
| --- | --- |
| ``estop_trigger_topic`` | A ``std_msgs/Bool`` of ``true`` here latches the robot stopped. Default ``/soft_estop/trigger``. |
| ``estop_reset_topic`` | A ``std_msgs/Bool`` of ``true`` here clears it. Default ``/soft_estop/reset``. |
| ``estop_status_topic`` | Where the current estop state is published (see below). Default ``/soft_estop/status``. |
| ``estop_state`` | State at startup. ``true`` makes the robot boot already stopped, so it cannot move until the estop is reset. ``false`` on every shipped config. |

Every shipped config lists these keys explicitly with their values, so each robot's estop setup is visible in its config file.

**How the emergency stop behaves.** When the trigger arrives, the next control cycle (30 ms) sends a duty of zero to every VESC, which short-circuits the motors and brakes as hard as they allow. Stick and ``cmd_vel`` input is ignored while the stop is latched. The wheel controller's accumulated duty, PIDs and braking state are cleared, so when the stop is reset the robot resumes from rest with no jump; it moves again only when a new, non-zero command arrives.

From the controller, press **Cross (✕)** to stop and **Circle (○)** to reset. From a terminal:

```bash
ros2 topic pub --once /soft_estop/trigger std_msgs/msg/Bool "{data: true}"
ros2 topic pub --once /soft_estop/reset   std_msgs/msg/Bool "{data: true}"
```

**Checking the estop state.** The driver publishes the current state as a latched ``std_msgs/Bool`` on ``/soft_estop/status``: ``true`` while the estop is engaged, ``false`` when released. It is sent at startup and on every change, and a subscriber that joins later receives the current value immediately.

```bash
ros2 topic echo --once /soft_estop/status     # current state
ros2 topic echo /soft_estop/status            # follow changes live
```

The driver log records the same information:

```bash
journalctl -u roverrobotics -b --no-pager --grep "Estop state is|Software Estop" | tail -1   # current state
journalctl -u roverrobotics -f --grep "Estop state is|Software Estop"                        # live
```

``Estop state is currently active/inactive`` is the state the driver started in; ``Software Estop activated/deactivated`` marks each change. Neither the topic nor the log sees a physical e-stop or power switch.

Measured on a loaded MAX 130: from 2.4 m/s the robot stops in about 0.65 s; from full speed (about 4.6 m/s) in about 1.4 s. An emergency stop at full speed returns a large amount of energy to the battery and briefly raised the bus to about 55 V in testing, so do not use it as the routine way of stopping at top speed.
