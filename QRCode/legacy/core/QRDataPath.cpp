/**
 * @file QRDataPath.cpp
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
#include "../core/QRDataPath.h"
#include <iostream>

namespace qr {

	// ------------------------------------------------------------------
	// generateDataPath
	// ------------------------------------------------------------------
	/**
	 * @brief 生成 QR Code 的数据模块填充路径（data path）
	 *
	 * 核心职责：
	 *  - 按 QR 标准定义的“之字形”顺序，生成所有 Data 模块的坐标序列
	 *  - 自动跳过所有 Function 模块（Finder / Timing / Alignment / Format 等）
	 *  - 返回的路径顺序 = bit 流写入顺序
	 *
	 * 路径规则概要（ISO/IEC 18004）：
	 *  1. 从最右侧列开始，每次处理两列（一个竖向条带）
	 *  2. 在每个条带中：
	 *     - 方向交替：向上 / 向下
	 *     - 每一行先右列、后左列
	 *  3. Timing Pattern 所在的第 6 列需要跳过
	 */
	std::vector<std::pair<int, int>> generateDataPath(const QRMatrix& m)
	{
		const int n = m.size();

		std::vector<std::pair<int, int>> path;
		// 预分配最大可能容量，避免频繁 realloc
		path.reserve(n * n);

		// 当前条带的扫描方向：
		// true  = 自下向上
		// false = 自上向下
		bool upward = true;

		// 从最右侧开始，每次处理两列
		for (int x = n - 1; x > 0; x -= 2) {

			// 跳过 Timing Pattern 所在的第 6 列
			// Timing Pattern 位于整列 x == 6
			// 因为一次处理两列，所以这里直接跳过该列
			if (x == 6) {
				x--;
			}

			if (upward) {
				// ----------------------------
				// 自下向上扫描
				// ----------------------------
				for (int y = n - 1; y >= 0; --y) {
					for (int dx = 0; dx < 2; ++dx) {
						int xx = x - dx;

						// 只记录 Data 模块，跳过 Function 模块
						if (!m.isFunction(xx, y)) {
							path.emplace_back(xx, y);
						}
					}
				}
			}
			else {
				// ----------------------------
				// 自上向下扫描
				// ----------------------------
				for (int y = 0; y < n; ++y) {
					for (int dx = 0; dx < 2; ++dx) {
						int xx = x - dx;

						// 只记录 Data 模块
						if (!m.isFunction(xx, y)) {
							path.emplace_back(xx, y);
						}
					}
				}
			}

			// 每处理完一个 2 列条带，方向翻转
			upward = !upward;
		}

		return path;
	}

	// ------------------------------------------------------------------
	// fillDataBits
	// ------------------------------------------------------------------
	/**
	 * @brief 按 dataPath 顺序，将 bit 流写入 QRMatrix
	 *
	 * 行为约定：
	 *  - path[i] 对应 bits[i]
	 *  - 只写 value，不修改 role
	 *    （role 已在 Function Pattern 阶段标注）
	 *
	 * @param matrix  目标二维码矩阵
	 * @param path    由 generateDataPath() 生成的坐标路径
	 * @param bits    待写入的 bit 流（0 / 1）
	 */
	void fillDataBits(QRMatrix& matrix,
		const std::vector<std::pair<int, int>>& path,
		const std::vector<uint8_t>& bits)
	{
		// 防止 bit 数量与路径长度不一致
		const size_t n = std::min(path.size(), bits.size());

		for (size_t i = 0; i < n; ++i) {
			const auto& [x, y] = path[i];

			// 写入模块颜色（0 = white, 1 = black）
			matrix.set(x, y, bits[i] ? 1 : 0);

			// 注意：
			// role 在 Function Pattern 绘制阶段已经标注完毕
			// Data 模块不需要再显式 setRole
		}
	}

	// ------------------------------------------------------------------
	// debugPrintPath
	// ------------------------------------------------------------------
	/**
	 * @brief 调试输出 dataPath
	 *
	 * 用途：
	 *  - 验证路径顺序是否符合 QR 标准
	 *  - 对照标准文档或示意图排查错误
	 */
	void debugPrintPath(const std::vector<std::pair<int, int>>& path)
	{
		std::cout << "DataPath (total " << path.size() << " points):\n";
		for (size_t i = 0; i < path.size(); ++i) {
			std::cout << "(" << path[i].first << "," << path[i].second << ") ";
			if ((i + 1) % 10 == 0) {
				std::cout << "\n";
			}
		}
		std::cout << "\n";
	}

} // namespace qr

