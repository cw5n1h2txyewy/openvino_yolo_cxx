# AGENTS.md

本文件适用于全仓库，用户明确要求优先。项目是一个 C++20 命令行演示程序，使用 OpenVINO 运行 YOLO11 目标检测，使用 OpenCV 处理图像和视频，使用 ByteTrack 跟踪目标。跟踪模式也支持过线计数。

## 开始任务

1. 检查 `git status --short` 和近期提交，保留已有改动。读 [README.md](README.md) 了解依赖、构建与运行方式。
2. 从 [main.cpp](main.cpp) 确认受影响的命令和调用链，读对应源码、`test_*` 演示及相关的 `.agents/` 记录。

## 按改动定位

| 改动 | 入口和需核对的约定 |
| --- | --- |
| CLI、视频跟踪、过线计数 | [main.cpp](main.cpp) 负责参数和帧循环，[src/ByteTrack/](src/ByteTrack/) 负责轨迹匹配与生命周期。改参数时同步检查帮助文本和 README 示例。 |
| 模型、检测框、推理 | [src/yolo/openvino_yolo11_det_inference.hpp](src/yolo/openvino_yolo11_det_inference.hpp) 负责预处理、推理、NMS 和坐标还原。改布局、填充或缩放时一起检查检测框在原图的位置。 |
| JSON 配置 | 将 [models/metadata.json](models/metadata.json) 的字段与 [src/global_funcs.cpp](src/global_funcs.cpp) 的解析及 [src/global_vars.hpp](src/global_vars.hpp) 的配置结构对照，核对缺省行为和已有配置。 |
| 几何、多边形筛选、绘制 | 相关函数在 [src/utils/](src/utils/) 的 `detect_utils` 命名空间。改方向、边界或重叠判定前，读 [FIELD_GUIDE.md](.agents/FIELD_GUIDE.md) 中的几何约定和对应头文件。 |
| CMake、依赖、编译 | 先看 [CMakeLists.txt](CMakeLists.txt) 和 [CMakePresets.json](CMakePresets.json)。新增参与构建的 C++ 源文件时更新 `SOURCES`。 |

## 验证与交付

- C++ 改动按 README 构建受影响的配置，再用对应的 CLI 模式检查行为。推理改动检查示例图像的类别和框位置。跟踪改动检查轨迹与输出视频。改过线逻辑时，选用实际穿过检测线的轨迹，核对进出方向与计数。
- 几何用 `cv_math`，多边形用 `filter_boxes`。自动或无桌面的验证追加 `--no-gui`，同时检查程序退出状态及输出数值或图像。文档改动核对命令、示例文件和链接。
- 交付前检查 diff 与工作区状态，报告实际构建、运行和检查结果，列出因依赖或图形环境未验证的部分。构建产物和演示输出放在忽略的构建目录。

## 项目记录与技能

- 交付主要代码改动前，同步更新 `.agents/` 中适用的记录。功能或算法变化、公共接口或配置调整、构建依赖变化及模块重构均需记录。
- `TASKS.md` 用于复杂任务的步骤与验收，`DECISIONS.md` 用于兼容性决策与正式 ADR 索引，`FIELD_GUIDE.md` 用于有依据的复用经验，`REVIEW.md` 用于验证结果与遗留风险。
- 新条目按绝对日期和稳定编号追加，状态在原条目更新。记录结论、原因、适用范围及依据。相反决策另建条目，并将旧条目标为 `superseded`。记录中仅保留复现所需的信息。
- `CONTEXT.md` 如存在，仅定义稳定术语。正式 ADR 用于难以逆转、有真实替代方案且依赖背景才能理解的决策。
- 按任务选择可用技能。修改代理指令用 `writing-for-agents`，复杂故障用 `diagnosing-bugs`，模块设计用 `codebase-design`，明确要求测试先行时用 `tdd`，审查用 `code-review`。
