/************************************************************
 * File: PortableRenderer.cpp
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   实现二维码矩阵到 RGBA 画布和压缩 PNG 的转换，并通过 Windows WIC 解码背景 PNG 图片。
 *   半色调图片路径仅在模块中心调整照片亮度，并加强定位图形与静区，使二维码保留大部分原图色相和连续纹理。
 *   PNG 编码器在进程内完成过滤、DEFLATE、CRC 和 pHYs 组装；Windows 图片解码使用系统 WIC，不引入附加运行库。
 *   所有画布、压缩字典和 COM 对象限定在单次调用内，不保存跨调用的可变渲染状态。
 ************************************************************/

#include "PortableRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#include <objbase.h>
#include <windows.h>
#include <wincodec.h>

namespace qr {
	namespace {

		constexpr int kMaximumImageSide = 8192; ///< PNG 解码后的单边限制，避免压缩图片触发过量内存。
		constexpr size_t kDeflateWindowSize = 32768U; ///< DEFLATE 允许引用的最大历史窗口。
		constexpr size_t kDeflateHashSize = 32768U; ///< 三字节哈希表槽数量。

		/** @brief 保存 RGBA 画布及其宽高。 */
		struct PixelCanvas {
			int width = 0; ///< 画布像素宽度。
			int height = 0; ///< 画布像素高度。
			std::vector<uint8_t> rgba; ///< 行优先 RGBA 像素，每像素四字节。
		};

		/** @brief 保存最终 PNG 色彩类型与每像素通道数。 */
		struct PngLayout {
			uint8_t colorType = 6; ///< PNG IHDR 色彩类型。
			int channelCount = 4; ///< 每像素写入扫描线的通道数量。
		};


		/**
		 * @brief 校验尺寸并计算含静区的模块边长和像素边长。
		 * @param matrixSize QR 矩阵边长。
		 * @param options 渲染设置。
		 * @return 最终方形画布的像素边长。
		 */
		int calculatePixelSide(int matrixSize, const PortableRenderOptions& options)
		{
			// 非正尺寸或负静区不能形成有效图像。
			if (matrixSize <= 0 || options.moduleSize <= 0 || options.quietZoneModules < 0) {
				throw std::runtime_error("Invalid render dimensions");
			}

			// 64 位中间值确保乘法溢出在分配前被发现。
			const int64_t moduleSide = static_cast<int64_t>(matrixSize)
				+ static_cast<int64_t>(options.quietZoneModules) * 2;
			const int64_t pixelSide = moduleSide * static_cast<int64_t>(options.moduleSize);
			if (moduleSide <= 0 || pixelSide <= 0 || pixelSide > std::numeric_limits<int>::max()) {
				throw std::runtime_error("Rendered dimensions overflow");
			}
			return static_cast<int>(pixelSide);
		}

		/**
		 * @brief 判断矩阵坐标是否属于三个 7×7 定位图形。
		 * @param matrixSize QR 矩阵边长。
		 * @param x 模块列坐标。
		 * @param y 模块行坐标。
		 * @return 位于定位图形内部时返回 true。
		 */
		bool isFinderCell(const QRMatrix& matrix, int x, int y)
		{
			// Model 2 始终包含左上、右上和左下三个定位图形。
			const bool isTopLeft = x < 7 && y < 7;
			const bool isTopRight = x >= matrix.size() - 7 && y < 7;
			const bool isBottomLeft = x < 7 && y >= matrix.size() - 7;
			return isTopLeft || isTopRight || isBottomLeft;
		}

		/**
		 * @brief 以源覆盖方式写入画布像素。
		 * @param canvas 目标画布。
		 * @param x 像素列坐标。
		 * @param y 像素行坐标。
		 * @param color 新像素颜色。
		 */
		void replacePixel(PixelCanvas& canvas, int x, int y, const PortableColor& color)
		{
			// 绘制函数已裁剪边界，这里保留轻量保护避免几何取整越界。
			if (x < 0 || y < 0 || x >= canvas.width || y >= canvas.height) {
				return;
			}
			const size_t offset = (static_cast<size_t>(y) * static_cast<size_t>(canvas.width)
				+ static_cast<size_t>(x)) * 4U;
			canvas.rgba[offset] = color.red;
			canvas.rgba[offset + 1U] = color.green;
			canvas.rgba[offset + 2U] = color.blue;
			canvas.rgba[offset + 3U] = color.alpha;
		}

		/**
		 * @brief 使用标准 source-over 规则将颜色合成到画布。
		 * @param canvas 目标画布。
		 * @param x 像素列坐标。
		 * @param y 像素行坐标。
		 * @param source 源颜色。
		 */
		void blendPixel(PixelCanvas& canvas, int x, int y, const PortableColor& source)
		{
			// 完全不透明源可以直接覆盖，完全透明源不改变目标。
			if (source.alpha == 255U) {
				replacePixel(canvas, x, y, source);
				return;
			}
			if (source.alpha == 0U || x < 0 || y < 0 || x >= canvas.width || y >= canvas.height) {
				return;
			}

			// 非预乘 Alpha 需要先计算输出 Alpha，再恢复 RGB 通道。
			const size_t offset = (static_cast<size_t>(y) * static_cast<size_t>(canvas.width)
				+ static_cast<size_t>(x)) * 4U;
			const double sourceAlpha = static_cast<double>(source.alpha) / 255.0;
			const double targetAlpha = static_cast<double>(canvas.rgba[offset + 3U]) / 255.0;
			const double outputAlpha = sourceAlpha + targetAlpha * (1.0 - sourceAlpha);
			const auto blendChannel = [&](uint8_t sourceChannel, uint8_t targetChannel) -> uint8_t {
				if (outputAlpha <= 0.0) {
					return 0U;
				}
				const double value = (static_cast<double>(sourceChannel) * sourceAlpha
					+ static_cast<double>(targetChannel) * targetAlpha * (1.0 - sourceAlpha)) / outputAlpha;
				return static_cast<uint8_t>(std::lround(std::clamp(value, 0.0, 255.0)));
			};
			canvas.rgba[offset] = blendChannel(source.red, canvas.rgba[offset]);
			canvas.rgba[offset + 1U] = blendChannel(source.green, canvas.rgba[offset + 1U]);
			canvas.rgba[offset + 2U] = blendChannel(source.blue, canvas.rgba[offset + 2U]);
			canvas.rgba[offset + 3U] = static_cast<uint8_t>(std::lround(outputAlpha * 255.0));
		}

		/**
		 * @brief 将可选背景图片按原比例居中覆盖画布，并叠加浅色蒙层保证二维码对比度。
		 * @param canvas 已经使用基础背景色初始化的目标画布。
		 * @param options 背景图片像素和蒙层透明度设置。
		 * @param veilColor 蒙层使用的基础颜色，Alpha 由 options 覆盖。
		 */
		void drawBackgroundImage(
			PixelCanvas& canvas,
			const PortableBackgroundImageOptions& options,
			const PortableColor& veilColor)
		{
			// 未启用图片时保留原有纯色背景路径，不增加任何像素处理成本。
			if (!options.isEnabled) {
				return;
			}

			// 宽高和 RGBA 缓冲区必须完全匹配，避免读取不完整的调用方图像。
			if (options.image.width <= 0 || options.image.height <= 0) {
				throw std::runtime_error("Background image dimensions must be positive");
			}
			const uint64_t expectedByteCount = static_cast<uint64_t>(options.image.width)
				* static_cast<uint64_t>(options.image.height) * 4U;
			if (expectedByteCount != options.image.rgbaPixels.size()) {
				throw std::runtime_error("Background image RGBA buffer size is invalid");
			}

			// 覆盖缩放使用较大的比例因子，源图保持宽高比并从中心裁掉画布之外的部分。
			const double scale = std::max(
				static_cast<double>(canvas.width) / static_cast<double>(options.image.width),
				static_cast<double>(canvas.height) / static_cast<double>(options.image.height)
			);
			const double visibleSourceWidth = static_cast<double>(canvas.width) / scale;
			const double visibleSourceHeight = static_cast<double>(canvas.height) / scale;
			const double sourceLeft = (static_cast<double>(options.image.width) - visibleSourceWidth) * 0.5;
			const double sourceTop = (static_cast<double>(options.image.height) - visibleSourceHeight) * 0.5;

			// 最近邻采样保持实现确定性；蒙层会柔化缩小后的背景细节并突出二维码模块。
			for (int pixelY = 0; pixelY < canvas.height; ++pixelY) {
				const int sourceY = std::min(
					options.image.height - 1,
					std::max(0, static_cast<int>(sourceTop
						+ (static_cast<double>(pixelY) + 0.5) * visibleSourceHeight / canvas.height))
				);
				for (int pixelX = 0; pixelX < canvas.width; ++pixelX) {
					const int sourceX = std::min(
						options.image.width - 1,
						std::max(0, static_cast<int>(sourceLeft
							+ (static_cast<double>(pixelX) + 0.5) * visibleSourceWidth / canvas.width))
					);
					const size_t sourceOffset = (static_cast<size_t>(sourceY)
						* static_cast<size_t>(options.image.width) + static_cast<size_t>(sourceX)) * 4U;
					const PortableColor sourceColor{
						options.image.rgbaPixels[sourceOffset],
						options.image.rgbaPixels[sourceOffset + 1U],
						options.image.rgbaPixels[sourceOffset + 2U],
						options.image.rgbaPixels[sourceOffset + 3U]
					};
					replacePixel(canvas, pixelX, pixelY, sourceColor);
				}
			}

			// 蒙层覆盖整个画布，使静区和浅色模块在复杂图片上仍保持连续边界。
			PortableColor appliedVeil = veilColor;
			appliedVeil.alpha = options.veilAlpha;
			for (int pixelY = 0; pixelY < canvas.height; ++pixelY) {
				for (int pixelX = 0; pixelX < canvas.width; ++pixelX) {
					blendPixel(canvas, pixelX, pixelY, appliedVeil);
				}
			}
		}

		/**
		 * @brief 判断像素中心是否位于圆角矩形内部。
		 * @param x 像素中心横坐标。
		 * @param y 像素中心纵坐标。
		 * @param left 矩形左边界。
		 * @param top 矩形上边界。
		 * @param right 矩形右边界。
		 * @param bottom 矩形下边界。
		 * @param radius 圆角半径。
		 * @return 位于形状内部时返回 true。
		 */
		bool pointInRoundedRect(
			double x,
			double y,
			double left,
			double top,
			double right,
			double bottom,
			double radius)
		{
			// 退化为普通矩形时避免圆心距离计算。
			if (radius <= 0.0) {
				return x >= left && x < right && y >= top && y < bottom;
			}
			const double clampedX = std::clamp(x, left + radius, right - radius);
			const double clampedY = std::clamp(y, top + radius, bottom - radius);
			const double deltaX = x - clampedX;
			const double deltaY = y - clampedY;
			return deltaX * deltaX + deltaY * deltaY <= radius * radius;
		}

		/**
		 * @brief 填充圆角矩形，可选择直接覆盖或 Alpha 合成。
		 * @param canvas 目标画布。
		 * @param left 左边界。
		 * @param top 上边界。
		 * @param right 右边界。
		 * @param bottom 下边界。
		 * @param radius 圆角半径。
		 * @param color 填充颜色。
		 * @param shouldReplace 为 true 时直接覆盖像素。
		 */
		void fillRoundedRect(
			PixelCanvas& canvas,
			double left,
			double top,
			double right,
			double bottom,
			double radius,
			const PortableColor& color,
			bool shouldReplace)
		{
			// 循环范围先裁剪到画布，避免对外部像素做无意义判定。
			const int startX = std::max(0, static_cast<int>(std::floor(left)));
			const int endX = std::min(canvas.width, static_cast<int>(std::ceil(right)));
			const int startY = std::max(0, static_cast<int>(std::floor(top)));
			const int endY = std::min(canvas.height, static_cast<int>(std::ceil(bottom)));
			for (int pixelY = startY; pixelY < endY; ++pixelY) {
				for (int pixelX = startX; pixelX < endX; ++pixelX) {
					if (!pointInRoundedRect(
						static_cast<double>(pixelX) + 0.5,
						static_cast<double>(pixelY) + 0.5,
						left,
						top,
						right,
						bottom,
						radius)) {
						continue;
					}
					if (shouldReplace) {
						replacePixel(canvas, pixelX, pixelY, color);
					}
					else {
						blendPixel(canvas, pixelX, pixelY, color);
					}
				}
			}
		}

		/**
		 * @brief 绘制一个普通深色 QR 模块。
		 * @param canvas 目标画布。
		 * @param moduleX 矩阵模块横坐标。
		 * @param moduleY 矩阵模块纵坐标。
		 * @param matrixSize QR 矩阵边长。
		 * @param options 渲染设置。
		 */
		void drawModule(
			PixelCanvas& canvas,
			int moduleX,
			int moduleY,
			const PortableRenderOptions& options)
		{
			// 标准二维码的深色模块直接填充完整像素方块，避免形状和渐变分支。
			const double left = static_cast<double>((moduleX + options.quietZoneModules) * options.moduleSize);
			const double top = static_cast<double>((moduleY + options.quietZoneModules) * options.moduleSize);
			const double side = static_cast<double>(options.moduleSize);
			fillRoundedRect(
				canvas,
				left,
				top,
				left + side,
				top + side,
				0.0,
				options.foreground,
				false
			);
		}

		/**
		 * @brief 计算颜色的感知亮度。
		 * @param color 待测量的 RGB 颜色，Alpha 不参与计算。
		 * @return 使用 Rec. 709 权重计算的 0～255 亮度。
		 */
		double calculateLuminance(const PortableColor& color)
		{
			return static_cast<double>(color.red) * 0.2126
				+ static_cast<double>(color.green) * 0.7152
				+ static_cast<double>(color.blue) * 0.0722;
		}

		/**
		 * @brief 在圆角区域内保留原图色相和纹理，并把每个像素限制到目标深浅范围。
		 * @param canvas 已铺设背景图片的目标画布。
		 * @param left 调整区域左边界。
		 * @param top 调整区域上边界。
		 * @param right 调整区域右边界。
		 * @param bottom 调整区域下边界。
		 * @param radius 调整区域圆角半径。
		 * @param isDarkModule 当前区域属于二维码深色模块时传入 true。
		 * @param targetLuminance 深色模块允许的最大亮度或浅色模块要求的最小亮度。
		 * @param lightReference 浅色模块提亮时趋近的暖色参考。
		 */
		void constrainImageLuminance(
			PixelCanvas& canvas,
			double left,
			double top,
			double right,
			double bottom,
			double radius,
			bool isDarkModule,
			double targetLuminance,
			const PortableColor& lightReference)
		{
			// 调整范围先裁剪到画布，避免对圆角区域外的照片像素执行无效计算。
			const int startX = std::max(0, static_cast<int>(std::floor(left)));
			const int endX = std::min(canvas.width, static_cast<int>(std::ceil(right)));
			const int startY = std::max(0, static_cast<int>(std::floor(top)));
			const int endY = std::min(canvas.height, static_cast<int>(std::ceil(bottom)));
			const double referenceLuminance = calculateLuminance(lightReference);
			for (int pixelY = startY; pixelY < endY; ++pixelY) {
				for (int pixelX = startX; pixelX < endX; ++pixelX) {
					// 非零圆角只调整形状内部像素，外围继续显示未经修改的原图。
					if (!pointInRoundedRect(
						static_cast<double>(pixelX) + 0.5,
						static_cast<double>(pixelY) + 0.5,
						left,
						top,
						right,
						bottom,
						radius)) {
						continue;
					}

					// 直接读取照片像素，后续仅改变亮度而不替换为统一黑白填充色。
					const size_t pixelOffset = (static_cast<size_t>(pixelY)
						* static_cast<size_t>(canvas.width) + static_cast<size_t>(pixelX)) * 4U;
					PortableColor imageColor{
						canvas.rgba[pixelOffset],
						canvas.rgba[pixelOffset + 1U],
						canvas.rgba[pixelOffset + 2U],
						canvas.rgba[pixelOffset + 3U]
					};
					const double imageLuminance = calculateLuminance(imageColor);
					if (isDarkModule) {
						// 已足够深的照片像素原样保留，过亮像素等比压暗以保住原有色相关系。
						if (imageLuminance <= targetLuminance || imageLuminance <= 0.0) {
							continue;
						}
						const double scale = targetLuminance / imageLuminance;
						imageColor.red = static_cast<uint8_t>(std::lround(static_cast<double>(imageColor.red) * scale));
						imageColor.green = static_cast<uint8_t>(std::lround(static_cast<double>(imageColor.green) * scale));
						imageColor.blue = static_cast<uint8_t>(std::lround(static_cast<double>(imageColor.blue) * scale));
					}
					else {
						// 已足够亮的照片像素保持不变，其余像素向暖色背景插值到可靠浅色范围。
						if (imageLuminance >= targetLuminance) {
							continue;
						}
						const double safeReferenceLuminance = std::max(referenceLuminance, targetLuminance + 1.0);
						const double blendRatio = std::clamp(
							(targetLuminance - imageLuminance) / (safeReferenceLuminance - imageLuminance),
							0.0,
							1.0
						);
						const auto interpolateChannel = [blendRatio](uint8_t source, uint8_t reference) {
							return static_cast<uint8_t>(std::lround(
								static_cast<double>(source)
								+ (static_cast<double>(reference) - static_cast<double>(source)) * blendRatio
							));
						};
						imageColor.red = interpolateChannel(imageColor.red, lightReference.red);
						imageColor.green = interpolateChannel(imageColor.green, lightReference.green);
						imageColor.blue = interpolateChannel(imageColor.blue, lightReference.blue);
					}
					replacePixel(canvas, pixelX, pixelY, imageColor);
				}
			}
		}

		/**
		 * @brief 在半色调图片中按需绘制二维码模块的中心采样核心，并尽可能保留完整照片。
		 * @param canvas 已铺设并经过全局蒙层处理的图片画布。
		 * @param moduleX 当前矩阵模块的横坐标。
		 * @param moduleY 当前矩阵模块的纵坐标。
		 * @param isDarkModule 当前模块为深色时传入 true，为浅色时传入 false。
		 * @param isFunctionModule 当前模块承担定位、分隔、时序、格式或对齐功能时传入 true，以使用完整可靠核心。
		 * @param options 提供模块尺寸、中心比例及深浅核心合成颜色的渲染设置。
		 */
		void drawHalftoneModuleCenter(
			PixelCanvas& canvas,
			int moduleX,
			int moduleY,
			bool isDarkModule,
			bool isFunctionModule,
			const PortableRenderOptions& options)
		{
			// 模块像素原点用于定位保留原图纹理的亮度约束区域。
			const int modulePixelLeft = (moduleX + options.quietZoneModules) * options.moduleSize;
			const int modulePixelTop = (moduleY + options.quietZoneModules) * options.moduleSize;
			// 功能模块始终使用完整核心；数据模块尺寸由调用方按扫码可靠性和图片细节取舍。
			const int centerPermille = isFunctionModule
				? options.backgroundImage.functionCenterPermille
				: options.backgroundImage.dataCenterPermille;
			const double moduleSide = static_cast<double>(options.moduleSize);
			const double centerSide = moduleSide * static_cast<double>(centerPermille) / 1000.0;
			const double centerInset = (moduleSide - centerSide) * 0.5;
			const double moduleLeft = static_cast<double>(modulePixelLeft);
			const double moduleTop = static_cast<double>(modulePixelTop);
			// 较小补偿核心使用柔和圆角；覆盖完整模块时无缝衔接，避免照片上出现规则网格缝隙。
			const double centerRadius = isFunctionModule || centerPermille == 1000
				? 0.0
				: centerSide * 0.22;
			// Alpha 参数转为目标亮度距离：值越大，数据模块越靠近可靠的深色或浅色端点。
			const PortableColor darkReference = isFunctionModule
				? options.finder.outerColor
				: options.foreground;
			const uint8_t adjustmentStrength = isDarkModule
				? darkReference.alpha
				: options.backgroundImage.lightCenterAlpha;
			const double endpointLuminance = isDarkModule
				? calculateLuminance(darkReference)
				: calculateLuminance(options.background);
			const double strengthRatio = isFunctionModule
				? 1.0
				: static_cast<double>(adjustmentStrength) / 255.0;
			const double targetLuminance = 128.0
				+ (endpointLuminance - 128.0) * strengthRatio;
			constrainImageLuminance(
				canvas,
				moduleLeft + centerInset,
				moduleTop + centerInset,
				moduleLeft + centerInset + centerSide,
				moduleTop + centerInset + centerSide,
				centerRadius,
				isDarkModule,
				targetLuminance,
				options.background
			);
		}

		/**
		 * @brief 为半色调二维码的四周静区叠加浅色保护层，同时保留轻微背景图轮廓。
		 * @param canvas 已铺设完整背景图片的目标画布。
		 * @param matrixWidth 二维码矩阵的模块宽度，不包含静区。
		 * @param matrixHeight 二维码矩阵的模块高度，不包含静区。
		 * @param options 提供模块尺寸、静区宽度、背景色和静区蒙层强度的渲染设置。
		 */
		void drawHalftoneQuietZone(
			PixelCanvas& canvas,
			int matrixWidth,
			int matrixHeight,
			const PortableRenderOptions& options)
		{
			// 静区为零时没有需要保护的像素，保持调用方明确请求的无边框输出。
			if (options.quietZoneModules == 0) {
				return;
			}
			// 矩阵像素边界把画布划分为上、下、左、右四个互不遗漏的静区矩形。
			const double matrixLeft = static_cast<double>(options.quietZoneModules * options.moduleSize);
			const double matrixTop = matrixLeft;
			const double matrixRight = matrixLeft + static_cast<double>(matrixWidth * options.moduleSize);
			const double matrixBottom = matrixTop + static_cast<double>(matrixHeight * options.moduleSize);
			// 半透明背景色把静区稳定在浅色范围，同时允许用户辨认照片延伸到二维码之外的构图。
			PortableColor quietColor = options.background;
			quietColor.alpha = options.backgroundImage.quietZoneVeilAlpha;
			fillRoundedRect(canvas, 0.0, 0.0, static_cast<double>(canvas.width), matrixTop,
				0.0, quietColor, false);
			fillRoundedRect(canvas, 0.0, matrixBottom, static_cast<double>(canvas.width),
				static_cast<double>(canvas.height), 0.0, quietColor, false);
			fillRoundedRect(canvas, 0.0, matrixTop, matrixLeft, matrixBottom,
				0.0, quietColor, false);
			fillRoundedRect(canvas, matrixRight, matrixTop, static_cast<double>(canvas.width), matrixBottom,
				0.0, quietColor, false);
		}

		/**
		 * @brief 绘制一个定位图形的外环、背景孔和中心。
		 * @param canvas 目标画布。
		 * @param originX 定位图形模块原点横坐标。
		 * @param originY 定位图形模块原点纵坐标。
		 * @param options 渲染设置。
		 */
		void drawFinder(
			PixelCanvas& canvas,
			int originX,
			int originY,
			const PortableRenderOptions& options)
		{
			// 定位图形使用 7、5、3 模块三层同心形状，保持标准拓扑不变。
			const double moduleSize = static_cast<double>(options.moduleSize);
			const double left = static_cast<double>((originX + options.quietZoneModules) * options.moduleSize);
			const double top = static_cast<double>((originY + options.quietZoneModules) * options.moduleSize);
			const bool isRounded = options.finder.style == PortableFinderStyle::Rounded;
			const double outerRadius = isRounded ? moduleSize : 0.0;
			const double holeRadius = isRounded ? moduleSize * 0.7 : 0.0;
			const double innerRadius = isRounded ? moduleSize * 0.6 : 0.0;
			fillRoundedRect(canvas, left, top, left + 7.0 * moduleSize, top + 7.0 * moduleSize,
				outerRadius, options.finder.outerColor, false);
			fillRoundedRect(canvas, left + moduleSize, top + moduleSize,
				left + 6.0 * moduleSize, top + 6.0 * moduleSize,
				holeRadius, options.background, true);
			fillRoundedRect(canvas, left + 2.0 * moduleSize, top + 2.0 * moduleSize,
				left + 5.0 * moduleSize, top + 5.0 * moduleSize,
				innerRadius, options.finder.innerColor, false);
		}

		/**
		 * @brief 将矩阵完整光栅化为 RGBA 画布。
		 * @param matrix 已编码 QR 矩阵。
		 * @param options 渲染设置。
		 * @return 包含静区、定位图形和可选背景图片的画布。
		 */
		PixelCanvas renderCanvas(const QRMatrix& matrix, const PortableRenderOptions& options)
		{
			const int pixelSide = calculatePixelSide(matrix.size(), options);
			const uint64_t byteCount = static_cast<uint64_t>(pixelSide)
				* static_cast<uint64_t>(pixelSide) * 4U;
			if (byteCount > std::numeric_limits<size_t>::max()) {
				throw std::runtime_error("RGBA canvas is too large");
			}

			// 背景先填满画布，后续图片和模块使用覆盖或 Alpha 合成。
			PixelCanvas canvas;
			canvas.width = pixelSide;
			canvas.height = pixelSide;
			canvas.rgba.resize(static_cast<size_t>(byteCount));
			for (int pixelY = 0; pixelY < pixelSide; ++pixelY) {
				for (int pixelX = 0; pixelX < pixelSide; ++pixelX) {
					replacePixel(canvas, pixelX, pixelY, options.background);
				}
			}
			drawBackgroundImage(canvas, options.backgroundImage, options.background);

			// 半色调嵌入必须具备有效背景图和合理中心比例，否则无法形成可控的图片码采样核心。
			if (options.backgroundImage.isHalftoneEnabled && !options.backgroundImage.isEnabled) {
				throw std::runtime_error("Halftone image embedding requires an enabled background image");
			}
			if (options.backgroundImage.isHalftoneEnabled
				&& (options.backgroundImage.dataCenterPermille < 100
					|| options.backgroundImage.dataCenterPermille > 1000
					|| options.backgroundImage.functionCenterPermille < 100
					|| options.backgroundImage.functionCenterPermille > 1000)) {
				throw std::runtime_error("Halftone center sizes must be within [100,1000]");
			}
			if (options.backgroundImage.isHalftoneEnabled) {
				// 静区在绘制模块核心前完成保护，后续矩阵绘制不会触及边框区域。
				drawHalftoneQuietZone(canvas, matrix.size(), matrix.size(), options);
			}

			// 普通模式跳过定位图形并由专用样式绘制；半色调模式逐格写入小型中心核心。
			for (int row = 0; row < matrix.size(); ++row) {
				for (int column = 0; column < matrix.size(); ++column) {
					// 当前矩阵值决定中心核心应压暗还是提亮，外围照片像素始终保持不变。
					const bool isDarkModule = matrix.get(column, row) != 0;
					if (options.backgroundImage.isHalftoneEnabled) {
						// 功能角色由编码器随矩阵保留，渲染器据此完整保护所有定位与采样结构。
						const bool isFunctionModule = matrix.isFunction(column, row);
						drawHalftoneModuleCenter(
							canvas,
							column,
							row,
							isDarkModule,
							isFunctionModule,
							options
						);
						continue;
					}
					if (!isDarkModule || isFinderCell(matrix, column, row)) {
						continue;
					}
					drawModule(canvas, column, row, options);
				}
			}

			// 三个定位图形始终使用统一高对比样式，图片码的数据与功能细节仍保留照片颜色。
			drawFinder(canvas, 0, 0, options);
			drawFinder(canvas, matrix.size() - 7, 0, options);
			drawFinder(canvas, 0, matrix.size() - 7, options);
			return canvas;
		}

		/**
		 * @brief 将 32 位整数按 PNG 大端顺序追加到缓冲区。
		 * @param target 目标字节缓冲区。
		 * @param value 待写入整数。
		 */
		void appendUint32(std::vector<uint8_t>& target, uint32_t value)
		{
			target.push_back(static_cast<uint8_t>((value >> 24U) & 0xFFU));
			target.push_back(static_cast<uint8_t>((value >> 16U) & 0xFFU));
			target.push_back(static_cast<uint8_t>((value >> 8U) & 0xFFU));
			target.push_back(static_cast<uint8_t>(value & 0xFFU));
		}

		/**
		 * @brief 更新 PNG CRC32 状态。
		 * @param crc 上一字节后的状态。
		 * @param value 当前字节。
		 * @return 更新后的状态。
		 */
		uint32_t updateCrc32(uint32_t crc, uint8_t value)
		{
			crc ^= value;
			for (int bitIndex = 0; bitIndex < 8; ++bitIndex) {
				crc = (crc & 1U) != 0U ? (crc >> 1U) ^ 0xEDB88320U : crc >> 1U;
			}
			return crc;
		}

		/**
		 * @brief 计算 PNG 块类型与负载共同对应的 CRC32。
		 * @param type 四字符块类型。
		 * @param payload 块负载。
		 * @return 完成首尾异或的 CRC32。
		 */
		uint32_t computeCrc32(const char* type, const std::vector<uint8_t>& payload)
		{
			uint32_t crc = 0xFFFFFFFFU;
			for (int index = 0; index < 4; ++index) {
				crc = updateCrc32(crc, static_cast<uint8_t>(type[index]));
			}
			for (uint8_t byte : payload) {
				crc = updateCrc32(crc, byte);
			}
			return crc ^ 0xFFFFFFFFU;
		}

		/**
		 * @brief 计算 zlib 尾部要求的 Adler32。
		 * @param payload 未压缩扫描线。
		 * @return 大端写入前的校验值。
		 */
		uint32_t computeAdler32(const std::vector<uint8_t>& payload)
		{
			constexpr uint32_t modulus = 65521U; ///< Adler-32 使用的最大十六位素数。
			constexpr size_t maximumBlockLength = 5552U; ///< 保证两个累计值在取模前不会溢出 uint32_t 的标准分块上限。
			uint32_t first = 1U; ///< 当前分块累计的 Adler-32 低十六位分量。
			uint32_t second = 0U; ///< 当前分块累计的 Adler-32 高十六位分量。
			size_t offset = 0U; ///< 下一个尚未纳入校验的扫描线字节位置。

			// 分块内只执行加法，块末统一取模，避免为每个像素字节执行两次昂贵的整数除法。
			while (offset < payload.size()) {
				const size_t blockEnd = std::min(payload.size(), offset + maximumBlockLength); ///< 当前分块的开区间结束位置。
				while (offset < blockEnd) {
					first += payload[offset];
					second += first;
					++offset;
				}
				first %= modulus;
				second %= modulus;
			}
			// 两个分量按 Adler-32 标准位置组合，供 zlib 流尾部按大端序写入。
			return (second << 16U) | first;
		}

		/**
		 * @brief 向 PNG 文件追加一个带长度和 CRC 的完整块。
		 * @param png 目标 PNG 文件缓冲区。
		 * @param type 四字符块类型。
		 * @param payload 块负载。
		 */
		void appendChunk(
			std::vector<uint8_t>& png,
			const char* type,
			const std::vector<uint8_t>& payload)
		{
			if (payload.size() > std::numeric_limits<uint32_t>::max()) {
				throw std::runtime_error("PNG chunk is too large");
			}
			appendUint32(png, static_cast<uint32_t>(payload.size()));
			png.insert(png.end(), type, type + 4);
			png.insert(png.end(), payload.begin(), payload.end());
			appendUint32(png, computeCrc32(type, payload));
		}

		/** @brief 按 DEFLATE 最低位优先规则写入位流。 */
		class DeflateBitWriter {
		public:
			/**
			 * @brief 写入指定数量的低位。
			 * @param value 待写入位值。
			 * @param bitCount 有效低位数量。
			 */
			void writeBits(uint32_t value, int bitCount)
			{
				for (int bitIndex = 0; bitIndex < bitCount; ++bitIndex) {
					bitBuffer_ |= ((value >> bitIndex) & 1U) << bufferedBits_;
					++bufferedBits_;
					if (bufferedBits_ == 8) {
						bytes_.push_back(static_cast<uint8_t>(bitBuffer_));
						bitBuffer_ = 0U;
						bufferedBits_ = 0;
					}
				}
			}

			/**
			 * @brief 补零到字节边界并返回位流字节。
			 * @return 完成对齐的 DEFLATE 数据。
			 */
			std::vector<uint8_t> finish()
			{
				if (bufferedBits_ > 0) {
					bytes_.push_back(static_cast<uint8_t>(bitBuffer_));
					bitBuffer_ = 0U;
					bufferedBits_ = 0;
				}
				return std::move(bytes_);
			}

		private:
			std::vector<uint8_t> bytes_; ///< 已完成的字节。
			uint32_t bitBuffer_ = 0U; ///< 尚未凑满一字节的低位。
			int bufferedBits_ = 0; ///< bitBuffer_ 中的有效位数。
		};

		/**
		 * @brief 反转 Huffman 码位序以适配 DEFLATE 位流。
		 * @param value 规范 Huffman 码。
		 * @param bitCount 码长。
		 * @return 低位优先写入值。
		 */
		uint32_t reverseBits(uint32_t value, int bitCount)
		{
			uint32_t reversed = 0U;
			for (int bitIndex = 0; bitIndex < bitCount; ++bitIndex) {
				reversed = (reversed << 1U) | ((value >> bitIndex) & 1U);
			}
			return reversed;
		}

		/**
		 * @brief 写入 DEFLATE 固定字面量/长度 Huffman 符号。
		 * @param writer 目标位流。
		 * @param symbol 0～287 的符号。
		 */
		void writeFixedSymbol(DeflateBitWriter& writer, int symbol)
		{
			if (symbol <= 143) {
				writer.writeBits(reverseBits(static_cast<uint32_t>(0x30 + symbol), 8), 8);
			}
			else if (symbol <= 255) {
				writer.writeBits(reverseBits(static_cast<uint32_t>(0x190 + symbol - 144), 9), 9);
			}
			else if (symbol <= 279) {
				writer.writeBits(reverseBits(static_cast<uint32_t>(symbol - 256), 7), 7);
			}
			else {
				writer.writeBits(reverseBits(static_cast<uint32_t>(0xC0 + symbol - 280), 8), 8);
			}
		}

		/**
		 * @brief 写入一个长度与距离匹配对。
		 * @param writer 目标位流。
		 * @param length 匹配长度，范围 3～258。
		 * @param distance 向后距离，范围 1～32768。
		 */
		void writeLengthDistance(DeflateBitWriter& writer, int length, int distance)
		{
			constexpr std::array<int, 29> lengthBases{
				3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27,
				31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
			};
			constexpr std::array<int, 29> lengthExtras{
				0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
				2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
			};
			constexpr std::array<int, 30> distanceBases{
				1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
				193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
				6145, 8193, 12289, 16385, 24577
			};
			constexpr std::array<int, 30> distanceExtras{
				0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
				6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
			};

			// 查找覆盖当前匹配长度的最小长度码。
			int lengthIndex = 0;
			while (lengthIndex + 1 < static_cast<int>(lengthBases.size())
				&& length >= lengthBases[static_cast<size_t>(lengthIndex + 1)]) {
				++lengthIndex;
			}
			writeFixedSymbol(writer, 257 + lengthIndex);
			const int lengthExtraBits = lengthExtras[static_cast<size_t>(lengthIndex)];
			if (lengthExtraBits > 0) {
				writer.writeBits(static_cast<uint32_t>(length - lengthBases[static_cast<size_t>(lengthIndex)]), lengthExtraBits);
			}

			// 距离码固定为五位，但同样按最低位优先写入。
			int distanceIndex = 0;
			while (distanceIndex + 1 < static_cast<int>(distanceBases.size())
				&& distance >= distanceBases[static_cast<size_t>(distanceIndex + 1)]) {
				++distanceIndex;
			}
			writer.writeBits(reverseBits(static_cast<uint32_t>(distanceIndex), 5), 5);
			const int distanceExtraBits = distanceExtras[static_cast<size_t>(distanceIndex)];
			if (distanceExtraBits > 0) {
				writer.writeBits(
					static_cast<uint32_t>(distance - distanceBases[static_cast<size_t>(distanceIndex)]),
					distanceExtraBits
				);
			}
		}

		/**
		 * @brief 计算用于 LZ77 候选链的三字节哈希。
		 * @param input 未压缩输入。
		 * @param position 至少还剩三个字节的位置。
		 * @return 0～32767 的哈希槽。
		 */
		size_t hashTriplet(const std::vector<uint8_t>& input, size_t position)
		{
			const uint32_t value = (static_cast<uint32_t>(input[position]) << 16U)
				^ (static_cast<uint32_t>(input[position + 1U]) << 8U)
				^ static_cast<uint32_t>(input[position + 2U]);
			return static_cast<size_t>((value * 2654435761U) >> 17U) & (kDeflateHashSize - 1U);
		}

		/**
		 * @brief 使用固定 Huffman 和有界 LZ77 搜索压缩扫描线。
		 * @param input 未压缩扫描线。
		 * @return 不含 zlib 包装的 DEFLATE 位流。
		 */
		std::vector<uint8_t> deflateFixed(const std::vector<uint8_t>& input)
		{
			// 固定采用已经压测确认的等级 5 搜索深度，在生成速度与文件大小之间保持稳定平衡。
			constexpr int searchDepth = 32;
			std::vector<int64_t> hashHeads(kDeflateHashSize, -1);
			std::vector<int64_t> previous(kDeflateWindowSize, -1);
			DeflateBitWriter writer;
			writer.writeBits(1U, 1); // 当前实现只写一个最终块。
			writer.writeBits(1U, 2); // BTYPE=01 表示固定 Huffman。

			// position 始终指向下一个未编码字节。
			size_t position = 0U;
			while (position < input.size()) {
				int bestLength = 0;
				int bestDistance = 0;
				if (position + 2U < input.size()) {
					const size_t hash = hashTriplet(input, position);
					int64_t candidate = hashHeads[hash];
					previous[position & (kDeflateWindowSize - 1U)] = candidate;
					hashHeads[hash] = static_cast<int64_t>(position);
					int remainingDepth = searchDepth;
					while (candidate >= 0 && remainingDepth-- > 0) {
						const size_t candidatePosition = static_cast<size_t>(candidate);
						const size_t distance = position - candidatePosition;
						if (distance == 0U || distance > kDeflateWindowSize) {
							break;
						}
						const size_t maximumLength = std::min<size_t>(258U, input.size() - position);
						size_t matchLength = 0U;
						while (matchLength < maximumLength
							&& input[candidatePosition + matchLength] == input[position + matchLength]) {
							++matchLength;
						}
						if (matchLength >= 3U && static_cast<int>(matchLength) > bestLength) {
							bestLength = static_cast<int>(matchLength);
							bestDistance = static_cast<int>(distance);
							if (matchLength == maximumLength) {
								break;
							}
						}
						const int64_t nextCandidate = previous[candidatePosition & (kDeflateWindowSize - 1U)];
						if (nextCandidate >= candidate) {
							break;
						}
						candidate = nextCandidate;
					}
				}

				if (bestLength >= 3) {
					writeLengthDistance(writer, bestLength, bestDistance);
					// 把匹配内部位置加入哈希链，改善后续重复图案的压缩率。
					for (int offset = 1; offset < bestLength; ++offset) {
						const size_t insertedPosition = position + static_cast<size_t>(offset);
						if (insertedPosition + 2U >= input.size()) {
							break;
						}
						const size_t hash = hashTriplet(input, insertedPosition);
						previous[insertedPosition & (kDeflateWindowSize - 1U)] = hashHeads[hash];
						hashHeads[hash] = static_cast<int64_t>(insertedPosition);
					}
					position += static_cast<size_t>(bestLength);
				}
				else {
					writeFixedSymbol(writer, static_cast<int>(input[position]));
					++position;
				}
			}

			// 符号 256 结束最终固定 Huffman 块。
			writeFixedSymbol(writer, 256);
			return writer.finish();
		}

		/**
		 * @brief 为扫描线生成带 zlib 头尾的 DEFLATE 流。
		 * @param input 未压缩扫描线。
		 * @return 可直接放入 PNG IDAT 的 zlib 数据。
		 */
		std::vector<uint8_t> compressZlib(const std::vector<uint8_t>& input)
		{
			std::vector<uint8_t> deflated = deflateFixed(input);
			std::vector<uint8_t> zlib;
			zlib.reserve(deflated.size() + 6U);
			constexpr uint8_t compressionMethod = 0x78U;
			uint8_t flags = static_cast<uint8_t>(1U << 6U);
			const uint16_t header = static_cast<uint16_t>(compressionMethod) * 256U + flags;
			flags = static_cast<uint8_t>(flags + ((31U - header % 31U) % 31U));
			zlib.push_back(compressionMethod);
			zlib.push_back(flags);
			zlib.insert(zlib.end(), deflated.begin(), deflated.end());
			appendUint32(zlib, computeAdler32(input));
			return zlib;
		}

		/**
		 * @brief 根据画布像素和请求选择 PNG 通道布局。
		 * @param canvas 完整 RGBA 画布。
		 * @return 可无损表示画布的 PNG 布局。
		 */
		PngLayout selectPngLayout(const PixelCanvas& canvas)
		{
			bool isOpaque = true;
			bool isGrayscale = true;
			for (size_t offset = 0U; offset < canvas.rgba.size(); offset += 4U) {
				isOpaque = isOpaque && canvas.rgba[offset + 3U] == 255U;
				isGrayscale = isGrayscale
					&& canvas.rgba[offset] == canvas.rgba[offset + 1U]
					&& canvas.rgba[offset] == canvas.rgba[offset + 2U];
			}

			if (isOpaque && isGrayscale) {
				return PngLayout{ 0U, 1 };
			}
			if (isOpaque) {
				return PngLayout{ 2U, 3 };
			}
			return PngLayout{ 6U, 4 };
		}

		/**
		 * @brief 将 RGBA 画布转换为 PNG filter 0 扫描线。
		 * @param canvas 完整画布。
		 * @param layout 目标通道布局。
		 * @return 每行带一个过滤器字节的扫描线。
		 */
		std::vector<uint8_t> buildScanlines(const PixelCanvas& canvas, const PngLayout& layout)
		{
			const uint64_t rowBytes = static_cast<uint64_t>(canvas.width)
				* static_cast<uint64_t>(layout.channelCount);
			const uint64_t totalBytes = (rowBytes + 1U) * static_cast<uint64_t>(canvas.height);
			if (totalBytes > std::numeric_limits<size_t>::max()) {
				throw std::runtime_error("PNG scanlines are too large");
			}
			std::vector<uint8_t> scanlines;
			scanlines.reserve(static_cast<size_t>(totalBytes));
			for (int row = 0; row < canvas.height; ++row) {
				scanlines.push_back(0U);
				for (int column = 0; column < canvas.width; ++column) {
					const size_t offset = (static_cast<size_t>(row) * static_cast<size_t>(canvas.width)
						+ static_cast<size_t>(column)) * 4U;
					if (layout.channelCount == 1) {
						scanlines.push_back(canvas.rgba[offset]);
					}
					else {
						scanlines.push_back(canvas.rgba[offset]);
						scanlines.push_back(canvas.rgba[offset + 1U]);
						scanlines.push_back(canvas.rgba[offset + 2U]);
						if (layout.channelCount == 4) {
							scanlines.push_back(canvas.rgba[offset + 3U]);
						}
					}
				}
			}
			return scanlines;
		}

		/** @brief 自动调用 COM 接口 Release 的 unique_ptr 删除器。 */
		template<typename Interface>
		struct ComReleaseDeleter {
			/**
			 * @brief 释放非空 COM 接口。
			 * @param pointer 当前作用域拥有的接口指针。
			 */
			void operator()(Interface* pointer) const noexcept
			{
				if (pointer != nullptr) {
					pointer->Release();
				}
			}
		};

		/** @brief 为 COM 接口提供异常安全的局部所有权。 */
		template<typename Interface>
		using ComPointer = std::unique_ptr<Interface, ComReleaseDeleter<Interface>>;

		/** @brief 管理当前线程由本函数建立的 COM 初始化引用。 */
		class ComApartment final {
		public:
			/** @brief 初始化 COM；线程已使用其他单元模型时复用现有状态。 */
			ComApartment()
			{
				const HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
				if (SUCCEEDED(result)) {
					shouldUninitialize_ = true;
				}
				else if (result != RPC_E_CHANGED_MODE) {
					throw std::runtime_error("COM initialization failed");
				}
			}

			/** @brief 释放当前对象建立的 COM 初始化引用。 */
			~ComApartment()
			{
				if (shouldUninitialize_) {
					CoUninitialize();
				}
			}

			ComApartment(const ComApartment&) = delete; ///< COM 初始化引用不可复制。
			ComApartment& operator=(const ComApartment&) = delete; ///< COM 初始化引用不可复制赋值。

		private:
			bool shouldUninitialize_ = false; ///< 当前对象是否拥有一次 CoInitializeEx 成功引用。
		};

	} // namespace

	/**
	 * @brief 使用 Windows WIC 将 PNG 解码为 32 位 RGBA。
	 * @param encodedPng 完整 PNG 文件字节。
	 * @return 解码像素和原始 PNG。
	 */
	PortableImage PortableRenderer::decodePng(const std::vector<uint8_t>& encodedPng)
	{
		constexpr std::array<uint8_t, 8> pngSignature{ 0x89U, 'P', 'N', 'G', 0x0DU, 0x0AU, 0x1AU, 0x0AU };
		if (encodedPng.size() < pngSignature.size()
			|| !std::equal(pngSignature.begin(), pngSignature.end(), encodedPng.begin())) {
			throw std::runtime_error("Input is not a PNG file");
		}

		// COM 和 WIC 对象全部使用局部 RAII，任何失败都不会泄漏接口或 HGLOBAL。
		ComApartment apartment;
		IWICImagingFactory* rawFactory = nullptr;
		HRESULT result = CoCreateInstance(
			CLSID_WICImagingFactory,
			nullptr,
			CLSCTX_INPROC_SERVER,
			IID_IWICImagingFactory,
			reinterpret_cast<void**>(&rawFactory)
		);
		if (FAILED(result) || rawFactory == nullptr) {
			throw std::runtime_error("WIC factory creation failed");
		}
		ComPointer<IWICImagingFactory> factory(rawFactory);

		// IStream 获得 HGLOBAL 所有权，流释放时自动回收内存。
		HGLOBAL globalMemory = GlobalAlloc(GMEM_MOVEABLE, encodedPng.size());
		if (globalMemory == nullptr) {
			throw std::bad_alloc();
		}
		void* lockedMemory = GlobalLock(globalMemory);
		if (lockedMemory == nullptr) {
			GlobalFree(globalMemory);
			throw std::runtime_error("PNG memory could not be locked");
		}
		std::memcpy(lockedMemory, encodedPng.data(), encodedPng.size());
		GlobalUnlock(globalMemory);
		IStream* rawStream = nullptr;
		result = CreateStreamOnHGlobal(globalMemory, TRUE, &rawStream);
		if (FAILED(result) || rawStream == nullptr) {
			GlobalFree(globalMemory);
			throw std::runtime_error("PNG stream creation failed");
		}
		ComPointer<IStream> stream(rawStream);

		// 解码器只读取首帧，并统一转换为非预乘 RGBA。
		IWICBitmapDecoder* rawDecoder = nullptr;
		result = factory->CreateDecoderFromStream(
			stream.get(),
			nullptr,
			WICDecodeMetadataCacheOnLoad,
			&rawDecoder
		);
		if (FAILED(result) || rawDecoder == nullptr) {
			throw std::runtime_error("PNG decoder failed");
		}
		ComPointer<IWICBitmapDecoder> decoder(rawDecoder);
		IWICBitmapFrameDecode* rawFrame = nullptr;
		result = decoder->GetFrame(0U, &rawFrame);
		if (FAILED(result) || rawFrame == nullptr) {
			throw std::runtime_error("PNG has no readable frame");
		}
		ComPointer<IWICBitmapFrameDecode> frame(rawFrame);

		UINT width = 0U;
		UINT height = 0U;
		result = frame->GetSize(&width, &height);
		if (FAILED(result) || width == 0U || height == 0U
			|| width > static_cast<UINT>(kMaximumImageSide)
			|| height > static_cast<UINT>(kMaximumImageSide)) {
			throw std::runtime_error("PNG dimensions are invalid or too large");
		}

		IWICFormatConverter* rawConverter = nullptr;
		result = factory->CreateFormatConverter(&rawConverter);
		if (FAILED(result) || rawConverter == nullptr) {
			throw std::runtime_error("PNG format converter creation failed");
		}
		ComPointer<IWICFormatConverter> converter(rawConverter);
		result = converter->Initialize(
			frame.get(),
			GUID_WICPixelFormat32bppRGBA,
			WICBitmapDitherTypeNone,
			nullptr,
			0.0,
			WICBitmapPaletteTypeCustom
		);
		if (FAILED(result)) {
			throw std::runtime_error("PNG cannot convert to RGBA");
		}

		const uint64_t stride64 = static_cast<uint64_t>(width) * 4U;
		const uint64_t byteCount64 = stride64 * static_cast<uint64_t>(height);
		if (stride64 > std::numeric_limits<UINT>::max()
			|| byteCount64 > std::numeric_limits<UINT>::max()) {
			throw std::runtime_error("PNG pixel buffer is too large");
		}
		PortableImage image;
		image.width = static_cast<int>(width);
		image.height = static_cast<int>(height);
		image.rgbaPixels.resize(static_cast<size_t>(byteCount64));
		result = converter->CopyPixels(
			nullptr,
			static_cast<UINT>(stride64),
			static_cast<UINT>(byteCount64),
			image.rgbaPixels.data()
		);
		if (FAILED(result)) {
			throw std::runtime_error("PNG pixel copy failed");
		}
		return image;
	}

	/**
	 * @brief 将矩阵转换为带压缩、DPI 和自动色彩类型的 PNG。
	 * @param matrix 已编码矩阵。
	 * @param options 渲染设置。
	 * @return 完整 PNG 文件字节。
	 */
	std::vector<uint8_t> PortableRenderer::toPng(
		const QRMatrix& matrix,
		const PortableRenderOptions& options)
	{
		const PixelCanvas canvas = renderCanvas(matrix, options);
		const PngLayout layout = selectPngLayout(canvas);
		const std::vector<uint8_t> scanlines = buildScanlines(canvas, layout);
		const std::vector<uint8_t> compressed = compressZlib(scanlines);

		// PNG 按签名、IHDR、固定 300 DPI、IDAT 和 IEND 的标准顺序组装。
		std::vector<uint8_t> png{ 0x89U, 'P', 'N', 'G', 0x0DU, 0x0AU, 0x1AU, 0x0AU };
		std::vector<uint8_t> imageHeader;
		appendUint32(imageHeader, static_cast<uint32_t>(canvas.width));
		appendUint32(imageHeader, static_cast<uint32_t>(canvas.height));
		imageHeader.push_back(8U);
		imageHeader.push_back(layout.colorType);
		imageHeader.push_back(0U);
		imageHeader.push_back(0U);
		imageHeader.push_back(0U);
		appendChunk(png, "IHDR", imageHeader);
		constexpr uint32_t pixelsPerMeter = 11811U;
		std::vector<uint8_t> physicalDimensions;
		appendUint32(physicalDimensions, pixelsPerMeter);
		appendUint32(physicalDimensions, pixelsPerMeter);
		physicalDimensions.push_back(1U);
		appendChunk(png, "pHYs", physicalDimensions);
		appendChunk(png, "IDAT", compressed);
		appendChunk(png, "IEND", {});
		return png;
	}

} // namespace qr
