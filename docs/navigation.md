# Navigation and SLAM

We have provided launch files and configs for Navigation2 and Slam Toolbox. They are available in the ``roverrobotics_driver`` package: the launch files in ``launch/navigation``, the Nav2 and robot_localization settings in ``config/navigation`` and the Slam Toolbox settings in ``config/slam_configs``.

They are optional, so ``rosdep install`` does not install them. Install them once before using these launch files:
```bash
sudo apt install ros-$ROS_DISTRO-navigation2 ros-$ROS_DISTRO-nav2-bringup ros-$ROS_DISTRO-slam-toolbox ros-$ROS_DISTRO-robot-localization
```
Without them, ``navigation_launch.py`` stops with ``No module named 'nav2_common'``.

They can be launched with the following launch commands:
```
ros2 launch roverrobotics_driver slam_launch.py
ros2 launch roverrobotics_driver navigation_launch.py map_file_name:=<path_to_map_file>
```

If you are using simulation, specify the use_sim_time parameter to be true:
```
ros2 launch roverrobotics_driver slam_launch.py use_sim_time:=true
ros2 launch roverrobotics_driver navigation_launch.py use_sim_time:=true map_file_name:=<path_to_map_file>
```

Note the parameter map_file_name. When using nav2, it is required to specify the absolute path to your map without any extension. Please use the slam toolbox plugin in rviz2 to save and serialize map files. For instance, if I saved my map as my_map, I would have the following files:

my_map.pgm
my_map.yaml
my_map.posegraph
my_map.data

To properly launch nav2, I would run:

``ros2 launch roverrobotics_driver navigation_launch.py map_file_name:=/path/to/map/my_map``

Add ``robot:=<name>`` so Nav2 plans with your robot's size:

``ros2 launch roverrobotics_driver navigation_launch.py robot:=mega map_file_name:=/path/to/map/my_map``

Valid names are ``mini, miti, max, mega, pro, flipper, pro_2wd, zero``. The outlines are in ``config/navigation/robot_footprints.yaml``; enlarge yours if the robot carries something that sticks out. The inflation radius of both costmaps grows with the outline. Without ``robot``, the footprint in ``nav2_params.yaml`` is used.

Note, I omit any extensions when specifying the map and just use the name of the map. This way slam toolbox localization loads the map using all files specified above.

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
