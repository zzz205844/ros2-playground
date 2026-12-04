#ifndef MINI_SENTRY_CPP_QOS_HPP_
#define MINI_SENTRY_CPP_QOS_HPP_

#include "rclcpp/qos.hpp"

// 传感器流：宁可要新的，允许丢旧的。订阅端必须同样 BEST_EFFORT，否则对不上。
inline rclcpp::QoS sensor_qos()
{
  return rclcpp::QoS(rclcpp::KeepLast(1)).best_effort().durability_volatile();
}

// 控制指令：要可靠送到。
inline rclcpp::QoS command_qos()
{
  return rclcpp::QoS(rclcpp::KeepLast(10)).reliable().durability_volatile();
}

// 可视化标记：可靠即可，晚到的 RViz 也能画。
inline rclcpp::QoS marker_qos()
{
  return rclcpp::QoS(rclcpp::KeepLast(20)).reliable().durability_volatile();
}

#endif  // MINI_SENTRY_CPP_QOS_HPP_
