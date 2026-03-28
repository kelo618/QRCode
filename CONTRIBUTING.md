# Contributing

## File Stamp
- File: `CONTRIBUTING.md`
- Author: `kelo`
- Created: `2026-03-28`
- Description:
- 中文: 开源协作与提交规范。
- English: Contribution rules and collaboration guidelines for the open-source repository.

## Principles
### 中文
- 优先修复根因，不做表面补丁。
- 保持接口稳定，新增能力优先兼容已有调用方。
- 修改应保持最小必要范围，并补充测试或说明。

### English
- Fix root causes instead of surface symptoms.
- Keep public APIs stable; prefer backward-compatible additions.
- Keep changes focused and add tests or rationale where needed.

## Coding Rules
- 新增文本接口统一使用 UTF-8 语义。
- 类成员变量不使用 `m_` 前缀。
- 公共头文件和核心实现保持中英双语注释。
- 结构体与类成员优先使用 `///<` 行尾说明。

## Pull Requests
### 中文
- 说明改动目标、影响范围与验证方式。
- 如果涉及接口变更，必须更新 README 与相应头文件注释。

### English
- Describe the goal, impact, and validation steps.
- If public APIs change, update both the README and the relevant header comments.

## Commit Guidance
- 推荐使用清晰的英文提交标题。
- 例如:
- `refactor: simplify DLL text API`
- `docs: unify bilingual file headers`

## Testing
- 修改编码核心时，优先补或更新 `tests/QRCodeEncoderTests.cpp`。
- 涉及渲染输出时，说明是否影响 OpenCV 或无依赖渲染路径。
