#include "OpenCVRenderer.h"

namespace qr {

	/*
	 * 使用 OpenCV 将 QRMatrix 渲染为图片文件
	 *
	 * 参数说明：
	 * - matrix            : 已完成编码、掩码、格式信息写入的二维码矩阵
	 * - filename          : 输出图片路径（由 cv::imwrite 处理）
	 * - moduleSize        : 单个模块（二维码最小方块）的像素尺寸
	 * - quietZoneModules  : 静区宽度（单位：模块数，标准推荐 >= 4）
	 *
	 * 返回值：
	 * - true  : 渲染并成功写入文件
	 * - false : 参数非法或写文件失败
	 */
	cv::Mat OpenCVRenderer::render(
		const QRMatrix& matrix,
		const std::string& filename,
		int moduleSize,
		int quietZoneModules
	)
	{
		// 二维码矩阵边长（模块数）
		const int n = matrix.size();

		// 静区（Quiet Zone）宽度，单位为模块
		const int border = quietZoneModules;

		// 总模块数 = 二维码本体 + 左右/上下静区
		const int totalModules = n + border * 2;

		// 最终图像尺寸（像素）
		const int imgSize = totalModules * moduleSize;
		/*
		 * 创建白色背景图像
		 *
		 * - CV_8UC3 : 8-bit unsigned, 3 channels (BGR)
		 * - (255,255,255) 表示白色背景
		 *
		 * 说明：
		 * - 使用三通道是为了方便后续扩展（彩色 / Logo / 叠加调试）
		 * - 灰度图（CV_8UC1）同样可行，但这里优先通用性
		 */
		cv::Mat image(
			imgSize,
			imgSize,
			CV_8UC3,
			cv::Scalar(255, 255, 255)
		);

		/*
		 * 绘制二维码模块
		 *
		 * - 仅当 matrix.get(x, y) == 1 时绘制黑块
		 * - 坐标从左上角开始
		 * - 实际像素位置需考虑静区偏移
		 */
		for (int y = 0; y < n; ++y) {
			for (int x = 0; x < n; ++x) {
				// 黑色模块
				if (matrix.get(x, y)) {

					// 将模块坐标转换为像素坐标
					const int px = (x + border) * moduleSize;
					const int py = (y + border) * moduleSize;

					/*
					 * 绘制填充矩形
					 *
					 * - Rect(px, py, w, h) : 左上角 + 尺寸
					 * - Scalar(0,0,0)      : 黑色
					 * - FILLED             : 实心填充
					 */
					cv::rectangle(
						image,
						cv::Rect(px, py, moduleSize, moduleSize),
						cv::Scalar(0, 0, 0),
						cv::FILLED
					);
				}
			}
		}

		/*
		 * 写入图像文件
		 *
		 * - 文件格式由 filename 后缀决定（png / jpg / bmp 等）
		 * - 返回值表示是否写入成功
		 */
		if (!filename.empty()) {
			cv::imwrite(filename, image);
		}
		return image;
	}

}
