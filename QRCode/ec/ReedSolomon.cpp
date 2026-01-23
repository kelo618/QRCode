#include "../ec/ReedSolomon.h"

namespace qr {

	// ��ָ̬�������ӳٳ�ʼ����VS��ȫ���ݣ�
	const std::vector<uint8_t>& ReedSolomon::expTable() {
		static std::vector<uint8_t> table(512);
		static bool initialized = false;
		if (!initialized) {
			uint8_t x = 1;
			for (int i = 0; i < 255; i++) {
				table[i] = x;
				x <<= 1;
				if (x & 0x100) x ^= 0x11d; // QR ��׼��ԭ����ʽ x^8 + x^4 + x^3 + x^2 + 1
			}
			for (int i = 255; i < 512; i++) table[i] = table[i - 255];
			initialized = true;
		}
		return table;
	}

	// ��̬���������ӳٳ�ʼ����
	const std::vector<uint8_t>& ReedSolomon::logTable() {
		static std::vector<uint8_t> table(256, 0);
		static bool initialized = false;
		if (!initialized) {
			const auto& exp = expTable();
			for (int i = 0; i < 255; i++) {
				table[exp[i]] = i;
			}
			initialized = true;
		}
		return table;
	}

	// GF(2^8) �˷�
	uint8_t ReedSolomon::gfMul(uint8_t a, uint8_t b) const noexcept {
		if (a == 0 || b == 0) return 0;
		const auto& exp = expTable();
		const auto& log = logTable();
		return exp[(log[a] + log[b]) % 255];
	}

	// GF(2^8) ��
	uint8_t ReedSolomon::gfPow(uint8_t x, int power) const noexcept {
		if (power == 0) return 1;
		if (x == 0) return 0;
		const auto& exp = expTable();
		const auto& log = logTable();
		int logVal = (log[x] * power) % 255;
		if (logVal < 0) logVal += 255;
		return exp[logVal];
	}

	// GF(2^8) ��Ԫ
	uint8_t ReedSolomon::gfInverse(uint8_t x) const noexcept {
		return gfPow(x, 254); // a^(2^8-2)
	}

	// �������ɶ���ʽ G(x)
	std::vector<uint8_t> ReedSolomon::generateGeneratorPoly(int degree) const {
		std::vector<uint8_t> poly = { 1 };
		const auto& exp = expTable();
		for (int i = 0; i < degree; i++) {
			std::vector<uint8_t> next(poly.size() + 1, 0);
			for (size_t j = 0; j < poly.size(); j++) {
				next[j] ^= gfMul(poly[j], 1);
				next[j + 1] ^= gfMul(poly[j], exp[i]);
			}
			poly = next;
		}
		return poly;
	}

	// ���ɾ�������
	std::vector<uint8_t> ReedSolomon::encode(const std::vector<uint8_t>& data, int ecCodewords) {
		std::vector<uint8_t> gen = generateGeneratorPoly(ecCodewords);
		std::vector<uint8_t> res(ecCodewords, 0);

		for (uint8_t d : data) {
			uint8_t factor = d ^ res[0];
			for (int i = 0; i < ecCodewords - 1; i++) {
				res[i] = res[i + 1] ^ gfMul(gen[i + 1], factor);
			}
			res[ecCodewords - 1] = gfMul(gen[ecCodewords - 1], factor);
		}

		return res;
	}

}
