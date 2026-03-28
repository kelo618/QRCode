/**
 * @file QRMatrix.h
 * @author kelo
 * @date 2026-03-28
 * @brief QR matrix storage and function-pattern drawing utilities.
 *
 * - 定义二维码矩阵的核心数据结构。
 * - 负责模块值、模块角色以及功能图形的基础绘制。
 *
 * - Defines the core QR matrix data structure.
 * - Handles module values, module roles, and basic drawing for function patterns.
 */

#pragma once

#include <cassert>
#include <cstdint>
#include <vector>

namespace qr {

	/**
	 * @brief 模块角色标记 / Module role marker.
	 *
	 * 中文:
	 * - 用于区分数据模块与功能模块。
	 * - 功能模块不参与数据填充和掩码翻转。
	 *

	 * - Distinguishes data modules from function modules.
	 * - Function modules must not be overwritten by payload placement or masking.
	 */
	enum class ModuleRole : uint8_t {
		Data = 0,     ///< 数据模块（含数据码与纠错码）。 Data module, including payload and ECC.
		Function = 1  ///< 功能模块（定位、定时、格式等）。 Function module such as finder, timing, or format.
	};

	/**
	 * @brief QR Code 模块矩阵 / Core QR module matrix.
	 *
	 * 中文:
	 * - `QRMatrix` 表示一个 `size × size` 的二维码模块矩阵。
	 * - 它存储模块颜色与角色信息，并提供功能图形绘制能力。
	 *

	 * - `QRMatrix` represents a `size × size` QR module matrix.
	 * - It stores both module colors and role metadata, and provides drawing
	 *   helpers for function patterns.
	 */
	class QRMatrix {
	public:
		/**
		 * @brief 构造指定尺寸的矩阵 / Construct a matrix with the given size.
		 *
		 * @param size 边长（例如 Version 2 为 25）。 Side length, for example 25 for version 2.
		 */
		explicit QRMatrix(int size);

		/**
		 * @brief 返回矩阵尺寸 / Return the matrix side length.
		 */
		[[nodiscard]] int size() const noexcept { return size_; }

		// ================= 模块值访问 / Value access =================

		/**
		 * @brief 获取模块值 / Get the module value.
		 *
		 * @param x 列坐标。 Zero-based column index.
		 * @param y 行坐标。 Zero-based row index.
		 * @return `0` 为白色，`1` 为黑色。 `0` for white, `1` for black.
		 */
		uint8_t get(int x, int y) const noexcept;

		/**
		 * @brief 设置模块值 / Set the module value.
		 *
		 * @param x 列坐标。 Zero-based column index.
		 * @param y 行坐标。 Zero-based row index.
		 * @param value `0` 为白色，`1` 为黑色。 `0` for white, `1` for black.
		 */
		void set(int x, int y, uint8_t value) noexcept;

		// ================= 角色访问 / Role access =================

		/**
		 * @brief 获取模块角色 / Get the module role.
		 */
		ModuleRole role(int x, int y) const noexcept;

		/**
		 * @brief 设置模块角色 / Set the module role.
		 */
		void setRole(int x, int y, ModuleRole role) noexcept;

		// ================= 组合判断 / Combined checks =================

		/**
		 * @brief 判断是否为数据模块 / Check whether a module is data.
		 */
		bool isData(int x, int y) const noexcept;

		/**
		 * @brief 判断是否为功能模块 / Check whether a module is functional.
		 */
		bool isFunction(int x, int y) const noexcept;

		// ================= 原始访问 / Raw storage access =================

		/**
		 * @brief 获取模块值数组 / Get the raw value buffer.
		 */
		const std::vector<uint8_t>& values() const noexcept { return values_; }

		/**
		 * @brief 获取模块角色数组 / Get the raw role buffer.
		 */
		const std::vector<uint8_t>& roles() const noexcept { return roles_; }

		// ================= 初始化 / Initialization =================

		/**
		 * @brief 清空矩阵 / Reset the matrix to a known state.
		 */
		void clear(uint8_t value = 0) noexcept;

		// ================= 功能图形绘制 / Function pattern drawing =================

		/**
		 * @brief 绘制定位图形 / Draw a 7x7 finder pattern.
		 */
		void drawFinder(int originX, int originY);

		/**
		 * @brief 绘制定位分隔带 / Draw the one-module finder separator.
		 */
		void drawSeparator(int originX, int originY);

		/**
		 * @brief 绘制定时线 / Draw timing patterns.
		 */
		void drawTimingPatterns();

		/**
		 * @brief 绘制对齐图形 / Draw a 5x5 alignment pattern.
		 */
		void drawAlignment(int centerX, int centerY);

	private:
		/**
		 * @brief 将二维坐标映射为线性索引 / Convert `(x, y)` to a row-major index.
		 */
		inline int index(int x, int y) const noexcept {
			return y * size_ + x;
		}

	private:
		int size_; ///< 矩阵边长。 Matrix side length.
		std::vector<uint8_t> values_; ///< 模块颜色缓冲区。 Module color buffer in row-major order.
		std::vector<uint8_t> roles_; ///< 模块角色缓冲区。 Module role buffer aligned with `values_`.
	};

} // namespace qr
