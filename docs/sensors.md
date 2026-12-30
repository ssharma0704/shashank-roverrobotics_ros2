# Sensors

Every sensor is added with the same five steps. Do them in order, and check each one before moving on:

1. **Install its software.** Done by the install script if you said yes to that sensor.
2. **Plug it in and check its name.** The install script gives each sensor a fixed name, such as ``/dev/bno055``, so it is found the same way after every reboot.
3. **Switch it on** in ``accessories.yaml`` by changing ``active: false`` to ``active: true``.
4. **Build and restart** (see [Step 4: Change a setting](getting-started.md#step-4-change-a-setting)).
5. **Check its data** with ``ros2 topic hz <topic>``. A number of messages per second means it works.

All sensors are switched on in the same file:

```bash
nano ~/rover_workspace/src/roverrobotics_ros2/roverrobotics_bringup/config/accessories.yaml
```

**A sensor that is switched on but unplugged or broken does not stop the robot.** Its driver is restarted every few seconds until the sensor is back, and the robot keeps driving without its data. To stop the retries, set it back to ``active: false``, then build and restart.

## BNO055 IMU

The IMU measures how the robot turns and tilts. Navigation uses it to keep its heading accurate.

The IMU runs as its own service, ``rover-bno055.service``, not with the robot software, so an IMU that drops out never stops the robot.

1. **Software.** Say yes to the IMU in ``setup_rover.sh``, or run ``./setup_rover.sh --with-imu`` again. This installs a ``bno055`` package with fixes for the startup timing and for a sensor that goes away while running, and it installs the service, which clears the IMU's serial port before every start.
2. **Plug it in and check its name:**
   ```bash
   ls -l /dev/bno055
   ```
   You should see a line ending in ``-> ttyUSB0`` (or another number). If you get *No such file or directory*, see [Sensor not found](#sensor-not-found) below.
3. **Switch it on.** In ``accessories.yaml``, under ``bno055:``, set:
   ```yaml
   bno055:
     ros__parameters:
       active: true
       uart_port: "/dev/bno055"
   ```
4. **Build, then restart the IMU:**
   ```bash
   sudo systemctl restart rover-bno055
   ```
5. **Check it:**
   ```bash
   ros2 topic hz /imu/data
   ```
   You should see about 39 messages per second. Turn the robot by hand and watch the turn rate with ``ros2 topic echo /imu/data --field angular_velocity``.

The IMU's rate is set by ``data_query_frequency`` and ``uart_timeout`` under ``bno055`` in ``accessories.yaml``, and those two are deliberately **40** and **0.03**. They were measured, not guessed, and they are easy to get wrong in both directions: asking for a higher rate than the sensor can serve makes the reading *less* reliable, not more, and shortening the timeout past about 0.03 s stops the sensor working at all. See [Steadier IMU timing](../CHANGELOG.md#steadier-imu-timing) under *Release Notes - October 2026* before changing either.

**Switching it off** is the same in reverse: ``active: false``, build, restart ``rover-bno055``. While it is off, ``systemctl status rover-bno055`` shows the service as *skipped*. That is normal.

What the service takes care of: it waits for an IMU that appears late at boot, starts as soon as the IMU is plugged in, clears the serial port before every start and power-cycles the bridge over USB when the port is missing entirely, restarts the IMU if ``/imu/data`` goes silent, and says plainly in its log when the sensor needs its power removed, which no restart can do for it. A missing IMU never stops the robot driving. Its log is ``journalctl -u rover-bno055``.

The IMU's position on the robot is ``imu_link`` in the robot model (``roverrobotics_description/urdf/accessories/imu.urdf``). If you mount it somewhere else, update the position there.

## RPLIDAR S2 (2D LiDAR)

The 2D LiDAR measures distances all around the robot in one flat slice. Mapping (SLAM) and navigation use it to see walls and obstacles.

1. **Software.** Say yes to the LiDAR in ``setup_rover.sh``, or run ``./setup_rover.sh --with-lidar`` again.
2. **Plug it in and check its name:**
   ```bash
   ls -l /dev/rplidar
   ```
3. **Switch it on.** In ``accessories.yaml``, under ``rplidar:``, set:
   ```yaml
   rplidar:
     ros__parameters:
       active: true
       serial_port: "/dev/rplidar"
   ```
4. **Build and restart.** The LiDAR starts spinning.
5. **Check it:**
   ```bash
   ros2 topic hz /scan
   ```
   You should see about 10 scans per second (``scan_frequency`` in the same file).

The LiDAR's position on the robot is ``lidar_link`` (``roverrobotics_description/urdf/accessories/rplidar_s2.urdf``).

## SICK multiScan136 (3D LiDAR)

The 3D LiDAR sees in 3D, not only in one flat slice. It connects over Ethernet rather than USB.

1. **Software.** It is not installed by the install script. Build ``sick_scan_xd`` in your workspace by following [its instructions](https://github.com/SICKAG/sick_scan_xd) for ROS 2.
2. **Network.** Connect it to the robot's Ethernet port and give the robot's port an address on the scanner's network (the scanner's default is ``192.168.0.1``).
3. **Switch it on.** In ``accessories.yaml``, under ``multiscan:``, set ``active: true``, ``hostname`` to the scanner's address and ``udp_receiver_ip`` to the robot's own address on that network. Leave the other lines as they are.
4. **Build and restart.**
5. **Check it:**
   ```bash
   ros2 topic hz /sick/points
   ```

## GPS (jazzy branch)

The GPS is a **u-blox ZED-F9P** receiver on USB. Unlike the other sensors it runs as its own service, ``rover-ublox.service``, not with the robot software, so a GPS that drops out never stops the robot. It is supported on the ``jazzy`` branch.

1. **Software.** Run ``./setup_rover.sh --with-gps`` (or tick GPS in the installer). This installs the GPS driver, the service and its watchdog. The GPS stays off until step 3.
2. **Plug it in and check its name:**
   ```bash
   ls -l /dev/ublox-gps
   ```
   If the GPS is switched on, plugging it in starts it by itself.
3. **Switch it on.** In ``accessories.yaml``, under ``ublox_gps_node:``, set:
   ```yaml
   ublox_gps_node:
     ros__parameters:
       active: true
   ```
   The other settings in that block (update rate, satellite systems, ``frame_id: gps_link``) suit the ZED-F9P; leave them unless you know you need a change.
4. **Make sure your robot's model has the GPS on it.** The GPS position is published in the frame ``gps_link``, and navigation can only use it if the robot model says where that frame is. **None of the robot models include the GPS by default.** Open your robot's model, for example ``roverrobotics_description/urdf/miti.urdf`` (the MAX uses ``max_130.urdf`` or ``max_150.urdf``), and add this line under ``<!-- Part Includes - Payload, Sensors, Etc.. -->``, next to the other sensors:
   ```xml
   <xacro:include filename="$(find roverrobotics_description)/urdf/accessories/gps.urdf" />
   ```
   Then set where the GPS antenna sits on your robot in ``roverrobotics_description/urdf/accessories/gps.urdf``: the ``origin xyz`` of ``gps_to_payload`` is its position in metres from ``payload_link`` (forward, left, up). The model is loaded by the robot software, so this step needs the robot software restarted too (step 5).
5. **Build and restart** the GPS, and the robot software if you changed the model in step 4:
   ```bash
   cd ~/rover_workspace
   colcon build
   sudo systemctl restart rover-ublox
   sudo systemctl restart roverrobotics    # only after a model change
   ```
   Check that the robot model now has the GPS: ``ros2 run tf2_ros tf2_echo base_link gps_link`` should print a position, not an error.
6. **Check it:**
   ```bash
   ros2 topic hz /fix
   ```
   You should see about 8 messages per second. ``/fix`` is published even before the receiver has a satellite fix; check ``status`` in ``ros2 topic echo /fix`` and take the receiver outdoors with a clear view of the sky.

**Switching it off** is the same in reverse: ``active: false``, build, restart ``rover-ublox``. While it is off, ``systemctl status rover-ublox`` shows the service as *skipped*. That is normal.

What the service takes care of: it waits for a receiver that appears late at boot, starts the GPS as soon as the receiver is plugged in, power-cycles the receiver over USB before each start, retries a missing receiver every few seconds and then once a minute, and restarts the GPS if ``/fix`` goes silent. It does not restart for a missing satellite fix, which a restart cannot cure. Its log is ``journalctl -u rover-ublox``.

The GPS position on the robot is ``gps_link`` (``roverrobotics_description/urdf/accessories/gps.urdf``). The simulation also publishes a simulated ``/fix``.

## Intel RealSense camera

The install script installs the camera software when you say yes to RealSense. There are two ways to run the camera; use **one** of them, not both:

- **As its own service (recommended):** run ``./setup_rover.sh --with-rs-service``. The camera then starts at boot on its own and is restarted automatically if its frames stop. Leave ``realsense`` set to ``active: false`` in ``accessories.yaml``.
- **With the robot software:** set ``realsense`` to ``active: true`` in ``accessories.yaml``, then build and restart.

Check it with ``ros2 topic list | grep camera``. Plug the camera into a USB port on the computer itself, not the USB-C port used to flash a Jetson: that port does not work for devices.

## Sensor not found

If ``ls -l /dev/<name>`` says *No such file or directory*:

1. Unplug the sensor and plug it back in, then try again.
2. Run ``lsusb`` with the sensor plugged in and look for its line. If it is missing, the cable or the USB port is the problem.
3. If it is listed, the device rules may be missing: re-run ``./setup_rover.sh`` (it installs them by default), then unplug and replug the sensor.
4. Sensors from another manufacturer may have a different USB ID than the ones in the device rules. Find the ID with ``lsusb`` (the ``xxxx:yyyy`` after ``ID``) and add a line for it to ``udev/55-roverrobotics.rules`` in ``rover_install_scripts_ros2``, following the lines already there. Then install the rules:
   ```bash
   cd ~/rover_install_scripts_ros2/udev
   sudo cp 55-roverrobotics.rules /etc/udev/rules.d/55-roverrobotics.rules
   sudo udevadm control --reload-rules
   sudo udevadm trigger
   ```
   If two sensors share the same ID, tell them apart with ``ATTRS{serial}=="..."`` (shown by ``lsusb -v``).

## Installing the sensor software by hand

Only needed if you did not use the install script:

```bash
cd ~/rover_workspace/src
git clone -b fix-startup-race https://github.com/ssharma0704/bno055.git
git clone -b ros2 https://github.com/Slamtec/rplidar_ros.git
cd ~/rover_workspace
source /opt/ros/${ROS_DISTRO}/setup.bash
colcon build
source install/setup.bash
```

The ``bno055`` branch above is ``flynneva/bno055`` with the startup fix from its pull request 85.
