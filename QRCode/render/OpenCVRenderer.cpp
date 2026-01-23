#include "OpenCVRenderer.h"

namespace qr {

	bool OpenCVRenderer::render(
		const QRMatrix& matrix,
		const std::string& filename,
		int moduleSize,
		int quietZoneModules
	)
	{
		const int n = matrix.size();

		if (n <= 0 || moduleSize <= 0 || quietZoneModules < 0)
			return false;

		const int border = quietZoneModules;
		const int totalModules = n + border * 2;
		const int imgSize = totalModules * moduleSize;

		// Create white background image (grayscale or color, here use BGR).
		cv::Mat image(imgSize, imgSize, CV_8UC3, cv::Scalar(255, 255, 255));

		// Draw black modules for value == 1.
		for (int y = 0; y < n; ++y) {
			for (int x = 0; x < n; ++x) {
				if (matrix.get(x, y)) {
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
		}

		// Write to file. Returns true on success.
		return cv::imwrite(filename, image);
	}

}

