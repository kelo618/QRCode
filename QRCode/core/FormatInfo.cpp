#include "../core/FormatInfo.h"

namespace qr {

	static constexpr uint16_t FORMAT_POLY = 0x537;   // 10100110111
	static constexpr uint16_t FORMAT_MASK = 0x5412; // 101010000010010

	static uint16_t bchEncode(uint16_t data) {
		data <<= 10;
		for (int i = 14; i >= 10; --i) {
			if (data & (1 << i)) {
				data ^= FORMAT_POLY << (i - 10);
			}
		}
		return data;
	}

	uint16_t FormatInfo::encode(ECLevel ec, int maskId)
	{
		uint16_t ecBits = 0;
		switch (ec) {
		case ECLevel::L: ecBits = 0b01; break;
		case ECLevel::M: ecBits = 0b00; break;
		case ECLevel::Q: ecBits = 0b11; break;
		case ECLevel::H: ecBits = 0b10; break;
		}

		uint16_t data = (ecBits << 3) | (maskId & 0x07);
		uint16_t bch = bchEncode(data);
		uint16_t format = ((data << 10) | bch) ^ FORMAT_MASK;

		return format;
	}

	void FormatInfo::reserve(QRMatrix& m)
	{
		const int n = m.size();

		// 靠近左上 finder（row = 8, col = 0..8）
		static const int pos1[15][2] = {
			{8,0},{8,1},{8,2},{8,3},{8,4},{8,5},
			{8,7},{8,8},{7,8},{5,8},{4,8},{3,8},{2,8},{1,8},{0,8}
		};

		// 右上 + 左下
		static const int pos2[15][2] = {
			{n - 1,8},{n - 2,8},{n - 3,8},{n - 4,8},{n - 5,8},{n - 6,8},{n - 7,8},
			{8,n - 8},{8,n - 7},{8,n - 6},{8,n - 5},{8,n - 4},{8,n - 3},{8,n - 2},{8,n - 1}
		};

		for (int i = 0; i < 15; ++i) {
			// 这里只设置 role，不同时写 value
			m.setRole(pos1[i][0], pos1[i][1], ModuleRole::Function);
			m.setRole(pos2[i][0], pos2[i][1], ModuleRole::Function);
		}
	}

	void FormatInfo::write(QRMatrix& m, uint16_t format)
	{
		const int n = m.size();

		// 靠近左上 finder（row = 8, col = 0..8）
		static const int pos1[15][2] = {
			{8,0},{8,1},{8,2},{8,3},{8,4},{8,5},
			{8,7},{8,8},{7,8},{5,8},{4,8},{3,8},{2,8},{1,8},{0,8}
		};

		// 右上 + 左下
		static const int pos2[15][2] = {
			{n - 1,8},{n - 2,8},{n - 3,8},{n - 4,8},{n - 5,8},{n - 6,8},{n - 7,8},
			{8,n - 8},{8,n - 7},{8,n - 6},{8,n - 5},{8,n - 4},{8,n - 3},{8,n - 2},{8,n - 1}
		};

		for (int i = 0; i < 15; ++i) {
			uint8_t bit = (format >> i) & 1;

			m.set(pos1[i][0], pos1[i][1], bit);
			m.setRole(pos1[i][0], pos1[i][1], ModuleRole::Function);

			m.set(pos2[i][0], pos2[i][1], bit);
			m.setRole(pos2[i][0], pos2[i][1], ModuleRole::Function);
		}
	}

}
