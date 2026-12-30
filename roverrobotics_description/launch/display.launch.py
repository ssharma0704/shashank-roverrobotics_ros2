"""Shows a robot model in RViz: ros2 launch roverrobotics_description display.launch.py robot:=mega"""
from ament_index_python.packages import get_package_share_path
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch.substitutions import Command, LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def start_display(context):
    urdf_dir = get_package_share_path('roverrobotics_description') / 'urdf'
    model = LaunchConfiguration('model').perform(context)
    if not model:
        robot = LaunchConfiguration('robot').perform(context)
        robots = {p.stem: p for p in sorted(urdf_dir.glob('*/*.urdf')) if p.parent.name != 'accessories'}
        if robot not in robots:
            raise RuntimeError(f"no robot model called '{robot}'; choose one of: {', '.join(robots)}")
        model = str(robots[robot])

    return [
        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            parameters=[{'robot_description': ParameterValue(Command(['xacro ', model]), value_type=str)}]),
        Node(
            package='joint_state_publisher',
            executable='joint_state_publisher'),
        Node(
            package='rviz2',
            executable='rviz2',
            name='rviz2',
            output='screen',
            arguments=['-d', LaunchConfiguration('rvizconfig')]),
    ]


def generate_launch_description():
    rviz_config = get_package_share_path('roverrobotics_description') / 'rviz/urdf.rviz'

    return LaunchDescription([
        DeclareLaunchArgument('robot', default_value='mini',
                              description='Name of a robot model in urdf/<family>/, without .urdf'),
        DeclareLaunchArgument('model', default_value='',
                              description='Absolute path to robot urdf file, instead of robot'),
        DeclareLaunchArgument('rvizconfig', default_value=str(rviz_config),
                              description='Absolute path to rviz config file'),
        OpaqueFunction(function=start_display),
    ])
