/**
 * @file PortableRenderer.cpp
 * @author kelo
 * @date 2026-03-28
 * @brief Dependency-free QR rendering helpers implementation.
 *
 * - 实现模块缓冲区、SVG 与 PNG 输出逻辑。
 *
 * - Implements module-buffer export and SVG/PNG output helpers.
 */

#include "PortableRenderer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <sstream>

namespace qr {
	namespace {

		int normalized(int value, int fallback)
		{
			return value > 0 ? value : fallback;
		}

		std::vector<uint8_t> rasterizeMonochrome(
			const QRMatrix& matrix,
			const PortableRenderOptions& options,
			int& outWidth,
			int& outHeight)
		{
			const int moduleSize = normalized(options.moduleSize, 10);
			const int quiet = std::max(0, options.quietZoneModules);
			const int modules = matrix.size() + quiet * 2;
			const int width = modules * moduleSize;
			const int height = width;

			std::vector<uint8_t> image(static_cast<size_t>(width * height), 255);

			for (int y = 0; y < matrix.size(); ++y) {
				for (int x = 0; x < matrix.size(); ++x) {
					if (matrix.get(x, y) == 0) {
						continue;
					}
					const int left = (x + quiet) * moduleSize;
					const int top = (y + quiet) * moduleSize;
					for (int dy = 0; dy < moduleSize; ++dy) {
						const int py = top + dy;
						for (int dx = 0; dx < moduleSize; ++dx) {
							const int px = left + dx;
							image[static_cast<size_t>(py * width + px)] = 0;
						}
					}
				}
			}

			outWidth = width;
			outHeight = height;
			return image;
		}

		void appendUint32(std::vector<uint8_t>& target, uint32_t value)
		{
			target.push_back(static_cast<uint8_t>((value >> 24) & 0xFFU));
			target.push_back(static_cast<uint8_t>((value >> 16) & 0xFFU));
			target.push_back(static_cast<uint8_t>((value >> 8) & 0xFFU));
			target.push_back(static_cast<uint8_t>(value & 0xFFU));
		}

		uint32_t updateCrc32(uint32_t crc, uint8_t value)
		{
			crc ^= value;
			for (int i = 0; i < 8; ++i) {
				const bool odd = (crc & 1U) != 0U;
				crc >>= 1U;
				if (odd) {
					crc ^= 0xEDB88320U;
				}
			}
			return crc;
		}

		uint32_t computeCrc32(const std::string& type, const std::vector<uint8_t>& data)
		{
			uint32_t crc = 0xFFFFFFFFU;
			for (char ch : type) {
				crc = updateCrc32(crc, static_cast<uint8_t>(ch));
			}
			for (uint8_t value : data) {
				crc = updateCrc32(crc, value);
			}
			return crc ^ 0xFFFFFFFFU;
		}

		uint32_t computeAdler32(const std::vector<uint8_t>& data)
		{
			uint32_t a = 1;
			uint32_t b = 0;
			for (uint8_t value : data) {
				a = (a + value) % 65521U;
				b = (b + a) % 65521U;
			}
			return (b << 16) | a;
		}

		void appendChunk(
			std::vector<uint8_t>& png,
			const std::string& type,
			const std::vector<uint8_t>& payload)
		{
			appendUint32(png, static_cast<uint32_t>(payload.size()));
			png.insert(png.end(), type.begin(), type.end());
			png.insert(png.end(), payload.begin(), payload.end());
			appendUint32(png, computeCrc32(type, payload));
		}

	} // namespace

	std::vector<uint8_t> PortableRenderer::toModuleBuffer(const QRMatrix& matrix)
	{
		std::vector<uint8_t> modules;
		modules.reserve(static_cast<size_t>(matrix.size() * matrix.size()));
		for (int y = 0; y < matrix.size(); ++y) {
			for (int x = 0; x < matrix.size(); ++x) {
				modules.push_back(matrix.get(x, y));
			}
		}
		return modules;
	}

	std::string PortableRenderer::toSvg(
		const QRMatrix& matrix,
		const PortableRenderOptions& options)
	{
		const int quiet = std::max(0, options.quietZoneModules);
		const int side = matrix.size() + quiet * 2;

		std::ostringstream oss;
		oss << "<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\""
			<< " viewBox=\"0 0 " << side << " " << side << "\""
			<< " shape-rendering=\"crispEdges\">\n";
		oss << "<rect width=\"100%\" height=\"100%\" fill=\"#FFFFFF\"/>\n";
		oss << "<path d=\"";
		for (int y = 0; y < matrix.size(); ++y) {
			for (int x = 0; x < matrix.size(); ++x) {
				if (matrix.get(x, y) == 0) {
					continue;
				}
				const int sx = x + quiet;
				const int sy = y + quiet;
				oss << "M" << sx << "," << sy << "h1v1h-1z";
			}
		}
		oss << "\" fill=\"#000000\"/>\n";
		oss << "</svg>\n";
		return oss.str();
	}

	bool PortableRenderer::writeSvg(
		const QRMatrix& matrix,
		const std::string& outputPath,
		const PortableRenderOptions& options)
	{
		std::ofstream out(outputPath, std::ios::binary);
		if (!out) {
			return false;
		}
		const std::string svg = toSvg(matrix, options);
		out.write(svg.data(), static_cast<std::streamsize>(svg.size()));
		return static_cast<bool>(out);
	}

	bool PortableRenderer::writePng(
		const QRMatrix& matrix,
		const std::string& outputPath,
		const PortableRenderOptions& options)
	{
		int width = 0;
		int height = 0;
		const std::vector<uint8_t> grayscale = rasterizeMonochrome(matrix, options, width, height);
		if (width <= 0 || height <= 0) {
			return false;
		}

		std::vector<uint8_t> scanlines;
		scanlines.reserve(static_cast<size_t>((width + 1) * height));
		for (int y = 0; y < height; ++y) {
			scanlines.push_back(0);
			const auto begin = grayscale.begin() + static_cast<std::ptrdiff_t>(y * width);
			scanlines.insert(scanlines.end(), begin, begin + width);
		}

		std::vector<uint8_t> zlibData;
		zlibData.push_back(0x78);
		zlibData.push_back(0x01);
		size_t offset = 0;
		while (offset < scanlines.size()) {
			const size_t remaining = scanlines.size() - offset;
			const uint16_t chunkLen = static_cast<uint16_t>(std::min<size_t>(remaining, 65535U));
			const bool isLast = (offset + chunkLen) == scanlines.size();
			zlibData.push_back(isLast ? 0x01 : 0x00);
			zlibData.push_back(static_cast<uint8_t>(chunkLen & 0xFFU));
			zlibData.push_back(static_cast<uint8_t>((chunkLen >> 8) & 0xFFU));
			const uint16_t nlen = static_cast<uint16_t>(~chunkLen);
			zlibData.push_back(static_cast<uint8_t>(nlen & 0xFFU));
			zlibData.push_back(static_cast<uint8_t>((nlen >> 8) & 0xFFU));
			zlibData.insert(
				zlibData.end(),
				scanlines.begin() + static_cast<std::ptrdiff_t>(offset),
				scanlines.begin() + static_cast<std::ptrdiff_t>(offset + chunkLen)
			);
			offset += chunkLen;
		}
		appendUint32(zlibData, computeAdler32(scanlines));

		std::vector<uint8_t> png;
		png.insert(png.end(), { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A });

		std::vector<uint8_t> ihdr;
		appendUint32(ihdr, static_cast<uint32_t>(width));
		appendUint32(ihdr, static_cast<uint32_t>(height));
		ihdr.push_back(8);  // bit depth
		ihdr.push_back(0);  // grayscale
		ihdr.push_back(0);  // compression
		ihdr.push_back(0);  // filter
		ihdr.push_back(0);  // interlace
		appendChunk(png, "IHDR", ihdr);
		appendChunk(png, "IDAT", zlibData);
		appendChunk(png, "IEND", {});

		std::ofstream out(outputPath, std::ios::binary);
		if (!out) {
			return false;
		}
		out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
		return static_cast<bool>(out);
	}

} // namespace qr
