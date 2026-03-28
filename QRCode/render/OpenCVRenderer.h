/**
 * @file OpenCVRenderer.h
 * @author kelo
 * @date 2026-03-28
 * @brief OpenCV-based QR renderer declaration.
 *
 * - 定义基于 OpenCV 的二维码渲染器。
 * - 适用于示例程序、调试工具与桌面可视化场景。
 *
 * - Declares the OpenCV-based QR renderer.
 * - Intended for demos, debugging tools, and desktop visualization.
 */

#pragma once

#include <string>

#include "IRenderer.h"

namespace qr {

	/**
	 * @brief OpenCV 渲染器 / OpenCV-backed renderer.
	 */
	class OpenCVRenderer : public IRenderer {
	public:
		OpenCVRenderer() = default;
		~OpenCVRenderer() override = default;

		/**
		 * @brief 渲染二维码矩阵到 OpenCV 图像 / Render a QR matrix to an OpenCV image.
		 */
		cv::Mat render(
			const QRMatrix& matrix,
			const std::string& filename = "",
			int moduleSize = 10,
			int quietZoneModules = 4
		) override;
	};

} // namespace qr
