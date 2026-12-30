# ROS 2 Driver for Rover Robots

Driver, robot models, controller teleop, SLAM and navigation for Rover Robotics robots: Mini, MITI, MAX, MEGA, Rover Pro and Zero.

> [!WARNING]
> **The ``lyrical`` branch is under development. Do not use it on a robot yet.** It is a port of the ``jazzy`` branch to ROS 2 Lyrical on Ubuntu 26.04 and has not been tested on hardware. Test results and instructions elsewhere in this documentation were written for Humble and Jazzy. For a working robot use the ``jazzy`` or ``humble`` branch. See [Lyrical port status](docs/lyrical-status.md).

> [!IMPORTANT]
> **Rover Pro owners: update the motor-board firmware and this driver together.** The driver identifies the firmware build at every start and enables only what that build supports; the firmware's closed loop, settings table and safety features need a matching driver. Update the driver first, then flash the firmware, then check the build the driver reports. The recommended firmware is 2.0.9 (BuildNO 20009). See [Rover Pro](docs/rover-pro.md) for what is new, how to read the firmware version, the compatibility table and the flashing guide.

## Branches

Use the branch that matches your ROS 2 distribution. On a Jetson, that follows from the JetPack version.

| Branch | Ubuntu | ROS 2 | Jetson | State |
| --- | --- | --- | --- | --- |
| ``humble`` | 22.04 | Humble | JetPack 6 | Stable |
| ``jazzy`` | 24.04 | Jazzy | JetPack 7 | Stable |
| ``lyrical`` | 26.04 | Lyrical | not tested | Under development |

## Quick start

To build this branch on Ubuntu 26.04 with ROS 2 Lyrical:

```bash
mkdir -p ~/rover_workspace/src && cd ~/rover_workspace/src
git clone -b lyrical https://github.com/ssharma0704/shashank-roverrobotics_ros2.git
cd ~/rover_workspace
rosdep install --from-paths src --ignore-src -y
colcon build
source install/setup.bash
```

| To do this | Run |
| --- | --- |
| Start a robot | ``ros2 launch roverrobotics_driver <robot>.launch.py`` |
| Start a robot and drive it with a PS5 controller | ``ros2 launch roverrobotics_driver <robot>_teleop.launch.py`` |
| Build a map | ``ros2 launch roverrobotics_driver slam_launch.py`` |
| Navigate in a saved map | ``ros2 launch roverrobotics_driver navigation_launch.py robot:=<robot> map_file_name:=<path_to_map_file>`` |
| Look at a robot model in RViz | ``ros2 launch roverrobotics_description display.launch.py robot:=<model>`` |

``<robot>`` is ``mini``, ``miti``, ``max``, ``mega``, ``pro`` or ``zero``. ``max`` starts a MAX 150 unless you change it, see [Getting started](docs/getting-started.md#where-things-are). SLAM and navigation need [a few extra packages](docs/navigation.md).

**Put the robot on a stand with the wheels off the ground for your first test.** On the controller, Cross (✕) is the emergency stop and Circle (○) releases it.

## Documentation

| Page | What is in it |
| --- | --- |
| [Getting started](docs/getting-started.md) | From a fresh computer to a driving robot, for first-time ROS users |
| [Installation](docs/installation.md) | The install script, and building by hand |
| [Driving the robot](docs/usage.md) | Launch files, controller buttons, lights and rumble |
| [Driver configuration](docs/configuration.md) | Every setting in ``<robot>_config.yaml`` |
| [Topics and units](docs/topics.md) | What the driver publishes and subscribes to |
| [Rover Pro](docs/rover-pro.md) | Firmware, control modes, tuning, diagnostics |
| [Sensors](docs/sensors.md) | IMU, LiDAR, GPS and camera |
| [Robot models](docs/robot-models.md) | URDF files, transforms and sensor mounts |
| [Navigation and SLAM](docs/navigation.md) | Nav2, SLAM Toolbox and robot_localization |
| [Simulation](docs/simulation.md) | Rover Land, the Gazebo simulation |
| [Troubleshooting](docs/troubleshooting.md) | Common problems and fixes |
| [Lyrical port status](docs/lyrical-status.md) | What has been tested on this branch, and known issues |
| [Changelog](CHANGELOG.md) | Release notes |

## Where things are

```
roverrobotics_driver/
  config/                 robot, controller and sensor settings
    navigation/           Nav2 and robot_localization settings, robot outlines
    slam_configs/         SLAM Toolbox settings
    rviz_configs/         RViz layouts
  launch/                 <robot>.launch.py, <robot>_teleop.launch.py, imu and gps
    navigation/           SLAM and Nav2
    controllers/          PS4 and PS5 controllers
    common/               shared parts, included by the other launch files
  src/, include/          the driver node
  library/librover/       motor controller protocols and wheel control
  maps/                   example map
  scripts/                rover_pro_doctor
  test/
roverrobotics_description/  robot models (URDF and meshes) and the RViz viewer
roverrobotics_input_manager/  controller input, lights and rumble
docs/
```

``ros2 launch`` finds a launch file by its name in any of these folders, so the folder is not part of the command. The [install script](https://github.com/RoverRobotics/rover_install_scripts_ros2) edits the robot launch files, the robot and controller configs and ``accessories.yaml`` by path, so keep those where they are.

## License

Apache 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE).
