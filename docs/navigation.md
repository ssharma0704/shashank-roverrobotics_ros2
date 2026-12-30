# Navigation and SLAM

The ``roverrobotics_navigation`` package builds a map with SLAM Toolbox and drives the robot in it with Nav2. The launch files are in ``launch``, the Nav2 and robot_localization settings in ``config`` and the SLAM Toolbox settings in ``config/slam_configs``.

The robot needs a 2D LiDAR that publishes ``/scan``, and an IMU that publishes ``/imu/data`` for the position filter. See [Sensors](sensors.md).

``rosdep install --from-paths src`` installs Nav2, SLAM Toolbox and robot_localization with the other dependencies. To install them by hand:

```bash
sudo apt install ros-$ROS_DISTRO-navigation2 ros-$ROS_DISTRO-nav2-bringup ros-$ROS_DISTRO-slam-toolbox ros-$ROS_DISTRO-robot-localization
```

In simulation, add ``use_sim_time:=true`` to every launch command on this page.

## Build a map

Start the robot with a controller, so that you can drive it:

```bash
ros2 launch roverrobotics_bringup <robot>_teleop.launch.py
```

In a second terminal, start SLAM:

```bash
ros2 launch roverrobotics_navigation slam.launch.py
```

To watch the map grow, open RViz in a third terminal:

```bash
rviz2 -d $(ros2 pkg prefix --share roverrobotics_navigation)/rviz/slam_rviz_layout.rviz
```

Drive slowly through the whole area, then save the map while SLAM is still running:

```bash
ros2 run roverrobotics_navigation save_map.sh ~/maps/my_map
```

This writes four files. Keep them together:

| File | Used for |
| --- | --- |
| ``my_map.posegraph``, ``my_map.data`` | Navigation: SLAM Toolbox finds the robot in this map |
| ``my_map.pgm``, ``my_map.yaml`` | A picture of the map, for people and other tools |

Stop SLAM with Ctrl+C before you navigate. Both publish ``map`` -> ``odom``, so they can't run together.

## Navigate in a saved map

With the robot running, start navigation. Give the map without an extension:

```bash
ros2 launch roverrobotics_navigation navigation.launch.py robot:=<robot> map_file_name:=$HOME/maps/my_map
```

Open RViz, then set a goal with the **2D Goal Pose** button:

```bash
rviz2 -d $(ros2 pkg prefix --share roverrobotics_navigation)/rviz/nav2_default_view.rviz
```

| Argument | Default | What it does |
| --- | --- | --- |
| ``robot`` | none | Plans with this robot's outline: ``mini, miti, max, mega, pro, flipper, pro_2wd, zero`` |
| ``map_file_name`` | none | Path to the saved map, without an extension |
| ``slam`` | ``False`` | ``True`` builds a new map while navigating, instead of using a saved one |
| ``use_sim_time`` | ``false`` | ``true`` in simulation |
| ``params_file`` | ``config/nav2_params.yaml`` | Your own Nav2 settings |

The outlines are in ``config/robot_footprints.yaml``; enlarge yours if the robot carries something that sticks out. The inflation radius of both costmaps grows with the outline. Without ``robot``, the footprint in ``nav2_params.yaml`` is used.

## Transforms

These tools require the following transformations:
```
base_link -> odom   ## Provided by the robot_localization package
odom -> map         ## Provided by slam_toolbox
```

We highly recommend reading through the documentation for Nav2, Slam Toolbox, and Robot Localization to understand how navigation and slam works and walk through our provided configs to familiarize yourself with the concepts. Linked below are the docs for these packages.

[(1) Robot Localization Github](https://github.com/cra-ros-pkg/robot_localization) | 
[Robot Localization Tutorial by Automatic Addison](https://automaticaddison.com/sensor-fusion-using-the-robot-localization-package-ros-2/)

[(2) Navigation2 Documentation](https://navigation.ros.org/) | 
[Navigation2 Github](https://github.com/ros-planning/navigation2)

[(3) Slam Toolbox Github and Docs](https://github.com/SteveMacenski/slam_toolbox)

We also recommend these ROS2 tutorial playlists from [Articulated Robotics](https://www.youtube.com/@ArticulatedRobotics/featured):

[(1) Getting Ready to Build with ROS](https://www.youtube.com/playlist?list=PLunhqkrRNRhYYCaSTVP-qJnyUPkTxJnBt)

[(2) Various ROS Tutorials from simulation to building a robot to software](https://www.youtube.com/playlist?list=PLunhqkrRNRhYAffV8JDiFOatQXuU-NnxT)
