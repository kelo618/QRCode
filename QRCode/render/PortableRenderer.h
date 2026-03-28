/**
 * @file PortableRenderer.h
 * @author kelo
 * @date 2026-03-28
 * @brief Dependency-free QR output helpers.
 *
 * - 定义无 OpenCV 依赖的二维码输出工具。
 * - 支持模块缓冲区、SVG 与 PNG 输出。
 *
 * - Defines dependency-free QR output helpers.
 * - Supports module buffers, SVG output, and PNG output.
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../core/QRMatrix.h"

namespace qr {

	/**
	 * @brief 渲染参数 / Portable render options.
	 */
	struct PortableRenderOptions {
		int moduleSize = 10; ///< 单模块像素大小。 Pixel size per module.
		int quietZoneModules = 4; ///< 静区宽度（模块数）。 Quiet-zone width in modules.
	};

	/**
	 * @brief 无依赖渲染器 / Dependency-free rendering helpers.
	 */
	class PortableRenderer {
	public:
		/**
		 * @brief 导出模块缓冲区 / Export the raw module buffer.
		 */
		static std::vector<uint8_t> toModuleBuffer(const QRMatrix& matrix);

		/**
		 * @brief 渲染为 SVG 文本 / Convert the matrix to SVG markup.
		 */
		static std::string toSvg(
			const QRMatrix& matrix,
			const PortableRenderOptions& options = {}
		);

		/**
		 * @brief 写出 SVG 文件 / Write an SVG file to disk.
		 */
		static bool writeSvg(
			const QRMatrix& matrix,
			const std::string& outputPath,
			const PortableRenderOptions& options = {}
		);

		/**
		 * @brief 写出 PNG 文件 / Write a PNG file to disk.
		 */
		static bool writePng(
			const QRMatrix& matrix,
			const std::string& outputPath,
			const PortableRenderOptions& options = {}
		);
	};

} // namespace qr
