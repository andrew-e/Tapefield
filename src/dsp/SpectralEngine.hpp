#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "Wild.hpp"

namespace tapefield {

static const int SPECTRAL_PARTIALS = 128;
static const int SPECTRAL_MAX_SPECTRA = 1024;
static const int SPECTRAL_SLOTS = 16;
static const int SPECTRAL_DISPLAY_BINS = 64;

enum SpectralMode {
	SPECTRAL_LIVE = 0,  // analyse the input against Slide's fundamental
	SPECTRAL_ARRAY = 1, // play stored spectra
	SPECTRAL_NOISE = 2, // noise-modulated sine pair
	SPECTRAL_CHAOS = 3, // sine pair with modulators and feedback
	SPECTRAL_NUM_MODES = 4
};

enum SpectralSubMode {
	SPECTRAL_SUB_AUTO = 0, // envelope follower in Live, sub oscillator otherwise
	SPECTRAL_SUB_OSC = 1,
	SPECTRAL_SUB_STEPPED = 2,
	SPECTRAL_SUB_SMOOTH = 3,
	SPECTRAL_SUB_TRIANGLE = 4,
	SPECTRAL_SUB_RAMP = 5,
	SPECTRAL_NUM_SUB_MODES = 6
};

enum SpectralFollow {
	SPECTRAL_FOLLOW_OFF = 0,
	SPECTRAL_FOLLOW_ON = 1,
	SPECTRAL_FOLLOW_SYNC = 2
};

// NaN-safe clamp: a NaN input returns lo.
inline float spectralClamp(float x, float lo, float hi) {
	return x >= lo ? (x <= hi ? x : hi) : lo;
}

inline float spectralFinite(float x, float fallback = 0.f) {
	return std::isfinite(x) ? x : fallback;
}

inline float spectralNoteToHz(float knob, float fineOct, float voct) {
	return 16.351597f * std::exp2(knob * 9.f + fineOct + voct);
}

// Partials: harmonics open one after another in index order (so odd and even
// alternate), each over about one step of the control, from silence at 0 to
// every harmonic at 1. n is zero-based.
inline float spectralPartialGain(int n, float p) {
	p = spectralClamp(p, 0.f, 1.f);
	float open = (float) SPECTRAL_PARTIALS * p * p;
	return spectralClamp(open - (float) n, 0.f, 1.f);
}

// One array of up to 1024 amplitude spectra. Once published to a slot its
// contents never change; recording writes a separate scratch buffer that is
// swapped in when it is finished.
struct SpectralArrayData {
	std::vector<float> data;
	int count = 0;
	float gain = 1.f; // normalisation applied when read
	bool user = false;
	std::atomic<uint64_t> retiredAt{0};

	SpectralArrayData() {
		data.assign((size_t) SPECTRAL_MAX_SPECTRA * SPECTRAL_PARTIALS, 0.f);
	}
	float* frame(int i) { return &data[(size_t) i * SPECTRAL_PARTIALS]; }
	const float* frame(int i) const { return &data[(size_t) i * SPECTRAL_PARTIALS]; }
};

struct SpectralControls {
	// Per side, already combined with attenuverters by the Rack module.
	float freq[2];
	float fine[2];      // octaves
	float voct[2];      // volts
	float slide[2];     // 0..1
	float partials[2];  // 0..1
	float focus[2];     // 0..1
	float inLevel[2];   // 0..1 (In knob: Live gain / Even detune amount)
	float inCv[2];      // volts
	bool inCvConnected[2];
	float audioIn[2];   // 1.0 = 5 V

	float fmA; // 0..1, B core -> A banks
	float fmB; // 0..1, A core -> B banks

	float wild; // 0..1, knob plus CV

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
			inLevel[i] = 0.f;
			inCv[i] = 0.f;
			inCvConnected[i] = false;
			audioIn[i] = 0.f;
			clockConnected[i] = false;
			evenConnected[i] = false;
		}
		fmA = 0.f;
		fmB = 0.f;
		wild = 0.f;
	}
};

struct SpectralOutputs {
	float sine[2];  // 1.0 = 5 V
	float sub[2];   // audio: 1.0 = 5 V; CV: 0..1 of subScale
	float odd[2];
	float even[2];
	bool subIsCv[2];
	float subScale[2]; // volts per 1.0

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
	bool fineScan[2];
	int followMode;

	float freqHz[2];
	float analysisHz[2];
	float slideValue[2];
	float focusValue[2];
	float partialsValue[2];
	float fmIndex[2];

	float arrayPos[2];
	int arrayCount[2];
	bool arrayUser[2];
	bool recording[2];
	float recordProgress[2];

	int tuning; // 0 off, 1 green (unison/octave, fifth, fourth), 2 red (thirds, sixths)
	float spectrum[2][SPECTRAL_DISPLAY_BINS];

	bool subIsCv[2];
	float subLevel[2];

	SpectralStatus() {
		for (int i = 0; i < 2; ++i) {
			mode[i] = SPECTRAL_ARRAY;
			subMode[i] = SPECTRAL_SUB_AUTO;
			arraySlot[i] = 0;
			lowFreq[i] = false;
			fineScan[i] = false;
			freqHz[i] = 0.f;
			analysisHz[i] = 0.f;
			slideValue[i] = 0.5f;
			focusValue[i] = 0.5f;
			partialsValue[i] = 1.f;
			fmIndex[i] = 0.f;
			arrayPos[i] = 0.f;
			arrayCount[i] = 0;
			arrayUser[i] = false;
			recording[i] = false;
			recordProgress[i] = 0.f;
			subIsCv[i] = false;
			subLevel[i] = 0.f;
			for (int b = 0; b < SPECTRAL_DISPLAY_BINS; ++b)
				spectrum[i][b] = 0.f;
		}
		followMode = SPECTRAL_FOLLOW_OFF;
		tuning = 0;
	}
};

// Holds every array buffer for one engine. Slot pointers are read by the
// audio thread without locking. They are changed either by the audio thread
// (finished recording, delete) with try_lock, or by another thread (loading
// from disk) with lock. A replaced buffer is not reused until the audio
// thread has moved on by a few samples.
class SpectralArrayBank {
public:
	static const int POOL = SPECTRAL_SLOTS + 3; // per side

	SpectralArrayBank();
	const SpectralArrayData* get(int side, int slot) const {
		return slots[side][slot].load(std::memory_order_acquire);
	}
	const SpectralArrayData* defaultArray() const {
		return defaults.get();
	}
	// Audio thread.
	SpectralArrayData* scratch(int side) {
		return scratchBuf[side];
	}
	bool tryCommitScratch(int side, int slot, uint64_t epoch);
	bool tryClear(int side, int slot, uint64_t epoch);
	// Other threads (blocking).
	bool load(int side, int slot, const float* data, int frames, float gain, uint64_t epoch);
	void clearLocked(int side, int slot, uint64_t epoch);
	// Copies a slot for saving. Returns frames copied (0 for a default slot).
	int copy(int side, int slot, std::vector<float>& out, float& gain);
	// Changes whenever a slot's contents change.
	uint32_t version(int side, int slot) const {
		return versions[side][slot].load(std::memory_order_acquire);
	}
	std::mutex mutex;
	std::atomic<uint64_t> epoch{0};

private:
	std::unique_ptr<SpectralArrayData> defaults;
	std::unique_ptr<SpectralArrayData> pool[2][POOL];
	std::atomic<SpectralArrayData*> slots[2][SPECTRAL_SLOTS];
	std::atomic<uint32_t> versions[2][SPECTRAL_SLOTS];
	SpectralArrayData* scratchBuf[2];

	SpectralArrayData* findFree(int side, uint64_t epoch);
	void retire(SpectralArrayData* d, uint64_t epoch);
};

// Band-limited correction of hard-sync discontinuities: windowed-sinc
// residuals for a step, a change of slope and a change of curvature, applied
// around the event. Output is delayed by LATENCY samples so the correction
// can reach back before the event.
struct SyncCorrector {
	static const int LATENCY = 8;
	static const int SIZE = 32;
	float acc[SIZE];
	int64_t n;

	SyncCorrector() {
		reset();
	}
	void reset() {
		for (int i = 0; i < SIZE; ++i)
			acc[i] = 0.f;
		n = 0;
	}
	// Discontinuity d samples before the current sample (0 <= d < 1), with
	// jumps in value, slope (per sample) and curvature (per sample squared).
	void add(float d, float jump0, float jump1, float jump2);
	// Pushes the current (uncorrected) sample and returns the corrected
	// sample from LATENCY samples ago.
	float push(float x);
};

struct DelayLine {
	static const int SIZE = 16;
	float buf[SIZE];
	int pos;
	DelayLine() {
		reset();
	}
	void reset() {
		for (int i = 0; i < SIZE; ++i)
			buf[i] = 0.f;
		pos = 0;
	}
	float push(float x, int delay) {
		buf[pos] = x;
		float y = buf[(pos - delay + SIZE) & (SIZE - 1)];
		pos = (pos + 1) & (SIZE - 1);
		return y;
	}
};

class SpectralEngine {
public:
	static const int N = SPECTRAL_PARTIALS;
	static const int BLOCK = 16; // control-rate interval (samples)

	// Calibration constants (see dev/calibration.md).
	static constexpr float LF_DIVISOR = 64.f;
	static constexpr float FM_CYCLES = 4.f;          // peak phase deviation of the banks at full index (cycles)
	static constexpr float BANK_GAIN = 1.f;          // Odd/Even output gain
	static constexpr float NOISE_DEV_REL = 2.f;      // Noise sideband width, x core frequency at full Partials
	static constexpr float NOISE_DEV_HZ = 2000.f;    // ...plus this many Hz
	static constexpr float CHAOS_LEAK_PER_S = 240.f; // Chaos feedback leak (1/s)
	static constexpr float EF_SCALE = 8.f;           // envelope follower, volts at full scale
	static constexpr float TUNING_CENTS = 8.f;
	static constexpr float ANALYSIS_BW_MIN = 0.5f;  // Live capture band at Focus 0, x analysis fundamental
	static constexpr float ANALYSIS_BW_OCT = 1.3f;  // ...widening by this many octaves at full Focus
	// Wild.
	static constexpr float WILD_GLIDE_SECONDS = 0.012f; // glide to a new interval or array position
	static constexpr float WILD_NOTE_RATIO = 1.047f;    // a pitch change this large (0.8 semitone) is a new note
	static constexpr float WILD_NOTE_GAP = 0.05f;       // s, shortest time between prompted decisions
	static constexpr float WILD_DWELL_MIN = 1.f;        // s, unprompted decisions (a held note)...
	static constexpr float WILD_DWELL_RANGE = 4.f;      // ...come after 1 to 5 s
	static constexpr float WILD_CHAOS_SLIDE = 0.25f;    // Chaos: the least Slide the pairs argue with

	// Options. The Rack module changes them only from the audio thread.
	int mode[2];
	int subMode[2];
	int arraySlot[2];
	bool lowFreq[2];
	bool fineScan[2]; // Array mode: Focus is a fine position instead of spectral contrast
	bool liveSub[2];  // Live mode Auto: sub oscillator instead of envelope follower
	int followMode;

	float sampleRate;
	bool prepared;
	SpectralStatus status;
	SpectralArrayBank bank;

	SpectralEngine();
	void setSampleRate(float rate);
	void prepare(float rate);
	// Clears voices and aborts any recording; keeps arrays and the random seed.
	void reset();
	void seed(uint32_t s);
	void process(const SpectralControls& c, SpectralOutputs& out);

	// Audio thread (or before processing starts).
	// A clock edge. Manual clocks (the Shift button) step and clock like any
	// other, but do not make a following capture clocked.
	void clockEdge(int side, bool manual = false);
	void tapTempo(int side, float periodSeconds);
	bool startRecording(int side);
	void stopRecording(int side);
	void deleteArray(int side, int slot);
	bool isRecording(int side) const {
		return sides[side].recording;
	}
	int recordedCount(int side) const {
		return sides[side].recordCount;
	}
	float cvRate(int side) const {
		return sides[side].cvRateHz;
	}
	void setCvRate(int side, float hz) {
		sides[side].cvRateHz = spectralClamp(hz, 0.125f, 1000.f);
	}
	int clockSteps(int side) const {
		return sides[side].clockSteps;
	}
	// A clear that could not take the bank lock yet; it is retried each sample.
	bool deletePending(int side) const {
		return deleteRequest[side] >= 0;
	}

	// Tests: jump the internal sample clock (e.g. to simulate long uptimes).
	void debugSetTime(int64_t samples) {
		sampleCounter = samples;
	}
	float debugPartial(int side, int n) const {
		return sides[side].spec[n];
	}
	static float noteToHz(float knob, float fineOct, float voct) {
		return spectralNoteToHz(knob, fineOct, voct);
	}
	// Even-bank detune (octaves) for a mode and In knob/CV.
	static float evenDetune(int mode, float knob, float cv, bool cvConnected);
	// Live-mode input gain for the In knob.
	static float liveGain(float knob);
	// Tuning interval light for a frequency ratio: 0 off, 1 green, 2 red.
	static int tuningFor(float fA, float fB);

private:
	struct Side {
		// Phases in cycles [0, 1).
		double phaseOdd;
		double phaseEven;
		double corePhase;
		double subPhase;
		double analysisPhase;
		double pairOdd;
		double pairEven;
		float f0;
		float fEven;
		float fmIndex;
		float spec[N];       // current per-harmonic amplitudes (interpolated)
		float specTarget[N];
		float specStep[N];
		float pg[N];         // Partials gains
		float lastPartials;
		// Live analysis: heterodyne channel per harmonic.
		float hetRe1[N], hetIm1[N], hetRe2[N], hetIm2[N], hetRe3[N], hetIm3[N], hetRe4[N], hetIm4[N];
		float env[N];
		float hetCoef;
		float envAtt;
		float envRel;
		// Envelope follower.
		float ef;
		// Sub/CV.
		double cvPhase;
		float cvRateHz;
		int64_t cvLastEdge;
		float randStep;
		float randTarget;
		float randSmooth;
		int64_t lastClock;
		// Array.
		int clockSteps;
		float arrayPos;
		// Recording.
		bool recording;
		bool recordClocked;
		bool recordTick;
		bool finalizePending;
		int recordCount;
		int recordSlot;
		double recordTimer;
		float recordPeak;
		// Noise / Chaos.
		float noiseLp;
		float noiseHp;
		float chaosA, chaosB, chaosC, chaosD;
		// Bank sync (side B).
		bool wrapOdd, wrapEven;
		float wrapFracOdd, wrapFracEven; // fraction of a sample since the wrap
		SyncCorrector corrOdd, corrEven; // Odd/Even outputs (with sync correction)
		DelayLine delaySine, delaySub;   // keep Sine/Sub aligned with Odd/Even
		// Mode change fade.
		int pendingMode;
		float modeFade;
		int lastMode;
		uint32_t rng;
		int blockCounter;
		// Wild.
		WildFold fold;
		float heardOdd = 0.f, heardEven = 0.f; // low-passed memory of the banks
		float wildDwell = 0.f;                 // s until an unprompted decision
		float wildSince = 1.f;
		float wildNoteHz = 0.f;
		bool wildClock = false;
		float slideTo = 0.f, slideNow = 0.f;   // offset on Slide (Array, Noise)
		float evenTo = 0.f, evenNow = 0.f;     // interval of the Even bank, octaves
		float bendTo[2] = {0.f, 0.f};          // Chaos: interval of each pair, octaves
		float bendNow[2] = {0.f, 0.f};

		Side();
	};

	Side sides[2];
	WildAmount wild;
	int64_t sampleCounter;
	bool pendingClock[2];
	bool pendingExternal[2];
	float pendingTapPeriod[2];
	int deleteRequest[2];

	void initSide(int s);
	void wildSide(int s, float f0, SpectralControls& c);
	void controlBlock(int s, float f0, const SpectralControls& c);
	void processSide(int s, float f0, const SpectralControls& c, float fmDepth, float fmHz,
		float fmMod, bool syncOdd, float syncFracOdd, bool syncEven, float syncFracEven, SpectralOutputs& out);
	void analyze(int s, float input, float analysisHz);
	void readArray(int s, float slide, float focus, float* out);
	float updateCV(int s, float dt);
	void captureSpectrum(int s, float partials);
	void finalizeRecording(int s);
	void abortRecording(int s);
	float bankSum(const Side& sd, double phase, int parity, float fBank, float fmCycles, float dev, float fmHz) const;
	// Derivatives of bankSum with respect to phase (cycles): order 1 or 2.
	float bankDerivative(const Side& sd, double phase, int parity, float fBank, float fmCycles, float dev, float fmHz, int order) const;
	void updateStatus(const SpectralControls& c, const SpectralOutputs& out);
	float rand01(int s);
};

} // namespace tapefield
