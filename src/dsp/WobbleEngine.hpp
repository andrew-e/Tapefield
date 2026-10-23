#pragma once

#include <cmath>
#include <cstdint>

namespace tapefield {

struct WobbleControls {
	float egoId = 0.5f;
	float woggle = 0.2f;
	float speed = 0.5f;
	float speedAtten = 0.f;
	float speedCv = 8.f;
	bool speedCvConnected = false;

	bool egoConnected = false;
	bool influenceConnected = false;
	bool externalClockConnected = false;
	float ego = 0.f;
	float influence = 0.f;
	float externalClock = 0.f;
	bool disturb = false;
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
	float stepped = 0.f;
	float smooth = 0.f;
	float woggleCv = 0.f;
	float burstGate = 0.f;
	bool clockHigh = false;
	bool extClockHigh = false;
	bool sampleTick = false;
	float samplePulse = 0.f;
	bool frozen = false;
	uint32_t sampleCount = 0;
};

struct WobbleEngine {
	float sampleRate = 48000.f;

	float clockPhase = 0.f;
	float clockHz = 1.f;
	bool clockHigh = false;
	bool internalTick = false;

	bool extPrev = false;
	bool disturbPrev = false;
	bool frozen = false;

	float stepped = 0.f;
	float smooth = 0.f;
	float woggle = 0.f;
	float woggleVel = 0.f;
	float noise = 0.f;
	float noiseLow = 0.f;
	float noiseMid = 0.f;

	float smoothVcoPhase = 0.f;
	float woggleVcoPhase = 0.f;
	float shark = 0.f;
	float square = 0.f;

	uint32_t rng = 0x9e3779b9u;
	uint32_t burstRemaining = 0;
	float burstGate = 0.f;

	uint32_t sampleCount = 0;
	float pitchPeriod = 0.f;
	float lastInfluence = 0.f;
	float pitchCv = 0.f;

	WobbleStatus status;

	void prepare(float rate);
	void reset();
	void process(const WobbleControls& c, WobbleOutputs& out);

	float rand01();
	static float clamp01(float x) {
		return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
	}
};

} // namespace tapefield
