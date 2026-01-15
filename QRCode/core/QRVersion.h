#pragma once

#include <vector>

namespace qr {

	class QRVersion {
	public:
		explicit QRVersion(int version);

		int version() const noexcept { return m_version; }
		int size() const noexcept; // 21 + 4*(v-1)

		const std::vector<int>& alignmentCenters() const noexcept;

	private:
		int m_version;
	};

}
