/**
 * @file IErrorCorrection.h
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
#include <vector>
#include <cstdint>

namespace qr {

	/**
	 * @brief 纠错编码接口（Error Correction Interface）
	 *
	 * 该接口用于定义“纠错码字生成”的统一抽象。
	 *
	 * 在 QR Code 编码流程中：
	 *   - 输入是已经完成模式编码、分组、填充后的【数据码字（data codewords）】
	 *   - 输出是根据 QR 规范生成的【纠错码字（error correction codewords）】
	 *
	 * 本接口的设计目标：
	 *   1. 将纠错算法（如 Reed-Solomon）与编码主流程解耦
	 *   2. 允许未来替换或扩展不同的纠错实现
	 *   3. 使 QREncoder 只依赖“做什么”，而不关心“怎么做”
	 *
	 * 当前 QR Code 规范中实际使用的是 GF(256) 上的 Reed-Solomon 编码，
	 * 该接口正是为此服务，但并不强制绑定具体算法。
	 */
	class IErrorCorrection {
	public:
		/**
		 * @brief 虚析构函数
		 *
		 * 由于该接口会以多态方式使用（通过基类指针/引用），
		 * 必须提供虚析构函数，以保证派生类资源能够被正确释放。
		 */
		virtual ~IErrorCorrection() = default;

		/**
		 * @brief 生成纠错码字
		 *
		 * @param data
		 *   输入的数据码字序列（Data Codewords）。
		 *
		 *   - 每个 uint8_t 表示一个完整的 8-bit 码字
		 *   - 数据顺序应已符合 QR 规范中的分组与交错前的状态
		 *
		 * @param ecCodewords
		 *   需要生成的纠错码字数量。
		 *
		 *   - 该数量由 QRVersion + ECLevel 决定
		 *   - 对应 QR 标准中 “EC codewords per block”
		 *
		 * @return std::vector<uint8_t>
		 *   返回生成的纠错码字序列：
		 *
		 *   - 长度应严格等于 ecCodewords
		 *   - 顺序应为规范定义的多项式除法结果顺序
		 *   - 返回结果不应包含原始数据码字
		 *
		 * @note
		 *   - 本函数不负责数据分块（Block）或最终交错（Interleave）
		 *   - 调用方（如 QREncoder）需自行处理多 block 情况
		 *   - 本接口只关注“单次纠错编码”的纯计算逻辑
		 */
		virtual std::vector<uint8_t> encode(
			const std::vector<uint8_t>& data,
			int ecCodewords
		) = 0;
	};

} // namespace qr

