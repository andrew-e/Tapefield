#pragma once

#include <cmath>
#include <cstdint>

#include "StateVariableFilter.hpp"

namespace tapefield {

static const int QUAD_BINS = 64;
static const int QUAD_CORES = 4;

struct QuadfilterControls {
	float inL; // 1.0 = 5 V
	float inR;

	float level; // 0..1
	float levelCv; // volts
	bool levelCvConnected;

	float freq; // 0..1
	float freq1Att; // -1..1
	float freq1Cv; // volts
	float freq2Cv; // volts

	float q; // 0..1
	float qAtt; // -1..1
	float qCv; // volts

	float radL; // 0..1
	float radLAtt;
	float radLCv;
	bool radLCvConnected;

	float radR;
	float radRAtt;
	float radRCv;
	bool radRCvConnected;

	float wildL; // volts
	float wildR; // volts

	bool lpRightConnected;
	bool bpRightConnected;
	bool hpRightConnected;

	QuadfilterControls() {
		inL = 0.f;
		inR = 0.f;
		level = 0.7f;
		levelCv = 0.f;
		levelCvConnected = false;
		freq = 0.5f;
		freq1Att = 0.f;
		freq1Cv = 0.f;
		freq2Cv = 0.f;
		q = 0.25f;
		qAtt = 0.f;
		qCv = 0.f;
		radL = 0.3f;
		radLAtt = 0.f;
		radLCv = 0.f;
		radLCvConnected = false;
		radR = 0.6f;
		radRAtt = 0.f;
		radRCv = 0.f;
		radRCvConnected = false;
		wildL = 0.f;
		wildR = 0.f;
		lpRightConnected = false;
		bpRightConnected = false;
		hpRightConnected = false;
	}
};

struct QuadfilterOutputs {
	float lpL, lpR;
	float bpL, bpR;
	float hpL, hpR;
	float spL, spR;

	QuadfilterOutputs() {
		lpL = lpR = bpL = bpR = hpL = hpR = spL = spR = 0.f;
	}
};

struct QuadfilterStatus {
	float freqHz;
	float q;
	float radL;
	float radR;
	float levelGain;
	float peakHz[QUAD_CORES];
	float peakGain[QUAD_CORES];
	float lpResponse[2][QUAD_BINS];
	float wildL;
	float wildR;
	bool oversample;

	QuadfilterStatus() {
		freqHz = 20.f;
		q = 0.25f;
		radL = 0.f;
		radR = 0.f;
		levelGain = 0.f;
		wildL = 0.f;
		wildR = 0.f;
		oversample = true;
		for (int i = 0; i < QUAD_CORES; ++i) {
			peakHz[i] = 20.f;
			peakGain[i] = 0.f;
		}
		for (int s = 0; s < 2; ++s)
			for (int b = 0; b < QUAD_BINS; ++b)
				lpResponse[s][b] = 0.f;
	}
};

class QuadPeakEngine {
public:
	// Options.
	int wildcardMode; // 0 inferred both, 1 cutoff only, 2 Q only, 3 off
	bool oversample;

	float sampleRate;
	bool prepared;
	QuadfilterStatus status;

	QuadPeakEngine();
	void prepare(float rate);
	void setSampleRate(float rate);
	void reset();
	void process(const QuadfilterControls& c, QuadfilterOutputs& out);

private:
	struct Core {
		StateVariableFilter svf;
		float fc;
		float k;
		float q;
		Core() : fc(1000.f), k(1.414f), q(0.25f) {}
	};

	struct Wildcard {
		float prev;
		float env;
		Wildcard() : prev(0.f), env(0.f) {}
		void reset() {
			prev = 0.f;
			env = 0.f;
		}
	};

	enum PostIndex {
		POST_LP_L,
		POST_LP_R,
		POST_BP_L,
		POST_BP_R,
		POST_HP_L,
		POST_HP_R,
		POST_SP_L,
		POST_SP_R,
		POST_COUNT
	};

	Core cores[QUAD_CORES];
	Wildcard wildL;
	Wildcard wildR;
	PostLowpass post[POST_COUNT];
	float prevInL;
	float prevInR;
	float postRate;
	int statusCounter;

	float updateWildcard(Wildcard& w, float in, bool right, float dt);
	void updatePost();
	void updateStatus(const QuadfilterControls& c, float baseHz, float qBase,
		float radL, float radR, float levelGain);
};

} // namespace tapefield
