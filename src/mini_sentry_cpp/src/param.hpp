#ifndef MINI_SENTRY_CPP_PARAM_HPP_
#define MINI_SENTRY_CPP_PARAM_HPP_

#include <string>

#include "rcl_interfaces/msg/floating_point_range.hpp"
#include "rcl_interfaces/msg/integer_range.hpp"
#include "rcl_interfaces/msg/parameter_descriptor.hpp"

inline rcl_interfaces::msg::ParameterDescriptor float_descriptor(
  const std::string & description, double from, double to, bool read_only = false)
{
  rcl_interfaces::msg::ParameterDescriptor descriptor;
  descriptor.description = description;
  descriptor.read_only = read_only;
  rcl_interfaces::msg::FloatingPointRange range;
  range.from_value = from;
  range.to_value = to;
  descriptor.floating_point_range.push_back(range);
  return descriptor;
}

inline rcl_interfaces::msg::ParameterDescriptor int_descriptor(
  const std::string & description, int64_t from, int64_t to, bool read_only = false)
{
  rcl_interfaces::msg::ParameterDescriptor descriptor;
  descriptor.description = description;
  descriptor.read_only = read_only;
  rcl_interfaces::msg::IntegerRange range;
  range.from_value = from;
  range.to_value = to;
  range.step = 1;
  descriptor.integer_range.push_back(range);
  return descriptor;
}

inline rcl_interfaces::msg::ParameterDescriptor string_descriptor(
  const std::string & description, bool read_only = false)
{
  rcl_interfaces::msg::ParameterDescriptor descriptor;
  descriptor.description = description;
  descriptor.read_only = read_only;
  return descriptor;
}

#endif  // MINI_SENTRY_CPP_PARAM_HPP_
