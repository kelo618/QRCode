/**
 * @file FormatInfo.h
 * @author kelo
 * @date 2026-03-28
 * @brief Legacy source kept for historical reference and comparison.
 *
 * 中文说明:
 * - 该文件属于 legacy 教学链路，仅用于历史追踪与实现对照。
 *
 * English:
 * - This file belongs to the legacy learning path and is kept only for
 *   historical tracking and implementation comparison.
 */
#pragma once

#include <cstdint>
#include "ECLevel.h"
#include "QRMatrix.h"

namespace qr {

	struct FormatInfo {
		static uint16_t encode(ECLevel ec, int maskId);
		static void reserve(QRMatrix& matrix);
		static void write(QRMatrix& matrix, uint16_t format);
	};

} // namespace qr

