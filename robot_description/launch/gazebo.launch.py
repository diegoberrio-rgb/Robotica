import os
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import ExecuteProcess
from launch_ros.actions import Node
import xacro

def generate_launch_description():
    pkg = get_package_share_directory('robot_description')
    urdf = os.path.join(pkg, 'urdf', 'mini_robot.urdf.xacro')

    doc = xacro.process_file(urdf)
    robot_desc = doc.toxml()

    robot_desc = robot_desc.replace(
        'package://robot_description',
        pkg
    )

    return LaunchDescription([
        ExecuteProcess(
            cmd=['gazebo', '--verbose', '-s', 'libgazebo_ros_factory.so',
                os.path.join(pkg, 'worlds', 'habitacion.world')],
            output='screen'
        ),
        Node(
            package='robot_state_publisher',
            executable='robot_state_publisher',
            name='robot_state_publisher',
            output='screen',
            parameters=[{'robot_description': robot_desc}]
        ),
        Node(
            package='gazebo_ros',
            executable='spawn_entity.py',
            arguments=['-topic', 'robot_description', '-entity', 'mini_sumo',
                       '-x', '0', '-y', '0', '-z', '0'],
            output='screen'
        ),
    ])