"""Starts a robot: driver, robot model and accessories. Included by every <robot>.launch.py."""
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription, Shutdown
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import Command, LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterFile, ParameterValue


def generate_launch_description():
    bringup_path = get_package_share_directory('roverrobotics_bringup')
    robot_description = ParameterValue(Command(['xacro ', LaunchConfiguration('model')]),
                                       value_type=str)

    return LaunchDescription([
        DeclareLaunchArgument('model', description='Absolute path to robot urdf file'),
        DeclareLaunchArgument('config', description='Absolute path to the robot config file'),
        DeclareLaunchArgument(
            'joint_state_publisher', default_value='false',
            description='Start joint_state_publisher, for robots whose driver does not publish /joint_states'),

        Node(
            package='roverrobotics_driver',
            name='roverrobotics_driver',
            executable='roverrobotics_driver',
            parameters=[ParameterFile(LaunchConfiguration('config'))],
            output='screen',
            on_exit=Shutdown()),

        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            [bringup_path, '/launch/common/accessories.launch.py'])),

        Node(
            package='joint_state_publisher',
            executable='joint_state_publisher',
            condition=IfCondition(LaunchConfiguration('joint_state_publisher'))),

        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            parameters=[{'robot_description': robot_description}]),
    ])
