/**
 * @file ReedSolomon.h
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
#pragma once
#include "../ec/IErrorCorrection.h"
#include <vector>
#include <cstdint>

namespace qr {

	/**
	 * @brief Reed-Solomon 纠错编码器（GF(2^8)）
	 *
	 * 本类实现 QR Code 规范中规定的 Reed-Solomon 纠错编码算法，
	 * 工作在有限域 GF(2^8) 上，使用标准 QR Code 所采用的本原多项式。
	 *
	 * 在整个 QR 编码流程中的职责：
	 *   - 输入：数据码字（Data Codewords）
	 *   - 输出：纠错码字（Error Correction Codewords）
	 *
	 * 重要说明：
	 *   - 本类【不处理】数据分块（Block）
	 *   - 本类【不处理】不同 block 之间的交错（Interleave）
	 *   - 仅负责“对单个 block 进行 RS 编码”的纯计算过程
	 *
	 * 该类通过实现 IErrorCorrection 接口，
	 * 使 QREncoder 与具体纠错算法解耦。
	 */
	class ReedSolomon : public IErrorCorrection {
	public:
		/**
		 * @brief 默认构造函数
		 *
		 * Reed-Solomon 编码器本身不持有状态，
		 * 所有运算均基于输入参数与静态 GF 查表，
		 * 因此默认构造即可。
		 */
		ReedSolomon() = default;

		/**
		 * @brief 生成 Reed-Solomon 纠错码字
		 *
		 * @param data
		 *   输入的数据码字序列：
		 *   - 每个 uint8_t 表示一个 8-bit 数据码字
		 *   - 顺序应符合 QR 规范中的 block 内顺序
		 *
		 * @param ecCodewords
		 *   需要生成的纠错码字数量：
		 *   - 即 RS 编码的“冗余度（degree）”
		 *   - 由 QRVersion + ECLevel 决定
		 *
		 * @return std::vector<uint8_t>
		 *   返回纠错码字序列：
		 *   - 长度严格等于 ecCodewords
		 *   - 不包含原始 data 内容
		 *   - 顺序符合 QR Code 标准定义
		 *
		 * @note
		 *   实现通常采用“多项式除法”方式：
		 *     message(x) * x^ecCodewords mod generator(x)
		 *
		 *   本函数应：
		 *     1. 构造生成多项式 G(x)
		 *     2. 对输入数据进行多项式扩展
		 *     3. 执行 GF(256) 上的多项式除法
		 *     4. 返回余数作为纠错码字
		 */
		std::vector<uint8_t> encode(
			const std::vector<uint8_t>& data,
			int ecCodewords
		) override;

	private:
		/**
		 * @brief GF(2^8) 有限域乘法
		 *
		 * 在 GF(256) 中执行 a * b 运算。
		 *
		 * 通常通过对数表 / 指数表加速：
		 *   a * b = exp( log(a) + log(b) )
		 *
		 * @param a 被乘数
		 * @param b 乘数
		 * @return 运算结果（GF(256)）
		 *
		 * @note
		 *   - 若 a == 0 或 b == 0，结果为 0
		 *   - 实现中应避免直接使用整数乘法
		 */
		uint8_t gfMul(uint8_t a, uint8_t b) const noexcept;

		/**
		 * @brief GF(2^8) 幂运算
		 *
		 * 计算 x^power（在 GF(256) 上）。
		 *
		 * 主要用于：
		 *   - 构造 Reed-Solomon 生成多项式
		 *
		 * @param x 基数
		 * @param power 指数（非负整数）
		 * @return x 的 power 次幂（GF 运算）
		 */
		uint8_t gfPow(uint8_t x, int power) const noexcept;

		/**
		 * @brief GF(2^8) 乘法逆元
		 *
		 * 计算 x 在 GF(256) 中的逆元：
		 *   x * inverse(x) = 1
		 *
		 * @param x 输入值（x != 0）
		 * @return x 的逆元
		 *
		 * @note
		 *   通常通过 log/exp 表实现：
		 *     inverse(x) = exp(255 - log(x))
		 */
		uint8_t gfInverse(uint8_t x) const noexcept;

		/**
		 * @brief 生成 Reed-Solomon 生成多项式
		 *
		 * 根据指定阶数 degree 生成 RS 生成多项式 G(x)：
		 *
		 *   G(x) = (x - α^0)(x - α^1)...(x - α^(degree-1))
		 *
		 * 其中 α 为 GF(256) 的本原元。
		 *
		 * @param degree
		 *   多项式阶数，即需要生成的纠错码字数量
		 *
		 * @return std::vector<uint8_t>
		 *   生成多项式的系数数组：
		 *   - 低次项在前，高次项在后
		 *   - 系数均在 GF(256) 上
		 */
		std::vector<uint8_t> generateGeneratorPoly(int degree) const;

		/**
		 * @brief GF(256) 指数表（exp table）
		 *
		 * 返回用于 GF 运算的指数查找表：
		 *   exp[i] = α^i
		 *
		 * @note
		 *   - 表长度通常为 512（避免取模）
		 *   - 使用 static + 懒初始化方式实现
		 *   - 所有 ReedSolomon 实例共享
		 */
		static const std::vector<uint8_t>& expTable();

		/**
		 * @brief GF(256) 对数表（log table）
		 *
		 * 返回用于 GF 运算的对数查找表：
		 *   log[x] = i，使得 α^i = x
		 *
		 * @note
		 *   - log(0) 在数学上无定义，通常实现中不会访问
		 *   - 与 expTable 配合使用以加速乘法 / 除法
		 */
		static const std::vector<uint8_t>& logTable();
	};

} // namespace qr

