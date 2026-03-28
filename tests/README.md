# Tests

## File Stamp
- File: `tests/README.md`
- Author: `kelo`
- Created: `2026-03-28`
- Description:
- 中文: 测试目录说明，介绍当前测试覆盖范围与运行方式。
- English: Test-directory guide describing current coverage and how to run the checks.

## Coverage
- 固定掩码输出一致性 / Fixed-mask parity
- 自动掩码输出一致性 / Auto-mask parity
- UTF-8 与 ECI 元信息 / UTF-8 and ECI metadata
- 极简文本入口 / Minimal text entry point
- 批量接口 / Batch APIs
- 超长输入错误码 / Oversized payload error handling

## Reference
测试使用 `QR-Code-generator-master/cpp` 作为参考实现进行逐模块对照。

The tests compare module-by-module output against `QR-Code-generator-master/cpp`.

## Example Build
```powershell
cl /std:c++20 /EHsc /I .\QRCode /I .\QR-Code-generator-master\cpp `
  .\tests\QRCodeEncoderTests.cpp `
  .\QRCode\core\QREncoder.cpp `
  .\QRCode\core\QRMatrix.cpp `
  .\QR-Code-generator-master\cpp\qrcodegen.cpp `
  /Fe:QRCodeEncoderTests.exe
```

## Example Run
```powershell
.\QRCodeEncoderTests.exe
```
