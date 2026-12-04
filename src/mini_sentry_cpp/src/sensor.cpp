#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

#include "lifecycle_main.hpp"
#include "param.hpp"
#include "qos.hpp"
#include "scene.hpp"

using CallbackReturn =
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn;

class Sensor : public rclcpp_lifecycle::LifecycleNode
{
public:
  Sensor()
  : rclcpp_lifecycle::LifecycleNode("sensor")
  {
    declare_parameter("publish_rate_hz", 10.0, float_descriptor(
      "发布频率 [Hz]", 1.0, 100.0, true));
    declare_parameter("frame_id", std::string("radar"), string_descriptor(
      "LaserScan 的 frame_id，必须和 URDF 里 radar link 同名", true));
  }

  CallbackReturn on_configure(const rclcpp_lifecycle::State &)
  {
    frame_id_ = get_parameter("frame_id").as_string();
    const double rate = get_parameter("publish_rate_hz").as_double();
    publisher_ = create_publisher<sensor_msgs::msg::LaserScan>("scan", sensor_qos());
    timer_ = create_timer(
      std::chrono::duration<double>(1.0 / rate), [this]() {publish_scan();});
    timer_->cancel();
    RCLCPP_INFO(
      get_logger(), "传感器已配置：%.0f Hz 发布 LaserScan 到 scan，坐标系 %s（Inactive，还不发）",
      rate, frame_id_.c_str());
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_activate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_activate(state);
    start_time_ = now();
    timer_->reset();
    RCLCPP_INFO(get_logger(), "传感器已激活：开始发布 %s", publisher_->get_topic_name());
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_deactivate(const rclcpp_lifecycle::State & state)
  {
    timer_->cancel();
    LifecycleNode::on_deactivate(state);
    RCLCPP_INFO(get_logger(), "传感器已停用：停止发布扫描");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_cleanup(const rclcpp_lifecycle::State &)
  {
    timer_.reset();
    publisher_.reset();
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_shutdown(const rclcpp_lifecycle::State &)
  {
    timer_.reset();
    publisher_.reset();
    return CallbackReturn::SUCCESS;
  }

private:
  void publish_scan()
  {
    if (publisher_ == nullptr || !publisher_->is_activated()) {
      return;
    }
    const rclcpp::Time stamp = now();
    const double t = (stamp - start_time_).seconds();
    publisher_->publish(make_scan(scripted_obstacles(t), frame_id_, stamp));
  }

  std::string frame_id_;
  rclcpp::Time start_time_{0, 0, RCL_ROS_TIME};
  rclcpp_lifecycle::LifecyclePublisher<sensor_msgs::msg::LaserScan>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  return spin_lifecycle_node<Sensor>(argc, argv);
}
