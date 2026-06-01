/**
 * @file main.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief Minimal executable demo for generating a QR code from input text.
 *
 * - 展示“只传文本内容”的最简调用路径。
 * - 示例同时输出 OpenCV 图片、PNG 与 SVG。
 *
 * - Demonstrates the minimal call path that only requires a text payload.
 * - The demo outputs an OpenCV image, PNG, and SVG.
 */

#include "../core/QREncoder.h"
#include "../render/OpenCVRenderer.h"
#include "../render/PortableRenderer.h"

#include <opencv2/core/utils/logger.hpp>
#include <opencv2/highgui.hpp>

#include <iostream>
#include <string>

using namespace qr;

int main()
{
	cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_SILENT);

	const std::string text = "你好";

	QREncoder encoder;
	const auto result = encoder.encodeTextUtf8Simple(text);
	if (!result.ok()) {
		std::cerr << "Encode failed: " << result.message << std::endl;
		return 1;
	}

	PortableRenderOptions portableOptions;
	portableOptions.moduleSize = 16;
	portableOptions.quietZoneModules = 4;
	PortableRenderer::writePng(*result.matrix, "qrcode.png", portableOptions);
	PortableRenderer::writeSvg(*result.matrix, "qrcode.svg", portableOptions);

	const std::string windowName = "Generated QR Code";
	OpenCVRenderer renderer;
	auto image = renderer.render(*result.matrix, "qrcode_opencv.png", 16, 4);
	if (image.empty()) {
		std::cerr << "Render failed." << std::endl;
		return 1;
	}

	cv::imshow(windowName, image);
	cv::waitKey(0);

	try {
		if (cv::getWindowProperty(windowName, cv::WND_PROP_VISIBLE) >= 0.0) {
			cv::destroyWindow(windowName);
		}
	}
	catch (const cv::Exception&) {
	}

	return 0;
}
