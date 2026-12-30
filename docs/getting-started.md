# Getting started

This page is for anyone who has never used ROS. It takes you from a fresh computer to a driving robot, and shows where everything lives. You do not need to read the other pages to get started.

## What you need

- A Rover robot (Mini, MITI, MAX, MEGA, Pro or Zero).
- One computer that runs ROS and drives the robot, connected to it (for example an NVIDIA Jetson mounted on the robot). It must run **Ubuntu 24.04** for the ``jazzy`` branch or **Ubuntu 22.04** for the ``humble`` branch (on a Jetson: JetPack 7 or JetPack 6). The install script picks the right branch for you. The robot does not include a computer.
- An internet connection on that computer, and a keyboard and screen or an SSH connection to it.
- A PS5 or PS4 controller to drive with.

## ROS words in plain English

You will see these words below and in the rest of the documentation:

| Word | What it means here |
| --- | --- |
| **ROS 2** | The software framework the robot runs on. It is installed for you. |
| **Workspace** | The folder that holds the robot's software: ``~/rover_workspace``. |
| **Package** | One folder of related software inside the workspace, for example the driver. |
| **Config file** | A text file (``.yaml``) with settings you can edit, such as top speed or which sensors are on. |
| **Build** | Turning the source files into the version the robot runs. Needed after you edit a config file. |
| **Launch file** | A file that starts several programs together, for example the driver plus the controller. |
| **Topic** | A named stream of data, such as ``/imu/data`` for the IMU or ``/scan`` for the LiDAR. |
| **Service** | ``roverrobotics.service``: starts the robot software automatically every time the computer boots. |

## Step 1: Install everything

The install script does all the work. On the computer connected to the robot, open a terminal and run:

```bash
git clone https://github.com/RoverRobotics/rover_install_scripts_ros2
cd rover_install_scripts_ros2
./setup_rover.sh
```

It asks a few questions. Good answers for a first install:

- **Robot:** pick your robot. A MAX also asks for its wheel size (13 or 15 inch).
- **Controller:** PS5 or PS4, whichever you have.
- **Start at boot (service):** yes. The robot is then ready to drive every time it powers on.
- **IMU (BNO055)** and **LiDAR (RPLIDAR S2):** say yes if your robot has them. This installs their software; you switch them on in Step 5.
- **RealSense camera:** yes if your robot has one.

The install takes from about 15 minutes to an hour, depending on the computer and the options. Progress is shown on screen and saved to ``~/rover_setup.log``. Reboot when it finishes.

## Step 2: Drive

1. **Put the robot on a stand with the wheels off the ground for your first test.**
2. Pair the controller once: on the computer run ``bluetoothctl``, then ``pairable on`` and ``scan on``, hold the controller's pairing buttons (PS5: Create + PS; PS4: Share + PS) until it flashes, then ``pair <address>``, ``trust <address>``, ``connect <address>`` and ``exit``.
3. Drive with the left stick (forward and back) and the right stick (turning).
4. **Cross (✕) is the emergency stop. Circle (○) releases it.** Try both before driving on the ground.

All buttons are listed under [Controller buttons](usage.md#controller-buttons).

## Step 3: Everyday commands

Open a terminal on the computer and use these:

| To do this | Run |
| --- | --- |
| See whether the robot software is running | ``systemctl status roverrobotics`` |
| Restart it (after a settings change, or if it misbehaves) | ``sudo systemctl restart roverrobotics`` |
| Stop it | ``sudo systemctl stop roverrobotics`` |
| Start it again | ``sudo systemctl start roverrobotics`` |
| Watch its messages live (Ctrl+C to quit) | ``journalctl -u roverrobotics -f`` |
| List all data streams (topics) | ``ros2 topic list`` |
| Check that a stream is updating, and how fast | ``ros2 topic hz /odometry/wheels`` |
| Print the data of a stream | ``ros2 topic echo /odometry/wheels`` (Tab completes names) |

If you did not install the service, start the robot by hand instead, and keep that terminal open while you drive:

```bash
ros2 launch roverrobotics_bringup <robot>_teleop.launch.py
```

Replace ``<robot>`` with ``mini``, ``miti``, ``max``, ``mega``, ``pro`` or ``zero``.

## Step 4: Change a setting

Robot and sensor settings live in config files in the ``roverrobotics_bringup`` package. The general recipe is always the same:

1. **Edit** the file, for example with ``nano``:
   ```bash
   nano ~/rover_workspace/src/roverrobotics_ros2/roverrobotics_bringup/config/accessories.yaml
   ```
   Save with Ctrl+O and Enter, quit with Ctrl+X. Keep the indentation (spaces at the start of lines) exactly as it is.
2. **Build**, so the robot uses the edited file:
   ```bash
   cd ~/rover_workspace
   colcon build
   ```
3. **Restart** the robot software:
   ```bash
   sudo systemctl restart roverrobotics
   ```

Edits in ``~/rover_workspace/src`` do nothing until you build. If a change seems to have no effect, you probably skipped the build.

## Step 5: Turn on your sensors

The IMU, LiDARs and camera are all switched on in one file, ``accessories.yaml``. Each one has its own short guide in [Sensors](sensors.md), written for beginners.

## Where things are

Everything is inside ``~/rover_workspace/src/roverrobotics_ros2``:

| Folder or file | What it holds | Do you edit it? |
| --- | --- | --- |
| ``roverrobotics_bringup/config/robots/<robot>_config.yaml`` | Your robot's settings: speed limits, wheel size, motor control | Sometimes |
| ``roverrobotics_bringup/config/accessories.yaml`` | Which sensors are on, and their settings | Yes, to add sensors |
| ``roverrobotics_input_manager/config/topics.yaml`` | What each controller button does | Rarely |
| ``roverrobotics_bringup/launch/`` | Launch files that start the robot (``max.launch.py``, ``max_teleop.launch.py`` and so on) | Rarely |
| ``roverrobotics_navigation/`` | SLAM and Nav2 launch files and settings | For autonomous navigation |
| ``roverrobotics_description/urdf/`` | The 3D model of each robot and where each sensor is mounted | Only if you move a sensor |
| ``roverrobotics_driver/src`` and ``library/`` | The driver's source code | No |

The MAX has one config per wheel size: ``max_130_config.yaml`` for 13 inch wheels and ``max_150_config.yaml`` for 15 inch. The install script points the MAX launch files at the right one.
