/**
 * @file QRBitBuffer.h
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
	 * @brief 位级缓冲区（Bit Buffer）
	 *
	 * QR Code 编码的核心中间结构，用于按「bit」粒度顺序存储数据。
	 *
	 * 设计原则：
	 *   - 每个元素表示 1 个 bit（0 或 1）
	 *   - 写入顺序即编码顺序（MSB → LSB 由调用方保证）
	 *   - 不关心 QR 版本 / 容量 / 纠错，仅做纯 bit 管理
	 *
	 * 典型使用场景：
	 *   - 模式指示符（Mode Indicator）
	 *   - 字符数指示符（Character Count Indicator）
	 *   - 数据编码（Byte / Numeric / Alphanumeric）
	 *   - Terminator / Padding
	 *   - 最终 bit stream 交给 Reed-Solomon 分块
	 */
	class QRBitBuffer {
	public:
		/**
		 * @brief 向缓冲区追加 1 个 bit
		 *
		 * @param bit 取值应为 0 或 1（非 0 将被视为 1）
		 */
		void pushBit(uint8_t bit);

		/**
		 * @brief 向缓冲区追加多个 bit（高位在前）
		 *
		 * 示例：
		 *   pushBits(0b101, 3) → 1,0,1
		 *
		 * @param val    待写入的值
		 * @param count  写入的 bit 数，从 val 的高位开始
		 */
		void pushBits(uint32_t val, int count);

		/**
		 * @brief 按字节写入数据（每字节 8 bit，高位在前）
		 *
		 * 常用于 Byte 模式数据写入。
		 *
		 * @param bytes 字节数组
		 */
		void pushBytes(const std::vector<uint8_t>& bytes);

		/**
		 * @brief 清空缓冲区
		 */
		void clear() noexcept;

		/**
		 * @brief 获取指定区间的 bit 子序列
		 *
		 * 不改变原 buffer，常用于：
		 *   - RS 分块
		 *   - Debug / 测试验证
		 *
		 * @param start 起始 bit 下标
		 * @param len   需要的 bit 数量
		 * @return      bit 向量（0 / 1）
		 */
		std::vector<uint8_t> slice(size_t start, size_t len) const;

		/**
		 * @brief 按 8 bit 打包导出为字节数组
		 *
		 * 规则：
		 *   - 每 8 个 bit 组成 1 个字节
		 *   - bit 顺序：高位在前
		 *   - 若 bit 数不是 8 的整数倍，调用方需保证已补齐
		 *
		 * @return 字节数组
		 */
		std::vector<uint8_t> toBytes() const;

		/**
		 * @brief 获取最后一个 bit
		 *
		 * @return 0 或 1
		 */
		uint8_t back() const noexcept;

		/**
		 * @brief 获取内部 bit 数据的只读引用
		 *
		 * @return bit 向量（每个元素为 0 或 1）
		 */
		const std::vector<uint8_t>& data() const noexcept;

		/**
		 * @brief 获取当前 bit 数量
		 */
		size_t size() const noexcept;

		/**
		 * @brief 随机访问 bit
		 *
		 * @param idx bit 下标
		 * @return    0 或 1
		 */
		uint8_t operator[](size_t idx) const noexcept { return data_[idx]; }

	private:
		/**
		 * @brief bit 存储容器
		 *
		 * 每个元素表示 1 个 bit：
		 *   - 0：白模块
		 *   - 1：黑模块
		 *
		 * 这样设计的原因：
		 *   - 便于调试与验证
		 *   - 逻辑清晰，不与字节对齐规则耦合
		 */
		std::vector<uint8_t> data_; ///< 中文: 位序列存储。 English: Bit-sequence storage.
	};

} // namespace qr


