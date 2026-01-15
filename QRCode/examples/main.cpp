#include <iostream>
#include "../core/QRMatrix.h"
#include "../core/QRVersion.h"
#include "../core/QREncoder.h"
#include "../core/QRDataPath.h"
#include "../core/QRBitBuffer.h"

using namespace qr;

int main()
{
	QRVersion v(2);
	QRMatrix m(v.size());
	m.clear(0);
	// 1. 绘制功能区
	drawFunctionPatterns(m, v);

	// 2. 准备 BitBuffer（测试数据）
	QRBitBuffer buffer;
	std::string text = "HELLO QR!";
	buffer.pushBits(0b0100, 4);            // Byte 模式
	buffer.pushBits(static_cast<uint32_t>(text.size()), 8); // 长度
	for (unsigned char c : text) buffer.pushBits(c, 8);

	// 终止符和 pad (0xEC/0x11)
	while (buffer.size() % 8 != 0) buffer.pushBit(0);
	const std::vector<uint8_t> pads = { 0xEC, 0x11 };
	size_t padIdx = 0;

	auto path = generateDataPath(m);
	while ((buffer.size() / 8) < path.size() / 8) {
		buffer.pushBits(pads[padIdx % 2], 8);
		padIdx++;
	}

	// 3. 填充矩阵
	fillMatrixWithBits(m, buffer.data());

	// 4. 输出 ASCII 二维矩阵
	for (int y = 0; y < m.size(); ++y) {
		for (int x = 0; x < m.size(); ++x) {
			std::cout << (m.get(x, y) ? "██" : "  ");
		}
		std::cout << '\n';
	}

	return 0;
}
