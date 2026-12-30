#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Wild.hpp"

namespace tapefield {

struct MimeoControls {
	float mix = 0.5f;
	float repeats = 0.4f;
	float halo = 0.2f;
	float zone = 0.43f;
	float color = 0.8f;
	float rate = 0.5f;

	float mixCv = 0.f;
	float repeatsCv = 0.f;
	float haloCv = 0.f;
	float zoneCv = 0.f;
	float colorCv = 0.f;
	float rateCv = 0.f;

	float mixAtten = 1.f;
	float zoneAtten = 0.f;
	float colorAtten = 0.f;
	float rateAtten = 0.f;

	bool mixCvConnected = false;
	bool repeatsCvConnected = false;
	bool haloCvConnected = false;
	bool zoneCvConnected = false;
	bool colorCvConnected = false;
	bool rateCvConnected = false;
	bool tempoConnected = false;
	float tempo = 0.f;
	float microRate = 0.f;

	float inputGainDb = 0.f;
	float wild = 0.f; // 0..1, knob plus CV

	bool hold = false;
	bool holdGate = false;
	bool flip = false;
	bool flipGate = false;
	bool skewOn = false;
	bool pingPong = false;
	bool swap = false;

	bool leftConnected = false;
	bool rightConnected = false;
	float audioL = 0.f; // 1.0 = 5 V
	float audioR = 0.f;
};

struct MimeoOutputs {
	float l = 0.f; // 1.0 = 5 V
	float r = 0.f;
	float rate = 0.f; // volts
};

struct MimeoStatus {
	float zone = 0.f;
	float rate = 0.5f;
	float delayMs = 0.f;
	float repeats = 0.4f;
	float halo = 0.2f;
	float color = 0.8f;
	float mix = 0.5f;
	float rateHz = 0.f;
	float inputGainDb = 0.f;
	bool hold = false;
	bool flip = false;
	bool skew = false;
	bool pingPong = false;
	bool swap = false;
	bool tempo = false;
	bool rateHigh = false;
};

struct MimeoEngine {
	static constexpr int ZONES = 8;
	static constexpr float MAX_SECONDS = 42.f;

	// Options (persisted by the module).
	bool zone1Exponential = false; // microRate tracks 1 V/oct in Zone 1 as well as Zone 0
	int noiseFloor = 0;            // 0 = quiet (-96 dBFS), 1 = vintage (-84 dBFS), 2 = off
	float crossfadeSeconds = 0.02f;

	// Power-of-two ring buffer with a masked write index. Reads take a delay
	// in samples (double), so precision never degrades with run time.
	struct DelayBuffer {
		std::vector<float> data;
		int mask = 0;
		void prepare(int capacityPow2);
		void reset();
		float read(int w, double delay) const;
	};

	struct TptSvf {
		float s1 = 0.f, s2 = 0.f;
		float g = 0.f, k = 1.4142f, a1 = 0.f, a2 = 0.f, a3 = 0.f;
		void set(float fc, float q, float sampleRate);
		void reset() {
			s1 = s2 = 0.f;
		}
		// Returns low-pass; band/high via references.
		float process(float x, float& bp, float& hp);
	};

	struct ColorParams {
		float lpHz = 20000.f, lpQ = 0.707f, fourPole = 0.f;
		float hpHz = 5.f;
		float bellHz = 1000.f, bellGain = 0.f;
		float shelfGain = 0.f;
		float drive = 0.f;   // 0 = linear
		float pregain = 1.f;
		float level = 1.f;
		float crush = 0.f;   // 0..1 early-digital grit
		float wet = 1.f;     // 0 at the neutral point
		float wow = 0.f;
		float loopTrim = 1.f; // keeps the loudest frequency from growing on every pass
	};

	struct ColorChannel {
		TptSvf lp1, lp2, hp, bell, shelf;
		float holdSample = 0.f;
		float holdPhase = 0.f;
		void reset();
		float process(float x, const ColorParams& p, float sampleRate);
	};

	struct ModAllpass {
		std::vector<float> data;
		int mask = 0;
		int w = 0;
		void prepare(int maxSamples);
		void reset();
		float process(float x, float delaySamples, float g);
	};

	struct Head {
		double delay = 1000.0;
	};

	float sampleRate = 48000.f;
	float dt = 1.f / 48000.f;
	DelayBuffer buf[2];
	int capacity = 0;
	int writeIdx = 0;
	bool prepared = false;

	ColorChannel colorCh[2];
	ColorParams colorParams;
	static constexpr int TRIM_STEPS = 80;
	float loopTrim[TRIM_STEPS + 1] = {};
	ModAllpass haloAp[2][4];
	float haloLen[2][4] = {};

	// Smoothing coefficients (computed once per sample rate).
	float kKnob30 = 0.f, kCv1 = 0.f, kMicro = 0.f, kParam = 0.f, kDelay = 0.f, kMix = 0.f;
	float limAttack = 0.f, limRelease = 0.f;

	float rateKnob1 = 0.5f, rateKnob2 = 0.5f, rateCvSmooth = 0.f;
	float repeatsSmooth = 0.4f;
	float haloSmooth = 0.2f;
	float colorSmooth = 0.8f;
	float mixSmooth = 0.5f;
	float microSmooth = 0.f;

	int zone = 3;
	int rateIndex = 6;

	Head cur[2], nxt[2];
	double pendDelay[2] = {0.0, 0.0};
	float xf = 1.f;
	bool fading = false;
	bool pending = false;
	bool firstRun = true;

	// Skew.
	bool skewPrev = false;
	float skewBase = 0.5f;
	float skewOffset = 0.f;
	float skewOffL = 0.f, skewOffR = 0.f;
	double baseDelay[2] = {0.3, 0.3};
	int baseZone = -1;
	float lastColor = -1.f;
	float inputGainLin = 1.f;
	float feedbackGain = 0.f;

	// Tempo.
	bool tempoState = false;
	bool tempoActive = false;
	bool tempoRunning = false;
	double tempoPeriod = 0.0;
	double tempoTimer = 0.0;
	int tempoEdges = 0;
	int tempoLockIndex = -1;
	double lastTempoTarget = 0.0;

	// Flip.
	bool flipPrev = false;
	float flipMix = 0.f;
	double revPhase[2] = {0.0, 0.0};
	double revSeg[2] = {1000.0, 1000.0};
	int tprCount = 0;

	// Hold.
	bool holdPrev = false;
	double holdPhase[2] = {0.0, 0.0};
	double holdStartOff[2] = {0.0, 0.0}; // samples behind the frozen write index
	double holdLen[2] = {1000.0, 1000.0};
	double holdNextStart[2] = {0.0, 0.0};
	double holdNextLen[2] = {1000.0, 1000.0};
	double holdXPhase[2] = {-1.0, -1.0};
	float holdMix = 0.f;

	// Feedback limiter / soft clip.
	float limEnv = 0.f;
	float adaaPrev[2] = {0.f, 0.f};

	// Rate output.
	double ratePhase[2] = {0.0, 0.0};
	float ratePulse[2] = {0.f, 0.f};

	// Wild: at the end of a repeat the echo may mishear it and come back at
	// another multiple of the repeat time.
	WildAmount wild;
	WildFold fold;
	float heard = 0.f;
	double mishear[2] = {1.0, 1.0};      // factor on each side's repeat time
	double plainDelay[2] = {0.0, 0.0};   // samples, before the factor
	bool misheard = false;               // crossfade to the new factor on the next sample

	float lfoPhase = 0.f;
	float wowPhase = 0.f;
	int controlCounter = 0;
	uint32_t rng = 0x51ed270bu;

	MimeoStatus status;

	void prepare(float rate);
	void reset();
	void process(const MimeoControls& c, const MimeoOutputs& unused, MimeoOutputs& out);

	static float clamp01(float x) {
		return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
	}
	static float zoneLo(int z);
	static float zoneHi(int z);
	static float tempoDivision(int idx);
	float repeatsGain(float r) const;
	void computeColor(float color);
	static void readColorTables(float color, ColorParams& p);
	float colorPeak(float color) const;
	void prepareLoopTrim();
	float noise();

private:
	void listenAgain(int ch, bool holding);
	double freeDelay(float r) const;
	void requestJump(const double target[2]);
	float readHead(int ch, double delay) const {
		return buf[ch].read(writeIdx, delay);
	}
};

} // namespace tapefield
