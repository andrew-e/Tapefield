#pragma once

#include <algorithm>

namespace tapefield {

struct MorphState {
	float density = 1.f;
	float gapSeconds = 0.f;
	bool timeStretch = false;
};

struct MorphMap {
	static MorphState evaluate(float x, float geneSeconds) {
		(void) geneSeconds;
		x = std::max(0.f, std::min(1.f, x));
		MorphState s;
		if (x < 0.25f) {
			s.density = 1.f;
			s.gapSeconds = 0.05f * (1.f - x / 0.25f);
		}
		else {
			s.density = 1.f + 3.f * ((x - 0.25f) / 0.75f);
			s.gapSeconds = 0.f;
		}
		s.timeStretch = x > 0.5f;
		return s;
	}

	static float ratioForVoice(int voice) {
		switch (voice) {
			case 1: return 2.f;
			case 2: return 3.f;
			case 3: return 4.f;
			default: return 1.f;
		}
	}

	static float panForVoice(int voice) {
		switch (voice) {
			case 1: return -0.35f;
			case 2: return 0.35f;
			case 3: return 0.f;
			default: return 0.f;
		}
	}
};

} // namespace tapefield
