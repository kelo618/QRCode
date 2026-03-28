# Legacy

## File Stamp
- File: `QRCode/legacy/README.md`
- Author: `kelo`
- Created: `2026-03-28`
- Description:
- 中文: 历史教学链路说明文件。
- English: Description of the historical learning-path code retained in the repository.

## Purpose
### 中文
- `legacy/` 保存重构前的教学性实现。
- 它用于历史追踪、错误对照与设计演进说明。
- 该目录不参与当前生产构建。

### English
- `legacy/` contains the pre-refactor instructional implementation.
- It is kept for historical tracking, bug comparison, and design evolution notes.
- This directory is excluded from the current production build.

## Included Modules
- `core/FormatInfo.*`
- `core/QRBitBuffer.*`
- `core/QRDataPath.*`
- `core/QRFunctionPatterns.*`
- `core/QRVersion.*`
- `ec/*`
- `mask/*`

## Policy
### 中文
- 不在 `legacy/` 中继续添加生产特性。
- 生产逻辑以 `core/QREncoder.*` 为准。

### English
- No new production features should be added under `legacy/`.
- The production implementation is centered on `core/QREncoder.*`.
