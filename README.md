# Image-Deal-Appliance

图像增强与去噪专题应用，使用纯 C++ 实现，不依赖第三方图像处理库。

## 实验内容

1. 对复杂噪声图像 [Lena_noisy.bmp](image/Lena_noisy.bmp) 进行噪声分析与去噪。
2. 对低照度图像 [HustSportsField_dark.bmp](image/HustSportsField_dark.bmp) 进行增强。

## 实验环境

- 操作系统：Windows
- 编译器：Visual Studio / MSVC
- 语言标准：C++17
- 构建工具：CMake 3.16+
- 图像格式：BMP（支持 8-bit 灰度图和 24-bit 真彩色图）

## 工程结构

- [CMakeLists.txt](CMakeLists.txt)：工程入口
- [src/app.h](src/app.h) / [src/app.cpp](src/app.cpp)：公共运行逻辑
- [src/bmp_image.h](src/bmp_image.h) / [src/bmp_image.cpp](src/bmp_image.cpp)：BMP 读写
- [src/image_ops.h](src/image_ops.h) / [src/image_ops.cpp](src/image_ops.cpp)：去噪、增强和统计分析
- [src/denoise_main.cpp](src/denoise_main.cpp)：去噪程序入口
- [src/enhance_main.cpp](src/enhance_main.cpp)：增强程序入口
- [image/](image/)：实验输入图像

## 算法说明

### 1. 复杂噪声图像去噪
对 [Lena_noisy.bmp](image/Lena_noisy.bmp) 先做灰度统计分析，再进行两阶段去噪：

- 阶段一：自适应中值滤波（adaptive median filter），用于去除明显的脉冲/椒盐噪声；
- 阶段二：灰度域双边滤波（bilateral filter），用于抑制残余的细颗粒噪声，同时尽量保留边缘和纹理信息。

该两阶段策略在本工程中为默认流程（已实现于 `src/image_ops.cpp` 的 `denoiseGrayscaleImage`），相较于单纯中值滤波可以更显著地降低肉眼可见的噪点而不强烈模糊细节。

默认可调整参数（见 `src/image_ops.h` 中 `DenoiseReport` 字段）：

- `medianMaxWindow`：自适应中值最大窗口（默认 7，可尝试 9/11 提升去噪能力，代价为细节模糊）；
- `bilateralRadius`：双边滤波半径（默认 3，可尝试 5）；
- `bilateralSigmaSpatial`：双边空间标准差（默认 3.0，可增大至 5.0 加强平滑）；
- `bilateralSigmaRange`：双边强度/范围标准差（默认 25，可尝试 40 或 60，加大可抑制更明显的亮度抖动）。

快速调参流程：修改 `src/image_ops.h` 中上述默认值，重新编译并运行 `image_denoise_app.exe`，检查 `output/Lena_denoised.bmp` 与 `output/Lena_denoised_report.txt` 的统计变化。若需要自动化参数扫描，我可以帮你写一个批量脚本生成对比结果。

### 2. 低照度图像增强

对 [HustSportsField_dark.bmp](image/HustSportsField_dark.bmp) 先统计亮度分布，再按“分位数对比度拉伸 + Gamma 校正 + 亮度保持”的流程增强。该方法可以提升整体亮度和局部对比度，同时尽量减轻偏色。

## 编译方法

建议使用 Visual Studio 的 CMake 支持或命令行构建。

### 方式一：Visual Studio

1. 用 Visual Studio 打开本仓库根目录。
2. 选择 CMake 目标 `image_denoise_app` 或 `image_enhance_app`。
3. 编译对应目标并运行。

### 方式二：命令行

```powershell
cmake -S . -B build
cmake --build build --config Release
```

## 运行方法

程序默认读取 [image/](image/) 目录下的样例图像，并将结果输出到 [output/](output/)：

```powershell
.
build\Release\image_denoise_app.exe
```

增强程序单独运行：

```powershell
.
build\Release\image_enhance_app.exe
```

## 输出结果

程序会生成以下文件：

- [output/Lena_denoised.bmp](output/Lena_denoised.bmp)
- [output/Lena_denoised_report.txt](output/Lena_denoised_report.txt)
- [output/HustSportsField_enhanced.bmp](output/HustSportsField_enhanced.bmp)
- [output/HustSportsField_enhanced_report.txt](output/HustSportsField_enhanced_report.txt)

## 复现说明

1. 克隆或打开仓库。
2. 确认 `image/` 下保留原始输入文件。
3. 按上面的 CMake 命令构建。
4. 运行程序，检查 `output/` 中的 BMP 和报告文件。

## 备注

- 该工程不依赖 OpenCV 等第三方图像处理库。
- 代码以 BMP 文件为输入输出，方便在老师电脑上直接复现。