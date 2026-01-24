#include "../core/QREncoder.h"
#include "../render/OpenCVRenderer.h"

#include <opencv2/opencv.hpp>

using namespace qr;

int main()
{
	QREncoder encoder;

	std::string text = "123";
	ECLevel ecLevel = ECLevel::M;

	QRMatrix matrix = encoder.encode(text, ecLevel);


	//const int moduleSize = 16;
	//const int quietZone = 4;
	//const std::string filename = "qrcode_hello_qr.png";

	OpenCVRenderer renderer;
	auto image = renderer.render(matrix, "qrcode_hello_qr.png", 16, 4);

	if (!image.empty())
	{
		cv::imshow("Generated QR Code", image);
		cv::waitKey(0);
		cv::destroyWindow("Generated QR Code");
	}

	return 0;
}

