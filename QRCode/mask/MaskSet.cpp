#include "MaskSet.h"
#include <cassert>

namespace qr {

	// ----------------------
	// 8 种 QR Mask 函数
	// ----------------------
	struct Mask0 : public IMask { bool operator()(int r, int c) const override { return (r + c) % 2 == 0; } };
	struct Mask1 : public IMask { bool operator()(int r, int c) const override { return r % 2 == 0; } };
	struct Mask2 : public IMask { bool operator()(int r, int c) const override { return c % 3 == 0; } };
	struct Mask3 : public IMask { bool operator()(int r, int c) const override { return (r + c) % 3 == 0; } };
	struct Mask4 : public IMask { bool operator()(int r, int c) const override { return ((r / 2 + c / 3) % 2) == 0; } };
	struct Mask5 : public IMask { bool operator()(int r, int c) const override { return ((r * c) % 2 + (r * c) % 3) == 0; } };
	struct Mask6 : public IMask { bool operator()(int r, int c) const override { return (((r * c) % 2 + (r * c) % 3) % 2) == 0; } };
	struct Mask7 : public IMask { bool operator()(int r, int c) const override { return (((r + c) % 2 + (r * c) % 3) % 2) == 0; } };

	// ----------------------
	MaskSet::MaskSet()
	{
		m_masks[0] = std::make_shared<Mask0>();
		m_masks[1] = std::make_shared<Mask1>();
		m_masks[2] = std::make_shared<Mask2>();
		m_masks[3] = std::make_shared<Mask3>();
		m_masks[4] = std::make_shared<Mask4>();
		m_masks[5] = std::make_shared<Mask5>();
		m_masks[6] = std::make_shared<Mask6>();
		m_masks[7] = std::make_shared<Mask7>();
	}

	// 对 matrix 应用指定 mask（仅 Data 模块）
	void MaskSet::apply(QRMatrix& matrix, int maskId)
	{
		assert(maskId >= 0 && maskId < 8);
		const auto& mask = m_masks[maskId];
		const int n = matrix.size();

		for (int r = 0; r < n; ++r) {
			for (int c = 0; c < n; ++c) {
				if (matrix.isData(c, r)) {    // 只对数据区
					if ((*mask)(r, c))
						matrix.set(c, r, matrix.get(c, r) ^ 1);
				}
			}
		}
	}

	// 单点 mask 判定（核心规则）
	// r: row, c: col
	//bool MaskSet::maskBit(int maskId, int r, int c)
	//{
	//	switch (maskId) {
	//	case 0: return ((r + c) & 1) == 0;
	//	case 1: return (r & 1) == 0;
	//	case 2: return (c % 3) == 0;
	//	case 3: return ((r + c) % 3) == 0;
	//	case 4: return (((r / 2) + (c / 3)) & 1) == 0;
	//	case 5: return ((r * c) % 2 + (r * c) % 3) == 0;
	//	case 6: return (((r * c) % 2 + (r * c) % 3) & 1) == 0;
	//	case 7: return ((((r + c) & 1) + (r * c) % 3) & 1) == 0;
	//	default:
	//		return false; // 非法 maskId，不翻转
	//	}
	//}

}

