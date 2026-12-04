import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, ExecuteProcess, OpaqueFunction
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import LifecycleNode, Node
from launch_ros.substitutions import FindPackageShare


def is_true(name, context):
    return LaunchConfiguration(name).perform(context).lower() == 'true'


def lifecycle_node(executable, name, params):
    return LifecycleNode(
        package='mini_sentry_cpp',
        executable=executable,
        name=name,
        namespace='',
        parameters=params,
        output='screen',
        autostart=True,
    )


def replay(context):
    share = FindPackageShare('mini_sentry')
    sim_time = {'use_sim_time': is_true('use_sim_time', context)}
    play = [
        'ros2', 'bag', 'play', LaunchConfiguration('bag').perform(context),
        '--clock', '100',
        '--rate', LaunchConfiguration('rate').perform(context),
        '--delay', '2.0',
    ]
    if is_true('loop', context):
        play.append('--loop')

    urdf_path = os.path.join(
        get_package_share_directory('mini_sentry'), 'urdf', 'sentry.urdf')
    with open(urdf_path) as f:
        robot_description = f.read()

    actions = []
    if is_true('rerun', context):
        play += ['--topics', '/scan']
        params = [LaunchConfiguration('params_file'), sim_time]
        actions += [
            Node(
                package='tf2_ros',
                executable='static_transform_publisher',
                name='map_to_odom',
                arguments=['--frame-id', 'map', '--child-frame-id', 'odom'],
                parameters=[sim_time],
            ),
            Node(
                package='robot_state_publisher',
                executable='robot_state_publisher',
                name='robot_state_publisher',
                parameters=[{'robot_description': robot_description}, sim_time],
            ),
        ]
        actions += [
            lifecycle_node(executable, name, params)
            for executable, name in (
                ('detector', 'detector'),
                ('obstacle_filter', 'obstacle_filter'),
                ('planner', 'planner'),
                ('vehicle', 'vehicle'),
            )
        ]
    actions += [
        Node(
            package='rviz2',
            executable='rviz2',
            arguments=['-d', PathJoinSubstitution([share, 'config', 'mini_sentry.rviz'])],
            parameters=[sim_time],
        ),
        ExecuteProcess(cmd=play, output='screen'),
    ]
    return actions


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('bag', description='mini_sentry.launch.py 录下的包目录'),
        DeclareLaunchArgument('rate', default_value='1.0', description='回放倍速'),
        DeclareLaunchArgument('loop', default_value='false', description='是否循环回放'),
        DeclareLaunchArgument(
            'rerun', default_value='false',
            description='false：整包回放只看画面；true：只放 /scan，现场重跑检测、过滤、规划、执行'),
        DeclareLaunchArgument(
            'use_sim_time', default_value='true', description='节点和 RViz2 是否使用 /clock'),
        DeclareLaunchArgument(
            'params_file',
            default_value=PathJoinSubstitution(
                [FindPackageShare('mini_sentry'), 'config', 'mini_sentry.yaml']),
            description='rerun 时注入重跑节点的参数文件'),
        OpaqueFunction(function=replay),
    ])
