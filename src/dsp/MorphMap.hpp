#pragma once

#include <algorithm>
#include <cmath>

namespace tapefield {

struct MorphState {
	float density = 1.f;    // N: overlapping instances of the same gene (<1 = gap)
	bool timeStretch = false;
	float panWidth = 0.f;   // 0..1 random panning depth
	float pitchProb = 0.f;  // probability that instances 2..4 take a chord ratio
};

/**
 * Morph landmarks in true panel degrees (Rack knob = +-149.4 deg):
 *   full CCW   short gap before each gene
 *   ~8:30      seamless (a small plateau so it can be found by hand)
 *   ~11:00     2 instances; clocked time-stretch takes over above this
 *   ~1:00      3 instances, random panning starts
 *   ~2:30      4 instances, pitch randomisation starts
 */
struct MorphMap {
	static float X(float deg) {
		return 0.5f + deg / 298.8f;
	}

	static constexpr float MIN_DENSITY = 0.8f;

	static float density(float x) {
		x = std::max(0.f, std::min(1.f, x));
		const float xs[] = {0.f, X(-108.f), X(-102.f), X(-30.f), X(30.f), X(75.f), 1.f};
		const float ls[] = {std::log2(MIN_DENSITY), 0.f, 0.f, 1.f, 1.5849625f, 2.f, 2.f};
		for (int i = 1; i < 7; ++i) {
			if (x <= xs[i]) {
				float t = (x - xs[i - 1]) / std::max(1e-6f, xs[i] - xs[i - 1]);
				return std::exp2(ls[i - 1] + (ls[i] - ls[i - 1]) * t);
			}
		}
		return 4.f;
	}

	static MorphState evaluate(float x, float geneSeconds = 0.f) {
		(void) geneSeconds;
		x = std::max(0.f, std::min(1.f, x));
		MorphState s;
		s.density = density(x);
		s.timeStretch = x > X(-30.f);
		float p = (x - X(30.f)) / (1.f - X(30.f));
		p = std::max(0.f, std::min(1.f, p));
		s.panWidth = p * p * (3.f - 2.f * p);
		s.pitchProb = std::max(0.f, std::min(1.f, (x - X(75.f)) / (1.f - X(75.f))));
		return s;
	}

	/** The lowest knob position with this many genes. */
	static float knobForDensity(float n) {
		if (std::fabs(n - 1.f) < 0.005f)
			return seamless();
		if (n >= 4.f)
			return X(75.f);
		float lo = 0.f, hi = X(75.f);
		for (int i = 0; i < 40; ++i) {
			const float x = 0.5f * (lo + hi);
			if (density(x) < n)
				lo = x;
			else
				hi = x;
		}
		return hi;
	}

	// Knob position of the seamless point (default).
	static float seamless() {
		return X(-105.f);
	}
};

} // namespace tapefield
