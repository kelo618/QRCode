/**
 * @file MaskSet.cpp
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
#include "MaskSet.h"
#include <cassert>

namespace qr {

	// ==================================================
	// QR Code 标准定义的 8 种 Mask Pattern
	//
	// Mask 的作用：
	// - 打散数据中可能出现的大面积同色块
	// - 降低扫描误判概率
	//
	// 标准规定：每一个数据模块 (Data Module)
	// 都可以根据 mask 函数决定是否取反
	//
	// 注意：
	// - r 表示行（row / y）
	// - c 表示列（column / x）
	// - 仅对 Data 模块生效，Function 模块绝不能参与 mask
	// ==================================================

	/*
	 * Mask Pattern 0
	 * 条件：(r + c) % 2 == 0
	 *
	 * 特点：
	 * - 最简单、最均匀的棋盘分布
	 */
	struct Mask0 : public IMask {
		bool operator()(int r, int c) const override {
			return (r + c) % 2 == 0;
		}
	};

	/*
	 * Mask Pattern 1
	 * 条件：r % 2 == 0
	 *
	 * 特点：
	 * - 以行方向为主的交替
	 */
	struct Mask1 : public IMask {
		bool operator()(int r, int c) const override {
			return r % 2 == 0;
		}
	};

	/*
	 * Mask Pattern 2
	 * 条件：c % 3 == 0
	 *
	 * 特点：
	 * - 每 3 列出现一次取反
	 */
	struct Mask2 : public IMask {
		bool operator()(int r, int c) const override {
			return c % 3 == 0;
		}
	};

	/*
	 * Mask Pattern 3
	 * 条件：(r + c) % 3 == 0
	 *
	 * 特点：
	 * - 斜向周期性变化
	 */
	struct Mask3 : public IMask {
		bool operator()(int r, int c) const override {
			return (r + c) % 3 == 0;
		}
	};

	/*
	 * Mask Pattern 4
	 * 条件：((r / 2 + c / 3) % 2) == 0
	 *
	 * 特点：
	 * - 行 / 列分组后再组合
	 * - 打散能力较强
	 */
	struct Mask4 : public IMask {
		bool operator()(int r, int c) const override {
			return ((r / 2 + c / 3) % 2) == 0;
		}
	};

	/*
	 * Mask Pattern 5
	 * 条件：((r * c) % 2 + (r * c) % 3) == 0
	 *
	 * 特点：
	 * - 依赖 r*c，空间相关性较强
	 */
	struct Mask5 : public IMask {
		bool operator()(int r, int c) const override {
			return ((r * c) % 2 + (r * c) % 3) == 0;
		}
	};

	/*
	 * Mask Pattern 6
	 * 条件：(((r * c) % 2 + (r * c) % 3) % 2) == 0
	 *
	 * 特点：
	 * - 在 Mask5 基础上再次取模
	 */
	struct Mask6 : public IMask {
		bool operator()(int r, int c) const override {
			return (((r * c) % 2 + (r * c) % 3) % 2) == 0;
		}
	};

	/*
	 * Mask Pattern 7
	 * 条件：(((r + c) % 2 + (r * c) % 3) % 2) == 0
	 *
	 * 特点：
	 * - 综合位置与乘积关系
	 */
	struct Mask7 : public IMask {
		bool operator()(int r, int c) const override {
			return (((r + c) % 2 + (r * c) % 3) % 2) == 0;
		}
	};

	// ==================================================
	// MaskSet
	// ==================================================

	/*
	 * 构造函数
	 *
	 * - 初始化 8 种 mask
	 * - 使用多态统一管理
	 * - 便于后续遍历选择最优 mask
	 */
	MaskSet::MaskSet()
	{
		masks_[0] = std::make_shared<Mask0>();
		masks_[1] = std::make_shared<Mask1>();
		masks_[2] = std::make_shared<Mask2>();
		masks_[3] = std::make_shared<Mask3>();
		masks_[4] = std::make_shared<Mask4>();
		masks_[5] = std::make_shared<Mask5>();
		masks_[6] = std::make_shared<Mask6>();
		masks_[7] = std::make_shared<Mask7>();
	}

	/*
	 * 对二维码矩阵应用指定的 Mask
	 *
	 * 参数：
	 * - matrix : 待处理的二维码矩阵
	 * - maskId : mask 编号 [0,7]
	 *
	 * 规则：
	 * - 仅对 Data 模块生效
	 * - Function 模块（定位、Timing、Format 等）必须保持不变
	 * - 若 mask(r,c) == true，则翻转模块颜色
	 */
	void MaskSet::apply(QRMatrix& matrix, int maskId)
	{
		assert(maskId >= 0 && maskId < 8);

		const auto& mask = masks_[maskId];
		const int n = matrix.size();

		for (int r = 0; r < n; ++r) {
			for (int c = 0; c < n; ++c) {

				// 只对数据模块应用 mask
				if (matrix.isData(c, r)) {

					// mask 条件成立 → 翻转模块
					if ((*mask)(r, c))
						matrix.set(c, r, matrix.get(c, r) ^ 1);
				}
			}
		}
	}
}


