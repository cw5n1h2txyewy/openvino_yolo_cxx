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

下面的命令从 `out/build/x64-release` 执行。[示例配置](models/metadata.json) 中的相对 `model_path` 从进程工作目录解析。输出也写入该目录。

```powershell
Set-Location out/build/x64-release

.\main.exe predict_image ..\..\..\models\metadata.json ..\..\..\images\bus.jpg
.\main.exe predict_video ..\..\..\models\metadata.json ..\..\..\videos\MOT16-08-raw.mp4
.\main.exe track_video ..\..\..\models\metadata.json ..\..\..\videos\MOT16-08-raw.mp4 1 0
.\main.exe filter_boxes ..\..\..\models\metadata.json ..\..\..\images\bus.jpg --no-gui
.\main.exe cv_math --no-gui
```

所有模式都可在最后追加 `--no-gui` 来跳过窗口和按键等待，图片、视频和终端输出仍会生成。默认开启窗口，图片和几何演示需在窗口中按键继续，视频可按 Esc 提前结束。

| 模式 | 输出和参数 |
| --- | --- |
| `predict_image` | 输出 `<输入文件名>--predict.jpg`。 |
| `predict_video` | 输出 `<输入文件名>--predict.mp4`。 |
| `track_video` | 第一个可选开关为 `1` 时按类别分别跟踪，生成 `--track--in_multi_class.mp4` 后缀，为 `0` 时共用一个跟踪器，生成 `--track--in_single_class.mp4` 后缀。第二个可选开关为 `1` 时开启过线计数，检测线坐标在 [main.cpp](main.cpp) 中。两个开关默认均为 `0`。 |
| `filter_boxes` | 生成多边形筛选和重叠演示图，再将多边形筛选应用到输入图片，输出 `<输入文件名>--predict.jpg`。 |
| `cv_math` | 运行几何示例，打印计算结果并生成 `test_*.jpg`。 |

## 参考

- 推理示例参考 [Ultralytics YOLO OpenVINO C++ 示例](https://github.com/ultralytics/ultralytics/tree/main/examples/YOLOv8-OpenVINO-CPP-Inference)。
- 跟踪使用 [junhui-ng/ByteTrack-CPP](https://github.com/junhui-ng/ByteTrack-CPP) 的源码。
