#pragma once

#include <cmath>

namespace tapefield {

// 12 dB/oct TPT (zero-delay feedback) state-variable filter. Stable under fast
// cutoff modulation. g = tan(pi * fc / fs), k = damping (1/Q).
struct StateVariableFilter {
	float ic1;
	float ic2;
	float bpPrev;

	StateVariableFilter() : ic1(0.f), ic2(0.f), bpPrev(0.f) {}

	void reset() {
		ic1 = 0.f;
		ic2 = 0.f;
		bpPrev = 0.f;
	}

	void process(float x, float g, float k, float& lp, float& bp, float& hp) {
		float a1 = 1.f / (1.f + g * (g + k));
		float a2 = g * a1;
		float a3 = g * a2;
		float v3 = x - ic2;
		float v1 = a1 * ic1 + a2 * v3;
		float v2 = ic2 + a2 * ic1 + a3 * v3;
		ic1 = 2.f * v1 - ic1;
		ic2 = 2.f * v2 - ic2;
		if (!std::isfinite(ic1) || !std::isfinite(ic2) || !std::isfinite(v1) || !std::isfinite(v2)) {
			// Recover from a non-finite input or coefficient instead of latching.
			reset();
			lp = bp = hp = 0.f;
			return;
		}
		lp = v2;
		bp = v1;
		hp = x - k * v1 - v2;
		bpPrev = v1;
	}
};

} // namespace tapefield
