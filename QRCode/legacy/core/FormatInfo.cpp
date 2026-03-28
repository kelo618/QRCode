/**
 * @file FormatInfo.cpp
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
#include "../core/FormatInfo.h"

namespace qr {

	// ------------------------------------------------------------------
	// QR Code Format Information 相关常量
	// ------------------------------------------------------------------

	/**
	 * @brief Format Info 的 BCH 生成多项式（去掉最高位）
	 *
	 * 标准多项式：
	 *   G(x) = x^10 + x^8 + x^5 + x^4 + x^2 + x + 1
	 *
	 * 二进制表示（11 位）：
	 *   10100110111
	 *
	 * 在实现中：
	 *  - data 先左移 10 位
	 *  - 用该多项式做模 2 除法
	 */
	static constexpr uint16_t FORMAT_POLY = 0x537;   // 10100110111

	/**
	 * @brief Format Info 的固定掩码
	 *
	 * QR 标准要求：
	 *  - BCH 编码后的 15 位结果
	 *  - 必须再与该掩码异或
	 *
	 * 二进制：
	 *   101010000010010
	 */
	static constexpr uint16_t FORMAT_MASK = 0x5412;

	// ------------------------------------------------------------------
	// BCH 编码（用于 Format Info）
	// ------------------------------------------------------------------

	/**
	 * @brief 对 5 位 Format Info 数据做 BCH(15,5) 编码
	 *
	 * @param data 原始 5 位数据（ECLevel + maskId）
	 * @return 10 位 BCH 校验码（低 10 位有效）
	 *
	 * 实现说明：
	 *  - 输入 data << 10，预留校验位空间
	 *  - 从最高位（bit14）向下做模 2 除法
	 *  - 最终 data 的低 10 位即为校验码
	 */
	static uint16_t bchEncode(uint16_t data)
	{
		// 为 BCH 校验位腾出 10 位空间
		data <<= 10;

		// 从 bit14 到 bit10 执行多项式除法
		for (int i = 14; i >= 10; --i) {
			// 如果当前位为 1，说明需要“消掉”这一项
			if (data & (1 << i)) {
				// 多项式左移到对应位后做 XOR（模 2 减法）
				data ^= FORMAT_POLY << (i - 10);
			}
		}

		// 返回值中，低 10 位是 BCH 校验结果
		return data;
	}

	// ------------------------------------------------------------------
	// FormatInfo::encode
	// ------------------------------------------------------------------

	/**
	 * @brief 生成完整的 15 位 Format Information
	 *
	 * 格式：
	 *   [ ECLevel(2) | MaskId(3) | BCH(10) ] ^ FORMAT_MASK
	 */
	uint16_t FormatInfo::encode(ECLevel ec, int maskId)
	{
		uint16_t ecBits = 0;

		// ECLevel 映射（注意：顺序与 enum 无关，必须严格按标准）
		switch (ec) {
		case ECLevel::L: ecBits = 0b01; break;
		case ECLevel::M: ecBits = 0b00; break;
		case ECLevel::Q: ecBits = 0b11; break;
		case ECLevel::H: ecBits = 0b10; break;
		}

		// 拼出 5 位原始数据：EC(2) + Mask(3)
		uint16_t data = (ecBits << 3) | (maskId & 0x07);

		// 计算 BCH 校验码
		uint16_t bch = bchEncode(data);

		// 拼成 15 位 Format Info
		uint16_t format = ((data << 10) | bch);

		// 与固定掩码异或（防止全 0 / 全 1）
		format ^= FORMAT_MASK;

		return format;
	}

	// ------------------------------------------------------------------
	// FormatInfo::reserve
	// ------------------------------------------------------------------

	/**
	 * @brief 预留 Format Info 所占用的模块位置
	 *
	 * 作用：
	 *  - 标记为 Function 模块
	 *  - 防止 Data / Mask / Penalty 逻辑误操作
	 *
	 * 注意：
	 *  - 此阶段不写 bit 值
	 *  - 只做 role 标注
	 */
	void FormatInfo::reserve(QRMatrix& m)
	{
		const int n = m.size();

		/**
		 * 左上 Finder 附近的 15 个 Format Info 模块
		 *
		 * 顺序即 bit0 ~ bit14 的写入顺序
		 */
		static const int pos1[15][2] = {
			{8,0},{8,1},{8,2},{8,3},{8,4},{8,5},
			{8,7},{8,8},{7,8},{5,8},{4,8},{3,8},{2,8},{1,8},{0,8}
		};

		/**
		 * 右上 + 左下的镜像位置
		 */
		static const int pos2[15][2] = {
			{n - 1,8},{n - 2,8},{n - 3,8},{n - 4,8},{n - 5,8},{n - 6,8},{n - 7,8},
			{8,n - 8},{8,n - 7},{8,n - 6},{8,n - 5},{8,n - 4},{8,n - 3},{8,n - 2},{8,n - 1}
		};

		for (int i = 0; i < 15; ++i) {
			m.setRole(pos1[i][0], pos1[i][1], ModuleRole::Function);
			m.setRole(pos2[i][0], pos2[i][1], ModuleRole::Function);
		}
	}

	// ------------------------------------------------------------------
	// FormatInfo::write
	// ------------------------------------------------------------------

	/**
	 * @brief 将 15 位 Format Info 实际写入矩阵
	 *
	 * 注意：
	 *  - bit 顺序：低位先写（bit0 → pos[0]）
	 *  - 写入后再次标记为 Function（双保险）
	 */
	void FormatInfo::write(QRMatrix& m, uint16_t format)
	{
		const int n = m.size();

		static const int pos1[15][2] = {
			{8,0},{8,1},{8,2},{8,3},{8,4},{8,5},
			{8,7},{8,8},{7,8},{5,8},{4,8},{3,8},{2,8},{1,8},{0,8}
		};

		static const int pos2[15][2] = {
			{n - 1,8},{n - 2,8},{n - 3,8},{n - 4,8},{n - 5,8},{n - 6,8},{n - 7,8},
			{8,n - 8},{8,n - 7},{8,n - 6},{8,n - 5},{8,n - 4},{8,n - 3},{8,n - 2},{8,n - 1}
		};

		for (int i = 0; i < 15; ++i) {
			// 提取第 i 位（0 / 1）
			uint8_t bit = (format >> i) & 1;

			// 左上区域
			m.set(pos1[i][0], pos1[i][1], bit);
			m.setRole(pos1[i][0], pos1[i][1], ModuleRole::Function);

			// 镜像区域
			m.set(pos2[i][0], pos2[i][1], bit);
			m.setRole(pos2[i][0], pos2[i][1], ModuleRole::Function);
		}
	}

} // namespace qr

