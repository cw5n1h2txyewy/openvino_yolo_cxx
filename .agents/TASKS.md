# 任务记录

## TASK-001 · 2026-12-15 · 单通道尾随检测

状态：已完成。

- [x] 核对现场口径。同一闸机通道同时有两人及以上即报警，第二人进通道后原路返回也适用。
- [x] 为 `predict_image` 和 `predict_video` 增加 `--tailgating`，复用人体检测与多边形判断。图片输出人数和报警状态，视频叠加逐帧结果并记录状态切换帧。
- [x] 在 `models/metadata.json` 中标定样例中央宽通道，将方案文档的 YAML 示例改为 JSON，并在 README 加入可复现命令。
- [x] 构建 x64 Release，运行样例图片、视频、无效配置和旧配置回归检查，记录实测结果。

依据：[尾随检测方案](<../docs/tailgating detection/尾随检测方案.md>)、[运行命令](../README.md#尾随检测)、[决策 DEC-001](DECISIONS.md)、[验证 REV-001](REVIEW.md)。

## TASK-002 · 2026-12-15 · 跟踪模式尾随报警去重

状态：已完成。

- [x] 将 `--tailgating` 接入 `track_video` 的单跟踪器和按类别跟踪模式，复用原有通道配置和过线功能。
- [x] 显示区域内的人员 Track ID，按完整 ID 组合记录首次报警帧。
- [x] 验证同组 ID 连续出现或短暂退出再出现时只记录一次，新组合能够报警。

依据：[运行命令](../README.md#尾随检测)、[决策 DEC-002](DECISIONS.md)、[验证 REV-002](REVIEW.md)。

## TASK-003 · 2026-12-16 · 通行事件时间差检测

状态：已完成方案 4 第 6 节。

- [x] 支持五类参考事件、历史匹配及 `any`／`all` 规则融合。
- [x] 通过 `passage_timing` 接入视频跟踪，独立返回疑似尾随候选。
- [x] 验证受控轨迹、跟踪命令行和原区域人数检测入口。

依据：[方案第 6 节](../docs/tailgating-detection/尾随检测方案.md)、[验证 REV-003](REVIEW.md)。
