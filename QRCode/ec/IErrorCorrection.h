#pragma once
#include <vector>
#include <cstdint>

namespace qr {

	class IErrorCorrection {
	public:
		virtual ~IErrorCorrection() = default;

		// 输入数据码字，返回纠错码字
		virtual std::vector<uint8_t> encode(const std::vector<uint8_t>& data, int ecCodewords) = 0;
	};

}
