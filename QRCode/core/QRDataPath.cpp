#include "../core/QRDataPath.h"
#include <iostream>

namespace qr {

	std::vector<std::pair<int, int>> generateDataPath(const QRMatrix& m)
	{
		const int n = m.size();
		std::vector<std::pair<int, int>> path;

		int x = n - 1;
		int y = n - 1;
		int dir = -1; // -1 = up, +1 = down

		while (x > 0) {
			if (x == 6) x--; // skip vertical timing

			int yy = y;
			while (yy >= 0 && yy < n) {
				for (int dx = 0; dx < 2; ++dx) {
					int xx = x - dx;
					if (xx < 0) continue;
					if (m.isData(xx, yy)) {
						path.emplace_back(xx, yy);
					}
				}
				yy += dir;
			}
			dir = -dir;       // 翻转方向
			y = (dir == 1) ? 0 : n - 1; // 下一列开始点
			x -= 2;           // 左移两列
		}

		return path;
	}

	void fillDataBits(QRMatrix& matrix,
		const std::vector<std::pair<int, int>>& path,
		const std::vector<uint8_t>& bits)
	{
		size_t n = std::min(path.size(), bits.size());
		for (size_t i = 0; i < n; ++i) {
			auto [x, y] = path[i];
			matrix.set(x, y, bits[i] ? 1 : 0);
			matrix.setRole(x, y, ModuleRole::Data);
		}
	}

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
