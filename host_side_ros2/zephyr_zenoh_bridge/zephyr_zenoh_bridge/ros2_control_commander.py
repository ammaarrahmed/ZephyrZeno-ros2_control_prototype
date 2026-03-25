#!/usr/bin/env python3
from __future__ import annotations

import math

import rclpy
from rclpy.node import Node
from std_msgs.msg import Float64MultiArray


class Ros2ControlCommander(Node):
    def __init__(self) -> None:
        super().__init__("ros2_control_commander")

        self.command_topic = self.declare_parameter(
            "command_topic", "/forward_position_controller/commands"
        ).value
        self.period_seconds = float(self.declare_parameter("period_seconds", 2.0).value)
        self.amplitude = float(self.declare_parameter("amplitude", 1.0).value)

        self.publisher = self.create_publisher(Float64MultiArray, self.command_topic, 10)
        self.timer = self.create_timer(self.period_seconds, self._publish_once)
        self.phase = 0.0

        self.get_logger().info(
            f"Publishing ros2_control commands on '{self.command_topic}' every {self.period_seconds} seconds"
        )

    def _publish_once(self) -> None:
        self.phase += 0.35
        command = self.amplitude * math.sin(self.phase)

        msg = Float64MultiArray()
        msg.data = [float(command)]
        self.publisher.publish(msg)

        self.get_logger().info(f"Published ros2_control position command: {command:.3f}")


def main(args: list[str] | None = None) -> None:
    rclpy.init(args=args)
    node = Ros2ControlCommander()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()