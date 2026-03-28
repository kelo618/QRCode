/**
 * @file QREncoder.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief QR encoder implementation and internal helper pipeline.
 *
 * - 实现二维码编码主流程，包括 UTF-8 文本、ECI、自动分段、纠错生成、
 *   掩码选择、格式信息写入与矩阵装配。
 *
 * - Implements the main QR encoding pipeline, including UTF-8 text handling,
 *   ECI, automatic segmentation, ECC generation, mask selection, format bits,
 *   and final matrix assembly.
 */

#include "QREncoder.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace qr {
	namespace {

		constexpr int kMinVersion = 1;
		constexpr int kMaxVersion = 40;

		enum class SegmentMode : uint8_t {
			Numeric = 0x1,
			Alphanumeric = 0x2,
			Byte = 0x4,
			Eci = 0x7
		};

		struct Segment {
			SegmentMode mode = SegmentMode::Byte;
			std::vector<uint8_t> bytes;
			int eciAssignment = -1;
		};

		struct VersionInfo {
			int totalDataCodewords = 0;
			int ecCodewordsPerBlock = 0;
			int numBlocks = 0;
		};

		struct ChosenEncoding {
			int version = 0;
			ECLevel ecLevel = ECLevel::M;
			bool usedUtf8Eci = false;
			std::vector<Segment> segments;
		};

		constexpr std::array<char, 45> kAlphanumericCharset{
			'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
			'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J',
			'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T',
			'U', 'V', 'W', 'X', 'Y', 'Z', ' ', '$', '%', '*',
			'+', '-', '.', '/', ':'
		};

		constexpr VersionInfo kVersionTable[40][4] = {
			{{19, 7, 1},   {16,10, 1},   {13,13, 1},   { 9,17, 1}},
			{{34,10, 1},   {28,16, 1},   {22,22, 1},   {16,28, 1}},
			{{55,15, 1},   {44,26, 1},   {34,18, 2},   {26,22, 2}},
			{{80,20, 1},   {64,18, 2},   {48,26, 2},   {36,16, 4}},
			{{108,26,1},   {86,24, 2},   {62,18, 2},   {46,22, 2}},
			{{136,18,2},   {108,16,4},   {76,24, 4},   {60,28, 4}},
			{{156,20,2},   {124,18,4},   {88,26, 4},   {66,24, 4}},
			{{194,24,2},   {154,22,4},   {110,22,4},   {86,26, 4}},
			{{232,30,2},   {182,22,4},   {132,20,4},   {100,24,4}},
			{{274,18,2},   {216,26,4},   {154,24,4},   {122,26,4}},
			{{324,20,4},   {254,30,4},   {180,28,4},   {140,24,4}},
			{{370,24,4},   {290,22,6},   {206,26,6},   {158,28,6}},
			{{428,26,4},   {334,22,8},   {244,24,8},   {180,22,8}},
			{{461,30,4},   {365,24,8},   {261,20,11},  {197,24,11}},
			{{523,22,6},   {415,24,8},   {295,30,11},  {223,24,11}},
			{{589,24,6},   {453,28,8},   {325,24,14},  {253,30,14}},
			{{647,28,6},   {507,28,10},  {367,28,14},  {283,28,14}},
			{{721,30,6},   {563,26,12},  {397,28,14},  {313,28,14}},
			{{795,28,7},   {627,26,16},  {445,26,16},  {341,26,16}},
			{{861,28,8},   {669,26,16},  {485,30,16},  {385,28,16}},
			{{932,28,8},   {714,26,17},  {512,28,17},  {406,30,17}},
			{{1006,28,9},  {782,28,17},  {568,30,17},  {442,24,17}},
			{{1094,30,9},  {860,28,18},  {614,30,18},  {464,30,18}},
			{{1174,30,10}, {914,28,20},  {664,30,20},  {514,30,20}},
			{{1276,26,12}, {1000,28,21}, {718,30,21},  {538,30,21}},
			{{1370,28,12}, {1062,28,23}, {754,28,23},  {596,30,23}},
			{{1468,30,12}, {1128,28,25}, {808,30,25},  {628,30,25}},
			{{1531,30,13}, {1193,28,26}, {871,30,26},  {661,30,26}},
			{{1631,30,14}, {1267,28,28}, {911,30,28},  {701,30,28}},
			{{1735,30,15}, {1373,28,29}, {985,30,29},  {745,30,29}},
			{{1843,30,16}, {1455,28,31}, {1033,30,31}, {793,30,31}},
			{{1955,30,17}, {1541,28,33}, {1115,30,33}, {845,30,33}},
			{{2071,30,18}, {1631,28,35}, {1171,30,35}, {901,30,35}},
			{{2191,30,19}, {1725,28,37}, {1231,30,37}, {961,30,37}},
			{{2306,30,19}, {1812,28,38}, {1286,30,38}, {986,30,38}},
			{{2434,30,20}, {1914,28,40}, {1354,30,40}, {1054,30,40}},
			{{2566,30,21}, {1992,28,43}, {1426,30,43}, {1096,30,43}},
			{{2702,30,22}, {2102,28,45}, {1502,30,45}, {1142,30,45}},
			{{2812,30,24}, {2216,28,47}, {1582,30,47}, {1222,30,47}},
			{{2956,30,25}, {2334,28,49}, {1666,30,49}, {1276,30,49}}
		};

		int versionSize(int version);
		const VersionInfo& versionInfo(int version, ECLevel ecLevel);
		int ecIndex(ECLevel ecLevel);
		bool isValidVersionRange(const QREncodeOptions& options);
		bool shouldUseUtf8Eci(const std::string& textUtf8, const QREncodeOptions& options);
		bool isValidUtf8(const std::string& textUtf8);
		bool isDigit(uint8_t ch);
		bool isAlphanumeric(uint8_t ch);
		int alphanumericValue(uint8_t ch);
		int charCountBits(SegmentMode mode, int version);
		int payloadBits(SegmentMode mode, int charCount);
		int totalSegmentBits(const std::vector<Segment>& segments, int version);
		std::vector<Segment> buildSegments(const std::string& textUtf8, int version, bool enableAutoSegments);
		std::vector<uint8_t> appendBitsToBytes(const std::vector<uint8_t>& bits);
		std::vector<uint8_t> reedSolomonCompute(const std::vector<uint8_t>& data, int degree);
		std::vector<uint8_t> interleaveCodewords(
			const std::vector<uint8_t>& dataCodewords,
			int version,
			ECLevel ecLevel);
		void drawFunctionPatterns(QRMatrix& matrix, int version);
		void reserveFormatModules(QRMatrix& matrix);
		void reserveVersionModules(QRMatrix& matrix, int version);
		uint16_t buildFormatBits(ECLevel ecLevel, int mask);
		uint32_t buildVersionBits(int version);
		void drawVersionBits(QRMatrix& matrix, int version);
		void drawFormatBits(QRMatrix& matrix, ECLevel ecLevel, int mask);
		std::vector<std::pair<int, int>> buildDataPath(const QRMatrix& matrix);
		void placeDataBits(QRMatrix& matrix, const std::vector<uint8_t>& bits);
		bool maskCondition(int mask, int row, int col);
		void applyMask(QRMatrix& matrix, int mask);
		int calcPenalty(const QRMatrix& matrix);
		ChosenEncoding chooseEncodingForText(
			const std::string& textUtf8,
			ECLevel requestedEcLevel,
			const QREncodeOptions& options,
			QRErrorCode& errorCode,
			std::string& errorMessage);
		std::vector<uint8_t> buildDataBitStream(
			const std::vector<Segment>& segments,
			int version,
			ECLevel ecLevel,
			bool useUtf8Eci);
		ECLevel maybeBoostEcLevel(int version, ECLevel requestedEc, int usedBits, bool boost);

		int versionSize(int version)
		{
			return 17 + version * 4;
		}

		int ecIndex(ECLevel ecLevel)
		{
			switch (ecLevel) {
			case ECLevel::L: return 0;
			case ECLevel::M: return 1;
			case ECLevel::Q: return 2;
			case ECLevel::H: return 3;
			default: return 1;
			}
		}

		const VersionInfo& versionInfo(int version, ECLevel ecLevel)
		{
			return kVersionTable[version - 1][ecIndex(ecLevel)];
		}

		bool isValidVersionRange(const QREncodeOptions& options)
		{
			return options.minVersion >= kMinVersion
				&& options.maxVersion <= kMaxVersion
				&& options.minVersion <= options.maxVersion;
		}

		bool isDigit(uint8_t ch)
		{
			return ch >= static_cast<uint8_t>('0') && ch <= static_cast<uint8_t>('9');
		}

		bool isAlphanumeric(uint8_t ch)
		{
			for (char c : kAlphanumericCharset) {
				if (static_cast<uint8_t>(c) == ch) {
					return true;
				}
			}
			return false;
		}

		int alphanumericValue(uint8_t ch)
		{
			for (int index = 0; index < static_cast<int>(kAlphanumericCharset.size()); ++index) {
				if (static_cast<uint8_t>(kAlphanumericCharset[static_cast<size_t>(index)]) == ch) {
					return index;
				}
			}
			return -1;
		}

		bool shouldUseUtf8Eci(const std::string& textUtf8, const QREncodeOptions& options)
		{
			if (options.forceUtf8Eci) {
				return true;
			}
			if (!options.autoUtf8Eci) {
				return false;
			}
			for (unsigned char ch : textUtf8) {
				if (ch >= 0x80U) {
					return true;
				}
			}
			return false;
		}

		bool isContinuationByte(uint8_t byte)
		{
			return (byte & 0xC0U) == 0x80U;
		}

		bool isValidUtf8(const std::string& textUtf8)
		{
			const auto* data = reinterpret_cast<const uint8_t*>(textUtf8.data());
			const size_t size = textUtf8.size();

			size_t index = 0;
			while (index < size) {
				const uint8_t lead = data[index];
				if (lead <= 0x7FU) {
					++index;
					continue;
				}

				if (lead >= 0xC2U && lead <= 0xDFU) {
					if (index + 1 >= size || !isContinuationByte(data[index + 1])) {
						return false;
					}
					index += 2;
					continue;
				}

				if (lead == 0xE0U) {
					if (index + 2 >= size) {
						return false;
					}
					const uint8_t b1 = data[index + 1];
					const uint8_t b2 = data[index + 2];
					if (!(b1 >= 0xA0U && b1 <= 0xBFU) || !isContinuationByte(b2)) {
						return false;
					}
					index += 3;
					continue;
				}

				if ((lead >= 0xE1U && lead <= 0xECU) || (lead >= 0xEEU && lead <= 0xEFU)) {
					if (index + 2 >= size) {
						return false;
					}
					if (!isContinuationByte(data[index + 1]) || !isContinuationByte(data[index + 2])) {
						return false;
					}
					index += 3;
					continue;
				}

				if (lead == 0xEDU) {
					if (index + 2 >= size) {
						return false;
					}
					const uint8_t b1 = data[index + 1];
					const uint8_t b2 = data[index + 2];
					if (!(b1 >= 0x80U && b1 <= 0x9FU) || !isContinuationByte(b2)) {
						return false;
					}
					index += 3;
					continue;
				}

				if (lead == 0xF0U) {
					if (index + 3 >= size) {
						return false;
					}
					const uint8_t b1 = data[index + 1];
					if (!(b1 >= 0x90U && b1 <= 0xBFU)) {
						return false;
					}
					if (!isContinuationByte(data[index + 2]) || !isContinuationByte(data[index + 3])) {
						return false;
					}
					index += 4;
					continue;
				}

				if (lead >= 0xF1U && lead <= 0xF3U) {
					if (index + 3 >= size) {
						return false;
					}
					if (!isContinuationByte(data[index + 1]) ||
						!isContinuationByte(data[index + 2]) ||
						!isContinuationByte(data[index + 3])) {
						return false;
					}
					index += 4;
					continue;
				}

				if (lead == 0xF4U) {
					if (index + 3 >= size) {
						return false;
					}
					const uint8_t b1 = data[index + 1];
					if (!(b1 >= 0x80U && b1 <= 0x8FU)) {
						return false;
					}
					if (!isContinuationByte(data[index + 2]) || !isContinuationByte(data[index + 3])) {
						return false;
					}
					index += 4;
					continue;
				}

				return false;
			}
			return true;
		}

		int charCountBits(SegmentMode mode, int version)
		{
			const int group = (version <= 9) ? 0 : (version <= 26 ? 1 : 2);
			switch (mode) {
			case SegmentMode::Numeric:
				return (group == 0) ? 10 : ((group == 1) ? 12 : 14);
			case SegmentMode::Alphanumeric:
				return (group == 0) ? 9 : ((group == 1) ? 11 : 13);
			case SegmentMode::Byte:
				return (group == 0) ? 8 : 16;
			case SegmentMode::Eci:
			default:
				return 0;
			}
		}

		int payloadBits(SegmentMode mode, int charCount)
		{
			switch (mode) {
			case SegmentMode::Numeric:
				return (charCount / 3) * 10 + ((charCount % 3 == 2) ? 7 : ((charCount % 3 == 1) ? 4 : 0));
			case SegmentMode::Alphanumeric:
				return (charCount / 2) * 11 + ((charCount % 2 == 1) ? 6 : 0);
			case SegmentMode::Byte:
				return charCount * 8;
			case SegmentMode::Eci:
			default:
				return (charCount < 128) ? 8 : ((charCount < 16384) ? 16 : 24);
			}
		}

		int maxCharCount(SegmentMode mode, int version)
		{
			const int bits = charCountBits(mode, version);
			if (bits <= 0) {
				return 0;
			}
			return (1 << bits) - 1;
		}

		int totalSegmentBits(const std::vector<Segment>& segments, int version)
		{
			long long bits = 0;
			for (const Segment& segment : segments) {
				if (segment.mode == SegmentMode::Eci) {
					bits += 4;
					bits += payloadBits(SegmentMode::Eci, segment.eciAssignment);
					continue;
				}

				const int charCount = static_cast<int>(segment.bytes.size());
				if (charCount > maxCharCount(segment.mode, version)) {
					return -1;
				}
				bits += 4;
				bits += charCountBits(segment.mode, version);
				bits += payloadBits(segment.mode, charCount);
			}

			if (bits > std::numeric_limits<int>::max()) {
				return -1;
			}
			return static_cast<int>(bits);
		}

		std::vector<Segment> buildSegments(
			const std::string& textUtf8,
			int version,
			bool enableAutoSegments)
		{
			const std::vector<uint8_t> bytes(textUtf8.begin(), textUtf8.end());
			if (!enableAutoSegments || bytes.empty()) {
				if (bytes.empty()) {
					return {};
				}
				return { Segment{ SegmentMode::Byte, bytes, -1 } };
			}

			const int n = static_cast<int>(bytes.size());
			const int inf = std::numeric_limits<int>::max() / 4;
			std::vector<int> best(static_cast<size_t>(n + 1), inf);
			std::vector<int> nextIndex(static_cast<size_t>(n + 1), n);
			std::vector<SegmentMode> nextMode(static_cast<size_t>(n + 1), SegmentMode::Byte);
			best[static_cast<size_t>(n)] = 0;

			const auto update = [&](int position, int candidateCost, int candidateNext, SegmentMode mode) {
				if (candidateCost < best[static_cast<size_t>(position)]) {
					best[static_cast<size_t>(position)] = candidateCost;
					nextIndex[static_cast<size_t>(position)] = candidateNext;
					nextMode[static_cast<size_t>(position)] = mode;
				}
				};

			for (int i = n - 1; i >= 0; --i) {
				{
					const int maxByteCount = maxCharCount(SegmentMode::Byte, version);
					const int maxLen = std::min(n - i, maxByteCount);
					for (int len = 1; len <= maxLen; ++len) {
						const int payload = payloadBits(SegmentMode::Byte, len);
						const int cost = 4 + charCountBits(SegmentMode::Byte, version) + payload + best[static_cast<size_t>(i + len)];
						update(i, cost, i + len, SegmentMode::Byte);
					}
				}

				if (isDigit(bytes[static_cast<size_t>(i)])) {
					int run = 0;
					const int maxNumeric = maxCharCount(SegmentMode::Numeric, version);
					while ((i + run) < n && run < maxNumeric && isDigit(bytes[static_cast<size_t>(i + run)])) {
						++run;
						const int payload = payloadBits(SegmentMode::Numeric, run);
						const int cost = 4 + charCountBits(SegmentMode::Numeric, version) + payload + best[static_cast<size_t>(i + run)];
						update(i, cost, i + run, SegmentMode::Numeric);
					}
				}

				if (isAlphanumeric(bytes[static_cast<size_t>(i)])) {
					int run = 0;
					const int maxAlnum = maxCharCount(SegmentMode::Alphanumeric, version);
					while ((i + run) < n && run < maxAlnum && isAlphanumeric(bytes[static_cast<size_t>(i + run)])) {
						++run;
						const int payload = payloadBits(SegmentMode::Alphanumeric, run);
						const int cost = 4 + charCountBits(SegmentMode::Alphanumeric, version) + payload + best[static_cast<size_t>(i + run)];
						update(i, cost, i + run, SegmentMode::Alphanumeric);
					}
				}
			}

			std::vector<Segment> segments;
			int pos = 0;
			while (pos < n) {
				const int to = nextIndex[static_cast<size_t>(pos)];
				if (to <= pos || to > n) {
					segments.clear();
					segments.push_back(Segment{ SegmentMode::Byte, bytes, -1 });
					return segments;
				}

				Segment segment;
				segment.mode = nextMode[static_cast<size_t>(pos)];
				segment.bytes.insert(
					segment.bytes.end(),
					bytes.begin() + pos,
					bytes.begin() + to
				);
				segments.push_back(std::move(segment));
				pos = to;
			}

			return segments;
		}

		class BitBuffer {
		public:
			void appendBit(uint8_t bit) {
				bits_.push_back(bit ? 1 : 0);
			}

			void appendBits(uint32_t value, int count) {
				for (int i = count - 1; i >= 0; --i) {
					appendBit(static_cast<uint8_t>((value >> i) & 1U));
				}
			}

			void appendByte(uint8_t value) {
				appendBits(value, 8);
			}

			void appendBytes(const std::vector<uint8_t>& bytes) {
				for (uint8_t value : bytes) {
					appendByte(value);
				}
			}

			const std::vector<uint8_t>& bits() const {
				return bits_;
			}

			int size() const {
				return static_cast<int>(bits_.size());
			}

		private:
			std::vector<uint8_t> bits_;
		};

		std::vector<uint8_t> appendBitsToBytes(const std::vector<uint8_t>& bits)
		{
			std::vector<uint8_t> bytes;
			bytes.reserve((bits.size() + 7U) / 8U);

			uint8_t current = 0;
			int count = 0;
			for (uint8_t bit : bits) {
				current = static_cast<uint8_t>((current << 1U) | (bit & 1U));
				++count;
				if (count == 8) {
					bytes.push_back(current);
					current = 0;
					count = 0;
				}
			}

			if (count > 0) {
				current <<= static_cast<uint8_t>(8 - count);
				bytes.push_back(current);
			}
			return bytes;
		}

		std::vector<uint8_t> gfExpTable()
		{
			std::vector<uint8_t> table(512, 0);
			int value = 1;
			for (int i = 0; i < 255; ++i) {
				table[static_cast<size_t>(i)] = static_cast<uint8_t>(value);
				value <<= 1;
				if (value & 0x100) {
					value ^= 0x11D;
				}
			}
			for (int i = 255; i < 512; ++i) {
				table[static_cast<size_t>(i)] = table[static_cast<size_t>(i - 255)];
			}
			return table;
		}

		const std::vector<uint8_t>& gfExp()
		{
			static const std::vector<uint8_t> table = gfExpTable();
			return table;
		}

		const std::vector<uint8_t>& gfLog()
		{
			static const std::vector<uint8_t> table = []() {
				std::vector<uint8_t> values(256, 0);
				const auto& exp = gfExp();
				for (int i = 0; i < 255; ++i) {
					values[exp[static_cast<size_t>(i)]] = static_cast<uint8_t>(i);
				}
				return values;
				}();
			return table;
		}

		uint8_t gfMul(uint8_t a, uint8_t b)
		{
			if (a == 0 || b == 0) {
				return 0;
			}
			const auto& exp = gfExp();
			const auto& log = gfLog();
			return exp[static_cast<size_t>(log[a] + log[b])];
		}

		std::vector<uint8_t> rsGenerator(int degree)
		{
			std::vector<uint8_t> poly{ 1 };
			const auto& exp = gfExp();
			for (int i = 0; i < degree; ++i) {
				std::vector<uint8_t> next(poly.size() + 1U, 0);
				for (size_t j = 0; j < poly.size(); ++j) {
					next[j] ^= poly[j];
					next[j + 1U] ^= gfMul(poly[j], exp[static_cast<size_t>(i)]);
				}
				poly.swap(next);
			}
			return poly;
		}

		std::vector<uint8_t> reedSolomonCompute(const std::vector<uint8_t>& data, int degree)
		{
			std::vector<uint8_t> remainder(static_cast<size_t>(degree), 0);
			const std::vector<uint8_t> generator = rsGenerator(degree);

			for (uint8_t value : data) {
				const uint8_t factor = static_cast<uint8_t>(value ^ remainder[0]);
				for (int i = 0; i < degree - 1; ++i) {
					remainder[static_cast<size_t>(i)] =
						static_cast<uint8_t>(remainder[static_cast<size_t>(i + 1)] ^ gfMul(generator[static_cast<size_t>(i + 1)], factor));
				}
				remainder[static_cast<size_t>(degree - 1)] = gfMul(generator[static_cast<size_t>(degree)], factor);
			}

			return remainder;
		}

		std::vector<uint8_t> interleaveCodewords(
			const std::vector<uint8_t>& dataCodewords,
			int version,
			ECLevel ecLevel)
		{
			const VersionInfo& info = versionInfo(version, ecLevel);
			const int numBlocks = info.numBlocks;
			const int ecPerBlock = info.ecCodewordsPerBlock;
			const int totalData = info.totalDataCodewords;
			const int shortBlockLen = totalData / numBlocks;
			const int numLongBlocks = totalData % numBlocks;
			const int numShortBlocks = numBlocks - numLongBlocks;
			const int longBlockLen = shortBlockLen + 1;

			std::vector<std::vector<uint8_t>> dataBlocks;
			std::vector<std::vector<uint8_t>> ecBlocks;
			dataBlocks.reserve(static_cast<size_t>(numBlocks));
			ecBlocks.reserve(static_cast<size_t>(numBlocks));

			size_t offset = 0;
			for (int block = 0; block < numBlocks; ++block) {
				const int thisLen = (block < numShortBlocks) ? shortBlockLen : longBlockLen;
				std::vector<uint8_t> payload(
					dataCodewords.begin() + static_cast<std::ptrdiff_t>(offset),
					dataCodewords.begin() + static_cast<std::ptrdiff_t>(offset + static_cast<size_t>(thisLen))
				);
				offset += static_cast<size_t>(thisLen);
				dataBlocks.push_back(payload);
				ecBlocks.push_back(reedSolomonCompute(payload, ecPerBlock));
			}

			std::vector<uint8_t> all;
			all.reserve(static_cast<size_t>(totalData + ecPerBlock * numBlocks));

			for (int i = 0; i < longBlockLen; ++i) {
				for (int block = 0; block < numBlocks; ++block) {
					if (i < static_cast<int>(dataBlocks[static_cast<size_t>(block)].size())) {
						all.push_back(dataBlocks[static_cast<size_t>(block)][static_cast<size_t>(i)]);
					}
				}
			}
			for (int i = 0; i < ecPerBlock; ++i) {
				for (int block = 0; block < numBlocks; ++block) {
					all.push_back(ecBlocks[static_cast<size_t>(block)][static_cast<size_t>(i)]);
				}
			}
			return all;
		}

		void appendSegmentPayload(BitBuffer& bits, const Segment& segment)
		{
			switch (segment.mode) {
			case SegmentMode::Numeric: {
				size_t index = 0;
				while (index + 3 <= segment.bytes.size()) {
					const int value = (segment.bytes[index] - '0') * 100
						+ (segment.bytes[index + 1] - '0') * 10
						+ (segment.bytes[index + 2] - '0');
					bits.appendBits(static_cast<uint32_t>(value), 10);
					index += 3;
				}
				if (index + 2 == segment.bytes.size()) {
					const int value = (segment.bytes[index] - '0') * 10 + (segment.bytes[index + 1] - '0');
					bits.appendBits(static_cast<uint32_t>(value), 7);
				}
				else if (index + 1 == segment.bytes.size()) {
					const int value = (segment.bytes[index] - '0');
					bits.appendBits(static_cast<uint32_t>(value), 4);
				}
				break;
			}
			case SegmentMode::Alphanumeric: {
				size_t index = 0;
				while (index + 2 <= segment.bytes.size()) {
					const int high = alphanumericValue(segment.bytes[index]);
					const int low = alphanumericValue(segment.bytes[index + 1]);
					bits.appendBits(static_cast<uint32_t>(high * 45 + low), 11);
					index += 2;
				}
				if (index < segment.bytes.size()) {
					bits.appendBits(static_cast<uint32_t>(alphanumericValue(segment.bytes[index])), 6);
				}
				break;
			}
			case SegmentMode::Byte:
				bits.appendBytes(segment.bytes);
				break;
			case SegmentMode::Eci:
				if (segment.eciAssignment < 128) {
					bits.appendBits(static_cast<uint32_t>(segment.eciAssignment), 8);
				}
				else if (segment.eciAssignment < 16384) {
					bits.appendBits(static_cast<uint32_t>(0x8000 | segment.eciAssignment), 16);
				}
				else {
					bits.appendBits(static_cast<uint32_t>(0xC00000 | segment.eciAssignment), 24);
				}
				break;
			default:
				break;
			}
		}

		std::vector<uint8_t> buildDataBitStream(
			const std::vector<Segment>& segments,
			int version,
			ECLevel ecLevel,
			bool useUtf8Eci)
		{
			BitBuffer bits;
			if (useUtf8Eci) {
				bits.appendBits(static_cast<uint32_t>(SegmentMode::Eci), 4);
				Segment eciSegment;
				eciSegment.mode = SegmentMode::Eci;
				eciSegment.eciAssignment = 26;
				appendSegmentPayload(bits, eciSegment);
			}

			for (const Segment& segment : segments) {
				bits.appendBits(static_cast<uint32_t>(segment.mode), 4);
				bits.appendBits(static_cast<uint32_t>(segment.bytes.size()), charCountBits(segment.mode, version));
				appendSegmentPayload(bits, segment);
			}

			const int capacityBits = versionInfo(version, ecLevel).totalDataCodewords * 8;
			const int terminator = std::min(4, capacityBits - bits.size());
			if (terminator > 0) {
				bits.appendBits(0, terminator);
			}
			while (bits.size() % 8 != 0) {
				bits.appendBit(0);
			}
			bool padToggle = true;
			while (bits.size() < capacityBits) {
				bits.appendByte(padToggle ? 0xECU : 0x11U);
				padToggle = !padToggle;
			}

			const auto dataCodewords = appendBitsToBytes(bits.bits());
			const auto allCodewords = interleaveCodewords(dataCodewords, version, ecLevel);

			BitBuffer finalBits;
			finalBits.appendBytes(allCodewords);
			return finalBits.bits();
		}

		ECLevel maybeBoostEcLevel(int version, ECLevel requestedEc, int usedBits, bool boost)
		{
			if (!boost) {
				return requestedEc;
			}

			ECLevel best = requestedEc;
			for (ECLevel candidate : { ECLevel::M, ECLevel::Q, ECLevel::H }) {
				if (ecIndex(candidate) <= ecIndex(requestedEc)) {
					continue;
				}
				const int capacityBits = versionInfo(version, candidate).totalDataCodewords * 8;
				if (usedBits <= capacityBits) {
					best = candidate;
				}
			}
			return best;
		}

		ChosenEncoding chooseEncodingForText(
			const std::string& textUtf8,
			ECLevel requestedEcLevel,
			const QREncodeOptions& options,
			QRErrorCode& errorCode,
			std::string& errorMessage)
		{
			ChosenEncoding chosen{};
			errorCode = QRErrorCode::DataTooLong;
			errorMessage = "Input data is too long for selected version range";

			const bool useUtf8Eci = shouldUseUtf8Eci(textUtf8, options);

			for (int version = options.minVersion; version <= options.maxVersion; ++version) {
				std::vector<Segment> segments = buildSegments(textUtf8, version, options.enableAutoSegments);
				const int segmentBits = totalSegmentBits(segments, version);
				if (segmentBits < 0) {
					continue;
				}

				const int eciBits = useUtf8Eci ? 12 : 0;
				const int totalBits = segmentBits + eciBits;
				const int capacityBits = versionInfo(version, requestedEcLevel).totalDataCodewords * 8;
				if (totalBits <= capacityBits) {
					chosen.version = version;
					chosen.segments = std::move(segments);
					chosen.usedUtf8Eci = useUtf8Eci;
					chosen.ecLevel = maybeBoostEcLevel(version, requestedEcLevel, totalBits, options.boostEcl);
					errorCode = QRErrorCode::Ok;
					errorMessage.clear();
					return chosen;
				}
			}

			return chosen;
		}

		std::vector<int> alignmentCenters(int version)
		{
			if (version <= 1) {
				return {};
			}

			const int numAlign = version / 7 + 2;
			const int step = (version == 32)
				? 26
				: (((version * 4 + numAlign * 2 + 1) / (numAlign * 2 - 2)) * 2);

			std::vector<int> centers(static_cast<size_t>(numAlign), 0);
			centers[0] = 6;

			int pos = versionSize(version) - 7;
			for (int i = numAlign - 1; i >= 1; --i) {
				centers[static_cast<size_t>(i)] = pos;
				pos -= step;
			}
			return centers;
		}

		void drawFunctionPatterns(QRMatrix& matrix, int version)
		{
			const int size = matrix.size();

			matrix.drawFinder(0, 0);
			matrix.drawSeparator(0, 0);
			matrix.drawFinder(size - 7, 0);
			matrix.drawSeparator(size - 7, 0);
			matrix.drawFinder(0, size - 7);
			matrix.drawSeparator(0, size - 7);
			matrix.drawTimingPatterns();

			for (int cy : alignmentCenters(version)) {
				for (int cx : alignmentCenters(version)) {
					if ((cx == 6 && cy == 6)
						|| (cx == 6 && cy == size - 7)
						|| (cx == size - 7 && cy == 6)) {
						continue;
					}
					matrix.drawAlignment(cx, cy);
				}
			}

			const int darkY = 4 * version + 9;
			if (darkY < size) {
				matrix.set(8, darkY, 1);
				matrix.setRole(8, darkY, ModuleRole::Function);
			}
		}

		void reserveFormatModules(QRMatrix& matrix)
		{
			const int size = matrix.size();
			const std::array<std::pair<int, int>, 15> first{ {
				{8,0},{8,1},{8,2},{8,3},{8,4},{8,5},{8,7},{8,8},{7,8},
				{5,8},{4,8},{3,8},{2,8},{1,8},{0,8}
			} };
			for (const auto& [x, y] : first) {
				matrix.setRole(x, y, ModuleRole::Function);
			}
			for (int i = 0; i <= 7; ++i) {
				matrix.setRole(size - 1 - i, 8, ModuleRole::Function);
			}
			for (int i = 1; i <= 7; ++i) {
				matrix.setRole(8, size - i, ModuleRole::Function);
			}
		}

		uint32_t buildVersionBits(int version)
		{
			uint32_t bits = static_cast<uint32_t>(version) << 12;
			const uint32_t poly = 0x1F25U;
			for (int i = 17; i >= 12; --i) {
				if ((bits >> i) & 1U) {
					bits ^= poly << (i - 12);
				}
			}
			return (static_cast<uint32_t>(version) << 12) | (bits & 0xFFFU);
		}

		void reserveVersionModules(QRMatrix& matrix, int version)
		{
			if (version < 7) {
				return;
			}
			const int size = matrix.size();
			for (int i = 0; i < 18; ++i) {
				const int x = size - 11 + (i % 3);
				const int y = i / 3;
				matrix.setRole(x, y, ModuleRole::Function);
				matrix.setRole(y, x, ModuleRole::Function);
			}
		}

		void drawVersionBits(QRMatrix& matrix, int version)
		{
			if (version < 7) {
				return;
			}
			const uint32_t bits = buildVersionBits(version);
			const int size = matrix.size();
			for (int i = 0; i < 18; ++i) {
				const int x = size - 11 + (i % 3);
				const int y = i / 3;
				const uint8_t bit = static_cast<uint8_t>((bits >> i) & 1U);
				matrix.set(x, y, bit);
				matrix.set(y, x, bit);
				matrix.setRole(x, y, ModuleRole::Function);
				matrix.setRole(y, x, ModuleRole::Function);
			}
		}

		uint16_t buildFormatBits(ECLevel ecLevel, int mask)
		{
			const uint16_t ecBits = [&]() -> uint16_t {
				switch (ecLevel) {
				case ECLevel::L: return 0b01;
				case ECLevel::M: return 0b00;
				case ECLevel::Q: return 0b11;
				case ECLevel::H: return 0b10;
				default: return 0b00;
				}
				}();

			uint16_t data = static_cast<uint16_t>((ecBits << 3) | (mask & 0x7));
			uint16_t value = static_cast<uint16_t>(data << 10);
			const uint16_t poly = 0x537;
			for (int i = 14; i >= 10; --i) {
				if ((value >> i) & 1U) {
					value ^= static_cast<uint16_t>(poly << (i - 10));
				}
			}
			uint16_t result = static_cast<uint16_t>((data << 10) | (value & 0x3FF));
			return static_cast<uint16_t>(result ^ 0x5412);
		}

		void drawFormatBits(QRMatrix& matrix, ECLevel ecLevel, int mask)
		{
			const uint16_t bits = buildFormatBits(ecLevel, mask);
			const int size = matrix.size();
			const std::array<std::pair<int, int>, 15> first{ {
				{8,0},{8,1},{8,2},{8,3},{8,4},{8,5},{8,7},{8,8},{7,8},
				{5,8},{4,8},{3,8},{2,8},{1,8},{0,8}
			} };
			const std::array<std::pair<int, int>, 15> second{ {
				{size - 1,8},{size - 2,8},{size - 3,8},{size - 4,8},{size - 5,8},{size - 6,8},{size - 7,8},
				{8,size - 8},{8,size - 7},{8,size - 6},{8,size - 5},{8,size - 4},{8,size - 3},{8,size - 2},{8,size - 1}
			} };
			for (int i = 0; i < 15; ++i) {
				const uint8_t bit = static_cast<uint8_t>((bits >> i) & 1U);
				matrix.set(first[static_cast<size_t>(i)].first, first[static_cast<size_t>(i)].second, bit);
				matrix.set(second[static_cast<size_t>(i)].first, second[static_cast<size_t>(i)].second, bit);
				matrix.setRole(first[static_cast<size_t>(i)].first, first[static_cast<size_t>(i)].second, ModuleRole::Function);
				matrix.setRole(second[static_cast<size_t>(i)].first, second[static_cast<size_t>(i)].second, ModuleRole::Function);
			}
		}

		std::vector<std::pair<int, int>> buildDataPath(const QRMatrix& matrix)
		{
			const int size = matrix.size();
			std::vector<std::pair<int, int>> path;
			path.reserve(static_cast<size_t>(size * size));

			bool upward = true;
			for (int right = size - 1; right >= 1; right -= 2) {
				if (right == 6) {
					--right;
				}
				for (int i = 0; i < size; ++i) {
					const int y = upward ? (size - 1 - i) : i;
					for (int dx = 0; dx < 2; ++dx) {
						const int x = right - dx;
						if (!matrix.isFunction(x, y)) {
							path.emplace_back(x, y);
						}
					}
				}
				upward = !upward;
			}

			return path;
		}

		void placeDataBits(QRMatrix& matrix, const std::vector<uint8_t>& bits)
		{
			const auto path = buildDataPath(matrix);
			const size_t count = std::min(path.size(), bits.size());
			for (size_t i = 0; i < count; ++i) {
				matrix.set(path[i].first, path[i].second, static_cast<uint8_t>(bits[i] & 1U));
			}
		}

		bool maskCondition(int mask, int row, int col)
		{
			switch (mask) {
			case 0: return ((row + col) % 2) == 0;
			case 1: return (row % 2) == 0;
			case 2: return (col % 3) == 0;
			case 3: return ((row + col) % 3) == 0;
			case 4: return (((row / 2) + (col / 3)) % 2) == 0;
			case 5: return (((row * col) % 2) + ((row * col) % 3)) == 0;
			case 6: return ((((row * col) % 2) + ((row * col) % 3)) % 2) == 0;
			case 7: return ((((row + col) % 2) + ((row * col) % 3)) % 2) == 0;
			default: return false;
			}
		}

		void applyMask(QRMatrix& matrix, int mask)
		{
			const int size = matrix.size();
			for (int y = 0; y < size; ++y) {
				for (int x = 0; x < size; ++x) {
					if (matrix.isData(x, y) && maskCondition(mask, y, x)) {
						matrix.set(x, y, static_cast<uint8_t>(matrix.get(x, y) ^ 1U));
					}
				}
			}
		}

		int calcPenalty(const QRMatrix& matrix)
		{
			const int size = matrix.size();
			int penalty = 0;

			for (int y = 0; y < size; ++y) {
				int runColor = matrix.get(0, y);
				int runLen = 1;
				for (int x = 1; x < size; ++x) {
					const int color = matrix.get(x, y);
					if (color == runColor) {
						++runLen;
					}
					else {
						if (runLen >= 5) {
							penalty += 3 + (runLen - 5);
						}
						runColor = color;
						runLen = 1;
					}
				}
				if (runLen >= 5) {
					penalty += 3 + (runLen - 5);
				}
			}

			for (int x = 0; x < size; ++x) {
				int runColor = matrix.get(x, 0);
				int runLen = 1;
				for (int y = 1; y < size; ++y) {
					const int color = matrix.get(x, y);
					if (color == runColor) {
						++runLen;
					}
					else {
						if (runLen >= 5) {
							penalty += 3 + (runLen - 5);
						}
						runColor = color;
						runLen = 1;
					}
				}
				if (runLen >= 5) {
					penalty += 3 + (runLen - 5);
				}
			}

			for (int y = 0; y < size - 1; ++y) {
				for (int x = 0; x < size - 1; ++x) {
					const uint8_t value = matrix.get(x, y);
					if (matrix.get(x + 1, y) == value
						&& matrix.get(x, y + 1) == value
						&& matrix.get(x + 1, y + 1) == value) {
						penalty += 3;
					}
				}
			}

			auto scoreFinderPattern = [&](auto getAt) {
				for (int i = 0; i <= size - 7; ++i) {
					if (!getAt(i + 0) || getAt(i + 1) || !getAt(i + 2) || !getAt(i + 3) || !getAt(i + 4) || getAt(i + 5) || !getAt(i + 6)) {
						continue;
					}
					bool whiteBefore = false;
					bool whiteAfter = false;
					if (i >= 4) {
						whiteBefore = !getAt(i - 1) && !getAt(i - 2) && !getAt(i - 3) && !getAt(i - 4);
					}
					if (i + 10 < size) {
						whiteAfter = !getAt(i + 7) && !getAt(i + 8) && !getAt(i + 9) && !getAt(i + 10);
					}
					if (whiteBefore || whiteAfter) {
						penalty += 40;
					}
				}
				};

			for (int y = 0; y < size; ++y) {
				scoreFinderPattern([&](int x) { return matrix.get(x, y) != 0; });
			}
			for (int x = 0; x < size; ++x) {
				scoreFinderPattern([&](int y) { return matrix.get(x, y) != 0; });
			}

			int dark = 0;
			for (int y = 0; y < size; ++y) {
				for (int x = 0; x < size; ++x) {
					if (matrix.get(x, y) != 0) {
						++dark;
					}
				}
			}
			const int total = size * size;
			const int k = std::abs(dark * 20 - total * 10) / total;
			penalty += k * 10;
			return penalty;
		}

	} // namespace

	QREncodeOptions QREncoder::defaultTextOptions() noexcept
	{
		QREncodeOptions options;
		options.minVersion = 1;
		options.maxVersion = 40;
		options.mask = -1;
		options.boostEcl = true;
		options.validateUtf8 = true;
		options.autoUtf8Eci = true;
		options.forceUtf8Eci = false;
		options.enableAutoSegments = true;
		return options;
	}

	ECLevel QREncoder::defaultTextEcLevel() noexcept
	{
		return ECLevel::M;
	}

	QREncodeResult QREncoder::encodeTextUtf8Simple(
		const std::string& textUtf8) const noexcept
	{
		return encodeTextUtf8(textUtf8, defaultTextEcLevel(), defaultTextOptions());
	}

	QREncodeResult QREncoder::encodeTextUtf8(
		const std::string& textUtf8,
		ECLevel ecLevel,
		const QREncodeOptions& options) const noexcept
	{
		QREncodeResult result;

		if (!isValidVersionRange(options)) {
			result.code = QRErrorCode::InvalidArgument;
			result.message = "Invalid version range";
			return result;
		}
		if (options.mask < -1 || options.mask > 7) {
			result.code = QRErrorCode::InvalidArgument;
			result.message = "Mask must be -1 or [0,7]";
			return result;
		}
		if (options.validateUtf8 && !isValidUtf8(textUtf8)) {
			result.code = QRErrorCode::InvalidUtf8;
			result.message = "Input is not valid UTF-8";
			return result;
		}

		QRErrorCode errorCode = QRErrorCode::Ok;
		std::string errorMessage;
		const ChosenEncoding chosen = chooseEncodingForText(textUtf8, ecLevel, options, errorCode, errorMessage);
		if (errorCode != QRErrorCode::Ok) {
			result.code = errorCode;
			result.message = errorMessage;
			return result;
		}

		const std::vector<uint8_t> dataBits = buildDataBitStream(
			chosen.segments,
			chosen.version,
			chosen.ecLevel,
			chosen.usedUtf8Eci
		);

		QRMatrix base(versionSize(chosen.version));
		base.clear(0);
		drawFunctionPatterns(base, chosen.version);
		reserveFormatModules(base);
		reserveVersionModules(base, chosen.version);
		drawVersionBits(base, chosen.version);
		placeDataBits(base, dataBits);

		int selectedMask = options.mask;
		if (selectedMask == -1) {
			int bestPenalty = std::numeric_limits<int>::max();
			int bestMask = 0;
			for (int mask = 0; mask < 8; ++mask) {
				QRMatrix candidate = base;
				applyMask(candidate, mask);
				drawFormatBits(candidate, chosen.ecLevel, mask);
				const int penalty = calcPenalty(candidate);
				if (penalty < bestPenalty) {
					bestPenalty = penalty;
					bestMask = mask;
				}
			}
			selectedMask = bestMask;
		}

		QRMatrix finalMatrix = base;
		applyMask(finalMatrix, selectedMask);
		drawFormatBits(finalMatrix, chosen.ecLevel, selectedMask);

		result.code = QRErrorCode::Ok;
		result.message.clear();
		result.metadata.version = chosen.version;
		result.metadata.mask = selectedMask;
		result.metadata.effectiveEcLevel = chosen.ecLevel;
		result.metadata.usedUtf8Eci = chosen.usedUtf8Eci;
		result.metadata.segmentCount = static_cast<int>(chosen.segments.size()) + (chosen.usedUtf8Eci ? 1 : 0);
		result.matrix = std::move(finalMatrix);
		return result;
	}

	QREncodeResult QREncoder::encodeBinary(
		const std::vector<uint8_t>& data,
		ECLevel ecLevel,
		const QREncodeOptions& options) const noexcept
	{
		QREncodeResult result;

		if (!isValidVersionRange(options)) {
			result.code = QRErrorCode::InvalidArgument;
			result.message = "Invalid version range";
			return result;
		}
		if (options.mask < -1 || options.mask > 7) {
			result.code = QRErrorCode::InvalidArgument;
			result.message = "Mask must be -1 or [0,7]";
			return result;
		}

		int chosenVersion = -1;
		for (int version = options.minVersion; version <= options.maxVersion; ++version) {
			const int bits = 4 + charCountBits(SegmentMode::Byte, version) + static_cast<int>(data.size()) * 8;
			const int capacityBits = versionInfo(version, ecLevel).totalDataCodewords * 8;
			if (bits <= capacityBits) {
				chosenVersion = version;
				break;
			}
		}
		if (chosenVersion < 0) {
			result.code = QRErrorCode::DataTooLong;
			result.message = "Binary payload is too long for selected version range";
			return result;
		}

		const int rawBits = 4 + charCountBits(SegmentMode::Byte, chosenVersion) + static_cast<int>(data.size()) * 8;
		const ECLevel effectiveEcLevel = maybeBoostEcLevel(chosenVersion, ecLevel, rawBits, options.boostEcl);

		Segment segment;
		segment.mode = SegmentMode::Byte;
		segment.bytes = data;
		const std::vector<Segment> segments{ segment };
		const std::vector<uint8_t> bits = buildDataBitStream(segments, chosenVersion, effectiveEcLevel, false);

		QRMatrix base(versionSize(chosenVersion));
		base.clear(0);
		drawFunctionPatterns(base, chosenVersion);
		reserveFormatModules(base);
		reserveVersionModules(base, chosenVersion);
		drawVersionBits(base, chosenVersion);
		placeDataBits(base, bits);

		int selectedMask = options.mask;
		if (selectedMask == -1) {
			int bestPenalty = std::numeric_limits<int>::max();
			int bestMask = 0;
			for (int mask = 0; mask < 8; ++mask) {
				QRMatrix candidate = base;
				applyMask(candidate, mask);
				drawFormatBits(candidate, effectiveEcLevel, mask);
				const int penalty = calcPenalty(candidate);
				if (penalty < bestPenalty) {
					bestPenalty = penalty;
					bestMask = mask;
				}
			}
			selectedMask = bestMask;
		}

		QRMatrix finalMatrix = base;
		applyMask(finalMatrix, selectedMask);
		drawFormatBits(finalMatrix, effectiveEcLevel, selectedMask);

		result.code = QRErrorCode::Ok;
		result.message.clear();
		result.metadata.version = chosenVersion;
		result.metadata.mask = selectedMask;
		result.metadata.effectiveEcLevel = effectiveEcLevel;
		result.metadata.usedUtf8Eci = false;
		result.metadata.segmentCount = 1;
		result.matrix = std::move(finalMatrix);
		return result;
	}

	std::vector<QREncodeResult> QREncoder::encodeTextUtf8Batch(
		const std::vector<QRTextBatchItem>& items) const noexcept
	{
		std::vector<QREncodeResult> results;
		results.reserve(items.size());
		for (const QRTextBatchItem& item : items) {
			const std::string payload = item.textUtf8.empty() ? item.text : item.textUtf8;
			results.push_back(encodeTextUtf8(payload, item.ecLevel, item.options));
		}
		return results;
	}

	std::vector<QREncodeResult> QREncoder::encodeBinaryBatch(
		const std::vector<QRBinaryBatchItem>& items) const noexcept
	{
		std::vector<QREncodeResult> results;
		results.reserve(items.size());
		for (const QRBinaryBatchItem& item : items) {
			results.push_back(encodeBinary(item.data, item.ecLevel, item.options));
		}
		return results;
	}

} // namespace qr
