# 决策记录

## DEC-001 · 2026-12-15 · 按通道逐帧人数报警

状态：人数阈值继续适用。现行定位点与区域配置见 DEC-006、DEC-007。

- 首版每次运行检测一个闸机通道。每帧统计中心落在通道多边形内或边界上的 `person` 检测框，达到两人立即报警，少于两人即解除。视频记录报警和解除的帧号，帧号从 1 开始。
- 现场口径将进入通道后原路返回的人员计入。因此首版判定只依赖该帧的通道占用，满足短暂同时占用也要报警的要求。
- 配置沿用版本 2 JSON，在 `detect`、`track` 同级增加 `tailgating.roi`。运行 `predict_image` 或 `predict_video` 时通过 `--tailgating` 启用并校验区域。普通模式继续接受没有该字段的模型配置，包括顶层保存检测参数的旧版配置。

依据：[现场访谈](../docs/tailgating-detection/地铁尾随问题3.docx)、[模型配置](../models/metadata.json)、[CLI 实现](../main.cpp)、[配置解析](../src/global_funcs.cpp)。

## DEC-002 · 2026-12-15 · 按完整 Track ID 组合去重

状态：已采纳，扩展 DEC-001 的视频模式。多区域按 DEC-007 分别去重。

- `track_video --tailgating` 用已确认的人体轨迹判断通道占用。排序并去重后的完整 ID 列表是告警键，作用域为本次视频处理。至少两个 ID 时才有告警。
- 例如 `[7, 12]` 报警后，同组 ID 继续停留或重新进入都只保留原告警记录。若出现 `[7, 12, 18]`，记录该组的首次报警帧。画面持续显示每帧的占用状态和当前 Track ID。

依据：[跟踪与告警实现](../main.cpp)、[验证 REV-002](REVIEW.md)。

## DEC-003 · 2026-12-16 · 以参考事件匹配通行会话

状态：会话匹配继续适用。现行方法选择和输出约定见 DEC-007。
- `passage_timing` 在跟踪模式使用。每条规则按后人参考事件的发生时间匹配相邻会话，`all` 等待全部启用规则取得命中证据。
- 时间差命中会记录疑似尾随候选。首版为时间差视频使用独立后缀，单区域示例选择区域人数检测。

依据：[时间差逻辑](../src/tailgating/passage_timing.cpp)、[配置说明](../README.md#通行事件时间差)。

## DEC-004 · 2026-12-16 · 按方法组织尾随配置

状态：superseded。DEC-007 改用按区域组织的配置，本条结构作为旧版读取。
- `tailgating.method` 必填。程序读取和校验 `tailgating` 下与所选方法同名的对象，`roi_occupancy` 使用自己的区域，`passage_timing` 使用自己的几何、轨迹和时间规则。
- 示例模型配置显式选择 `roi_occupancy`。切换方法时只需修改 `tailgating.method`。

依据：[模型配置](../models/metadata.json)、[配置解析](../src/global_funcs.cpp)。

## DEC-005 · 2026-12-16 · 在取帧时采集事件时间戳

`track_video` 的 `passage_timing` 在成功取到帧后、推理前读取单调系统时钟。通行事件和历史窗口按取帧时间计算。离线视频的检测时间差随实际处理速度变化。

依据：[取帧与时间戳](../main.cpp)、[时间差配置](../README.md#通行事件时间差)。

## DEC-006 · 2026-12-16 · 两种尾随方法使用可配置的人体框定位点

状态：已采纳。

- 每个方法可用九个预设或 `[alpha, beta]` 指定框内定位点，省略时使用 `center`。区域人数检测用该点计数，通行时间差用同一点判断进区、过线和出区，便于按机位调整几何判定。
- `box_polygon_test` 增加 `BoxAnchor` 重载。保留 `FilterLocation` 的调用方式、缺省位置和有符号距离结果，原有多边形筛选可继续使用。

依据见提交 `64e549d`、[定位点说明](../README.md#人体框定位点)和[几何接口](../src/utils/point_polygon_test.hpp)。

## DEC-007 · 2026-12-17 · 每个安检区域独立选择方法并维护状态

状态：已采纳，接替 DEC-004 的配置布局。

- 配置以 `tailgating.<区域标识>` 为单位，每区用 `method` 选择同名配置对象。旧版 `tailgating.method` 仍按单区域 `default` 加载，样例使用新结构。
- 每个区域创建一个 `RoiOccupancy` 或 `PassageTiming` 实例。它们共享当前帧的检测框或跟踪框，各自维护告警去重和通行历史，避免相邻区域配对或去重相互影响。
- `track_video` 运行所有区域。图片和普通视频运行人数区域，并列出需跟踪的区域。仅配置时间差区域时要求 `track_video`。两种方法混合输出时，视频后缀为 `--tailgating`。

依据见提交 `328428d`、[区域配置解析](../src/tailgating/region_config.cpp)、[区域检测入口](../src/tailgating/region_detectors.cpp)和[模式说明](../README.md#尾随检测)。

## DEC-008 · 2026-12-17 · 保持尾随代码可用于 C++17 项目

状态：已采纳。

- 生产项目使用 C++17，尾随模块及 demo 入口均采用 C++17 可用的标准库和语法。观测淘汰、过线插值、规则匹配以及配置结构沿用现有行为。
- demo 默认仍用 C++20，可通过 `CMAKE_CXX_STANDARD=17` 在独立目录完整构建和链接，便于移植前验证兼容性。

依据见[构建说明](../README.md#构建)、[时间差实现](../src/tailgating/passage_timing.cpp)和[验证 REV-007](REVIEW.md)。

## DEC-009 · 2026-12-18 · 区域人数检测分别返回当前状态和新告警

状态：已采纳，扩展 DEC-002 的告警接口，并统一两种方法的新告警查询。

- `OccupancyResult::is_new_alarm()` 表示可对外上报的新告警。图片按单次检测，普通视频按进入告警状态的那一帧，跟踪视频按每个区域实例首次出现的完整 Track ID 组合产生新告警。
- 去重状态独立于可选日志流维护。`is_alarm_active()` 继续按当前人数返回占用状态，用于持续显示。
- `PassageTimingResult::is_new_alarm()` 同样用于上报新告警，直接判断本帧首次命中的 `candidates` 是否非空。两种结果类型共享新告警查询接口。

依据见[人数检测接口](../src/tailgating/roi_occupancy.hpp)、[实现](../src/tailgating/roi_occupancy.cpp)和[时间差接口](../src/tailgating/passage_timing.hpp)及[验证 REV-012、REV-014](REVIEW.md)。

## DEC-010 · 2026-12-18 · 两种跟踪检测器统一调用接口

状态：统一接口已采纳。保留三参数时间差公开入口的决定由 DEC-011 superseded。

- 两种检测器均使用配置对象、可选日志流和区域标识创建实例。跟踪入口统一为 `detect_tracked_frame(image_size, track_boxes, frame_number, timestamp_seconds)`，返回可选的本方法结果。绘制统一为 `draw_occupancy(image, result, label_y)`，区域名称由实例持有。
- 区域人数检测保留原 ROI 顶点构造和仅传帧号的调用。通行时间差检测保留仅传时间戳的检测入口。原先在时间差绘制时传入的区域标识迁移到构造函数中。
- 每个实例仍独立维护告警去重。`RegionDetectors` 通过共有方法分发跟踪和绘制，并由对应检测器记录日志。

依据见[人数接口](../src/tailgating/roi_occupancy.hpp)、[时间差接口](../src/tailgating/passage_timing.hpp)、[区域分发](../src/tailgating/region_detectors.cpp)和[验证 REV-015](REVIEW.md)。

## DEC-011 · 2026-12-18 · 通行时间差只公开统一跟踪入口

状态：已采纳，接替 DEC-010 中保留三参数入口的决定。

- `PassageTiming::detect_tracked_frame(image_size, track_boxes, frame_number, timestamp_seconds)` 是唯一公开的跟踪入口，统一处理启用判断、候选日志和可选结果。
- 时间差计算由私有 `process_tracked_frame` 执行。使用原三参数公开入口的代码需补充帧号，并检查 `std::optional` 结果。

依据见[时间差检测接口](../src/tailgating/passage_timing.hpp)和[验证 REV-016](REVIEW.md)。

## DEC-012 · 2026-12-18 · 命令行文件夹作为非递归媒体输入

状态：已采纳。

- 三种媒体处理模式共享 `run_mode` 的配置读取和单文件分发。目录模式先收集匹配的普通文件，忽略扩展名大小写，按路径排序逐个运行，每个视频建立自己的跟踪器及尾随检测器。
- 批量文件名保留原扩展名，避免同名异格式覆盖结果。输入目录与工作目录相同时，将批量结果写入 `batch-output` 子目录，避免覆盖本轮输入。单文件保持原输出命名。
- 单项失败继续处理其余文件，最后任一失败或无匹配文件时退出非零。筛选演示仍只接受单张图片。

依据见 [main.cpp](../main.cpp) 和 [README 文件夹批量处理](../README.md#文件夹批量处理)。

## DEC-013 · 2026-12-18 · 区分时间差新告警和持续告警

状态：已采纳，扩展 DEC-009 的统一告警查询接口。

- 时间差规则首次命中时，将候选涉及且仍关联本次会话的区内观察标记为告警。只要有涉事轨迹未离区且未超过 `max_sample_gap`，就持续告警；明确离区或观察超时清除标志。
- `PassageTimingResult::is_alarm_active()` 在有新候选或存在持续告警人员时返回 true，`active_alarm_track_ids` 提供按 ID 排序的持续告警人员。两人都离区才命中的候选在首次命中帧也显示告警。
- 复用 Observation 的生命周期而非历史会话保留时长。保持 `is_new_alarm()`、候选内容、一次性上报和会话对去重语义。区域轮廓和标签按持续告警状态绘制。

依据见 [时间差接口](../src/tailgating/passage_timing.hpp)、[实现](../src/tailgating/passage_timing.cpp) 及 [README](../README.md#通行事件时间差)。

## DEC-014 · 2026-12-18 · 通过区域级 enabled 过滤检测器配置

状态：已采纳。

- 在 `tailgating.<区域标识>` 增加布尔 `enabled`，缺省 true 以兼容已有配置。false 时直接跳过方法及参数解析，包括缺失或无效的方法字段。非布尔值报告准确的区域路径。
- `RegionConfigs` 保持原映射类型，只保存启用区域，`RegionDetectors` 自然仅初始化有效项。旧单区域配置也支持布尔启停。
- 区域级开关控制整个检测器；`passage_timing.time_detection.enabled` 只控制时间差规则。全局 `--tailgating` 保持至少一个有效且启用区域的要求，全禁用时可省略该选项进行普通检测。

依据见 [区域配置解析](../src/tailgating/region_config.cpp)、[metadata.json](../models/metadata.json) 和 [README](../README.md#尾随方法选择)。

## DEC-015 · 2026-12-23 · OpenVINO 与 RKNN 共用 CLI 和检测逻辑

状态：已采纳。

- 两仓库的主程序、配置、ByteTrack、尾随及工具源码逐字同步。两套平台实现各自提供 yolo/demo_backend.hpp，负责构造推理器、执行推理及打开视频输入输出。
- 共用 utils/demo_display.hpp 根据编译宏 YOLO_DEMO_HEADLESS 控制窗口行为。RV1126B 保持标注文件输出，OpenVINO 保持默认窗口和 --no-gui 行为。
- 两个 CLI 均兼容旧位置参数与新选项格式。RKNN 原有的 filter_person_on_bicycle 筛选同步到 OpenVINO，缺省关闭。无效模型配置统一传播异常并返回非零退出码。
- RKNN 图像缓冲区转换移到 yolo/image_buffer.*，项目构建定义 YOLO_DEMO_RKNN，兼容原有 global_funcs.hpp 入口。

依据见 [main.cpp](../main.cpp)、[平台实现](../src/yolo/demo_backend.hpp) 和 [REV-024](REVIEW.md)。

## DEC-016 · 2026-12-23 · 推理器重载及流状态的生命周期

状态：已采纳。

- RKNN context、输入输出属性及 tensor memory 由推理器独占；显式 release_model 可重复调用，返回首个释放错误，init_model 先释放旧模型，并在初始化失败时回收已取得的资源。推理临时缓冲区及成功取得的 SDK 输出使用 RAII。
- OpenVINO 先完成新模型编译和推理请求创建，再更新实例资源及形状；重载失败时保留原模型。
- ByteTrack 和 RegionDetectors 通过重建实例重置流状态。轨迹 ID 保持进程内全局递增，生成器使用原子计数。单个实例的推理、更新及析构须由调用方串行执行。
- ByteTrack 内部匹配临时内存使用容器管理，错误通过 C++ 异常传播，避免调用库时直接退出宿主进程。

依据见 [README](../README.md#资源释放与重新初始化) 和 [REV-026](REVIEW.md)。

## DEC-017 · 2026-12-24 · C++ 实例成员命名与初始化

状态：已采纳。

- 类的实例成员采用 snake_case_，参数和局部变量使用普通 snake_case。默认直接访问当前对象的成员；遇到需要显式限定的语义再使用 this->。成员构造尽量使用初始化列表。
- STrack 的检测初始框使用 initial_tlwh_，当前估计框使用 tlwh_。原公开成员（含推理器 classes_、RKNN app_ctx_、STrack 及 BYTETracker 字段）按同一约定命名，直接读取这些字段的外部 C++ 调用方需改用新名称。
- 配置、检测结果等数据结构的公开字段及既有公开静态常量保留原命名。构造函数和成员方法的签名、模型配置格式及算法行为保持兼容。

依据见 [README](../README.md#将检测框送入-bytetrack) 和 [REV-027](REVIEW.md)。
