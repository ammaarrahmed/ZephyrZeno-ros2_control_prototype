#ifndef ZEPHYR_ZENOH_HARDWARE__ZENOH_ECHO_SYSTEM_HPP_
#define ZEPHYR_ZENOH_HARDWARE__ZENOH_ECHO_SYSTEM_HPP_

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "hardware_interface/system_interface.hpp"
#include "rclcpp/executors/single_threaded_executor.hpp"
#include "rclcpp/node.hpp"
#include "rclcpp/publisher.hpp"
#include "rclcpp/subscription.hpp"
#include "sensor_msgs/msg/joint_state.hpp"

namespace zephyr_zenoh_hardware
{

class ZenohEchoSystem : public hardware_interface::SystemInterface
{
public:
  ~ZenohEchoSystem() override;

  hardware_interface::CallbackReturn on_init(const hardware_interface::HardwareInfo & info) override;
  hardware_interface::CallbackReturn on_configure(const rclcpp_lifecycle::State & previous_state) override;
  hardware_interface::CallbackReturn on_activate(const rclcpp_lifecycle::State & previous_state) override;
  hardware_interface::CallbackReturn on_deactivate(const rclcpp_lifecycle::State & previous_state) override;

  std::vector<hardware_interface::StateInterface> export_state_interfaces() override;
  std::vector<hardware_interface::CommandInterface> export_command_interfaces() override;

  hardware_interface::return_type read(const rclcpp::Time & time, const rclcpp::Duration & period) override;
  hardware_interface::return_type write(const rclcpp::Time & time, const rclcpp::Duration & period) override;

private:
  void feedback_callback(const sensor_msgs::msg::JointState & msg);
  void stop_executor();

  std::vector<double> state_position_;
  std::vector<double> state_velocity_;
  std::vector<double> state_effort_;
  std::vector<double> command_position_;
  std::vector<std::string> joint_names_;

  std::string command_topic_ = "/joint_command";
  std::string feedback_joint_state_topic_ = "/esp32_joint_states";

  std::shared_ptr<rclcpp::Node> node_;
  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr command_publisher_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr feedback_subscription_;
  std::unique_ptr<rclcpp::executors::SingleThreadedExecutor> executor_;
  std::thread executor_thread_;
  std::mutex state_mutex_;
  bool active_ = false;
};

}  // namespace zephyr_zenoh_hardware

#endif