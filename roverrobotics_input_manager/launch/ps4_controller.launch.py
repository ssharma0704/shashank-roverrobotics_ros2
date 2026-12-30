from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration


def generate_launch_description():
    package_path = Path(get_package_share_directory('roverrobotics_input_manager'))

    return LaunchDescription([
        DeclareLaunchArgument('topics_file', default_value=str(package_path / 'config' / 'topics.yaml')),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(str(package_path / 'launch' / 'common' / 'controller.launch.py')),
            launch_arguments={
                'controller': str(package_path / 'config' / 'ps4_controller_config.yaml'),
                'topics_file': LaunchConfiguration('topics_file'),
            }.items()),
    ])
