#include <iostream>
#include <string>

#include "../core/QREncoder.h"
#include "../core/QRMatrix.h"
#include "../core/QRVersion.h"
#include "../render/OpenCVRenderer.h"

using namespace qr;

static void dumpMatrix(const QRMatrix& m)
{
	const int n = m.size();
	for (int y = 0; y < n; ++y) {
		for (int x = 0; x < n; ++x) {
			std::cout << (m.get(x, y) ? "##" : "  ");
		}
		std::cout << '\n';
	}
}

int main()
{
	QREncoder encoder;

	std::string text = "HELLO QR";
	ECLevel ecLevel = ECLevel::M;

	// 1) encode to logical matrix
	QRMatrix matrix = encoder.encode(text, ecLevel);

	// Console dump for quick inspection (optional)
	std::cout << "QR matrix (1 = black, 0 = white):" << std::endl;
	dumpMatrix(matrix);

	// 2) render to image using OpenCV
	OpenCVRenderer renderer;

	const std::string filename = "qrcode_hello_qr.png";
	const int moduleSize = 16;      // pixels per module
	const int quietZone = 4;        // modules

	if (renderer.render(matrix, filename, moduleSize, quietZone)) {
		std::cout << "QR code image saved to \"" << filename << "\"" << std::endl;
	}
	else {
		std::cerr << "Failed to save QR code image to \"" << filename << "\"" << std::endl;
	}

	return 0;
}

