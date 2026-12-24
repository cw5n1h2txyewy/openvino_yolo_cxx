# 项目经验

## FG-001 · 2026-12-15 · 图像坐标与有向线段

适用于 `src/utils/` 的几何函数和视频过线判断，与平台无关。

- `calc_segment_angle` 输入图像坐标和有序端点，返回 `[0, 360)` 度。`OpenCV` 模式在画面上顺时针为正，`Math` 模式在画面上逆时针为正。`calc_rotated_point` 采用同样的角度约定，返回图像坐标。
- `calc_perpendicular_line` 的 `Left` 和 `Right` 按原坐标的叉积符号定义。对从左向右的线段，正长度的 `Left` 垂线在画面上朝下，`Right` 朝上。修改时用反向端点和退化线段核对方向与返回值。
- CLI 的 `--line-detection` 过线计数用轨迹历史首尾两个框中心连成有向线段，再用 `CoordSystem::Math` 的角度判定进出。修改相交或角度逻辑时用两个方向各穿越一次，核对计数与方向。

依据：[cv_math.hpp](../src/utils/cv_math.hpp)、[cv_math.cpp](../src/utils/cv_math.cpp)、[main.cpp](../main.cpp)。

## FG-002 · 2026-12-15 · 多边形边界与面积口径

适用于 OpenCV 多边形筛选和重叠计算，与平台无关。

- 筛选根据 `FilterLocation` 选出的框上采样点判定，默认取中心。采样点恰在边界上时，保留内部和保留外部两种模式都会命中。顶点不足三个时，筛选保留全部输入框。
- `calc_polygons_iou` 用栅格化掩码的像素数计算交集及分母。IoU 的分母是并集像素数，IoA 的分母是第二个多边形的像素数。验证 IoA 时使用大小不同的多边形，并检查交换参数后的值。

依据：[point_polygon_test.hpp](../src/utils/point_polygon_test.hpp)、[point_polygon_test.cpp](../src/utils/point_polygon_test.cpp)。

## FG-003 · 2026-12-15 · 鱼眼通道人数检测

适用于固定机位下使用原图通道多边形统计人体检测框的场景。配置了自定义定位点时一并参考 FG-006。

- 校准通道多边形时沿实际通道边界取点，排除入口等候区和相邻通道。顶点使用归一化的原图坐标，与检测框比较前按当前帧尺寸转换为像素坐标。
- 首版复用 `box_polygon_test` 的中心点判断，以返回值大于等于 0 表示计入通道。配置加载时先校验顶点数量、坐标范围和面积，避免无效区域进入几何判断。
- 遇到漏报先叠加区域和检测框，核对实际有几个独立的人体框及其中心位置。样例中曾出现两人紧贴只检出一个框的情况，扩大区域无法补回未检出的人体框。

依据：[计数实现](../src/tailgating/roi_occupancy.cpp)、[几何函数](../src/utils/point_polygon_test.hpp)、[实测记录 REV-001](REVIEW.md)。

## FG-004 · 2026-12-15 · Track ID 组合的去重验证

- 用同一组可见人员、短暂丢失、同一组重新出现的帧序列检查去重，同时核对恢复后的 ID 是否实际相同。再加入长于 `max_time_lost` 的间隔，确认新 ID 可以触发新告警。
- ByteTrack 只输出已确认的轨迹。排查检测模式已报警、跟踪模式未报警的片段时，检查区域内的人员检测框是否都已通过跟踪分数门槛和轨迹确认。

依据：[ByteTrack 输出](../src/ByteTrack/BYTETracker.cpp)、[实测记录 REV-002](REVIEW.md)。

## FG-005 · 2026-12-16 · 排查通行事件与取帧间隔

- `passage_timing` 使用同一 Track ID 前后两次有效观测。L1、L2、L3 需要正向穿越有限线段，交点须在 `tracking_roi` 内或边界上。首帧已在区内的轨迹仍可在后续过线时产生相应事件。`roi_enter` 是从任意边由外到内的事件，`roi_exit` 是沿通行方向穿出指定边的事件。排查时分别核对穿越方向、有限线段交点和 ROI 边。
- `trajectory.max_sample_gap` 比较同一 Track ID 两次观测的单调取帧时间。间隔严格大于阈值时以当前观测重新起步，空档内的事件无法补记。此前已记录的事件仍可在 `history_duration` 内匹配。区内人数仍按当前帧更新。离线复现时间差时保留帧号和取帧时间，文件帧率仅供定位画面。
- 排查 `passage_overlap` 时检查参考事件是否齐全。启用前人 L3、后人 L2 且阈值为 0 的规则时，负时间差命中该规则，最终是否产生候选取决于 `any`／`all` 的配置。

依据见[事件采样与配对](../src/tailgating/passage_timing.cpp)、[通道几何说明](../README.md#通行事件时间差)和[验证 REV-003、REV-004](REVIEW.md)。

## FG-006 · 2026-12-16 · 用同一画面对比人体框定位点

- 调整 `anchor` 时固定检测框和通道几何，先用缺省中心复现结果，再对比预设和等价的相对坐标。例如 `top_center` 与 `[0.5, 0.0]` 应得到相同计数。
- 定位点相对于人体框左上角计算，ROI 和参考线相对于原图左上角计算。切换定位点后，一并核对区域边界归属和时间差模式的过线帧。

依据见[定位点说明](../README.md#人体框定位点)、[定位点换算](../src/utils/point_polygon_test.cpp)和[验证 REV-005](REVIEW.md)。

## FG-007 · 2026-12-17 · 多区域回归用例

- 用相邻区域各过线一人，检查时间差区域间的历史隔离。用两个重叠测试区域处理同一组 Track ID，核对两区应各自输出一次告警并在本区去重。
- 检查混合模式的右上角状态时，覆盖零候选、候选命中和恢复三种画面，确认各区状态行的位置固定，人数与本帧区内 ID 对应。时间差区域的 `Candidates` 只统计本帧新命中，检查跨帧记录时以候选日志为准。

依据见[区域状态行](../src/tailgating/region_detectors.cpp)、[时间差结果和绘图](../src/tailgating/passage_timing.cpp)和[验证 REV-006](REVIEW.md)。

## FG-008 · 2026-12-17 · 验证 C++17 兼容性与事件边界

- 用 `cmake --preset x64-release -B out/build/x64-release-cxx17 -DCMAKE_CXX_STANDARD=17` 生成独立构建目录，核对编译命令实际带有 `-std:c++17`。遇到本机 MSVC 自检报 `C1902` 时，追加 `-DCMAKE_TRY_COMPILE_CONFIGURATION=Release`。
- 替换过线插值或历史清理时，覆盖交点在轨迹起点、观测间隔等于或大于 `trajectory.max_sample_gap`、会话过期及过期后新会话可配对。检查混合配置下非跟踪模式仍逐区跳过时间差检测。

依据见[兼容构建说明](../README.md#构建)、[采样和清理逻辑](../src/tailgating/passage_timing.cpp)和[验证 REV-007](REVIEW.md)。

## FG-009 · 2026-12-17 · 共用绘制标签与像素换算

- 区域、参考线等几何旁的标签用 `detect_utils::draw_geometry_label`。右上角逐区状态用 `detect_utils::draw_top_right_label`，传入行偏移，长标签按可用宽度缩放。
- `normalized_to_pixel` 将归一化坐标 1 映射到最后一个像素，并按输入点的精度计算。区域人数方法传入 `Point2f`，通行时间差的几何绘制沿用 `Point2d`。重构坐标换算时用接近半像素的点核对取整。
- 绘制回归可逐像素比较正常与告警画面，再单独检查画面边缘的标签。几何标签统一使用画面边距，贴边 ROI 名称可能随边距调整位置。

依据见[绘制接口](../src/utils/image_drawing.hpp)、[坐标换算](../src/utils/cv_math.hpp)和[验证 REV-008](REVIEW.md)。

## FG-010 · 2026-12-18 · 参数 const 与声明、实现一致性

- 按值传入且随后用 `std::move` 转移到成员中的配置对象、容器等保留非 const 值参数。只读的小型值参数可同时在头文件声明和实现定义中添加顶层 const。
- 修改默认参数前检查连续帧、重载解析和已有调用。通行时间差必须显式接收单调递增的时间戳；区域人数配置对象构造函数要求区域标识参数，保持空 ROI 列表构造的兼容性。

依据见[人数检测接口](../src/tailgating/roi_occupancy.hpp)、[时间差接口](../src/tailgating/passage_timing.hpp)及[验证 REV-017](REVIEW.md)。

## FG-011 · 2026-12-18 · 验证非递归媒体批处理

- 可在忽略的构建目录准备同名不同扩展名的图片、两段视频、异类媒体、文本和含媒体的子目录。三个 CLI 模式检查处理计数、输出命名、视频帧数及尾随告警。
- 跟踪器和尾随区域检测器在每个视频中重新构造，ByteTrack 的静态 ID 计数仍可能跨视频递增。验证每段视频的帧号和告警独立计算。
- 对批处理增加损坏文件和空目录的回归检查；当输入为当前工作目录时，比较原始媒体哈希，确认结果不会覆盖待处理源文件。

依据见 [main.cpp](../main.cpp) 和 [REV-018](REVIEW.md)。

## FG-012 · 2026-12-18 · 时间差告警状态与事件查询

- 两种算法可通过同一 `is_alarm_active()` 查询当前告警，通过 `is_new_alarm()` 上报新事件。持续期间 `candidates` 允许为空。
- 验证时间差持续状态时，应区分当前区内轨迹和暂时丢失的涉事轨迹。超过 `max_sample_gap` 的观察清理后才能解除丢失轨迹的告警；不能使用 `history_duration` 作为持续告警时长。
- 对出区才命中的规则，候选帧即使无人仍应显示告警。重新进入的旧 Track ID 需重新命中对应会话才有持续状态。

依据见 [时间差接口](../src/tailgating/passage_timing.hpp) 与 [REV-019](REVIEW.md)。

## FG-013 · 2026-12-18 · 区域开关的解析与验证

- `read_region_configs` 在校验区域对象和布尔开关后、读取方法之前过滤禁用区域；用无效或缺失的方法参数验证禁用分支确实跳过解析。
- 测试区域独立启用时，检查区域结果映射、画面像素和输出后缀，确认禁用方法不会影响 CLI 模式选择和绘制。直接通过 `tailgating_regions.at(id)` 构造前须确保该区域已启用。

依据见 [区域配置解析](../src/tailgating/region_config.cpp) 和 [REV-021](REVIEW.md)。

## FG-014 · 2026-12-23 · 核对 OpenVINO 与 RKNN 公共源码

- 将 OpenVINO 根目录 main.cpp 对照 RKNN cpp/main.cpp，将 src 中除 yolo/ 外的文件映射到 RKNN cpp 同名相对路径，逐文件比较 SHA-256。公共源码修改后同时同步两仓库。
- 平台适配集中于各自 yolo/demo_backend.hpp；GUI 由共用 utils/demo_display.hpp 和 RKNN 构建宏控制。实际推理库、RKNN 图像缓冲区、硬件编解码及模型路径按平台维护。
- RKNN 使用经过板端验证的 models/rv1126b/metadata-railway-station-tailgating.json，安装后位于 models/metadata-railway-station-tailgating.json，原始配置的绝对模型路径及 person 单类映射保留。

## FG-015 · 2026-12-23 · 公共源码双向同步脚本

- 在 OpenVINO 根目录执行 `uv run scripts/sync_shared.py check`，逐字节比较两个项目的公共 C/C++ 源码。默认 RKNN 仓库为同级目录，可用 `--openvino-dir` 和 `--rknn-dir` 指定路径。
- 先以 `sync --from openvino --dry-run` 或 `sync --from rknn --dry-run` 预览，再按明确的源项目同步。目标项目独有文件默认保留，显式 `--delete` 才删除普通公共文件。
- 脚本映射两个入口 main.cpp 及公共源码目录，排除 yolo 平台实现、CMake、模型及媒体资源。新增参加编译的实现文件仍需检查两个 CMake 源文件列表。

依据见[同步脚本](../scripts/sync_shared.py)和[验证 REV-025](REVIEW.md)。

## FG-016 · 2026-12-23 · 验证模型释放及重载

- 模拟 RKNN SDK 的 context 和 tensor memory 分配计数、malloc/free 配对，以及 query、转换、输出和绑定失败，可在无硬件环境检查部分初始化和异常路径是否回收资源。四种后端需分别编译，zero_copy 与 RV1106 的数组容量不同于普通版的输出接口。
- 同进程使用实际模型反复推理、显式释放两次、重新初始化、直接重载、故意加载不存在的模型并恢复，核对推理结果和调用返回值。OpenVINO 需核对失败重载后旧模型仍可推理。
- 配置或输入流变更后的跟踪器及尾随检测器状态通过析构后重建清空。引用的日志流由调用方持有。

依据见 [REV-026](REVIEW.md)。

## FG-017 · 2026-12-24 · 类成员命名重构验证

- STrack 字段与 Global::YoloDetectBox、ByteTrack::Object 同名时按类型及引用语境修改，避免修改配置和数据结构字段。BYTETracker 的参数及局部轨迹列表可保留原名，由成员后缀区分。
- 从修改前提交提取源码，在同一编译设置下对固定输入重放轨迹，比较活跃、丢失、删除状态、ID、检测框、卡尔曼均值协方差和分数。尾随时间差测试使用固定时间戳。
- 旧构建目录中的临时测试夹具可能基于历史接口或旧画面行为。先在修改前源码复现断言，再依据当前接口更新夹具，运行同一场景对照两版结果。

依据见 [REV-027](REVIEW.md)。
