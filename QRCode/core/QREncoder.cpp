#include "../core/QREncoder.h"
#include <iostream>

namespace qr {

	// ================================================================
	// QREncoder::encode
	// ================================================================
	/**
	 * @brief 将输入文本编码为 QRMatrix（完整二维码矩阵）
	 *
	 * 编码流程（对应 QR 标准）：
	 *  1. 选择版本（version）
	 *  2. 初始化矩阵
	 *  3. 绘制所有功能图形（Function Patterns）
	 *  4. 数据编码（Byte mode + RS 纠错）
	 *  5. 生成 dataPath（数据填充路径）
	 *  6. 按路径写入数据 bit（未加 mask）
	 *  7. 尝试 8 种 mask，选择 penalty 最小的
	 *  8. 应用最佳 mask
	 *  9. 写入 Format Information
	 */
	QRMatrix QREncoder::encode(
		const std::string& text,
		ECLevel ecLevel
	)
	{
		// ------------------------------------------------------------
		// 1. 选择版本（目前固定为 Version 2，用于调试）
		// ------------------------------------------------------------
		QRVersion version(2);

		// ------------------------------------------------------------
		// 2. 初始化矩阵
		// ------------------------------------------------------------
		QRMatrix matrix(version.size());
		matrix.clear(0); // 默认全部置为白色

		// ------------------------------------------------------------
		// 3. 绘制所有 Function Patterns
		//    - Finder Patterns
		//    - Separators
		//    - Timing Patterns
		//    - Alignment Patterns
		//    - Dark Module
		// ------------------------------------------------------------
		drawFunctionPatterns(matrix, version);

		// ------------------------------------------------------------
		// 3.1 预留 Format Information 所占模块
		//      只标记 role = Function，不写值
		//      确保 dataPath 和 mask 阶段跳过这些位置
		// ------------------------------------------------------------
		FormatInfo::reserve(matrix);

		// ------------------------------------------------------------
		// [调试] 统计 Data / Function 模块数量
		// ------------------------------------------------------------
		int data = 0, func = 0;
		for (int y = 0; y < matrix.size(); ++y)
			for (int x = 0; x < matrix.size(); ++x)
				matrix.isFunction(x, y) ? func++ : data++;

		const int n = matrix.size();
		std::cout << "[Debug] matrix size = " << n
			<< " total=" << n * n
			<< " data=" << data
			<< " function=" << func << std::endl;

		// ------------------------------------------------------------
		// 4. 编码数据（Byte mode + RS 纠错）
		// ------------------------------------------------------------
		QRBitBuffer bitBuffer =
			encodeDataBits(text, version, ecLevel);

		// ------------------------------------------------------------
		// 5. 根据当前 Function 布局生成 dataPath
		// ------------------------------------------------------------
		auto path = generateDataPath(matrix);

		// ------------------------------------------------------------
		// [调试] 校验 bit 数与路径长度
		// ------------------------------------------------------------
		const int dataBytes = version.totalDataCodewords(ecLevel);
		const int ecBytes = version.ecCodewordsPerBlock(ecLevel);
		const int blocks = version.numBlocks(ecLevel);
		const int totalCodeBytes = dataBytes + ecBytes * blocks;
		const int expectedBits = totalCodeBytes * 8;

		std::cout << "[Debug] dataBytes=" << dataBytes
			<< " ecBytesPerBlock=" << ecBytes
			<< " numBlocks=" << blocks
			<< " totalCodeBytes=" << totalCodeBytes
			<< " => expectedBits=" << expectedBits << std::endl;

		std::cout << "[Debug] bitBuffer.size=" << bitBuffer.size()
			<< " path.size=" << path.size() << std::endl;

		// 若 dataPath 比 bit 多，说明存在填充空位（正常）
		if (path.size() > bitBuffer.size()) {
			const size_t extra = path.size() - bitBuffer.size();
			std::cout << "[Debug] extra data modules = "
				<< extra << std::endl;
		}

		// ------------------------------------------------------------
		// 6. 按 dataPath 顺序写入数据 bit（未加 mask）
		// ------------------------------------------------------------
		QRMatrix baseMatrix = matrix;
		fillDataBits(baseMatrix, path, bitBuffer.data());

		// ------------------------------------------------------------
		// 7. 尝试 8 种 mask，选择 penalty 最小的
		// ------------------------------------------------------------
		int bestMask = selectBestMask(baseMatrix, bitBuffer);
		std::cout << "[Debug] bestMask=" << bestMask << std::endl;

		// ------------------------------------------------------------
		// 8. 应用最佳 mask（只作用于 Data 模块）
		// ------------------------------------------------------------
		maskSet.apply(baseMatrix, bestMask);

		// ------------------------------------------------------------
		// 9. 写入 Format Information
		// ------------------------------------------------------------
		uint16_t format =
			FormatInfo::encode(ecLevel, bestMask);

		std::cout << "[Debug] format bits = 0x"
			<< std::hex << format << std::dec << std::endl;

		FormatInfo::write(baseMatrix, format);

		return baseMatrix;
	}

	// ================================================================
	// encodeDataBits
	// ================================================================
	/**
	 * @brief 将文本编码为完整 bit 流（含 RS 纠错）
	 *
	 * 内容包括：
	 *  - Mode Indicator
	 *  - Character Count
	 *  - Data bits
	 *  - Terminator
	 *  - Padding bits / bytes
	 *  - Reed-Solomon 纠错码字
	 */
	QRBitBuffer QREncoder::encodeDataBits(
		const std::string& text,
		const QRVersion& version,
		ECLevel ecLevel
	)
	{
		QRBitBuffer buf;

		std::cout << "[Debug] encodeDataBits: text=\"" << text
			<< "\" length=" << text.size()
			<< " version=" << version.version()
			<< " ecLevel=" << int(ecLevel) << std::endl;

		// ------------------------------------------------------------
		// 1. Mode Indicator（Byte mode = 0100）
		// ------------------------------------------------------------
		buf.pushBits(0b0100, 4);

		// ------------------------------------------------------------
		// 2. Character Count Indicator（Version 1–9 为 8 bit）
		// ------------------------------------------------------------
		buf.pushBits(static_cast<uint32_t>(text.size()), 8);

		// ------------------------------------------------------------
		// 3. 数据内容（每字符 8 bit）
		// ------------------------------------------------------------
		for (unsigned char c : text)
			buf.pushBits(c, 8);

		// ------------------------------------------------------------
		// 4. Terminator（最多 4 个 0）
		// ------------------------------------------------------------
		buf.pushBits(0, 4);

		// ------------------------------------------------------------
		// 5. Byte 对齐
		// ------------------------------------------------------------
		while (buf.size() % 8 != 0)
			buf.pushBit(0);

		// ------------------------------------------------------------
		// 6. Pad Bytes（0xEC, 0x11 交替）
		// ------------------------------------------------------------
		const uint8_t pads[2] = { 0xEC, 0x11 };
		int padIdx = 0;

		int totalBytes = version.totalDataCodewords(ecLevel);

		while ((int)(buf.size() / 8) < totalBytes) {
			buf.pushBits(pads[padIdx & 1], 8);
			padIdx++;
		}

		std::cout << "[Debug] after padding: dataBytes="
			<< totalBytes << " bits=" << buf.size() << std::endl;

		// ------------------------------------------------------------
		// 7. Reed-Solomon 纠错编码
		// ------------------------------------------------------------
		ReedSolomon rs;
		int ecBytes = version.ecCodewordsPerBlock(ecLevel);

		// bit -> byte
		std::vector<uint8_t> data;
		for (size_t i = 0; i < buf.size(); i += 8) {
			uint8_t byte = 0;
			for (int b = 0; b < 8; ++b)
				byte = (byte << 1) | buf[i + b];
			data.push_back(byte);
		}

		auto ec = rs.encode(data, ecBytes);

		std::cout << "[Debug] EC bytes generated=" << ec.size() << std::endl;

		for (uint8_t b : ec)
			buf.pushBits(b, 8);

		std::cout << "[Debug] total bits with EC=" << buf.size() << std::endl;

		return buf;
	}

	// ================================================================
	// selectBestMask
	// ================================================================
	/**
	 * @brief 尝试 8 种 mask，返回 penalty 最小的 maskId
	 */
	int QREncoder::selectBestMask(
		const QRMatrix& base,
		const QRBitBuffer& /*bits*/
	)
	{
		int bestMask = 0;
		int bestPenalty = INT32_MAX;

		for (int mask = 0; mask < 8; ++mask) {
			QRMatrix test = base;
			maskSet.apply(test, mask);

			int p = Penalty::total(test);
			if (p < bestPenalty) {
				bestPenalty = p;
				bestMask = mask;
			}
		}

		return bestMask;
	}

} // namespace qr
