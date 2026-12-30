from ament_index_python.packages import get_package_share_path
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    driver_path = get_package_share_path('roverrobotics_driver')
    model = get_package_share_path('roverrobotics_description') / 'urdf/rover_4wd.urdf'
    config = driver_path / 'config' / 'pro_config.yaml'
    assert config.is_file()

    return LaunchDescription([
        DeclareLaunchArgument('model', default_value=str(model),
                              description='Absolute path to robot urdf file'),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(str(driver_path / 'launch/common/robot.launch.py')),
            launch_arguments={
                'model': LaunchConfiguration('model'),
                'config': str(config),
                'joint_state_publisher': 'true',
            }.items()),
        # optional: groups the driver's "rover_pro: *" statuses into a tree for
        # rqt_robot_monitor (needs ros-<distro>-diagnostic-aggregator)
        DeclareLaunchArgument(
            'diagnostics_aggregator', default_value='false',
            description='start diagnostic_aggregator with config/pro_diagnostics.yaml (/diagnostics_agg)'),
        Node(
            package='diagnostic_aggregator',
            executable='aggregator_node',
            name='analyzers',
            parameters=[str(driver_path / 'config' / 'pro_diagnostics.yaml')],
            output='screen',
            condition=IfCondition(LaunchConfiguration('diagnostics_aggregator'))),
    ])
