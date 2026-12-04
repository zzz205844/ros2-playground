cmake_minimum_required(VERSION 3.8)
project(mini_sentry_cpp)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(mini_sentry_interfaces REQUIRED)
find_package(rcl_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_lifecycle REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(visualization_msgs REQUIRED)

set(common_libs
  rclcpp::rclcpp
  rclcpp_lifecycle::rclcpp_lifecycle
  tf2::tf2
  tf2_ros::tf2_ros
  ${geometry_msgs_TARGETS}
  ${mini_sentry_interfaces_TARGETS}
  ${rcl_interfaces_TARGETS}
  ${sensor_msgs_TARGETS}
  ${std_msgs_TARGETS}
  ${visualization_msgs_TARGETS}
)

foreach(node IN ITEMS sensor detector obstacle_filter planner vehicle)
  add_executable(${node} src/${node}.cpp)
  target_include_directories(${node} PRIVATE src)
  target_compile_features(${node} PUBLIC cxx_std_17)
  target_link_libraries(${node} PUBLIC ${common_libs})
endforeach()

install(
  TARGETS sensor detector obstacle_filter planner vehicle
  DESTINATION lib/${PROJECT_NAME})

ament_package()
