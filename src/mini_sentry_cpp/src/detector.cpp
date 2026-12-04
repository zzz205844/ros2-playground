#include <memory>
#include <string>

#include "mini_sentry_interfaces/msg/obstacle_array.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

#include "lifecycle_main.hpp"
#include "param.hpp"
#include "qos.hpp"
#include "scene.hpp"

using mini_sentry_interfaces::msg::ObstacleArray;
using CallbackReturn =
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn;

// 适配层：入口是标准 LaserScan（像真雷达驱动），出口仍是本栈的 ObstacleArray。
// 场景仍用 scripted_obstacles，不在这里做聚类检测；换真雷达时只替换这个节点。
class Detector : public rclcpp_lifecycle::LifecycleNode
{
public:
  Detector()
  : rclcpp_lifecycle::LifecycleNode("detector")
  {
    declare_parameter("frame_id", std::string("radar"), string_descriptor(
      "写出的障碍物坐标系，应与 LaserScan.header.frame_id 一致", true));
  }

  CallbackReturn on_configure(const rclcpp_lifecycle::State &)
  {
    frame_id_ = get_parameter("frame_id").as_string();
    publisher_ = create_publisher<ObstacleArray>("obstacles/raw", sensor_qos());
    subscription_ = create_subscription<sensor_msgs::msg::LaserScan>(
      "scan", sensor_qos(),
      [this](const sensor_msgs::msg::LaserScan & scan) {on_scan(scan);});
    RCLCPP_INFO(
      get_logger(), "检测适配已配置：%s -> %s（Inactive 时不发布）",
      subscription_->get_topic_name(), publisher_->get_topic_name());
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_activate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_activate(state);
    origin_ = rclcpp::Time(0, 0, get_clock()->get_clock_type());
    RCLCPP_INFO(get_logger(), "检测适配已激活");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_deactivate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_deactivate(state);
    RCLCPP_INFO(get_logger(), "检测适配已停用");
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
    subscription_.reset();
    publisher_.reset();
    return CallbackReturn::SUCCESS;
  }

private:
  void on_scan(const sensor_msgs::msg::LaserScan & scan)
  {
    if (publisher_ == nullptr || !publisher_->is_activated()) {
      return;
    }
    const rclcpp::Time stamp(scan.header.stamp, get_clock()->get_clock_type());
    if (origin_.nanoseconds() == 0) {
      origin_ = stamp;
    }
    ObstacleArray msg;
    msg.header.stamp = scan.header.stamp;
    msg.header.frame_id = frame_id_.empty() ? scan.header.frame_id : frame_id_;
    msg.obstacles = scripted_obstacles((stamp - origin_).seconds());
    publisher_->publish(msg);
  }

  std::string frame_id_;
  rclcpp::Time origin_{0, 0, RCL_ROS_TIME};
  rclcpp_lifecycle::LifecyclePublisher<ObstacleArray>::SharedPtr publisher_;
  rclcpp::Subscription<sensor_msgs::msg::LaserScan>::SharedPtr subscription_;
};

int main(int argc, char ** argv)
{
  return spin_lifecycle_node<Detector>(argc, argv);
}
