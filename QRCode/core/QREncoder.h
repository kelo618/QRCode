#pragma once
#include <string>

#include "../core/QRMatrix.h"
#include "../core/QRVersion.h"
#include "../mask/MaskSet.h"
#include "../core/FormatInfo.h"
#include "../core/QRDataPath.h"
#include "../core/QRBitBuffer.h"
#include "../core/QRFunctionPatterns.h"
#include "../ec/ReedSolomon.h"
#include "../mask/Penalty.h"

namespace qr {

	/**
	 * @brief QR Code 编码器（高层调度类）
	 *
	 * QREncoder 是整个二维码生成流程的“总控”：
	 *   - 决定使用哪个版本（当前阶段可固定或策略选择）
	 *   - 调用各子模块完成数据编码、纠错、填充、mask、format 信息
	 *   - 对外只暴露 encode 接口，隐藏所有实现细节
	 *
	 * 设计原则：
	 *   - 不直接操作像素渲染
	 *   - 不包含 UI / OpenCV 等逻辑
	 *   - 只负责「协议层」二维码矩阵的构建
	 *
	 * 最终产物：
	 *   - 返回一个已经完成：
	 *       * Function Pattern
	 *       * Data + EC 填充
	 *       * Mask 应用
	 *       * Format Information 写入
	 *     的 QRMatrix
	 */
	class QREncoder {
	public:
		/**
		 * @brief 默认构造函数
		 *
		 * 当前 QREncoder 不持有版本、数据等状态，
		 * 仅作为流程调度器使用，因此：
		 *   - 使用默认构造函数即可
		 *   - 可安全复用同一个实例多次调用 encode
		 */
		QREncoder() = default;

		/**
		 * @brief 编码字符串为 QR Code 矩阵（主入口）
		 *
		 * 完整执行以下流程：
		 *   1. 选择 QRVersion（当前实现可固定为 Version 2）
		 *   2. 创建 QRMatrix 并清空
		 *   3. 绘制所有 Function Patterns
		 *      - Finder + Separator
		 *      - Timing Pattern
		 *      - Alignment Pattern
		 *      - Format 信息占位
		 *   4. 将输入字符串按 Byte 模式编码为 bit 流
		 *   5. 进行 Reed-Solomon 纠错编码
		 *   6. 生成 Data Path 并填充 Data + EC bits
		 *   7. 尝试 8 种 Mask，计算 Penalty，选择最优 Mask
		 *   8. 应用最佳 Mask
		 *   9. 写入 Format Information（ECLevel + MaskId）
		 *
		 * @param text    输入字符串（Byte 模式）
		 * @param ecLevel 纠错级别（L / M / Q / H）
		 * @return        完整编码后的 QRMatrix
		 */
		QRMatrix encode(
			const std::string& text,
			ECLevel ecLevel
		);

		/*
		 * @brief 直接输入字节流进行编码（预留接口）
		 *
		 * 设计说明：
		 *   - 未来可支持 Structured Append / ECI / Binary 模式
		 *   - 当前阶段暂不启用
		 */
		 // QRMatrix encode(const std::vector<uint8_t>& data);

	private:
		// ================= 内部子步骤 =================

		/**
		 * @brief 将输入字符串编码为数据 bit 流（含 RS 纠错）
		 *
		 * 功能说明：
		 *   - 使用 Byte 模式：
		 *       * Mode Indicator (0100)
		 *       * Character Count Indicator
		 *       * Data bytes
		 *   - 根据 QRVersion + ECLevel：
		 *       * 计算最大数据容量
		 *       * 添加 Terminator
		 *       * Pad 到字节边界
		 *       * 填充 0xEC / 0x11
		 *   - 调用 ReedSolomon 生成 EC Codewords
		 *   - 按规范顺序合并 Data + EC
		 *
		 * 注意：
		 *   - 此函数只负责 bit 流构造
		 *   - 不关心矩阵坐标、不应用 mask
		 *
		 * @param text    输入字符串
		 * @param version 当前 QRVersion
		 * @param ecLevel 纠错级别
		 * @return        完整的数据 bit 流（Data + EC）
		 */
		QRBitBuffer encodeDataBits(
			const std::string& text,
			const QRVersion& version,
			ECLevel ecLevel
		);

		/**
		 * @brief 选择 Penalty 最小的 Mask
		 *
		 * 算法流程：
		 *   - 以 base 矩阵（仅 Function Pattern）为基础
		 *   - 对 8 种 Mask：
		 *       1. 拷贝 base
		 *       2. 填充数据 bits
		 *       3. 应用 Mask
		 *       4. 计算 Penalty
		 *   - 返回 penalty 最小的 maskId
		 *
		 * 注意：
		 *   - 不写 Format Information（否则会影响 penalty）
		 *   - base 必须不包含任何 Data bit
		 *
		 * @param base 已绘制 Function Pattern 的基础矩阵
		 * @param bits 完整数据 bit 流
		 * @return     最优 maskId（0 ~ 7）
		 */
		int selectBestMask(
			const QRMatrix& base,
			const QRBitBuffer& bits
		);

	private:
		/**
		 * @brief Mask 集合对象
		 *
		 * 说明：
		 *   - 负责管理 8 种 Mask Pattern
		 *   - apply(maskId, matrix) 为非静态成员函数
		 *   - QREncoder 持有一个实例即可
		 */
		MaskSet maskSet;
	};

} // namespace qr
