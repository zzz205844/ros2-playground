#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "geometry_msgs/msg/point.hpp"
#include "mini_sentry_interfaces/msg/obstacle.hpp"
#include "mini_sentry_interfaces/msg/obstacle_array.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_lifecycle/lifecycle_node.hpp"
#include "std_msgs/msg/color_rgba.hpp"
#include "std_msgs/msg/header.hpp"
#include "tf2/exceptions.h"
#include "tf2/time.hpp"
#include "tf2_ros/buffer.h"
#include "tf2_ros/transform_listener.h"
#include "visualization_msgs/msg/marker.hpp"
#include "visualization_msgs/msg/marker_array.hpp"

#include "lifecycle_main.hpp"
#include "param.hpp"
#include "qos.hpp"

using mini_sentry_interfaces::msg::Obstacle;
using mini_sentry_interfaces::msg::ObstacleArray;
using std_msgs::msg::ColorRGBA;
using visualization_msgs::msg::Marker;
using visualization_msgs::msg::MarkerArray;
using CallbackReturn =
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn;

namespace
{

constexpr char kGroundFrame[] = "base_link";
constexpr double kLabelHeight = 0.6;

ColorRGBA color(float r, float g, float b, float a)
{
  ColorRGBA value;
  value.r = r;
  value.g = g;
  value.b = b;
  value.a = a;
  return value;
}

const ColorRGBA kUnknownColor = color(0.6f, 0.6f, 0.6f, 0.9f);
const ColorRGBA kPedestrianColor = color(1.0f, 0.85f, 0.1f, 0.9f);
const ColorRGBA kVehicleColor = color(0.9f, 0.2f, 0.2f, 0.9f);
const ColorRGBA kDroppedColor = color(0.5f, 0.5f, 0.5f, 0.25f);
const ColorRGBA kWhite = color(1.0f, 1.0f, 1.0f, 1.0f);
const ColorRGBA kRangeColor = color(0.3f, 0.8f, 1.0f, 0.6f);

const char * class_name(uint8_t classification)
{
  switch (classification) {
    case Obstacle::CLASS_PEDESTRIAN:
      return "pedestrian";
    case Obstacle::CLASS_VEHICLE:
      return "vehicle";
    default:
      return "unknown";
  }
}

ColorRGBA class_color(uint8_t classification)
{
  switch (classification) {
    case Obstacle::CLASS_PEDESTRIAN:
      return kPedestrianColor;
    case Obstacle::CLASS_VEHICLE:
      return kVehicleColor;
    default:
      return kUnknownColor;
  }
}

Marker range_circle(const std_msgs::msg::Header & header, double ground, double radius)
{
  Marker circle;
  circle.header = header;
  circle.ns = "range";
  circle.id = 0;
  circle.type = Marker::LINE_STRIP;
  circle.action = Marker::ADD;
  circle.pose.orientation.w = 1.0;
  circle.scale.x = 0.08;
  circle.color = kRangeColor;
  circle.points.reserve(73);
  constexpr double kPi = 3.14159265358979323846;
  for (int i = 0; i < 73; ++i) {
    const double angle = 2.0 * kPi * static_cast<double>(i) / 72.0;
    geometry_msgs::msg::Point point;
    point.x = radius * std::cos(angle);
    point.y = radius * std::sin(angle);
    point.z = ground + 0.02;
    circle.points.push_back(point);
  }
  return circle;
}

std::vector<Marker> obstacle_markers(
  const std_msgs::msg::Header & header, double ground, const Obstacle & obstacle, bool kept)
{
  Marker box;
  box.header = header;
  box.ns = kept ? "kept" : "dropped";
  box.id = static_cast<int>(obstacle.id);
  box.type = Marker::CUBE;
  box.action = Marker::ADD;
  box.pose.position.x = obstacle.position.x;
  box.pose.position.y = obstacle.position.y;
  box.pose.position.z = ground + obstacle.height / 2.0;
  box.pose.orientation.w = 1.0;
  box.scale.x = obstacle.length;
  box.scale.y = obstacle.width;
  box.scale.z = obstacle.height;
  box.color = kept ? class_color(obstacle.classification) : kDroppedColor;

  const double distance = std::hypot(obstacle.position.x, obstacle.position.y);
  Marker label;
  label.header = header;
  label.ns = "labels";
  label.id = static_cast<int>(obstacle.id);
  label.type = Marker::TEXT_VIEW_FACING;
  label.action = Marker::ADD;
  label.pose.position.x = obstacle.position.x;
  label.pose.position.y = obstacle.position.y;
  label.pose.position.z = ground + obstacle.height + kLabelHeight;
  label.pose.orientation.w = 1.0;
  label.scale.z = kLabelHeight;
  label.color = kept ? kWhite : kDroppedColor;
  char text[64];
  std::snprintf(
    text, sizeof(text), "#%u %s %.1f m%s",
    obstacle.id, class_name(obstacle.classification), distance, kept ? "" : " (dropped)");
  label.text = text;
  return {box, label};
}

}  // namespace

class ObstacleFilter : public rclcpp_lifecycle::LifecycleNode
{
public:
  ObstacleFilter()
  : rclcpp_lifecycle::LifecycleNode("obstacle_filter")
  {
    declare_parameter("max_range", 15.0, float_descriptor(
      "离传感器远于这个距离的障碍物丢掉 [m]", 1.0, 100.0));
  }

  CallbackReturn on_configure(const rclcpp_lifecycle::State &)
  {
    tf_buffer_ = std::make_unique<tf2_ros::Buffer>(get_clock());
    tf_listener_ = std::make_unique<tf2_ros::TransformListener>(*tf_buffer_, this, false);
    publisher_ = create_publisher<ObstacleArray>("obstacles/filtered", sensor_qos());
    markers_publisher_ = create_publisher<MarkerArray>("obstacles/markers", marker_qos());
    subscription_ = create_subscription<ObstacleArray>(
      "obstacles/raw", sensor_qos(),
      [this](const ObstacleArray & msg) {on_obstacles(msg);});
    RCLCPP_INFO(
      get_logger(), "过滤已配置：%s -> %s",
      subscription_->get_topic_name(), publisher_->get_topic_name());
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_activate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_activate(state);
    RCLCPP_INFO(get_logger(), "过滤已激活");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_deactivate(const rclcpp_lifecycle::State & state)
  {
    LifecycleNode::on_deactivate(state);
    RCLCPP_INFO(get_logger(), "过滤已停用");
    return CallbackReturn::SUCCESS;
  }

  CallbackReturn on_cleanup(const rclcpp_lifecycle::State &)
  {
    subscription_.reset();
    publisher_.reset();
    markers_publisher_.reset();
    tf_listener_.reset();
    tf_buffer_.reset();
    ground_z_.clear();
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
    const double max_range = get_parameter("max_range").as_double();
    std::vector<Obstacle> kept;
    std::vector<Obstacle> dropped;
    for (const auto & obstacle : msg.obstacles) {
      const double distance = std::hypot(obstacle.position.x, obstacle.position.y);
      (distance <= max_range ? kept : dropped).push_back(obstacle);
    }

    ObstacleArray filtered;
    filtered.header = msg.header;
    filtered.obstacles = kept;
    publisher_->publish(filtered);
    RCLCPP_INFO_THROTTLE(
      get_logger(), *get_clock(), 2000,
      "收到 %zu 个，保留 %zu 个，丢掉 %zu 个（远于 %.1f m）",
      msg.obstacles.size(), kept.size(), dropped.size(), max_range);
    publish_markers(msg.header.frame_id, kept, dropped, max_range);
  }

  double ground_height(const std::string & frame)
  {
    const auto cached = ground_z_.find(frame);
    if (cached != ground_z_.end()) {
      return cached->second;
    }
    const auto transform = tf_buffer_->lookupTransform(frame, kGroundFrame, tf2::TimePointZero);
    const double z = transform.transform.translation.z;
    ground_z_[frame] = z;
    return z;
  }

  void publish_markers(
    const std::string & frame,
    const std::vector<Obstacle> & kept,
    const std::vector<Obstacle> & dropped,
    double max_range)
  {
    double ground = 0.0;
    try {
      ground = ground_height(frame);
    } catch (const tf2::TransformException & error) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 2000,
        "还查不到 %s 下的地面高度，先不画：%s", frame.c_str(), error.what());
      return;
    }

    std_msgs::msg::Header header;
    header.frame_id = frame;
    Marker clear;
    clear.action = Marker::DELETEALL;
    MarkerArray array;
    array.markers.push_back(clear);
    array.markers.push_back(range_circle(header, ground, max_range));
    for (const auto & obstacle : kept) {
      auto markers = obstacle_markers(header, ground, obstacle, true);
      array.markers.insert(array.markers.end(), markers.begin(), markers.end());
    }
    for (const auto & obstacle : dropped) {
      auto markers = obstacle_markers(header, ground, obstacle, false);
      array.markers.insert(array.markers.end(), markers.begin(), markers.end());
    }
    markers_publisher_->publish(array);
  }

  std::unique_ptr<tf2_ros::Buffer> tf_buffer_;
  std::unique_ptr<tf2_ros::TransformListener> tf_listener_;
  std::unordered_map<std::string, double> ground_z_;
  rclcpp_lifecycle::LifecyclePublisher<ObstacleArray>::SharedPtr publisher_;
  rclcpp_lifecycle::LifecyclePublisher<MarkerArray>::SharedPtr markers_publisher_;
  rclcpp::Subscription<ObstacleArray>::SharedPtr subscription_;
};

int main(int argc, char ** argv)
{
  return spin_lifecycle_node<ObstacleFilter>(argc, argv);
}
