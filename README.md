# Rover Robotics ROS 2 Driver, SLAM and Navigation

[![CI](https://github.com/ssharma0704/shashank-roverrobotics_ros2/actions/workflows/ci.yml/badge.svg?branch=lyrical)](https://github.com/ssharma0704/shashank-roverrobotics_ros2/actions/workflows/ci.yml)

Everything to run a Rover Robotics robot with ROS 2: Mini, MITI, MAX, MEGA, Rover Pro and Zero.

- **Drive** the robot with a PS5 or PS4 controller, or from your own ROS 2 nodes.
- **Map** a building with a LiDAR, using SLAM Toolbox.
- **Navigate** in that map with Nav2, planning with your robot's real size.
- **Simulate** any of the robots in Gazebo with [Rover Land](docs/simulation.md).

> [!WARNING]
> **The ``lyrical`` branch is under development. Do not use it on a robot yet.** It is a port of the ``jazzy`` branch to ROS 2 Lyrical on Ubuntu 26.04 and has not been tested on hardware. Test results and instructions elsewhere in this documentation were written for Humble and Jazzy. For a working robot use the ``jazzy`` or ``humble`` branch. See [Lyrical port status](docs/lyrical-status.md).

> [!IMPORTANT]
> **Rover Pro owners: update the motor-board firmware and this driver together.** The driver identifies the firmware build at every start and enables only what that build supports; the firmware's closed loop, settings table and safety features need a matching driver. Update the driver first, then flash the firmware, then check the build the driver reports. The recommended firmware is 2.0.9 (BuildNO 20009). See [Rover Pro](docs/rover-pro.md) for what is new, how to read the firmware version, the compatibility table and the flashing guide.

## Install

On Ubuntu 26.04 with ROS 2 Lyrical:

```bash
mkdir -p ~/rover_workspace/src && cd ~/rover_workspace/src
git clone -b lyrical https://github.com/ssharma0704/shashank-roverrobotics_ros2.git roverrobotics_ros2
cd ~/rover_workspace
rosdep install --from-paths src --ignore-src -y
colcon build
source install/setup.bash
```

[Installation](docs/installation.md) covers building without navigation. New to ROS? Begin with [Getting started](docs/getting-started.md).

## What do you want to do?

| To do this | Run | Guide |
| --- | --- | --- |
| Drive with a PS5 controller | ``ros2 launch roverrobotics_bringup <robot>_teleop.launch.py`` | [Driving](docs/usage.md) |
| Start the robot without a controller | ``ros2 launch roverrobotics_bringup <robot>.launch.py`` | [Driving](docs/usage.md) |
| Build a map | ``ros2 launch roverrobotics_navigation slam.launch.py`` | [Navigation](docs/navigation.md#build-a-map) |
| Save the map | ``ros2 run roverrobotics_navigation save_map.sh ~/maps/my_map`` | [Navigation](docs/navigation.md#build-a-map) |
| Navigate in the map | ``ros2 launch roverrobotics_navigation navigation.launch.py robot:=<robot> map_file_name:=$HOME/maps/my_map`` | [Navigation](docs/navigation.md#navigate-in-a-saved-map) |
| Look at a robot model | ``ros2 launch roverrobotics_description display.launch.py robot:=<model>`` | [Robot models](docs/robot-models.md) |
| Switch on a sensor | Edit ``roverrobotics_bringup/config/accessories.yaml`` | [Sensors](docs/sensors.md) |
| Change speed limits or motor settings | Edit ``roverrobotics_bringup/config/robots/<robot>_config.yaml`` | [Configuration](docs/configuration.md) |

| ``<robot>`` | Robot | Settings file |
| --- | --- | --- |
| ``mini`` | Mini | ``mini_config.yaml`` |
| ``miti`` | MITI | ``miti_config.yaml`` |
| ``max`` | MAX, 15 inch wheels unless [changed](docs/getting-started.md#where-things-are) | ``max_150_config.yaml`` or ``max_130_config.yaml`` |
| ``mega`` | MEGA | ``mega_config.yaml`` |
| ``pro`` | Rover Pro | ``pro_config.yaml`` |
| ``zero`` | Rover Zero | ``zero_config.yaml`` |

> [!CAUTION]
> Put the robot on a stand with the wheels off the ground for your first test. On the controller, **Cross (✕) is the emergency stop** and Circle (○) releases it.

## How it fits together

```mermaid
flowchart LR
    subgraph bringup [roverrobotics_bringup]
        start["&lt;robot&gt;_teleop.launch.py"]
        sensors[LiDAR, IMU, GPS, camera]
    end
    subgraph input [roverrobotics_input_manager]
        pad[PS4 / PS5 controller]
    end
    subgraph drv [roverrobotics_driver]
        node[Driver node]
    end
    subgraph desc [roverrobotics_description]
        model[Robot model]
    end
    subgraph nav [roverrobotics_navigation]
        slam[SLAM Toolbox]
        filter[Position filter]
        nav2[Nav2]
    end
    motors([Motor controllers])

    start -. starts .-> pad
    start -. starts .-> node
    start -. loads .-> model
    pad -- /cmd_vel --> node
    nav2 -- /cmd_vel --> node
    node <--> motors
    node -- /odometry/wheels --> filter
    sensors -- /imu/data --> filter
    sensors -- /scan --> slam
    sensors -- /scan --> nav2
    filter -- odometry --> nav2
    slam -- map --> nav2
```

## Where everything lives

```text
roverrobotics_ros2/
├── roverrobotics/                  metapackage: depends on all the packages below
├── roverrobotics_bringup/          starts a robot and its sensors
│   ├── launch/                     <robot>.launch.py, <robot>_teleop.launch.py, imu, gps
│   │   └── common/                 shared parts, included by the files above
│   ├── config/
│   │   ├── robots/                 one settings file per robot
│   │   └── accessories.yaml        sensors on or off
│   └── rviz/
├── roverrobotics_navigation/       mapping and autonomous driving
│   ├── launch/                     slam.launch.py, navigation.launch.py
│   │   └── common/
│   ├── config/                     Nav2, position filter and robot outlines
│   │   └── slam_configs/
│   ├── maps/                       example map
│   ├── rviz/
│   └── scripts/                    save_map.sh
├── roverrobotics_input_manager/    PS4 and PS5 controllers
│   ├── launch/
│   ├── config/                     button maps
│   └── scripts/
├── roverrobotics_driver/           the driver node
│   ├── include/, src/
│   ├── library/librover/           motor controller protocols and wheel control
│   └── scripts/                    rover_pro_doctor
├── roverrobotics_description/      robot models
│   ├── launch/                     display.launch.py
│   ├── meshes/
│   ├── rviz/
│   └── urdf/                       max, mega, mini, miti, rover, accessories
└── docs/                           the guides below
```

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
| [Contributing](CONTRIBUTING.md) | Where things go, tests and pull requests |

## Branches

Use the branch that matches your ROS 2 distribution. On a Jetson, that follows from the JetPack version.

| Branch | Ubuntu | ROS 2 | Jetson | State |
| --- | --- | --- | --- | --- |
| ``humble`` | 22.04 | Humble | JetPack 6 | Stable |
| ``jazzy`` | 24.04 | Jazzy | JetPack 7 | Stable |
| ``lyrical`` | 26.04 | Lyrical | not tested | Under development |

## License

Apache 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE).
