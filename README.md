# QRCode

## Project Stamp
- File: `README.md`
- Author: `kelo`
- Created: `2026-03-28`
- Description:
- 中文: 面向生产使用的 C++ QR Code 编码与导出项目，核心编码逻辑自研，可封装为 DLL 并接入 Qt/Win32/.NET。
- English: A production-oriented C++ QR Code encoding and export project with a self-implemented core, suitable for DLL packaging and integration with Qt, Win32, or .NET.

## Overview
`QRCode` 提供一套可落地的二维码编码核心，重点解决以下问题：
- 文本编码策略统一为 UTF-8。
- 自动处理 UTF-8 ECI、自动分段、版本选择、掩码选择与纠错生成。
- 既提供“只传文本内容”的极简接口，也保留高级控制入口。
- 同时支持 OpenCV 渲染和无第三方依赖的 SVG/PNG 输出。

`QRCode` delivers a production-ready QR encoding core with:
- UTF-8 as the single text-encoding contract.
- Automatic UTF-8 ECI, segmentation, version selection, mask selection, and error correction.
- Both a minimal “text only” entry point and advanced configuration APIs.
- OpenCV rendering plus dependency-free SVG/PNG output.

## Repository Layout
- `QRCode/core`
- 中文: 核心编码逻辑、矩阵结构与公共模型。
- English: Core encoding logic, matrix model, and public types.

- `QRCode/api`
- 中文: DLL/C 风格导出接口。
- English: DLL-friendly C-compatible export APIs.

- `QRCode/render`
- 中文: OpenCV 与无依赖渲染输出实现。
- English: OpenCV and dependency-free rendering/output implementations.

- `QRCode/examples`
- 中文: 最小可运行示例。
- English: Minimal runnable demo.

- `tests`
- 中文: 对照参考实现的回归测试。
- English: Regression tests against the reference implementation.

- `QRCode/legacy`
- 中文: 历史教学链路，仅保留作对照，不参与生产构建。
- English: Legacy learning-path code kept for reference only and excluded from production builds.

## Features
- 极简文本编码入口: `qr::QREncoder::encodeTextUtf8Simple()`
- 高级文本编码入口: `qr::QREncoder::encodeTextUtf8()`
- UTF-16 DLL 入口: `QR_EncodeTextSimpleW()` / `QR_EncodeTextW()`
- 自动 UTF-8 ECI: 对非 ASCII 文本自动写入 ECI 26
- 自动分段: Numeric / Alphanumeric / Byte
- 批量编码: 文本与二进制
- 输出扩展: `OpenCVRenderer`、`PortableRenderer::writeSvg()`、`PortableRenderer::writePng()`

## Quick Start
### C++ Minimal API
```cpp
#include "QRCode/core/QREncoder.h"

qr::QREncoder encoder;
const auto result = encoder.encodeTextUtf8Simple("Hello QR");
if (result.ok()) {
    const qr::QRMatrix& matrix = *result.matrix;
}
```

### DLL Minimal API
```cpp
#include "QRCode/api/QRCodeDllApi.h"

QRApiGeneratedCode code{};
const QRApiErrorCode err = QR_EncodeTextSimpleAllocW(L"中文 QR 示例", &code);
if (err == QR_API_OK) {
    // code.modules is a row-major size*size buffer.
    QR_FreeGeneratedCode(&code);
}
```

## Text Policy
### 中文
- 所有文本接口都以 UTF-8 作为内部统一语义。
- Windows 侧建议优先调用 UTF-16 接口，由库内部完成 UTF-16 -> UTF-8 转换。
- 非 ASCII 文本默认自动写入 UTF-8 ECI，以提高跨平台扫码兼容性。

### English
- UTF-8 is the single internal contract for all text payloads.
- On Windows, prefer UTF-16 entry points and let the library perform UTF-16 to UTF-8 conversion.
- Non-ASCII text emits UTF-8 ECI by default for better scanner compatibility.

## Build Notes
### 中文
- 当前工程文件为 Visual Studio C++ 项目。
- OpenCV 仅用于 `OpenCVRenderer` 与示例可视化，不是编码核心的必需依赖。
- 无 OpenCV 场景可直接使用 `PortableRenderer` 输出 SVG/PNG。

### English
- The current project files target Visual Studio C++.
- OpenCV is only required for `OpenCVRenderer` and the demo visualization, not for the encoding core.
- For OpenCV-free deployments, use `PortableRenderer` for SVG/PNG output.

## Tests
测试入口见 [QRCodeEncoderTests.cpp](D:/pro/QRCode/tests/QRCodeEncoderTests.cpp)。

The regression test entry point is [QRCodeEncoderTests.cpp](D:/pro/QRCode/tests/QRCodeEncoderTests.cpp).

辅助说明见 [tests/README.md](D:/pro/QRCode/tests/README.md)。

## Open Source Policy
- License: MIT, see [LICENSE.txt](D:/pro/QRCode/LICENSE.txt)
- Contribution guide: [CONTRIBUTING.md](D:/pro/QRCode/CONTRIBUTING.md)
- Code of conduct: [CODE_OF_CONDUCT.md](D:/pro/QRCode/CODE_OF_CONDUCT.md)
- Security policy: [SECURITY.md](D:/pro/QRCode/SECURITY.md)
- Changelog: [CHANGELOG.md](D:/pro/QRCode/CHANGELOG.md)

## Maintenance Notes
### 中文
- 生产链路优先维护 `QRCode/core`、`QRCode/api`、`QRCode/render`、`tests`。
- `legacy/` 目录只做历史保留，不接受功能增强。

### English
- Production maintenance focuses on `QRCode/core`, `QRCode/api`, `QRCode/render`, and `tests`.
- The `legacy/` directory is retained for historical comparison only and should not receive new features.
