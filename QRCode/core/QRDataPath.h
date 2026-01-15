#pragma once
#include <vector>
#include <utility>
#include "../core/QRMatrix.h"

namespace qr {

	// 生成矩阵数据区的填充路径（dataPath）
	std::vector<std::pair<int, int>> generateDataPath(const QRMatrix& matrix);

	// 用 bit 流填充 QRMatrix
	void fillDataBits(QRMatrix& matrix,
		const std::vector<std::pair<int, int>>& path,
		const std::vector<uint8_t>& bits);

	// 生成 dataPath 并用 bit 流填充矩阵
	inline void fillMatrixWithBits(QRMatrix& matrix, const std::vector<uint8_t>& bits) {
		auto path = generateDataPath(matrix);
		fillDataBits(matrix, path, bits);
	}
	// 调试输出路径
	void debugPrintPath(const std::vector<std::pair<int, int>>& path);

}
