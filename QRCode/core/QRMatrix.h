#pragma once

#include <vector>
#include <cstdint>
#include <cassert>

namespace qr {

	enum class ModuleRole : uint8_t {
		Data = 0,     // 数据模块
		Function = 1  // 功能模块（Finder / Timing / etc.）
	};

	class QRMatrix {
	public:
		explicit QRMatrix(int size);

		[[nodiscard]] int size() const noexcept { return m_size; }

		// ---- value access ----
		uint8_t get(int x, int y) const noexcept;
		void    set(int x, int y, uint8_t value) noexcept;

		// ---- role access ----
		ModuleRole role(int x, int y) const noexcept;
		void       setRole(int x, int y, ModuleRole role) noexcept;

		// ---- combined helpers ----
		bool isData(int x, int y) const noexcept;
		bool isFunction(int x, int y) const noexcept;

		// ---- raw access (for performance / renderer) ----
		const std::vector<uint8_t>& values() const noexcept { return m_values; }
		const std::vector<uint8_t>& roles()  const noexcept { return m_roles; }

		// ---- debug helpers ----
		void clear(uint8_t value = 0) noexcept;


		void drawFinder(int originX, int originY);
		void drawSeparator(int ox, int oy);
		void drawTimingPatterns();
		void drawAlignment(int cx, int cy);

	private:
		inline int index(int x, int y) const noexcept {
			return y * m_size + x;
		}
	private:
		int m_size;

		// size * size, row-major: index = y * size + x
		std::vector<uint8_t> m_values; // 0 = white, 1 = black
		std::vector<uint8_t> m_roles;  // ModuleRole
	};

} // namespace qr
