#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tapefield {

static const int SPECTRAL_PARTIALS = 128;
static const int SPECTRAL_MAX_SPECTRA = 1024;
static const int SPECTRAL_SLOTS = 16;
static const int SPECTRAL_DISPLAY_BINS = 64;

enum SpectralMode {
	SPECTRAL_SAM = 0,
	SPECTRAL_SAO = 1,
	SPECTRAL_NOISE = 2,
	SPECTRAL_CHAOS = 3
};

enum SpectralSubMode {
	SPECTRAL_SUB_AUTO = 0,
	SPECTRAL_SUB_OSC = 1,
	SPECTRAL_SUB_STEPPED = 2,
	SPECTRAL_SUB_SMOOTH = 3,
	SPECTRAL_SUB_TRIANGLE = 4,
	SPECTRAL_SUB_RAMP = 5
};

enum SpectralFollow {
	SPECTRAL_FOLLOW_OFF = 0,
	SPECTRAL_FOLLOW_ON = 1,
	SPECTRAL_FOLLOW_SYNC = 2
};

inline float spectralClamp(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

inline float spectralNoteToHz(float knob, float fineOct, float voct) {
	return 16.351597f * std::pow(2.f, knob * 9.f + fineOct + voct);
}

// Combined amplitude/timbre gate. n is zero-based. At p=0 every harmonic is
// silent; at p=1 every harmonic is open. Lower harmonics open first, so the
// odd and even outputs are emphasised alternately as the control rises.
inline float spectralPartialGain(int n, float p) {
	float x = (float) (n + 1) / (float) SPECTRAL_PARTIALS;
	float start = std::pow(x, 1.2f) * 0.88f;
	float width = 0.12f;
	return spectralClamp((p - start) / width, 0.f, 1.f);
}

struct SpectralArray {
	std::vector<float> data;
	int count;
	bool user;
	bool dirty;

	SpectralArray() : count(0), user(false), dirty(false) {
		data.assign((size_t) SPECTRAL_MAX_SPECTRA * SPECTRAL_PARTIALS, 0.f);
	}
	void clear() {
		std::fill(data.begin(), data.end(), 0.f);
		count = 0;
		user = false;
		dirty = false;
	}
	float* frame(int i) { return &data[(size_t) i * SPECTRAL_PARTIALS]; }
	const float* frame(int i) const { return &data[(size_t) i * SPECTRAL_PARTIALS]; }
};

struct SpectralControls {
	// Per side, already combined with attenuverters by the Rack module.
	float freq[2];
	float fine[2];       // octaves
	float voct[2];       // volts
	float slide[2];      // 0..1
	float partials[2];   // 0..1
	float focus[2];      // 0..1
	float inLevel[2];    // 0..1
	float inCv[2];       // volts
	bool inCvConnected[2];
	float audioIn[2];    // 1.0 = 5 V

	float fmA;           // 0..1, B -> A
	float fmB;           // 0..1, A -> B

	float clock[2];      // volts
	bool clockConnected[2];

	bool evenConnected[2];

	SpectralControls() {
		for (int i = 0; i < 2; ++i) {
			freq[i] = 0.5f;
			fine[i] = 0.f;
			voct[i] = 0.f;
			slide[i] = 0.5f;
			partials[i] = 1.f;
			focus[i] = 0.5f;
			inLevel[i] = 0.5f;
			inCv[i] = 0.f;
			inCvConnected[i] = false;
			audioIn[i] = 0.f;
			clock[i] = 0.f;
			clockConnected[i] = false;
			evenConnected[i] = false;
		}
		fmA = 0.f;
		fmB = 0.f;
	}
};

struct SpectralOutputs {
	float sine[2];
	float sub[2];
	float odd[2];
	float even[2];
	bool subIsCv[2];
	float subScale[2]; // 5, 8 or 10 V

	SpectralOutputs() {
		for (int i = 0; i < 2; ++i) {
			sine[i] = 0.f;
			sub[i] = 0.f;
			odd[i] = 0.f;
			even[i] = 0.f;
			subIsCv[i] = false;
			subScale[i] = 5.f;
		}
	}
};

struct SpectralStatus {
	int mode[2];
	int subMode[2];
	int arraySlot[2];
	bool lowFreq[2];
	bool planar[2];
	int followMode;

	float freqHz[2];
	float slideValue[2];
	float focusValue[2];
	float partialsValue[2];
	float fmIndex[2];

	float arrayPos[2];
	int arrayCount[2];
	bool recording[2];
	float recordProgress[2];
	bool clockHigh[2];

	int tuning; // 0 off, 1 green, 2 red
	float spectrum[2][SPECTRAL_DISPLAY_BINS];

	bool subIsCv[2];
	float ef[2];
	float subLevel[2];

	SpectralStatus() {
		for (int i = 0; i < 2; ++i) {
			mode[i] = SPECTRAL_SAO;
			subMode[i] = SPECTRAL_SUB_AUTO;
			arraySlot[i] = 0;
			lowFreq[i] = false;
			planar[i] = false;
			freqHz[i] = 0.f;
			slideValue[i] = 0.5f;
			focusValue[i] = 0.5f;
			partialsValue[i] = 1.f;
			fmIndex[i] = 0.f;
			arrayPos[i] = 0.f;
			arrayCount[i] = 0;
			recording[i] = false;
			recordProgress[i] = 0.f;
			clockHigh[i] = false;
			subIsCv[i] = false;
			ef[i] = 0.f;
			subLevel[i] = 0.f;
			for (int b = 0; b < SPECTRAL_DISPLAY_BINS; ++b)
				spectrum[i][b] = 0.f;
		}
		followMode = SPECTRAL_FOLLOW_OFF;
		tuning = 0;
	}
};

class SpectralEngine {
public:
	static const int N = SPECTRAL_PARTIALS;
	static const int MAX_SPECTRA = SPECTRAL_MAX_SPECTRA;
	static const int SLOTS = SPECTRAL_SLOTS;

	// Options, set by the Rack module.
	int mode[2];
	int subMode[2];
	int arraySlot[2];
	bool lowFreq[2];
	bool planar[2];
	bool samSub[2];
	int followMode;

	float sampleRate;
	bool prepared;
	SpectralStatus status;
	uint32_t rngState;

	SpectralEngine();
	void setSampleRate(float rate);
	void prepare(float rate);
	void reset();
	void seed(uint32_t s);
	void process(const SpectralControls& c, SpectralOutputs& out);

	void clockEdge(int side, bool fromInput);
	void manualClock(int side);
	void tapTempo(int side, float periodSeconds);

	bool startRecording(int side);
	void stopRecording(int side);
	bool isRecording(int side) const { return sides[side].recording; }
	int recordedCount(int side) const { return sides[side].recordCount; }

	SpectralArray& array(int side, int slot) { return arrays[side][slot]; }
	const SpectralArray& array(int side, int slot) const { return arrays[side][slot]; }
	void deleteArray(int side, int slot);
	void makeDefaultArray(int side, int slot);	void loadArray(int side, int slot, const float* data, int count);
	int copyArray(int side, int slot, float* data, int maxFrames) const;
	void makeDefaultArrays();

	float debugPartial(int side, int n) const { return sides[side].spec[n]; }
	static float noteToHz(float knob, float fineOct, float voct) {
		return spectralNoteToHz(knob, fineOct, voct);
	}

private:
	struct Band {
		float ic1;
		float ic2;
		float env;
		Band() : ic1(0.f), ic2(0.f), env(0.f) {}
	};

	struct Side {
		float phaseOdd;
		float phaseEven;
		float cleanPhase;
		float pairOdd;
		float pairEven;
		float subPhase;
		float f0;
		float detune;
		float spec[N];
		float bandsG[N];
		float bandsK[N];
		float bandsA1[N];
		float bandsA2[N];
		float bandsA3[N];
		Band bands[N];
		int coefCounter;
		float envAtt;
		float envRel;
		float ef;
		float cvPhase;
		float cvRateHz;
		float cvLastEdge;
		float randStep;
		float randTarget;
		float randSmooth;
		int clockSteps;
		float lastClockTime;
		bool clockConnected;
		bool clockHigh;
		bool recording;
		bool recordClocked;
		bool recordTick;
		bool recordStarted;
		int recordCount;
		int recordSlot;
		double recordTimer;
		float recordPeak;
		bool wrapOdd;
		bool wrapEven;
		float noiseLp;
		float noiseHp;
		float chaosA;
		float chaosB;
		float chaosC;
		float chaosD;
		float arrayPos;
		float lastPartials;
		float pg[N];
		uint32_t rng;
		int displayCounter;
		int lastMode;

		Side() {
			phaseOdd = 0.f;
			phaseEven = 0.f;
			cleanPhase = 0.f;
			pairOdd = 0.f;
			pairEven = 0.f;
			subPhase = 0.f;
			f0 = 0.f;
			detune = 0.f;
			for (int i = 0; i < N; ++i) {
				spec[i] = 0.f;
				bandsG[i] = 0.f;
				bandsK[i] = 1.f;
				bandsA1[i] = 0.f;
				bandsA2[i] = 0.f;
				bandsA3[i] = 0.f;
				pg[i] = 0.f;
			}
			coefCounter = 0;
			envAtt = 0.01f;
			envRel = 0.001f;
			ef = 0.f;
			cvPhase = 0.f;
			cvRateHz = 1.f;
			cvLastEdge = -1.f;
			randStep = 0.5f;
			randTarget = 0.5f;
			randSmooth = 0.5f;
			clockSteps = 0;
			lastClockTime = -1.f;
			clockConnected = false;
			clockHigh = false;
			recording = false;
			recordClocked = false;
			recordTick = false;
			recordStarted = false;
			recordCount = 0;
			recordSlot = 0;
			recordTimer = 0.0;
			recordPeak = 0.f;
			wrapOdd = false;
			wrapEven = false;
			noiseLp = 0.f;
			noiseHp = 0.f;
			chaosA = 0.f;
			chaosB = 0.f;
			chaosC = 0.f;
			chaosD = 0.f;
			arrayPos = 0.f;
			lastPartials = -1.f;
			rng = 0x9e3779b9u;
			displayCounter = 0;
			lastMode = -1;
		}
	};

	Side sides[2];
	SpectralArray arrays[2][SLOTS];
	SpectralArray defaultTemplate;
	bool arraysReady;
	float timeSeconds;
	bool pendingClock[2];
	bool pendingClockFromInput[2];
	bool pendingManual[2];
	float pendingTapPeriod[2];

	void initSide(int s);
	void processSide(int s, float f0, const SpectralControls& c, float fmDepth, float fmMod,
		bool syncOdd, bool syncEven, SpectralOutputs& out);
	void updateAnalyzerCoefficients(int s, float f0, float focus);
	void analyze(int s, float input, float f0, float focus);
	void readArray(int s, float slide, float focus, float* out, float& posOut);
	float updateCV(int s, int subMode, float dt);
	void captureSpectrum(int s, float partials);
	void finalizeRecording(int s);
	void updateStatus(const SpectralControls& c, const SpectralOutputs& out);
	float rand01(int s);
	static float softClip(float x);
	static float polyBlep(float t, float dt);
};

} // namespace tapefield
