/**
 * @file QRBitBuffer.cpp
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
#include "../core/QRBitBuffer.h"

namespace qr {

	// ------------------------------------------------------------------
	// QRBitBuffer::pushBit
	// ------------------------------------------------------------------

	/**
	 * @brief 向 bit buffer 追加 1 个 bit
	 *
	 * 设计说明：
	 *  - 内部以 uint8_t 存储 bit（值只可能是 0 或 1）
	 *  - 不使用 std::vector<bool>，避免位代理和性能/可预测性问题
	 *
	 * @param bit 非 0 表示 1，否则表示 0
	 */
	void QRBitBuffer::pushBit(uint8_t bit)
	{
		// 强制规范化为 0 / 1
		data_.push_back(bit ? 1 : 0);
	}

	// ------------------------------------------------------------------
	// QRBitBuffer::pushBits
	// ------------------------------------------------------------------

	/**
	 * @brief 按“高位在前”的顺序压入多个 bit
	 *
	 * 示例：
	 *   pushBits(0b101, 3)
	 *   实际写入顺序：1, 0, 1
	 *
	 * 该顺序严格符合 QR Code 标准：
	 *  - 所有数值字段（mode / length / data / EC）
	 *  - 都是 MSB → LSB 写入
	 *
	 * @param val   待写入的值
	 * @param count 写入 bit 数（从 val 的低 count 位中取）
	 */
	void QRBitBuffer::pushBits(uint32_t val, int count)
	{
		// 从最高有效位开始写入
		for (int i = count - 1; i >= 0; --i) {
			pushBit((val >> i) & 1);
		}
	}

	// ------------------------------------------------------------------
	// QRBitBuffer::pushBytes
	// ------------------------------------------------------------------

	/**
	 * @brief 按字节序列写入 bit buffer
	 *
	 * 每个字节：
	 *  - 作为一个 8 bit 的无符号值
	 *  - 按 MSB → LSB 顺序展开
	 *
	 * 使用场景：
	 *  - Byte Mode 编码
	 *  - Reed-Solomon 编码后的 codewords 写入
	 */
	void QRBitBuffer::pushBytes(const std::vector<uint8_t>& bytes)
	{
		for (uint8_t b : bytes) {
			pushBits(b, 8);
		}
	}

	// ------------------------------------------------------------------
	// 基本访问接口
	// ------------------------------------------------------------------

	/**
	 * @brief 返回内部 bit 数据（只读）
	 *
	 * 注意：
	 *  - 返回的是 bit 序列（0/1），不是 packed byte
	 */
	const std::vector<uint8_t>& QRBitBuffer::data() const noexcept
	{
		return data_;
	}

	/**
	 * @brief 返回 bit 数量
	 */
	size_t QRBitBuffer::size() const noexcept
	{
		return data_.size();
	}

	/**
	 * @brief 清空 bit buffer
	 */
	void QRBitBuffer::clear() noexcept
	{
		data_.clear();
	}

	// ------------------------------------------------------------------
	// QRBitBuffer::slice
	// ------------------------------------------------------------------

	/**
	 * @brief 截取一段 bit 子序列
	 *
	 * @param start 起始 bit 索引
	 * @param len   截取长度
	 *
	 * 行为约定：
	 *  - 若 start + len 超出范围，会自动截断到末尾
	 *  - 不抛异常，方便在编码阶段使用
	 *
	 * 使用场景：
	 *  - 调试
	 *  - 测试
	 *  - 按段分析 bit stream
	 */
	std::vector<uint8_t> QRBitBuffer::slice(size_t start, size_t len) const
	{
		if (start >= data_.size()) {
			return {};
		}

		if (start + len > data_.size()) {
			len = data_.size() - start;
		}

		return std::vector<uint8_t>(
			data_.begin() + start,
			data_.begin() + start + len
		);
	}

	// ------------------------------------------------------------------
	// QRBitBuffer::toBytes
	// ------------------------------------------------------------------

	/**
	 * @brief 将 bit 序列打包成字节序列（MSB 优先）
	 *
	 * 打包规则：
	 *  - 每 8 个 bit 组成 1 个 byte
	 *  - bit[0] → byte 的最高位
	 *  - 最后不足 8 位时：
	 *      在低位补 0（符合 QR Code padding 语义）
	 *
	 * 示例：
	 *   bits = [1 0 1 1]
	 *   => 10110000 (0xB0)
	 *
	 * 使用场景：
	 *  - 生成 codewords
	 *  - 传给 Reed-Solomon 编码器
	 */
	std::vector<uint8_t> QRBitBuffer::toBytes() const
	{
		std::vector<uint8_t> bytes;
		bytes.reserve((data_.size() + 7) / 8);

		uint8_t current = 0; // 当前正在构造的 byte
		int count = 0;       // 已写入 current 的 bit 数

		for (uint8_t b : data_) {
			// 左移一位，把新 bit 放到最低位
			current = (current << 1) | (b & 1);
			count++;

			// 收满 8 bit，输出一个字节
			if (count == 8) {
				bytes.push_back(current);
				current = 0;
				count = 0;
			}
		}

		// 处理最后不足 8 bit 的情况
		if (count > 0) {
			// 左移补 0，使其成为完整 byte
			current <<= (8 - count);
			bytes.push_back(current);
		}

		return bytes;
	}

	// ------------------------------------------------------------------
	// QRBitBuffer::back
	// ------------------------------------------------------------------

	/**
	 * @brief 返回最后一个 bit
	 *
	 * @return
	 *  - buffer 为空时返回 0
	 *  - 否则返回最后一个 bit（0 / 1）
	 *
	 * 主要用于：
	 *  - 编码过程中的快速检查
	 *  - 调试辅助
	 */
	uint8_t QRBitBuffer::back() const noexcept
	{
		return data_.empty() ? 0 : data_.back();
	}

} // namespace qr


