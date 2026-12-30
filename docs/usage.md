# Driving the robot

Source your workspace and launch your robot via:

```bash
ros2 launch roverrobotics_bringup <robot>.launch.py
```
*Valid ``<robot>`` options are: ``zero, pro, mini, miti, max, mega``*

Alternatively,
You may launch with a teleop node which will try to connect to a joystick:
```bash
ros2 launch roverrobotics_bringup <robot>_teleop.launch.py
```

## What each launch file starts

| Part | Started by | What it does |
| --- | --- | --- |
| Robot driver | ``<robot>.launch.py`` | Talks to the motor controllers, follows ``/cmd_vel`` and publishes ``/odometry/wheels`` |
| Robot model | ``<robot>.launch.py`` | Publishes ``/robot_description`` and the transforms between ``base_link``, ``chassis_link`` and ``payload_link``. Edit the URDF for your robot to define new frames or remove links |
| Sensors | ``<robot>.launch.py`` | Starts the LiDARs and the camera that are switched on in ``accessories.yaml``. The IMU and the GPS each have their own launch file and service, so that losing one never stops the robot |
| PS5 controller | ``<robot>_teleop.launch.py`` | Everything above, plus driving with the PS5 (DualSense) controller |

The teleop launch files use ``ps5_controller.launch.py`` by default. To use a PS4 controller instead, either pass ``--gamepad ps4`` to ``setup_rover.sh``, or edit the robot's ``*_teleop.launch.py`` to include ``ps4_controller.launch.py``. Button and axis mappings live in ``ps4_controller_config.yaml`` and ``ps5_controller_config.yaml`` in ``roverrobotics_input_manager/config``; the ``*_jp6`` variants carry the mapping used on JetPack 6 and newer Jetson images, where the pad enumerates differently.

### Controller buttons

| Control | Action |
| --- | --- |
| Left stick, vertical | Forward and reverse speed |
| Right stick, horizontal | Turn rate |
| D-pad up / down | Raise / lower the linear speed scale, up to the robot's speed limit |
| D-pad left / right | Raise / lower the turn speed scale, up to the robot's turn limit |
| **Cross (✕)** | **Software emergency stop.** Latches the robot stopped until reset. |
| **Circle (○)** | **Reset the emergency stop.** The robot resumes on the next stick input. |

The Rover Pro adds the flipper on L2 / R2 and a few controller features of its own; see [Teleop on the Rover Pro (PS5)](rover-pro.md#teleop-on-the-rover-pro-ps5) under [Rover Pro](rover-pro.md).

### What the controller tells you

The controller's light bar and rumble report what the robot is doing, so you can watch the robot instead of a screen. One rule per colour: **red means stopped and you can clear it from the pad; magenta means something is broken and no button will help.**

| Light bar | Meaning | What to do |
| --- | --- | --- |
| Dim green | Idle, you have control | Drive |
| Green | Driving | — |
| **Red, steady** | Software emergency stop engaged | Press Circle to release |
| **Red, slow blink** | Stopped because the controller link dropped | Press Circle once back in range |
| **Orange, steady** | Released, but a stick is still held | Centre the sticks |
| **Magenta, fast blink** | A motor controller is not answering, or the driver has died | Go and look at the robot; see ``/diagnostics`` |
| **Magenta, slow blink** | The robot software is not running at all | The light is frozen at its last state; restart the service |
| Dim magenta, steady | Waiting for the driver at start-up | Normal for a few seconds after boot |
| **Cyan, 1 Hz / 3 Hz** | Robot battery low (25%) / critical (10%), read with the motors at rest | Charge the robot |
| **Yellow, five flashes a minute** | The **controller's own** battery is below 20% | Charge the controller before it drops the link |
| Blue | Autonomy has the wheels | — |

Rumble carries the same information for when the controller is not in view:

| Feel | Meaning |
| --- | --- |
| One long buzz | Emergency stop engaged, or the robot stopped itself when the link dropped |
| Three firm taps | A motor controller is not answering, or the driver has died |
| One short tap | Speed scale changed with the D-pad |
| Two light taps | A D-pad press was refused because the speed is already at its limit, or a command was clipped by the limit |
| Soft tap every 2 s | The controller link is degrading; you are near the edge of range |
| Heartbeat, slow then doubled | Robot battery low, then critical |
| Five buzzes a minute, left side | The controller's own battery is low |

The robot battery level is worked out from the pack voltage, which dips while the motors pull hard and rises while they brake. The controller therefore reads the level only once the sticks have been still for 3 s, and keeps the last reading while you drive, so driving no longer sets off the critical warning on a battery that is only low. A battery that really drops shows it at the next pause. Commands from navigation do not count as driving here, so during autonomy the level is read as it comes.

On a PS5 controller the triggers also stiffen into a wall you cannot pull through while the robot is stopped by an emergency stop or a fault. PS4 controllers have no adaptive triggers and simply ignore this.

This needs write access to the controller's raw device, which the install scripts' udev rules grant to the ``plugdev`` group. Without it the driver logs one line and the controller works exactly as before, minus the light and rumble. Controllers that are not PlayStation pads have no programmable light, so they get rumble only.

The estop buttons work on both the PS4 and the PS5 controller. They are defined in ``roverrobotics_input_manager/config/topics.yaml`` by button name (``A`` for Cross, ``B`` for Circle), and every controller config maps those names to the correct physical buttons for its kernel driver, so no per-controller change is needed. A single press sends a single message; holding the button does not repeat it.

### When the controller goes out of range

If a controller connected to the robot goes out of range, its link can stall without disconnecting, and the joystick driver keeps repeating the last stick position ([ros-drivers/joystick_drivers#92](https://github.com/ros-drivers/joystick_drivers/issues/92)), so the robot would keep driving. The input manager watches the controller's own report stream instead: a connected PS4 or PS5 controller sends several hundred reports a second even with the sticks still. If none arrive for 0.5 s, it sends one stop command and ignores the sticks until the controller is back **and the operator presses the emergency-stop reset button (Circle)**. Centred sticks are not accepted as proof: after a controller powers off and on, the joystick driver reports a stick that is still held as centred until it next moves, so a held stick would have re-armed the robot on its own. It needs read access to the controller's raw device, which the install scripts' udev rules give; without it, it logs a warning and the controller works as before. Commands from anything else, such as navigation or remote teleoperation, are not affected.
