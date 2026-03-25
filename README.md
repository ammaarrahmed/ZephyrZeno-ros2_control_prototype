# Zephyr Zenoh ROS 2 Prototype

This repository contains a working prototype of a ROS 2 to ESP32 control path built with Zenoh and Zephyr.

## Overview

- A ROS 2 Jazzy host publishes `JointState` commands.
- A Python bridge converts the command into a batched JSON payload and publishes it through Zenoh.
- An ESP32 running Zephyr and zenoh-pico receives the payload over Wi-Fi, prints it to serial, and echoes it back.
- The host bridge republishes the echoed payload on a ROS 2 topic.

## Repository Layout

- [host_side_ros2](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2): ROS 2 bridge package and demo publisher.
- [esp32_pio_zephyr](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/esp32_pio_zephyr): ESP32 Zephyr application and configuration.
- [GSOC.txt](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/GSOC.txt): original project brief.

## Test Environment

- Ubuntu 24.04
- ROS 2 Jazzy
- ESP32 DevKitC / ESP32-WROOM class target
- Zenoh router over TCP
- Host router address used in the prototype: `tcp/192.168.0.100:7447`

ESP32 Wi-Fi and Zenoh settings are defined in [esp32_pio_zephyr/include/app_config.h](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/esp32_pio_zephyr/include/app_config.h).

## Host Setup

Install host dependencies:

```bash
sudo apt update
sudo apt install -y docker.io python3-venv python3-pip python3-colcon-common-extensions \
  build-essential cmake ninja-build gperf ccache dfu-util device-tree-compiler wget xz-utils file \
  gcc gcc-multilib g++-multilib libsdl2-dev libmagic1
```

Build the ROS 2 package:

```bash
cd /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2
./scripts/setup_host_env.sh
source /opt/ros/jazzy/setup.bash
source .host_venv/bin/activate
colcon build --base-paths zephyr_zenoh_bridge
```

## Zephyr Setup

Create a Zephyr workspace and fetch dependencies:

```bash
python3 -m pip install --user west
mkdir -p ~/zephyrproject
cd ~/zephyrproject
west init -m https://github.com/zephyrproject-rtos/zephyr --mr v4.1.0
west update
west zephyr-export
python3 -m pip install --user -r zephyr/scripts/requirements.txt
west blobs fetch hal_espressif
mkdir -p modules/lib
git clone --branch 1.8.0 https://github.com/eclipse-zenoh/zenoh-pico.git modules/lib/zenoh-pico
```

Build the ESP32 application:

```bash
cd ~/zephyrproject
west build -p always -b esp32_devkitc_wroom/esp32/procpu /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/esp32_pio_zephyr
```

Flash the board:

```bash
west flash -r esp32 --esp-device /dev/ttyUSB0 --esp-baud-rate 115200 --esp-no-stub
```

Open the serial monitor:

```bash
west espressif monitor
```

## Demo Run

Start the Zenoh router:

```bash
docker run --rm -it --net host eclipse/zenoh:1.8.0 -l tcp/0.0.0.0:7447
```

Start the ROS 2 bridge:

```bash
cd /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2
source /opt/ros/jazzy/setup.bash
source .host_venv/bin/activate
source install/setup.bash
ros2 run zephyr_zenoh_bridge bridge_node
```

Watch the echoed payload:

```bash
source /opt/ros/jazzy/setup.bash
ros2 topic echo /esp32_joint_feedback_raw
```

Publish test commands:

```bash
cd /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2
source /opt/ros/jazzy/setup.bash
source .host_venv/bin/activate
source install/setup.bash
ros2 run zephyr_zenoh_bridge demo_joint_publisher
```

## Expected Behavior

ESP32 serial output:

```text
ESP32 Zephyr Zenoh prototype starting
Wi-Fi connected
DHCP address assigned
Opening Zenoh session to tcp/192.168.0.100:7447...
Zenoh ready. Waiting for joint batches on 'gsoc/demo/joint_commands/batch'
Received Zenoh command on 'gsoc/demo/joint_commands/batch'
Payload: { ... }
Echoed payload back on 'gsoc/demo/joint_feedback/echo'
```

Host behavior:

- `bridge_node` publishes batches to Zenoh.
- `/esp32_joint_feedback_raw` shows the echoed JSON payload.

## Notes

- The demo publisher uses one joint by default, but the payload format supports multiple joints.
- The repository is intended to be built with Zephyr `west` tooling.
- The vendored zenoh-pico module contains the ESP32-specific configuration required for this prototype.
