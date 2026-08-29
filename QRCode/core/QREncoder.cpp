/************************************************************
 * File: QREncoder.cpp
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   实现 Model 2 QR 编码核心以及唯一公开 generate 入口，负责 UTF-8 分段、版本选择、纠错、图片色渲染和 PNG 保存。
 *   矩阵、掩码、渲染选项与背景图片解码均封装在实现层，调用方只接触 QREncoder.h 中的轻量生成参数和结果。
 *   编码器不保存跨调用状态；版本 1～40 的容量表、图片自适应调色和文件资源均限定在单次同步调用内。
 ************************************************************/

#include "QREncoder.h"
#include "QRMatrix.h"
#include "PortableRenderer.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace qr {
	/** @brief 本文件匿名作用域保存编码表、内部数据模型及生成辅助函数，不向外部调用方暴露。 */
	namespace {

		constexpr int kMinVersion = 1; ///< QR Model 2 支持的最小协议版本。
		constexpr int kMaxVersion = 40; ///< QR Model 2 支持的最大协议版本。
		constexpr int kImageMinimumVersion = 6; ///< 自动图片码使用的最低矩阵密度，兼顾照片细节与扫码可靠性。

		/** @brief 表示 QR Model 2 编码核心使用的四档纠错等级。 */
		enum class ECLevel : uint8_t {
			L = 0, ///< 低纠错等级，数据容量最大。
			M = 1, ///< 中纠错等级，也是普通二维码的默认等级。
			Q = 2, ///< 较高纠错等级。
			H = 3 ///< 最高纠错等级，背景图片码默认使用该等级。
		};

		/** @brief 区分内部编码成功、参数错误、字符错误与容量不足。 */
		enum class QRErrorCode : uint8_t {
			Ok = 0, ///< 矩阵编码成功。
			InvalidArgument, ///< 内部编码参数超出支持范围。
			InvalidUtf8, ///< 文本不是合法 UTF-8。
			DataTooLong ///< 内容无法装入允许的协议版本范围。
		};

		/** @brief 保存公开入口能够触达的版本范围与自动纠错提升策略。 */
		struct QREncodeOptions {
			int minVersion = 1; ///< 本次选择允许使用的最小协议版本。
			int maxVersion = 40; ///< 本次选择允许使用的最大协议版本。
			bool boostEcl = true; ///< 容量允许时是否自动提升请求的纠错等级。
		};

		/** @brief 保存内部编码诊断、实际版本和供渲染器消费的最终矩阵。 */
		struct QREncodeResult {
			QRErrorCode code = QRErrorCode::Ok; ///< 内部编码状态。
			std::string message; ///< 失败时返回给公开生成结果的诊断文本。
			int version = 0; ///< 成功编码最终采用的协议版本。
			std::optional<QRMatrix> matrix; ///< 成功时拥有最终矩阵，失败时为空。

			/**
			 * @brief 判断内部编码是否同时具有成功状态与最终矩阵。
			 * @return 两项条件均满足时返回 true，否则返回 false。
			 */
			[[nodiscard]] bool ok() const noexcept
			{
				return code == QRErrorCode::Ok && matrix.has_value();
			}
		};

		enum class SegmentMode : uint8_t {
			Numeric = 0x1,
			Alphanumeric = 0x2,
			Byte = 0x4
		};

		struct Segment {
			SegmentMode mode = SegmentMode::Byte;
			std::vector<uint8_t> bytes;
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
			{{  19, 7, 1}, {  16,10, 1}, {  13,13, 1}, {   9,17, 1}},
			{{  34,10, 1}, {  28,16, 1}, {  22,22, 1}, {  16,28, 1}},
			{{  55,15, 1}, {  44,26, 1}, {  34,18, 2}, {  26,22, 2}},
			{{  80,20, 1}, {  64,18, 2}, {  48,26, 2}, {  36,16, 4}},
			{{ 108,26, 1}, {  86,24, 2}, {  62,18, 4}, {  46,22, 4}},
			{{ 136,18, 2}, { 108,16, 4}, {  76,24, 4}, {  60,28, 4}},
			{{ 156,20, 2}, { 124,18, 4}, {  88,18, 6}, {  66,26, 5}},
			{{ 194,24, 2}, { 154,22, 4}, { 110,22, 6}, {  86,26, 6}},
			{{ 232,30, 2}, { 182,22, 5}, { 132,20, 8}, { 100,24, 8}},
			{{ 274,18, 4}, { 216,26, 5}, { 154,24, 8}, { 122,28, 8}},
			{{ 324,20, 4}, { 254,30, 5}, { 180,28, 8}, { 140,24,11}},
			{{ 370,24, 4}, { 290,22, 8}, { 206,26,10}, { 158,28,11}},
			{{ 428,26, 4}, { 334,22, 9}, { 244,24,12}, { 180,22,16}},
			{{ 461,30, 4}, { 365,24, 9}, { 261,20,16}, { 197,24,16}},
			{{ 523,22, 6}, { 415,24,10}, { 295,30,12}, { 223,24,18}},
			{{ 589,24, 6}, { 453,28,10}, { 325,24,17}, { 253,30,16}},
			{{ 647,28, 6}, { 507,28,11}, { 367,28,16}, { 283,28,19}},
			{{ 721,30, 6}, { 563,26,13}, { 397,28,18}, { 313,28,21}},
			{{ 795,28, 7}, { 627,26,14}, { 445,26,21}, { 341,26,25}},
			{{ 861,28, 8}, { 669,26,16}, { 485,30,20}, { 385,28,25}},
			{{ 932,28, 8}, { 714,26,17}, { 512,28,23}, { 406,30,25}},
			{{1006,28, 9}, { 782,28,17}, { 568,30,23}, { 442,24,34}},
			{{1094,30, 9}, { 860,28,18}, { 614,30,25}, { 464,30,30}},
			{{1174,30,10}, { 914,28,20}, { 664,30,27}, { 514,30,32}},
			{{1276,26,12}, {1000,28,21}, { 718,30,29}, { 538,30,35}},
			{{1370,28,12}, {1062,28,23}, { 754,28,34}, { 596,30,37}},
			{{1468,30,12}, {1128,28,25}, { 808,30,34}, { 628,30,40}},
			{{1531,30,13}, {1193,28,26}, { 871,30,35}, { 661,30,42}},
			{{1631,30,14}, {1267,28,28}, { 911,30,38}, { 701,30,45}},
			{{1735,30,15}, {1373,28,29}, { 985,30,40}, { 745,30,48}},
			{{1843,30,16}, {1455,28,31}, {1033,30,43}, { 793,30,51}},
			{{1955,30,17}, {1541,28,33}, {1115,30,45}, { 845,30,54}},
			{{2071,30,18}, {1631,28,35}, {1171,30,48}, { 901,30,57}},
			{{2191,30,19}, {1725,28,37}, {1231,30,51}, { 961,30,60}},
			{{2306,30,19}, {1812,28,38}, {1286,30,53}, { 986,30,63}},
			{{2434,30,20}, {1914,28,40}, {1354,30,56}, {1054,30,66}},
			{{2566,30,21}, {1992,28,43}, {1426,30,59}, {1096,30,70}},
			{{2702,30,22}, {2102,28,45}, {1502,30,62}, {1142,30,74}},
			{{2812,30,24}, {2216,28,47}, {1582,30,65}, {1222,30,77}},
			{{2956,30,25}, {2334,28,49}, {1666,30,68}, {1276,30,81}}
		};

		int versionSize(int version);
		const VersionInfo& versionInfo(int version, ECLevel ecLevel);
		int ecIndex(ECLevel ecLevel);
		bool isValidVersionRange(const QREncodeOptions& options);
		bool isValidUtf8(const std::string& textUtf8);
		bool isDigit(uint8_t ch);
		bool isAlphanumeric(uint8_t ch);
		int alphanumericValue(uint8_t ch);
		int charCountBits(SegmentMode mode, int version);
		int payloadBits(SegmentMode mode, int charCount);
		int totalSegmentBits(const std::vector<Segment>& segments, int version);
		std::vector<Segment> buildSegments(const std::string& textUtf8, int version);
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
			default:
				return 0;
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
			int version)
		{
			const std::vector<uint8_t> bytes(textUtf8.begin(), textUtf8.end());
			if (bytes.empty()) {
				return {};
			}

			const int n = static_cast<int>(bytes.size());
			std::vector<uint8_t> scalarBoundaries(static_cast<size_t>(n + 1), 0U);
			scalarBoundaries[0] = 1U;
			for (int byteIndex = 0; byteIndex < n;) {
				const uint8_t lead = bytes[static_cast<size_t>(byteIndex)];
				int scalarSize = 1;
				if ((lead & 0xE0U) == 0xC0U) {
					scalarSize = 2;
				}
				else if ((lead & 0xF0U) == 0xE0U) {
					scalarSize = 3;
				}
				else if ((lead & 0xF8U) == 0xF0U) {
					scalarSize = 4;
				}
				byteIndex = std::min(n, byteIndex + scalarSize);
				scalarBoundaries[static_cast<size_t>(byteIndex)] = 1U;
			}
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
				if (scalarBoundaries[static_cast<size_t>(i)] == 0U) {
					continue;
				}
				{
					const int maxByteCount = maxCharCount(SegmentMode::Byte, version);
					const int maxLen = std::min(n - i, maxByteCount);
					for (int len = 1; len <= maxLen; ++len) {
						if (scalarBoundaries[static_cast<size_t>(i + len)] == 0U) {
							continue;
						}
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
					segments.push_back(Segment{ SegmentMode::Byte, bytes });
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
				// ECI 模式指示符后直接写入单字节 assignment 26，明确声明后续 Byte 段为 UTF-8。
				bits.appendBits(0x7U, 4);
				bits.appendBits(26U, 8);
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

			// 即使全部字节都能使用最高效的 Numeric 模式，仍超出最大版本容量时无需进入分段动态规划。
			const int maximumCapacityBits = versionInfo(options.maxVersion, requestedEcLevel).totalDataCodewords * 8;
			const size_t byteCount = textUtf8.size();
			const size_t minimumPayloadBits = (byteCount / 3U) * 10U
				+ (byteCount % 3U == 2U ? 7U : (byteCount % 3U == 1U ? 4U : 0U));
			if (minimumPayloadBits > static_cast<size_t>(maximumCapacityBits)) {
				return chosen;
			}

			// 字符计数字段只在版本 1～9、10～26、27～40 三组之间变化，同组版本共享完全相同的最优分段。
			int cachedVersionGroup = -1;
			std::vector<Segment> cachedSegments;
			const bool useUtf8Eci = std::any_of(textUtf8.begin(), textUtf8.end(), [](char value) {
				return static_cast<uint8_t>(value) >= 0x80U;
				});
			for (int version = options.minVersion; version <= options.maxVersion; ++version) {
				const int versionGroup = version <= 9 ? 0 : (version <= 26 ? 1 : 2);
				if (versionGroup != cachedVersionGroup) {
					cachedSegments = buildSegments(textUtf8, version);
					cachedVersionGroup = versionGroup;
				}
				const int segmentBits = totalSegmentBits(cachedSegments, version);
				if (segmentBits < 0) {
					continue;
				}

				const int totalBits = segmentBits + (useUtf8Eci ? 12 : 0);
				const int capacityBits = versionInfo(version, requestedEcLevel).totalDataCodewords * 8;
				if (totalBits <= capacityBits) {
					chosen.version = version;
					chosen.segments = cachedSegments;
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
				matrix.setFunction(8, darkY, 1);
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
				matrix.setFunction(x, y, matrix.get(x, y));
			}
			for (int i = 0; i <= 7; ++i) {
				matrix.setFunction(size - 1 - i, 8, matrix.get(size - 1 - i, 8));
			}
			for (int i = 1; i <= 7; ++i) {
				matrix.setFunction(8, size - i, matrix.get(8, size - i));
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
				matrix.setFunction(x, y, matrix.get(x, y));
				matrix.setFunction(y, x, matrix.get(y, x));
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
				matrix.setFunction(x, y, bit);
				matrix.setFunction(y, x, bit);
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
					// 第二份格式信息的低八位位于右上定位图形下方，固定暗模块不属于这 15 个位置。
					{size - 1,8},{size - 2,8},{size - 3,8},{size - 4,8},{size - 5,8},{size - 6,8},{size - 7,8},{size - 8,8},
					// 高七位沿左下定位图形右侧向下排列，从 size-7 开始以避开固定暗模块。
					{8,size - 7},{8,size - 6},{8,size - 5},{8,size - 4},{8,size - 3},{8,size - 2},{8,size - 1}
				} };
			for (int i = 0; i < 15; ++i) {
				const uint8_t bit = static_cast<uint8_t>((bits >> i) & 1U);
				matrix.setFunction(first[static_cast<size_t>(i)].first, first[static_cast<size_t>(i)].second, bit);
				matrix.setFunction(second[static_cast<size_t>(i)].first, second[static_cast<size_t>(i)].second, bit);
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
					if (!matrix.isFunction(x, y) && maskCondition(mask, y, x)) {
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

		/**
		 * @brief 使用公开入口可触达的参数把 UTF-8 文本编码为最终二维码矩阵。
		 * @param textUtf8 经过公开入口传入的文本载荷。
		 * @param ecLevel 本次编码明确采用的纠错等级。
		 * @param options 已由公开入口映射并校验的内部编码参数。
		 * @return 成功时包含最终矩阵和实际版本，失败时包含内部诊断。
		 */
		QREncodeResult encodeTextUtf8(
			const std::string& textUtf8,
			ECLevel ecLevel,
			const QREncodeOptions& options)
		{
			QREncodeResult result;

			if (!isValidVersionRange(options)) {
				result.code = QRErrorCode::InvalidArgument;
				result.message = "Invalid version range";
				return result;
			}
			if (!isValidUtf8(textUtf8)) {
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
			drawFunctionPatterns(base, chosen.version);
			reserveFormatModules(base);
			reserveVersionModules(base, chosen.version);
			drawVersionBits(base, chosen.version);
			placeDataBits(base, dataBits);

			int bestPenalty = std::numeric_limits<int>::max();
			int selectedMask = 0;
			for (int mask = 0; mask < 8; ++mask) {
				QRMatrix candidate = base;
				applyMask(candidate, mask);
				drawFormatBits(candidate, chosen.ecLevel, mask);
				const int penalty = calcPenalty(candidate);
				if (penalty < bestPenalty) {
					bestPenalty = penalty;
					selectedMask = mask;
				}
			}

			QRMatrix finalMatrix = base;
			applyMask(finalMatrix, selectedMask);
			drawFormatBits(finalMatrix, chosen.ecLevel, selectedMask);

			result.code = QRErrorCode::Ok;
			result.message.clear();
			result.version = chosen.version;
			result.matrix = std::move(finalMatrix);
			return result;
		}

		/**
		 * @brief 把公开纠错枚举映射到编码核心使用的 ECLevel。
		 * @param correction 调用方选择的纠错策略。
		 * @param hasBackgroundImage 当前请求是否启用了背景图片。
		 * @return Automatic 在普通码中映射为 M、图片码中映射为 H，其他取值按名称直接映射。
		 */
		ECLevel resolveErrorCorrection(QRErrorCorrection correction, bool hasBackgroundImage)
		{
			// 自动策略优先保证图片码可靠性，普通二维码保持容量与恢复能力平衡。
			if (correction == QRErrorCorrection::Automatic) {
				return hasBackgroundImage ? ECLevel::H : ECLevel::M;
			}

			// 显式设置必须精确传入编码核心，不再执行额外升级。
			switch (correction) {
			case QRErrorCorrection::Low: return ECLevel::L;
			case QRErrorCorrection::Medium: return ECLevel::M;
			case QRErrorCorrection::Quartile: return ECLevel::Q;
			case QRErrorCorrection::High: return ECLevel::H;
			default: return ECLevel::M;
			}
		}

		/**
		 * @brief 从磁盘完整读取背景 PNG 字节。
		 * @param inputPath generate 选项提供的背景图片路径，必须指向可读取的非空文件。
		 * @return 与文件内容完全一致的二进制字节，供 PortableRenderer 解码。
		 * @note 打开、确定长度或完整读取失败时抛出 std::runtime_error，由公开入口转为失败结果。
		 */
		std::vector<uint8_t> readBinaryFile(const std::filesystem::path& inputPath)
		{
			// 先从文件尾取得准确长度，避免读取背景图时反复扩容缓冲区。
			std::ifstream inputFile(inputPath, std::ios::binary | std::ios::ate);
			if (!inputFile) {
				throw std::runtime_error("Could not open background image: " + inputPath.string());
			}
			const std::streamoff byteCount = inputFile.tellg();
			if (byteCount <= 0) {
				throw std::runtime_error("Background image is empty: " + inputPath.string());
			}

			// 已知长度的缓冲区一次性接收完整 PNG，任何短读都作为明确文件错误返回。
			std::vector<uint8_t> bytes(static_cast<size_t>(byteCount));
			inputFile.seekg(0, std::ios::beg);
			inputFile.read(
				reinterpret_cast<char*>(bytes.data()),
				static_cast<std::streamsize>(byteCount)
			);
			if (!inputFile) {
				throw std::runtime_error("Could not read background image: " + inputPath.string());
			}
			return bytes;
		}

		/**
		 * @brief 把生成的完整 PNG 写入目标路径，并按需创建父目录。
		 * @param outputPath generate 选项指定的最终 PNG 路径，不能为空。
		 * @param pngBytes PortableRenderer 生成的完整 PNG 字节。
		 * @return 文件创建和完整写入都成功时返回 true，否则返回 false。
		 */
		bool writePngFile(const std::filesystem::path& outputPath, const std::vector<uint8_t>& pngBytes)
		{
			// 只有显式父目录才需要创建，单纯文件名应直接落在当前工作目录。
			const std::filesystem::path parentDirectory = outputPath.parent_path();
			if (!parentDirectory.empty()) {
				std::filesystem::create_directories(parentDirectory);
			}

			// 二进制截断模式确保重复生成同一路径时不会残留旧 PNG 尾部数据。
			std::ofstream outputFile(outputPath, std::ios::binary | std::ios::trunc);
			if (!outputFile) {
				return false;
			}
			outputFile.write(
				reinterpret_cast<const char*>(pngBytes.data()),
				static_cast<std::streamsize>(pngBytes.size())
			);
			return static_cast<bool>(outputFile);
		}

		/** @brief 保存从背景图片平均色自动推导的高对比深浅参考色。 */
		struct AdaptivePalette {
			PortableColor dark; ///< 保留图片主色相并压到定位图形安全亮度的深色参考。
			PortableColor light; ///< 保留图片主色相并提升到静区安全亮度的浅色参考。
		};

		/**
		 * @brief 计算便携颜色的 Rec. 709 感知亮度。
		 * @param color 待分析的 RGB 颜色，Alpha 不参与计算。
		 * @return 范围为 0～255 的亮度。
		 */
		double calculateColorLuminance(const PortableColor& color)
		{
			return static_cast<double>(color.red) * 0.2126
				+ static_cast<double>(color.green) * 0.7152
				+ static_cast<double>(color.blue) * 0.0722;
		}

		/**
		 * @brief 从解码后的背景像素自动生成同色相的深浅二维码参考色。
		 * @param image PortableRenderer 已验证尺寸和缓冲区的 RGBA 背景图片。
		 * @return 可用于图片码定位图形、亮度约束和静区的自适应颜色组合。
		 */
		AdaptivePalette createAdaptivePalette(const PortableImage& image)
		{
			// 最多抽样约二十万个像素，避免超大背景图为了调色重复遍历全部内存。
			const size_t pixelCount = image.rgbaPixels.size() / 4U;
			const size_t sampleStride = std::max<size_t>(1U, pixelCount / 200000U);
			uint64_t redSum = 0U;
			uint64_t greenSum = 0U;
			uint64_t blueSum = 0U;
			size_t sampleCount = 0U;
			for (size_t pixelIndex = 0U; pixelIndex < pixelCount; pixelIndex += sampleStride) {
				const size_t pixelOffset = pixelIndex * 4U;
				redSum += image.rgbaPixels[pixelOffset];
				greenSum += image.rgbaPixels[pixelOffset + 1U];
				blueSum += image.rgbaPixels[pixelOffset + 2U];
				++sampleCount;
			}

			// 有效解码图片至少包含一个像素，平均色代表后续深浅参考共同保留的主色相。
			PortableColor averageColor{
				static_cast<uint8_t>(redSum / sampleCount),
				static_cast<uint8_t>(greenSum / sampleCount),
				static_cast<uint8_t>(blueSum / sampleCount),
				255U
			};
			const double averageLuminance = calculateColorLuminance(averageColor);

			// 深色参考按比例压暗到约 24 亮度，保持 RGB 比例而不是替换为纯黑。
			const double darkScale = averageLuminance > 24.0 ? 24.0 / averageLuminance : 1.0;
			PortableColor darkColor{
				static_cast<uint8_t>(std::lround(static_cast<double>(averageColor.red) * darkScale)),
				static_cast<uint8_t>(std::lround(static_cast<double>(averageColor.green) * darkScale)),
				static_cast<uint8_t>(std::lround(static_cast<double>(averageColor.blue) * darkScale)),
				255U
			};

			// 浅色参考向白色插值到约 235 亮度，为定位孔与静区提供稳定对比。
			const double lightRatio = averageLuminance < 235.0
				? (235.0 - averageLuminance) / (255.0 - averageLuminance)
				: 0.0;
			const auto lightenChannel = [lightRatio](uint8_t channel) {
				return static_cast<uint8_t>(std::lround(
					static_cast<double>(channel) + (255.0 - static_cast<double>(channel)) * lightRatio
				));
			};
			PortableColor lightColor{
				lightenChannel(averageColor.red),
				lightenChannel(averageColor.green),
				lightenChannel(averageColor.blue),
				255U
			};

			// 返回值把图片主色相贯穿数据码、定位图形和静区，调用方无需手工配色。
			return AdaptivePalette{ darkColor, lightColor };
		}

		/**
		 * @brief 将背景 PNG 和自适应颜色写入 PortableRenderer 的内部图片码选项。
		 * @param renderOptions 本次生成使用的渲染参数，由函数原地补充图片码配置。
		 * @param backgroundImage 已解码并保留 RGBA 像素的背景图片。
		 */
		void configureBackgroundRendering(
			PortableRenderOptions& renderOptions,
			PortableImage backgroundImage)
		{
			// 平均色只决定可靠亮度端点，数据模块仍逐像素使用原始照片颜色和纹理。
			const AdaptivePalette palette = createAdaptivePalette(backgroundImage);
			renderOptions.foreground = palette.dark;
			renderOptions.foreground.alpha = 176U;
			renderOptions.background = palette.light;
			renderOptions.finder.style = PortableFinderStyle::Rounded;
			renderOptions.finder.outerColor = palette.dark;
			renderOptions.finder.innerColor = palette.dark;

			// 图片码采用完整模块亮度约束和受保护静区，底层自动保留每个像素的照片色相。
			renderOptions.backgroundImage.isEnabled = true;
			renderOptions.backgroundImage.image = std::move(backgroundImage);
			renderOptions.backgroundImage.veilAlpha = 0U;
			renderOptions.backgroundImage.isHalftoneEnabled = true;
			renderOptions.backgroundImage.dataCenterPermille = 1000;
			renderOptions.backgroundImage.functionCenterPermille = 1000;
			renderOptions.backgroundImage.lightCenterAlpha = 176U;
			renderOptions.backgroundImage.quietZoneVeilAlpha = 244U;
		}

	} // namespace

	/**
	 * @brief 将公开生成请求映射到内部编码和渲染流程，并按选项返回或保存 PNG。
	 * @param textUtf8 调用方提供的 UTF-8 文本或二维码协议载荷。
	 * @param options 公开的纠错、尺寸、版本、边距、背景图片和保存参数。
	 * @return 全流程成功时包含 PNG 与实际版本，任一阶段失败时包含明确诊断。
	 */
	QRGenerateResult QREncoder::generate(
		const std::string& textUtf8,
		const QRGenerateOptions& options)
	{
		// 公开边界只校验调用方能够直接设置的尺寸、版本、边距和保存目标。
		QRGenerateResult result;
		if (options.moduleSize <= 0) {
			result.message = "Module size must be positive";
			return result;
		}
		if (options.version < 0 || options.version > kMaxVersion) {
			result.message = "QR version must be 0 or within [1,40]";
			return result;
		}
		if (options.margin < 0) {
			result.message = "QR margin must not be negative";
			return result;
		}
		if (options.save && options.outputPath.empty()) {
			result.message = "Output path must not be empty when saving is enabled";
			return result;
		}

		try {
			// 背景路径是否为空同时决定自动纠错等级、最低矩阵密度与图片渲染路径。
			const bool hasBackgroundImage = !options.backgroundImagePath.empty();
			QREncodeOptions encodeOptions;
			if (options.version == 0) {
				encodeOptions.minVersion = hasBackgroundImage ? kImageMinimumVersion : kMinVersion;
				encodeOptions.maxVersion = kMaxVersion;
			}
			else {
				encodeOptions.minVersion = options.version;
				encodeOptions.maxVersion = options.version;
			}
			// Automatic 普通码允许容量充足时升级纠错；显式等级和图片码必须保持已选择的确定值。
			encodeOptions.boostEcl = options.errorCorrection == QRErrorCorrection::Automatic
				&& !hasBackgroundImage;
			const ECLevel errorCorrection = resolveErrorCorrection(
				options.errorCorrection,
				hasBackgroundImage
			);

			// 编码失败直接转为公开失败结果，不向调用方暴露内部矩阵或错误枚举。
			QREncodeResult encoded = encodeTextUtf8(textUtf8, errorCorrection, encodeOptions);
			if (!encoded.ok()) {
				result.message = encoded.message;
				return result;
			}

			// 普通二维码使用稳定默认渲染；存在背景路径时由底层读取并自动配置图片色亮度约束。
			PortableRenderOptions renderOptions;
			renderOptions.moduleSize = options.moduleSize;
			renderOptions.quietZoneModules = options.margin;
			if (hasBackgroundImage) {
				PortableImage backgroundImage = PortableRenderer::decodePng(
					readBinaryFile(options.backgroundImagePath)
				);
				configureBackgroundRendering(renderOptions, std::move(backgroundImage));
			}

			// PNG 始终返回到内存；save 只控制是否额外产生磁盘副作用。
			result.pngBytes = PortableRenderer::toPng(*encoded.matrix, renderOptions);
			result.actualVersion = encoded.version;
			if (options.save) {
				if (!writePngFile(options.outputPath, result.pngBytes)) {
					result.pngBytes.clear();
					result.actualVersion = 0;
					result.message = "Could not save PNG: " + options.outputPath.string();
					return result;
				}
				result.savedPath = options.outputPath;
			}

			// 所有请求阶段完成后再标记成功，调用方不会观察到半完成状态。
			result.isSuccess = true;
			return result;
		}
		catch (const std::exception& error) {
			// 文件系统、PNG 解码、渲染和内存异常统一转换为生成失败诊断。
			result.pngBytes.clear();
			result.actualVersion = 0;
			result.savedPath.clear();
			result.message = error.what();
			return result;
		}
	}

} // namespace qr
