# 项目经验

## FG-001 · 2026-12-15 · 图像坐标与有向线段

适用于 `src/utils/` 的几何函数和视频过线判断，与平台无关。

- `calc_segment_angle` 输入图像坐标和有序端点，返回 `[0, 360)` 度。`OpenCV` 模式在画面上顺时针为正，`Math` 模式在画面上逆时针为正。`calc_rotated_point` 采用同样的角度约定，返回图像坐标。
- `calc_perpendicular_line` 的 `Left` 和 `Right` 按原坐标的叉积符号定义。对从左向右的线段，正长度的 `Left` 垂线在画面上朝下，`Right` 朝上。修改时用反向端点和退化线段核对方向与返回值。
- 过线计数用轨迹历史首尾两个框中心连成有向线段，再用 `CoordSystem::Math` 的角度判定进出。修改相交或角度逻辑时用两个方向各穿越一次，核对计数与方向。

依据：[cv_math.hpp](../src/utils/cv_math.hpp)、[cv_math.cpp](../src/utils/cv_math.cpp)、[main.cpp](../main.cpp)。

## FG-002 · 2026-12-15 · 多边形边界与面积口径

适用于 OpenCV 多边形筛选和重叠计算，与平台无关。

- 筛选根据 `FilterLocation` 选出的框上采样点判定，默认取中心。采样点恰在边界上时，保留内部和保留外部两种模式都会命中。顶点不足三个时，筛选保留全部输入框。
- `calc_polygons_iou` 用栅格化掩码的像素数计算交集及分母。IoU 的分母是并集像素数，IoA 的分母是第二个多边形的像素数。验证 IoA 时使用大小不同的多边形，并检查交换参数后的值。

依据：[point_polygon_test.hpp](../src/utils/point_polygon_test.hpp)、[point_polygon_test.cpp](../src/utils/point_polygon_test.cpp)。
