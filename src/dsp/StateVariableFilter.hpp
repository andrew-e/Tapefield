#pragma once

#include <cmath>

namespace tapefield {

// 12 dB/oct TPT state-variable filter. Stable under fast cutoff modulation.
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
		if (!std::isfinite(ic1) || !std::isfinite(ic2)) {
			ic1 = 0.f;
			ic2 = 0.f;
		}
		lp = v2;
		bp = v1;
		hp = x - k * v1 - v2;
		bpPrev = v1;
	}
};

// Fixed 2-pole Butterworth low-pass used as the anti-image filter after 2x
// processing. Cutoff is set once in prepare().
struct PostLowpass {
	float ic1;
	float ic2;
	float g;

	PostLowpass() : ic1(0.f), ic2(0.f), g(0.f) {}

	void reset() {
		ic1 = 0.f;
		ic2 = 0.f;
	}

	void setCutoff(float cutoffHz, float sampleRate) {
		float fc = cutoffHz;
		if (fc < 10.f)
			fc = 10.f;
		if (fc > sampleRate * 0.49f)
			fc = sampleRate * 0.49f;
		g = std::tan(3.14159265358979323846f * fc / sampleRate);
	}

	float process(float x) {
		const float k = 1.41421356f;
		float a1 = 1.f / (1.f + g * (g + k));
		float a2 = g * a1;
		float a3 = g * a2;
		float v3 = x - ic2;
		float v1 = a1 * ic1 + a2 * v3;
		float v2 = ic2 + a2 * ic1 + a3 * v3;
		ic1 = 2.f * v1 - ic1;
		ic2 = 2.f * v2 - ic2;
		if (!std::isfinite(ic1) || !std::isfinite(ic2)) {
			ic1 = 0.f;
			ic2 = 0.f;
		}
		return v2;
	}
};

inline float quadSoftClip(float x) {
	if (x > 3.f)
		return 1.f;
	if (x < -3.f)
		return -1.f;
	return std::tanh(x);
}

} // namespace tapefield
