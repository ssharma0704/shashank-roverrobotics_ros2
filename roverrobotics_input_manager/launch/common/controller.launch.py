"""Starts a gamepad and joys_manager. Included by ps4_controller.launch.py and ps5_controller.launch.py."""
import yaml
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node

# -1.0 means: use the joy_manager block of the robot config, or else the controller defaults
OVERRIDES = ['lin_increment', 'ang_increment', 'max_lin_speed', 'max_ang_speed',
             'start_lin_throttle', 'start_ang_throttle', 'flipper_min_effort', 'flipper_max_effort']


def start_controller(context):
    robot_config = LaunchConfiguration('robot_config').perform(context)
    robot_params = {}
    if robot_config:
        with open(robot_config) as f:
            robot_params = (yaml.safe_load(f).get('joy_manager') or {}).get('ros__parameters') or {}

    overrides = {}
    for name in OVERRIDES:
        value = float(LaunchConfiguration(name).perform(context))
        overrides[name] = value if value != -1.0 else float(robot_params.get(name, -1.0))

    return [
        Node(
            package='roverrobotics_input_manager',
            executable='joys_manager.py',
            output='screen',
            parameters=[{'controller': LaunchConfiguration('controller').perform(context),
                         'topics': LaunchConfiguration('topics_file').perform(context),
                         **overrides}],
            respawn=True,
            respawn_delay=1),
        Node(
            package='joy_linux',
            executable='joy_linux_node',
            output='screen',
            # 1 ms coalescing published /joy at ~311 Hz and cost joy_manager 72% of a
            # core; the driver control loop is 30 ms, so 50 Hz is more than it can use
            parameters=[{'coalesce_interval': 0.02}],
            respawn=True,
            respawn_delay=1),
    ]


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('controller', description='Absolute path to the button map of the gamepad'),
        DeclareLaunchArgument('topics_file', description='Absolute path to the button to topic map'),
        DeclareLaunchArgument('robot_config', default_value='',
                              description='Robot config file whose joy_manager block sets the speed limits'),
        *[DeclareLaunchArgument(name, default_value='-1.0') for name in OVERRIDES],
        OpaqueFunction(function=start_controller),
    ])
