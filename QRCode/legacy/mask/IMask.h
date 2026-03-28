/**
 * @file IMask.h
 * @author kelo
 * @date 2026-03-28
 * @brief Legacy source kept for historical reference and comparison.
 *
 * 中文说明:
 * - 该文件属于 legacy 教学链路，仅用于历史追踪与实现对照。
 *
 * English:
 * - This file belongs to the legacy learning path and is kept only for
 *   historical tracking and implementation comparison.
 */
#pragma once
// IMask: optional abstraction for mask rules
// Currently unused; MaskSet uses inline rules for performance.

namespace qr {

	/**
	 * @brief QR Code 掩码规则抽象接口（可选）
	 *
	 * IMask 用于抽象 QR Code 中的“掩码函数（Mask Pattern）”。
	 *
	 * 在 QR Code 标准中，共定义了 8 种掩码规则（mask 0 ~ mask 7），
	 * 每一种规则本质上都是一个：
	 *
	 *      f(row, col) -> bool
	 *
	 * 的函数，用于判断某个数据模块是否需要“翻转颜色”。
	 *
	 * -------------------------
	 * 设计语义约定
	 * -------------------------
	 *  - 参数 (r, c) 使用逻辑坐标：
	 *      r = 行号（row）
	 *      c = 列号（column）
	 *
	 *  - 返回值语义：
	 *      true  -> 当前模块需要翻转（0 <-> 1）
	 *      false -> 当前模块保持不变
	 *
	 * -------------------------
	 * 重要职责边界（非常关键）
	 * -------------------------
	 *  - IMask 只负责“是否翻转”的纯逻辑判断
	 *  - 它：
	 *      ❌ 不读取模块当前颜色
	 *      ❌ 不修改 QRMatrix
	 *      ❌ 不关心模块 role（Data / Function）
	 *
	 *  - 是否对某个模块调用 mask，
	 *    由更高层（通常是 MaskSet / Encoder）保证：
	 *      → 只对 Data module 应用 mask
	 *
	 * -------------------------
	 * 为什么这是一个「可选」接口？
	 * -------------------------
	 * 在当前工程中：
	 *  - MaskSet 直接以内联函数的方式实现 8 种掩码规则
	 *  - 避免虚函数调用
	 *  - 提高掩码 + penalty 评估阶段的性能
	 *
	 * 因此：
	 *  - IMask 当前未被使用
	 *  - 但它作为一种“语义清晰的抽象”被保留下来：
	 *
	 *      ✔ 方便教学 / 对照规范
	 *      ✔ 方便未来替换实现策略
	 *      ✔ 方便做单 mask 单元测试
	 *
	 * -------------------------
	 * 典型使用方式（概念示例）
	 * -------------------------
	 *  class Mask0 : public IMask {
	 *  public:
	 *      bool operator()(int r, int c) const override {
	 *          return (r + c) % 2 == 0;
	 *      }
	 *  };
	 *
	 *  // 上层逻辑：
	 *  if (matrix.isData(r, c) && mask(r, c)) {
	 *      matrix.flip(r, c);
	 *  }
	 */
	class IMask
	{
	public:
		/**
		 * @brief 虚析构函数
		 *
		 * 允许通过 IMask* 安全地销毁派生类对象。
		 */
		virtual ~IMask() = default;

		/**
		 * @brief 掩码判断函数
		 *
		 * 判断位于 (r, c) 的模块在当前掩码规则下
		 * 是否需要进行颜色翻转。
		 *
		 * @param r 行号（row）
		 * @param c 列号（column）
		 *
		 * @return true
		 *   表示该位置的模块需要翻转颜色
		 *
		 * @return false
		 *   表示该位置的模块保持原值
		 *
		 * @note
		 *   - 本函数不应产生任何副作用
		 *   - 不应访问 QRMatrix
		 *   - 不应检查模块是否为 Function
		 *   - 所有前置条件由调用者保证
		 */
		virtual bool operator()(int r, int c) const = 0;
	};

} // namespace qr

