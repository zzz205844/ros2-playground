# ROS 2 学习路线（自动驾驶方向）

制定于 2026-11-28。方向偏自动驾驶，不偏机器人。

## 目标与节奏

- **投入**：每周 8～10 小时，共 **8～10 周**，从零到「基本熟悉」。
- **基本熟悉的标准**：
  - 能自己建工作空间、写节点、定义消息；
  - 能用启动文件（launch）把三四个模块一次拉起来；
  - 能录下数据再回放；
  - 读得懂别人仓库里的包是怎么拼起来的；
  - 能亲手搭一个缩小版的「感知往下传、控制往下发」流水线。

## 本机环境（2026-11-28 实测）

| 项目 | 状态 |
|---|---|
| 系统 | Ubuntu 24.04.5 LTS（Long Term Support，长期支持），跑在 VMware 虚拟机里，不是 WSL2（Windows Subsystem for Linux，适用于 Linux 的 Windows 子系统） |
| CPU / 内存 / 磁盘 | 4 核 / 约 23 GiB / 根分区剩约 92 GiB |
| 显卡 | VMware SVGA，**没有 NVIDIA GPU**（Graphics Processing Unit，图形处理器） |
| 桌面 | GNOME，Wayland 会话 |
| 已有工具 | Python 3.12、Git 2.43、g++ 13 |
| 还缺 | ROS 2、cmake、colcon、numpy、PyYAML（装 ROS 时会一并装上） |
| apt 源 | 阿里云镜像，已包含 `noble-updates` 和 `noble-backports` |
| 语言环境 | `zh_CN.UTF-8`，是 UTF-8 即可，不必改成英文 |

**这台机器能干什么**：学 ROS 2 通信、自己搭小流水线，完全够用。

**这台机器干不了什么**：从源码编译 Autoware、跑带神经网络的感知。Autoware 官方建议约 8 核 CPU，而且感知要 GPU。那是下一门课的事，届时用官方 Docker 预构建镜像，不要在这台虚机里从源码硬编。

## 发行版：钉死 Jazzy

Ubuntu 版本和 ROS 2 发行版是绑定的：

| 系统 | ROS 2 发行版 | 维护期 | 和 Autoware 的关系 |
|---|---|---|---|
| **Ubuntu 24.04（本机）** | **Jazzy Jalisco** | 到 2029 年 5 月 | Autoware 2.0.0 正式支持 |
| Ubuntu 26.04 | Lyrical Luth | 到 2031 年 5 月 | Autoware 迁移中，完整支持最晚 2027 年 1 月 |

- 装 `ros-jazzy-desktop`，文档看 <https://docs.ros.org/en/jazzy/>，右上角确认是 Jazzy。
- **不要**为了 Lyrical 升级到 26.04；Lyrical 在 24.04 上是第三档支持，要从源码编，不适合新手。
- **不要**碰 Kilted（非 LTS，已停更）。
- 中文教程只当加速器，版本对不上时听官方。
- 将来概念原样迁到 Lyrical，不用重学。

## 总体时间表

| 阶段 | 内容 | 时长 |
|---|---|---|
| 第 0 段 | 补地基 | 2～3 天（终端不熟就 1 周） |
| 第 1 段 | 装上，看见一张图 | 3～5 天 |
| 第 2 段 | 亲手写通信 | 约 2 周 |
| 第 3 段 | 变成一个小工程 | 约 1 周 |
| 第 4 段 | TF、URDF、rosbag 与仿真时钟 | 2～2.5 周 |
| 第 5 段 | 迷你值守车验收 | 1～2 周 |

第 0 段省下来的时间，留给第 4 段的 TF 和带时钟的录包，这两块在自动驾驶里最容易绊人。

---

## 第 0 段：补地基（2～3 天）

你已经在 Linux 桌面里了，不必再空练一周。只补缺口：

- [ ] Linux：目录、权限、环境变量（`PATH`、`source` 和直接执行的区别）、apt、进程查看（`ps`、`top`、`kill`）。
- [ ] Python：能写函数、类，把数据装进字典再发出去；类型注解懂个大概。
- [ ] Git：克隆、提交、看差异。
- [ ] 记住 **PEP 668（Python Enhancement Proposal 668，Python 增强提案第 668 号）**：Ubuntu 24.04 不许对系统 Python 随便 `pip install`。缺库就用 `apt install python3-xxx`，或写进功能包依赖。

暂时不碰：

- C++：先放着。通信模型用 Python 立起来更快，热路径以后再移植。
- DDS（Data Distribution Service，数据分发服务）规范：一本都不读，用到 QoS 时再认识皮毛。

## 第 1 段：装上，看见一张图（3～5 天）

### 安装清单

照官方 Jazzy 的 Ubuntu deb 安装页做：<https://docs.ros.org/en/jazzy/Installation/Ubuntu-Install-Debs.html>

- [ ] 按官方页面添加 ROS 2 apt 源（可换清华或中科大的 ros2 镜像加速）。
- [ ] `sudo apt update && sudo apt install ros-dev-tools`
- [ ] `sudo apt install ros-jazzy-desktop`
- [ ] 若 `ros2 pkg list | grep turtlesim` 没有结果，再执行 `sudo apt install ros-jazzy-turtlesim`。
- [ ] `sudo rosdep init && rosdep update`
- [ ] 把 `source /opt/ros/jazzy/setup.bash` 写进 `~/.bashrc`，新开终端执行 `echo $ROS_DISTRO`，应输出 `jazzy`。

### 虚拟机的两个坑

- [ ] VMware 设置里打开 **3D 图形加速**。
- [ ] RViz2（ROS Visualization 2，ROS 可视化工具第二版）若在 Wayland 下黑屏或一碰就崩，在当前终端先执行：

  ```bash
  export QT_QPA_PLATFORM=xcb
  ```

  好用的话再考虑写进 `~/.bashrc`。

### 只做三件事

- [ ] 跑官方 talker / listener：一个节点发，一个节点收。

  ```bash
  ros2 run demo_nodes_cpp talker
  ros2 run demo_nodes_py listener
  ```

- [ ] 打开 `rqt_graph`，看见两个节点和中间那条话题。
- [ ] 玩 turtlesim：键盘节点发布速度，海龟节点订阅并动起来。

  ```bash
  ros2 run turtlesim turtlesim_node
  ros2 run turtlesim turtle_teleop_key
  ```

### 先熟这几个 CLI（Command Line Interface，命令行界面）命令

- [ ] `ros2 node list`
- [ ] `ros2 topic list`
- [ ] `ros2 topic echo <话题>`
- [ ] `ros2 topic hz <话题>`
- [ ] 加分：`ros2 topic info -v <话题>`、`ros2 interface show <消息类型>`

### 本段验收

- [ ] 能指着 `rqt_graph` 说清楚：**节点是进程里的模块，话题是它们之间的数据流。**
- [ ] 能说出海龟例子里控制指令的消息类型（`geometry_msgs/msg/Twist`）。自动驾驶里控制指令也是这一类速度消息。

## 第 2 段：亲手写通信（约 2 周）

用 Python 建自己的功能包（`ament_python`），按顺序写，写完一个再下一个。

### 2.1 先用标准消息

自动驾驶天天见到这些消息，先摸熟它们，再发明自己的。

- [ ] 用 `ros2 interface show` 看过这些消息的字段：
  - `std_msgs/msg/Header`：时间戳 `stamp` 和坐标系 `frame_id`
  - `geometry_msgs/msg/Twist`、`geometry_msgs/msg/PoseStamped`：速度与位姿
  - `sensor_msgs/msg/LaserScan`、`sensor_msgs/msg/PointCloud2`：雷达
  - `nav_msgs/msg/Odometry`、`nav_msgs/msg/Path`：里程计与路径
- [ ] **话题**：写一个假雷达，10 Hz 发 `LaserScan`；另一个节点订阅，打印最近障碍物的距离。
  - 熟悉定时器、日志（`get_logger().info`）、在 `header.stamp` 里填当前时间、`frame_id` 填 `laser`。

### 2.2 自定义消息

- [ ] 单独建一个接口包（`ament_cmake` 类型，例如 `playground_interfaces`），定义 `.msg`，比如 `Obstacle`（距离、方位、类别）和 `ObstacleArray`（带 `Header` 的数组）。
- [ ] 生成接口，确认 `ros2 interface show playground_interfaces/msg/Obstacle` 能看到。
- [ ] 加一个节点：订阅假雷达，输出 `ObstacleArray`。

### 2.3 服务

- [ ] 写一个「问一句、答一句」的接口：给定目标点，返回算好的距离。认识 `.srv`。
- [ ] 用 `ros2 service call` 从命令行调一次。

### 2.4 动作

- [ ] 写一件要持续一会儿的事，比如「走到目标」：持续反馈进度，还能中途取消。认识 `.action`。
- [ ] 说得出为什么这种任务用话题和服务都别扭。

### 2.5 参数

- [ ] 把速度上限、话题名做成参数。
- [ ] 用 YAML 文件在启动时注入参数。
- [ ] 运行中用 `ros2 param set` 改一个，看节点反应（加分：写参数回调）。

### 2.6 QoS（Quality of Service，服务质量）实验（一个下午）

- [ ] 同一条话题：发布端用「尽力送达（`BEST_EFFORT`）+ 只留最新一条（`KEEP_LAST`，深度 1）」，订阅端故意要「可靠传输（`RELIABLE`）」，观察收不到数据。
- [ ] 用 `ros2 topic info -v` 看两端的 QoS，说清楚为什么对不上。
- [ ] 改成两边一致，恢复正常。
- [ ] 记住：**传感器流要新的、可以丢旧的；控制指令要可靠。** 这就是车上的默认口味。

## 第 3 段：变成一个小工程（约 1 周）

单文件节点能跑，还不算会用。这一周练熟工程骨架：

- [ ] 工作空间结构（`src/`、`build/`、`install/`、`log/`），`package.xml` 里的依赖写法。
- [ ] 用 `colcon build` 编译（Python 包可用 `--symlink-install`），用 `rosdep install --from-paths src --ignore-src -y` 补依赖。
- [ ] 用 Python 写 launch 文件，一次拉起多个节点。
- [ ] **重映射**：同一个节点换话题名。
- [ ] **命名空间**：两套相同节点互不打架。
- [ ] 三个终端的肌肉记忆：一个编译，一个 launch，一个 `echo` / `hz` 盯数据。
- [ ] 改完代码记得重新编译，并 `source install/setup.bash`。

卡住时先查「当前 shell 看见的是哪一层环境」：

```bash
echo $AMENT_PREFIX_PATH
ros2 pkg prefix <你的包名>
```

## 第 4 段：TF、URDF、rosbag 与仿真时钟（2～2.5 周）

### 4.1 TF（Transform，坐标变换）：按车来挂

自动驾驶里几乎总是这棵树：

```text
map → odom → base_link → laser
```

- [ ] 用静态变换发布 `base_link → laser`（雷达装在车体哪里）。
- [ ] 写一个很假的里程计节点，动态发布 `odom → base_link`，让车动起来。
- [ ] `map → odom` 先用静态单位变换顶上。
- [ ] 写一个节点去查询：「雷达看到的这一点，在 `base_link` 下在哪？在 `odom` 下在哪？」
- [ ] 用 `ros2 run tf2_ros tf2_echo base_link laser` 对一下数。
- [ ] 用 `ros2 run tf2_tools view_frames` 导出树形图。
- [ ] RViz2 里把 Fixed Frame 设成 `odom` 或 `map`，看见各坐标轴正确地动。

### 4.2 URDF（Unified Robot Description Format，统一机器人描述格式）

- [ ] 写一个只有车体和雷达的模型，用 `robot_state_publisher` 发出去，在 RViz2 里显示。
- [ ] 不上关节传动、不上物理引擎。

### 4.3 rosbag：采下来、再放回去

- [ ] 把第 2 段的话题录下来：`ros2 bag record ...`
- [ ] 会看 `ros2 bag info`。
- [ ] 停掉发布节点，只回放，订阅节点照样能跑。

### 4.4 仿真时钟（自动驾驶必备）

- [ ] 回放时发布 `/clock`：`ros2 bag play <包> --clock`
- [ ] 订阅节点用 `use_sim_time:=true` 启动。
- [ ] 确认回放时节点里的「当前时间」跟着袋子走，而不是跟着墙上的钟走。
- [ ] 说得出：不开仿真时钟时，TF 查询和时间戳比较会出什么错。

### 4.5 收成一条小流水线

- [ ] 假雷达发扫描 → 处理节点出障碍物 → 控制节点发速度 → 海龟或 RViz2 里的标记动起来。
- [ ] 一条 launch 拉起全部。
- [ ] 录一包，带仿真时钟回放，画面还在。

## 第 5 段：迷你值守车验收（1～2 周）

四个节点：

| 节点 | 职责 |
|---|---|
| 传感器 | 10 Hz 发布自定义的障碍物数组 |
| 过滤 | 丢掉太远的，重新发布 |
| 规划 | 订阅障碍物，发布速度指令 |
| 执行 | 订阅速度，在 RViz2 里用 `visualization_msgs/Marker` 画车和轨迹（海龟留作玩具，可选） |

交付物：

- [ ] 四个节点全部跑通。
- [ ] 一份带参数的 launch（YAML 注入）。
- [ ] 一次完整的录包与回放（带 `--clock` 和 `use_sim_time`）。
- [ ] 执行节点的标记画在正确的坐标系里，TF 树完整。
- [ ] 把其中一个发布节点从 Python 改写成 C++（`rclcpp`）：创建节点、发布、进执行器循环（`rclcpp::spin`）。体会「同一套概念，两套 API（Application Programming Interface，应用程序接口）」。

### 最终验收：能独立讲清这些

- [ ] 节点、话题、服务、动作、参数、TF、QoS 各管什么。
- [ ] 仿真时钟解决什么问题。
- [ ] 别人丢来一个功能包，能从 `package.xml`、launch 和节点入口摸清数据从哪进、从哪出。

---

## 只需要「认脸」的东西（知道名字和解决什么问题，不自己实现）

- **生命周期节点**（Lifecycle Node）：配置 → 激活 → 停用 → 关闭的状态机。Nav2 和不少驱动在用；能在 launch 里认出来、用 `ros2 lifecycle` 切一次状态就够。
- **组件节点**（Composable Node）：把多个节点装进同一个进程容器，减少拷贝。Autoware 的 launch 里大量出现 `ComposableNodeContainer`，读别人的 launch 时要认得。
- **执行器调度**：单线程、多线程执行器，回调组。
- **进程内零拷贝**：同进程节点之间直接传指针。
- **RMW（ROS Middleware Interface，ROS 中间件接口）**：下面可以换不同的 DDS 实现。Jazzy 默认 Fast DDS；Autoware 常用 Cyclone DDS（`RMW_IMPLEMENTATION=rmw_cyclonedds_cpp`）。现在用默认的就好。

## 先别碰的（下一门课）

- Navigation2：室内移动机器人的导航栈，离自动驾驶方向更远。
- MoveIt：机械臂。
- 完整 Gazebo 物理仿真。
- 从源码编译 Autoware：这台 4 核、无 GPU 的虚机不适合。以后用官方 Jazzy Docker 镜像（如 `ghcr.io/autowarefoundation/autoware` 系列）。

## 参考资料

- ROS 2 Jazzy 官方文档：<https://docs.ros.org/en/jazzy/>
- Jazzy 安装（Ubuntu deb）：<https://docs.ros.org/en/jazzy/Installation/Ubuntu-Install-Debs.html>
- Jazzy 官方教程：<https://docs.ros.org/en/jazzy/Tutorials.html>
- Autoware 文档：<https://autowarefoundation.github.io/autoware-documentation/main/>
- Autoware 的 ROS 2 发行版过渡时间表：<https://github.com/autowarefoundation/autoware-documentation/blob/main/docs/home/roadmap/timelines/ros-2-distributions.md>

## 进度记录

| 日期 | 阶段 | 完成内容 / 卡住的地方 |
|---|---|---|
|  |  |  |
