# OpenVINO YOLO11 C++ 演示

使用 OpenVINO 和 OpenCV 在图片或视频上运行 YOLO11 目标检测。视频支持 ByteTrack 跟踪和过线计数，尾随检测支持区域人数和通行事件时间差两种方法。

## 依赖

- 支持 C++17 或更新标准的编译器、CMake 和 Ninja。仓库的 Windows 预设使用 MSVC，demo 默认以 C++20 构建。
- OpenCV、OpenVINO 和 Eigen3。Eigen3 用于 ByteTrack。
- nlohmann/json 头文件。可将单头文件放在 `3rdparty/nlohmann/json.hpp`，或通过本地工具链提供可用的 `<nlohmann/json.hpp>`。

## 构建

在仓库根目录打开 x64 Visual Studio 开发者 PowerShell，确保 `cl.exe`、`cmake` 和 `ninja` 可用。库的默认路径见 [CMakePresets.json](CMakePresets.json)。本机安装目录不同时，用 `-DOpenVINO_DIR=...`、`-DOpenCV_DIR=...` 和 `-DEigen3_DIR=...` 覆盖对应目录。

```powershell
cmake --preset x64-release
cmake --build out/build/x64-release
```

要检查 C++17 兼容性，可使用独立的构建目录。

```powershell
cmake --preset x64-release -B out/build/x64-release-cxx17 -DCMAKE_CXX_STANDARD=17
cmake --build out/build/x64-release-cxx17
```

如果 MSVC 在编译器自检阶段报 `C1902`，可在 Release 配置命令末尾追加 `-DCMAKE_TRY_COMPILE_CONFIGURATION=Release`，让自检也使用 Release。

运行前，在当前终端初始化 OpenVINO 的运行环境，并将 OpenCV 的 DLL 目录加入 `PATH`。以下命令对应预设的默认安装位置，OpenCV 的子目录以实际安装为准。

```powershell
& 'C:\cxx\OpenVINO\setupvars.ps1'
$env:Path = "C:\cxx\opencv\build\x64\vc16\bin;$env:Path"
```

## 运行

下面的命令从 `out/build/x64-release` 执行。[示例配置](models/metadata.json) 中的相对 `detect.model_path` 从进程工作目录解析。输出也写入该目录。

```powershell
Set-Location out/build/x64-release

.\main.exe --help
.\main.exe --mode predict_image --model-config ..\..\..\models\metadata.json --input ..\..\..\images\bus.jpg
.\main.exe --mode predict_video --model-config ..\..\..\models\metadata.json --input ..\..\..\videos\MOT16-08-raw.mp4
.\main.exe --mode track_video --model-config ..\..\..\models\metadata.json --input ..\..\..\videos\MOT16-08-raw.mp4 --multi-class-tracking
.\main.exe --mode track_video --model-config ..\..\..\models\metadata.json --input ..\..\..\videos\MOT16-08-raw.mp4 --multi-class-tracking --line-detection
.\main.exe --mode filter_boxes --model-config ..\..\..\models\metadata.json --input ..\..\..\images\bus.jpg --no-gui
.\main.exe --mode cv_math --no-gui
```

`--mode` 选择运行模式。`--model-config` 指定 JSON 配置，`--input` 指定图片、视频或媒体文件夹（`filter_boxes` 只接受单张图片）。`cv_math` 只需指定模式。用引号包住含空格的路径。

原有位置参数调用方式仍可使用，例如 `.\main.exe track_video ..\..\..\models\metadata.json ..\..\..\videos\MOT16-08-raw.mp4 1 0`，最后两个参数分别表示按类别跟踪和过线计数。启用尾随检测时使用上面的选项格式。

所有模式都可用 `--no-gui` 跳过窗口和按键等待，图片、视频和终端输出仍会生成。默认开启窗口，图片和几何演示需在窗口中按键继续，视频可按 Esc 提前结束。

`predict_video` 和 `track_video` 在每次成功读取一帧后输出 `Frame: 1`、`Frame: 2` 等帧号，并在视频左上角绘制相同的编号。帧号从 1 开始，每个输入视频独立计数，与尾随告警日志中的帧号一致。启用过线计数时，进出人数显示在帧号下方；视频的右上角区域状态标签向下调整以避免重叠。使用 `--no-gui` 时帧号仍写入输出视频及日志。

每次 YOLO 检测后都会在日志中输出 `YOLO detection time: ... ms`，统计本次 `infer()` 的预处理、模型推理及后处理耗时。视频取帧、目标跟踪、尾随检测和绘制的耗时不计入该数值。

| 模式 | 输出和参数 |
| --- | --- |
| `predict_image` | 输出 `<输入文件名>--predict.jpg`。 |
| `predict_video` | 输出 `<输入文件名>--predict.mp4`。 |
| `track_video` | 默认共用一个跟踪器，输出后缀为 `--track--in_single_class.mp4`。加 `--multi-class-tracking` 后按类别分别跟踪，输出后缀为 `--track--in_multi_class.mp4`。加 `--line-detection` 开启过线计数，检测线坐标在 [main.cpp](main.cpp) 中。 |
| `filter_boxes` | 生成多边形筛选和重叠演示图，再将多边形筛选应用到输入图片，输出 `<输入文件名>--predict.jpg`。 |
| `cv_math` | 运行几何示例，打印计算结果并生成 `test_*.jpg`。 |

### 文件夹批量处理

`predict_image`、`predict_video` 和 `track_video` 的 `--input` 可以直接传入目录。程序只遍历目录当前层的普通文件，按路径排序后逐个处理，不递归进入子目录。所有文件共用本次命令的模型配置和选项，各视频分别初始化跟踪及尾随检测状态。

```powershell
.\main.exe --mode predict_image --model-config ..\..\..\models\metadata.json --input ..\..\..\images --no-gui
.\main.exe --mode predict_video --model-config ..\..\..\models\metadata.json --input ..\..\..\videos --no-gui
.\main.exe --mode track_video --model-config ..\..\..\models\metadata.json --input ..\..\..\videos --multi-class-tracking --no-gui
```

目录筛选时忽略扩展名大小写，图片与视频分别使用以下扩展名。实际解码还需要 OpenCV 支持相应格式和编码。

- 图片 `jpg`、`jpeg`、`png`、`bmp`、`tif`、`tiff`、`webp`、`jp2`、`pbm`、`pgm`、`ppm`、`pnm`。
- 视频 `mp4`、`avi`、`mov`、`mkv`、`m4v`、`mpg`、`mpeg`、`wmv`、`ts`、`mts`、`m2ts`、`flv`、`webm`、`asf`、`3gp`。

批量输出在现有后缀前保留原文件的扩展名，例如 `bus.jpg--predict.jpg` 和 `clip.mp4--track--in_single_class.mp4`，避免同名异格式文件的结果互相覆盖。结果默认写入当前工作目录；输入目录就是当前工作目录时，写入其 `batch-output` 子目录。单文件命令继续使用上表的输出名称。

程序显示每个文件的处理进度。某个文件处理失败时继续处理其余文件，最后汇总成功数和失败数。存在失败文件或没有匹配媒体时返回非零退出码。建议批量处理时使用 `--no-gui`，以免每张图片等待按键。开启窗口时，视频中按 Esc 可提前结束当前视频并继续处理下一个文件。

### 尾随检测

用 `--tailgating` 运行模型配置中已启用的安检区域。每个区域通过自己的 `enabled` 控制是否参与检测，通过 `method` 选择检测方法。示例中 `gate_a` 按区域人数检测，`gate_b` 按通行时间差检测。使用 `track_video` 可以在同一个输出视频中查看所有已启用区域的结果。

| 方法 | 运行模式 | 判定依据 |
| --- | --- | --- |
| [区域人数检测](#区域人数检测) `roi_occupancy` | `predict_image`、`predict_video`、`track_video` | 同一帧内，通道区域中有两人或以上时告警。 |
| [通行事件时间差](#通行事件时间差) `passage_timing` | `track_video` | 相邻通行会话的参考事件满足时间差条件时，记录疑似尾随候选。 |

`predict_image` 和 `predict_video` 处理区域人数检测，并在启动时列出需要跟踪模式的区域。只有时间差区域的配置须使用 `track_video`。图片及普通视频的尾随输出后缀为 `--tailgating`，跟踪视频在只有时间差区域时使用 `--passage_timing`，其余尾随配置使用 `--tailgating`。

```powershell
.\main.exe --mode predict_image --tailgating --no-gui --model-config ..\..\..\models\metadata.json --input "..\..\..\images\tailgating-detection\record_20261026_134816.mp4_20261215_142559.469.jpg"
.\main.exe --mode predict_video --tailgating --no-gui --model-config ..\..\..\models\metadata.json --input "..\..\..\videos\tailgating-detection\record_20261026_093804.mp4"
.\main.exe --mode track_video --tailgating --no-gui --model-config ..\..\..\models\metadata.json --input "..\..\..\videos\tailgating-detection\record_20261026_093804.mp4"
```

#### 铁路安检机位模型

如果已在本地准备铁路安检机位模型及媒体文件，可以使用 `models/railway-station-overlook-camera/metadata.json`。该机位的本地配置使用 640×640 YOLO11n ONNX 模型，类别为 `person`，其中 `gate_a` 使用通行事件时间差，`gate_b` 使用区域人数检测。以下命令从 `out/build/x64-release` 执行。

```powershell
.\main.exe --mode predict_image --tailgating --no-gui --model-config ..\..\..\models\railway-station-overlook-camera\metadata.json --input "..\..\..\images\tailgating-detection\record_20261026_134816.mp4_20261215_142559.469.jpg"
.\main.exe --mode predict_video --tailgating --no-gui --model-config ..\..\..\models\railway-station-overlook-camera\metadata.json --input "..\..\..\videos\tailgating-detection\record_20261026_141418.mp4"
.\main.exe --mode track_video --tailgating --no-gui --model-config ..\..\..\models\railway-station-overlook-camera\metadata.json --input "..\..\..\videos\tailgating-detection\record_20261026_141418.mp4"
```

自定义模型及机位媒体需单独准备。移动模型文件时调整 JSON 中的 `detect.model_path`，并按实际机位校准各区域的 ROI、定位点和参考线。

## 与另一推理版本同步

OpenVINO 与 RKNN 项目的 CLI（OpenVINO 的 `main.cpp`、RKNN 的 `cpp/main.cpp`）、配置读取、`ByteTrack/`、`tailgating/`、`utils/` 公共源码保持一致。平台推理与视频编解码由 [`yolo/demo_backend.hpp`](src/yolo/demo_backend.hpp) 提供。RKNN 构建定义 `YOLO_DEMO_HEADLESS`，窗口调用由共用的 `utils/demo_display.hpp` 控制；标注文件保存照常执行。

使用 [公共代码同步脚本](scripts/sync_shared.py) 检查和双向同步两个项目。脚本需要 Python 3.12 或更新版本，使用标准库，无需安装其他依赖。默认 RKNN 仓库位于 OpenVINO 仓库的同级目录 `rknn_yolo11_standalone`。

```sh
# 检查（默认模式），逐字节比较公共源码
uv run scripts/sync_shared.py check

# 预览由 OpenVINO 向 RKNN 同步的改动
uv run scripts/sync_shared.py sync --from openvino --dry-run

# 执行同步
uv run scripts/sync_shared.py sync --from openvino

# 将 RKNN 的公共代码更新同步到 OpenVINO
uv run scripts/sync_shared.py sync --from rknn

# 明确允许删除目标项目中已从源项目移除的公共文件
uv run scripts/sync_shared.py sync --from openvino --delete
```

可通过 `--openvino-dir` 和 `--rknn-dir` 指定其他项目目录（使用 `python scripts/sync_shared.py` 也可运行）。同步 `main.cpp` 和 `src/`、`cpp/` 中的 C/C++ 文件，对应路径自动映射，排除 `yolo/`、CMake、模型及媒体文件。新增公共文件自动复制，已有不同文件以 `--from` 指定的源项目为准。目标项目独有的公共文件默认保留并报告，`--delete` 才执行删除。新增参与编译的 C++ 文件仍需检查两个项目的 CMake 源文件列表。

退出码 `0` 表示检查一致或同步完成，`1` 表示存在尚未同步的差异，`2` 表示参数、目录或文件操作错误。`--dry-run` 只预览同步方案，退出码 `0` 表示所有差异均可通过该方案处理。

`track_video` 可选用顶层 `filter_person_on_bicycle` 配置，在 ByteTrack 前按目标框与参考框的重叠关系筛选。该配置默认关闭，参数为 `enable`、`target_id`、`ref_id`、`threshold` 和 `use_ioa`。配置读取失败时程序返回非零退出码。

## 模型配置

本节末尾附有[完整的 metadata.json](#完整的-metadatajson)，可直接复制使用。[仓库配置文件](models/metadata.json)

| 顶层字段 | 作用 |
| --- | --- |
| `version` | 配置结构的版本标记。示例中的 `2` 对应顶层使用 `detect`、`track` 和 `tailgating` 分组的结构。 |
| `detect` | 模型路径、输入尺寸、类别映射和检测阈值。 |
| `track` | ByteTrack 的轨迹匹配、确认与失联保留参数。 |
| `tailgating` | 以安检区域标识为键，每个区域独立选择检测方法并配置参数。 |

读取检测参数时优先使用 `detect` 对象。缺少该对象时，程序从顶层读取旧版检测参数。

### 目标检测参数

| `detect` 下的字段 | 作用 |
| --- | --- |
| `model_path` | OpenVINO 读取的模型路径。示例指向 YOLO11n ONNX 模型。相对路径从进程工作目录解析，例如从 `out/build/x64-release` 运行时，`../../../models/yolo11n.onnx` 指向仓库的 `models` 目录。 |
| `conf_threshold` | 检测框置信度门槛。后处理保留分数大于该值的框，再执行 NMS。跟踪器只能使用送入它的检测框。 |
| `nms_threshold` | 非极大值抑制的 IoU 阈值。较低的值更容易抑制重叠框，较高的值会保留更多彼此重叠的框。 |
| `imgsz` | `[高度, 宽度]`，单位为像素。动态输入模型按该尺寸重设输入形状，固定输入模型使用模型本身的尺寸。 |
| `names` | 模型输出类别编号到名称的映射，JSON 键是类别编号的字符串形式。画面标签和按类别跟踪使用这份映射，尾随检测使用名为 `person` 的类别。 |
| `stride` | 导出模型的步幅标记，示例为 `32` 像素。 |
| `task` | 模型任务标记，示例 `detect` 表示目标检测。 |
| `batch` | 导出模型的批大小，示例为 `1`。 |
| `channels` | 导出模型的输入通道数，示例为 `3`，对应彩色输入。 |
| `end2end` | 导出模型的端到端标记。示例为 `false`，C++ 程序在推理后执行 NMS。 |

`stride`、`task`、`batch`、`channels` 和 `end2end` 是模型导出的描述字段。程序的配置解析读取表中的模型路径、输入尺寸、类别映射和两个检测阈值。

### ByteTrack 跟踪参数

这些参数用于 `track_video`。置信度阈值用于给检测框分组和建立轨迹，匹配阈值则是**允许的匹配代价上限**。第一轮和未确认轨迹轮使用 `1 - IoU × 检测置信度`，低分框匹配轮使用 `1 - IoU`。匹配阈值越大，允许的匹配代价越高。

| `track` 下的字段 | 作用 |
| --- | --- |
| `max_time_lost` | 已丢失轨迹保留的最大帧数。在这段时间内重新匹配到目标时可继续使用原 Track ID，超过后移除轨迹。 |
| `track_high_thresh` | 高分框的置信度下限。达到该值的框参与第一轮匹配。 |
| `track_low_thresh` | 低分框的置信度下限。分数达到该值且低于 `track_high_thresh` 的框，可在第二轮补配尚未匹配的活跃轨迹。 |
| `new_track_thresh` | 新建轨迹的置信度下限。候选来自前几轮剩余的高分框。 |
| `high_match_thresh` | 第一轮匹配的代价上限，用于将高分框关联到已确认轨迹，包括仍保留的丢失轨迹。 |
| `low_match_thresh` | 第二轮匹配的代价上限，用于将低分框关联到第一轮未匹配的活跃轨迹。 |
| `unconfirmed_match_thresh` | 未确认轨迹与剩余高分框匹配的代价上限。 |
| `min_hits` | 新轨迹确认前所需的命中次数，初次检测计一次。确认后分配 Track ID，并将该轨迹输出给跟踪和尾随逻辑。 |

检测后处理先应用 `detect.conf_threshold`，再把结果交给 ByteTrack。示例中检测门槛和低分框下限均为 `0.2`，高分框下限和新建轨迹门槛均为 `0.3`。在 `passage_timing` 中，`trajectory.max_sample_gap` 和 `time_detection.history_duration` 按取帧时间以秒计算，ByteTrack 的 `max_time_lost` 按跟踪帧数计算。

### 尾随方法选择

`tailgating` 下的每个键都是一个区域标识，例如 `gate_a`。新增区域时，在 `tailgating` 下增加一个键即可。[示例配置](models/metadata.json)

| `tailgating.<区域标识>` 下的字段 | 作用 |
| --- | --- |
| `enabled` | 是否启用该安检区域，布尔值，默认 `true`。设为 `false` 时，跳过该区域的方法配置解析和检测器初始化，该区域不参与检测、告警或绘制。 |
| `method` | 区域使用的检测方法，支持 `roi_occupancy` 和 `passage_timing`。启用区域时必填。 |
| `roi_occupancy` / `passage_timing` | 与 `method` 对应的方法配置对象，启用区域时须提供所选方法的参数。禁用区域可以保留或省略方法和参数。 |

例如，将 `tailgating.gate_b.enabled` 设为 `false` 可以暂时关闭 `gate_b`，保留该区域原有的方法和参数。`Global::read_config()` 返回的 `tailgating_regions` 只包含启用的区域，因此 `RegionDetectors` 只会初始化这些检测器。命令行使用 `--tailgating` 时须至少有一个有效且启用的区域；若所有区域均禁用，可省略该命令行选项运行普通目标检测或跟踪。

区域级 `enabled` 控制整个区域的初始化。`passage_timing.time_detection.enabled` 则控制时间差候选的生成，设为 `false` 时仍会初始化已启用的区域并显示人数及参考线。

每个区域分别统计人数、保存通行会话和去重。两个区域重叠时，同一个 Track ID 可以分别参与两个区域的检测。日志及画面标签使用区域标识，画面上建议使用 `gate_a` 这样的 ASCII 标识。

在业务程序中可直接创建检测器，或使用 `RegionDetectors` 统一调用配置中的多个区域。方法签名、检测结果和完整调用示例见 [C++ 尾随检测接口](#尾随检测接口)。

旧版单区域配置 `tailgating.method` 仍可运行，区域标识为 `default`。迁移时可将原 `tailgating` 对象的内容整体移入 `tailgating.<区域标识>`。

两种方法的几何字段都以原图左上角为原点。`[x, y]` 分别是归一化的横纵坐标，取值为 `[0, 1]`。示例中 `gate_a` 对应测试画面中央宽通道，右侧的 `gate_b` 用于演示第二个区域的配置。实际使用时按机位和通道校准坐标。

### 区域人数检测

逐帧统计框内定位点落在通道多边形内或边界上的 `person`。达到两人时，通道轮廓和标签显示红色，人数降到一人或无人时恢复。两人是代码中的固定告警阈值。

| `tailgating.<区域标识>.roi_occupancy` 下的字段 | 作用 |
| --- | --- |
| `anchor` | 人体框内用来判断区域占用的定位点。支持[预设名称或相对坐标](#人体框定位点)，缺省时取中心。 |
| `roi` | 通道内部的多边形。至少提供三个沿边界依次排列的顶点，多边形须有非零面积。 |

图片模式在终端输出各区域的人数和状态。普通视频模式仅在区域告警开始或解除时输出区域标识、帧号和人数，帧号从 1 开始。跟踪模式按不同的 Track ID 计数，在画面中显示区域内的 ID，并为同一区域的每组完整 ID 记录一次告警。例如 `[7, 12]` 重新进入同一区域仍是同组，`[7, 12, 18]` 会记录新的告警。

对接业务告警时，使用 `OccupancyResult::is_new_alarm()` 判断本次检测是否产生新告警。图片模式每张独立图片达到人数阈值时返回 `true`，普通视频仅在由正常切换到告警时返回 `true`，跟踪视频仅在本区域首次出现满足告警条件的完整 Track ID 组合时返回 `true`。`is_alarm_active()` 始终反映当前帧的人数状态，可用于持续显示告警颜色。两个方法均可独立于日志输出使用。

右上角标签包含 `People in ROI`、跟踪模式下的 `Track IDs` 和 `Candidates`。`Candidates` 通过 `is_new_alarm()` 判断，产生新告警时显示 `1`，否则显示 `0`；只要 `is_alarm_active()` 为 `true`，标签就显示 `ALARM`，区域轮廓和标签保持红色。因此首次告警会显示 `Candidates: 1 | ALARM`，同组人员持续占用通道时显示 `Candidates: 0 | ALARM`。

### 通行事件时间差

使用已确认的人体轨迹，以同一个框内定位点判断进区、过线和出区。程序在成功读取每帧后、推理前采集单调系统时间戳，各区域共用此时间戳来插值计算过线时刻。离线处理视频时，事件时间差反映程序取帧的实际间隔，会随处理速度变化。规则命中后，区域内每对通行会话输出一次 `CANDIDATE`，包含区域标识、帧号、前后 Track ID、命中规则和时间差。

通行事件时间差检测的处理流程如下。每帧根据轨迹更新参考事件和候选，同时维护区域的持续告警状态。

```mermaid
flowchart TD
    A[人体检测与 ByteTrack 跟踪] --> B[提取人体框定位点 anchor]
    B --> C[闸机观测区与轨迹采样]
    C --> D[提取进区、正向过线、出区等参考事件]
    D --> E[按 current_event 时刻排序并匹配相邻会话]
    E --> F{启用的时间差规则是否满足 any 或 all 条件}
    F -->|满足且首次命中该会话对| G[记录疑似尾随候选]
    F -->|其他情况| H[继续观测]
    G --> I[更新持续告警状态]
    H --> I
```

视频右上角每帧为时间差检测区域显示 `People in ROI` 和 `Candidates`。人数后附有区内人员的 `Track IDs`，按 ID 升序排列。定位点在 `tracking_roi` 内或边界上的已确认人员计入，同一 Track ID 每帧只计一次。`Candidates` 是本帧新命中的候选数。告警持续期间，区域轮廓和标签显示红色，并附有 `ALARM`。混合配置下，每个区域使用独立的状态行。

`PassageTimingResult::is_new_alarm()` 在本帧至少产生一个新候选时返回 `true`，告警详情可从 `candidates` 读取。`is_alarm_active()` 在本帧有新候选，或此前候选涉及的人员至少还有一人在观测区内时返回 `true`。短暂丢失的涉事轨迹在 `trajectory.max_sample_gap` 内继续保持告警，明确离区或观测超时后解除该人员的告警状态。`active_alarm_track_ids` 保存仍在持续告警的人员 ID，按 ID 升序排列，可能包含当前帧暂时丢失的人员。

例如，两人在 L2 命中时间差规则后，第一人离区、第二人仍在区内时继续显示红色。两人均离区后恢复正常。如果规则在两人均离区时首次命中（例如配置 `roi_exit`），命中帧仍显示红色，下一帧无其他活跃告警时恢复。持续状态与历史事件匹配窗口 `history_duration` 分别维护，一个告警会话对仍只产生一次新告警。两种检测方法均可使用 `is_new_alarm()` 上报事件、使用 `is_alarm_active()` 显示当前告警状态。

#### 通道几何和轨迹

以下字段均位于 `tailgating.<区域标识>.passage_timing` 下。区域选择 `passage_timing` 时，`geometry` 必须包含 `tracking_roi` 和完整的 `passage_axis`。其余几何字段按启用规则的 `previous_event` 和 `current_event` 决定。

闸机通道的几何布局示意如下。观测区覆盖入口、闸机机身和出口缓冲区，向下的箭头表示示例的通行轴方向。

```text
                  正常通行方向 ↓
          .-------------------------.
          :          ·              :
          :         ·               :  入口缓冲区
          :          ·              :
          + - - - - - - - - - - - - +  L1 入口线
          : ┌────┐    ·     ┌────┐  :
          : │刷卡│    ·     │    │  :
          : │    │    ·     │    │  :
          : │闸机│    ·     │闸机│  :
          : │机身├==========┤机身│  :  L2 通行线 / 物理挡板附近
          : │    │    ·     │    │  :
          : │    │    ·     │    │  :
          : └────┘    ·     └────┘  :
          + - - - - - - - - - - - - +  L3 出口线
          :           ·             :
          :            ·            :  出口缓冲区
          '-------------------------'
                       ↓

          虚线外框：Tracking ROI
          ·：同一人员不同时刻的定位点
          =：物理挡板附近的通行判定线
```

图中 L1、L2、L3 分别对应 `geometry.lines.entry`、`geometry.lines.pass` 和 `geometry.lines.exit`。示例可将观测区的下边配置为 `geometry.roi_exit_edge`，以区分穿过 L3 与实际离开观测区。

| 字段 | 何时必填 | 作用 |
| --- | --- | --- |
| `geometry.tracking_roi` | 始终必填。 | 通道观测区多边形，至少三个依次排列的顶点，面积须大于零。用于判断进入、离开及通道内的过线。 |
| `geometry.passage_axis.start` / `end` | 两个端点始终必填。 | 通行轴的入口端和出口端，使用两个不同的点。从 `start` 到 `end` 定义正向。 |
| `geometry.lines` | 启用的规则使用 L1、L2 或 L3 过线事件时必填。 | 可只填写用到的参考线。没有规则使用这三类事件时，可以省略或设为 `{}`。 |
| `geometry.lines.entry` | 任一启用规则的任一参考事件是 `entry_cross` 时必填。 | L1 入口线，正向穿越产生 `entry_cross`。 |
| `geometry.lines.pass` | 任一启用规则的任一参考事件是 `pass_cross` 时必填。 | L2 判定线，正向穿越产生 `pass_cross`。 |
| `geometry.lines.exit` | 任一启用规则的任一参考事件是 `exit_cross` 时必填。 | L3 出口参考线，正向穿越产生 `exit_cross`。 |
| `geometry.roi_exit_edge` | 任一启用规则的任一参考事件是 `roi_exit` 时必填。 | 观测区出口边的起点索引，从 0 开始。出口边连接该顶点和下一个顶点，最后一个顶点连接第一个。 |
| `anchor` | 可省略。 | 进区、过线和出区共用的人体框定位点。支持[预设名称或相对坐标](#人体框定位点)，缺省时取中心。 |
| `trajectory.max_sample_gap` | 可省略。 | 两次轨迹观测可用来插值过线的最大间隔，单位为秒，须大于零。默认 `0.5`，超过此间隔时从当前观测重新采样。 |

只用 `roi_enter` 比较进入观测区的间隔时，保留 `tracking_roi` 和 `passage_axis` 即可。人员可以从任意边进区。只比较 `roi_exit` 时，再加上 `roi_exit_edge` 即可。

将 `time_detection.enabled` 设为 `false` 时，两个基础字段仍必填，`lines` 和 `roi_exit_edge` 可以省略。已填写的参考线和出口边仍会校验并绘制。参考线须提供两个位于观测区内或边界上的端点，参考线和出口边都须横跨通行方向。

以示例的 L2–L2、L3–L3 两条启用规则为例，几何配置只需基础字段加上 `lines.pass` 和 `lines.exit`。可以省略 `lines.entry` 和 `roi_exit_edge`。示例中的 `gate_a` 当前选择 `roi_occupancy`，其预留的 `passage_timing.geometry` 会在切换到 `passage_timing` 时读取。[示例配置](models/metadata.json)

##### 通行轴与正向过线

`passage_axis` 用 `end - start` 确定从入口到出口的方向。程序用同一 Track ID 前后两次有效观测的定位点检查 L1、L2 和 L3。正向过线须同时满足以下条件。

1. 定位点的位移在通行轴方向上的投影大于 0。
2. 定位点从参考线的上游侧或线上移动到下游侧。上下游由通行轴方向确定。
3. 轨迹与参考线的交点落在有限线段上，且位于 `tracking_roi` 内或边界上。

示例中 `start = [0.639, 0.440]`、`end = [0.639, 0.855]`，所以画面向下为正向。定位点从上往下穿过水平的 L2 会产生 `pass_cross`。平移通行轴只会移动画面中的箭头，交换 `start` 和 `end` 会反转判定正向。指定出口边的 `roi_exit` 也使用通行轴做正向检查。[示例配置](models/metadata.json)

##### L3 参考线与 ROI 出口边

- `lines.exit` 定义 L3。人体框定位点正向穿过这条线时产生 `exit_cross`，适合比较两人通过同一出口参考线的间隔。
- `roi_exit_edge` 指定观测区的哪一条边是出口。人体框定位点沿通行方向穿过该边、从区域内到达区域外时产生 `roi_exit`，适合比较两人实际从出口离开观测区的间隔。指定出口边可以区分正向离开、侧向离开和入口折返。

示例中 L3 位于 `y = 0.851`。`roi_exit_edge: 2` 指向索引为 `2` 的顶点，也就是列表中的第三个顶点。它与第四个顶点组成 `y = 0.905` 处的观测区下边。人员可能已经穿过 L3，此时仍在观测区内。

#### 时间差规则

| `tailgating.<区域标识>.passage_timing.time_detection` 下的字段 | 作用 |
| --- | --- |
| `enabled` | 是否生成时间差候选，默认 `true`。设为 `false` 时仍可在视频中查看通道和参考线。 |
| `rule_mode` | `any`（默认）表示同一对会话至少命中一条启用规则即可，`all` 表示同一对会话须命中全部启用规则。 |
| `history_duration` | 参与匹配的事件向前保留多久，单位为秒，须大于零。默认 `10.0`。 |
| `rules` | 规则数组。开启时间差检测时至少提供一条启用的规则。 |
| `rules[].name` | 日志中的规则名。启用的规则名称须非空且唯一。 |
| `rules[].enabled` | 是否启用该规则，默认 `true`。 |
| `rules[].previous_event` | 前方通行会话取哪个时刻用于计算时间差，见[参考事件](#参考事件)。 |
| `rules[].current_event` | 后方通行会话取哪个时刻，取值与 `previous_event` 相同。每条规则按此事件的发生顺序配对相邻会话。 |
| `rules[].min_interval` | 时间差阈值，单位为秒。后方参考事件的时间减去前方参考事件的时间，结果严格小于此值时命中。 |

##### 参考事件

以下时刻都以人体框的 `anchor` 为准。作为 `previous_event` 时取前方人员的事件时刻，作为 `current_event` 时取后方人员的事件时刻。

| 可选值 | 取哪个时刻 | 所需几何配置 |
| --- | --- | --- |
| `roi_enter` | 从 `tracking_roi` 外进入区内的时刻，可以从任意一条边进入。首次观测已在区内时，要等后续实际进区才会记录此事件。 | `geometry.tracking_roi` |
| `entry_cross` | 正向穿过 L1 入口线的时刻。可用于比较两人通过指定入口的间隔。 | `geometry.lines.entry` |
| `pass_cross` | 正向穿过 L2 判定线的时刻。可用于比较两人通过通道内同一判定位置的间隔。 | `geometry.lines.pass` |
| `exit_cross` | 正向穿过 L3 出口参考线的时刻。穿过 L3 后仍可能位于观测区内。 | `geometry.lines.exit` |
| `roi_exit` | 沿正向穿出指定出口边、从观测区内到达区外的时刻。 | `geometry.roi_exit_edge` |

每条规则先按所有会话的 `current_event` 时刻排序并取相邻会话，再用后方人员的 `current_event` 时刻减去前方人员的 `previous_event` 时刻。两个参考事件都须在历史窗口内，缺失时可等待后续观测。

下面的示意时间轴对比两名人员在同一通道上的参考事件时刻。

```text
时间(s)     0        1        2        3        4        5
            |--------|--------|--------|--------|--------|
A           ●--------●--------●--------●
          ROI入口    L1       L2       L3
                              :        :
                              +-- 1s --+  L2-L2 时间差
                                       :
B                    ●--------●--------●--------●
                   ROI入口    L1       L2       L3

A:L2 = 2s     B:L2 = 3s     Δt(L2,L2) = 1s
A:L3 = 3s     B:L3 = 4s     Δt(L3,L3) = 1s
A:L3 = 3s     B:L2 = 3s     Δt(L3,L2) = 0s
```

时间差使用后人参考事件时刻减去前人参考事件时刻。图中 L2–L2 和 L3–L3 的时间差都恰好为 1 秒，当 `min_interval` 为 `1.0` 时均不命中。

| `previous_event` | `current_event` | 规则含义 |
| --- | --- | --- |
| `pass_cross` | `pass_cross` | 示例的 `pass_interval`。两人正向过 L2 的间隔严格小于 1 秒时命中。 |
| `exit_cross` | `exit_cross` | 示例的 `exit_interval`。两人正向过 L3 的间隔严格小于 1 秒时命中。 |
| `exit_cross` | `pass_cross` | 示例的 `passage_overlap`，默认关闭。启用后按两人经过 L2 的先后配对，等前人的 L3 时刻和后人的 L2 时刻都记录后再比较。若后人过 L2 时前人尚未过 L3，时间差为负，命中 0 秒阈值。例如前人过 L3 为 10.4 秒，后人过 L2 为 10.0 秒，时间差为 −0.4 秒。 |

示例配置启用了前两条规则。时间差规则的完整配置见 [metadata.json](models/metadata.json)。

##### 两人都从指定出口离开后再报告

把该区域的 `time_detection` 替换为下面的对象，并在 `geometry` 中保留 `lines.pass`、`lines.exit`，将 `roi_exit_edge` 指向实际出口边。仓库示例中的出口边索引为 `2`。

```json
{
    "enabled": true,
    "rule_mode": "all",
    "history_duration": 10.0,
    "rules": [
        {
            "name": "pass_interval",
            "previous_event": "pass_cross",
            "current_event": "pass_cross",
            "min_interval": 1.0
        },
        {
            "name": "exit_interval",
            "previous_event": "exit_cross",
            "current_event": "exit_cross",
            "min_interval": 1.0
        },
        {
            "name": "roi_exit_interval",
            "previous_event": "roi_exit",
            "current_event": "roi_exit",
            "min_interval": 1.0
        }
    ]
}
```

同一对通行会话在 L2、L3 和 ROI 出口边的三处时间差都严格小于 1 秒，才会报告一次候选。两人都过了 L3，但其中一人折回入口或从侧边离开时，该人缺少 `roi_exit`，这对会话不会报告。

下图对比两人从指定出口离开与其中一人递送物品后折返的情况。通行路径为示意，仅用于解释要求两人都有 `roi_exit` 的配置。

```text
       两人通过指定出口                递东西后离开
       A、B 均完成                  仅 A 完成通行

    .---------------.            .---------------.
    :   A↓   B↓     :            :   A↓     B↓   :
    +---------------+ L1         +---------------+ L1
    :   ·     ·     :            :   ·      ·    :
    :   ·     ·     :            :   ·     ↗·    :
    :   ·     ·     :            :   · ←递东西   :
    +===============+ L2         +===============+ L2
    :   ·     ·     :            :   ·           :
    :   ·     ·     :            :   ·           :
    +---------------+ L3         +---------------+ L3
    :   ·     ·     :            :   ·           :
    '---------------'            '---------------'  ROI 出口边
        A↓    B↓                     A↓
                                      B 折返至入口侧

    A、B 均有 roi_exit            仅 A 有 roi_exit
    可匹配 roi_exit 规则          缺少 B 的 roi_exit，规则未命中
```

如果还要确认两人都从 L1 进入，在 `geometry.lines.entry` 配置入口线，并添加一条前后参考事件均为 `entry_cross` 的规则。首次有效观测已在 L1 下游的人员会因缺少入口事件而无法命中这条规则。

中途后退后又正向穿出指定出口的人仍可能满足全部规则。若要排除这类轨迹，需要额外检测后退行为。

### 人体框定位点

在每个区域的方法参数中设置 `anchor`，例如 `tailgating.gate_a.roi_occupancy.anchor` 或 `tailgating.gate_b.passage_timing.anchor`。自定义值采用 `[alpha, beta]`，分别表示从框左边和顶部起算的宽度、高度比例，取值为 `[0, 1]`。例如 `[0.5, 0.65]` 表示水平居中、从框顶部向下 65% 的位置。

以下示意图展示三个常用定位点以及任意相对定位点的几何含义。

```text
             α=0         α=0.5         α=1
               ┌───────────●───────────┐ β=0
               │        顶部中心       │
               │                       │
               │           │           │
               ├───────────●───────────┤ β=0.5
               │         中心点        │
               │           │           │
               │                       │
               └───────────●───────────┘ β=1
                        底部中心

        左上角 (0,0)             右下角 (1,1)
```

设原图检测框左上角为 `(x_min, y_min)`，宽高为 `w`、`h`，则任意定位点的像素坐标为 `px = x_min + αw`、`py = y_min + βh`。

```text
        x_min             px
          ┌───────────────┬────────┐ y_min
          │               :        │
          │               :        │
          ├ - - - - - - - ●        │ py
          │                        │
          └────────────────────────┘
          <------- αw ---->

          py - y_min = βh
```

| 预设名称 | 框内相对坐标 |
| --- | --- |
| `top_left`、`top_center`、`top_right` | `[0, 0]`、`[0.5, 0]`、`[1, 0]` |
| `left_center`、`center`、`right_center` | `[0, 0.5]`、`[0.5, 0.5]`、`[1, 0.5]` |
| `bottom_left`、`bottom_center`、`bottom_right` | `[0, 1]`、`[0.5, 1]`、`[1, 1]` |

### 完整的 metadata.json

```json
{
    "version": 2,
    "detect": {
        "stride": 32,
        "task": "detect",
        "model_path": "../../../models/yolo11n.onnx",
        "conf_threshold": 0.2,
        "nms_threshold": 0.5,
        "batch": 1,
        "imgsz": [
            640,
            640
        ],
        "names": {
            "0": "person",
            "1": "bicycle",
            "2": "car",
            "3": "motorcycle",
            "4": "airplane",
            "5": "bus",
            "6": "train",
            "7": "truck",
            "8": "boat",
            "9": "traffic light",
            "10": "fire hydrant",
            "11": "stop sign",
            "12": "parking meter",
            "13": "bench",
            "14": "bird",
            "15": "cat",
            "16": "dog",
            "17": "horse",
            "18": "sheep",
            "19": "cow",
            "20": "elephant",
            "21": "bear",
            "22": "zebra",
            "23": "giraffe",
            "24": "backpack",
            "25": "umbrella",
            "26": "handbag",
            "27": "tie",
            "28": "suitcase",
            "29": "frisbee",
            "30": "skis",
            "31": "snowboard",
            "32": "sports ball",
            "33": "kite",
            "34": "baseball bat",
            "35": "baseball glove",
            "36": "skateboard",
            "37": "surfboard",
            "38": "tennis racket",
            "39": "bottle",
            "40": "wine glass",
            "41": "cup",
            "42": "fork",
            "43": "knife",
            "44": "spoon",
            "45": "bowl",
            "46": "banana",
            "47": "apple",
            "48": "sandwich",
            "49": "orange",
            "50": "broccoli",
            "51": "carrot",
            "52": "hot dog",
            "53": "pizza",
            "54": "donut",
            "55": "cake",
            "56": "chair",
            "57": "couch",
            "58": "potted plant",
            "59": "bed",
            "60": "dining table",
            "61": "toilet",
            "62": "tv",
            "63": "laptop",
            "64": "mouse",
            "65": "remote",
            "66": "keyboard",
            "67": "cell phone",
            "68": "microwave",
            "69": "oven",
            "70": "toaster",
            "71": "sink",
            "72": "refrigerator",
            "73": "book",
            "74": "clock",
            "75": "vase",
            "76": "scissors",
            "77": "teddy bear",
            "78": "hair drier",
            "79": "toothbrush"
        },
        "channels": 3,
        "end2end": false
    },
    "track": {
        "max_time_lost": 60,
        "track_high_thresh": 0.3,
        "track_low_thresh": 0.2,
        "new_track_thresh": 0.3,
        "high_match_thresh": 0.8,
        "low_match_thresh": 0.5,
        "unconfirmed_match_thresh": 0.8,
        "min_hits": 3
    },
    "tailgating": {
        "gate_a": {
            "enabled": true,
            "method": "roi_occupancy",
            "roi_occupancy": {
                "anchor": "center",
                "roi": [
                    [0.406, 0.449],
                    [0.558, 0.449],
                    [0.558, 0.857],
                    [0.406, 0.857]
                ]
            },
            "passage_timing": {
                "anchor": "center",
                "geometry": {
                    "tracking_roi": [[0.410, 0.405], [0.557, 0.405], [0.559, 0.905], [0.406, 0.905]],
                    "passage_axis": {"start": [0.484, 0.440], "end": [0.484, 0.855]},
                    "lines": {
                        "entry": [[0.415, 0.455], [0.553, 0.455]],
                        "pass": [[0.415, 0.675], [0.554, 0.675]],
                        "exit": [[0.413, 0.851], [0.555, 0.851]]
                    },
                    "roi_exit_edge": 2
                },
                "trajectory": {"max_sample_gap": 0.5},
                "time_detection": {
                    "enabled": true,
                    "rule_mode": "any",
                    "history_duration": 10.0,
                    "rules": [
                        {
                            "name": "pass_interval",
                            "enabled": true,
                            "previous_event": "pass_cross",
                            "current_event": "pass_cross",
                            "min_interval": 1.0
                        },
                        {
                            "name": "exit_interval",
                            "enabled": true,
                            "previous_event": "exit_cross",
                            "current_event": "exit_cross",
                            "min_interval": 1.0
                        },
                        {
                            "name": "passage_overlap",
                            "enabled": false,
                            "previous_event": "exit_cross",
                            "current_event": "pass_cross",
                            "min_interval": 0.0
                        }
                    ]
                }
            }
        },
        "gate_b": {
            "enabled": true,
            "method": "passage_timing",
            "roi_occupancy": {
                "anchor": "center",
                "roi": [
                    [0.591, 0.449],
                    [0.712, 0.449],
                    [0.712, 0.857],
                    [0.591, 0.857]
                ]
            },
            "passage_timing": {
                "anchor": "center",
                "geometry": {
                    "tracking_roi": [[0.565, 0.405], [0.712, 0.405], [0.714, 0.905], [0.561, 0.905]],
                    "passage_axis": {"start": [0.639, 0.440], "end": [0.639, 0.855]},
                    "lines": {
                        "entry": [[0.570, 0.455], [0.708, 0.455]],
                        "pass": [[0.570, 0.675], [0.709, 0.675]],
                        "exit": [[0.568, 0.851], [0.710, 0.851]]
                    },
                    "roi_exit_edge": 2
                },
                "trajectory": {"max_sample_gap": 0.5},
                "time_detection": {
                    "enabled": true,
                    "rule_mode": "any",
                    "history_duration": 10.0,
                    "rules": [
                        {
                            "name": "pass_interval",
                            "enabled": true,
                            "previous_event": "pass_cross",
                            "current_event": "pass_cross",
                            "min_interval": 1.0
                        },
                        {
                            "name": "exit_interval",
                            "enabled": true,
                            "previous_event": "exit_cross",
                            "current_event": "exit_cross",
                            "min_interval": 1.0
                        },
                        {
                            "name": "passage_overlap",
                            "enabled": false,
                            "previous_event": "exit_cross",
                            "current_event": "pass_cross",
                            "min_interval": 0.0
                        }
                    ]
                }
            }
        }
    }
}
```

## 核心代码讲解

### 目标检测和跟踪

参考 [main.cpp](main.cpp) 中的 `track_video` 函数。推理接口位于 [openvino_yolo11_det_inference.hpp](src/yolo/openvino_yolo11_det_inference.hpp)，两个推理版本共同使用 [demo_backend.hpp](src/yolo/demo_backend.hpp) 中的调用方式，跟踪器位于 [BYTETracker.h](src/ByteTrack/BYTETracker.h)。

#### 初始化推理器及跟踪器

在处理一个视频前初始化一次推理器和跟踪器。`enable_multi_class_tracking` 为 `false` 时所有检测类别共用一个跟踪器，为 `true` 时每个配置类别独立创建一个跟踪器。

```cpp
#include <map>
#include <vector>
#include "global_funcs.hpp"
#include "yolo/demo_backend.hpp"
#include "ByteTrack/BYTETracker.h"
#include "utils/functions.hpp"

const auto config = Global::read_config("../../../models/metadata.json");
const bool enable_multi_class_tracking = true;

// 初始化 OpenVINO 推理器
auto inference = demo::make_inference(config.detect_config);

// 初始化跟踪器
const auto make_tracker = [&config]() {
    const auto &track = config.track_config;
    return ByteTrack::BYTETracker{
        track.max_time_lost,
        track.track_high_thresh,
        track.track_low_thresh,
        track.new_track_thresh,
        track.high_match_thresh,
        track.low_match_thresh,
        track.unconfirmed_match_thresh,
        track.min_hits};
};

std::map<int, ByteTrack::BYTETracker> trackers;
if (!enable_multi_class_tracking)
{
    trackers.emplace(0, make_tracker());
}
else
{
    for (const auto &[id, name] : config.detect_config.classes)
    {
        trackers.emplace(id, make_tracker());
    }
}
```

在只依赖 OpenVINO 推理器的业务程序中，也可以直接构造 `yolo::OpenvinoYolo11DetInference`。其构造参数依次是 `config.detect_config.model_path`、`config.detect_config.model_input_shape` 和 `config.detect_config.classes`，推理入口为 `inference.infer(image, conf_threshold, nms_threshold)`。推理器及跟踪器在对象生命周期结束时释放资源。

#### 每帧目标检测及结果结构

`frame` 是 OpenCV 读取的原始 BGR 视频帧，`frame_count` 为当前视频从 0 开始的帧索引。OpenVINO 推理器内部根据模型输入尺寸等比例缩放图像，在右侧和下方填充，再使用预处理接口完成 BGR 到 RGB 和归一化转换。推理后进行置信度筛选、按类别 NMS，并将检测框还原到原图像素坐标。

```cpp
// 每次成功读取当前帧后执行
auto detect_boxes = demo::infer(inference, frame, config.detect_config);
for (auto &box : detect_boxes)
{
    box.frame_id = frame_count;
}
```

检测结果及后续跟踪结果均使用 [YoloDetectBox](src/global_vars.hpp) 结构。

```cpp
struct YoloDetectBox
{
    int class_id;               // 类别 ID
    std::string class_name;     // 类别名称
    float confidence;           // 置信度
    int left;                   // 左上角 x 坐标
    int top;                    // 左上角 y 坐标
    int right;                  // 右下角 x 坐标
    int bottom;                 // 右下角 y 坐标
    std::uint64_t track_id = 0;  // 跟踪 ID，0 表示尚未跟踪
    std::uint64_t frame_id = 0;  // 视频帧索引，从 0 开始
};
```

尾随检测日志和视频中的 `frame_number` 从 1 开始，与此处的 `frame_id` 相差 1。

#### 将检测框送入 ByteTrack

类的实例成员统一使用 `name_` 后缀，例如 `tracklet.track_id_`、`tracklet.tlwh_` 和 `inference.classes_`。配置和数据结构的字段如 `YoloDetectBox::track_id` 继续使用原名称。

根据跟踪模式将检测框转换为 `ByteTrack::Object`，然后逐个调用已创建的跟踪器。每帧均调用 `update()`，包括对应类别没有检测框的帧，以便更新丢失轨迹和生命周期。

```cpp
std::map<int, std::vector<ByteTrack::Object>> objects_by_tracker;
for (std::size_t i = 0; i < detect_boxes.size(); ++i)
{
    const auto &box = detect_boxes[i];
    const int tracker_id = enable_multi_class_tracking ? box.class_id : 0;

    objects_by_tracker[tracker_id].push_back(ByteTrack::Object{
        static_cast<int>(i),
        box.class_id,
        box.confidence,
        cv::Rect_<float>(
            static_cast<float>(box.left),
            static_cast<float>(box.top),
            static_cast<float>(box.right - box.left),
            static_cast<float>(box.bottom - box.top))});
}

std::vector<Global::YoloDetectBox> track_boxes;
for (auto &[tracker_id, tracker] : trackers)
{
    std::vector<ByteTrack::STrack> tracklets, lost_tracklets, removed_tracklets;
    tracker.update(objects_by_tracker[tracker_id], tracklets,
                   lost_tracklets, removed_tracklets);

    // 将当前帧已确认的轨迹转换为统一的检测框格式
    for (const auto &tracklet : tracklets)
    {
        Global::YoloDetectBox box;
        box.track_id = tracklet.track_id_;
        box.class_id = tracklet.class_id_;
        box.class_name = inference.classes_[box.class_id];
        box.confidence = tracklet.score_;
        box.left = static_cast<int>(tracklet.tlwh_[0]);
        box.top = static_cast<int>(tracklet.tlwh_[1]);
        box.right = static_cast<int>(tracklet.tlwh_[0] + tracklet.tlwh_[2]);
        box.bottom = static_cast<int>(tracklet.tlwh_[1] + tracklet.tlwh_[3]);
        box.frame_id = frame_count;
        track_boxes.push_back(box);
    }
}

detect_utils::draw_detected_object(frame, track_boxes);
```

`tracklets` 是当前帧已确认的轨迹，`lost_tracklets` 是暂时丢失的轨迹，`removed_tracklets` 是永久移除的轨迹。如果业务程序按 Track ID 保存历史框、过线状态等数据，应在轨迹永久移除时释放相应数据。`track_boxes` 可直接传给[尾随检测接口](#尾随检测接口)。

### 资源释放与重新初始化

推理器、`ByteTrack::BYTETracker` 和 `tailgating::RegionDetectors` 都支持通过 C++ 对象生命周期管理资源。局部对象离开作用域时自动析构，使用智能指针时可调用 `reset()` 主动销毁实例。

在其他程序中集成时，应先停止该实例的帧处理并等待相关线程结束，再释放或重新初始化。单个实例的推理、更新和销毁需要由调用方串行执行。

OpenVINO 的编译模型和推理请求由推理器持有，析构时自动释放。直接调用 `init_model(model_path, input_shape)` 可重新加载模型，只有新模型编译和推理请求创建成功后才替换旧资源；失败时抛出异常，旧模型仍可用。类别映射发生变化时重新构造推理器。

更换视频流、机位、跟踪参数或尾随区域配置时，清空并重新创建对应的跟踪器和尾随检测器。这样会清除轨迹、卡尔曼滤波状态、历史通行事件及告警记录。新视频的帧号从 1 开始，时间戳在同一视频流内严格递增。跟踪 ID 在进程内独立递增，重建跟踪器时仍保持全局唯一。

下面以同一个模型配置重新初始化整个处理流程为例，`make_tracker` 沿用上文的初始化函数。

```cpp
#include <memory>
#include <optional>
#include "tailgating/region_detectors.hpp"

std::unique_ptr<demo::Inference> inference;
std::optional<ByteTrack::BYTETracker> tracker;
std::optional<tailgating::RegionDetectors> regions;

const auto initialize = [&]() {
    // 此时上一轮帧处理已经结束。
    regions.reset();
    tracker.reset();
    inference.reset();

    inference.reset(new demo::Inference(demo::make_inference(config.detect_config)));
    tracker.emplace(make_tracker());
    regions.emplace(config.tailgating_regions, &std::cout);
};

initialize();
// 处理第一个视频流
initialize();
// 处理下一个视频流
```

`RegionDetectors` 的可选日志流由调用方持有，生命周期必须覆盖检测器实例。`cv::Mat`、`cv::VideoCapture` 和 `cv::VideoWriter` 也会在析构时释放相应资源；需要提前关闭视频时可调用 `release()`。

### 过滤目标框

参考 [main.cpp](main.cpp) 的 `predict_image` 函数以及 [point_polygon_test.hpp](src/utils/point_polygon_test.hpp)。目标检测后可以按区域过滤检测框，再进行绘制或跟踪。

下面的示例使用已取得的 `detect_boxes` 和原始图像 `frame`，按原图像素坐标定义多边形。

```cpp
#include "utils/point_polygon_test.hpp"

std::vector<cv::Point> polygon = {
    cv::Point(0, 200),
    cv::Point(600, 700),
    cv::Point(50, 1000),
    cv::Point(250, 800),
    cv::Point(100, 700)};

auto inside_boxes = detect_utils::filter_boxes_by_polygon(detect_boxes, polygon);
std::cout << "inside_boxes num = " << inside_boxes.size() << std::endl;

cv::Mat draw_image = frame.clone();
detect_utils::draw_closed_polygon(draw_image, polygon);
detect_utils::draw_detected_object(draw_image, inside_boxes);
```

默认保留检测框中心落在多边形内部或边界上的目标。`filter_boxes_by_polygon` 的第三个参数控制保留内部还是外部目标，第四个参数 `FilterLocation` 指定框内用于判定的预设位置。若需要自定义定位点，可调用 `box_polygon_test` 的 `BoxAnchor` 重载。

跟踪视频也支持[重叠过滤接口](src/utils/functions.hpp) `filter_target_on_ref()`。启用 `filter_person_on_bicycle` 后，程序在 ByteTrack 前按照 `target_id`、`ref_id` 和 `threshold` 筛选检测框。`use_ioa = true` 时采用交集面积与目标框面积之比，否则采用 IoU。调用示例与 `track_video` 中的处理一致。

```cpp
const auto &filter = config.filter_person_on_bicycle_config;
if (filter.enable)
{
    detect_boxes = detect_utils::filter_target_on_ref(
        detect_boxes, filter.target_id, filter.ref_id,
        filter.threshold, filter.use_ioa);
}
```

### 视频过线计数

`track_video --line-detection` 使用 `main.cpp` 中 `detect_points` 定义的线段和 `in_direction` 指定的进区方向。示例线段端点为 `(500, 500)` 和 `(1420, 500)`，进区方向为 `Global::Direction::DOWN`。程序保存每个 Track ID 最近 30 个检测框，利用轨迹起点、终点和检测线的相交关系判断方向。计数后维护该轨迹的相交状态，避免连续重复计数；轨迹永久移除时清理其历史记录。输出画面标注 `in_number` 和 `out_number`，实际机位的检测线坐标和进区方向应按输入视频调整。

### 尾随检测接口

核心接口见 [RoiOccupancy](src/tailgating/roi_occupancy.hpp)、[PassageTiming](src/tailgating/passage_timing.hpp) 和 [RegionDetectors](src/tailgating/region_detectors.hpp)。

两种检测器都支持 C++17，可以直接在业务程序中调用。检测器接收 YOLO 或 ByteTrack 的输出，调用检测方法即可取得结果，需要显示时再调用绘制方法。

#### 公共接口和输入约定

```cpp
#include <algorithm>
#include <chrono>
#include <iostream>
#include <variant>
#include "global_funcs.hpp"
#include "tailgating/roi_occupancy.hpp"
#include "tailgating/passage_timing.hpp"
#include "tailgating/region_detectors.hpp"
```

| 参数 | 含义 |
| --- | --- |
| `image_size` | 原始图片或视频帧尺寸，通常通过 `image.size()` 或 `frame.size()` 获取。时间差检测要求宽、高至少为 2 像素。 |
| `boxes` / `detect_boxes` | 当前帧的 `std::vector<Global::YoloDetectBox>` 普通检测结果。 |
| `track_boxes` | 当前帧已确认的 `std::vector<Global::YoloDetectBox>` 跟踪结果，有效 `track_id` 须非 0。同一个人连续帧应使用相同 ID。 |
| `frame_number` | 当前视频帧序号，从 1 开始，用于日志及定位告警帧。 |
| `timestamp_seconds` | 取帧时刻的 `double` 单调时间戳，单位为秒。时间差检测要求非负且逐帧严格递增，区域人数检测可省略此参数。 |
| `log` | 可选 `std::ostream*`，传入 `&std::cout` 或文件流指针可输出日志，传入 `nullptr` 时可只取得结果。日志流须在检测器整个生命周期内有效。 |
| `region_id` | 区域标识，显示在日志和画面标签上。 |
| `label_y` | 右上角标签距画面顶部的像素偏移，默认 `0`；绘制多个区域时可使用 `0`、`32`、`64` 等值。 |

人体框使用原图像素坐标 `left`、`top`、`right`、`bottom`，`class_name` 为 `person` 的目标才参与尾随检测。ROI、多边形参考线等配置使用原图归一化坐标。

每个视频流的每个安检区域应创建一个检测器实例，并在逐帧处理中持续使用，以保存告警去重、通行事件等状态。处理空检测框或空跟踪框的帧时也应调用检测方法，以便更新告警或清理超时观测。切换到新的独立视频时重新创建检测器。

以下示例先读取 [metadata.json](models/metadata.json) 中的区域配置，假定程序在 `out/build/x64-release` 下运行。后续代码中的 `image`、`frame`、检测框及跟踪框由业务程序提供，`draw` 为调用方决定是否绘制的布尔变量。

```cpp
const auto config = Global::read_config("../../../models/metadata.json");
```

直接构造单个检测器时须选择与区域 `method` 一致的配置类型，并确认区域已启用。禁用区域不会出现在 `config.tailgating_regions` 中，可先使用 `find(region_id)` 判断区域是否存在。多区域或可能切换检测方法的场景可以直接使用下文的 `RegionDetectors`。

#### 区域人数检测（RoiOccupancy）

##### 代码解释

适合静态图片、普通视频和跟踪视频中判断同一时刻的通道占用人数。创建时传入 `RoiOccupancyConfig`，区域配置包括归一化多边形 `roi` 和人体框定位点 `anchor`。

```cpp
const auto &roi_config = std::get<tailgating::RoiOccupancyConfig>(
    config.tailgating_regions.at("gate_a"));
tailgating::RoiOccupancy occupancy(roi_config, nullptr, "gate_a");
```

若业务程序直接维护 ROI 坐标，也可以使用 `RoiOccupancy(normalized_roi, log, anchor, region_id)` 构造，其中后三个参数可省略，定位点默认取框中心。

| 主要方法 | 使用场景及返回值 |
| --- | --- |
| `enabled()` | 检查是否配置通道区域，返回 `bool`。 |
| `detect_image(image_size, boxes)` | 检测单张图片，按人体框计数，每张图片独立判断新告警。 |
| `detect_video_frame(image_size, boxes, frame_number)` | 处理普通视频的一帧，人数首次从少于 2 人变为至少 2 人时产生新告警。 |
| `detect_tracked_frame(image_size, track_boxes, frame_number, timestamp_seconds = 0.0)` | 处理跟踪视频的一帧，按不同 Track ID 计数，同一完整 ID 组合只产生一次新告警。 |
| `draw_occupancy(image, result, label_y = 0)` | 根据检测结果绘制通道轮廓、人数、Track ID、新告警数量和持续告警状态，调用是可选的。 |

三个检测方法均返回 `std::optional<tailgating::OccupancyResult>`。区域为空、检测器未启用时返回 `std::nullopt`，启用后即使人数为 0 也会返回有效结果。

分别在单张图片、普通视频或跟踪视频的处理位置选择对应方法，以下三种调用方式独立使用。

```cpp
// 单张图片
const auto image_result = occupancy.detect_image(image.size(), detect_boxes);

// 普通视频：每处理一帧调用一次
const auto video_result = occupancy.detect_video_frame(
    frame.size(), detect_boxes, frame_number);

// 跟踪视频：每处理一帧调用一次
const auto tracked_result = occupancy.detect_tracked_frame(
    frame.size(), track_boxes, frame_number);
```

`OccupancyResult` 的主要成员及方法如下。

| 成员或方法 | 含义 |
| --- | --- |
| `people_count` | 当前帧区域内人数。 |
| `track_ids` | 当前帧区域内有效的 Track ID，升序且无重复；普通图片和视频检测时为空。 |
| `is_alarm_active()` | 当前区域内至少有两人时为 `true`，可用于持续告警状态。 |
| `is_new_alarm()` | 本次检测产生新告警时为 `true`，可用于一次性上报告警。 |

例如，在跟踪视频中取得结果后，可以读取人数、上报新告警，并按需绘制。

```cpp
if (tracked_result)
{
    const auto &result = *tracked_result;
    std::cout << "People: " << result.people_count
              << ", alarm active: " << result.is_alarm_active() << '\n';

    if (result.is_new_alarm())
    {
        // 上报一次新告警，可附带 result.track_ids。
    }
    if (draw)
    {
        occupancy.draw_occupancy(frame, result);
    }
}
```

##### 持续告警逻辑

| 方法                | 作用                                               |
| ------------------- | -------------------------------------------------- |
| `is_new_alarm()`    | 判断当前帧是否产生新告警，用于告警上报。           |
| `is_alarm_active()` | 判断当前是否处于持续告警状态，用于绘制和状态显示。 |

假设在跟踪模式下，人员 A、B 触发了区域人数告警：

| 状态                                 | `is_alarm_active()` | `is_new_alarm()` |
| ------------------------------------ | ------------------- | ---------------- |
| 首次触发告警                         | true                | true             |
| A、B 均在区域内                      | true                | false            |
| A 离开，B 仍在区域内                 | false               | false            |
| A、B 均已离开                        | false               | false            |
| A、B 再次同时进入区域                | true                | false            |
| A、B、C 同时在区域内，首次出现该组合 | true                | true             |

人员短暂丢失时，按照当前帧实际检测到的有效 Track ID 数量判断，人数少于 2 人时立即解除持续告警。

#### 通行事件时间差（PassageTiming）

##### 代码解释

适合已有稳定 Track ID、需要根据通行时刻差判断尾随的视频流。`PassageTimingConfig` 包含观测区、通行轴、参考线、时间差规则、人体框定位点及时间窗口；具体字段见[通道几何和轨迹](#通道几何和轨迹)和[时间差规则](#时间差规则)。

```cpp
const auto &timing_config = std::get<tailgating::PassageTimingConfig>(
    config.tailgating_regions.at("gate_b"));
tailgating::PassageTiming passage_timing(timing_config, nullptr, "gate_b");
```

| 主要方法 | 使用场景及返回值 |
| --- | --- |
| `enabled()` | 检查是否配置观测区，返回 `bool`。 |
| `detect_tracked_frame(image_size, track_boxes, frame_number, timestamp_seconds)` | 使用当前跟踪帧更新通行会话、过线时间及告警，返回 `std::optional<PassageTimingResult>`。 |
| `draw_occupancy(image, result, label_y = 0)` | 按当前告警状态绘制观测区、通行轴、参考线及右上角状态标签，调用是可选的。 |

观测区为空时，检测方法返回 `std::nullopt`。尺寸或时间戳无效、时间戳未严格递增时，会抛出 `std::invalid_argument`。将 `time_detection.enabled` 设为 `false` 后仍可取得人数和 Track ID 并绘制几何信息。

时间差检测需要相邻有效观测，因此应在每次成功取帧后、YOLO 推理前采集时间戳。与 demo 一致，可使用 `std::chrono::steady_clock` 计算相对于当前视频流起始时刻的秒数。

```cpp
// 在视频流初始化时执行一次。
using FrameClock = std::chrono::steady_clock;
const auto stream_start = FrameClock::now();
auto frame_timestamp = stream_start;

// 每次成功取帧后、推理前执行。
frame_timestamp = std::max(FrameClock::now(), frame_timestamp + FrameClock::duration{1});
const double timestamp_seconds =
    std::chrono::duration<double>(frame_timestamp - stream_start).count();
```

`PassageTimingResult` 的主要成员及方法如下。

| 成员或方法 | 含义 |
| --- | --- |
| `people_count` | 当前帧观测区内已确认的人数。 |
| `track_ids` | 当前帧观测区内的 Track ID，升序且无重复。 |
| `active_alarm_track_ids` | 持续告警所涉及的人员 ID，可能包含 `max_sample_gap` 内暂时丢失的轨迹。 |
| `candidates` | 本帧首次命中的告警候选，每个候选包含前后会话 ID、前后 Track ID 以及命中的 `matches` 规则列表。 |
| `is_alarm_active()` | 当前有新候选或此前候选仍存在持续告警人员时为 `true`。 |
| `is_new_alarm()` | 本帧有首次命中的候选时为 `true`。 |

在取得已确认的跟踪结果后调用检测方法，可从候选中直接取得告警的前后人员以及时间差。`match.previous_seconds` 和 `match.current_seconds` 分别是规则的两个参考事件时刻，`match.interval_seconds()` 返回后者减去前者，单位均为秒。

```cpp
if (const auto tracked_result = passage_timing.detect_tracked_frame(
        frame.size(), track_boxes, frame_number, timestamp_seconds))
{
    const auto &result = *tracked_result;
    std::cout << "People: " << result.people_count
              << ", alarm active: " << result.is_alarm_active() << '\n';

    if (result.is_new_alarm())
    {
        for (const auto &candidate : result.candidates)
        {
            std::cout << "Track IDs: " << candidate.previous_track_id
                      << ", " << candidate.current_track_id << '\n';
            for (const auto &match : candidate.matches)
            {
                std::cout << match.rule_name << ": "
                          << match.interval_seconds() << " s\n";
            }
        }
    }
    if (draw)
    {
        passage_timing.draw_occupancy(frame, result);
    }
}
```

##### 持续告警逻辑

| 方法                | 作用                                               |
| :------------------ | -------------------------------------------------- |
| `is_new_alarm()`    | 判断当前帧是否产生新告警，用于告警上报。           |
| `is_alarm_active()` | 判断当前是否处于持续告警状态，用于绘制和状态显示。 |

假设人员 A、B 触发了时间差告警：

| 状态                 | `is_alarm_active()` | `is_new_alarm()` |
| -------------------- | ------------------- | ---------------- |
| 首次触发告警         | true                | true             |
| A、B 均在区域内      | true                | false            |
| A 离开，B 仍在区域内 | true                | false            |
| A、B 均已离开        | false               | false            |

人员短暂丢失时，在 `max_sample_gap` 时间内继续保持告警。

#### 多区域统一调用（RegionDetectors）

如果多个安检区域已经通过 `metadata.json` 配置，使用 `RegionDetectors` 可以自动为每个区域创建相应的检测器，并统一处理结果。它依照每个区域的 `method` 选择检测算法。

```cpp
// 在视频流初始化时执行一次。
tailgating::RegionDetectors detectors(config.tailgating_regions, nullptr);

// 在每次取得当前帧的跟踪结果后执行。
const auto results = detectors.detect_tracked_frame(
    frame.size(), track_boxes, frame_number, timestamp_seconds);

for (const auto &[region_id, region_result] : results)
{
    std::visit([&](const auto &result) {
        std::cout << region_id << ": " << result.people_count
                  << ", alarm active: " << result.is_alarm_active() << '\n';
        if (result.is_new_alarm())
        {
            // 以 region_id 为区域标识上报新告警。
        }
    }, region_result);
}
if (draw)
{
    detectors.draw(frame, results);
}
```

`RegionResults` 是 `std::map<std::string, std::variant<OccupancyResult, PassageTimingResult>>`。可通过 `std::visit` 统一使用 `people_count`、`track_ids`、`is_alarm_active()` 和 `is_new_alarm()`；如需时间差候选详情，可使用 `std::get_if<tailgating::PassageTimingResult>(&region_result)` 取得对应结果。对于单张图片，使用 `detectors.detect(image.size(), detect_boxes)`；对于普通视频，使用 `detectors.detect(frame.size(), detect_boxes, frame_number)`。这两个入口只处理已配置的区域人数检测器。

`detectors.draw(frame, results, label_y)` 的可选参数 `label_y` 指定首个区域状态标签距顶部的像素偏移，默认 `0`，后续区域标签依次增加 32 像素。可用于为帧号或其他调试信息预留显示空间。

## 参考

- 推理示例参考 [Ultralytics YOLO OpenVINO C++ 示例](https://github.com/ultralytics/ultralytics/tree/main/examples/YOLOv8-OpenVINO-CPP-Inference)。
- 跟踪使用 [junhui-ng/ByteTrack-CPP](https://github.com/junhui-ng/ByteTrack-CPP) 的源码。
