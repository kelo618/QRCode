#pragma once
#include <vector>
#include <cstdint>

namespace qr {

	class QRBitBuffer {
	public:
		// 添加单个 bit
		void pushBit(uint8_t bit);
		// 添加多位（高位在前）
		void pushBits(uint32_t val, int count);
		// 添加字节数组
		void pushBytes(const std::vector<uint8_t>& bytes);
		// 清空 buffer
		void clear() noexcept;
		// 获取指定范围 bit
		std::vector<uint8_t> slice(size_t start, size_t len) const;
		// 按字节导出
		std::vector<uint8_t> toBytes() const;
		// 获取最后一个 bit
		uint8_t back() const noexcept;
		// 大小和访问
		const std::vector<uint8_t>& data() const noexcept;
		size_t size() const noexcept;
		uint8_t operator[](size_t idx) const noexcept { return m_data[idx]; }

	private:
		std::vector<uint8_t> m_data; // 每个元素表示一个 bit，0 或 1
	};

}
