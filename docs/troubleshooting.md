# Troubleshooting

**The robot stops responding a few seconds after the driver starts, or never responds after boot.** If ``/joy`` and ``/cmd_vel`` stop reaching the driver roughly 20 to 30 seconds after every start, while the controller stays connected, the ROS 2 middleware has stopped delivering messages between processes on the robot. On an Orin Nano running JetPack 6 (L4T R36.4) this was traced to Fast DDS's shared-memory transport. Switching the robot to Cyclone DDS fixes it:

```bash
sudo apt install ros-${ROS_DISTRO}-rmw-cyclonedds-cpp
echo "export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp" >> ~/.bashrc
```

Also add ``export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp`` near the top of ``/usr/sbin/roverrobotics`` so the service uses it, then restart the service. Every process that talks to the robot, including any diagnostic script, should use the same middleware.

**A new controller will not pair.** If a Bluetooth scan finds no devices at all, reset the adapter and scan again:

```bash
sudo systemctl restart bluetooth
sudo hciconfig hci0 reset
```

A PS4 controller must reconnect itself: after pairing, press its PS button rather than connecting from the robot.

**The controller pairs but the robot does not see it** (no ``/dev/input/js0``). Run ``bluetoothctl info <address>``: ``Bonded: no`` means the pairing was not saved, which happens when the computer's Bluetooth is not pairable, and the controller is then refused. Run ``bluetoothctl remove <address>`` and ``bluetoothctl pairable on``, put the controller back in pairing mode and pair again; ``Bonded: yes`` means it worked.

**``VESC n feedback stale ... holding all motors stopped``.** The driver stops the robot when any motor controller has not reported its speed for 250 ms, because the wheel controller would otherwise keep driving that wheel on a frozen speed reading. One such line at startup, before the first status frames arrive, is normal. If it repeats, check that VESC's power and CAN wiring.

**``CAN interface <name> not found``, followed by ``Error when connecting to robot``.** The ``device_port`` in the robot config does not exist. On CAN robots it should be ``rovercan``; confirm with ``ip -br link`` and see [Connection](configuration.md#connection).

**The controller and the robot stop when the robot leaves the WiFi, and come back when it returns.** By default Cyclone DDS ties all ROS traffic to the WiFi address, including messages between programs on the robot itself, so losing the WiFi stops the controller, the input manager and the driver from hearing each other. The log shows ``ddsi_udp_conn_write ... failed with retcode -1``. Re-run ``./setup_rover.sh --with-cyclone``: it sets up Cyclone so the robot's own traffic goes over loopback, which never goes away, and the WiFi and Ethernet ports are optional extras for laptops on the network. Tested on Humble and Jazzy with the WiFi off for 20 seconds: no gap. See the install scripts' README for details.

**The wheels keep turning for about a second after the service is stopped.** When the driver exits cleanly it sends a brake command to every motor controller, but only if systemd lets it shut down in order. The service installed by ``setup_rover.sh`` does this (``KillMode=mixed``, ``KillSignal=SIGINT``). On a robot installed before this change, re-run ``./setup_rover.sh --with-service``. A hard crash or ``kill -9`` cannot send the brake; to cover that case, set a *Timeout Brake Current* on each VESC in VESC Tool so the controllers brake rather than coast.
