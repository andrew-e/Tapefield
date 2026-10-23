#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tapefield {

struct MimeoControls {
	float mix = 0.5f;
	float repeats = 0.4f;
	float halo = 0.2f;
	float zone = 0.5f;
	float color = 0.75f;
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

	bool hold = false;
	bool holdGate = false;
	bool flip = false;
	bool flipGate = false;
	bool skewOn = false;
	bool pingPong = false;
	bool swap = false;

	bool leftConnected = false;
	bool rightConnected = false;
	float audioL = 0.f;
	float audioR = 0.f;
};

struct MimeoOutputs {
	float l = 0.f;
	float r = 0.f;
	float rate = 0.f;
};

struct MimeoStatus {
	float zone = 0.f;
	float rate = 0.5f;
	float delayMs = 0.f;
	float repeats = 0.4f;
	float halo = 0.2f;
	float color = 0.75f;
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
	static constexpr float MAX_SECONDS = 42.5f;

	struct DelayBuffer {
		std::vector<float> data;
		int size = 0;
		int write = 0;
		void prepare(int n);
		void reset();
		float read(float pos) const;
		float readLinear(float pos) const;
		void push(float x);
	};

	struct SVF {
		float low = 0.f;
		float band = 0.f;
		void reset();
		void process(float x, float cutoff, float q, float sampleRate, float& lp, float& bp, float& hp);
	};

	struct ColorFilter {
		SVF svf;
		float sampleRate = 48000.f;
		float hp = 0.f;
		float hpCoeff = 0.f;
		void prepare(float sampleRate);
		void reset();
		float process(float x, float color);
	};

	struct Allpass {
		std::vector<float> data;
		int size = 0;
		int write = 0;
		void prepare(int n);
		void reset();
		float process(float x, float g);
	};

	struct Compressor {
		float env = 0.f;
		void reset();
		float process(float x, float sampleRate);
	};

	float sampleRate = 48000.f;
	DelayBuffer buf[2];
	int capacity = 0;
	int writePos = 0;
	bool prepared = false;

	ColorFilter colorFilter[2];
	Allpass haloAp[2][4];
	Compressor feedbackComp[2];

	float zoneSmooth = 0.5f;
	float rateSmooth = 0.5f;
	float repeatsSmooth = 0.4f;
	float haloSmooth = 0.2f;
	float colorSmooth = 0.75f;
	float mixSmooth = 0.5f;
	float microSmooth = 0.f;

	float delayA[2] = {0.f, 0.f};
	float delayB[2] = {0.f, 0.f};
	float fade = 0.f;
	int lastZone = -1;
	int lastTempoIndex = -1;

	float readL = 0.f;
	float readR = 0.f;
	float reversePhase[2] = {0.f, 0.f};
	float revPos[2] = {0.f, 0.f};
	bool flipPrev = false;
	bool holdPrev = false;
	bool skewPrev = false;
	float skewOffset = 0.f;
	float skewBase = 0.5f;
	int flippedChunk[2] = {0, 0};
	int chunkDir[2] = {-1, -1};

	float holdStart[2] = {0.f, 0.f};
	float holdLen[2] = {0.f, 0.f};
	float holdPhase[2] = {0.f, 0.f};

	bool tempoActive = false;
	float tempoPeriod = 0.f;
	float tempoClockPrev = false;
	float tempoTimer = 0.f;
	int tempoIndex = 0;

	float ratePhase[2] = {0.f, 0.f};
	float ratePulse[2] = {0.f, 0.f};

	uint32_t rng = 0x51ed270bu;

	MimeoStatus status;

	void prepare(float rate);
	void reset();
	void process(const MimeoControls& c, const MimeoOutputs& unused, MimeoOutputs& out);

	static float clamp01(float x) {
		return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
	}
};

} // namespace tapefield
