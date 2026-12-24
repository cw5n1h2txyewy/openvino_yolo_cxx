# 验证记录

## REV-001 · 2026-12-15 · 单通道尾随检测

状态：已验证首版行为。

- 在 x64 Visual Studio 开发者 PowerShell 中执行 `cmake --build out/build/x64-release --parallel 4`，编译和链接成功。运行时依照 README 加载 OpenVINO、OpenCV，并从 `out/build/x64-release` 启动程序。
- 用 `--tailgating --no-gui` 处理 25 张图片和 3 段视频，均正常退出并生成输出。图片覆盖 0 人、1 人和 2 人报警。视频 `record_20261026_093804-00.00.14.000-00.00.17.000.mp4` 在第 36 帧报警、第 38 帧解除。三个输出视频的尺寸和帧数均与原片一致。
- 缺少区域、坐标越界、顶点格式错误和零面积区域均以退出码 1 报错。将 `--tailgating` 用于 `cv_math` 也会被拒绝。用旧版顶层检测配置运行普通图片推理成功，`cv_math --no-gui` 数值检查通过。模型配置及方案文档中的 4 段 JSON 示例均可解析。
- 已观察到鱼眼画面中紧贴或遮挡的两人有时只得到一个人框，造成漏报或报警状态短时跳变。当前验证范围为样例机位的中央宽通道，运行检查使用 `--no-gui`。

复现入口见 [README](../README.md#尾随检测)，输入位于 `images/tailgating-detection` 和 `videos/tailgating-detection`，生成文件位于忽略的构建目录。

## REV-002 · 2026-12-15 · 跟踪模式尾随报警

状态：已验证按 ID 组合记录告警。

- x64 Release 构建成功。三段现场片段在单跟踪器和按类别跟踪模式中均正常处理，输出视频的尺寸和帧数与输入一致。单跟踪器测试同时开启了过线计数。
- 由 `images/bus.jpg` 连续帧和黑帧组成的去重测试覆盖两种跟踪模式。分别验证原 ID 在短暂丢失后恢复且未重复报警，以及超过 `max_time_lost` 后分配的新 ID 组合能报警。每种模式记录 6 组不同的 ID，每组一次。
- 三个现场短片在默认配置下均未出现两个已确认的区域内人体轨迹。使用临时跟踪参数（高分和新轨迹阈值 0.2、低分阈值 0.1、`min_hits` 为 1）时，`record_20261026_134616.mp4` 自 19.04 秒截取的 4 秒片段在第 71 帧记录 `[2, 31]`。
- 普通图片和视频跟踪可使用含有效区域的同一配置。未传 `--tailgating` 时按普通模式运行。跟踪模式显式开启尾随后会拒绝缺失、格式错误或零面积区域。图片尾随回归验证通过。

复现入口见 [README](../README.md#尾随检测)。现场视频位于 `videos/tailgating-detection`，输出视频和测试日志位于忽略的构建目录。

## REV-003 · 2026-12-16 · 通行事件时间差

- x64 Release 构建通过。受控轨迹覆盖五类参考事件中的过线和区域边界判定、反向误触发、有限线段、缺失事件、观测间隔、负时间差、规则融合和去重。
- 在合成的跟踪视频上，两条规则均命中，第 67 帧的 L2 与 L3 时间差分别约为 0.478 秒、0.483 秒。普通图片模式仍可使用区域人数检测，显式选择时间差后使用图片模式会报错。
- 通用模型在最初选取的三段现场短片中未记录候选。用站台俯视模型和三个指定截图对应的视频片段复测，`record_20261026_115210`、`record_20261027_052504`、`record_20261028_123240` 各记录一个 L2–L2 候选，时间差依次为 0.399、0.326、0.298 秒。三个输出视频各有 201 帧，与输入片段一致。
- 用该俯视模型对三个指定截图运行默认区域人数检测，结果依次为 2、1、2 人。第二张图中入口侧人员的检测框中心位于统计区域上边界外。

配置与入口见 [README](../README.md#通行事件时间差)。

## REV-004 · 2026-12-16 · 通道标注与单调取帧时间

状态：x64 Release 已验证。

- `test-passage-labels.log` 记录现场片段于第 106 帧返回 L2 候选。对应输出的正常帧和候选帧检查了 `tracking_roi`、通行轴、L1／L2／L3 与 ROI 出口边标注。
- 使用同一组 82 帧画面制作 2 FPS 和 25 FPS 文件，以 `test-passage-system-time.json` 运行跟踪。两份日志均在第 67 帧输出同一组 ID 的候选，L2、L3 时间差分别约为 0.679／1.007 秒和 0.854／0.991 秒。数值随实际处理耗时波动。

复现入口见[跟踪命令与时间差说明](../README.md#通行事件时间差)。输入和日志保存在忽略的 `out/build/x64-release`。

## REV-005 · 2026-12-16 · 人体框定位点兼容性

状态：x64 Release 已验证。

- `test-box-anchor-interface.exe` 覆盖九个旧预设、默认中心、相对坐标、边界和有符号距离、无效配置及两种尾随方法。原 `filter_boxes` 命令处理 `images/bus.jpg` 返回 2 个区内检测框。
- 用车站俯视模型处理 `record_20261028_123240.mp4_20261215_142022.331.jpg`。默认中心计入 2 人并告警，`top_center` 与 `[0.5, 0.0]` 均计入 1 人。跟踪视频使用 `[0.5, 0.65]` 时在第 64 帧输出时间差候选。

复现所用配置与输入见忽略的 `out/build/x64-release/test-box-anchor-*.json` 和[定位点说明](../README.md#人体框定位点)。

## REV-006 · 2026-12-17 · 多区域检测和逐帧状态标签

状态：x64 Release 已验证图片、普通视频与跟踪视频入口。

- 车站图片的两个人数区域分别得到 2 人告警和 0 人。旧单区域配置以 `default` 输出 2 人告警。无效区域报出完整区域路径且命令退出。混合配置用于图片或普通视频时，逐区提示跳过时间差区域。
- 混合跟踪复现使用 `test-multi-region-track.json` 和 `test-multi-region-track.mp4`。人数区域在第 29 帧记录告警，两个时间差测试区域在第 64 帧对同组 `[2, 3]` 各记录一次候选。普通视频复跑记录人数区域告警及解除。混合跟踪输出为 640×640、82 帧。
- `test-multi-region-interface.exe` 覆盖跨区隔离和区域级去重。`test-passage-continuous-overlay.exe` 检查候选为零时状态仍显示、命中变红及行位置稳定。`test-passage-track-id-overlay.exe` 验证 ID 升序、排除重复和区外 ID，以及标签按区域显示更新。

验证使用 `--no-gui` 和本地视频。产物与日志位于忽略的 `out/build/x64-release`。示例 `gate_b` 是演示坐标，实际第二通道和实时流仍需按机位验证。运行入口见[尾随检测](../README.md#尾随检测)。

## REV-007 · 2026-12-17 · C++17 构建与尾随回归

状态：MSVC x64 Release 已验证 C++17 编译、链接及主要命令，默认 C++20 构建和帮助输出也已验证。

- 审查 `out/build/x64-release-cxx17/compile_commands.json`，16 个 C++ 编译单元均使用 `-std:c++17`。独立目录首次使用本机 MSVC 自检遇到 `C1902`，按 README 加 Release 自检选项后完成配置。
- `test-passage-timing-cxx17.exe` 覆盖插值端点、阈值、观测间隔、历史过期、正反向、负时间差、`any`／`all` 和去重。`test-passage-track-ids-cxx17.exe` 验证分区匹配、排序去重和状态标签。
- `--no-gui` 检查图片及普通视频按区域跳过时间差检测，跟踪视频输出人数告警以及两个时间差区域的候选，并确认成片 640×640、82 帧。命令行缺值和仅时间差配置用于图片时正确报错。`filter_boxes` 对 `images/bus.jpg` 得到 2 个区内检测框。

复现入口见[构建与运行说明](../README.md#构建)。夹具和日志在忽略的 `out/build/x64-release-cxx17`。生产项目的编译器和依赖版本未纳入本次验证。

## REV-008 · 2026-12-17 · 共用绘制工具回归

状态：本机 MSVC x64 Release 的 C++17 和 C++20 均已构建、链接。

- 以 `a528e00` 为基线，比较 `test-shared-drawing` 的正常与告警 PNG。两组样例重构前后逐像素一致。另测了贴边标签、长标签缩放，以及单精度和双精度坐标取整。
- C++17 运行 `cv_math --no-gui`、站点图片与混合跟踪。图片的人数区域分别输出 2 人告警与 0 人。混合跟踪保留人数告警与两个时间差区域的候选，成片为 640×640、82 帧。
- 用新对象文件重新链接并运行过线与 Track ID 回归夹具，覆盖插值、观测过期、方向、去重和分区标签。

本地夹具、截图与日志位于忽略的 `out/build/x64-release-cxx17`，构建入口见 [README](../README.md#构建)。

## REV-009 · 2026-12-17 · 标签文字粗细参数

状态：初次引入参数的历史记录。现行参数顺序见 REV-010。

- 两个公共绘制函数在 `outline_thickness` 后新增可选 `thickness`，几何标签默认 1 像素，右上角标签默认 2 像素。文字测量、位置计算和前景绘制使用同一个值。
- MSVC x64 Release 的 C++17 和 C++20 构建通过。若本机 Ninja 使用旧的调用方对象文件导致链接失败，重编 `roi_occupancy.cpp`、`passage_timing.cpp` 后可完成链接。
- `test-label-thickness.exe` 验证默认与显式粗细一致，以及自定义粗细对边缘标签、长状态标签和文字像素的影响。既有调用的正常和告警画面逐像素对比通过。C++17 站点图片命令正常生成输出。

依据见[绘制接口](../src/utils/image_drawing.hpp)。本地测试夹具位于忽略的 `out/build/x64-release-cxx17`。

## REV-010 · 2026-12-17 · 调整标签粗细参数顺序

- 两个绘制接口的末尾参数统一为 `thickness, outline_thickness`。几何标签默认 `1, 4`，右上角标签默认 `2, 4`。`roi_occupancy` 的几何标签显式传 `1, 3`，右上角标签显式传 `2, 5`。使用旧位置参数的调用方需按新顺序更新并重新编译。
- MSVC x64 Release 的 C++17 与 C++20 均构建通过。`test-label-order.exe` 检查默认值、单独指定文字粗细和同时指定两种粗细。两种尾随模式组合的正常和告警画面与调整前逐像素一致，站点图片输出也一致。

依据见[绘制接口](../src/utils/image_drawing.hpp)和[区域人数绘制](../src/tailgating/roi_occupancy.cpp)。验证夹具位于忽略的 `out/build/x64-release-cxx17`。

## REV-011 · 2026-12-17 · 观测间隔默认值为 0.5 秒

- JSON 读取 `trajectory.max_sample_gap` 时沿用 `PassageTimingConfig` 的 0.5 秒默认值。省略 `trajectory` 或其中的字段时均生效，显式配置的正数优先。
- MSVC x64 Release 的 C++17 和 C++20 均构建通过。`test-default-sample-gap.exe` 验证省略、显式 0.3 秒、无效零值，以及相邻观测恰好 0.5 秒仍能过线、大于 0.5 秒重新采样。混合跟踪对省略 `trajectory` 和空对象的两个区域均输出时间差候选。

依据见[配置解析](../src/tailgating/passage_timing_config.cpp)和[参数说明](../README.md#通道几何和轨迹)。本地验证夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-012 · 2026-12-18 · 区域人数检测的新告警标志

状态：MSVC x64 Release 的 C++17 与 C++20 全量重编、链接均通过。

- `test-occupancy-new-alarm.exe` 覆盖有日志和无日志的跟踪组合首次告警、重复帧、同组重新进入及新组合，验证普通视频告警状态切换、独立图片、禁用区域和区域级去重。重复组的当前状态与首次告警帧一致，绘制结果逐像素相同。
- C++17 混合跟踪视频的原人数告警日志仍为同组一次，时间差区域候选与输出视频正常。

依据见[人数检测说明](../README.md#区域人数检测)。本地夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-013 · 2026-12-18 · 统一区域人数告警查询接口

- 对外布尔查询统一为 `is_alarm_active()` 和 `is_new_alarm()`。新告警状态由检测器写入私有成员，常用的结果列表初始化方式通过构造函数支持。使用原名称的调用方需更新。
- MSVC x64 Release 的 C++17 与 C++20 全量构建通过。`test-alarm-accessors.exe` 验证默认构造、常用列表初始化、带日志和无日志的去重、图像及普通视频告警。混合跟踪视频的告警日志仍按同区同组一次输出。

依据见[人数检测接口](../src/tailgating/roi_occupancy.hpp)和[对接说明](../README.md#区域人数检测)。本地夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-014 · 2026-12-18 · 通行时间差结果共用新告警查询

- `PassageTimingResult::is_new_alarm()` 根据本帧候选列表计算，直接复用既有会话对去重结果，绘制同样使用此查询着色。
- MSVC x64 Release 的 C++17 和 C++20 构建通过。`test-passage-new-alarm.exe` 验证默认空结果、两人通过后的首次新候选、后续去重、折返抑制，以及对两种区域结果使用相同的布尔查询。混合跟踪视频的两个时间差区域各输出一次候选。

依据见[时间差检测接口](../src/tailgating/passage_timing.hpp)和[通行事件时间差](../README.md#通行事件时间差)。本地夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-015 · 2026-12-18 · 两种检测器接口统一回归

状态：MSVC x64 Release 的 C++17 和 C++20 全量编译与链接通过。

- `test-unified-detectors.exe` 验证配置构造、区域标识持有、可选结果、旧检测入口、禁用区域和新告警去重。直接调用两个检测器与经 `RegionDetectors` 调用时，日志逐字相同，绘制结果逐像素相同。
- 重新编译并运行 `test-alarm-accessors.exe` 和 `test-passage-new-alarm.exe`，验证原告警状态及通行候选行为。
- C++17 图片、普通视频和混合跟踪命令均正常完成。区域人数告警和解除、两处时间差候选均正常输出。

依据见[尾随接口说明](../README.md#尾随方法选择)。本地夹具及日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-016 · 2026-12-18 · 通行时间差内部处理与公开入口拆分

- MSVC x64 Release 的 C++17 和 C++20 全量构建通过。`test-private-passage-core.exe` 的编译期检查确认公开方法只接受四参数，运行时验证可选结果、独立日志和混合绘制。
- `test-private-passage-events.exe` 通过公开入口复验首次候选、同对会话去重、折返和缺失入口事件。混合跟踪命令正常输出人数告警与时间差候选。

依据见[时间差检测接口](../src/tailgating/passage_timing.hpp)和[跟踪接口说明](../README.md#尾随方法选择)。本地夹具和日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-017 · 2026-12-18 · 格式化及 const 参数一致性回归

- 对照三组头文件与实现的 23 个类成员函数签名（含重载），确认参数及 const 一致。恢复三个移动构造值参数的非 const、时间差必传时间戳，以及 ROI 构造重载的原必填条件。
- MSVC x64 Release 的 C++17 和 C++20 全量构建通过。`test-const-fix.exe` 验证省略时间戳无法调用、空 ROI 旧构造无歧义，以及 Track ID 容器保持移动语义。原告警与通行事件夹具和混合跟踪命令通过。

本地夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-018 · 2026-12-18 · 图片和视频目录输入回归

- MSVC x64 Release 的 C++17 和 C++20 增量构建通过，保留既有数值转换警告。
- 在 C++17 构建中，`predict_image --tailgating`、`predict_video --tailgating`、`track_video --tailgating --multi-class-tracking` 的目录输入均成功处理两个文件，跳过异类扩展名、文本和子目录；大写扩展名和同名异格式图片通过。ffprobe 验证四段视频输出均有 82 帧，两个跟踪视频均独立产生 Frame 29 人数告警及 Frame 64 时间差候选。
- 损坏图片后仍正常处理合法图片，汇总一成功一失败且退出码为 1；空目录与 `filter_boxes` 目录输入均退出 1，单张图片保持原命名。工作目录作为输入时，两个结果在 `batch-output`，原始文件哈希保持一致。
- 验证均使用 `--no-gui`，未实际验证桌面窗口按键交互。测试夹具和日志位于忽略的 `out/build/x64-release-cxx17/test-directory-input-20261218` 和 `test-directory-current-20261218`。

## REV-019 · 2026-12-18 · 通行时间差持续告警回归

- MSVC x64 Release 的 C++17、C++20 全量构建及链接通过，保留已有数值转换警告。
- `test-passage-active-alarm.exe` 验证普通帧、首次候选、后续持续状态、第一人离区、短暂丢失、超时解除、历史过期后的持续状态、不同 Track ID、同 ID 重新进入、两人均离区后首次命中、混合结果访问和红色/黄色像素。确认原日志只记录一次新候选。
- 重编译并运行 `test-private-passage-events.exe`、`test-private-passage-core.exe` 和 `test-alarm-accessors.exe`，原通行规则、跟踪入口、区域人数告警及直接和区域分发绘图均通过。
- C++17 混合区域 `track_video --tailgating --no-gui` 正常处理 82 帧，Frame 29 人数告警、Frame 64 时间差候选正常，ffprobe 确认输出 82 帧。真实桌面窗口未单独检查。本地夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-020 · 2026-12-18 · 区域人数检测标签统一

- `RoiOccupancy::draw_occupancy()` 与时间差检测统一标签后缀，使用 `is_new_alarm()` 显示 `Candidates: 1` 或 `Candidates: 0`，使用 `is_alarm_active()` 决定 `ALARM` 与轮廓颜色。替换原 `TAILGATING - ` 前缀。首次和持续告警的画面文字应区别，轮廓颜色保持一致。
- MSVC x64 Release 的 C++17、C++20 增量构建通过，C++20 首次链接 LNK1104 后重试成功。`test-roi-candidates-label.exe` 对比预期标签和边框像素，验证图片、普通视频、跟踪视频的新告警、持续告警、解除、同组重入及标签偏移。
- C++17 的 `predict_image`、`predict_video`、`track_video` 均使用 `--tailgating --no-gui` 完成实际媒体处理，两段视频输出均通过 ffprobe 验证为 82 帧，原人数告警及时间差候选日志正常。桌面窗口交互未验证。夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-021 · 2026-12-18 · 安检区域独立启停回归

- MSVC x64 Release 的 C++17、C++20 增量构建通过，README 完整 JSON 与模型 metadata.json 解析后的对象一致。
- `test-region-enabled.exe` 验证缺省及显式启用、禁用无效或缺失方法、结果映射、单区域绘制像素、输出后缀、全禁用、非布尔开关、启用时无效参数、旧单区域格式，以及区域开关与时间差规则开关独立。
- C++17 CLI `predict_image` 仅运行启用的人数区域，`track_video` 仅运行启用的时间差区域，得到 `--passage_timing` 后缀并输出 Frame 64 时间差候选，ffprobe 确认 82 帧。全禁用时 `--tailgating` 报错，省略该选项的普通图片检测通过。
- CLI 使用 `--no-gui`，桌面窗口未验证。测试夹具与日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-022 · 2026-12-21 · 视频帧号调试日志与画面叠加

- `predict_video`、`track_video` 每帧使用同一个从 1 开始的帧号写入终端、画面左上角及尾随调用，内部 Box 的原有零基 frame_id 保持兼容。各输入视频独立计数。
- `RegionDetectors::draw` 增加缺省为 0 的首行垂直偏移参数；两种视频模式为帧号预留顶部空间，启用过线计数时再为进出人数预留两行。
- MSVC x64 Release 的 C++17、C++20 全量构建通过。两种 C++17 CLI 模式使用 `--tailgating --no-gui` 处理 82 帧视频，日志中逐项核对帧号 1 至 82 无缺失及重复，ffprobe 核对各输出为 82 帧。抽查保存的首尾帧，帧号可读，跟踪的进出人数位于帧号下方，尾随告警仍记录原帧号。夹具及日志位于忽略的 `out/build/x64-release-cxx17`。
- 桌面窗口交互未验证。

## REV-023 · 2026-12-22 · YOLO 单次检测耗时日志

- `main.cpp` 的 `infer_with_timing` 使用单调时钟测量每次 YOLO `infer()` 的完整耗时，按毫秒输出，图片检测、普通视频和跟踪视频共用。
- MSVC x64 Release 的 C++17、C++20 增量构建通过。C++17 CLI 在实际图片、两段 82 帧视频分别输出 1、82、82 条合法的毫秒耗时记录，三种模式正常退出。夹具及日志位于忽略的 `out/build/x64-release-cxx17`。

## REV-024 · 2026-12-23 · OpenVINO 与 RKNN 公共代码同步回归

- 两仓库 38 个公共源码文件 SHA-256 完全相同。OpenVINO C++17、C++20 Release 增量构建及 RV1126B 普通版、zero_copy 版交叉编译安装通过。
- OpenVINO C++17 无 GUI 运行图片、普通视频、跟踪视频、几何、多边形筛选及错误配置回归。两个视频各 82 帧完整保存，启用原 RKNN 重叠筛选时每帧均调用筛选函数。无效模型配置退出 1。
- RKNN 开发板同步版本的普通和 zero_copy 图片均触发 gate_a 人数告警。无 GUI 几何与旧位置参数筛选通过。取原告警视频 80 帧短片验证普通视频及单类跟踪，均第 44 帧告警，输出各 80 帧。
- 板端历史实测模型配置与本地新配置逐字一致。校验 SHA-256 为 772eb93a2693d12c464711db8967e25eae1eba2efa9135975d10b0cb412a3582。
- 两仓库 git diff --check 通过。OpenVINO 桌面窗口交互及 RV1126B 之外平台未实机复验。

OpenVINO 夹具和日志位于忽略的 out/build/x64-release-cxx17/shared-sync-validation，RKNN 位于忽略的 build/shared-sync-validation。

## REV-025 · 2026-12-23 · 公共源码同步脚本回归

- 在两个真实仓库分别运行 check 和 dry-run，并执行两个方向的无差异同步，38 个公共文件保持逐字节一致。
- Python 3.13 环境通过 Ruff 格式化及 lint、ty 静态类型检查和 12 项 pytest 测试。包括双向更新、新增文件、预览、选择性删除、保留平台代码、非法路径、大小写冲突及目录读取失败时拒绝删除。
- 两个仓库 git diff --check 通过。本次维护工具未修改 C++ 逻辑。

测试见 [tests/test_sync_shared.py](../tests/test_sync_shared.py)。

## REV-026 · 2026-12-23 · 模型资源释放及重载回归

- RKNN SDK 模拟验证覆盖 RKNPU1、RKNPU2 普通版、zero_copy、RV1106 共 22 项，初始化失败清理、重复释放、失败后重载、转换或推理失败的缓冲区回收、释放后拒绝推理及 tensor memory 分配失败均通过。
- MSVC C++17、C++20 Release 增量构建通过。实际 OpenVINO 模型同进程三轮重载与失败后继续推理均通过，每次检出 5 个目标。C++17 无 GUI 跟踪视频处理 82 帧，ffprobe 核对输出 82 帧。
- RV1126B 普通版和 zero_copy 版交叉编译通过；板端实际模型分别通过三轮重复释放、重载和失败后恢复，每次检出 17 个目标。两版单图均触发 gate_a 人数告警，普通版 80 帧跟踪视频在第 44 帧触发尾随告警，输出保存成功。
- 38 个公共源码文件逐字节一致。两仓库按 CRLF 约定执行 git diff --check 通过，README 生命周期示例通过 RKNN C++17 语法检查。
- 测试夹具及日志位于 OpenVINO 忽略的 out/build/x64-release-cxx17、RKNN 忽略的 build/resource-validation。其他 RKNN 硬件尚未实机验证。

## REV-027 · 2026-12-24 · C++ 成员命名重构回归

- 对照修改前 OpenVINO 提交 19f865e：24 帧确定性 ByteTrack 跟踪输出（活跃、丢失、删除、轨迹 ID、框、均值、协方差及分数）逐字节一致。五项更新后的尾随夹具（统一接口、几何配置、告警查询、多区域 ID/绘制、采样间隔）两版全部通过且日志一致。三项旧绘制/缺省值断言在修改前源码同样失败，临时夹具按当前行为修订后通过。当前区域启用及持续告警测试另行通过。
- MSVC x64 Release C++17 和 C++20 均构建通过。C++17 运行 help、单图、目录图片、普通视频、单类别和多类别跟踪、过线、几何、过滤、损坏输入及错误配置；三个视频输出经 ffprobe 核实各 82 帧。同进程模型三轮重载及失败恢复通过。C++20 图像检测及 82 帧跟踪通过。
- RV1126B 普通、zero_copy、RV1126 armhf、RV1106 armhf 交叉编译通过；RV1126 安装目录缺模型文件，旧硬件未实机验证。四种 RKNN 后端 22 项资源模拟测试全部通过。
- RV1126B 实机两版均运行三轮重载、图片、过滤、几何、80 帧普通视频与跟踪、过线和无效配置测试。四个输出视频均为 80 帧，普通及跟踪模式均在第 44 帧告警，六次模型重载的检测框数均为 17。
- 38 个公共源码逐字节一致，自有 C++ 源码无冗余 this->。两 README 当前核心示例通过各自 C++17 语法检查，同步脚本 12 项 pytest 通过，git diff --check 按 CRLF 约定通过。OpenVINO GUI 窗口交互未复验。
- 回归及对照夹具、日志保存在忽略的 out/build/x64-release-cxx17/member-style-validation、member-style-cli 及 RKNN build/member-style-validation。
