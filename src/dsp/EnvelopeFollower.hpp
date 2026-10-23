#pragma once

#include <cmath>

namespace tapefield {

struct EnvelopeFollower {
	float value = 0.f;
	float attack = 0.005f;
	float release = 0.12f;

	void reset() {
		value = 0.f;
	}

	float process(float in, float sampleTime) {
		float rectified = std::fabs(in);
		float coefficient = rectified > value ? attack : release;
		if (coefficient <= 0.f)
			coefficient = 0.001f;
		float alpha = 1.f - std::exp(-sampleTime / coefficient);
		value += (rectified - value) * alpha;
		return value;
	}
};

} // namespace tapefield
