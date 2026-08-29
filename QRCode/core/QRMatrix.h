/************************************************************
 * File: QRMatrix.h
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   定义仅服务于 Model 2 QR 的方形矩阵，以单字节单元同时保存深浅值和功能模块标记。
 *   编码器负责写入协议图形与数据，渲染器只读取最终颜色和功能属性，不暴露原始缓冲区。
 ************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace qr {

	/** @brief 保存 Model 2 QR 的模块值，并提供必要的功能图形绘制操作。 */
	class QRMatrix {
	public:
		/**
		 * @brief 构造指定边长的空白方形矩阵。
		 * @param size 模块边长，必须大于零。
		 */
		explicit QRMatrix(int size);

		/** @brief 返回矩阵的模块边长。 */
		[[nodiscard]] int size() const noexcept { return size_; }

		/**
		 * @brief 读取指定模块的深浅值。
		 * @param x 从零开始的列坐标。
		 * @param y 从零开始的行坐标。
		 * @return 深色模块返回 1，浅色模块返回 0。
		 */
		[[nodiscard]] uint8_t get(int x, int y) const noexcept;

		/**
		 * @brief 写入数据模块的深浅值，同时保留原有功能标记。
		 * @param x 从零开始的列坐标。
		 * @param y 从零开始的行坐标。
		 * @param value 非零值表示深色模块。
		 */
		void set(int x, int y, uint8_t value) noexcept;

		/**
		 * @brief 写入功能模块并设置不可参与数据填充和掩码的标记。
		 * @param x 从零开始的列坐标。
		 * @param y 从零开始的行坐标。
		 * @param value 非零值表示深色模块。
		 */
		void setFunction(int x, int y, uint8_t value) noexcept;

		/** @brief 判断指定位置是否属于定位、定时、格式等功能模块。 */
		[[nodiscard]] bool isFunction(int x, int y) const noexcept;

		/** @brief 在给定左上角绘制 7×7 定位图形。 */
		void drawFinder(int originX, int originY) noexcept;

		/** @brief 在定位图形外沿绘制一模块宽的浅色分隔带。 */
		void drawSeparator(int originX, int originY) noexcept;

		/** @brief 绘制第六行和第六列的交替定时图形。 */
		void drawTimingPatterns() noexcept;

		/** @brief 以给定中心绘制 5×5 对齐图形，且不覆盖既有功能模块。 */
		void drawAlignment(int centerX, int centerY) noexcept;

	private:
		/** @brief 把二维模块坐标转换成行优先缓冲区索引。 */
		[[nodiscard]] size_t index(int x, int y) const noexcept;

		static constexpr uint8_t kDark = 0x01U; ///< 单元中的深色值位。
		static constexpr uint8_t kFunction = 0x02U; ///< 单元中的功能模块标记位。
		int size_; ///< Model 2 方形矩阵的模块边长。
		std::vector<uint8_t> cells_; ///< 同时保存颜色与功能标记的行优先单元缓冲区。
	};

} // namespace qr
