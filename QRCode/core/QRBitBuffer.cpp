#include "../core/QRBitBuffer.h"

namespace qr {

	void QRBitBuffer::pushBit(uint8_t bit)
	{
		m_data.push_back(bit ? 1 : 0);
	}

	void QRBitBuffer::pushBits(uint32_t val, int count)
	{
		for (int i = count - 1; i >= 0; --i) {
			pushBit((val >> i) & 1);
		}
	}

	void QRBitBuffer::pushBytes(const std::vector<uint8_t>& bytes)
	{
		for (uint8_t b : bytes) {
			pushBits(b, 8);
		}
	}

	const std::vector<uint8_t>& QRBitBuffer::data() const noexcept { return m_data; }

	size_t QRBitBuffer::size() const noexcept { return m_data.size(); }

	void QRBitBuffer::clear() noexcept { m_data.clear(); }

	std::vector<uint8_t> QRBitBuffer::slice(size_t start, size_t len) const {
		if (start + len > m_data.size()) len = m_data.size() - start;
		return std::vector<uint8_t>(m_data.begin() + start, m_data.begin() + start + len);
	}

	std::vector<uint8_t> QRBitBuffer::toBytes() const {
		std::vector<uint8_t> bytes;
		bytes.reserve((m_data.size() + 7) / 8);
		uint8_t current = 0;
		int count = 0;
		for (uint8_t b : m_data) {
			current = (current << 1) | (b & 1);
			count++;
			if (count == 8) {
				bytes.push_back(current);
				current = 0;
				count = 0;
			}
		}
		if (count > 0) {
			current <<= (8 - count); // pad ×îºóÒ» byte
			bytes.push_back(current);
		}
		return bytes;
	}

	uint8_t QRBitBuffer::back() const noexcept { return m_data.empty() ? 0 : m_data.back(); }

}
