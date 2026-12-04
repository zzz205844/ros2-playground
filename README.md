# ros2-playground

Ubuntu 24.04 上的 ROS 2 Jazzy 练习工作空间。方向偏自动驾驶通信与流水线，不偏机械臂。

当前主体是 **mini_sentry**（迷你值守车）：假雷达发出 `sensor_msgs/LaserScan`，经检测、距离过滤、走廊规划，再把 `geometry_msgs/Twist` 交给车辆节点，在 RViz2 里看 URDF 车和 TF 树。

## 环境

- Ubuntu 24.04
- ROS 2 Jazzy
- 工作空间根目录执行 `colcon build`

## 包

| 包 | 类型 | 作用 |
|---|---|---|
| `mini_sentry_interfaces` | ament_cmake | `Obstacle` / `ObstacleArray` |
| `mini_sentry_cpp` | ament_cmake | 五个 C++ 生命周期节点：sensor、detector、obstacle_filter、planner、vehicle |
| `mini_sentry` | ament_python | launch、参数、URDF、RViz 配置、录包与回放 |

TF 树：`map` → `odom` → `base_link` → `radar`。`base_link`→`radar` 写在 `src/mini_sentry/urdf/sentry.urdf`，由 `robot_state_publisher` 发静态 TF。

## 编译

```bash
source /opt/ros/jazzy/setup.bash
cd /path/to/ros2-playground
colcon build --packages-select mini_sentry_interfaces mini_sentry_cpp mini_sentry --symlink-install
source install/setup.bash
```

## 运行

在线整车（默认自动 configure + activate，并打开 RViz2）：

```bash
ros2 launch mini_sentry mini_sentry.launch.py
```

只要节点、不要 RViz：

```bash
ros2 launch mini_sentry mini_sentry.launch.py rviz:=false
```

录包（输出目录不能已存在）：

```bash
mkdir -p bags
ros2 launch mini_sentry mini_sentry.launch.py record:=true bag:=bags/run1
```

回放录好的包：

```bash
ros2 launch mini_sentry replay.launch.py bag:=bags/run1
```

只放 `/scan`，现场重跑检测、过滤、规划、执行：

```bash
ros2 launch mini_sentry replay.launch.py bag:=bags/run1 rerun:=true
```

循环、半速：

```bash
ros2 launch mini_sentry replay.launch.py bag:=bags/run1 loop:=true rate:=0.5
```

生命周期节点停在 Unconfigured、用手切：

```bash
ros2 launch mini_sentry mini_sentry.launch.py autostart:=false
```

## 学习计划

见 [ros2-learning-plan.md](ros2-learning-plan.md)。
