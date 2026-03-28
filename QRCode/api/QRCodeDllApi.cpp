/**
 * @file QRCodeDllApi.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief C-compatible DLL API implementation for QR encoding.
 *
 * - 实现 DLL 导出的文本、UTF-16、二进制与自动分配接口。
 *
 * - Implements the DLL-exported text, UTF-16, binary, and auto-allocation APIs.
 */
#include "QRCodeDllApi.h"

#include <string>
#include <vector>
#include <cwchar>

#include "../core/QREncoder.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {

	qr::ECLevel toEcLevel(int value, bool& ok)
	{
		ok = true;
		switch (value) {
		case 0:
			return qr::ECLevel::L;
		case 1:
			return qr::ECLevel::M;
		case 2:
			return qr::ECLevel::Q;
		case 3:
			return qr::ECLevel::H;
		default:
			ok = false;
			return qr::ECLevel::M;
		}
	}

	qr::QREncodeOptions toOptions(const QRApiEncodeOptions* options)
	{
		qr::QREncodeOptions result = qr::QREncoder::defaultTextOptions();
		if (options != nullptr) {
			result.minVersion = options->minVersion;
			result.maxVersion = options->maxVersion;
			result.mask = options->mask;
			result.boostEcl = options->boostEcl != 0;
			result.validateUtf8 = options->validateUtf8 != 0;
			result.autoUtf8Eci = options->autoUtf8Eci != 0;
			result.forceUtf8Eci = options->forceUtf8Eci != 0;
			result.enableAutoSegments = options->enableAutoSegments != 0;
		}
		return result;
	}

	QRApiErrorCode toApiCode(qr::QRErrorCode code)
	{
		switch (code) {
		case qr::QRErrorCode::Ok:
			return QR_API_OK;
		case qr::QRErrorCode::InvalidArgument:
			return QR_API_INVALID_ARGUMENT;
		case qr::QRErrorCode::InvalidUtf8:
			return QR_API_INVALID_UTF8;
		case qr::QRErrorCode::InvalidUtf16:
			return QR_API_INVALID_UTF16;
		case qr::QRErrorCode::DataTooLong:
			return QR_API_DATA_TOO_LONG;
		case qr::QRErrorCode::InternalError:
		default:
			return QR_API_INTERNAL_ERROR;
		}
	}

	QRApiErrorCode writeResult(
		const qr::QREncodeResult& result,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo);

	QRApiErrorCode encodeTextUtf8Internal(
		const std::string& utf8Text,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		qr::QREncoder encoder;
		if (options == nullptr) {
			const auto result = encoder.encodeTextUtf8Simple(utf8Text);
			return writeResult(result, outModules, outModulesBufferSize, outInfo);
		}

		bool ecOk = true;
		const auto ec = toEcLevel(options->ecLevel, ecOk);
		if (!ecOk) {
			return QR_API_INVALID_ARGUMENT;
		}

		const auto result = encoder.encodeTextUtf8(utf8Text, ec, toOptions(options));
		return writeResult(result, outModules, outModulesBufferSize, outInfo);
	}

	void resetGeneratedCode(QRApiGeneratedCode* code)
	{
		if (code == nullptr) {
			return;
		}
		code->modules = nullptr;
		code->modulesLength = 0;
		code->info.matrixSize = 0;
		code->info.requiredBufferSize = 0;
		code->info.version = 0;
		code->info.mask = -1;
		code->info.effectiveEcLevel = 1;
		code->info.usedUtf8Eci = 0;
		code->info.segmentCount = 0;
	}

	QRApiErrorCode encodeTextUtf8AllocInternal(
		const std::string& utf8Text,
		QRApiGeneratedCode* outCode,
		const QRApiEncodeOptions* options)
	{
		if (outCode == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}
		resetGeneratedCode(outCode);

		QRApiResultInfo info{};
		const QRApiErrorCode probe = encodeTextUtf8Internal(
			utf8Text,
			options,
			nullptr,
			0,
			&info
		);
		if (probe != QR_API_BUFFER_TOO_SMALL) {
			return probe;
		}

		if (info.requiredBufferSize <= 0) {
			return QR_API_INTERNAL_ERROR;
		}

		uint8_t* modules = nullptr;
		try {
			modules = new uint8_t[static_cast<size_t>(info.requiredBufferSize)];
		}
		catch (...) {
			return QR_API_INTERNAL_ERROR;
		}

		const QRApiErrorCode finalCode = encodeTextUtf8Internal(
			utf8Text,
			options,
			modules,
			info.requiredBufferSize,
			&info
		);
		if (finalCode != QR_API_OK) {
			delete[] modules;
			return finalCode;
		}

		outCode->modules = modules;
		outCode->modulesLength = info.requiredBufferSize;
		outCode->info = info;
		return QR_API_OK;
	}

	int toApiEcLevel(qr::ECLevel level)
	{
		switch (level) {
		case qr::ECLevel::L:
			return 0;
		case qr::ECLevel::M:
			return 1;
		case qr::ECLevel::Q:
			return 2;
		case qr::ECLevel::H:
			return 3;
		default:
			return 1;
		}
	}

	QRApiErrorCode writeResult(
		const qr::QREncodeResult& result,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		if (outInfo == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}

		if (!result.ok()) {
			outInfo->matrixSize = 0;
			outInfo->requiredBufferSize = 0;
			outInfo->version = 0;
			outInfo->mask = -1;
			outInfo->effectiveEcLevel = 1;
			outInfo->usedUtf8Eci = 0;
			outInfo->segmentCount = 0;
			return toApiCode(result.code);
		}

		const auto& matrix = *result.matrix;
		const int size = matrix.size();
		const int needed = size * size;

		outInfo->matrixSize = size;
		outInfo->requiredBufferSize = needed;
		outInfo->version = result.metadata.version;
		outInfo->mask = result.metadata.mask;
		outInfo->effectiveEcLevel = toApiEcLevel(result.metadata.effectiveEcLevel);
		outInfo->usedUtf8Eci = result.metadata.usedUtf8Eci ? 1 : 0;
		outInfo->segmentCount = result.metadata.segmentCount;

		if (outModules == nullptr || outModulesBufferSize < needed) {
			return QR_API_BUFFER_TOO_SMALL;
		}

		for (int y = 0; y < size; ++y) {
			for (int x = 0; x < size; ++x) {
				outModules[y * size + x] = matrix.get(x, y);
			}
		}

		return QR_API_OK;
	}

#if defined(_WIN32)
	bool utf16ToUtf8(const wchar_t* utf16Text, std::string& utf8Text)
	{
		if (utf16Text == nullptr) {
			return false;
		}

		const int sourceLength = static_cast<int>(wcslen(utf16Text));
		if (sourceLength == 0) {
			utf8Text.clear();
			return true;
		}

		const int needed = WideCharToMultiByte(
			CP_UTF8,
			WC_ERR_INVALID_CHARS,
			utf16Text,
			sourceLength,
			nullptr,
			0,
			nullptr,
			nullptr
		);
		if (needed <= 0) {
			return false;
		}

		utf8Text.assign(static_cast<size_t>(needed), '\0');
		const int written = WideCharToMultiByte(
			CP_UTF8,
			WC_ERR_INVALID_CHARS,
			utf16Text,
			sourceLength,
			utf8Text.data(),
			needed,
			nullptr,
			nullptr
		);
		return written == needed;
	}
#else
	bool utf16ToUtf8(const wchar_t*, std::string&)
	{
		return false;
	}
#endif

} // namespace

extern "C" {

	const char* QR_GetErrorMessage(QRApiErrorCode code)
	{
		switch (code) {
		case QR_API_OK:
			return "OK";
		case QR_API_INVALID_ARGUMENT:
			return "Invalid argument";
		case QR_API_DATA_TOO_LONG:
			return "Data too long";
		case QR_API_BUFFER_TOO_SMALL:
			return "Output buffer too small";
		case QR_API_INTERNAL_ERROR:
			return "Internal error";
		case QR_API_INVALID_UTF8:
			return "Invalid UTF-8 payload";
		case QR_API_INVALID_UTF16:
			return "Invalid UTF-16 payload";
		default:
			return "Internal error";
		}
	}

	void QR_GetDefaultEncodeOptions(QRApiEncodeOptions* outOptions)
	{
		if (outOptions == nullptr) {
			return;
		}
		outOptions->minVersion = 1;
		outOptions->maxVersion = 40;
		outOptions->mask = -1;
		outOptions->boostEcl = 1;
		outOptions->ecLevel = 1;
		outOptions->validateUtf8 = 1;
		outOptions->autoUtf8Eci = 1;
		outOptions->forceUtf8Eci = 0;
		outOptions->enableAutoSegments = 1;
	}

	void QR_FreeGeneratedCode(QRApiGeneratedCode* inOutCode)
	{
		if (inOutCode == nullptr) {
			return;
		}
		delete[] inOutCode->modules;
		resetGeneratedCode(inOutCode);
	}

	QRApiErrorCode QR_EncodeTextSimpleAlloc(
		const char* utf8Text,
		QRApiGeneratedCode* outCode)
	{
		if (utf8Text == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}
		return encodeTextUtf8AllocInternal(std::string(utf8Text), outCode, nullptr);
	}

	QRApiErrorCode QR_EncodeTextSimpleAllocW(
		const wchar_t* utf16Text,
		QRApiGeneratedCode* outCode)
	{
		if (utf16Text == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}

		std::string utf8Text;
		if (!utf16ToUtf8(utf16Text, utf8Text)) {
			return QR_API_INVALID_UTF16;
		}
		return encodeTextUtf8AllocInternal(utf8Text, outCode, nullptr);
	}

	QRApiErrorCode QR_EncodeTextSimple(
		const char* utf8Text,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		if (utf8Text == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}
		return encodeTextUtf8Internal(
			std::string(utf8Text),
			nullptr,
			outModules,
			outModulesBufferSize,
			outInfo
		);
	}

	QRApiErrorCode QR_EncodeText(
		const char* utf8Text,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		if (utf8Text == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}
		return encodeTextUtf8Internal(
			std::string(utf8Text),
			options,
			outModules,
			outModulesBufferSize,
			outInfo
		);
	}

	QRApiErrorCode QR_EncodeTextSimpleW(
		const wchar_t* utf16Text,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		if (utf16Text == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}

		std::string utf8Text;
		if (!utf16ToUtf8(utf16Text, utf8Text)) {
			return QR_API_INVALID_UTF16;
		}

		return encodeTextUtf8Internal(
			utf8Text,
			nullptr,
			outModules,
			outModulesBufferSize,
			outInfo
		);
	}

	QRApiErrorCode QR_EncodeTextW(
		const wchar_t* utf16Text,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		if (utf16Text == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}

		std::string utf8Text;
		if (!utf16ToUtf8(utf16Text, utf8Text)) {
			return QR_API_INVALID_UTF16;
		}

		return encodeTextUtf8Internal(
			utf8Text,
			options,
			outModules,
			outModulesBufferSize,
			outInfo
		);
	}

	QRApiErrorCode QR_EncodeBinary(
		const uint8_t* data,
		int dataSize,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo)
	{
		if (dataSize < 0) {
			return QR_API_INVALID_ARGUMENT;
		}
		if (dataSize > 0 && data == nullptr) {
			return QR_API_INVALID_ARGUMENT;
		}

		bool ecOk = true;
		const int ecRaw = (options == nullptr) ? 1 : options->ecLevel;
		const auto ec = toEcLevel(ecRaw, ecOk);
		if (!ecOk) {
			return QR_API_INVALID_ARGUMENT;
		}

		std::vector<uint8_t> payload;
		payload.reserve(static_cast<size_t>(dataSize));
		for (int i = 0; i < dataSize; ++i) {
			payload.push_back(data[i]);
		}
		qr::QREncoder encoder;
		const auto result = encoder.encodeBinary(payload, ec, toOptions(options));
		return writeResult(result, outModules, outModulesBufferSize, outInfo);
	}

} // extern "C"



