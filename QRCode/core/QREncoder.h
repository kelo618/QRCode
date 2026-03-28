/**
 * @file QREncoder.h
 * @author kelo
 * @date 2026-03-28
 * @brief Public QR encoder interfaces and result models.
 *
 * - 定义二维码编码器的公共接口、错误码、选项与结果对象。
 * - 面向库使用者、DLL 封装层与上层 UI 调用。
 *
 * - Defines the public QR encoder API, error codes, option models, and result objects.
 * - Intended for library consumers, DLL wrappers, and upper-layer UI integration.
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ECLevel.h"
#include "QRMatrix.h"

namespace qr {

	/**
	 * @brief 编码错误码 / QR encoding error code.
	 */
	enum class QRErrorCode : uint8_t {
		Ok = 0,           ///< 编码成功。 Encoding completed successfully.
		InvalidArgument,  ///< 参数非法。 One or more arguments are invalid.
		InvalidUtf8,      ///< 输入不是合法 UTF-8。 The input is not valid UTF-8.
		InvalidUtf16,     ///< 输入不是合法 UTF-16。 The input is not valid UTF-16.
		DataTooLong,      ///< 数据超过当前版本范围容量。 Payload exceeds the selected version range.
		InternalError     ///< 内部实现异常。 Unexpected internal failure.
	};

	/**
	 * @brief 编码选项 / Encoding options.
	 */
	struct QREncodeOptions {
		int minVersion = 1; ///< 最小版本。 Minimum allowed QR version.
		int maxVersion = 40; ///< 最大版本。 Maximum allowed QR version.
		int mask = -1; ///< 指定掩码，`-1` 表示自动选择。 Fixed mask, `-1` means auto-select.
		bool boostEcl = true; ///< 若容量允许则提升纠错等级。 Upgrade ECC when capacity allows.
		bool validateUtf8 = true; ///< 文本输入前执行 UTF-8 校验。 Validate UTF-8 before encoding text.
		bool autoUtf8Eci = true; ///< 检测到非 ASCII 时自动写入 UTF-8 ECI。 Auto-write UTF-8 ECI when non-ASCII is detected.
		bool forceUtf8Eci = false; ///< 强制写入 UTF-8 ECI。 Always emit UTF-8 ECI.
		bool enableAutoSegments = true; ///< 启用 Numeric/Alphanumeric/Byte 自动分段。 Enable Numeric/Alphanumeric/Byte auto segmentation.
	};

	/**
	 * @brief 编码元数据 / Encoding metadata.
	 */
	struct QREncodeMetadata {
		int version = 0; ///< 最终使用的二维码版本。 Final QR version.
		int mask = -1; ///< 最终使用的掩码编号。 Final mask identifier.
		ECLevel effectiveEcLevel = ECLevel::M; ///< 最终实际纠错等级。 Effective ECC level after optional boosting.
		bool usedUtf8Eci = false; ///< 是否写入 UTF-8 ECI。 Whether UTF-8 ECI was emitted.
		int segmentCount = 0; ///< 最终段数量。 Number of final segments in the payload stream.
	};

	/**
	 * @brief 编码结果 / Encoding result object.
	 */
	struct QREncodeResult {
		QRErrorCode code = QRErrorCode::Ok; ///< 返回码。 Result code.
		std::string message; ///< 诊断信息。 Diagnostic message.
		QREncodeMetadata metadata; ///< 编码元数据。 Metadata describing the final encoding.
		std::optional<QRMatrix> matrix; ///< 成功时返回二维码矩阵。 Encoded QR matrix when successful.

		/**
		 * @brief 判断结果是否成功 / Check whether encoding succeeded.
		 */
		[[nodiscard]] bool ok() const noexcept {
			return code == QRErrorCode::Ok && matrix.has_value();
		}
	};

	/**
	 * @brief 文本批量输入项 / Text batch input item.
	 */
	struct QRTextBatchItem {
		std::string textUtf8; ///< UTF-8 文本。 UTF-8 text payload.
		std::string text; ///< 兼容旧接口的别名字段。 Backward-compatible alias field.
		ECLevel ecLevel = ECLevel::M; ///< 目标纠错等级。 Requested ECC level.
		QREncodeOptions options{}; ///< 单项编码选项。 Per-item encoding options.
	};

	/**
	 * @brief 二进制批量输入项 / Binary batch input item.
	 */
	struct QRBinaryBatchItem {
		std::vector<uint8_t> data; ///< 原始二进制数据。 Raw binary payload.
		ECLevel ecLevel = ECLevel::M; ///< 目标纠错等级。 Requested ECC level.
		QREncodeOptions options{}; ///< 单项编码选项。 Per-item encoding options.
	};

	/**
	 * @brief 二维码编码器 / QR code encoder.
	 */
	class QREncoder {
	public:
		QREncoder() = default;

		/**
		 * @brief 获取默认文本编码选项 / Get the recommended default text options.
		 */
		static QREncodeOptions defaultTextOptions() noexcept;

		/**
		 * @brief 获取默认文本纠错等级 / Get the recommended default ECC level for text.
		 */
		static ECLevel defaultTextEcLevel() noexcept;

		/**
		 * @brief 极简文本入口 / Minimal text entry point.
		 *
		 * 中文:
		 * - 只需要传入 UTF-8 文本。
		 * - 其余版本、掩码、ECI、自动分段等策略由库使用默认配置。
		 *

		 * - Only requires a UTF-8 text payload.
		 * - Version selection, masking, ECI, and segmentation follow library defaults.
		 */
		QREncodeResult encodeTextUtf8Simple(const std::string& textUtf8) const noexcept;

		/**
		 * @brief 极简文本入口别名 / Minimal text alias.
		 */
		QREncodeResult encodeTextSimple(const std::string& text) const noexcept {
			return encodeTextUtf8Simple(text);
		}

		/**
		 * @brief 编码 UTF-8 文本 / Encode UTF-8 text with explicit options.
		 */
		QREncodeResult encodeTextUtf8(
			const std::string& textUtf8,
			ECLevel ecLevel,
			const QREncodeOptions& options = {}
		) const noexcept;

		/**
		 * @brief 编码文本别名 / Alias for text encoding.
		 */
		QREncodeResult encodeText(
			const std::string& text,
			ECLevel ecLevel,
			const QREncodeOptions& options = {}
		) const noexcept {
			return encodeTextUtf8(text, ecLevel, options);
		}

		/**
		 * @brief 编码二进制数据 / Encode a binary payload.
		 */
		QREncodeResult encodeBinary(
			const std::vector<uint8_t>& data,
			ECLevel ecLevel,
			const QREncodeOptions& options = {}
		) const noexcept;

		/**
		 * @brief 批量编码 UTF-8 文本 / Batch encode UTF-8 text items.
		 */
		std::vector<QREncodeResult> encodeTextUtf8Batch(
			const std::vector<QRTextBatchItem>& items
		) const noexcept;

		/**
		 * @brief 批量文本别名 / Alias for text batch encoding.
		 */
		std::vector<QREncodeResult> encodeTextBatch(
			const std::vector<QRTextBatchItem>& items
		) const noexcept {
			return encodeTextUtf8Batch(items);
		}

		/**
		 * @brief 批量编码二进制数据 / Batch encode binary items.
		 */
		std::vector<QREncodeResult> encodeBinaryBatch(
			const std::vector<QRBinaryBatchItem>& items
		) const noexcept;
	};

} // namespace qr
