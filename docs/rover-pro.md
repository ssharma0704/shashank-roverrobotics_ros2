# Rover Pro

**On this page:**

- [What's new for the Rover Pro](#whats-new-for-the-rover-pro)
- [Which firmware does my robot run?](#which-firmware-does-my-robot-run)
- [Firmware compatibility](#firmware-compatibility)
- [Updating the firmware](#updating-the-firmware)
- [Control modes](#control-modes)
- [Why the robot holds still](#why-the-robot-holds-still)
- [Configuring `pro_config.yaml`](#configuring-pro_configyaml)
- [Closed-loop options (`fw.cl_flags`)](#closed-loop-options-fwcl_flags)
- [Teleop on the Rover Pro (PS5)](#teleop-on-the-rover-pro-ps5)
- [Tuning](#tuning)
- [Rover Pro diagnostics](#rover-pro-diagnostics)
- [Rover Pro troubleshooting](#rover-pro-troubleshooting)

The Rover Pro differs from the other robots: it is a tracked robot with a front flipper, it talks to one motor board over USB serial (``/dev/rover-pro``) instead of CAN, and that board runs its own firmware with an optional speed controller. Everything on this page applies to the Pro only. Its settings live in ``roverrobotics_bringup/config/robots/pro_config.yaml``, its controller mapping in ``roverrobotics_input_manager/config/topics_pro.yaml``. Start it with ``ros2 launch roverrobotics_bringup pro.launch.py`` (driver only) or ``pro_teleop.launch.py`` (driver and PS5 controller).

> [!IMPORTANT]
> **Update the driver and the firmware together.** Each firmware build changes what the board can do (closed-loop speed control, a stored settings table, start-up and safety behaviour), and the driver has to know the build to use it safely. This driver identifies the build at every connection and enables only what that build supports. A driver older than this one does not know firmware 2.0.3 (BuildNO 20003) and later: with it the track speed reads at half its value and the battery data is invalid. Order: **update and build the driver first, then flash the firmware, then start the driver and check the version it reports** (see [Which firmware does my robot run?](#which-firmware-does-my-robot-run)). The recommended firmware is **2.0.9 (BuildNO 20009)**.

## What's new for the Rover Pro

Compared with the previous driver, which drove every Pro in open loop with no knowledge of the firmware:

- **Firmware identification.** The driver reads the firmware's BuildNO, version, source hash, build date and capabilities at every connection, logs them, and publishes them as read-only parameters (``firmware_build``, ``firmware_version``), a service (``~/get_robot_info``), a latched topic (``firmware_info``) and in ``/diagnostics``. On a build it does not know it holds the motors stopped (``allow_unknown_firmware``).
- **``control_mode: auto`` is the shipped mode.** Firmware closed loop (the board regulates the track speed) on firmware 2.0.9, open loop on 2.0.8 and older. The previous driver shipped ``OPEN_LOOP``. ``OPEN_LOOP`` and ``INDEPENDENT_WHEEL`` are still accepted. See [Control modes](#control-modes).
- **Firmware parameters from ``pro_config.yaml``.** On 2.0.4 and later the speed controller's parameters (``fw.*``) are written to the board at every start and after every board restart, checked against the board's own ranges, with per-firmware values in ``fw_layout_*`` blocks. On 2.0.9 the driver writes ``fw.cl_flags`` **15** (stick-slip hold and the direction glitch filter on, the firmware default too); 2.0.8 keeps 3.
- **Speed limits.** A speed ceiling on every ``cmd_vel`` source, 1.5 m/s and 4.84 rad/s (``speed_ceiling_enabled``). The PS5 pad reaches at most 1.10 m/s and 4.84 rad/s. ``max_velocity_step`` is 0.2 (4 m/s²) and also limits reversals (the previous file had 0.75). Acceleration limits 1.5 m/s² and 15 rad/s².
- **No drive-off after an interruption.** After a lost link, a board restart, a firmware parameter write or a control-mode step into or out of the firmware closed loop, commands are ignored until a zero command arrives or the commands stop for ``cmd_vel_timeout_sec``. See [Why the robot holds still](#why-the-robot-holds-still).
- **E-stop and stall holds.** After a software emergency-stop release, and after a stall stop (``stall_action: stop``), the robot waits for the sticks to be centred. A command the driver rejects still counts as a command, so a held stick never releases a hold by "silence".
- **``NaN`` or infinite commands stop the robot** instead of being passed on, and do not count as silence either.
- **Factory reset needs the protection permission.** ``~/factory_reset_firmware_params`` is refused unless ``allow_firmware_protection_params`` is ``true``, because the firmware's reset also relaxes the protection limits until the next reboot. A refused reset leaves ``fw.*`` unchanged. Protection limits are never written without that permission.
- **Battery.** ``battery_status.voltage`` uses a measured scale per battery section (``battery_volts_per_count_a`` / ``_b``; the old fixed scale read about 1 % low), and is ``NaN`` rather than a stale or boot-time value. On 2.0.7 and later ``percentage`` is the packs' own state of charge.
- **Charging status from the dock.** ``power_supply_status`` is CHARGING (FULL at 100 %) while the robot sits on the dock, read from the dock charger register, and DISCHARGING off the dock. The previous driver guessed it from the sign of a current that does not change while charging.
- **Diagnostics.** One ``/diagnostics`` status per area (``rover_pro: link``, ``board``, ``firmware``, ``controller``, ``battery``, ``safety`` and more), each with what to check first, a one-screen summary (``rover_pro_doctor``) and an aggregator config for ``rqt_robot_monitor``. The link status counts serial frames the computer could not send (``tx_dropped_frames``, ``tx_write_errors``); a partly written frame is discarded rather than finished late.
- **Setpoint dither (optional, off).** ``pro_setpoint_dither`` averages out the rounding of slow closed-loop setpoints.
- **PS5 teleop.** The flipper is on **L2 / R2**, with a trigger click where the flipper starts to move, a stall cue, speed-step LEDs and a dropped-controller stop. See [Teleop on the Rover Pro (PS5)](#teleop-on-the-rover-pro-ps5).

## Which firmware does my robot run?

Start the driver (``pro.launch.py``, or the robot service) and use any of the following. The examples show a robot on 2.0.9.

**Start-up log.** One line when the build is identified, then the control mode ``auto`` chose:

```text
[roverrobotics_driver]: Firmware: 20009 (fw 2.0.9, src 0abbf2e6, 2026-12-07), profile caps_0x5dff, identified by registers
[roverrobotics_driver]: control mode firmware_closed_loop: auto: FW 20009 (layout 0x0130): firmware_closed_loop
```

``20009`` is the BuildNO, ``fw 2.0.9`` the version, ``src`` the source hash (compare it with the release manifest), then the build date. If a different build appears while the driver runs (a reflash) it logs ``Firmware changed: was …, now …``. Older firmware shows less: ``10009 (1.0.9 family)``, ``20002 (fw 2.0.2, 1.0.9 lineage)``.

**Read-only parameters.** Set by the driver once the build is identified (``0`` and empty before):

```console
$ ros2 param get /roverrobotics_driver firmware_build
Integer value is: 20009
$ ros2 param get /roverrobotics_driver firmware_version
String value is: 2.0.9
```

**Service ``~/get_robot_info``** (``std_srvs/srv/Trigger``). ``success`` is true once the build is identified; ``message`` is JSON with the version, source hash, build date and capabilities (shortened here):

```console
$ ros2 service call /roverrobotics_driver/get_robot_info std_srvs/srv/Trigger
response:
std_srvs.srv.Trigger_Response(success=True, message='{"summary": "20009 (fw 2.0.9, src 0abbf2e6, 2026-12-07)", "serial_number": "", "build_no": "20009", "family": "id_registers", "version": "2.0.9", "source_hash": "0abbf2e6", "build_date": "2026-12-07", "capabilities": "0x5dff", "profile": "caps_0x5dff", "resolved_by": "registers", "firmware_state": "resolved", "motion_allowed": "true", ...}')
```

The same values are on the latched topic ``/firmware_info`` (``diagnostic_msgs/DiagnosticStatus``): ``ros2 topic echo --once /firmware_info``.

**``/diagnostics``, status ``rover_pro: firmware``.** The message carries the summary, the values add the parameter layout and the state of the board's settings table:

```console
$ ros2 topic echo /diagnostics | grep -A 12 "name: 'rover_pro: firmware'"
  name: 'rover_pro: firmware'
  message: ok, 20009 (fw 2.0.9, src 0abbf2e6, 2026-12-07)
  ...
  - key: build_no
    value: '20009'
  - key: version
    value: 2.0.9
```

**``rover_pro_doctor``.** One screen for every Rover Pro status, worst first; the firmware line shows the build, version, layout and table state:

```console
$ ros2 run roverrobotics_driver rover_pro_doctor
Rover Pro ?: OK  (0 error, 0 warn, 0 stale, 13 ok)
...
OK    firmware     ok, 20009 (fw 2.0.9, src 0abbf2e6, 2026-12-07)
                   build_no=20009  version=2.0.9  param_layout=0x0130  param_status_bits=LOADED
```

(``?`` is the ``serial_number`` from ``pro_config.yaml``; set it to see the robot's serial there.)

## Firmware compatibility

The firmware is published in the Rover Pro firmware repository, **[RoverRobotics/roverpro-firmware](https://github.com/RoverRobotics/roverpro-firmware)**: the hex files are attached to its GitHub releases, each with a manifest giving the BuildNO, source hash and md5, and its README has the release notes and the flashing procedure. **Use 2.0.9.** The driver reads the BuildNO and the board's parameter layout at every connection; the layout, not the BuildNO, decides which firmware parameters exist and what their ranges are.

| Version | BuildNO | Parameter layout | Status | What works with this driver | ``control_mode: auto`` gives |
| --- | --- | --- | --- | --- | --- |
| **2.0.9** | 20009 | 0x0130 (48 parameters) | **Recommended** | Everything below, plus the new closed-loop options (``fw.cl_flags`` 0–511, 15 written), ``fw.flip_ramp``, the battery soft limit ``fw_protection.bat_ilim_pct``, and the 2.0.9 values in ``/diagnostics`` (direction changes, break-away kicks, boot record, fan start-up, I2C2 bus clears, derates) | **``firmware_closed_loop``** |
| 2.0.8-rc2 (and rc1) | 20008 | 0x012E (46) | Previous build; safe rollback from 2.0.9 | Closed-loop precision parameters ``fw.est_edges`` … ``fw.cl_flags`` (0–3, 3 written), the ``fw_profile`` A/B switch, ``~/controller_state`` fields 26–28. Tell rc1 and rc2 apart by the source hash | ``open_loop`` |
| 2.0.7 | 20007 | 0x0120 (32) | Superseded | ``fw.ol_ramp``, ``fw.u_slew``, battery-overcurrent back-off and fan values, closed-loop range down to ``pro_bytes_per_mps`` 28.2, the thermal, battery protection and I2C2 statuses, the packs' state of charge as ``percentage``. ``fw.sp_accel`` must be 2000–32000 | ``open_loop`` |
| 2.0.6 | 20006 | 0x0117 (23) | Superseded | As 2.0.5, plus the board-ready gate (motors held until the board reports ready) and ``fw.flipper_offset`` | ``open_loop`` |
| 2.0.5 | 20005 | 0x0117 | Superseded | As 2.0.4; saving the table works (off by default) | ``open_loop`` |
| 2.0.4 | 20004 | 0x0117 | Superseded | ``firmware_closed_loop``, ``fw.*`` ids 0–22, ``~/controller_state``. **Do not save the parameter table on 2.0.4**: a saved table stops the board from starting correctly (fixed in 2.0.5) | ``open_loop`` |
| 2.0.3 | 20003 | none | Superseded | ``open_loop`` and ``host_closed_loop``; identity registers (version, source hash, date) | ``open_loop`` |
| 2.0.2 | 20002 | none | Original shipped baseline | ``open_loop`` and ``host_closed_loop``. No firmware parameters; ``firmware_closed_loop`` falls back to ``open_loop`` with an ERROR | ``open_loop`` |
| 1.0.9, 2.0.0 | 10009 | none | Original releases | As 2.0.2 | ``open_loop`` |
| Any other build | — | — | Unknown | **Motors held stopped**, ERROR in ``/diagnostics``. ``allow_unknown_firmware: true`` drives it on a conservative profile at your own risk | — |

What the shipped ``pro_config.yaml`` gives each firmware:

| | 2.0.3 and older | 2.0.4–2.0.6 | 2.0.7 | 2.0.8 | 2.0.9 |
| --- | --- | --- | --- | --- | --- |
| Control mode with ``auto`` | ``open_loop`` | ``open_loop`` | ``open_loop`` | ``open_loop`` | ``firmware_closed_loop`` |
| ``firmware_closed_loop`` possible | no | yes | yes | yes | yes |
| Firmware parameters written | none | ids 0–22 | ids 0–31 | ids 0–45 | ids 0–47 |
| Per-firmware block applied | — | ``fw_layout_0117`` | ``fw_layout_0120`` | ``fw_layout_012e`` | ``fw_layout_012e``, then ``fw_layout_0130`` |
| ``fw.kp`` / ``fw.meas_alpha`` | — | 150 / 0 | 150 / 800 | 250 / 0 | 250 / 0 |
| ``fw.tach_fault_u`` | — | 150 | 150 | 150 | 400 |
| ``fw.cl_flags`` (range) | — | — | — | 3 (0–3) | 15 (0–511) |
| Closed-loop range (``pro_bytes_per_mps``) | — | ≥ 47 | ≥ 28.2 | ≥ 28.2 | ≥ 28.2 |
| ``fw.flipper_offset`` | no | 2.0.6 only | yes | yes | yes |
| ``fw.flip_ramp``, ``fw_protection.bat_ilim_pct`` | no | no | no | no | yes |
| ``fw_profile`` (A/B against the 2.0.7 controller) | no | no | no | yes | yes |

## Updating the firmware

> [!CAUTION]
> **A PICkit flash erases the board's stored settings table and the flipper calibration offset** (and a serial bootloader, if one was installed). The board then runs on its firmware defaults plus the values the driver writes from ``pro_config.yaml`` at every start, so it drives as configured, but the flipper offset reads "never calibrated". Moving from 1.0.9 to any later build also loses the flipper offset, because the memory layout changed. A serial bootloader is expected to keep both, but this is not verified; see the firmware repository.

The full procedure, the bootloader option and how to restore the flipper offset are in the firmware repository's README (*Flashing*). In short, with a PICkit and MPLAB IPE:

1. Update this driver and build it (``colcon build``) **before** flashing.
2. Stop the robot software so nothing holds the serial port (``sudo systemctl stop roverrobotics``). Put the robot on a stand with the tracks off the ground.
3. Keep the hex of the build you have now, so you can roll back.
4. Device **PIC24FJ256GB106**, the board powered by the robot (not by the PICkit), load the release hex, program, then power-cycle the robot. A cold start takes up to about 20 s before the board reports ready; the driver holds the motors until then.
5. Start the robot software and check the version and source hash (see [Which firmware does my robot run?](#which-firmware-does-my-robot-run)) against the release manifest. After a PICkit flash ``rover_pro: firmware`` shows ``NO_TABLE`` and ``DIRTY``: expected, the board runs on defaults plus the values the driver wrote.
6. Check the flipper angle at a known pose and restore or recalibrate the offset if needed (below).

**Upgrading from 1.0.9 or 2.0.0 (BuildNO 10009).** Those builds store only the flipper angle offset, and a PICkit flash erases it, so the flipper must be recalibrated after the upgrade; nothing else needs migrating. The full guide is in the firmware repository, **[docs/upgrading-to-2.0.9.md](https://github.com/RoverRobotics/roverpro-firmware/blob/release/2.1/docs/upgrading-to-2.0.9.md)** (based on the firmware sources and the release images; not yet confirmed on a robot). In short:

1. **Before flashing**, on the old build: move the flipper until ``angle_deg`` in ``rover_pro: flipper`` reads about 0 (``ros2 run roverrobotics_driver rover_pro_doctor --all``) and mark that pose. The old builds have no register that reports the offset itself.
2. Flash 2.0.9 with a PICkit as above. ``rover_pro: flipper`` then reports ``flipper offset not calibrated``.
3. Put the flipper back in the marked pose, robot stopped, and read ``angle_deg`` again. With ``offset_deg`` ``not calibrated``, that angle is the offset; if an offset is already stored, use ``(angle_deg + offset_deg) mod 360``.
4. Write it: ``ros2 param set /roverrobotics_driver fw.flipper_offset <offset>``. The board stores it in flash at once. Keep ``flipper_offset: -1`` in ``pro_config.yaml`` so the driver leaves the board's value (or set this chassis's value there to have it written at every start).
5. Check: ``angle_deg`` about 0 at the marked pose and ``offset_deg`` shows the value, also after a power cycle.

The driver has no command for the board's own calibration (cmd 250, three identical frames at neutral); it only writes the offset parameter. The raw-serial calibration is described in the firmware guide.

**Rolling back** from 2.0.9 to 2.0.8-rc2 is safe. With ``control_mode: auto`` the driver selects open loop on 2.0.8 by itself and keeps ``fw.cl_flags`` at 3. Rolling back to 2.0.0 or 1.0.9 needs a PICkit and erases the flipper offset again; recalibrate on the old build (see the firmware guide).

## Control modes

``control_mode`` in ``pro_config.yaml`` picks **one** speed loop. All modes send the same command bytes to the board (125 = stop, 50 bytes per m/s per track); they differ in who regulates the speed.

| Mode | Who controls the speed | Use it for |
| --- | --- | --- |
| ``auto`` (shipped) | ``firmware_closed_loop`` on 2.0.9 (parameter layout 0x0130), ``open_loop`` on 2.0.8 and older. Never ``host_closed_loop``. | The default |
| ``firmware_closed_loop`` | The board's own speed controller (2.0.4 and later); the byte is a speed setpoint. Falls back to ``open_loop`` with an ERROR on older firmware. | Navigation and anything that needs the commanded speed to be the real speed |
| ``open_loop`` | Nobody: the byte is a motor duty. Load, slope and battery voltage decide the real speed, and a track only starts moving at about 0.16 m/s (dead band). ``/diagnostics`` stays **WARN** "speed not regulated". | Driving by hand; the behaviour of older firmware |
| ``host_closed_loop`` | The driver's per-track PID on the computer, using the track speeds the board reports (``motor_control_*_gain``, optional feedforward ``host_ff.*``). ``INDEPENDENT_WHEEL``, ``TRACTION_CONTROL`` and ``closed_loop`` select this mode too. | Firmware without a closed loop |

**How ``auto`` decides.** At every connection (start, board restart, link loss) the driver reads the board's parameter layout while the motors are held neutral, and enters or leaves the firmware closed loop through a checked mode step (an armed command the board confirms) before it reports the board ready. A 2.0.9 board that does not report the closed-loop capability stays in ``open_loop``; so does any board until its layout is read. The start-up log and ``control_mode_source`` in ``rover_pro: controller`` say which mode was chosen and why; with an explicit mode it reads ``control_mode <mode> (configured)``.

**An explicit mode wins.** ``open_loop``, ``host_closed_loop`` or ``firmware_closed_loop`` in ``pro_config.yaml`` (or a launch override) turns ``auto`` off for every firmware. At run time, with the robot stopped (a request while moving is refused with the reason):

```bash
ros2 param set /roverrobotics_driver control_mode open_loop   # explicit, turns auto off
ros2 param set /roverrobotics_driver control_mode auto        # back to auto, applied at once
```

When the board enters or leaves its closed loop, the resume rule applies afterwards (commands ignored until a zero command or silence).

**Do not combine ``host_closed_loop`` with the firmware closed loop.** On a board in firmware closed loop the bytes are speed setpoints, and a second loop on top would fight the board's. The modes are exclusive by design: selecting ``host_closed_loop`` takes the board out of its closed loop first, and ``auto`` never picks it.

**Do not run Nav2 in open loop.** The driver checks once a second which nodes publish on ``speed_topic`` and gives a WARN when a Nav2 node (``nav2_node_patterns``) drives the robot in ``open_loop``.

> [!WARNING]
> **A board in firmware closed loop stays in closed loop when the computer stops talking to it.** A clean stop of the driver switches the board back to open loop. If the driver crashes or is killed, or the USB cable comes out, the board's communication watchdog cuts the motor effort after about 0.33 s and the tracks stop, **but the board does not revert to open loop**. This driver checks and sets the mode every time it connects, so it is not affected. Anything else that drives the board (an older driver, your own program) would inherit closed loop without knowing it: set ``control_mode open_loop`` (robot stopped) before handing the port over, or power-cycle the robot.

## Why the robot holds still

The driver keeps the motors neutral, or ignores commands, in these cases. Each one shows in ``/diagnostics`` (``rover_pro_doctor`` prints them first).

| Hold | Shown as | Released by |
| --- | --- | --- |
| Hardware emergency stop pressed | Nothing: the hardware e-stops are not wired to the computer | Release the button |
| Software emergency stop (Cross, or ``/soft_estop/trigger``) | ``rover_pro: safety`` "soft e-stop active"; ``/soft_estop/status`` true | Circle (or ``/soft_estop/reset``), then centre the sticks: "release refused: centre the sticks" until then |
| After a lost link, a board restart, a firmware parameter write or a control-mode step into or out of the firmware closed loop | ``rover_pro: safety`` "waiting for a zero command after link recovery" | A zero command (sticks centred), or no command for ``cmd_vel_timeout_sec`` |
| Stall stop (``stall_action: stop``) | ``rover_pro: controller`` "stopped after a track stall"; ``drive_left`` / ``drive_right`` "track not moving" | A command back at 0 (below 0.01), or silence |
| Board starting up or busy | ``rover_pro: board`` "board not ready (…)" (cold start: up to about 20–25 s) or "firmware busy (…)" during a parameter write | Wait; power-cycle if it stays |
| Firmware not identified or unknown | ``rover_pro: firmware`` "identifying the firmware", "firmware not identified … still trying" or "unknown firmware build …: motion blocked" | Wait / check the link; flash a supported build, or ``allow_unknown_firmware: true`` |
| Link down | ``rover_pro: link`` "no valid reply for … ms; motors held neutral" or "… missing" | Check the USB cable and the board power |
| No command | ``rover_pro: safety`` "no velocity command for … s -> halted" | Normal when nothing drives; otherwise check the publisher |
| ``NaN`` or infinite command | The robot stops; the command is not applied | Fix the publisher |
| Battery overcurrent latched (2.0.7 and later) | ``rover_pro: battery`` "battery overcurrent latched" | A zero command, then drive more gently |

A command the driver ignores (held, ``NaN``, sent while the link is down or before the board's first reply) still counts as a command: a stream that keeps arriving never releases a hold, and each hold keeps its own release rule. "Silence" means nothing arrives on the velocity topic, whatever the reason. A publisher that paused during an outage counts as silent: an autonomy stack (Nav2) that resumes its goal more than ``cmd_vel_timeout_sec`` after the link is back drives without sending a zero first. Its command is computed after the recovery, so it is fresh, not stale; cancel the goal if that is not wanted. The first start is not held.

## Configuring ``pro_config.yaml``

Edit ``roverrobotics_bringup/config/robots/pro_config.yaml`` and rebuild (or use a launch override). The file is the source of truth: the ``fw.*`` values are written to the board at every start. Parameters marked *start-up* need a driver restart; the others can be changed with ``ros2 param set`` while the robot is stopped.

**Safe to change** (the values you would normally adjust):

| Parameter | Shipped | What it does |
| --- | --- | --- |
| ``serial_number`` | ``""`` | The robot's serial, shown in ``/diagnostics`` and on ``rover_pro/serial_number``. |
| ``control_mode`` | ``auto`` | See [Control modes](#control-modes). |
| ``speed_ceiling_enabled``, ``linear_top_speed``, ``angular_top_speed`` | ``true``, 1.5 m/s, 4.84 rad/s | Speed ceiling on every ``cmd_vel`` source. Lower it freely; ``false`` lifts it, for tuning runs only. |
| ``max_linear_acceleration`` / ``max_angular_acceleration`` / ``max_angular_deceleration`` | 1.5 m/s² / 15.0 rad/s² / 0 | Ramp limits. ``0`` = unlimited; an unlimited turn deceleration stops a turn as soon as you let go. |
| ``max_velocity_step`` | 0.2 | Largest drop in commanded speed per 50 ms when slowing or reversing (4 m/s²). ``0`` = unlimited. |
| ``cmd_vel_timeout_sec`` | 0.3 | Stop after this long without a command. 0.2–5.0 s, otherwise ERROR and the default. |
| ``joy_manager`` block (``lin_increment``, ``ang_increment``, ``max_lin_speed``, ``max_ang_speed``, ``start_*_throttle``, ``flipper_min_effort``, ``flipper_max_effort``) | 0.22 / 0.22 / 1.10 / 4.84 / 0.66, 1.1 / 28 / 55 | PS5 pad speed steps, ceilings and flipper effort band. |
| ``battery_volts_per_count_a`` / ``_b`` | 0.01724 / 0.01719 | Battery voltage per ADC count, section A (``battery_status.voltage``) and B (``/diagnostics``). Measure each robot with a meter at the battery terminals and set its own; 0.0160–0.0185, otherwise ERROR and the default. *Start-up.* |
| ``stall_action`` | ``warn`` | ``stop``: on a stall the command ramps to zero and the robot waits for a zero command. |
| ``tracking_*``, ``stall_*``, ``monitor_settle_s`` | | Thresholds of the tracking and stall monitor (report only). |
| ``thermal_warn_c`` / ``thermal_error_c`` / ``fan_fault_s`` | 45 / 55 °C / 10 s | 2.0.7 and later: temperature WARN / ERROR levels, fan lag before an ERROR. |
| ``pro_setpoint_dither`` | ``false`` | ``firmware_closed_loop`` only. The board takes whole command bytes (0.020 m/s per track), so slow turns on the spot are rounded (0.1 rad/s asks for 0.020 m/s per track instead of 0.030). ``true`` carries the rounding left-over to the next frame so the average is the commanded speed. *Start-up.* |
| ``open_loop_ff`` | ``false`` | Open loop only: adds ``host_ff.ks_*`` to small commands so they clear the dead band. |
| ``pro_poll_rate_hz`` | 110 | Serial frames per second, 20–150 (the board answers about 245). Use 150 and ``pro_poll_telemetry_min_share`` 0.7 for closed-loop tuning runs. *Start-up.* |
| ``diagnostics_pro_hz``, ``diag_*`` | 2 Hz | Rate and WARN thresholds of the Rover Pro statuses. |
| ``trim_topic`` | ``/trim_event`` | Runtime steering trim. |

**Change only if you know why** (tuning, or a specific firmware):

| Parameter | What it does |
| --- | --- |
| ``fw.*`` | The firmware speed controller's parameters in firmware units (gains, feedforward, setpoint slews, speed-sensor timeouts, …). Written to the board's RAM at every start and after every board restart, then read back; a value outside the board's own range is not written and gives an ERROR. Live: ``ros2 param set /roverrobotics_driver fw.kp 180`` (robot stopped), RAM only. See [Tuning](#tuning). |
| ``fw_layout_0117`` / ``fw_layout_0120`` / ``fw_layout_012e`` / ``fw_layout_0130`` | Per-firmware replacements of single ``fw.*`` values, applied only on a board with that layout (2.0.4–2.0.6 / 2.0.7 / 2.0.8 / 2.0.9; a 2.0.9 board gets the ``012e`` values first, then the ``0130`` ones). Shipped: ``meas_alpha: 0`` on 0117; ``meas_alpha: 0``, ``kp: 250`` on 012e; ``tach_fault_u: 400``, ``cl_flags: 15`` on 0130. A value for one firmware only goes here, not in ``fw``. *Start-up.* |
| ``fw.cl_flags`` | Closed-loop options; see below. |
| ``fw_profile`` | 2.0.8 and 2.0.9: ``configured`` or ``20007`` (the 2.0.7 controller on the same flash, for an A/B comparison). Robot stopped. |
| ``pro_bytes_per_mps`` | Closed-loop speed range in ``firmware_closed_loop``. ``0`` = 50 bytes per m/s (2.5 m/s at full command); ``40`` gives 3.1 m/s. Below 47 needs 2.0.7 or later. *Start-up.* |
| ``host_ff.*``, ``motor_control_*_gain`` | Feedforward and PID of ``host_closed_loop``. |
| ``pro_poll_*`` | How the serial frames are shared between registers. |

**Leave as shipped** unless you accept the risk:

| Parameter | Why |
| --- | --- |
| ``allow_firmware_protection_params`` / ``fw_protection.*`` (``false``) | Protection limits: communication watchdog, battery-overcurrent trip and back-off, current limits, low-voltage warning, fan profile, and on 2.0.9 the battery soft limit ``bat_ilim_pct`` (used only with ``cl_flags`` bit 5). Written only when this is ``true``; otherwise the board keeps its own values and ``/diagnostics`` shows both. Also required for ``~/factory_reset_firmware_params``, which loads the firmware defaults for every parameter, protection limits included, into RAM (not saved; a reboot restores the saved values). |
| ``allow_firmware_param_save`` (``false``) | Allows ``~/save_firmware_params`` to store the current values in the board's flash. Not needed: the YAML is re-applied at every start. Never save on 2.0.4. |
| ``allow_unknown_firmware`` (``false``) | ``true`` drives an unrecognised build on a conservative profile. |
| ``device_port``, ``comm_type``, ``robot_type`` | Fixed for the Pro. |

## Closed-loop options (``fw.cl_flags``)

``fw.cl_flags`` switches optional parts of the firmware speed controller on and off, one bit each; add up the values of the bits you want. ``rover_pro: controller`` shows the value as ``cl_flags`` and the bits that are on as ``cl_flags_bits``.

| Bit | Value | Name in ``cl_flags_bits`` | Firmware | What it does | Firmware default |
| --- | --- | --- | --- | --- | --- |
| 0 | 1 | ``slew_integration`` | 2.0.8 and later | Slew-aware integration in the controller's integral term | on |
| 1 | 2 | ``start_without_p`` | 2.0.8 and later | No P term while the speed sensor has no reading, no I term until it is overdue | on |
| 2 | 4 | ``stick`` | 2.0.9 | Stick-slip hold and break-away kick: a short push to get a stuck track moving at low speed | on |
| 3 | 8 | ``dir_glitch`` | 2.0.9 | Direction glitch filter: back steps of a rocking motor are cancelled instead of blanking the speed reading | on |
| 4 | 16 | ``thermal_derate`` | 2.0.9 | Thermal derate: the drive power is capped from 60 °C | off |
| 5 | 32 | ``bat_ilim`` | 2.0.9 | Battery soft limit: the drive power is capped before the battery-overcurrent trip, at ``fw_protection.bat_ilim_pct`` of the trip level | off |
| 6 | 64 | ``voltage_ff`` | 2.0.9 | Feedforward scaled by the battery voltage | off |
| 7 | 128 | ``timer4_sched`` | 2.0.9 | Runs the speed loop from a hardware timer at a steady 100 Hz | off |
| 8 | 256 | ``lowv_derate`` | 2.0.9 | Low-voltage derate: the drive power is capped when a battery section drops below 13.2 V (down to 40 % at 12.4 V) | off |

The firmware default is ``3`` on 2.0.8 and ``15`` (bits 0 to 3) on 2.0.9; a 2.0.9 board that starts with a 2.0.8 table saved in flash adds bits 2 and 3 to it. The shipped YAML matches: ``3`` on 2.0.8, ``15`` on 2.0.9 from ``fw_layout_0130``. Bits 4–8 stay off: their thresholds are not yet validated on the ground. A 2.0.8 board only accepts 0–3, so a 2.0.9-only value goes in ``fw_layout_0130``, not in ``fw``.

## Teleop on the Rover Pro (PS5)

``pro_teleop.launch.py`` uses ``topics_pro.yaml`` and the ``joy_manager`` block of ``pro_config.yaml``.

| Control | Action |
| --- | --- |
| Left stick, vertical | Forward and reverse speed |
| Right stick, horizontal | Turn rate |
| **L2 / R2** | **Flipper**, one direction each (R2 = positive ``angular.y``, L2 = negative); pressing both cancels. The flipper only moves **past the click** in the trigger travel, about halfway |
| D-pad up / down | Linear speed step up / down; the five player LEDs show the step as a bar, all five lit at the ceiling |
| D-pad left / right | Turn speed step |
| Cross (✕) / Circle (○) | Software emergency stop / reset, as on every robot |

The flipper command is the raw effort on ``cmd_vel`` ``angular.y`` (±125 = full power; positive lowers the flipper on the chassis tested). Trigger travel past the click maps onto ``flipper_min_effort`` to ``flipper_max_effort`` (28 to 55), so the flipper moves from the first bit of travel after the click. The D-pad turn step does not scale it. A larger value is clamped to ±125. The flipper goes to neutral on an emergency stop, a ``cmd_vel`` timeout and a lost link. Full stick reaches at most 1.10 m/s and 4.84 rad/s from the pad.

The PS5 features below are switched on in the ``ps5_features`` block of ``topics_pro.yaml``; every key can be overridden with ``--ros-args -p <name>:=<value>``. Other robots do not have the block, so they are unaffected.

- **Trigger click** (``ps5_flipper_feel``): both triggers get a light click where the flipper effort starts. ``flipper_click_zone`` (3–8, tenths of travel) moves it, ``flipper_click_strength`` (1–8) sets how firm it is. During an emergency stop or a fault the triggers stiffen into a wall instead.
- **Stall cue**: if you hold the flipper trigger but the flipper angle moves less than ``flipper_stall_deg`` (2°) for ``flipper_stall_s`` (1.0 s), both triggers buzz and the controller rumbles once, for example at the end of travel or against an obstacle. Moving again, releasing or reversing re-arms it. No cue when the flipper angle is not readable.
- **Speed LEDs** (``ps5_speed_leds``): the player LEDs show the linear speed step. With ``speed_leds_flash`` they blink off once when a step up is refused at the ceiling.
- **Dropped-controller stop** (``ps5_drop_stop``): a controller that falls (free fall for 120 ms, or a hard impact from calm) triggers the software emergency stop, a strong rumble and a log line with the measured values. Shaking the controller while driving does not trigger it. Release with Circle as usual. It reads the controller's motion sensors; if the log says ``drop stop off: cannot read …``, give the robot user access to the controller's input devices (the ``input`` group).

## Tuning

- **Watch the controller.** ``ros2 topic echo /roverrobotics_driver/controller_state`` publishes setpoint, measured speed, effort and integral per track at 20 Hz in every mode, with the same layout; the field names are in ``layout.dim[0].label``. Fields 2–13 are NaN while the link is down or the data is stale (field 19 ``valid`` = 0).
- **Tune live, then keep it in the YAML.** ``fw.*``, ``host_ff.*``, ``motor_control_*_gain``, the ramp limits and the monitor thresholds can all be set with ``ros2 param set`` while the robot is stopped. A live ``fw.*`` change goes to the board's RAM only; copy the values you keep into ``pro_config.yaml``.
- **One controller at a time.** Tune the firmware controller in ``firmware_closed_loop`` (``fw.kp``, ``fw.ki``, ``fw.ks_*``, ``fw.kv_*``, and on 2.0.8 and 2.0.9 ``fw.ks_run_*``, ``fw.ka``), or the host controller in ``host_closed_loop`` (``motor_control_*_gain``, ``host_ff.*``, in the same units as the firmware's ``ks`` / ``kv``). ``host_ff.ks_*`` takes 0–3000, ``host_ff.kv_*`` 0–20000 and the gains any number ≥ 0; a value outside that is refused live, and at start-up gives an ERROR and 0 (the gains: their default).
- **A/B on 2.0.8 and 2.0.9:** ``ros2 param set /roverrobotics_driver fw_profile 20007`` and back to ``configured`` compares the two controllers on one flash.
- For telemetry-heavy tuning runs, set ``pro_poll_rate_hz`` 150 and ``pro_poll_telemetry_min_share`` 0.7 so the controller registers are read more often.
- Track-speed calibration (kinematics, effective track width) and the final ground tuning are not finished; the shipped feedforward values come from measurements with the tracks off the ground.

## Rover Pro diagnostics

The Rover Pro publishes one ``/diagnostics`` status per area, named ``rover_pro: <area>``, ``diagnostics_pro_hz`` times a second (2 Hz). Each status says what is wrong and how bad it is, carries an ``action`` value (what to check first), and always carries its key values, even when everything is OK, so a recording shows the trend before a fault.

- **One screen:** ``ros2 run roverrobotics_driver rover_pro_doctor`` (``--watch`` to refresh every second, ``--all`` for every value). Exit code 0 all OK, 1 WARN, 2 ERROR, 3 stale or no data.
- **Tree view:** ``ros2 launch roverrobotics_bringup pro.launch.py diagnostics_aggregator:=true``, then ``rqt_robot_monitor``; the statuses appear as ``Rover Pro/link``, ``Rover Pro/board``, and so on.

| Status | Covers |
| --- | --- |
| ``link`` | Serial link lost, port missing, bad frames, another program on the port, frames the computer could not send (``tx_dropped_frames``, ``tx_write_errors``: WARN while any were dropped in the last ``diag_poll_window_s``) |
| ``board`` | Board starting up or not ready, unexpected board resets, clock jumps |
| ``firmware`` | Build, version, source hash, parameter layout; unknown build, settings table problems, a ``pro_config.yaml`` value the board refused |
| ``controller`` | Control mode requested and active and why (``control_mode_source``), open loop in use, Nav2 driving in open loop, stall hold, ``cl_flags`` |
| ``drive_left`` / ``drive_right`` | Track not following its command, stalled track, controller at its limit, speed-sensor fault, motor current |
| ``flipper`` | Flipper angle invalid, flipper not moving, offset not calibrated |
| ``battery`` | Battery-overcurrent trip and latch, battery level, pack communication, section A/B voltages (``battery_a_volts``, ``battery_b_volts``, raw counts and scales), dock state (``on_dock_charging``, ``charger_state_raw``; OK note "on the dock, charging") |
| ``thermal`` | Over-temperature, fan not following its command, temperature sensor missing |
| ``safety`` | Software emergency stop, ``cmd_vel`` timeout, waiting for the sticks to be centred (after an emergency-stop release, a lost link or a board restart) |
| ``teleop`` | Controller disconnected or its battery low |
| ``odometry`` | Odometry paused or stale |
| ``polling`` | Register rates below target |

The driver also publishes the older statuses (``diagnostics_legacy: true``, read by scripts): ``roverrobotics_driver: drivetrain`` (why the robot will or will not move, ``control_mode``, ``speed_regulated``, the tracking and stall monitor), ``roverrobotics_driver: firmware controller`` (1 Hz: settings table status, faults, every firmware parameter as value, range, default and target), and on 2.0.7 and later ``roverrobotics_driver: thermal``, ``roverrobotics_driver: battery protection`` and ``roverrobotics_driver: i2c2``.

### Extra values on firmware 2.0.9

These values appear only on a 2.0.9 board (empty while a register has not been read yet):

| Status | Values | When it warns |
| --- | --- | --- |
| ``drive_left`` / ``drive_right`` | ``diro_changes``, ``diro_changes_per_s`` (speed-sensor direction changes), ``diro_glitches_forgiven``, ``diro_glitches_per_s`` (one-edge changes ignored by ``cl_flags`` bit 3), ``breakaway_kicks`` (``cl_flags`` bit 2), ``tach_interval_probe`` | WARN when the direction flickers faster than ``diag_fw9_diro_warn_hz`` (``0`` = off, the default): the speed reading can drop to 0 at low speed. |
| ``controller`` | ``cl_flags``, ``cl_flags_bits``, ``ff_voltage_scale`` (``cl_flags`` bit 6), ``loop_samples_per_s`` (100 = no sample lost), ``flipper_reversals_zero_first``, ``a3930_flags``, ``a3930_flag_changes`` (motor driver chip flags) | WARN when the voltage feedforward has no valid battery voltage, when the timer-driven loop (bit 7) loses samples, or when a motor driver fault flag changes. |
| ``battery`` | ``boot_power_bus_path``, ``boot_battery_name_a`` / ``_b`` (what the board saw at boot), ``soft_limit``, ``soft_limit_cap_duty``, ``soft_limit_engagements`` (bit 5), ``lowv_derate``, ``lowv_cap_duty``, ``lowv_state`` (bit 8), ``oc_counter_now``, ``oc_counter_max_seen`` (how close the battery-overcurrent trip came, out of 11), ``test_hook``, ``test_hook_injections``, ``last_trip_injected`` | WARN when the battery was not recognised at boot, the soft limit or low-voltage derate caps the drive, the battery is low, the overcurrent counter reached 8, or the bench test hook is unlocked or caused the last trip. |
| ``thermal`` | ``fan_startup_status``, ``fan_startup``, ``fan_startup_retries``, ``fan_late_burst``, ``fan_startup_wait_ms`` (fan start-up at boot), ``fan_tach``, ``fan_rotation``, ``fan_boot_rotation_s`` (fan speed sensor), ``fan_chip_reg1c``, ``i2c2_bus_clears``, ``i2c2_errors_total``, ``i2c2_timeouts_total``, ``i2c2_bus_state``, ``thermal_derate``, ``thermal_cap_duty``, ``thermal_effective_c`` (bit 4) | ERROR when the fan start-up failed, the fan is not spinning, the fan controller cannot be reached, or the thermal derate has no valid temperature. WARN when an I2C2 line stays stuck, the bus is cleared more than ``diag_fw9_i2c2_clears_warn_per_min`` times a minute, or the thermal derate limits the drive. ``fan_rotation: tach_unavailable`` means the fan's speed sensor does not report on this robot; that is not a fault. |

The legacy ``roverrobotics_driver: firmware controller`` status also shows ``speed_plausibility_rejects_left`` / ``_right``: readings the firmware's speed check rejected since boot (counts to 31, then starts again at 0).

## Rover Pro troubleshooting

**The robot does not move.** Run ``ros2 run roverrobotics_driver rover_pro_doctor`` and look at the first lines, then see [Why the robot holds still](#why-the-robot-holds-still). The usual causes, in order: an emergency stop (hardware or software), the sticks not centred after an e-stop release or a recovery, the board still starting (up to about 20–25 s after power-on), a firmware the driver does not know, a stall hold, or a lost link.

Common ``/diagnostics`` messages:

| Status | Message (start) | What to do |
| --- | --- | --- |
| ``firmware`` | ``unknown firmware build … motion blocked (allow_unknown_firmware is false)`` | The build is not in the compatibility table. Flash 2.0.9, or set ``allow_unknown_firmware: true`` if you accept the conservative profile. |
| ``firmware`` | ``firmware not identified (…): motors held neutral, still trying`` | The board answers but has not reported its build. Check ``rover_pro: link``; power-cycle the robot if it stays. |
| ``firmware`` | ``settings not as configured: fw.<name> = … outside the board's [min, max], not written`` | A ``pro_config.yaml`` value is outside this firmware's range; the board keeps its own value. Fix it, or put a firmware-specific value in that firmware's ``fw_layout_*`` block. On 2.0.7 and later ``fw.sp_accel`` cannot be 0. |
| ``firmware`` | ``NO_TABLE`` / ``DIRTY`` in ``param_status_bits`` | Expected after a PICkit flash: the board runs on defaults plus the driver's values. |
| ``controller`` | ``firmware_closed_loop needs FW 20004 or later`` / ``… refused: the board's parameter layout …`` | The firmware has no closed loop, or its layout is unknown. The robot drives in open loop. |
| ``controller`` | ``open_loop: speed not regulated`` | The robot runs in ``open_loop``: expected on 2.0.8 and older with ``auto``. Flash 2.0.9 or choose a closed loop for navigation. |
| ``controller`` | ``Nav2 (…) commanding in open_loop`` | Do not navigate in open loop; see above. |
| ``safety`` | ``waiting for a zero command after link recovery`` | Centre the sticks or let go of the pad (a zero ``cmd_vel``). |
| ``safety`` | ``release refused: centre the sticks`` | The e-stop was released while a stick was held. Centre it. |
| ``board`` | ``board not ready (…), robot will not move`` | The board is starting; wait. If it stays, power-cycle the robot. |
| ``board`` | ``… watchdog/trap resets since power-up`` | The board restarted on its own. Capture a bag of ``/diagnostics`` and the driver log and report it. |
| ``link`` | ``/dev/rover-pro missing`` / ``no valid reply for … ms`` | USB cable, board power, udev rule. |
| ``link`` | ``… also opened by pid …`` | Another program holds the port; stop it (``sudo fuser /dev/rover-pro`` shows who). Only one program may use the port. |
| ``link`` | ``serial frames dropped …`` | The computer could not send frames (``tx_dropped_frames``): an overloaded computer or a failing USB link. |
| ``drive_left`` / ``drive_right`` | ``track not moving for … s at … m/s commanded`` | In open loop a track does not move below about 0.16 m/s: use a closed loop or ``open_loop_ff``. In a closed loop, check for a blocked track or a heavy load. |
| ``drive_left`` / ``drive_right`` | ``tach lost, running on feedforward`` | Check that track's motor connector (speed-sensor wires). |
| ``battery`` | ``battery overcurrent latched`` | Release the sticks (or publish zero velocity), then drive more gently. |
| ``thermal`` | ``I2C2 bus stuck`` | A device holds the board's I2C2 bus: temperatures, fan duty and battery A's state of charge cannot be read (the percentage then comes from battery B or the voltage). Power-cycle with the main switch; a soft reset of the board does not clear it. |
| ``thermal`` | ``fan NOT spinning`` / ``fan start-up failed`` | Check the fan and its connector. |
| ``flipper`` | ``flipper offset not calibrated`` | Expected after a PICkit flash; restore or recalibrate the offset. |

**The flipper does not move with a light trigger press.** It only moves past the click, about halfway down the trigger. If it never moves, check ``rover_pro: flipper`` and the ``flipper_min_effort`` setting.

**The fan runs while driving.** On 2.0.7 and later the fan has a floor while the tracks move and for 5 s after (``fw_protection.fan_motion_min``).

**``battery_status.voltage`` or ``percentage`` is NaN, or ``power_supply_status`` is UNKNOWN.** The reading is stale, the board is booting, or the board has not read the dock charger yet. It fills in within a few seconds once the link is up.

**Another tool cannot open ``/dev/rover-pro``.** Stop the robot software first (``sudo systemctl stop roverrobotics``) and check that nothing else has the port open (``sudo fuser /dev/rover-pro``).
