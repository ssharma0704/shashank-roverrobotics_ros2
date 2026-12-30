# Installation

Installation is made simple through two options:

### Option 1 (recommended): Using the provided install script in the ``rover_install_scripts_ros2`` repo

Clone this repo: [rover_install_scripts_ros2](https://github.com/RoverRobotics/rover_install_scripts_ros2)

Then, follow the instructions in the setup script.

```

git clone https://github.com/RoverRobotics/rover_install_scripts_ros2

cd rover_install_scripts_ros2

bash setup_rover.sh

```

This install script will ask you which robot you wish to install and additionally asks if you want to create a roverrobotics.service, setup udev rules, etc. The service automatically starts on computer boot up and runs our robot driver. If you do not wish for it to automatically start, please decline the service creation. For the mini or miti, most have a can-to-usb converter that the script will set up the drivers for. If you wish, you can also plug a micro usb into the vesc port that controls the rear right hub motor. You must also change the config file for the mini or miti to use ``comm_type: serial`` and set the corresponding ``/dev/tty*`` port.

Once the install is finished you are good to go!

### Option 2: Manually build (No service creation, you can run setup_rover.sh and only create the service if you wish)

Clone our repository into your workspace and ``colcon build`` like any other package. Source the installation and you are ready to go. This does not create udev rules, our roverrobotics.service, or set up the can device if you are using a mitiy or mini with a can-to-usb converter. You can run the install script to do that if you wish. We **highly recommend** using the install script to perform a proper installation.

```

cd <ros2_ws>/src

git clone https://github.com/RoverRobotics/roverrobotics_ros2.git -b ${ROS_DISTRO}

cd ..

colcon build

source install/setup.sh

```

### Without navigation

Nav2 and SLAM Toolbox are large. If the robot does not navigate on its own, leave the ``roverrobotics_navigation`` package out before you install the dependencies and build. Leave out ``roverrobotics`` too, because it depends on every package:

```
touch src/<this_repository>/roverrobotics_navigation/COLCON_IGNORE
touch src/<this_repository>/roverrobotics/COLCON_IGNORE
```
