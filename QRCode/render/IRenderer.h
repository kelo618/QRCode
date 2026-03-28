/**
 * @file IRenderer.h
 * @author kelo
 * @date 2026-03-28
 * @brief Common renderer interface for QR matrix visualization.
 *
 * - 定义二维码矩阵渲染接口。
 * - 供 OpenCV、无依赖位图输出或未来 GUI 渲染器统一复用。
 *
 * - Defines the renderer contract for QR matrix visualization.
 * - Shared by OpenCV, dependency-free bitmap output, or future GUI renderers.
 */

#pragma once

#include <string>

#include "../core/QRMatrix.h"

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

namespace qr {

	/**
	 * @brief QR 渲染接口 / QR renderer interface.
	 */
	class IRenderer {
	public:
		virtual ~IRenderer() = default;

		/**
		 * @brief 渲染二维码矩阵 / Render the QR matrix.
		 *
		 * @param matrix 输入矩阵。 Source QR matrix.
		 * @param filename 输出文件路径，可为空。 Output file path, may be empty.
		 * @param moduleSize 单模块像素大小。 Pixel size of a single module.
		 * @param quietZoneModules 静区宽度（以模块计）。 Quiet-zone width in modules.
		 * @return 渲染后的图像。 Rendered image.
		 */
		virtual cv::Mat render(
			const QRMatrix& matrix,
			const std::string& filename,
			int moduleSize = 10,
			int quietZoneModules = 4
		) = 0;
	};

} // namespace qr
