/**
 * @file QRFunctionPatterns.cpp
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
#include "../core/QRFunctionPatterns.h"

namespace qr {

	void drawFunctionPatterns(QRMatrix& matrix, const QRVersion& version)
	{
		const int n = matrix.size();

		// 1) 三个定位符（Finder）及其分隔区域（Separator）
		// 左上
		matrix.drawFinder(0, 0);
		matrix.drawSeparator(0, 0);

		// 右上
		matrix.drawFinder(n - 7, 0);
		matrix.drawSeparator(n - 7, 0);

		// 左下
		matrix.drawFinder(0, n - 7);
		matrix.drawSeparator(0, n - 7);

		// 2) 水平/垂直定时线（Timing pattern）
		matrix.drawTimingPatterns();

		// 3) 版本 ≥ 2 时的校正图形（Alignment pattern）
		if (version.version() < 2) return;

		const auto& centers = version.alignmentCenters();
		for (int cy : centers) {
			for (int cx : centers) {

				// 跳过与 3 个 Finder 重叠的位置
				if ((cx == 6 && cy == 6) ||
					(cx == 6 && cy == n - 7) ||
					(cx == n - 7 && cy == 6))
					continue;

				matrix.drawAlignment(cx, cy);
			}
		}

		// 4) 固定的“暗模块”（Dark module）
		// 按 QR 标准：位置为列 x = 8，行 y = 4 * version + 9
		// 该模块恒为黑色，属于功能模块，不参与数据填充和掩膜选择。
		const int darkY = 4 * version.version() + 9;
		if (darkY >= 0 && darkY < n) {
			matrix.set(8, darkY, 1);
			matrix.setRole(8, darkY, ModuleRole::Function);
		}

	}

}


