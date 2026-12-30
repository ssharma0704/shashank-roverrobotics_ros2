# Simulation

The simulation has its own repository: **[Rover Land](https://github.com/ssharma0704/shashank_rover_land/tree/lyrical)** (``lyrical`` branch, under development: ROS 2 Lyrical, Gazebo Jetty). It has test worlds (a mobility course with ramps, stairs and rubble, a warehouse with loading docks, an apartment, a farm and a city block), every Rover robot including the tracked Pro with flippers, several robots in one world, a drone, and PS5/PS4 driving. Its README walks through the whole install, starting from a fresh Ubuntu 26.04.

The robot models it uses are the ones in this repository (``roverrobotics_description``), so the simulated robots match the real ones; Rover Land's ``rover.repos`` fetches this repository for you:

```bash
mkdir -p ~/rover_ws/src && cd ~/rover_ws/src
git clone -b lyrical https://github.com/ssharma0704/shashank_rover_land.git rover_land
vcs import < rover_land/rover.repos
cd ~/rover_ws && rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install --packages-up-to roverrobotics_gazebo
source install/setup.bash
ros2 launch roverrobotics_gazebo world.launch.py
```

The package inside Rover Land keeps the name ``roverrobotics_gazebo``, so existing launch commands (``ros2 launch roverrobotics_gazebo <robot>_gazebo.launch.py``) still work once it is installed. If you have an older clone of this repository that still contains ``roverrobotics_gazebo/``, ``git pull`` first, or colcon reports two packages with the same name.
