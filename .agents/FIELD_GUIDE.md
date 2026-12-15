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

## FG-003 · 2026-12-15 · 鱼眼通道人数检测

适用于固定机位下使用原图通道多边形统计人体检测框的场景。

- 校准通道多边形时沿实际通道边界取点，排除入口等候区和相邻通道。顶点使用归一化的原图坐标，与检测框比较前按当前帧尺寸转换为像素坐标。
- 复用 `box_polygon_test` 的中心点判断，以返回值大于等于 0 表示计入通道。配置加载时先校验顶点数量、坐标范围和面积，避免无效区域进入几何判断。
- 遇到漏报先叠加区域和检测框，核对实际有几个独立的人体框及其中心位置。样例中曾出现两人紧贴只检出一个框的情况，扩大区域无法补回未检出的人体框。

依据：[计数实现](../main.cpp)、[几何函数](../src/utils/point_polygon_test.hpp)、[实测记录 REV-001](REVIEW.md)。

## FG-004 · 2026-12-15 · Track ID 组合的去重验证

- 用同一组可见人员、短暂丢失、同一组重新出现的帧序列检查去重，同时核对恢复后的 ID 是否实际相同。再加入长于 `max_time_lost` 的间隔，确认新 ID 可以触发新告警。
- ByteTrack 只输出已确认的轨迹。排查检测模式已报警、跟踪模式未报警的片段时，检查区域内的人员检测框是否都已通过跟踪分数门槛和轨迹确认。

依据：[ByteTrack 输出](../src/ByteTrack/BYTETracker.cpp)、[实测记录 REV-002](REVIEW.md)。
