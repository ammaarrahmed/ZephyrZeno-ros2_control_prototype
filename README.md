# Zephyr Zenoh ros2_control Prototype

This repository demonstrates the control path described in [GSOC.txt](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/GSOC.txt): a ROS 2 Jazzy host runs a real `ros2_control` stack, commands are converted into Zenoh batches, an ESP32 running Zephyr + zenoh-pico receives them over Wi-Fi, prints them on serial, and echoes the same payload back to the host.
[Youtube](https://youtu.be/Bkg7fIzcTec)
## What This Prototype Shows

- `controller_manager`, `joint_state_broadcaster`, and `forward_position_controller` running on the host.
- A custom `ros2_control` hardware interface forwarding joint commands to the existing Zenoh bridge.
- A Python bridge packaging host commands into batched JSON keyed by joint name.
- An ESP32 Zephyr application receiving the batch over Zenoh TCP, printing it, and echoing it back.
- Host-side feedback parsing back into ROS 2 `JointState` data.

## Repository Layout

- [host_side_ros2](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2): ROS 2 bridge package, custom `ros2_control` hardware plugin, launch files, and one-command demo runner.
- [esp32_pio_zephyr](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/esp32_pio_zephyr): ESP32 Zephyr application and Zenoh/Wi-Fi configuration.
- [GSOC.txt](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/GSOC.txt): original project brief.

## Test Environment

- Ubuntu 24.04
- ROS 2 Jazzy
- ESP32 DevKitC / ESP32-WROOM class board
- Zephyr 4.1 workspace built with `west`
- Zenoh router on TCP `192.168.0.100:7447`

The ESP32 Wi-Fi SSID, password, and fixed Zenoh locator are configured in [esp32_pio_zephyr/include/app_config.h](/home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/esp32_pio_zephyr/include/app_config.h).

## Host Setup

Install host dependencies:

```bash
sudo apt update
sudo apt install -y docker.io python3-venv python3-pip python3-colcon-common-extensions \
  build-essential cmake ninja-build gperf ccache dfu-util device-tree-compiler wget xz-utils file \
  gcc gcc-multilib g++-multilib libsdl2-dev libmagic1
```

Prepare the host workspace:

```bash
cd /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2
./scripts/setup_host_env.sh
source /opt/ros/jazzy/setup.bash
source .host_venv/bin/activate
colcon build --base-paths zephyr_zenoh_bridge zephyr_zenoh_hardware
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

Flash and monitor:

```bash
west flash -r esp32 --esp-device /dev/ttyUSB0 --esp-baud-rate 115200 --esp-no-stub
west espressif monitor
```

## Demo Run

Start the Zenoh router on the host with the fixed IP address expected by the ESP32:

```bash
docker run --rm -it --net host eclipse/zenoh:1.8.0 -l tcp/0.0.0.0:7447
```

Run the entire host-side `ros2_control` demo with one command:

```bash
cd /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2
./scripts/run_ros2_control_demo.sh
```

Optional: watch the echoed raw payload from the ESP32 in another terminal:

```bash
source /opt/ros/jazzy/setup.bash
source /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2/install/setup.bash
ros2 topic echo /esp32_joint_feedback_raw
```

Optional: watch the parsed feedback republished as `JointState`:

```bash
source /opt/ros/jazzy/setup.bash
source /home/ammaar/CODE/Robotics/GSOC/ZephyrZeno-ros2_control_prototype/host_side_ros2/install/setup.bash
ros2 topic echo /esp32_joint_states
```

## Expected Behavior

Host-side launch output should include:

```text
Received robot description from topic.
Loaded hardware 'ZephyrZenohSystem'
Configured and activated joint_state_broadcaster
Configured and activated forward_position_controller
Bridge ready. ROS topic '/joint_command' -> Zenoh 'gsoc/demo/joint_commands/batch'
Published ros2_control position command: 0.343
Published batch with 1 joint(s) to Zenoh key 'gsoc/demo/joint_commands/batch'
```

ESP32 serial output should include:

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

## Notes

- The host-side single-command launcher was smoke-tested locally: it brings up the bridge, `robot_state_publisher`, `ros2_control_node`, both controller spawners, and the demo command publisher.
- The demo uses one joint, `joint1`, to keep the control path easy to inspect; the JSON batch format already supports multiple joints.
- The repository is intended to be built with Zephyr `west` tooling.
