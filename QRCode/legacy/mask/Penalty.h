/**
 * @file Penalty.h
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
#include <cstdint>
#include "../core/QRMatrix.h"

namespace qr {

	/**
	 * @brief QR Code 掩码惩罚规则计算
	 *
	 * Penalty 计算用于选择最优掩码（mask）：
	 * 根据 QR 标准的规则，对矩阵的“密度、模式、连续性”进行评分，
	 * 分值越低表示矩阵可读性越好。
	 *
	 * 四条规则：
	 *  1. N1: 连续同色模块（行/列）>=5 个
	 *  2. N2: 2x2 同色方块
	 *  3. N3: Finder Pattern 类似模式（1:1:3:1:1）
	 *  4. N4: 黑白比例偏离 50%
	 */
	struct Penalty {

		/**
		 * @brief 计算总 penalty
		 *
		 * 按照标准规则，四条惩罚规则累加：
		 * total = N1 + N2 + N3 + N4
		 *
		 * @param matrix 待计算的 QRMatrix
		 * @return 总惩罚分数
		 */
		static int total(const QRMatrix& matrix);

		// ---- 单条规则详细说明 ----

		/**
		 * @brief N1: 连续同色模块（行/列）>=5 个
		 *
		 * 对每一行和每一列扫描连续同色模块：
		 * - 连续 5 个模块加 3 分
		 * - 超过 5 个的每增加 1 个模块加 1 分
		 *
		 * @param matrix 待计算矩阵
		 * @return N1 分值
		 */
		static int ruleN1(const QRMatrix& matrix);

		/**
		 * @brief N2: 2x2 同色方块
		 *
		 * 扫描整个矩阵，统计每个 2x2 同色方块：
		 * - 每出现一个 2x2 全黑或全白方块，加 3 分
		 *
		 * @param matrix 待计算矩阵
		 * @return N2 分值
		 */
		static int ruleN2(const QRMatrix& matrix);

		/**
		 * @brief N3: Finder Pattern 类似模式（1:1:3:1:1）
		 *
		 * 检查行或列是否出现类似 Finder Pattern 的序列：
		 *  黑白比为 1:1:3:1:1
		 *  前后至少有 4 个白模块隔开
		 *  每出现一次加 40 分
		 *
		 * @param matrix 待计算矩阵
		 * @return N3 分值
		 */
		static int ruleN3(const QRMatrix& matrix);

		/**
		 * @brief N4: 黑白模块比例偏离 50%
		 *
		 * 计算矩阵中黑模块占比：
		 *  - 50% 为理想值
		 *  - 每偏离 5% 加 10 分
		 *
		 * @param matrix 待计算矩阵
		 * @return N4 分值
		 */
		static int ruleN4(const QRMatrix& matrix);

	};

} // namespace qr

