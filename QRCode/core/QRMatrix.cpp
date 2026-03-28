/**
 * @file QRMatrix.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief QR matrix storage and function-pattern drawing implementation.
 *
 * - 实现 `QRMatrix` 的模块存储、角色管理和功能图形绘制逻辑。
 *
 * - Implements `QRMatrix` storage, role management, and function-pattern drawing.
 */

#include "QRMatrix.h"

#include <algorithm>

namespace qr {

	QRMatrix::QRMatrix(int size) :
		size_(size),
		values_(size* size, 0),
		roles_(size* size, static_cast<uint8_t>(ModuleRole::Data))
	{
	}

	uint8_t QRMatrix::get(int x, int y) const noexcept
	{
		return values_[index(x, y)];
	}

	void QRMatrix::set(int x, int y, uint8_t value) noexcept
	{
		values_[index(x, y)] = value;
	}

	ModuleRole QRMatrix::role(int x, int y) const noexcept
	{
		return static_cast<ModuleRole>(roles_[index(x, y)]);
	}

	void QRMatrix::setRole(int x, int y, ModuleRole role) noexcept
	{
		roles_[index(x, y)] = static_cast<uint8_t>(role);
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
		std::fill(values_.begin(), values_.end(), value);
		std::fill(roles_.begin(), roles_.end(), static_cast<uint8_t>(ModuleRole::Data));
	}

	void QRMatrix::drawFinder(int originX, int originY)
	{
		for (int y = 0; y < 7; ++y) {
			for (int x = 0; x < 7; ++x) {
				const bool isBorder = (x == 0 || x == 6 || y == 0 || y == 6);
				const bool isCenter = (x >= 2 && x <= 4 && y >= 2 && y <= 4);
				const uint8_t value = (isBorder || isCenter) ? 1 : 0;

				set(originX + x, originY + y, value);
				setRole(originX + x, originY + y, ModuleRole::Function);
			}
		}
	}

	void QRMatrix::drawSeparator(int originX, int originY)
	{
		for (int y = -1; y <= 7; ++y) {
			for (int x = -1; x <= 7; ++x) {
				const int xx = originX + x;
				const int yy = originY + y;

				if (xx < 0 || yy < 0 || xx >= size() || yy >= size()) {
					continue;
				}
				if (x >= 0 && x < 7 && y >= 0 && y < 7) {
					continue;
				}

				set(xx, yy, 0);
				setRole(xx, yy, ModuleRole::Function);
			}
		}
	}

	void QRMatrix::drawTimingPatterns()
	{
		const int matrixSize = size();

		for (int x = 0; x < matrixSize; ++x) {
			if (isFunction(x, 6)) {
				continue;
			}
			const uint8_t value = (x % 2 == 0) ? 1 : 0;
			set(x, 6, value);
			setRole(x, 6, ModuleRole::Function);
		}

		for (int y = 0; y < matrixSize; ++y) {
			if (isFunction(6, y)) {
				continue;
			}
			const uint8_t value = (y % 2 == 0) ? 1 : 0;
			set(6, y, value);
			setRole(6, y, ModuleRole::Function);
		}
	}

	void QRMatrix::drawAlignment(int centerX, int centerY)
	{
		for (int dy = -2; dy <= 2; ++dy) {
			for (int dx = -2; dx <= 2; ++dx) {
				const int x = centerX + dx;
				const int y = centerY + dy;

				if (x < 0 || y < 0 || x >= size() || y >= size()) {
					continue;
				}
				if (isFunction(x, y)) {
					continue;
				}

				const bool isBorder = (dx == -2 || dx == 2 || dy == -2 || dy == 2);
				const bool isCenter = (dx == 0 && dy == 0);
				const uint8_t value = (isBorder || isCenter) ? 1 : 0;

				set(x, y, value);
				setRole(x, y, ModuleRole::Function);
			}
		}
	}

} // namespace qr
