#!/usr/bin/env python3
from __future__ import annotations

import math

import rclpy
from rclpy.node import Node
from sensor_msgs.msg import JointState


class DemoJointPublisher(Node):
    def __init__(self) -> None:
        super().__init__("demo_joint_publisher")

        self.topic_name = self.declare_parameter("topic_name", "/joint_command").value
        self.joint_name = self.declare_parameter("joint_name", "joint1").value
        self.period_seconds = float(self.declare_parameter("period_seconds", 2.0).value)
        self.amplitude = float(self.declare_parameter("amplitude", 1.0).value)
        self.velocity = float(self.declare_parameter("velocity", 0.0).value)
        self.effort = float(self.declare_parameter("effort", 0.0).value)

        self.publisher = self.create_publisher(JointState, self.topic_name, 10)
        self.timer = self.create_timer(self.period_seconds, self._publish_once)
        self.phase = 0.0

        self.get_logger().info(
            f"Publishing demo joint commands for '{self.joint_name}' on '{self.topic_name}' every {self.period_seconds} seconds"
        )

    def _publish_once(self) -> None:
        self.phase += 0.35
        position = self.amplitude * math.sin(self.phase)

        msg = JointState()
        msg.header.stamp = self.get_clock().now().to_msg()
        msg.name = [self.joint_name]
        msg.position = [float(position)]
        msg.velocity = [self.velocity]
        msg.effort = [self.effort]

        self.publisher.publish(msg)
        self.get_logger().info(
            f"Published demo command: joint={self.joint_name}, position={position:.3f}, velocity={self.velocity:.3f}, effort={self.effort:.3f}"
        )


def main(args: list[str] | None = None) -> None:
    rclpy.init(args=args)
    node = DemoJointPublisher()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()