#include "../core/QRDataPath.h"
#include <iostream>

namespace qr {

	std::vector<std::pair<int, int>> generateDataPath(const QRMatrix& m)
	{
		const int n = m.size();
		std::vector<std::pair<int, int>> path;
		path.reserve(n * n); // ??????? realloc

		bool upward = true;  // ??????

		// ?????????????
		for (int x = n - 1; x > 0; x -= 2) {

			// ???????????x == 6?
			if (x == 6) {
				x--;
			}

			if (upward) {
				// ????
				for (int y = n - 1; y >= 0; --y) {
					for (int dx = 0; dx < 2; ++dx) {
						int xx = x - dx;
						if (!m.isFunction(xx, y)) {
							path.emplace_back(xx, y);
						}
					}
				}
			}
			else {
				// ????
				for (int y = 0; y < n; ++y) {
					for (int dx = 0; dx < 2; ++dx) {
						int xx = x - dx;
						if (!m.isFunction(xx, y)) {
							path.emplace_back(xx, y);
						}
					}
				}
			}

			upward = !upward; // ??????????
		}

		return path;
	}

	void fillDataBits(QRMatrix& matrix,
		const std::vector<std::pair<int, int>>& path,
		const std::vector<uint8_t>& bits)
	{
		const size_t n = std::min(path.size(), bits.size());

		for (size_t i = 0; i < n; ++i) {
			const auto& [x, y] = path[i];
			matrix.set(x, y, bits[i] ? 1 : 0);
			// role 在 function 绘制阶段已经标注，
			// data 不需要再 setRole
		}
	}


	// 生成 dataPath 并用 bit 流填充矩阵
	//void fillMatrixWithBits(QRMatrix& matrix, const std::vector<uint8_t>& bits) {
	//	auto path = generateDataPath(matrix);
	//	fillDataBits(matrix, path, bits);
	//}

	// 调试输出路径
	void debugPrintPath(const std::vector<std::pair<int, int>>& path) {
		std::cout << "DataPath (total " << path.size() << " points):\n";
		for (size_t i = 0; i < path.size(); ++i) {
			std::cout << "(" << path[i].first << "," << path[i].second << ") ";
			if ((i + 1) % 10 == 0) std::cout << "\n";
		}
		std::cout << "\n";
	}

}
