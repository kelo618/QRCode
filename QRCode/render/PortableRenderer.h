/************************************************************
 * File: PortableRenderer.h
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   定义公开生成流程需要的最小 PNG 渲染模型，支持标准黑白二维码和自适应背景图片码。
 *   图片解码、照片亮度约束、定位图形保护与 PNG 压缩均由实现层完成，不向库调用方暴露。
 ************************************************************/

#pragma once

#include "../core/QRMatrix.h"

#include <cstdint>
#include <vector>

namespace qr {

	/** @brief 保存一个 8 位 RGBA 像素颜色。 */
	struct PortableColor {
		uint8_t red = 0; ///< 红色通道，范围 0～255。
		uint8_t green = 0; ///< 绿色通道，范围 0～255。
		uint8_t blue = 0; ///< 蓝色通道，范围 0～255。
		uint8_t alpha = 255; ///< Alpha 通道，0 为透明，255 为不透明。
	};

	/** @brief 描述标准方形或图片码圆角定位图形。 */
	enum class PortableFinderStyle : uint8_t {
		Classic = 0, ///< 标准方形外环与中心。
		Rounded = 1 ///< 圆角方形外环与中心。
	};

	/** @brief 保存定位图形样式及其外环、中心颜色。 */
	struct PortableFinderOptions {
		PortableFinderStyle style = PortableFinderStyle::Classic; ///< 定位图形的受控样式。
		PortableColor outerColor; ///< 外环颜色。
		PortableColor innerColor; ///< 中心颜色。
	};

	/** @brief 保存 Windows 图像解码器输出的行优先 RGBA 像素。 */
	struct PortableImage {
		int width = 0; ///< 解码后的像素宽度。
		int height = 0; ///< 解码后的像素高度。
		std::vector<uint8_t> rgbaPixels; ///< 每像素四字节的行优先 RGBA 缓冲区。
	};

	/** @brief 保存背景图片和扫码对比度保护参数。 */
	struct PortableBackgroundImageOptions {
		bool isEnabled = false; ///< 为 true 时将 image 居中裁切并铺满画布。
		PortableImage image; ///< 已解码的背景图像。
		uint8_t veilAlpha = 210; ///< 全画布浅色蒙层强度。
		bool isHalftoneEnabled = false; ///< 为 true 时按模块约束原图亮度而不替换色相。
		int dataCenterPermille = 380; ///< 数据模块亮度核心相对模块边长的千分比。
		int functionCenterPermille = 1000; ///< 功能模块亮度核心相对模块边长的千分比。
		uint8_t lightCenterAlpha = 200; ///< 浅色模块向背景色提亮的强度。
		uint8_t quietZoneVeilAlpha = 196; ///< 静区向背景色提亮的强度。
	};

	/** @brief 保存矩阵光栅化和背景图片码所需的全部内部设置。 */
	struct PortableRenderOptions {
		int moduleSize = 10; ///< 单模块像素边长。
		int quietZoneModules = 4; ///< 矩阵四周的静区模块数。
		PortableColor foreground; ///< 普通深色模块的颜色。
		PortableColor background{ 255, 255, 255, 255 }; ///< 浅色模块和画布背景颜色。
		PortableFinderOptions finder; ///< 定位图形样式和颜色。
		PortableBackgroundImageOptions backgroundImage; ///< 可选的自适应背景图片。
	};

	/** @brief 把编码矩阵转换成 PNG，并通过 Windows WIC 解码背景图片。 */
	class PortableRenderer {
	public:
		/**
		 * @brief 使用 Windows WIC 把完整 PNG 文件解码为 RGBA 像素。
		 * @param encodedPng 完整 PNG 文件字节。
		 * @return 可供背景渲染直接使用的图像。
		 */
		static PortableImage decodePng(const std::vector<uint8_t>& encodedPng);

		/**
		 * @brief 将矩阵渲染并编码为自动选择灰度、RGB 或 RGBA 的 PNG。
		 * @param matrix 已完成编码的 Model 2 QR 方形矩阵。
		 * @param options 已由生成入口配置的内部渲染设置。
		 * @return 带 300 DPI 元数据且使用固定压缩策略的完整 PNG 字节。
		 */
		static std::vector<uint8_t> toPng(const QRMatrix& matrix, const PortableRenderOptions& options);
	};

} // namespace qr
