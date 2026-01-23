#pragma once

#include <vector>
#include <cstdint>
#include <cassert>

namespace qr {

	/**
	 * @brief 模块角色标记
	 *
	 * 用于区分二维码矩阵中：
	 *   - Data     : 数据 / 纠错码模块（会参与 Mask）
	 *   - Function : 功能模块（Finder / Timing / Alignment / Format 等）
	 *
	 * 设计目的：
	 *   - Data 与 Function 在填充、Mask、Penalty 计算时有完全不同的规则
	 *   - 明确区分角色可以避免 Data 覆盖功能区
	 */
	enum class ModuleRole : uint8_t {
		Data = 0,     ///< 数据模块（包含 Data + EC）
		Function = 1  ///< 功能模块（不参与 Mask）
	};

	/**
	 * @brief QR Code 模块矩阵（核心数据结构）
	 *
	 * QRMatrix 表示一个 size × size 的二维码模块矩阵，
	 * 是整个编码流程中最核心的结构。
	 *
	 * 设计特点：
	 *   - value 与 role 分离存储（SoA）
	 *   - 连续内存，cache-friendly
	 *   - 所有坐标统一使用 (x, y)，左上角为 (0, 0)
	 *
	 * 职责范围：
	 *   - 存储模块值（黑 / 白）
	 *   - 标记模块角色（Data / Function）
	 *   - 绘制所有 Function Pattern
	 *
	 * 不负责：
	 *   - Mask 逻辑
	 *   - Penalty 计算
	 *   - 渲染（OpenCV / UI）
	 */
	class QRMatrix {
	public:
		/**
		 * @brief 构造指定尺寸的 QRMatrix
		 *
		 * @param size 矩阵边长（例如 Version 2 为 25）
		 *
		 * 初始化状态：
		 *   - 所有模块 value = 0（白）
		 *   - 所有模块 role  = Data
		 *
		 * 注意：
		 *   - Function Pattern 必须显式绘制并设置 role
		 */
		explicit QRMatrix(int size);

		/**
		 * @brief 返回矩阵尺寸
		 *
		 * @return 边长（size × size）
		 */
		[[nodiscard]] int size() const noexcept { return m_size; }

		// ================= value 访问 =================

		/**
		 * @brief 获取指定坐标的模块值
		 *
		 * @param x 列索引（0-based）
		 * @param y 行索引（0-based）
		 * @return  0 = white, 1 = black
		 */
		uint8_t get(int x, int y) const noexcept;

		/**
		 * @brief 设置指定坐标的模块值
		 *
		 * 注意：
		 *   - 不会自动修改 role
		 *   - Function Pattern 绘制时需显式 setRole
		 *
		 * @param x     列索引
		 * @param y     行索引
		 * @param value 0 = white, 1 = black
		 */
		void set(int x, int y, uint8_t value) noexcept;

		// ================= role 访问 =================

		/**
		 * @brief 获取指定坐标的模块角色
		 *
		 * @param x 列索引
		 * @param y 行索引
		 * @return  ModuleRole
		 */
		ModuleRole role(int x, int y) const noexcept;

		/**
		 * @brief 设置指定坐标的模块角色
		 *
		 * 典型使用场景：
		 *   - 绘制 Finder / Timing / Alignment
		 *   - 预留 Format Information 区域
		 *
		 * @param x    列索引
		 * @param y    行索引
		 * @param role 模块角色
		 */
		void setRole(int x, int y, ModuleRole role) noexcept;

		// ================= 组合判断 =================

		/**
		 * @brief 判断模块是否为数据模块
		 *
		 * @return true  : Data
		 * @return false : Function
		 */
		bool isData(int x, int y) const noexcept;

		/**
		 * @brief 判断模块是否为功能模块
		 *
		 * @return true  : Function
		 * @return false : Data
		 */
		bool isFunction(int x, int y) const noexcept;

		// ================= 原始访问 =================

		/**
		 * @brief 直接访问模块值数组（只读）
		 *
		 * 主要用于：
		 *   - Renderer（OpenCV / GUI）
		 *   - Debug Dump
		 */
		const std::vector<uint8_t>& values() const noexcept { return m_values; }

		/**
		 * @brief 直接访问模块角色数组（只读）
		 *
		 * 可用于调试 Function / Data 分布
		 */
		const std::vector<uint8_t>& roles() const noexcept { return m_roles; }

		// ================= 调试 / 初始化 =================

		/**
		 * @brief 清空矩阵
		 *
		 * 行为：
		 *   - 所有 value 设为指定值（默认白）
		 *   - 所有 role  重置为 Data
		 *
		 * 通常用于：
		 *   - encode 开始前
		 *   - 测试 / 调试
		 */
		void clear(uint8_t value = 0) noexcept;

		// ================= Function Pattern 绘制 =================

		/**
		 * @brief 绘制 Finder Pattern（7×7）
		 *
		 * 注意：
		 *   - 只绘制 Finder 本体
		 *   - 不包含 Separator
		 *
		 * @param originX 左上角 x
		 * @param originY 左上角 y
		 */
		void drawFinder(int originX, int originY);

		/**
		 * @brief 绘制 Finder Separator（1 模块宽白边）
		 *
		 * 会自动处理越界情况。
		 *
		 * @param ox Finder 左上角 x
		 * @param oy Finder 左上角 y
		 */
		void drawSeparator(int ox, int oy);

		/**
		 * @brief 绘制 Timing Patterns
		 *
		 * 包括：
		 *   - 水平 timing（y = 6）
		 *   - 垂直 timing（x = 6）
		 *
		 * 自动避让已标记为 Function 的模块
		 */
		void drawTimingPatterns();

		/**
		 * @brief 绘制 Alignment Pattern（5×5）
		 *
		 * 注意：
		 *   - 必须避开 Finder / Timing
		 *   - 通常由 QRVersion 提供中心坐标
		 *
		 * @param cx 中心 x
		 * @param cy 中心 y
		 */
		void drawAlignment(int cx, int cy);

	private:
		/**
		 * @brief 将二维坐标映射为一维索引
		 *
		 * 存储布局：
		 *   - Row-major
		 *   - index = y * size + x
		 */
		inline int index(int x, int y) const noexcept {
			return y * m_size + x;
		}

	private:
		int m_size; ///< 矩阵边长

		/**
		 * @brief 模块值数组
		 *
		 * 大小：size * size
		 * 含义：
		 *   - 0 = white
		 *   - 1 = black
		 */
		std::vector<uint8_t> m_values;

		/**
		 * @brief 模块角色数组
		 *
		 * 与 m_values 一一对应
		 */
		std::vector<uint8_t> m_roles;
	};

} // namespace qr
