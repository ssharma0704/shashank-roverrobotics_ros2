# Lyrical port status

Under development, in [ssharma0704/shashank-roverrobotics_ros2](https://github.com/ssharma0704/shashank-roverrobotics_ros2/tree/lyrical). To build it on Ubuntu 26.04 with ROS 2 Lyrical:

```bash
cd ~/rover_workspace/src
git clone -b lyrical https://github.com/ssharma0704/shashank-roverrobotics_ros2.git
cd ~/rover_workspace
rosdep install --from-paths src --ignore-src -y
colcon build
```

**Status: under development, simulation testing only (December 2026).** ✅ passed, ⏳ not tested yet, ❌ not supported yet.

| Robot | Simulation | Real robot |
| --- | --- | --- |
| Mini | ✅ | ⏳ |
| MITI, MITI Neo | ✅ | ⏳ |
| MAX 130, MAX 150 | ✅ | ⏳ |
| MAX 130 Neo, MAX 150 Neo | ✅ drive only (the models have no LiDAR or IMU) | ⏳ |
| MEGA | ✅ | ⏳ |
| Rover Pro (tracked, flippers) | ✅ | ⏳ |
| Pro 4WD, Pro 2WD | ✅ | ⏳ |
| Zero | ✅ with the 2WD model standing in | ⏳ |

*Simulation ✅* means: the robot was driven straight and turned in place in [Rover Land](https://github.com/ssharma0704/shashank_rover_land/tree/lyrical) on Gazebo Jetty, with straight-line odometry within 2% of the true distance, a full stop, and LiDAR and IMU data where the model has them. Measured turns were within about 3% of the same test on Jazzy.

**The simulation does not run the motor driver.** Gazebo stands in for the motors, so the ``roverrobotics_driver`` node, the CAN and serial links, the emergency stop on the motors and the battery readings still need a real robot.

| Feature | State |
| --- | --- |
| Build (Ubuntu 26.04, amd64) | ✅ no warnings with the default flags |
| Unit tests, including the driver against simulated motor controllers | ✅ |
| Nav2 with SLAM Toolbox | ✅ in simulation: a Mini and a MEGA mapped a maze and reached three goals each, 0.30 to 0.33 m from the target (the goal tolerance is 0.35 m), with the map position within 2 cm of the true one. ⏳ on a robot |
| Nav2 in a saved map | ✅ in simulation: a Mini reached the same three goals. ⏳ on a robot |
| PS4 and PS5 controllers | ✅ stick, stop and reset mapping with simulated input. ⏳ with a real controller |
| BNO055 IMU, GPS, RealSense, SICK multiScan | ⏳ |
| RPLIDAR S2 | ❌ no ``rplidar_ros`` package for Lyrical yet; build it from source (⏳) |
| NVIDIA Jetson (arm64) | ⏳ |
| Install scripts | ⏳ |

Differences from ``jazzy``: Nav2 is set to keep publishing plain ``Twist`` on ``/cmd_vel`` (``enable_stamped_cmd_vel: false``), which is what the driver reads. If you use your own Nav2 parameters, keep that line, or the robot will not move.

The ``robot_localization`` filter is a lifecycle node on Lyrical, so ``robot_localizer.launch.py`` starts it with ``autostart``. If you launch ``ekf_node`` yourself, configure and activate it, or there is no ``odometry/filtered`` and no ``odom`` -> ``base_link`` transform.

The Mini 2WD and the MITI 65 are not supported on Lyrical. Their models, configs and launch files, and the Mini 2WD driver, were removed.

Known issues:

- **Nav2 footprint:** without ``robot:=<name>``, ``navigation.launch.py`` uses one 0.55 x 0.46 m footprint for every robot. Pass your robot's name, see [Navigation and SLAM](navigation.md). The outlines come from the 3D models and have not been checked against real robots.
- **Nav2 while mapping:** with ``slam:=True`` a MEGA sometimes gave up on a detour through space it had not mapped yet (``Path extraction exhausted`` in the log). Send the goal again, or navigate in a saved map.
- **Rover Land:** the simulator publishes ``odom`` -> ``base_link`` itself, on top of the filter's. Turn that off in the simulator when you run SLAM or Nav2 against it.
