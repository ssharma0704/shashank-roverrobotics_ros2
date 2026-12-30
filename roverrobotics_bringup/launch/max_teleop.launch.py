from ament_index_python.packages import get_package_share_path
from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription, SetEnvironmentVariable
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import ThisLaunchFileDir


def generate_launch_description():
    # Must be the same config max.launch.py loads
    config = get_package_share_path('roverrobotics_bringup') / 'config/robots' / 'max_150_config.yaml'
    input_manager_path = get_package_share_path('roverrobotics_input_manager')

    return LaunchDescription([
        SetEnvironmentVariable('RCUTILS_LOGGING_BUFFERED_STREAM', '1'),
        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            [ThisLaunchFileDir(), '/max.launch.py'])),
        IncludeLaunchDescription(PythonLaunchDescriptionSource(
            [str(input_manager_path / 'launch'), '/ps5_controller.launch.py']),
            launch_arguments={
                'robot_config': str(config),
            }.items()),
    ])
