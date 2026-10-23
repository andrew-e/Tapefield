#pragma once

#include <algorithm>
#include <cmath>

namespace tapefield {

/** Gene size is a time window, measured in output seconds. */
struct GeneSizeMap {
	static float knobToSeconds(float x, float spliceSeconds) {
		x = std::max(0.f, std::min(1.f, x));
		spliceSeconds = std::max(0.001f, spliceSeconds);
		const float maxWindow = std::min(12.f, spliceSeconds);
		const float minWindow = 0.0005f;
		const float edge = 0.03f;

		if (x <= 0.f)
			return spliceSeconds;
		if (x < edge) {
			float t = x / edge;
			return spliceSeconds + (maxWindow - spliceSeconds) * t;
		}

		float t = (x - edge) / (1.f - edge);
		return maxWindow * std::pow(minWindow / maxWindow, t);
	}
};

} // namespace tapefield
