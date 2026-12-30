# Contributing

Fixes and new features are welcome as pull requests. To report a problem, write to info@roverrobotics.com with the robot model, the ROS 2 distribution, the branch and the driver's startup log.

## Set up

Each ROS 2 distribution has its own branch: ``humble``, ``jazzy`` and ``lyrical``. Start your work from the branch you want to change, and open the pull request against that same branch.

Install the workspace as described in the [README](README.md#install), then set up the checks that run on every commit:

```bash
pipx install pre-commit
cd ~/rover_workspace/src/roverrobotics_ros2
pre-commit install
```

## Where things go

| Change | Package |
| --- | --- |
| Motor controller protocols, speed control, the driver node | ``roverrobotics_driver`` |
| Starting a robot, robot settings, sensors | ``roverrobotics_bringup`` |
| Controller buttons and gamepad support | ``roverrobotics_input_manager`` |
| SLAM, Nav2, position filter, maps | ``roverrobotics_navigation`` |
| URDF files, meshes, sensor mounts | ``roverrobotics_description`` |

- Launch files that a user runs go in ``launch/``. Parts that only other launch files include go in ``launch/common/``.
- Name launch files ``<what>.launch.py``. Every file name must be unique within its package, because ``ros2 launch`` searches all folders of the package by name.
- Name a robot's settings file ``<robot>_config.yaml`` and put it in ``roverrobotics_bringup/config/robots``.
- The [install script](https://github.com/RoverRobotics/rover_install_scripts_ros2) edits files in this repository, and [Rover Land](docs/simulation.md) loads the robot models. If you move or rename a file they use, change them too.

## Add a new robot

These steps are for a robot with VESC motor controllers on CAN, like the MEGA. Use its files as the starting point and replace ``mega`` with the new name.

1. **Model:** add ``roverrobotics_description/urdf/<robot>/<robot>.urdf`` and its meshes. Check it with ``ros2 launch roverrobotics_description display.launch.py robot:=<robot>``.
2. **Settings:** copy ``mega_config.yaml`` in ``roverrobotics_bringup/config/robots`` to ``<robot>_config.yaml``. Set ``robot_type``, the wheel sizes and distances, the gear ratio, the motor pole pairs and the battery values. Start with low speed limits. [Configuration](docs/configuration.md) explains every setting.
3. **Driver:** add the new ``robot_type`` where ``roverrobotics_driver/src/roverrobotics_ros2_driver.cpp`` checks for ``mega``. A robot with other motor controllers also needs its own protocol class in ``library/librover``.
4. **Launch files:** copy ``mega.launch.py`` and ``mega_teleop.launch.py`` in ``roverrobotics_bringup/launch`` and point them to the new model and settings.
5. **Navigation:** add the robot's outline to ``roverrobotics_navigation/config/robot_footprints.yaml``.
6. **Tests:** add the robot to the lists in ``roverrobotics_bringup/test/test_configs.py``, ``roverrobotics_navigation/test/test_navigation.py`` and ``roverrobotics_driver/test/test_kinematics.cpp``.
7. **Documentation:** add it to the robot table in the [README](README.md) and to [Robot models](docs/robot-models.md).

Then test it [on a robot](#test-on-a-robot), and add it to the install script and Rover Land.

## Build and test

```bash
cd ~/rover_workspace
colcon build --packages-up-to roverrobotics
source install/setup.bash
colcon test --ctest-args -LE linter
colcon test-result --verbose
```

The tests need no robot. The Rover Pro protocol test runs against a simulated power board and takes several minutes. To test one package, add ``--packages-select <package>`` to ``colcon test``.

Run the commit checks on the whole repository with:

```bash
SKIP=end-of-file-fixer,trailing-whitespace pre-commit run --all-files
```

The checks look for syntax errors, broken YAML and XML, and shell script mistakes. On commit they also remove stray spaces from the files you changed; add those files again and repeat the commit. ``SKIP`` leaves the spacing of all other files alone, as CI does.

## Test on a robot

Changes to the driver, the robot settings or the controllers need a test on a real robot:

1. Put the robot on a stand with the wheels off the ground, and keep the emergency stop within reach.
2. Check the driving direction, turning, the emergency stop, and that the robot stops when the commands stop.
3. Repeat the test on the ground at low speed.

## Pull requests

- Keep each pull request to one subject. Do not mix moved or reformatted files with changes in behavior.
- Add or update a test for a change in behavior.
- Update the page in ``docs/`` that describes what you changed, and add a line to [CHANGELOG.md](CHANGELOG.md).
- Say what you tested, on which robot and ROS 2 distribution. If you had no robot, say so.
- CI must pass before a pull request is merged.
