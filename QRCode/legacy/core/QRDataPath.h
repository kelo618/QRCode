/**
 * @file QRDataPath.h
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
#include <vector>
#include <utility>
#include "../core/QRMatrix.h"

namespace qr {

	/**
	 * @brief 生成 QR Code 的数据模块填充路径（Data Path）
	 *
	 * 按照 QR Code 规范，从右下角开始，以「两列一组」的方式，
	 * 进行上下交替的锯齿形扫描，生成所有可写入“数据模块”的坐标序列。
	 *
	 * 关键规则：
	 *   - 从最右侧列开始，向左每次移动 2 列
	 *   - 垂直方向：一列向上、一列向下交替
	 *   - 跳过所有非 Data 模块：
	 *       * Finder Pattern
	 *       * Separator
	 *       * Timing Pattern
	 *       * Alignment Pattern
	 *       * Format / Version 信息区
	 *   - x == 6 的整列需要跳过（Vertical Timing Pattern）
	 *
	 * 该函数只负责“路径生成”，不关心 bit 内容。
	 *
	 * @param matrix 已完成 Function Pattern 预标记的 QRMatrix
	 * @return       按填充顺序排列的 (x, y) 坐标列表
	 */
	std::vector<std::pair<int, int>> generateDataPath(const QRMatrix& matrix);

	/**
	 * @brief 将 bit 流按 Data Path 顺序写入 QRMatrix
	 *
	 * 功能说明：
	 *   - 按 path 中的坐标顺序，将 bits 写入矩阵
	 *   - bits[i] → path[i]
	 *   - 仅写入 Data 模块，不覆盖 Function 模块
	 *
	 * 注意事项：
	 *   - 写入数量取 path.size() 与 bits.size() 的最小值
	 *   - role 会被明确标记为 ModuleRole::Data
	 *   - 不进行 mask 操作（mask 在后续阶段统一处理）
	 *
	 * @param matrix 目标 QRMatrix
	 * @param path   由 generateDataPath 生成的数据路径
	 * @param bits   bit 流（0 / 1）
	 */
	void fillDataBits(
		QRMatrix& matrix,
		const std::vector<std::pair<int, int>>& path,
		const std::vector<uint8_t>& bits
	);

	/**
	 * @brief 调试输出 Data Path 坐标顺序
	 *
	 * 用于验证：
	 *   - 扫描顺序是否符合规范
	 *   - 是否正确跳过 Function 模块
	 *   - 路径数量是否与 data module count 一致
	 *
	 * 建议仅在 Debug / Test 场景使用。
	 *
	 * @param path 数据路径坐标列表
	 */
	void debugPrintPath(const std::vector<std::pair<int, int>>& path);

} // namespace qr

