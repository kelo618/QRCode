/**
 * @file Penalty.cpp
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
#include "Penalty.h"
#include <cstdlib>

namespace qr {

	// ------------------------------------------------------------
	// N1: 行 / 列中连续同色模块（>=5）
	// ------------------------------------------------------------
	int Penalty::ruleN1(const QRMatrix& matrix)
	{
		const int size = matrix.size();
		int penalty = 0;

		// 行方向
		for (int r = 0; r < size; ++r) {
			int runLen = 1;
			bool prev = matrix.get(0, r);
			for (int c = 1; c < size; ++c) {
				bool cur = matrix.get(c, r);
				if (cur == prev) {
					++runLen;
				}
				else {
					if (runLen >= 5)
						penalty += 3 + (runLen - 5);
					runLen = 1;
					prev = cur;
				}
			}
			if (runLen >= 5)
				penalty += 3 + (runLen - 5);
		}

		// 列方向
		for (int c = 0; c < size; ++c) {
			int runLen = 1;
			bool prev = matrix.get(c, 0);
			for (int r = 1; r < size; ++r) {
				bool cur = matrix.get(c, r);
				if (cur == prev) {
					++runLen;
				}
				else {
					if (runLen >= 5)
						penalty += 3 + (runLen - 5);
					runLen = 1;
					prev = cur;
				}
			}
			if (runLen >= 5)
				penalty += 3 + (runLen - 5);
		}

		return penalty;
	}

	// ------------------------------------------------------------
	// N2: 2x2 同色块
	// ------------------------------------------------------------
	int Penalty::ruleN2(const QRMatrix& matrix)
	{
		const int size = matrix.size();
		int penalty = 0;

		for (int r = 0; r < size - 1; ++r) {
			for (int c = 0; c < size - 1; ++c) {
				auto v = matrix.get(c, r);
				if ((matrix.get(c + 1, r) == v) &&
					(matrix.get(c, r + 1) == v) &&
					(matrix.get(c + 1, r + 1) == v)) {
					penalty += 3;
				}
			}
		}

		return penalty;
	}

	// ------------------------------------------------------------
	// N3: 类 Finder Pattern 的 1:1:3:1:1 模式
	// 要求：
	//   - 中间模式：1011101
	//   - 前或后至少 4 个白模块
	// ------------------------------------------------------------
	int Penalty::ruleN3(const QRMatrix& matrix)
	{
		const int size = matrix.size();
		int penalty = 0;

		// 行方向
		for (int r = 0; r < size; ++r) {
			for (int c = 0; c + 6 < size; ++c) {

				// 1:1:3:1:1 -> 1011101
				if (!(matrix.get(c, r) &&
					!matrix.get(c + 1, r) &&
					matrix.get(c + 2, r) &&
					matrix.get(c + 3, r) &&
					matrix.get(c + 4, r) &&
					!matrix.get(c + 5, r) &&
					matrix.get(c + 6, r)))
					continue;

				bool leftWhite = true;
				if (c >= 4) {
					for (int k = 1; k <= 4; ++k)
						leftWhite &= (matrix.get(c - k, r) == 0);
				}
				else {
					leftWhite = false;
				}

				bool rightWhite = true;
				if (c + 10 < size) {
					for (int k = 7; k <= 10; ++k)
						rightWhite &= (matrix.get(c + k, r) == 0);
				}
				else {
					rightWhite = false;
				}

				if (leftWhite || rightWhite)
					penalty += 40;
			}
		}

		// 列方向
		for (int c = 0; c < size; ++c) {
			for (int r = 0; r + 6 < size; ++r) {

				if (!(matrix.get(c, r) &&
					!matrix.get(c, r + 1) &&
					matrix.get(c, r + 2) &&
					matrix.get(c, r + 3) &&
					matrix.get(c, r + 4) &&
					!matrix.get(c, r + 5) &&
					matrix.get(c, r + 6)))
					continue;

				bool topWhite = true;
				if (r >= 4) {
					for (int k = 1; k <= 4; ++k)
						topWhite &= (matrix.get(c, r - k) == 0);
				}
				else {
					topWhite = false;
				}

				bool bottomWhite = true;
				if (r + 10 < size) {
					for (int k = 7; k <= 10; ++k)
						bottomWhite &= (matrix.get(c, r + k) == 0);
				}
				else {
					bottomWhite = false;
				}

				if (topWhite || bottomWhite)
					penalty += 40;
			}
		}

		return penalty;
	}

	// ------------------------------------------------------------
	// N4: 黑模块比例惩罚
	// ------------------------------------------------------------
	int Penalty::ruleN4(const QRMatrix& matrix)
	{
		const int size = matrix.size();
		const int total = size * size;
		int black = 0;

		for (int r = 0; r < size; ++r)
			for (int c = 0; c < size; ++c)
				if (matrix.get(c, r))
					++black;

		int percent = (black * 100) / total;
		int diff = std::abs(percent - 50) / 5;

		return diff * 10;
	}

	// ------------------------------------------------------------
	// Total
	// ------------------------------------------------------------
	int Penalty::total(const QRMatrix& matrix)
	{
		return ruleN1(matrix)
			+ ruleN2(matrix)
			+ ruleN3(matrix)
			+ ruleN4(matrix);
	}

}

