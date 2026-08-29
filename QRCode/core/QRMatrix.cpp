/************************************************************
 * File: QRMatrix.cpp
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   实现 Model 2 QR 方形矩阵的紧凑单元访问，以及定位、分隔、定时和对齐图形绘制。
 *   每个单元用两个有效位同时表达颜色与功能属性，避免维护彼此平行的双缓冲区。
 ************************************************************/

#include "QRMatrix.h"

#include <cassert>

namespace qr {

	QRMatrix::QRMatrix(int size) :
		size_(size),
		cells_(static_cast<size_t>(size) * static_cast<size_t>(size), 0U)
	{
		// QR Model 2 的版本表只会产生正数边长，断言用于尽早暴露编码器内部错误。
		assert(size > 0);
	}

	size_t QRMatrix::index(int x, int y) const noexcept
	{
		return static_cast<size_t>(y) * static_cast<size_t>(size_) + static_cast<size_t>(x);
	}

	uint8_t QRMatrix::get(int x, int y) const noexcept
	{
		return cells_[index(x, y)] & kDark;
	}

	void QRMatrix::set(int x, int y, uint8_t value) noexcept
	{
		uint8_t& cell = cells_[index(x, y)];
		cell = static_cast<uint8_t>((cell & kFunction) | (value != 0U ? kDark : 0U));
	}

	void QRMatrix::setFunction(int x, int y, uint8_t value) noexcept
	{
		cells_[index(x, y)] = static_cast<uint8_t>(kFunction | (value != 0U ? kDark : 0U));
	}

	bool QRMatrix::isFunction(int x, int y) const noexcept
	{
		return (cells_[index(x, y)] & kFunction) != 0U;
	}

	void QRMatrix::drawFinder(int originX, int originY) noexcept
	{
		for (int y = 0; y < 7; ++y) {
			for (int x = 0; x < 7; ++x) {
				const bool border = x == 0 || x == 6 || y == 0 || y == 6;
				const bool center = x >= 2 && x <= 4 && y >= 2 && y <= 4;
				setFunction(originX + x, originY + y, border || center ? 1U : 0U);
			}
		}
	}

	void QRMatrix::drawSeparator(int originX, int originY) noexcept
	{
		for (int y = -1; y <= 7; ++y) {
			for (int x = -1; x <= 7; ++x) {
				const int targetX = originX + x; ///< 当前分隔模块的矩阵列坐标。
				const int targetY = originY + y; ///< 当前分隔模块的矩阵行坐标。
				if (targetX < 0 || targetY < 0 || targetX >= size_ || targetY >= size_) {
					continue;
				}
				if (x >= 0 && x < 7 && y >= 0 && y < 7) {
					continue;
				}
				setFunction(targetX, targetY, 0U);
			}
		}
	}

	void QRMatrix::drawTimingPatterns() noexcept
	{
		for (int coordinate = 0; coordinate < size_; ++coordinate) {
			const uint8_t value = coordinate % 2 == 0 ? 1U : 0U; ///< 定时线当前位置的交替深浅值。
			if (!isFunction(coordinate, 6)) {
				setFunction(coordinate, 6, value);
			}
			if (!isFunction(6, coordinate)) {
				setFunction(6, coordinate, value);
			}
		}
	}

	void QRMatrix::drawAlignment(int centerX, int centerY) noexcept
	{
		for (int offsetY = -2; offsetY <= 2; ++offsetY) {
			for (int offsetX = -2; offsetX <= 2; ++offsetX) {
				const int x = centerX + offsetX; ///< 当前对齐模块的矩阵列坐标。
				const int y = centerY + offsetY; ///< 当前对齐模块的矩阵行坐标。
				if (x < 0 || y < 0 || x >= size_ || y >= size_ || isFunction(x, y)) {
					continue;
				}
				const bool border = offsetX == -2 || offsetX == 2 || offsetY == -2 || offsetY == 2;
				const bool center = offsetX == 0 && offsetY == 0;
				setFunction(x, y, border || center ? 1U : 0U);
			}
		}
	}

} // namespace qr
