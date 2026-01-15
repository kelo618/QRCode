#include "../core/QRMatrix.h"
#include "../core/QRVersion.h"

namespace qr {

	void drawFunctionPatterns(QRMatrix& matrix, const QRVersion& version)
	{
		const int n = matrix.size();

		// Finder + Separator
		matrix.drawFinder(0, 0);
		matrix.drawSeparator(0, 0);

		matrix.drawFinder(n - 7, 0);
		matrix.drawSeparator(n - 7, 0);

		matrix.drawFinder(0, n - 7);
		matrix.drawSeparator(0, n - 7);

		// Timing
		matrix.drawTimingPatterns();

		if (version.version() < 2) return;
		// Alignment
		const auto& centers = version.alignmentCenters();
		for (int cy : centers) {
			for (int cx : centers) {

				// Skip overlap with Finder corners
				if ((cx == 6 && cy == 6) ||
					(cx == 6 && cy == n - 7) ||
					(cx == n - 7 && cy == 6))
					continue;

				matrix.drawAlignment(cx, cy);
			}
		}
	}

}
