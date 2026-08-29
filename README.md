# QRCode

一个面向 Visual Studio 和 Windows 的轻量二维码生成项目。外部代码只需引用 `QREncoder.h`，编码、PNG 渲染、可选背景图片融合与文件保存都由一次 `generate` 调用完成。

## 最小调用

```cpp
#include "QREncoder.h"

const qr::QRGenerateResult result =
    qr::QREncoder::generate("这是一个稳定的二维码文字示例。");
```

默认使用自动纠错和版本、14 像素模块、4 模块静区，并在当前目录保存为 `qrcode.png`。结果同时包含成功状态、诊断信息、完整 PNG 内存字节、实际版本和保存路径。

需要覆盖默认值时，传入 `QRGenerateOptions`：

```cpp
qr::QRGenerateOptions options;
options.errorCorrection = qr::QRErrorCorrection::High;
options.moduleSize = 16;
options.version = 0;
options.margin = 4;
options.save = false;

const qr::QRGenerateResult result =
    qr::QREncoder::generate("自定义二维码", options);
```

## 背景图片码

将调用方自己的 PNG 路径赋给 `backgroundImagePath` 即可。底层会解码图片、按二维码画布自适应裁切、保留原图色相，并约束深浅模块亮度；图片码还会自动使用更可靠的纠错等级和最低矩阵密度。

```cpp
qr::QRGenerateOptions options;
options.backgroundImagePath = R"(C:\Pictures\background.png)";
options.outputPath = "photo-qrcode.png";

const qr::QRGenerateResult result =
    qr::QREncoder::generate("背景图片二维码", options);
```

## 构建

用 Visual Studio 打开 `QRCode.slnx`，选择 `Release | x64` 后生成并运行。示例入口只生成一个 `qrcode.png`，随后使用系统默认图片查看器显示它；该文件已被 Git 忽略。

```text
QRCode/
├── QRCode.slnx
├── QRCode/
│   ├── core/
│   │   ├── QREncoder.h
│   │   ├── QREncoder.cpp
│   │   ├── QRMatrix.h
│   │   └── QRMatrix.cpp
│   ├── render/
│   │   ├── PortableRenderer.h
│   │   └── PortableRenderer.cpp
│   ├── examples/main.cpp
│   └── QRCode.vcxproj
└── update-github.ps1
```
