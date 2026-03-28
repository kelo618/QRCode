/**
 * @file ReedSolomon.cpp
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
#include "../ec/ReedSolomon.h"

namespace qr {

	/*
	 * GF(2^8) 指数表（exp table）
	 *
	 * - QR Code 使用 GF(256)，本原多项式：
	 *   x^8 + x^4 + x^3 + x^2 + 1  (0x11D)
	 *
	 * - expTable[i] = α^i
	 * - 为了避免取模 255 的分支，表长度扩展到 512
	 *
	 * - 使用函数内 static + 延迟初始化：
	 *   1. 避免全局初始化顺序问题
	 *   2. VS / MSVC 下行为稳定
	 */
	const std::vector<uint8_t>& ReedSolomon::expTable()
	{
		static std::vector<uint8_t> table(512);
		static bool initialized = false;

		if (!initialized) {
			int x = 1;

			// 构造 α^0 ~ α^254
			for (int i = 0; i < 255; i++) {
				table[i] = static_cast<uint8_t>(x);

				// x *= 2 （GF 左移）
				x <<= 1;

				// 若溢出 8bit，则对本原多项式取模
				if (x & 0x100)
					x ^= 0x11d;
			}

			// 复制一份，避免 %255
			for (int i = 255; i < 512; i++)
				table[i] = table[i - 255];

			initialized = true;
		}

		return table;
	}

	/*
	 * GF(2^8) 对数表（log table）
	 *
	 * - logTable[x] = i  =>  x = α^i
	 * - log(0) 在 GF 中未定义，这里保持为 0（不会被使用）
	 */
	const std::vector<uint8_t>& ReedSolomon::logTable()
	{
		static std::vector<uint8_t> table(256, 0);
		static bool initialized = false;

		if (!initialized) {
			const auto& exp = expTable();

			// exp[i] = α^i  =>  log[α^i] = i
			for (int i = 0; i < 255; i++) {
				table[exp[i]] = i;
			}

			initialized = true;
		}

		return table;
	}

	/*
	 * GF(2^8) 乘法
	 *
	 * a * b = α^(log(a) + log(b))
	 *
	 * - 任意数与 0 相乘为 0
	 * - 所有指数运算都 mod 255
	 */
	uint8_t ReedSolomon::gfMul(uint8_t a, uint8_t b) const noexcept
	{
		if (a == 0 || b == 0)
			return 0;

		const auto& exp = expTable();
		const auto& log = logTable();

		return exp[(log[a] + log[b]) % 255];
	}

	/*
	 * GF(2^8) 幂运算
	 *
	 * x^power = α^(log(x) * power)
	 */
	uint8_t ReedSolomon::gfPow(uint8_t x, int power) const noexcept
	{
		if (power == 0)
			return 1;
		if (x == 0)
			return 0;

		const auto& exp = expTable();
		const auto& log = logTable();

		int logVal = (log[x] * power) % 255;
		if (logVal < 0)
			logVal += 255;

		return exp[logVal];
	}

	/*
	 * GF(2^8) 乘法逆元
	 *
	 * - 在 GF(256) 中：
	 *   a^(-1) = a^(2^8 - 2) = a^254
	 */
	uint8_t ReedSolomon::gfInverse(uint8_t x) const noexcept
	{
		return gfPow(x, 254);
	}

	/*
	 * 生成 Reed-Solomon 生成多项式 G(x)
	 *
	 * G(x) = (x - α^0)(x - α^1)...(x - α^(degree-1))
	 *
	 * 返回：
	 * - 多项式系数数组（最高次在前）
	 * - 长度 = degree + 1
	 */
	std::vector<uint8_t> ReedSolomon::generateGeneratorPoly(int degree) const
	{
		// 初始多项式 = 1
		std::vector<uint8_t> poly = { 1 };
		const auto& exp = expTable();

		for (int i = 0; i < degree; i++) {
			// 与 (x - α^i) 相乘
			std::vector<uint8_t> next(poly.size() + 1, 0);

			for (size_t j = 0; j < poly.size(); j++) {
				// x * poly[j]
				next[j] ^= gfMul(poly[j], 1);

				// -α^i * poly[j]
				next[j + 1] ^= gfMul(poly[j], exp[i]);
			}

			poly = next;
		}

		return poly;
	}

	/*
	 * RS 编码
	 *
	 * 输入：
	 * - data        : 数据码字
	 * - ecCodewords : 需要生成的纠错码字数量
	 *
	 * 输出：
	 * - 长度为 ecCodewords 的纠错码字数组
	 *
	 * 实现方式：
	 * - 标准多项式除法（LFSR 形式）
	 */
	std::vector<uint8_t> ReedSolomon::encode(
		const std::vector<uint8_t>& data,
		int ecCodewords)
	{
		// 生成多项式
		std::vector<uint8_t> gen = generateGeneratorPoly(ecCodewords);

		// 寄存器（初始为 0）
		std::vector<uint8_t> res(ecCodewords, 0);

		for (uint8_t d : data) {
			// 当前输入与最高位寄存器异或
			uint8_t factor = d ^ res[0];

			// 左移寄存器并反馈
			for (int i = 0; i < ecCodewords - 1; i++) {
				res[i] = res[i + 1] ^ gfMul(gen[i + 1], factor);
			}

			// 最后一位
			res[ecCodewords - 1] = gfMul(gen[ecCodewords - 1], factor);
		}

		return res;
	}

}

