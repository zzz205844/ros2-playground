#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "geometry_msgs/msg/twist.hpp"
#include "mini_sentry_interfaces/msg/obstacle_array.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"

#include "lifecycle_main.hpp"
#include "param.hpp"
#include "qos.hpp"

using mini_sentry_interfaces::msg::ObstacleArray;
using CallbackReturn =
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn;

class Planner : public rclcpp_lifecycle::LifecycleNode
{
public:
  Planner()
  : rclcpp_lifecycle::LifecycleNode("planner")
  {
    declare_parameter("max_speed", 3.0, float_descriptor(
      "前方通道里没有障碍物时的巡逻车速 [m/s]", 0.0, 10.0));
    declare_parameter("stop_gap", 4.0, float_descriptor(
      "与前方障碍物的间隙小于它就停车 [m]；传感器装在车头，间隙即从车头算起", 0.0, 20.0));
    declare_parameter("gain", 0.5, float_descriptor(
      "间隙每多 1 m 增加的车速 [1/s]", 0.01, 10.0));
    declare_parameter("corridor_half_width", 1.2, float_descriptor(
      "行驶通道半宽 [m]，障碍物边缘进入通道才算挡路", 0.1, 5.0));
    declare_parameter("curvature", 0.1, float_descriptor(
      "巡逻路线曲率 [1/m]，角速度 = 曲率 x 车速，正数为左转", -1.0, 1.0));
  }

  CallbackReturn on_configure(const rclcpp_lifecycle::State &)
  {
    subscription_ = create_subscription<ObstacleArray>(
      "obstacles/filtered", sensor_qos(),
      [this](const ObstacleArray & msg) {on_obstacles(msg);});
    publisher_ = create_publisher<geometry_msgs::msg::Twist>("cmd_vel", command_qos());
    RCLCPP_INFO(
      get_logger(), "规划已配置：%s -> %s（Inactive 时不发速度）",
      subscription_->get_topic_name(), publisher_->get_topic_name());
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_activate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_activate(state);
    RCLCPP_INFO(get_logger(), "规划已激活");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_deactivate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_deactivate(state);
    RCLCPP_INFO(get_logger(), "规划已停用：停止发 /cmd_vel，车辆应变停车");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_cleanup(const rclcpp_lifecycle::State &)
  {
    subscription_.reset();
    publisher_.reset();
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_shutdown(const rclcpp_lifecycle::State &)
  {
    return on_cleanup(rclcpp_lifecycle::State());
  }

private:
  void on_obstacles(const ObstacleArray & msg)
  {
    if (publisher_ == nullptr || !publisher_->is_activated()) {
      return;
    }
    const double half_width = get_parameter("corridor_half_width").as_double();
    std::optional<double> gap;
    for (const auto & obstacle : msg.obstacles) {
      if (obstacle.position.x > 0.0 &&
        std::abs(obstacle.position.y) - obstacle.width / 2.0 < half_width)
      {
        const double candidate = obstacle.position.x - obstacle.length / 2.0;
        if (!gap.has_value() || candidate < *gap) {
          gap = candidate;
        }
      }
    }

    const double max_speed = get_parameter("max_speed").as_double();
    double speed = max_speed;
    std::string reason = "通道畅通";
    if (gap.has_value()) {
      const double raw =
        get_parameter("gain").as_double() * (*gap - get_parameter("stop_gap").as_double());
      speed = std::clamp(raw, 0.0, max_speed);
      reason = "前方间隙 " + format_meters(*gap);
    }

    geometry_msgs::msg::Twist cmd;
    cmd.linear.x = speed;
    cmd.angular.z = get_parameter("curvature").as_double() * speed;
    publisher_->publish(cmd);
    RCLCPP_INFO_THROTTLE(
      get_logger(), *get_clock(), 1000, "%s -> 车速 %.2f m/s", reason.c_str(), speed);
  }

  static std::string format_meters(double value)
  {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f m", value);
    return buffer;
  }

  rclcpp::Subscription<ObstacleArray>::SharedPtr subscription_;
  rclcpp_lifecycle::LifecyclePublisher<geometry_msgs::msg::Twist>::SharedPtr publisher_;
};

int main(int argc, char ** argv)
{
  return spin_lifecycle_node<Planner>(argc, argv);
}
