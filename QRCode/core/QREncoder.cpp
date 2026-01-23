#include "../core/QREncoder.h"
#include <iostream>

namespace qr {

	QRMatrix QREncoder::encode(
		const std::string& text,
		ECLevel ecLevel
	)
	{
		// 1. choose version (currently fixed at 2)
		QRVersion version(2);

		// 2. init matrix
		QRMatrix matrix(version.size());
		matrix.clear(0);

		// 3. draw all function patterns (finder/timing/alignment/dark)
		drawFunctionPatterns(matrix, version);

		// 3.1 reserve format info modules as Function
		//     so that data path and masking will skip them
		FormatInfo::reserve(matrix);

		// debug: count data/function modules
		int data = 0, func = 0;
		for (int y = 0; y < matrix.size(); ++y)
			for (int x = 0; x < matrix.size(); ++x)
				matrix.isFunction(x, y) ? func++ : data++;

		const int n = matrix.size();
		std::cout << "[DBG] matrix size = " << n
			<< " total=" << n * n
			<< " data=" << data
			<< " function=" << func << std::endl;

		// 4. encode data bits (Byte mode + RS)
		QRBitBuffer bitBuffer =
			encodeDataBits(text, version, ecLevel);

		// 5. generate data path based on current function layout
		auto path = generateDataPath(matrix);

		// expected total codewords (data + EC) in bytes
		const int dataBytes = version.totalDataCodewords(ecLevel);
		const int ecBytes = version.ecCodewordsPerBlock(ecLevel);
		const int blocks = version.numBlocks(ecLevel);
		const int totalCodeBytes = dataBytes + ecBytes * blocks;
		const int expectedBits = totalCodeBytes * 8;

		std::cout << "[DBG] dataBytes=" << dataBytes
			<< " ecBytesPerBlock=" << ecBytes
			<< " numBlocks=" << blocks
			<< " totalCodeBytes=" << totalCodeBytes
			<< " => expectedBits=" << expectedBits << std::endl;

		std::cout << "[DBG] bitBuffer.size=" << bitBuffer.size()
			<< " path.size=" << path.size() << std::endl;

		if (path.size() > bitBuffer.size()) {
			const size_t extra = path.size() - bitBuffer.size();
			std::cout << "[DBG] extra data modules (path.size - bits) = "
				<< extra << std::endl;
			std::cout << "[DBG] extra coords (tail of path): ";
			for (size_t i = bitBuffer.size(); i < path.size(); ++i) {
				std::cout << "(" << path[i].first << "," << path[i].second << ") ";
			}
			std::cout << std::endl;
		}

		// print first 64 bits for quick inspection
		std::cout << "[DBG] first bits: ";
		for (size_t i = 0; i < 64 && i < bitBuffer.size(); ++i) {
			std::cout << int(bitBuffer[i]);
		}
		std::cout << std::endl;

		// optionally print first 32 path coordinates
		std::cout << "[DBG] first path coords: ";
		for (size_t i = 0; i < 32 && i < path.size(); ++i) {
			std::cout << "(" << path[i].first << "," << path[i].second << ") ";
		}
		std::cout << std::endl;

		//for (int i = 0; i < 64 && i < bitBuffer.size(); ++i) {
		//	std::cout << int(bitBuffer[i]);
		//}
		//std::cout << "\n";

		// 6. fill data bits (no mask yet)
		QRMatrix baseMatrix = matrix;
		//fillMatrixWithBits(baseMatrix, bitBuffer.data());
		fillDataBits(baseMatrix, path, bitBuffer.data());

		// 7. select best mask
		int bestMask = selectBestMask(baseMatrix, bitBuffer);
		std::cout << "[DBG] bestMask=" << bestMask << std::endl;

		// 8. apply best mask
		maskSet.apply(baseMatrix, bestMask);

		// 9. write format information
		uint16_t format =
			FormatInfo::encode(ecLevel, bestMask);
		std::cout << "[DBG] format bits (LSB->MSB) = 0x"
			<< std::hex << format << std::dec << std::endl;
		FormatInfo::write(baseMatrix, format);

		return baseMatrix;
	}

	// --------------------------------------------------

	QRBitBuffer QREncoder::encodeDataBits(
		const std::string& text,
		const QRVersion& version,
		ECLevel ecLevel
	)
	{
		QRBitBuffer buf;

		std::cout << "[DBG] encodeDataBits: text=\"" << text
			<< "\" length=" << text.size()
			<< " version=" << version.version()
			<< " ecLevel=" << int(ecLevel) << std::endl;

		// Byte mode
		buf.pushBits(0b0100, 4);
		buf.pushBits(static_cast<uint32_t>(text.size()), 8);

		for (unsigned char c : text)
			buf.pushBits(c, 8);

		// terminator
		buf.pushBits(0, 4);

		// byte align
		while (buf.size() % 8 != 0)
			buf.pushBit(0);

		// pad bytes
		const uint8_t pads[2] = { 0xEC, 0x11 };
		int padIdx = 0;

		int totalBytes = version.totalDataCodewords(ecLevel);

		while ((int)(buf.size() / 8) < totalBytes) {
			buf.pushBits(pads[padIdx & 1], 8);
			padIdx++;
		}

		std::cout << "[DBG] after padding: dataBytes=" << totalBytes
			<< " bits=" << buf.size() << std::endl;

		// --- EC ±àÂë ---
		ReedSolomon rs;
		int ecBytes = version.ecCodewordsPerBlock(ecLevel);

		std::vector<uint8_t> data;
		for (size_t i = 0; i < buf.size(); i += 8) {
			uint8_t byte = 0;
			for (int b = 0; b < 8; ++b)
				byte = (byte << 1) | buf[i + b];
			data.push_back(byte);
		}

		auto ec = rs.encode(data, ecBytes);

		std::cout << "[DBG] ecBytesPerBlock=" << ecBytes
			<< " generated EC codewords=" << ec.size() << std::endl;

		for (uint8_t b : ec)
			buf.pushBits(b, 8);

		std::cout << "[DBG] total bits with EC=" << buf.size() << std::endl;

		return buf;
	}

	// --------------------------------------------------

	int QREncoder::selectBestMask(
		const QRMatrix& base,
		const QRBitBuffer& bits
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

}
