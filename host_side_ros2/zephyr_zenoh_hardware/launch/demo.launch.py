from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import TimerAction
from launch_ros.actions import Node


def generate_launch_description() -> LaunchDescription:
    hardware_share = Path(get_package_share_directory("zephyr_zenoh_hardware"))
    robot_description = (hardware_share / "urdf" / "zephyr_zenoh_system.urdf").read_text()
    controller_config = str(hardware_share / "config" / "ros2_controllers.yaml")

    robot_state_publisher_node = Node(
        package="robot_state_publisher",
        executable="robot_state_publisher",
        parameters=[{"robot_description": robot_description}],
        output="screen",
    )

    control_node = Node(
        package="controller_manager",
        executable="ros2_control_node",
        parameters=[{"robot_description": robot_description}, controller_config],
        output="screen",
    )

    bridge_node = Node(
        package="zephyr_zenoh_bridge",
        executable="bridge_node",
        parameters=[
            {
                "command_topic": "/joint_command",
                "feedback_topic": "/esp32_joint_feedback_raw",
                "feedback_joint_state_topic": "/esp32_joint_states",
            }
        ],
        output="screen",
    )

    joint_state_broadcaster_spawner = Node(
        package="controller_manager",
        executable="spawner",
        arguments=["joint_state_broadcaster", "--controller-manager", "/controller_manager"],
        output="screen",
    )

    forward_controller_spawner = Node(
        package="controller_manager",
        executable="spawner",
        arguments=["forward_position_controller", "--controller-manager", "/controller_manager"],
        output="screen",
    )

    commander_node = TimerAction(
        period=5.0,
        actions=[
            Node(
                package="zephyr_zenoh_bridge",
                executable="ros2_control_commander",
                output="screen",
            )
        ],
    )

    return LaunchDescription(
        [
            bridge_node,
            robot_state_publisher_node,
            control_node,
            TimerAction(period=2.0, actions=[joint_state_broadcaster_spawner]),
            TimerAction(period=3.0, actions=[forward_controller_spawner]),
            commander_node,
        ]
    )