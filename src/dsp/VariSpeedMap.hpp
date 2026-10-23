#pragma once

#include <algorithm>
#include <cmath>

namespace tapefield {

/**
 * Panel taper inspired by the hardware layout: stop at center, unity forward
 * near 2:30, unity reverse near 9:30, and asymmetric endpoints.
 * The exact hardware taper is not public, so these constants are isolated here
 * for later calibration.
 */
struct VariSpeedMap {
	static float knobToSpeed(float x) {
		x = std::max(0.f, std::min(1.f, x));
		const float center = 0.5f;
		// The panel arc spans 270 degrees (7:30 to 4:30). Unity is marked
		// around 2:30 forward and 9:30 reverse, i.e. 75 degrees from center.
		const float unityFwd = 0.5f + 75.f / 270.f;
		const float unityRev = 0.5f - 75.f / 270.f;

		if (x >= center) {
			if (x >= unityFwd) {
				float t = (x - unityFwd) / (1.f - unityFwd);
				return std::pow(2.f, t);
			}
			float t = (x - center) / (unityFwd - center);
			return t * t;
		}

		if (x >= unityRev) {
			float t = (center - x) / (center - unityRev);
			return -(t * t);
		}

		// Beyond unity reverse the tape slows down. Full CCW is about
		// 26 semitones below unity, not a faster reverse.
		float t = (unityRev - x) / unityRev;
		return -std::pow(2.f, -t * (26.f / 12.f));
	}

	static float speedToSemitones(float speed) {
		if (speed == 0.f)
			return 0.f;
		return 12.f * std::log2(std::fabs(speed)) * (speed < 0.f ? -1.f : 1.f);
	}
};

} // namespace tapefield
