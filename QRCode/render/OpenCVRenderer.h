#pragma once

#include <string>
#include "../core/QRMatrix.h"
#include "IRenderer.h"

// OpenCV headers
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>

namespace qr {

	/**
	 * @brief 基于 OpenCV 的 QRMatrix 渲染器
	 *
	 * 实现 IRenderer 接口，将 QRMatrix 渲染为位图图像。
	 * 使用 OpenCV 生成灰度或彩色图像，并保存为文件（PNG/BMP/JPG 等）。
	 *
	 * 特点：
	 *  - 支持自定义每个模块的像素大小
	 *  - 支持自定义 quiet zone（白边）宽度
	 *  - 只渲染矩阵中 Data/Function 模块的黑白颜色
	 */
	class OpenCVRenderer : public IRenderer {
	public:
		OpenCVRenderer() = default;
		~OpenCVRenderer() override = default;

		/**
		 * @brief 渲染 QRMatrix 到图像文件
		 *
		 * 将 QRMatrix 转换为 OpenCV 图像并写入文件。
		 *
		 * @param matrix 待渲染的 QRMatrix
		 * @param filename 输出图像文件路径，例如 "qrcode.png"
		 * @param moduleSize 每个模块（黑/白方块）的像素尺寸，默认 10
		 * @param quietZoneModules 二维码周围的空白边距（以模块计），默认 4
		 * @return true 渲染成功
		 * @return false 渲染失败
		 *
		 * 注意：
		 *  - 生成的图像尺寸 = (matrix.size() + 2 * quietZoneModules) * moduleSize
		 *  - 渲染过程中会将 0 = 白色, 1 = 黑色
		 *  - 功能模块和数据模块同样以黑白显示
		 */
		bool render(
			const QRMatrix& matrix,
			const std::string& filename,
			int moduleSize = 10,
			int quietZoneModules = 4
		) override;
	};

} // namespace qr
