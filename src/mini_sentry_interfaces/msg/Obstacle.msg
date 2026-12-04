uint8 CLASS_UNKNOWN=0
uint8 CLASS_PEDESTRIAN=1
uint8 CLASS_VEHICLE=2

uint32 id                     # 同一个物体在相邻帧里保持不变
uint8 classification          # CLASS_* 之一
geometry_msgs/Point position  # 外接框底面中心，在所属数组 header.frame_id 里，z 为 0 [m]
float64 length                # 沿 x 方向的尺寸 [m]
float64 width                 # 沿 y 方向的尺寸 [m]
float64 height                # [m]
