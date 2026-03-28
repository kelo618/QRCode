/**
 * @file MaskSet.h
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
#include "../core/QRMatrix.h"
#include "../mask/IMask.h"
#include <array>
#include <memory>

namespace qr {

	/**
	 * @brief QR Code 掩码集合（MaskSet）
	 *
	 * MaskSet 负责管理 QR Code 标准定义的 8 种掩码规则（mask 0 ~ mask 7）。
	 * 它提供统一接口对 QRMatrix 数据模块应用掩码，并可提供单点判定。
	 *
	 * 设计要点：
	 *  - 每个 mask 规则对应一个 IMask 实例
	 *  - 掩码仅作用于 Data module
	 *  - 提供按 maskId 应用整个矩阵掩码的功能
	 *  - 可扩展为自定义 mask（通过替换 IMask 派生类）
	 *
	 * 说明：
	 *  - QR 标准规定掩码数量固定为 8
	 *  - 掩码作用顺序：
	 *      1. 选择数据模块
	 *      2. 对每个模块调用对应 mask 判定
	 *      3. 判定结果为 true 时翻转该模块
	 */
	class MaskSet {
	public:
		/**
		 * @brief 构造函数
		 *
		 * 初始化 8 个标准掩码实例（mask 0 ~ mask 7）。
		 * 当前实现使用 IMask 的派生类或 lambda 封装规则。
		 */
		MaskSet();

		/**
		 * @brief 应用指定掩码到整个 QRMatrix
		 *
		 * 遍历 QRMatrix 中的所有数据模块（Data module），
		 * 对每个模块调用指定 maskId 对应的掩码规则进行颜色翻转。
		 *
		 * @param matrix 待处理的 QRMatrix
		 * @param maskId 0 ~ 7, 对应 QR Code 标准掩码
		 */
		void apply(QRMatrix& matrix, int maskId);

		/**
		 * @brief 获取单点掩码判定
		 *
		 * 返回指定位置在指定 mask 下是否需要翻转。
		 * 注意此函数仅计算逻辑判定，不访问 QRMatrix。
		 *
		 * @param maskId 掩码编号 0 ~ 7
		 * @param r 行号
		 * @param c 列号
		 * @return true 该模块需要翻转
		 * @return false 保持原值
		 *
		 * @note 当前实现为静态方法可直接调用，便于 penalty 计算
		 */
		 // static bool maskBit(int maskId, int r, int c);

	private:
		// 存储 8 个掩码对象（可通过 IMask 扩展）
		std::array<std::shared_ptr<IMask>, 8> masks_; ///< 中文: 标准 8 种掩码对象。 English: The eight standard mask handlers.
	};

} // namespace qr


