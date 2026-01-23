#pragma once
#include <cstdint>
#include "QRMatrix.h"

namespace qr {

	/**
	 * @brief QR Code 纠错等级（Error Correction Level）
	 *
	 * 对应 ISO/IEC 18004 标准中的四种纠错能力。
	 * 纠错等级越高，可恢复的损坏比例越大，但可用数据容量越小。
	 *
	 * 映射关系（2 bit）：
	 *   L : 01  （约 7%）
	 *   M : 00  （约 15%）
	 *   Q : 11  （约 25%）
	 *   H : 10  （约 30%）
	 *
	 * ⚠ 注意：
	 * 枚举值本身不等同于最终格式信息的 bit 编码，
	 * encode() 内部必须进行标准规定的映射。
	 */
	enum class ECLevel : uint8_t {
		L = 0,   ///< Level L：最低纠错能力，最高数据容量
		M = 1,   ///< Level M：中等纠错能力（最常用）
		Q = 2,   ///< Level Q：较高纠错能力
		H = 3    ///< Level H：最高纠错能力，最低数据容量
	};

	/**
	 * @brief QR Code 格式信息（Format Information）相关工具
	 *
	 * 格式信息是一个 15 bit 的 BCH 编码序列，用于描述：
	 *   - 纠错等级（ECLevel）
	 *   - 掩码编号（Mask Pattern, 0~7）
	 *
	 * 它被固定写入到 QR 矩阵中的两个区域（冗余写入）：
	 *   1. 左上角 Finder 周围
	 *   2. 右上 / 左下对应位置
	 *
	 * 本结构体遵循三步式设计：
	 *   1. encode()  —— 生成 15 bit 格式信息
	 *   2. reserve() —— 在矩阵中预先标记格式信息所占用的模块（Function）
	 *   3. write()   —— 将 15 bit 写入矩阵
	 *
	 * 这样可以：
	 *   - 避免数据填充阶段覆盖格式信息
	 *   - 保证 Mask 仅作用于 Data 模块
	 */
	struct FormatInfo {

		/**
		 * @brief 根据纠错等级和掩码编号生成 15 bit 格式信息
		 *
		 * 生成流程（ISO/IEC 18004）：
		 *   1. 将 ECLevel + maskId 组合成 5 bit 原始信息
		 *   2. 使用 BCH(15,5) 生成 10 bit 校验码
		 *   3. 拼接得到 15 bit 序列
		 *   4. 与固定掩码 0x5412 进行异或（防止大面积低频模式）
		 *
		 * @param ec      纠错等级（L/M/Q/H）
		 * @param maskId  掩码编号，范围 [0, 7]
		 * @return        15 bit 格式信息（低 15 位有效）
		 */
		static uint16_t encode(ECLevel ec, int maskId);

		/**
		 * @brief 在 QRMatrix 中预先标记格式信息所占用的模块位置
		 *
		 * 本函数只做一件事：
		 *   - 将所有“格式信息模块”的 role 设置为 ModuleRole::Function
		 *
		 * ⚠ 不写入 value（黑/白），原因：
		 *   - 防止在数据填充阶段被误认为 Data
		 *   - 避免与 write() 或 Mask 阶段产生覆盖冲突
		 *
		 * 调用时机：
		 *   - 在 drawFinder / drawTiming 之后
		 *   - 在数据填充（DataPath + fillDataBits）之前
		 *
		 * @param matrix  QR 矩阵对象
		 */
		static void reserve(QRMatrix& matrix);

		/**
		 * @brief 将 15 bit 格式信息写入 QRMatrix
		 *
		 * 写入规则：
		 *   - 仅写入 role == Function 的格式信息模块
		 *   - 严格按照标准规定的 bit 顺序和坐标位置
		 *   - 格式信息在矩阵中会被写入两次（冗余）
		 *
		 * ⚠ 注意：
		 *   - 本函数应在 Mask 应用之后调用
		 *   - 格式信息本身不参与 Mask 运算
		 *
		 * @param matrix  QR 矩阵对象
		 * @param format  encode() 生成的 15 bit 格式信息
		 */
		static void write(QRMatrix& matrix, uint16_t format);
	};

} // namespace qr
