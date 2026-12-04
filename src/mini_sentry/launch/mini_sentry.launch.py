from datetime import datetime
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, ExecuteProcess
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import LifecycleNode, Node
from launch_ros.substitutions import FindPackageShare

RECORD_TOPICS = [
    '/scan', '/obstacles/raw', '/obstacles/filtered', '/obstacles/markers',
    '/cmd_vel', '/vehicle/markers', '/tf', '/tf_static', '/robot_description',
]


def lifecycle_node(executable, name, params_file, autostart):
    return LifecycleNode(
        package='mini_sentry_cpp',
        executable=executable,
        name=name,
        namespace='',
        parameters=[params_file],
        output='screen',
        autostart=autostart,
    )


def generate_launch_description():
    share = FindPackageShare('mini_sentry')
    params_file = LaunchConfiguration('params_file')
    autostart = LaunchConfiguration('autostart')
    urdf_path = os.path.join(
        get_package_share_directory('mini_sentry'), 'urdf', 'sentry.urdf')
    with open(urdf_path) as f:
        robot_description = f.read()

    return LaunchDescription([
        DeclareLaunchArgument(
            'params_file',
            default_value=PathJoinSubstitution([share, 'config', 'mini_sentry.yaml']),
            description='注入各节点的参数文件'),
        DeclareLaunchArgument(
            'autostart', default_value='true',
            description='true：configure+activate 全部生命周期节点；false：停在 Unconfigured，用 ros2 lifecycle 手切'),
        DeclareLaunchArgument('rviz', default_value='true', description='是否打开 RViz2'),
        DeclareLaunchArgument('record', default_value='false', description='是否同时录包'),
        DeclareLaunchArgument(
            'bag',
            default_value=os.path.join(
                'bags', datetime.now().strftime('mini_sentry_%Y%m%d_%H%M%S')),
            description='录包的输出目录，不能已存在'),

        Node(
            package='tf2_ros',
            executable='static_transform_publisher',
            name='map_to_odom',
            arguments=['--frame-id', 'map', '--child-frame-id', 'odom'],
        ),
        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            name='robot_state_publisher',
            parameters=[{'robot_description': robot_description}],
            output='screen',
        ),

        lifecycle_node('sensor', 'sensor', params_file, autostart),
        lifecycle_node('detector', 'detector', params_file, autostart),
        lifecycle_node('obstacle_filter', 'obstacle_filter', params_file, autostart),
        lifecycle_node('planner', 'planner', params_file, autostart),
        lifecycle_node('vehicle', 'vehicle', params_file, autostart),

        Node(
            package='rviz2',
            executable='rviz2',
            arguments=['-d', PathJoinSubstitution([share, 'config', 'mini_sentry.rviz'])],
            condition=IfCondition(LaunchConfiguration('rviz')),
        ),
        ExecuteProcess(
            cmd=['ros2', 'bag', 'record', '-o', LaunchConfiguration('bag'),
                 '--topics', *RECORD_TOPICS],
            condition=IfCondition(LaunchConfiguration('record')),
            output='screen',
        ),
    ])
