from setuptools import find_packages, setup


package_name = "zephyr_zenoh_bridge"


setup(
    name=package_name,
    version="0.0.1",
    packages=find_packages(exclude=["test"]),
    data_files=[
        ("share/ament_index/resource_index/packages", ["resource/zephyr_zenoh_bridge"]),
        (f"share/{package_name}", ["package.xml"]),
    ],
    install_requires=["setuptools"],
    zip_safe=True,
    maintainer="Ammaar Rahmed",
    maintainer_email="ammaarrahmed@users.noreply.github.com",
    description="ROS 2 to Zenoh prototype bridge for an ESP32 Zephyr joint-batch demo.",
    license="Apache-2.0",
    entry_points={
        "console_scripts": [
            "bridge_node = zephyr_zenoh_bridge.bridge_node:main",
            "demo_joint_publisher = zephyr_zenoh_bridge.demo_joint_publisher:main",
            "ros2_control_commander = zephyr_zenoh_bridge.ros2_control_commander:main",
        ],
    },
)