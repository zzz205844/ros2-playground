#ifndef MINI_SENTRY_CPP_LIFECYCLE_MAIN_HPP_
#define MINI_SENTRY_CPP_LIFECYCLE_MAIN_HPP_

#include <memory>

#include "rclcpp/rclcpp.hpp"

template<typename NodeT>
int spin_lifecycle_node(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<NodeT>();
  rclcpp::executors::SingleThreadedExecutor executor;
  executor.add_node(node->get_node_base_interface());
  executor.spin();
  rclcpp::shutdown();
  return 0;
}

#endif  // MINI_SENTRY_CPP_LIFECYCLE_MAIN_HPP_
