/**
 * @file OpenCVRenderer.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief OpenCV-based QR renderer implementation.
 *
 * - 实现基于 OpenCV 的二维码位图渲染。
 *
 * - Implements QR bitmap rendering with OpenCV.
 */

#include "OpenCVRenderer.h"

namespace qr {

	cv::Mat OpenCVRenderer::render(
		const QRMatrix& matrix,
		const std::string& filename,
		int moduleSize,
		int quietZoneModules
	)
	{
		const int matrixSize = matrix.size();
		const int border = quietZoneModules;
		const int totalModules = matrixSize + border * 2;
		const int imageSize = totalModules * moduleSize;

		cv::Mat image(imageSize, imageSize, CV_8UC3, cv::Scalar(255, 255, 255));

		for (int y = 0; y < matrixSize; ++y) {
			for (int x = 0; x < matrixSize; ++x) {
				if (matrix.get(x, y) == 0) {
					continue;
				}

				const int px = (x + border) * moduleSize;
				const int py = (y + border) * moduleSize;
				cv::rectangle(
					image,
					cv::Rect(px, py, moduleSize, moduleSize),
					cv::Scalar(0, 0, 0),
					cv::FILLED
				);
			}
		}

		if (!filename.empty()) {
			cv::imwrite(filename, image);
		}
		return image;
	}

} // namespace qr
