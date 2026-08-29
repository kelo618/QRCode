/************************************************************
 * File: QREncoder.h
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   定义二维码生成器唯一的公开入口，把文本编码、图片色自适应渲染、PNG 生成和可选文件保存收敛为一次调用。
 *   调用方只需包含本文件；纠错等级、模块尺寸、协议版本、静区边距、背景 PNG 与输出路径均通过轻量选项覆盖。
 *   结果对象同时返回 PNG 内存字节和实际协议版本，不向外暴露矩阵、分段、掩码或渲染器内部类型。
 ************************************************************/

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace qr {

	/** @brief 描述生成接口采用的二维码纠错强度；Automatic 会按普通码或图片码自动选择可靠默认值。 */
	enum class QRErrorCorrection : uint8_t {
		Automatic = 0, ///< 普通二维码使用中等级，设置背景图片时自动使用最高等级。
		Low = 1, ///< 使用 L 级纠错，容量最大但遮挡恢复能力最低。
		Medium = 2, ///< 使用 M 级纠错，适合清晰普通二维码。
		Quartile = 3, ///< 使用 Q 级纠错，适合较复杂载荷或轻微遮挡。
		High = 4 ///< 使用 H 级纠错，适合图片背景等视觉融合场景。
	};

	/**
	 * @brief 保存一次二维码生成请求允许覆盖的少量参数，未修改字段时使用稳定默认行为。
	 * @note version 为 0 时由内容容量自动选择；设置背景图片后还会自动提高最低矩阵密度以保留照片细节。
	 */
	struct QRGenerateOptions {
		QRErrorCorrection errorCorrection = QRErrorCorrection::Automatic; ///< 纠错策略；Automatic 会根据是否存在背景图选择 M 或 H。
		int moduleSize = 14; ///< 每个二维码模块的像素边长，必须大于零；最终图片边长随协议版本变化。
		int version = 0; ///< QR Model 2 协议版本，0 表示自动选择，显式值范围为 1～40。
		int margin = 4; ///< 二维码四周静区的模块数量，必须大于或等于零，推荐保持默认值 4。
		std::filesystem::path backgroundImagePath; ///< 可选背景 PNG 路径；为空时生成标准黑白二维码。
		std::filesystem::path outputPath{ "qrcode.png" }; ///< save 为 true 时写入的 PNG 路径，默认保存到当前目录。
		bool save = true; ///< 为 true 时自动创建父目录并保存 PNG；为 false 时只通过结果返回内存字节。
	};

	/** @brief 返回生成状态、诊断信息、完整 PNG 字节以及实际采用的协议版本和保存路径。 */
	struct QRGenerateResult {
		bool isSuccess = false; ///< 编码、渲染以及按需保存全部成功时为 true。
		std::string message; ///< 失败时保存可直接记录的英文诊断，成功时为空。
		std::vector<uint8_t> pngBytes; ///< 成功时保存完整 PNG 文件内容，与磁盘文件字节一致。
		int actualVersion = 0; ///< 编码器最终采用的 QR Model 2 协议版本，失败时为 0。
		std::filesystem::path savedPath; ///< 实际写入的路径；save 为 false 或生成失败时为空。
	};

	/** @brief 提供只需文本和可选 QRGenerateOptions 的无状态二维码生成入口。 */
	class QREncoder final {
	public:
		/** 静态入口不需要实例状态，因此禁止创建没有业务意义的编码器对象。 */
		QREncoder() = delete;

		/**
		 * @brief 将 UTF-8 文本编码并渲染为 PNG，默认把结果保存为当前目录下的 qrcode.png。
		 * @param textUtf8 普通文本或联系人、邮件、Wi-Fi 等协议载荷，必须是合法 UTF-8。
		 * @param options 调用方需要覆盖的生成参数；省略时使用自动纠错、自动版本、14 像素模块和 4 模块静区。
		 * @return 成功时包含 PNG 字节、实际版本及可选保存路径；失败时 isSuccess 为 false 并提供 message。
		 * @note 设置 backgroundImagePath 后，函数会在底层完成读图、调色、亮度约束和图片码可靠性参数选择。
		 */
		static QRGenerateResult generate(
			const std::string& textUtf8,
			const QRGenerateOptions& options = {}
		);
	};

} // namespace qr
