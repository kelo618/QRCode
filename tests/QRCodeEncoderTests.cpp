/**
 * @file QRCodeEncoderTests.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief Regression tests for the production QR encoder.
 *
 * 中文说明:
 * - 对照参考实现验证矩阵输出一致性与关键接口行为。
 *
 * English:
 * - Validates matrix parity and key API behavior against the reference implementation.
 */
#include <cassert>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../QRCode/core/QREncoder.h"
#include "../QR-Code-generator-master/cpp/qrcodegen.hpp"

namespace {

qrcodegen::QrCode::Ecc toRefEcc(qr::ECLevel level)
{
	switch (level) {
	case qr::ECLevel::L:
		return qrcodegen::QrCode::Ecc::LOW;
	case qr::ECLevel::M:
		return qrcodegen::QrCode::Ecc::MEDIUM;
	case qr::ECLevel::Q:
		return qrcodegen::QrCode::Ecc::QUARTILE;
	case qr::ECLevel::H:
		return qrcodegen::QrCode::Ecc::HIGH;
	default:
		throw std::invalid_argument("Unsupported EC level");
	}
}

std::vector<uint8_t> toBytes(const std::string& text)
{
	return std::vector<uint8_t>(text.begin(), text.end());
}

void assertSameMatrix(const qr::QREncodeResult& mine, const qrcodegen::QrCode& ref)
{
	assert(mine.ok());
	assert(mine.matrix.has_value());

	const auto& matrix = *mine.matrix;
	assert(matrix.size() == ref.getSize());

	for (int y = 0; y < matrix.size(); ++y) {
		for (int x = 0; x < matrix.size(); ++x) {
			const bool mineDark = matrix.get(x, y) != 0;
			const bool refDark = ref.getModule(x, y);
			assert(mineDark == refDark);
		}
	}
}

void runSingleCase(
	const std::vector<uint8_t>& payload,
	qr::ECLevel ec,
	const qr::QREncodeOptions& options)
{
	qr::QREncoder encoder;
	const auto mine = encoder.encodeBinary(payload, ec, options);

	const auto seg = qrcodegen::QrSegment::makeBytes(payload);
	const auto ref = qrcodegen::QrCode::encodeSegments(
		{ seg },
		toRefEcc(ec),
		options.minVersion,
		options.maxVersion,
		options.mask,
		options.boostEcl
	);

	assertSameMatrix(mine, ref);
}

void testFixedMasks()
{
	qr::QREncodeOptions options;
	options.minVersion = 1;
	options.maxVersion = 40;
	options.boostEcl = true;

	options.mask = 0;
	runSingleCase(toBytes("123"), qr::ECLevel::M, options);

	options.mask = 3;
	runSingleCase(toBytes("https://example.com/path?x=1&y=2"), qr::ECLevel::Q, options);

	options.mask = 7;
	runSingleCase(toBytes("hello-qr-utf8-\xE4\xB8\xAD\xE6\x96\x87"), qr::ECLevel::H, options);

	options.mask = 5;
	std::vector<uint8_t> binary;
	for (int i = 0; i < 128; ++i) {
		binary.push_back(static_cast<uint8_t>(i));
	}
	runSingleCase(binary, qr::ECLevel::M, options);
}

void testAutoMask()
{
	qr::QREncodeOptions options;
	options.minVersion = 1;
	options.maxVersion = 40;
	options.mask = -1;
	options.boostEcl = true;

	runSingleCase(toBytes("Auto mask smoke test for production encoder"), qr::ECLevel::M, options);
}

void testBatchApi()
{
	qr::QREncoder encoder;
	std::vector<qr::QRTextBatchItem> items;

	qr::QRTextBatchItem a;
	a.textUtf8 = "batch-item-a";
	a.ecLevel = qr::ECLevel::L;
	a.options.mask = 1;
	items.push_back(a);

	qr::QRTextBatchItem b;
	b.textUtf8 = "batch-item-b";
	b.ecLevel = qr::ECLevel::Q;
	b.options.mask = 4;
	items.push_back(b);

	const auto results = encoder.encodeTextBatch(items);
	assert(results.size() == items.size());
	for (const auto& result : results) {
		assert(result.ok());
	}
}

void testUtf8ValidationAndEci()
{
	qr::QREncoder encoder;

	qr::QREncodeOptions utf8Options;
	utf8Options.validateUtf8 = true;
	utf8Options.autoUtf8Eci = true;
	utf8Options.forceUtf8Eci = false;
	utf8Options.enableAutoSegments = true;
	const std::string utf8Text = "\xE4\xB8\xAD\xE6\x96\x87\xE4\xBA\x8C\xE7\xBB\xB4\xE7\xA0\x81";
	const auto utf8Result = encoder.encodeTextUtf8(utf8Text, qr::ECLevel::M, utf8Options);
	assert(utf8Result.ok());
	assert(utf8Result.metadata.usedUtf8Eci);

	qr::QREncodeOptions forceEciOptions;
	forceEciOptions.forceUtf8Eci = true;
	const auto forceEciResult = encoder.encodeTextUtf8("ASCII", qr::ECLevel::M, forceEciOptions);
	assert(forceEciResult.ok());
	assert(forceEciResult.metadata.usedUtf8Eci);

	const std::string invalidUtf8("\xF0\x28\x8C\x28", 4);
	const auto invalidResult = encoder.encodeTextUtf8(invalidUtf8, qr::ECLevel::M, {});
	assert(invalidResult.code == qr::QRErrorCode::InvalidUtf8);
	assert(!invalidResult.ok());
}

void testAutoSegmentationMetadata()
{
	qr::QREncoder encoder;
	qr::QREncodeOptions options;
	options.enableAutoSegments = true;
	options.autoUtf8Eci = false;
	options.forceUtf8Eci = false;

	const auto result = encoder.encodeTextUtf8("12345678901234567890HELLO", qr::ECLevel::M, options);
	assert(result.ok());
	assert(result.metadata.segmentCount >= 1);
}

void testSimpleTextEntry()
{
	qr::QREncoder encoder;
	const auto result = encoder.encodeTextUtf8Simple("hello world");
	assert(result.ok());
	assert(result.metadata.effectiveEcLevel == qr::QREncoder::defaultTextEcLevel());
}

void testUtf8RichCharacters()
{
	qr::QREncoder encoder;
	qr::QREncodeOptions options;
	options.validateUtf8 = true;
	options.autoUtf8Eci = true;
	options.enableAutoSegments = true;

	const std::string richText =
		"\xE4\xB8\xAD\xE6\x96\x87\xEF\xBC\x8C\xE6\xB5\x8B\xE8\xAF\x95\x20"
		"\xE7\xA9\xBA\xE6\xA0\xBC\x0A"
		"\xE6\x8D\xA2\xE8\xA1\x8C\xEF\xBC\x81";
	const auto result = encoder.encodeTextUtf8(richText, qr::ECLevel::M, options);

	assert(result.ok());
	assert(result.metadata.usedUtf8Eci);
}

void testErrorCode()
{
	qr::QREncoder encoder;
	std::vector<uint8_t> tooLong(4000, 0xAB);
	const auto result = encoder.encodeBinary(tooLong, qr::ECLevel::L, {});
	assert(result.code == qr::QRErrorCode::DataTooLong);
	assert(!result.ok());
}

} // namespace

int main()
{
	testFixedMasks();
	testAutoMask();
	testBatchApi();
	testUtf8ValidationAndEci();
	testAutoSegmentationMetadata();
	testSimpleTextEntry();
	testUtf8RichCharacters();
	testErrorCode();

	std::cout << "All QR encoder tests passed." << std::endl;
	return 0;
}

