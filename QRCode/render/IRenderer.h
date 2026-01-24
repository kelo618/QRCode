#pragma once

#include <string>
#include "../core/QRMatrix.h"

// OpenCV headers
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>

namespace qr {

	/**
	 * @brief QRMatrix 渲染接口
	 *
	 * 该接口定义了将 QRMatrix 渲染为可视化结果的规范。
	 * 可实现不同渲染方式，例如：
	 *  - 输出图片文件（PNG / BMP / JPEG）
	 *  - 控制台 ASCII 输出
	 *  - GUI 控件显示
	 *
	 * 注意：
	 *  - 实现类需自行处理矩阵大小、边距和像素缩放
	 *  - matrix 中的 0/1 或 ModuleRole::Data / Function 已经区分颜色和功能区
	 */
	class IRenderer {
	public:
		virtual ~IRenderer() = default;

		/**
		 * @brief 渲染 QRMatrix 到文件
		 *
		 * 将给定的 QRMatrix 渲染成图像文件。
		 *
		 * @param matrix 待渲染的 QRMatrix
		 * @param filename 输出文件路径，例如 "qrcode.png"
		 * @param moduleSize 每个模块（黑/白方块）的像素大小，默认 10
		 * @param quietZoneModules 二维码周围的空白边距（模块数），默认 4
		 * @return true 渲染成功
		 * @return false 渲染失败
		 *
		 * 示例：
		 *  renderer->render(matrix, "qrcode.png", 8, 4);
		 */
		virtual cv::Mat render(
			const QRMatrix& matrix,
			const std::string& filename,
			int moduleSize = 10,
			int quietZoneModules = 4
		) = 0;
	};

} // namespace qr
