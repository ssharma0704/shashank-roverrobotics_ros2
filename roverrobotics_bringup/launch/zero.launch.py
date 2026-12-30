from ament_index_python.packages import get_package_share_path
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration


def generate_launch_description():
    bringup_path = get_package_share_path('roverrobotics_bringup')
    model = get_package_share_path('roverrobotics_description') / 'urdf/rover/rover_4wd.urdf'
    config = bringup_path / 'config/robots' / 'zero_config.yaml'
    assert config.is_file()

    return LaunchDescription([
        DeclareLaunchArgument('model', default_value=str(model),
                              description='Absolute path to robot urdf file'),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(str(bringup_path / 'launch/common/robot.launch.py')),
            launch_arguments={
                'model': LaunchConfiguration('model'),
                'config': str(config),
                'joint_state_publisher': 'true',
            }.items()),
    ])
