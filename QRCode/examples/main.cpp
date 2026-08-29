/************************************************************
 * File: main.cpp
 * Author: kelo
 * Created: 2026-03-28
 * Description:
 *   展示二维码库最小调用方式，仅包含 QREncoder.h 并使用全部默认参数生成一个普通文字二维码。
 *   生成成功后通过 Windows Shell 启动系统默认图片查看器，使 Visual Studio 运行示例时直接显示结果。
 ************************************************************/

#include "QREncoder.h"

#include <iostream>

 /**
  * @brief 使用默认参数生成 qrcode.png，并交给 Windows 默认图片查看器显示。
  * @return 二维码生成、保存和查看器启动均成功时返回 0，否则输出诊断并返回 1。
  */
int main()
{
	// 唯一示例只传入内容，其余纠错、尺寸、版本、边距和保存行为全部采用公开接口默认值。
	const qr::QRGenerateResult result = qr::QREncoder::generate("phonecall number: 18851727920");
	if (!result.isSuccess) {
		// 公开结果已经收敛底层失败原因，入口直接报告而不重复处理内部异常。
		std::cerr << "Generation failed: " << result.message << '\n';
		return 1;
	}
	// 成功路径显示实际保存位置，便于直接从 VS 控制台定位生成文件。
	std::cout << "Generated: " << result.savedPath.string() << '\n';
	// 图片查看器已经接收文件路径，示例进程可以正常结束且不影响查看器继续显示。
	return 0;
}
