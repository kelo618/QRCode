#include "QRVersion.h"
#include <stdexcept>

namespace qr {

	// 各版本对齐图形中心（v1 无，v2+ 有）
	static const int ALIGNMENT[40][7] = {
		{0}, // v1
		{6, 18}, // v2
		{6, 22}, // v3
		{6, 26}, // v4
		{6, 30}, // v5
		{6, 34}, // v6
		{6, 22, 38}, // v7
		{6, 24, 42}, // v8
		{6, 26, 46}, // v9
		{6, 28, 50}, // v10
		// … 可继续补充至 v40
	};

	// v1~v10 数据容量表（示例，单位字节）
// [版本][ECLevel L/M/Q/H]
	const QRVersion::VersionInfo QRVersion::VERSION_TABLE[40][4] = {
		{{19, 7, 1}, {16, 10, 1}, {13, 13, 1}, {9, 17, 1}}, // v1
		{{34, 10, 1}, {28, 16, 1}, {22, 22, 1}, {16, 28, 1}}, // v2
		{{55, 15, 1}, {44, 26, 1}, {34, 18, 2}, {26, 22, 2}}, // v3
		{{80, 20, 1}, {64, 18, 2}, {48, 26, 2}, {36, 16, 4}}, // v4
		{{108, 26, 1}, {86, 24, 2}, {62, 18, 2}, {46, 22, 2}}, // v5
		{{136, 18, 2}, {108, 16, 4}, {76, 24, 4}, {60, 28, 4}}, // v6
		{{156, 20, 2}, {124, 18, 4}, {88, 26, 4}, {66, 24, 4}}, // v7
		{{194, 24, 2}, {154, 22, 4}, {110, 22, 4}, {86, 26, 4}}, // v8
		{{232, 30, 2}, {182, 22, 4}, {132, 20, 4}, {100, 24, 4}}, // v9
		{{274, 18, 2}, {216, 26, 4}, {154, 24, 4}, {122, 26, 4}}, // v10
		// … v11~v40 需补全标准表
	};

	QRVersion::QRVersion(int version) : m_version(version)
	{
		if (version < 1 || version > 40)
			throw std::runtime_error("QRVersion: version must be 1~40");

		// 填充对齐坐标
		if (version == 1)
			m_alignmentCenters.clear();
		else {
			int n = 0;
			while (ALIGNMENT[version - 1][n] != 0) ++n;
			m_alignmentCenters.assign(ALIGNMENT[version - 1], ALIGNMENT[version - 1] + n);
		}
	}

	int QRVersion::size() const noexcept
	{
		return 21 + 4 * (m_version - 1);
	}

	int QRVersion::totalDataCodewords(ECLevel level) const noexcept {
		return VERSION_TABLE[m_version - 1][static_cast<int>(level)].totalDataCodewords;
	}

	int QRVersion::ecCodewordsPerBlock(ECLevel level) const noexcept {
		return VERSION_TABLE[m_version - 1][static_cast<int>(level)].ecCodewordsPerBlock;
	}

	int QRVersion::numBlocks(ECLevel level) const noexcept {
		return VERSION_TABLE[m_version - 1][static_cast<int>(level)].numBlocks;
	}

	//const std::vector<int>& QRVersion::alignmentCenters() const noexcept
	//{
	//	static const std::vector<std::vector<int>> table = {
	//		{},             // v1
	//		{6, 18},        // v2
	//		{6, 22},        // v3
	//		{6, 26},        // v4
	//		{6, 30},        // v5
	//		{6, 34},        // v6
	//		{6, 22, 38},	// v7
	//		{6, 24, 42},    // v8
	//		{6, 26, 46},    // v9
	//		{6, 28, 50}     // v10
	//	};

	//	return table[m_version - 1];
	//}

}