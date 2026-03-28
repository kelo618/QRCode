/**
 * @file QRCodeDllApi.h
 * @author kelo
 * @date 2026-03-28
 * @brief C-compatible DLL export API for the QR encoder.
 *
 * - 定义供 DLL 导出的 C 风格接口。
 * - 主要面向 Qt、Win32、.NET 或其他外部调用方。
 *
 * - Defines the C-compatible export API for the QR encoder DLL.
 * - Intended for Qt, Win32, .NET, and other external consumers.
 */

#pragma once

#include <cstdint>

#if defined(_WIN32)
#if defined(QR_DLL_EXPORTS)
#define QR_API __declspec(dllexport)
#elif defined(QR_DLL_IMPORTS)
#define QR_API __declspec(dllimport)
#else
#define QR_API
#endif
#else
#define QR_API
#endif

extern "C" {

	/**
	 * @brief DLL 错误码 / DLL-facing error code.
	 */
	enum QRApiErrorCode : int {
		QR_API_OK = 0, ///< 成功。 Success.
		QR_API_INVALID_ARGUMENT = 1, ///< 参数非法。 Invalid argument.
		QR_API_DATA_TOO_LONG = 2, ///< 数据过长。 Payload is too large.
		QR_API_BUFFER_TOO_SMALL = 3, ///< 输出缓冲区不足。 Output buffer is too small.
		QR_API_INTERNAL_ERROR = 4, ///< 内部错误。 Internal error.
		QR_API_INVALID_UTF8 = 5, ///< 非法 UTF-8。 Invalid UTF-8 payload.
		QR_API_INVALID_UTF16 = 6 ///< 非法 UTF-16。 Invalid UTF-16 payload.
	};

	/**
	 * @brief 编码选项 / DLL encoding options.
	 */
	struct QRApiEncodeOptions {
		int minVersion; ///< 最小版本。 Minimum allowed QR version.
		int maxVersion; ///< 最大版本。 Maximum allowed QR version.
		int mask; ///< 固定掩码，`-1` 自动选择。 Fixed mask, `-1` means auto-select.
		int boostEcl; ///< 是否允许提升纠错等级。 Whether ECC boosting is allowed.
		int ecLevel; ///< 纠错等级，`0/1/2/3` 对应 `L/M/Q/H`。 ECC level, `0/1/2/3` mapping to `L/M/Q/H`.
		int validateUtf8; ///< 是否校验 UTF-8。 Whether UTF-8 validation is enabled.
		int autoUtf8Eci; ///< 是否自动写入 UTF-8 ECI。 Whether UTF-8 ECI is emitted automatically.
		int forceUtf8Eci; ///< 是否强制写入 UTF-8 ECI。 Whether UTF-8 ECI is always emitted.
		int enableAutoSegments; ///< 是否启用自动分段。 Whether automatic segmentation is enabled.
	};

	/**
	 * @brief 编码结果信息 / DLL result metadata.
	 */
	struct QRApiResultInfo {
		int matrixSize; ///< 模块矩阵边长。 Matrix side length.
		int requiredBufferSize; ///< 所需模块缓冲区大小。 Required module buffer size.
		int version; ///< 最终版本号。 Final QR version.
		int mask; ///< 最终掩码号。 Final mask id.
		int effectiveEcLevel; ///< 实际纠错等级。 Effective ECC level.
		int usedUtf8Eci; ///< 是否写入 UTF-8 ECI。 Whether UTF-8 ECI was emitted.
		int segmentCount; ///< 最终段数量。 Final segment count.
	};

	/**
	 * @brief 由 DLL 分配的二维码对象 / QR object allocated by the DLL.
	 */
	struct QRApiGeneratedCode {
		uint8_t* modules; ///< 模块矩阵缓冲区。 Row-major module buffer.
		int modulesLength; ///< 缓冲区元素数量。 Number of buffer elements.
		QRApiResultInfo info; ///< 结果元信息。 Result metadata.
	};

	/**
	 * @brief 获取错误码对应的只读消息 / Get a read-only message for an error code.
	 */
	QR_API const char* QR_GetErrorMessage(QRApiErrorCode code);

	/**
	 * @brief 获取默认编码选项 / Fill the option structure with recommended defaults.
	 */
	QR_API void QR_GetDefaultEncodeOptions(QRApiEncodeOptions* outOptions);

	/**
	 * @brief 释放 DLL 分配的二维码对象 / Release a QR object allocated by the DLL.
	 */
	QR_API void QR_FreeGeneratedCode(QRApiGeneratedCode* inOutCode);

	/**
	 * @brief 极简 UTF-8 文本接口（自动分配） / Minimal UTF-8 text API with DLL-managed allocation.
	 */
	QR_API QRApiErrorCode QR_EncodeTextSimpleAlloc(
		const char* utf8Text,
		QRApiGeneratedCode* outCode
	);

	/**
	 * @brief 极简 UTF-16 文本接口（自动分配） / Minimal UTF-16 text API with DLL-managed allocation.
	 */
	QR_API QRApiErrorCode QR_EncodeTextSimpleAllocW(
		const wchar_t* utf16Text,
		QRApiGeneratedCode* outCode
	);

	/**
	 * @brief 极简 UTF-8 文本接口（调用方提供缓冲区） / Minimal UTF-8 text API with caller-provided buffer.
	 */
	QR_API QRApiErrorCode QR_EncodeTextSimple(
		const char* utf8Text,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo
	);

	/**
	 * @brief 极简 UTF-16 文本接口（调用方提供缓冲区） / Minimal UTF-16 text API with caller-provided buffer.
	 */
	QR_API QRApiErrorCode QR_EncodeTextSimpleW(
		const wchar_t* utf16Text,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo
	);

	/**
	 * @brief 高级 UTF-8 文本接口 / Advanced UTF-8 text API with explicit options.
	 */
	QR_API QRApiErrorCode QR_EncodeText(
		const char* utf8Text,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo
	);

	/**
	 * @brief 高级 UTF-16 文本接口 / Advanced UTF-16 text API with explicit options.
	 */
	QR_API QRApiErrorCode QR_EncodeTextW(
		const wchar_t* utf16Text,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo
	);

	/**
	 * @brief 二进制编码接口 / Binary payload encoding API.
	 */
	QR_API QRApiErrorCode QR_EncodeBinary(
		const uint8_t* data,
		int dataSize,
		const QRApiEncodeOptions* options,
		uint8_t* outModules,
		int outModulesBufferSize,
		QRApiResultInfo* outInfo
	);

} // extern "C"
