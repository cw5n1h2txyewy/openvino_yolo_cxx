# OpenVINO YOLO11 C++ 演示

使用 OpenVINO 和 OpenCV 在图片或视频上运行 YOLO11 目标检测。视频支持 ByteTrack 跟踪和过线计数。

## 依赖

- 支持 C++20 的编译器、CMake 和 Ninja。仓库的 Windows 预设使用 MSVC。
- OpenCV、OpenVINO 和 Eigen3。Eigen3 用于 ByteTrack。
- nlohmann/json 头文件。可将单头文件放在 `3rdparty/nlohmann/json.hpp`，或通过本地工具链提供可用的 `<nlohmann/json.hpp>`。

## 构建

在仓库根目录打开 x64 Visual Studio 开发者 PowerShell，确保 `cl.exe`、`cmake` 和 `ninja` 可用。库的默认路径见 [CMakePresets.json](CMakePresets.json)。本机安装目录不同时，用 `-DOpenVINO_DIR=...`、`-DOpenCV_DIR=...` 和 `-DEigen3_DIR=...` 覆盖对应目录。

```powershell
cmake --preset x64-release
cmake --build out/build/x64-release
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
.\main.exe --mode filter_boxes --model-config ..\..\..\models\metadata.json --input ..\..\..\images\bus.jpg --no-gui
.\main.exe --mode cv_math --no-gui
```

`--mode` 选择运行模式。`--model-config` 指定 JSON 配置，`--input` 指定图片或视频。`cv_math` 只需指定模式。用引号包住含空格的路径。

所有模式都可用 `--no-gui` 跳过窗口和按键等待，图片、视频和终端输出仍会生成。默认开启窗口，图片和几何演示需在窗口中按键继续，视频可按 Esc 提前结束。

| 模式 | 输出和参数 |
| --- | --- |
| `predict_image` | 输出 `<输入文件名>--predict.jpg`。 |
| `predict_video` | 输出 `<输入文件名>--predict.mp4`。 |
| `track_video` | 默认共用一个跟踪器，输出后缀为 `--track--in_single_class.mp4`。加 `--multi-class-tracking` 后按类别分别跟踪，输出后缀为 `--track--in_multi_class.mp4`。加 `--line-detection` 开启过线计数，检测线坐标在 [main.cpp](main.cpp) 中。 |
| `filter_boxes` | 生成多边形筛选和重叠演示图，再将多边形筛选应用到输入图片，输出 `<输入文件名>--predict.jpg`。 |
| `cv_math` | 运行几何示例，打印计算结果并生成 `test_*.jpg`。 |

### 尾随检测

在 `predict_image`、`predict_video` 或 `track_video` 加上 `--tailgating`。默认方法为区域人数检测（`roi_occupancy`），逐帧统计框中心落在通道区域内或边界上的 `person`。达到两人即显示红色告警，降到一人或无人时恢复。图片在终端显示人数和结果，`predict_video` 在告警开始或解除时打印从 1 开始的帧号。输出文件以 `--tailgating.jpg` 或 `--tailgating.mp4` 结尾。

`track_video` 统计已确认的人员轨迹，并在画面上显示区域内的 Track ID。每段视频中，一组不同的 ID 首次同时出现在通道内时，终端记录帧号和该组 ID。比如 `[7, 12]` 告警后，即使这组 ID 离开再回来也只记一次。若区域内随后出现 `[7, 12, 18]`，会记录这组新组合。该选项可与按类别跟踪或过线计数同时使用。

```powershell
.\main.exe --mode predict_image --tailgating --no-gui --model-config ..\..\..\models\metadata.json --input "..\..\..\images\tailgating-detection\record_20261026_134816.mp4_20261215_142559.469.jpg"
.\main.exe --mode predict_video --tailgating --no-gui --model-config ..\..\..\models\metadata.json --input "..\..\..\videos\tailgating-detection\record_20261026_093804.mp4"
.\main.exe --mode track_video --tailgating --no-gui --model-config ..\..\..\models\metadata.json --input "..\..\..\videos\tailgating-detection\record_20261026_093804.mp4"
```

## 模型配置

新版 JSON 在顶层使用 `"version": 2` 标记格式版本，检测参数放在 `detect` 对象中，跟踪参数放在同级的 `track` 对象中。输入尺寸 `detect.imgsz` 的顺序是 `[高度, 宽度]`。

读取时优先使用整个 `detect` 对象。缺少 `detect` 时，程序从顶层读取旧版检测参数，因此现有的无版本号配置可以继续使用。

使用 `--tailgating` 时须配置 `tailgating.roi`。`tailgating.method` 可省略，默认值为 `roi_occupancy`，也是目前支持的方法。区域顶点沿通道多边形的边界依次排列，至少三个。每个顶点是 `[x, y]`，坐标从原图左上角起归一化到 `[0, 1]`。示例配置对应测试素材画面中央的宽通道。换用其他通道或机位时需重新标定，区域应排除入口排队区和相邻通道。

## 参考

- 推理示例参考 [Ultralytics YOLO OpenVINO C++ 示例](https://github.com/ultralytics/ultralytics/tree/main/examples/YOLOv8-OpenVINO-CPP-Inference)。
- 跟踪使用 [junhui-ng/ByteTrack-CPP](https://github.com/junhui-ng/ByteTrack-CPP) 的源码。
