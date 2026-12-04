#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "geometry_msgs/msg/point.hpp"
#include "geometry_msgs/msg/quaternion.hpp"
#include "geometry_msgs/msg/transform_stamped.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "std_msgs/msg/color_rgba.hpp"
#include "tf2_ros/transform_broadcaster.h"
#include "visualization_msgs/msg/marker.hpp"

#include "lifecycle_main.hpp"
#include "param.hpp"
#include "qos.hpp"

using geometry_msgs::msg::Point;
using geometry_msgs::msg::Quaternion;
using geometry_msgs::msg::Twist;
using std_msgs::msg::ColorRGBA;
using visualization_msgs::msg::Marker;
using CallbackReturn =
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr int kSlowPublishEvery = 10;
constexpr double kBodyCenterX = 1.4;

ColorRGBA color(float r, float g, float b, float a)
{
  ColorRGBA value;
  value.r = r;
  value.g = g;
  value.b = b;
  value.a = a;
  return value;
}

const ColorRGBA kTrailColor = color(0.2f, 1.0f, 0.6f, 0.9f);
const ColorRGBA kMovingColor = color(0.3f, 1.0f, 0.3f, 1.0f);
const ColorRGBA kStoppedColor = color(1.0f, 0.3f, 0.3f, 1.0f);

Quaternion yaw_to_quaternion(double yaw)
{
  Quaternion q;
  q.z = std::sin(yaw / 2.0);
  q.w = std::cos(yaw / 2.0);
  return q;
}

}  // namespace

class Vehicle : public rclcpp_lifecycle::LifecycleNode
{
public:
  Vehicle()
  : rclcpp_lifecycle::LifecycleNode("vehicle")
  {
    declare_parameter("publish_rate_hz", 20.0, float_descriptor(
      "位姿积分、TF 与标记的发布频率 [Hz]", 1.0, 200.0, true));
    declare_parameter("cmd_vel_timeout", 0.5, float_descriptor(
      "超过这么久没收到 /cmd_vel 就停车 [s]", 0.05, 5.0));
    declare_parameter("odom_frame", std::string("odom"), string_descriptor(
      "里程计坐标系，轨迹画在这里", true));
    declare_parameter("base_frame", std::string("base_link"), string_descriptor(
      "车体坐标系，URDF 车身画在这里", true));
    declare_parameter("trail_spacing", 0.3, float_descriptor(
      "轨迹点之间的最小间距 [m]", 0.01, 10.0));
    declare_parameter("trail_max_points", 1000, int_descriptor(
      "轨迹最多保留的点数，超出后丢最老的", 2, 100000, true));
  }

  CallbackReturn on_configure(const rclcpp_lifecycle::State &)
  {
    odom_frame_ = get_parameter("odom_frame").as_string();
    base_frame_ = get_parameter("base_frame").as_string();
    trail_max_points_ = static_cast<std::size_t>(get_parameter("trail_max_points").as_int());
    const double rate = get_parameter("publish_rate_hz").as_double();

    tf_broadcaster_ = std::make_unique<tf2_ros::TransformBroadcaster>(*this);
    markers_publisher_ = create_publisher<Marker>("vehicle/markers", marker_qos());
    subscription_ = create_subscription<Twist>(
      "cmd_vel", command_qos(), [this](const Twist & cmd) {on_cmd_vel(cmd);});
    timer_ = create_timer(
      std::chrono::duration<double>(1.0 / rate), [this]() {on_timer();});
    timer_->cancel();
    RCLCPP_INFO(
      get_logger(),
      "执行已配置：按 %s 行驶，发布 TF %s -> %s（Inactive 时不积分）",
      subscription_->get_topic_name(), odom_frame_.c_str(), base_frame_.c_str());
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_activate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_activate(state);
    reset_state();
    ticks_ = 0;
    timer_->reset();
    RCLCPP_INFO(get_logger(), "执行已激活");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_deactivate(const rclcpp_lifecycle::State & state)
  {
    timer_->cancel();
    LifecycleNode::on_deactivate(state);
    RCLCPP_INFO(get_logger(), "执行已停用：TF 与轨迹停止更新");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_cleanup(const rclcpp_lifecycle::State &)
  {
    timer_.reset();
    subscription_.reset();
    markers_publisher_.reset();
    tf_broadcaster_.reset();
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_shutdown(const rclcpp_lifecycle::State &)
  {
    return on_cleanup(rclcpp_lifecycle::State());
  }

private:
  void reset_state()
  {
    x_ = 0.0;
    y_ = 0.0;
    yaw_ = 0.0;
    last_time_ = now();
    last_cmd_.reset();
    last_cmd_time_.reset();
    trail_.clear();
    trail_.push_back(Point());
  }

  void on_cmd_vel(const Twist & cmd)
  {
    last_cmd_ = cmd;
    last_cmd_time_ = now();
  }

  std::pair<double, double> current_velocity(const rclcpp::Time & now)
  {
    if (!last_cmd_.has_value()) {
      return {0.0, 0.0};
    }
    const double timeout = get_parameter("cmd_vel_timeout").as_double();
    if ((now - *last_cmd_time_).seconds() > timeout) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 2000,
        "超过 %.1f s 没收到 /cmd_vel，停车", timeout);
      return {0.0, 0.0};
    }
    return {last_cmd_->linear.x, last_cmd_->angular.z};
  }

  void on_timer()
  {
    if (markers_publisher_ == nullptr || !markers_publisher_->is_activated()) {
      return;
    }
    const rclcpp::Time stamp_now = now();
    const double dt = (stamp_now - last_time_).seconds();
    if (dt < 0.0) {
      RCLCPP_WARN(
        get_logger(), "时间倒退了 %.1f s（回放从头开始了？），车辆回到原点", -dt);
      reset_state();
      return;
    }
    last_time_ = stamp_now;

    const auto [v, w] = current_velocity(stamp_now);
    const double heading = yaw_ + w * dt / 2.0;
    x_ += v * std::cos(heading) * dt;
    y_ += v * std::sin(heading) * dt;
    yaw_ = std::atan2(std::sin(yaw_ + w * dt), std::cos(yaw_ + w * dt));

    const Point & last = trail_.back();
    const double spacing = get_parameter("trail_spacing").as_double();
    if (std::hypot(x_ - last.x, y_ - last.y) >= spacing) {
      Point point;
      point.x = x_;
      point.y = y_;
      trail_.push_back(point);
      while (trail_.size() > trail_max_points_) {
        trail_.pop_front();
      }
    }

    broadcast_pose(stamp_now);
    publish_speed(v);
    if (ticks_ % kSlowPublishEvery == 0 && trail_.size() >= 2) {
      publish_trail(stamp_now);
    }
    ++ticks_;
    RCLCPP_INFO_THROTTLE(
      get_logger(), *get_clock(), 2000,
      "位姿 %s (%.2f, %.2f)，航向 %+.0f°，车速 %.2f m/s",
      odom_frame_.c_str(), x_, y_, yaw_ * 180.0 / kPi, v);
  }

  void broadcast_pose(const rclcpp::Time & stamp)
  {
    geometry_msgs::msg::TransformStamped transform;
    transform.header.stamp = stamp;
    transform.header.frame_id = odom_frame_;
    transform.child_frame_id = base_frame_;
    transform.transform.translation.x = x_;
    transform.transform.translation.y = y_;
    transform.transform.rotation = yaw_to_quaternion(yaw_);
    tf_broadcaster_->sendTransform(transform);
  }

  void publish_speed(double speed)
  {
    Marker text;
    text.ns = "speed";
    text.id = 0;
    text.type = Marker::TEXT_VIEW_FACING;
    text.action = Marker::ADD;
    text.frame_locked = true;
    text.header.frame_id = base_frame_;
    text.pose.position.x = kBodyCenterX;
    text.pose.position.z = 2.8;
    text.pose.orientation.w = 1.0;
    text.scale.z = 0.7;
    text.color = speed > 0.0 ? kMovingColor : kStoppedColor;
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f m/s", speed);
    text.text = buffer;
    markers_publisher_->publish(text);
  }

  void publish_trail(const rclcpp::Time & stamp)
  {
    Marker trail;
    trail.ns = "trail";
    trail.id = 0;
    trail.type = Marker::LINE_STRIP;
    trail.action = Marker::ADD;
    trail.header.stamp = stamp;
    trail.header.frame_id = odom_frame_;
    trail.pose.orientation.w = 1.0;
    trail.scale.x = 0.15;
    trail.color = kTrailColor;
    trail.points.assign(trail_.begin(), trail_.end());
    Point now;
    now.x = x_;
    now.y = y_;
    trail.points.push_back(now);
    markers_publisher_->publish(trail);
  }

  std::string odom_frame_;
  std::string base_frame_;
  std::size_t trail_max_points_{1000};
  double x_{0.0};
  double y_{0.0};
  double yaw_{0.0};
  rclcpp::Time last_time_{0, 0, RCL_ROS_TIME};
  std::optional<Twist> last_cmd_;
  std::optional<rclcpp::Time> last_cmd_time_;
  std::deque<Point> trail_;
  int ticks_{0};
  std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;
  rclcpp_lifecycle::LifecyclePublisher<Marker>::SharedPtr markers_publisher_;
  rclcpp::Subscription<Twist>::SharedPtr subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  return spin_lifecycle_node<Vehicle>(argc, argv);
}
