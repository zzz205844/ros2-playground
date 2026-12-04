#ifndef MINI_SENTRY_CPP_SCENE_HPP_
#define MINI_SENTRY_CPP_SCENE_HPP_

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "builtin_interfaces/msg/time.hpp"
#include "mini_sentry_interfaces/msg/obstacle.hpp"
#include "sensor_msgs/msg/laser_scan.hpp"

using mini_sentry_interfaces::msg::Obstacle;

struct BoxSize
{
  double length;
  double width;
  double height;
};

constexpr BoxSize kVehicleSize{4.5, 1.8, 1.5};
constexpr BoxSize kPedestrianSize{0.5, 0.5, 1.7};
constexpr BoxSize kPostSize{1.0, 1.0, 2.0};
constexpr int kScanBeams = 360;
constexpr float kScanRangeMin = 0.1f;
constexpr float kScanRangeMax = 30.0f;
constexpr double kPi = 3.14159265358979323846;

inline Obstacle make_obstacle(
  std::uint32_t id, std::uint8_t classification, double x, double y, const BoxSize & size)
{
  Obstacle obstacle;
  obstacle.id = id;
  obstacle.classification = classification;
  obstacle.position.x = x;
  obstacle.position.y = y;
  obstacle.length = size.length;
  obstacle.width = size.width;
  obstacle.height = size.height;
  return obstacle;
}

inline std::vector<Obstacle> scripted_obstacles(double t)
{
  const double lead_gap = 7.0 + 4.0 * std::sin(0.4 * t);
  return {
    make_obstacle(
      1, Obstacle::CLASS_VEHICLE, lead_gap + kVehicleSize.length / 2, 0.0, kVehicleSize),
    make_obstacle(
      2, Obstacle::CLASS_VEHICLE, 12.0 + 8.0 * std::sin(0.25 * t + 1.0), 3.5, kVehicleSize),
    make_obstacle(
      3, Obstacle::CLASS_PEDESTRIAN, 6.0 + 3.0 * std::sin(0.3 * t), -3.0, kPedestrianSize),
    make_obstacle(4, Obstacle::CLASS_UNKNOWN, 25.0, -6.0, kPostSize),
  };
}

inline bool ray_aabb(
  double dx, double dy,
  double min_x, double min_y, double max_x, double max_y,
  double * hit_range)
{
  double tmin = 0.0;
  double tmax = static_cast<double>(kScanRangeMax);
  auto slab = [&](double origin, double dir, double min_b, double max_b) {
    if (std::abs(dir) < 1e-12) {
      return origin >= min_b && origin <= max_b;
    }
    double t1 = (min_b - origin) / dir;
    double t2 = (max_b - origin) / dir;
    if (t1 > t2) {
      std::swap(t1, t2);
    }
    tmin = std::max(tmin, t1);
    tmax = std::min(tmax, t2);
    return tmax >= tmin;
  };
  if (!slab(0.0, dx, min_x, max_x) || !slab(0.0, dy, min_y, max_y) || tmin <= 0.0) {
    return false;
  }
  *hit_range = tmin;
  return true;
}

inline sensor_msgs::msg::LaserScan make_scan(
  const std::vector<Obstacle> & obstacles,
  const std::string & frame_id,
  const builtin_interfaces::msg::Time & stamp)
{
  sensor_msgs::msg::LaserScan scan;
  scan.header.stamp = stamp;
  scan.header.frame_id = frame_id;
  scan.angle_min = -static_cast<float>(kPi);
  scan.angle_increment = 2.0f * static_cast<float>(kPi) / static_cast<float>(kScanBeams);
  scan.angle_max = scan.angle_min + scan.angle_increment * static_cast<float>(kScanBeams - 1);
  scan.range_min = kScanRangeMin;
  scan.range_max = kScanRangeMax;
  scan.scan_time = 0.1f;
  scan.time_increment = 0.0f;
  scan.ranges.assign(static_cast<std::size_t>(kScanBeams), kScanRangeMax);

  for (int i = 0; i < kScanBeams; ++i) {
    const double angle = static_cast<double>(scan.angle_min) +
      static_cast<double>(i) * static_cast<double>(scan.angle_increment);
    const double dx = std::cos(angle);
    const double dy = std::sin(angle);
    double best = kScanRangeMax;
    for (const auto & obstacle : obstacles) {
      const double min_x = obstacle.position.x - obstacle.length / 2.0;
      const double max_x = obstacle.position.x + obstacle.length / 2.0;
      const double min_y = obstacle.position.y - obstacle.width / 2.0;
      const double max_y = obstacle.position.y + obstacle.width / 2.0;
      double hit = 0.0;
      if (ray_aabb(dx, dy, min_x, min_y, max_x, max_y, &hit) &&
        hit >= kScanRangeMin && hit < best)
      {
        best = hit;
      }
    }
    scan.ranges[static_cast<std::size_t>(i)] = static_cast<float>(best);
  }
  return scan;
}

#endif  // MINI_SENTRY_CPP_SCENE_HPP_
