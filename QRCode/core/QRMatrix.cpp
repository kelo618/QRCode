#include "QRMatrix.h"

namespace qr {

	QRMatrix::QRMatrix(int size) :
		m_size(size),
		m_values(size* size, 0),
		m_roles(size* size, static_cast<uint8_t>(ModuleRole::Data))
	{
	}

	uint8_t QRMatrix::get(int x, int y) const noexcept
	{
		return m_values[index(x, y)];
	}

	void QRMatrix::set(int x, int y, uint8_t value) noexcept
	{
		m_values[index(x, y)] = value;
	}

	ModuleRole QRMatrix::role(int x, int y) const noexcept
	{
		return static_cast<ModuleRole>(m_roles[index(x, y)]);
	}

	void QRMatrix::setRole(int x, int y, ModuleRole role) noexcept
	{
		m_roles[index(x, y)] = (uint8_t)role;
	}

	bool QRMatrix::isData(int x, int y) const noexcept
	{
		return role(x, y) == ModuleRole::Data;
	}

	bool QRMatrix::isFunction(int x, int y) const noexcept
	{
		return role(x, y) != ModuleRole::Data;
	}

	void QRMatrix::clear(uint8_t value) noexcept
	{
		std::fill(m_values.begin(), m_values.end(), value);
		std::fill(
			m_roles.begin(),
			m_roles.end(),
			static_cast<uint8_t>(ModuleRole::Data)
		);
	}

	void QRMatrix::drawFinder(int ox, int oy)
	{
		for (int y = 0; y < 7; ++y) {
			for (int x = 0; x < 7; ++x) {

				const bool isBorder =
					(x == 0 || x == 6 || y == 0 || y == 6);

				const bool isCenter =
					(x >= 2 && x <= 4 && y >= 2 && y <= 4);

				const uint8_t value = (isBorder || isCenter) ? 1 : 0;

				set(ox + x, oy + y, value);
				setRole(ox + x, oy + y, ModuleRole::Function);
			}
		}
	}

	void QRMatrix::drawSeparator(int ox, int oy)
	{
		for (int y = -1; y <= 7; ++y) {
			for (int x = -1; x <= 7; ++x) {

				const int xx = ox + x;
				const int yy = oy + y;

				if (xx < 0 || yy < 0 || xx >= size() || yy >= size())
					continue;

				if (x >= 0 && x < 7 && y >= 0 && y < 7)
					continue; // Finder ±æÃÂ“—ª≠

				set(xx, yy, 0);
				setRole(xx, yy, ModuleRole::Function);
			}
		}
	}

	void QRMatrix::drawTimingPatterns()
	{
		const int n = size();

		// Horizontal timing (y = 6)
		for (int x = 0; x < n; ++x) {
			if (isFunction(x, 6))
				continue;

			const uint8_t value = (x % 2 == 0) ? 1 : 0;
			set(x, 6, value);
			setRole(x, 6, ModuleRole::Function);
		}

		// Vertical timing (x = 6)
		for (int y = 0; y < n; ++y) {
			if (isFunction(6, y))
				continue;

			const uint8_t value = (y % 2 == 0) ? 1 : 0;
			set(6, y, value);
			setRole(6, y, ModuleRole::Function);
		}
	}

	void QRMatrix::drawAlignment(int cx, int cy)
	{
		for (int dy = -2; dy <= 2; ++dy) {
			for (int dx = -2; dx <= 2; ++dx) {

				const int x = cx + dx;
				const int y = cy + dy;

				if (x < 0 || y < 0 || x >= size() || y >= size())
					continue;
				if (isFunction(x, y))
					continue; // ±‹»√ Finder / Timing

				const bool isBorder =
					(dx == -2 || dx == 2 || dy == -2 || dy == 2);

				const bool isCenter = (dx == 0 && dy == 0);

				const uint8_t value = (isBorder || isCenter) ? 1 : 0;

				set(x, y, value);
				setRole(x, y, ModuleRole::Function);
			}
		}
	}


}