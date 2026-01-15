#pragma once
#include "../ec/IErrorCorrection.h"

namespace qr {

	class ReedSolomon : public IErrorCorrection {
	public:
		// 构造函数可接受多项式参数或使用 QR 标准默认生成
		ReedSolomon() = default;

		// 实现 encode
		std::vector<uint8_t> encode(const std::vector<uint8_t>& data, int ecCodewords) override;
	};

}
