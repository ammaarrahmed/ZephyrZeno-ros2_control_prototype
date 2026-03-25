#!/usr/bin/env python3
from __future__ import annotations

import json
import time
import uuid
from typing import Sequence

import rclpy
from rclpy.node import Node
from sensor_msgs.msg import JointState
from std_msgs.msg import String
import zenoh


class ZenohJointBridge(Node):
    def __init__(self) -> None:
        super().__init__("zenoh_joint_bridge")

        self.command_topic = self.declare_parameter("command_topic", "/joint_command").value
        self.feedback_topic = self.declare_parameter("feedback_topic", "/esp32_joint_feedback_raw").value
        self.feedback_joint_state_topic = self.declare_parameter(
            "feedback_joint_state_topic", "/esp32_joint_states"
        ).value
        self.command_key = self.declare_parameter(
            "zenoh_command_key", "gsoc/demo/joint_commands/batch"
        ).value
        self.feedback_key = self.declare_parameter(
            "zenoh_feedback_key", "gsoc/demo/joint_feedback/echo"
        ).value

        zenoh.init_log_from_env_or("error")
        self.session = zenoh.open(zenoh.Config())
        self.zenoh_publisher = self.session.declare_publisher(self.command_key)
        self.zenoh_feedback_sub = self.session.declare_subscriber(self.feedback_key, self._on_feedback_sample)

        self.feedback_publisher = self.create_publisher(String, self.feedback_topic, 10)
        self.feedback_joint_state_publisher = self.create_publisher(JointState, self.feedback_joint_state_topic, 10)
        self.command_subscription = self.create_subscription(
            JointState,
            self.command_topic,
            self._on_joint_command,
            10,
        )

        self.get_logger().info(
            f"Bridge ready. ROS topic '{self.command_topic}' -> Zenoh '{self.command_key}', "
            f"Zenoh '{self.feedback_key}' -> ROS topic '{self.feedback_topic}'"
        )

    def _on_joint_command(self, msg: JointState) -> None:
        if not msg.name:
            self.get_logger().warning("Received JointState with no joint names. Skipping.")
            return

        payload = {
            "protocol": "gsoc.zenoh_joint_batch.v1",
            "batch_id": uuid.uuid4().hex,
            "sent_at_unix_ms": int(time.time() * 1000),
            "joint_count": len(msg.name),
            "joints": {},
        }

        for index, joint_name in enumerate(msg.name):
            payload["joints"][joint_name] = {
                "position": self._value_at(msg.position, index),
                "velocity": self._value_at(msg.velocity, index),
                "effort": self._value_at(msg.effort, index),
            }

        payload_text = json.dumps(payload, separators=(",", ":"))
        self.zenoh_publisher.put(payload_text)

        self.get_logger().info(
            f"Published batch with {payload['joint_count']} joint(s) to Zenoh key '{self.command_key}'"
        )

    def _on_feedback_sample(self, sample: zenoh.Sample) -> None:
        payload_text = sample.payload.to_string()
        msg = String()
        msg.data = payload_text
        self.feedback_publisher.publish(msg)
        self._publish_feedback_joint_state(payload_text)

        self.get_logger().info(f"Received ESP32 echo on '{self.feedback_key}': {payload_text}")

    def _publish_feedback_joint_state(self, payload_text: str) -> None:
        try:
            payload = json.loads(payload_text)
        except json.JSONDecodeError:
            self.get_logger().warning("Received non-JSON feedback payload. JointState update skipped.")
            return

        joints = payload.get("joints")
        if not isinstance(joints, dict) or not joints:
            self.get_logger().warning("Received feedback payload without joint data. JointState update skipped.")
            return

        joint_state = JointState()
        joint_state.header.stamp = self.get_clock().now().to_msg()

        for joint_name, joint_values in joints.items():
            if not isinstance(joint_values, dict):
                continue

            joint_state.name.append(joint_name)
            joint_state.position.append(float(joint_values.get("position", 0.0)))
            joint_state.velocity.append(float(joint_values.get("velocity", 0.0)))
            joint_state.effort.append(float(joint_values.get("effort", 0.0)))

        if not joint_state.name:
            self.get_logger().warning("Received feedback payload with no usable joints. JointState update skipped.")
            return

        self.feedback_joint_state_publisher.publish(joint_state)

    @staticmethod
    def _value_at(values: Sequence[float], index: int) -> float:
        if index < len(values):
            return float(values[index])
        return 0.0

    def destroy_node(self) -> bool:
        try:
            self.zenoh_feedback_sub.undeclare()
        except Exception:
            pass

        try:
            self.zenoh_publisher.undeclare()
        except Exception:
            pass

        try:
            self.session.close()
        except Exception:
            pass

        return super().destroy_node()


def main(args: list[str] | None = None) -> None:
    rclpy.init(args=args)
    node = ZenohJointBridge()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()