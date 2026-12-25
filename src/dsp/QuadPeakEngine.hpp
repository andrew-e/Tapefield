#pragma once

#include <cmath>
#include <cstdint>

#include "Halfband.hpp"
#include "StateVariableFilter.hpp"
#include "Wild.hpp"

namespace tapefield {

static const int QUAD_BINS = 64;
static const int QUAD_CORES = 4;

// Four 12 dB/oct state-variable cores, two per side. Cores 0/1 are the left
// pair, 2/3 the right pair. Spread moves each pair's two peaks apart around
// the shared Frequency. Accent A acts on the lower peak of each pair (cores
// 0 and 2), Accent B on the upper peak (cores 1 and 3).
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

	float spreadL; // 0..1
	float spreadLAtt;
	float spreadLCv;
	bool spreadLCvConnected;

	float spreadR;
	float spreadRAtt;
	float spreadRCv;
	bool spreadRCvConnected;

	float accentA; // volts
	float accentB; // volts
	bool accentConnected; // either accent input is patched

	float wild; // 0..1, knob plus CV

	bool lpRightConnected;
	bool bpRightConnected;
	bool hpRightConnected;

	QuadfilterControls() {
		inL = 0.f;
		inR = 0.f;
		level = 0.8f;
		levelCv = 0.f;
		levelCvConnected = false;
		freq = 0.5f;
		freq1Att = 0.f;
		freq1Cv = 0.f;
		freq2Cv = 0.f;
		q = 0.2f;
		qAtt = 0.f;
		qCv = 0.f;
		spreadL = 0.3f;
		spreadLAtt = 0.f;
		spreadLCv = 0.f;
		spreadLCvConnected = false;
		spreadR = 0.6f;
		spreadRAtt = 0.f;
		spreadRCv = 0.f;
		spreadRCvConnected = false;
		accentA = 0.f;
		accentB = 0.f;
		accentConnected = false;
		wild = 0.f;
		lpRightConnected = false;
		bpRightConnected = false;
		hpRightConnected = false;
	}
};

struct QuadfilterOutputs {
	float lpL, lpR;
	float bpL, bpR;
	float hpL, hpR;
	float pkL, pkR; // peak pass: the input with the resonant peaks added

	QuadfilterOutputs() {
		lpL = lpR = bpL = bpR = hpL = hpR = pkL = pkR = 0.f;
	}
};

struct QuadfilterStatus {
	float freqHz;
	float q;
	float spreadL;
	float spreadR;
	float levelGain;
	float peakHz[QUAD_CORES];
	float peakGain[QUAD_CORES];
	float lpResponse[2][QUAD_BINS]; // |H| of each pair's low-pass sum, linear
	float accentA;
	float accentB;
	int oversample; // 1, 2 or 4

	QuadfilterStatus() {
		freqHz = 20.f;
		q = 0.2f;
		spreadL = 0.f;
		spreadR = 0.f;
		levelGain = 0.f;
		accentA = 0.f;
		accentB = 0.f;
		oversample = 2;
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
	enum AccentModel {
		ACCENT_FULL,   // hard switch while high + ping + sweep
		ACCENT_SWEEP,  // envelope sweep only
		ACCENT_SWITCH, // hard switch only (audio-rate crunch)
		ACCENT_OFF,
		NUM_ACCENT_MODELS
	};

	// Calibration constants (see dev/calibration.md).
	static constexpr float Q_ZERO = 0.2f;        // knob position of zero resonance (9:00)
	static constexpr float K_ZERO = 1.41421356f; // damping at Q zero (Butterworth)
	static constexpr float K_MIN = 0.02f;        // damping at full Q (rings, never self-oscillates)
	static constexpr float K_MAX = 12.f;         // damping at full negative resonance
	static constexpr float K_LEVEL = 0.12f;      // level-dependent damping: louder signals ring less
	static constexpr float MAX_SPREAD_OCT = 2.f;
	static constexpr float DRIVE_KNEE = 1.2f;    // input soft clip starts at 6 V
	static constexpr float DRIVE_CEIL = 2.f;     // ...and approaches 10 V
	static constexpr float OUT_KNEE = 1.2f;
	static constexpr float OUT_CEIL = 2.f;
	static constexpr float LEVEL_UNITY = 0.8f;   // Level knob unity gain point (about 3:00)
	static constexpr float LEVEL_CURVE = 6.f;    // octaves of gain over the knob
	static constexpr float ACCENT_HIGH = 1.5f;   // Schmitt thresholds (V)
	static constexpr float ACCENT_LOW = 1.f;
	static constexpr float ACCENT_SWITCH_OCT = 0.5f;
	static constexpr float ACCENT_SWITCH_DAMP = 0.6f;
	static constexpr float ACCENT_SWEEP_OCT = 1.f;
	static constexpr float ACCENT_SWEEP_DAMP = 0.5f;
	static constexpr float ACCENT_DECAY_SECONDS = 0.15f;
	static constexpr float ACCENT_PING = 0.5f;   // impulse into the targeted cores (2.5 V)
	// Wild.
	static constexpr float WILD_THROW_OCT = 5.f;       // width of a throw at full Wild
	static constexpr float WILD_REACH_OCT = 3.f;       // furthest a peak strays from its knob position at full Wild
	static constexpr float WILD_REIN_PER_S = 10.f;     // pull on a peak that is out of reach after Wild has come down
	static constexpr float WILD_HUNT_OCT_PER_S = 2.5f; // drift of each peak towards the sound's energy
	static constexpr float WILD_RETURN_PER_S = 0.5f;   // pull back to the knobs
	static constexpr float WILD_ELBOW_OCT = 0.45f;     // peaks closer than this push each other apart
	static constexpr float WILD_ELBOW_PER_S = 9.f;
	static constexpr float WILD_HIT_LEVEL = 0.08f;     // onset threshold in the audio (1.0 = 5 V on both sides)
	static constexpr float WILD_HIT_GAP = 0.09f;       // s, shortest time between hits
	static constexpr float WILD_THROW_GAP = 0.02f;     // s, shortest time between throws (audio-rate accents)

	// Options. Written by the module before each process() call.
	int accentModel;
	int oversample; // 1, 2 or 4

	float sampleRate;
	bool prepared;
	QuadfilterStatus status;

	QuadPeakEngine();
	void prepare(float rate);
	// Coefficients only; filter state is kept (no click).
	void setSampleRate(float rate);
	void reset();
	void process(const QuadfilterControls& c, QuadfilterOutputs& out);
	void seedWild(float x) {
		fold.seed(x);
	}

	// Knob position -> damping k. Exposed for tests and displays.
	static float dampingForQ(float q);
	// Level knob (and Level CV) -> gain.
	static float levelGainFor(float level, float levelCv, bool cvConnected);

private:
	struct Core {
		StateVariableFilter svf;
		float fc;
		float k;
		float g;
		Core() : fc(1000.f), k(1.414f), g(0.f) {}
	};

	struct Accent {
		bool high;
		float env;
		Accent() : high(false), env(0.f) {}
	};

	enum OutIndex {
		O_LP_L,
		O_LP_R,
		O_BP_L,
		O_BP_R,
		O_HP_L,
		O_HP_R,
		O_PK_L,
		O_PK_R,
		O_COUNT
	};

	Core cores[QUAD_CORES];
	Accent accents[2];
	Upsampler2x upA[2];
	Upsampler2x upB[2][2];
	Decimator2x downA[O_COUNT];
	Decimator2x downB[O_COUNT][2];
	float accentDecay;
	int statusCounter;
	float ping[2];
	// Wild: how far each peak has wandered from its knobs, in octaves.
	WildAmount wild;
	WildFold fold;
	WildOnset onset;
	float hunt[QUAD_CORES] = {};
	float coreLevel[QUAD_CORES] = {};
	float sinceThrow[2] = {1.f, 1.f};
	bool hunting = false;
	int hitPair = 0;
	float binHz[QUAD_BINS];
	float lastIn[2] = {0.f, 0.f};
	float lastOut[O_COUNT] = {};

	void throwPeaks(int pair, float octaves);
	void wander(float oct[QUAD_CORES]);
	void processCores(float inL, float inR, float fs, float out[O_COUNT]);
	void updateStatus(float baseHz, float qBase, float spreadL, float spreadR, float levelGain);
};

} // namespace tapefield
