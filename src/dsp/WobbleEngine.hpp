#pragma once

#include <cmath>
#include <cstdint>

#include "Wild.hpp"

namespace tapefield {

// Circuit-style chaotic random-voltage core.
//
// Signal flow (all internal voltages are in volts, 0..10 V unless noted):
//   vactrol-style clock control -> internal clock
//   S&H samples the Wobble oscillator's triangle (or the Smooth oscillator)
//   Spread crossfades the S&H input between the sample input (normalled to
//   the S&H's own output, which makes values cluster) and the internal source
//   Smooth = 2-pole low-pass of Stepped whose cutoff tracks the clock control
//   Smooth drives a linear oscillator; a second oscillator is phase-locked to
//   it and its loop voltage is the Wobble CV (it rings on every Stepped edge
//   because Stepped also scales the second oscillator's range)
//   Ring = XOR of the oscillator squares and the Steer input's comparator
struct WobbleControls {
	float egoId = 0.5f;      // Spread, 0..1
	float woggle = 0.2f;     // Wobble (loop time), 0..1
	float speed = 0.5f;      // Speed, 0..1
	float speedAtten = 0.f;  // Speed CV amount, 0..1
	float speedCv = 8.f;
	bool speedCvConnected = false;

	bool egoConnected = false;
	bool influenceConnected = false;
	bool externalClockConnected = false;
	float ego = 0.f;
	float influence = 0.f;
	float externalClock = 0.f;
	bool disturb = false;
	float wild = 0.f;        // 0..1, knob plus CV
};

struct WobbleOutputs {
	float smoothVco = 0.f;
	float ringMod = 0.f;
	float woggleVco = 0.f;
	float steppedCv = 0.f;
	float smoothCv = 0.f;
	float woggleCv = 0.f;
	float burst = 0.f;
	float clock = 0.f;
};

struct WobbleStatus {
	float egoId = 0.5f;
	float woggle = 0.2f;
	float speed = 0.5f;
	float clockHz = 1.f;
	float stepped = 0.f;   // normalised 0..1 (= 0..10 V) for displays
	float smooth = 0.f;
	float woggleCv = 0.f;
	float burstGate = 0.f;
	bool clockHigh = false;
	bool extClockHigh = false;
	bool sampleTick = false;
	float samplePulse = 0.f; // decays over ~35 ms after each S&H sample
	bool frozen = false;
	bool locked = false;
	uint32_t sampleCount = 0;
};

struct WobbleEngine {
	enum Detector { DETECTOR_PFD = 0, DETECTOR_XOR = 1 };
	enum SampleSource { SOURCE_WOBBLE_OSC = 0, SOURCE_SMOOTH_OSC = 1 };
	enum BurstRule { BURST_LOOP = 0, BURST_RUNS = 1 };

	// Options (persisted by the module).
	int detector = DETECTOR_PFD;
	int sampleSource = SOURCE_WOBBLE_OSC;
	int burstRule = BURST_LOOP;

	float sampleRate = 48000.f;
	float dt = 1.f / 48000.f;

	// Clock / vactrol.
	float ldrG = 1.f;
	float clockPhase = 0.f;
	float clockHz = 1.f;
	bool clockHigh = false;
	bool internalTick = false;
	// Wild: the Wobble CV, sampled at the start of each clock cycle, bends the clock.
	WildAmount wild;
	float wobbleHeld = 5.f;
	float vactrolOnCoeff = 0.f;
	float vactrolOffCoeff = 0.f;

	// Inputs.
	bool extState = false;
	bool disturbPrev = false;
	bool frozen = false;
	bool inflState = false;
	float inflPrev = 0.f;

	// S&H and lag.
	float stepped = 5.f;
	float s1 = 0.f, s2 = 5.f;
	float smooth = 5.f;
	float svfG = 0.f, svfK = 1.8f, svfDen = 1.f;

	// Oscillators and loop.
	float phS = 0.f, phW = 0.25f;
	float vc = 5.f, vloop = 5.f;
	bool up = false, dn = false;
	bool refPrev = false;
	float loopCoeff = 0.f;
	float leadRatio = 0.1f;

	// Band-limited audio outputs (1-sample latency for BLEP correction).
	struct Blep {
		float prevNaive = 0.f;
		float corrPrev = 0.f;
		float corrCur = 0.f;
		void edge(float delta, float d) {
			// d = fraction of a sample elapsed since the discontinuity, 0..1
			corrPrev += 0.5f * delta * d * d;
			corrCur += 0.5f * delta * (2.f * d - d * d - 1.f);
		}
		float process(float naive) {
			float y = prevNaive + corrPrev;
			prevNaive = naive;
			corrPrev = corrCur;
			corrCur = 0.f;
			return y;
		}
	};
	Blep squareBlep, ringBlep;
	float squareLevel = 1.f;
	float ringLevel = 1.f;

	// Burst.
	bool burstEnable = false;
	float burstGate = 0.f;

	uint32_t rng = 0x9e3779b9u;
	uint32_t sampleCount = 0;
	int controlCounter = 0;
	float samplePulse = 0.f;
	float samplePulseCoeff = 0.f;

	WobbleStatus status;

	// Sets coefficients only; keeps all state (safe to call on sample-rate change).
	void setSampleRate(float rate);
	// Legacy name kept for tests/tools: sets rate and resets state (not the seed).
	void prepare(float rate) {
		setSampleRate(rate);
		reset();
	}
	// Resets state but never the random seed.
	void reset();
	void seed(uint32_t s) {
		rng = s ? s : 0x9e3779b9u;
	}
	void process(const WobbleControls& c, WobbleOutputs& out);

	float rand01();
	float gaussian();
	static float clamp01(float x) {
		return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
	}
	static float clampf(float x, float lo, float hi) {
		return x < lo ? lo : (x > hi ? hi : x);
	}

private:
	void updateCoefficients(const WobbleControls& c);
};

} // namespace tapefield
