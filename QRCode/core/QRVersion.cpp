#include "QRVersion.h"
#include <assert.h>

namespace qr {
	QRVersion::QRVersion(int version) : m_version(version)
	{
		assert(version >= 1 && version <= 40);
	}

	int QRVersion::size() const noexcept
	{
		// QR size formula
		return 21 + 4 * (m_version - 1);
	}

	const std::vector<int>& QRVersion::alignmentCenters() const noexcept
	{
		static const std::vector<std::vector<int>> table = {
			{},             // v1
			{6, 18},        // v2
			{6, 22},        // v3
			{6, 26},        // v4
			{6, 30},        // v5
			{6, 34},        // v6
			{6, 22, 38},	// v7
			{6, 24, 42},    // v8
			{6, 26, 46},    // v9
			{6, 28, 50}     // v10
		};

		return table[m_version - 1];
	}

}