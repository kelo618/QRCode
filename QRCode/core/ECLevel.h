/**
 * @file ECLevel.h
 * @author kelo
 * @date 2026-03-28
 * @brief QR code error correction level definitions.
 *
 * - 定义二维码编码流程使用的纠错等级枚举。
 * - 该头文件属于稳定公共接口，可直接暴露给上层模块或 DLL 封装层。
 *
 * - Defines the error correction level enum used by the QR encoding pipeline.
 * - This header is part of the stable public interface and can be exposed to
 *   upper layers or the DLL wrapper.
 */

#pragma once

#include <cstdint>

namespace qr {

	/**
	 * @brief 二维码纠错等级 / QR error correction level.
	 */
	enum class ECLevel : uint8_t {
		L = 0, ///< 低纠错，容量最大。 Low correction, highest capacity.
		M = 1, ///< 中纠错，默认推荐。 Medium correction, recommended default.
		Q = 2, ///< 较高纠错，适合更复杂场景。 Quartile correction for harsher conditions.
		H = 3  ///< 高纠错，容量最小但容错最高。 High correction with the strongest recovery.
	};

} // namespace qr
