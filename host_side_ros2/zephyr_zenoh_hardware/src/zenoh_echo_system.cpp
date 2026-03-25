#include "zephyr_zenoh_hardware/zenoh_echo_system.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "hardware_interface/types/hardware_interface_return_values.hpp"
#include "hardware_interface/types/hardware_interface_type_values.hpp"
#include "pluginlib/class_list_macros.hpp"

namespace zephyr_zenoh_hardware
{

ZenohEchoSystem::~ZenohEchoSystem()
{
  stop_executor();
}

hardware_interface::CallbackReturn ZenohEchoSystem::on_init(const hardware_interface::HardwareInfo & info)
{
  if (hardware_interface::SystemInterface::on_init(info) != hardware_interface::CallbackReturn::SUCCESS) {
    return hardware_interface::CallbackReturn::ERROR;
  }

  joint_names_.clear();
  for (const auto & joint : info_.joints) {
    joint_names_.push_back(joint.name);
  }

  if (joint_names_.empty()) {
    return hardware_interface::CallbackReturn::ERROR;
  }

  const auto command_topic = info_.hardware_parameters.find("command_topic");
  if (command_topic != info_.hardware_parameters.end()) {
    command_topic_ = command_topic->second;
  }

  const auto feedback_topic = info_.hardware_parameters.find("feedback_joint_state_topic");
  if (feedback_topic != info_.hardware_parameters.end()) {
    feedback_joint_state_topic_ = feedback_topic->second;
  }

  state_position_.assign(joint_names_.size(), 0.0);
  state_velocity_.assign(joint_names_.size(), 0.0);
  state_effort_.assign(joint_names_.size(), 0.0);
  command_position_.assign(joint_names_.size(), 0.0);

  return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::CallbackReturn ZenohEchoSystem::on_configure(const rclcpp_lifecycle::State &)
{
  node_ = std::make_shared<rclcpp::Node>("zephyr_zenoh_hardware_interface");
  command_publisher_ = node_->create_publisher<sensor_msgs::msg::JointState>(command_topic_, 10);
  feedback_subscription_ = node_->create_subscription<sensor_msgs::msg::JointState>(
    feedback_joint_state_topic_,
    10,
    std::bind(&ZenohEchoSystem::feedback_callback, this, std::placeholders::_1));

  executor_ = std::make_unique<rclcpp::executors::SingleThreadedExecutor>();
  executor_->add_node(node_);
  executor_thread_ = std::thread([this]() { executor_->spin(); });

  return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::CallbackReturn ZenohEchoSystem::on_activate(const rclcpp_lifecycle::State &)
{
  active_ = true;
  return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::CallbackReturn ZenohEchoSystem::on_deactivate(const rclcpp_lifecycle::State &)
{
  active_ = false;
  return hardware_interface::CallbackReturn::SUCCESS;
}

std::vector<hardware_interface::StateInterface> ZenohEchoSystem::export_state_interfaces()
{
  std::vector<hardware_interface::StateInterface> state_interfaces;
  state_interfaces.reserve(joint_names_.size() * 3U);

  for (std::size_t index = 0; index < joint_names_.size(); ++index) {
    state_interfaces.emplace_back(joint_names_[index], hardware_interface::HW_IF_POSITION, &state_position_[index]);
    state_interfaces.emplace_back(joint_names_[index], hardware_interface::HW_IF_VELOCITY, &state_velocity_[index]);
    state_interfaces.emplace_back(joint_names_[index], hardware_interface::HW_IF_EFFORT, &state_effort_[index]);
  }

  return state_interfaces;
}

std::vector<hardware_interface::CommandInterface> ZenohEchoSystem::export_command_interfaces()
{
  std::vector<hardware_interface::CommandInterface> command_interfaces;
  command_interfaces.reserve(joint_names_.size());

  for (std::size_t index = 0; index < joint_names_.size(); ++index) {
    command_interfaces.emplace_back(
      joint_names_[index],
      hardware_interface::HW_IF_POSITION,
      &command_position_[index]);
  }

  return command_interfaces;
}

hardware_interface::return_type ZenohEchoSystem::read(const rclcpp::Time &, const rclcpp::Duration &)
{
  return hardware_interface::return_type::OK;
}

hardware_interface::return_type ZenohEchoSystem::write(const rclcpp::Time &, const rclcpp::Duration &)
{
  if (!active_ || !command_publisher_) {
    return hardware_interface::return_type::OK;
  }

  sensor_msgs::msg::JointState msg;
  msg.header.stamp = node_->get_clock()->now();
  msg.name = joint_names_;
  msg.position = command_position_;
  msg.velocity.assign(joint_names_.size(), 0.0);
  msg.effort.assign(joint_names_.size(), 0.0);
  command_publisher_->publish(msg);

  return hardware_interface::return_type::OK;
}

void ZenohEchoSystem::feedback_callback(const sensor_msgs::msg::JointState & msg)
{
  std::lock_guard<std::mutex> lock(state_mutex_);

  for (std::size_t feedback_index = 0; feedback_index < msg.name.size(); ++feedback_index) {
    const auto iterator = std::find(joint_names_.begin(), joint_names_.end(), msg.name[feedback_index]);
    if (iterator == joint_names_.end()) {
      continue;
    }

    const auto index = static_cast<std::size_t>(std::distance(joint_names_.begin(), iterator));
    if (feedback_index < msg.position.size()) {
      state_position_[index] = msg.position[feedback_index];
    }
    if (feedback_index < msg.velocity.size()) {
      state_velocity_[index] = msg.velocity[feedback_index];
    }
    if (feedback_index < msg.effort.size()) {
      state_effort_[index] = msg.effort[feedback_index];
    }
  }
}

void ZenohEchoSystem::stop_executor()
{
  if (executor_) {
    executor_->cancel();
  }
  if (executor_thread_.joinable()) {
    executor_thread_.join();
  }
  if (executor_ && node_) {
    executor_->remove_node(node_);
  }
  executor_.reset();
  feedback_subscription_.reset();
  command_publisher_.reset();
  node_.reset();
}

}  // namespace zephyr_zenoh_hardware

PLUGINLIB_EXPORT_CLASS(zephyr_zenoh_hardware::ZenohEchoSystem, hardware_interface::SystemInterface)