/**
 * @file QRVersion.h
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
#include <cstdint>
#include "../core/QRMatrix.h"
#include "../core/ECLevel.h"

namespace qr {

	/**
	 * @brief QR Code 版本描述类（Version 1 ~ 40）
	 *
	 * QRVersion 封装了与二维码“版本”相关的所有静态信息，包括：
	 *   - 模块矩阵尺寸
	 *   - Alignment Pattern 中心坐标
	 *   - 数据码字容量
	 *   - 纠错码字数量
	 *   - Block 结构
	 *
	 * 设计原则：
	 *   - 只做「查表 + 规则计算」
	 *   - 不涉及任何编码流程
	 *   - 不依赖 QRMatrix 的具体内容
	 *
	 * 使用位置：
	 *   - QREncoder：容量判断 / RS 参数
	 *   - QRFunctionPatterns：绘制 Alignment / Version Info
	 */
	class QRVersion {
	public:
		/**
		 * @brief 构造指定版本的 QRVersion
		 *
		 * @param version QR 版本号（1 ~ 40）
		 *
		 * 构造时会：
		 *   - 保存版本号
		 *   - 生成该版本的 Alignment Pattern 中心坐标表
		 *
		 * 注意：
		 *   - 不会检查数据是否超出容量
		 *   - 版本合法性应在外层控制
		 */
		explicit QRVersion(int version);

		/**
		 * @brief 获取版本号
		 */
		int version() const noexcept { return version_; }

		/**
		 * @brief 获取该版本二维码的矩阵尺寸
		 *
		 * 计算公式（ISO/IEC 18004）：
		 *   size = 21 + 4 * (version - 1)
		 *
		 * 示例：
		 *   - Version 1 → 21
		 *   - Version 2 → 25
		 */
		int size() const noexcept;

		/**
		 * @brief 获取 Alignment Pattern 的中心坐标列表
		 *
		 * 返回内容：
		 *   - 每个元素表示一个中心坐标（x 或 y）
		 *   - 实际绘制时需要做两两组合 (cx, cy)
		 *
		 * 注意：
		 *   - Version 1 该列表为空
		 *   - 需要避开 Finder Pattern 所在的三个角
		 */
		const std::vector<int>& alignmentCenters() const noexcept {
			return alignmentCenters_;
		}

		/**
		 * @brief 判断是否需要 Version Information
		 *
		 * 规则：
		 *   - Version >= 7 才需要写 Version Info（18 bit）
		 *
		 * Version Info 位置：
		 *   - 左下角
		 *   - 右上角
		 */
		bool hasVersionInfo() const noexcept {
			return version_ >= 7;
		}

		// ================= 数据容量相关 =================

		/**
		 * @brief 获取指定纠错等级下的数据码字总数
		 *
		 * @param level 纠错等级（L / M / Q / H）
		 *
		 * 含义：
		 *   - 只包含 Data Codewords
		 *   - 不包含 EC Codewords
		 *
		 * 使用位置：
		 *   - encodeDataBits：判断 padding 终止位置
		 */
		int totalDataCodewords(ECLevel level) const noexcept;

		/**
		 * @brief 获取每个 Block 中的纠错码字数量
		 *
		 * @param level 纠错等级
		 *
		 * 注意：
		 *   - 不同版本 / 等级可能不同
		 *   - RS 编码时使用
		 */
		int ecCodewordsPerBlock(ECLevel level) const noexcept;

		/**
		 * @brief 获取指定纠错等级下的 Block 数量
		 *
		 * @param level 纠错等级
		 *
		 * 说明：
		 *   - QR Code 允许多 Block 结构
		 */
		int numBlocks(ECLevel level) const noexcept;

	private:
		int version_; ///< 中文: QR 版本号（1 ~ 40）。 English: QR version number (1 to 40).

		/**
		 * @brief Alignment Pattern 中心坐标表
		 *
		 * 示例（Version 2）：
		 *   [6, 18]
		 *
		 * 实际绘制时：
		 *   - 对 centers 做两层循环
		 *   - 排除与 Finder 重叠的三处
		 */
		std::vector<int> alignmentCenters_; ///< 中文: 对齐图形中心坐标表。 English: Alignment pattern center coordinates.

		/**
		 * @brief 单版本单纠错等级的容量信息
		 *
		 * 对应 QR 标准中的 Table 7
		 */
		struct VersionInfo {
			int totalDataCodewords;    ///< 数据码字数量
			int ecCodewordsPerBlock;   ///< 每 Block 的 EC 码字数量
			int numBlocks;             ///< Block 数量
		};

		/**
		 * @brief QR 版本容量查表
		 *
		 * 索引方式：
		 *   VERSION_TABLE[version - 1][ecLevel]
		 *
		 * 维度：
		 *   - 40 个版本
		 *   - 4 种纠错等级（L, M, Q, H）
		 *
		 * 说明：
		 *   - 所有容量 / RS 参数均来自此表
		 *   - 不应在运行期动态生成
		 */
		static const VersionInfo VERSION_TABLE[40][4];
	};

} // namespace qr


