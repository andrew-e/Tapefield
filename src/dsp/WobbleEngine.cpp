#include "WobbleEngine.hpp"

#include <algorithm>

namespace tapefield {

namespace {
constexpr float PI = 3.14159265358979323846f;

float expMap(float x, float lo, float hi) {
	x = std::max(0.f, std::min(1.f, x));
	return lo * std::pow(hi / lo, x);
}

float softClip(float x) {
	if (x > 0.95f)
		return 0.95f + 0.05f * std::tanh((x - 0.95f) * 8.f);
	if (x < -0.95f)
		return -0.95f - 0.05f * std::tanh((-x - 0.95f) * 8.f);
	return x;
}
} // namespace

void WobbleEngine::prepare(float rate) {
	sampleRate = std::max(1000.f, rate);
	reset();
}

void WobbleEngine::reset() {
	clockPhase = 0.f;
	clockHigh = false;
	internalTick = false;
	extPrev = false;
	disturbPrev = false;
	frozen = false;
	stepped = 0.f;
	smooth = 0.f;
	woggle = 0.f;
	woggleVel = 0.f;
	noise = 0.f;
	noiseLow = 0.f;
	noiseMid = 0.f;
	smoothVcoPhase = 0.f;
	woggleVcoPhase = 0.f;
	shark = 0.f;
	square = 0.f;
	rng = 0x9e3779b9u ^ (uint32_t) (sampleRate * 13.f);
	burstRemaining = 0;
	burstGate = 0.f;
	sampleCount = 0;
	pitchPeriod = 0.f;
	lastInfluence = 0.f;
	pitchCv = 0.f;
	status = WobbleStatus();
}

float WobbleEngine::rand01() {
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return (float) (rng & 0x00ffffffu) / 16777215.f;
}

void WobbleEngine::process(const WobbleControls& c, WobbleOutputs& out) {
	const float dt = 1.f / sampleRate;
	const float speedCv = c.speedCvConnected ? std::max(0.f, std::min(8.f, c.speedCv)) : 8.f;
	float speedNorm = clamp01(c.speed + (speedCv / 8.f) * c.speedAtten);
	float rate = expMap(speedNorm, 1.f / 75.f, 200.f);
	clockHz = rate;

	clockPhase += rate * dt;
	internalTick = false;
	if (clockPhase >= 1.f) {
		clockPhase -= std::floor(clockPhase);
		internalTick = true;
	}
	clockHigh = clockPhase < 0.5f;

	// A small internal noise/chaos field. This is deliberately not a clean
	// white-noise source: the low-frequency component gives the S&H its
	// wandering, insect-like behavior.
	float white = rand01() * 2.f - 1.f;
	noiseLow += (white - noiseLow) * (1.f - std::exp(-2.f * PI * 70.f * dt));
	noiseMid += (white - noiseMid) * (1.f - std::exp(-2.f * PI * 6.f * dt));
	float chaos = 0.55f * noiseLow + 0.45f * noiseMid;
	noise = clamp01(0.5f + 0.55f * softClip(chaos * 1.7f));

	float egoNorm = clamp01(c.ego / 10.f);
	float source = c.egoConnected
		? (1.f - clamp01(c.egoId)) * egoNorm + clamp01(c.egoId) * noise
		: noise * clamp01(c.egoId);

	bool extHigh = c.externalClockConnected && c.externalClock > 1.f;
	bool extRising = extHigh && !extPrev;
	extPrev = extHigh;

	bool disturbPress = c.disturb && !disturbPrev;
	disturbPrev = c.disturb;
	bool disturbHeld = c.disturb;
	frozen = disturbHeld;

	bool sampleTick = false;
	float samplePulse = 0.f;
	if (c.externalClockConnected)
		sampleTick = extRising;
	else
		sampleTick = internalTick;
	if (disturbPress)
		sampleTick = true;
	else if (disturbHeld)
		sampleTick = false;

	if (sampleTick) {
		stepped = source;
		sampleCount++;
		samplePulse = 1.f;
	}
	else {
		samplePulse *= std::exp(-dt / 0.035f);
	}

	// LF398 hold-capacitor droop; important at very slow clock rates.
	if (!disturbHeld) {
		float droopTau = 3.5f;
		stepped *= std::exp(-dt / droopTau);
	}

	float lagTau = 2.2f * std::pow(0.008f, speedNorm);
	lagTau = std::max(0.015f, std::min(2.2f, lagTau));
	smooth += (stepped - smooth) * (1.f - std::exp(-dt / lagTau));

	// Woggle: a damped second-order PLL/lag loop. At low Woggle settings it is
	// underdamped and overshoots at step edges; at high settings it is slow
	// and heavily damped.
	float woggleNorm = clamp01(c.woggle);
	float influenceNorm = clamp01(c.influence / 10.f);
	float target = smooth;
	if (c.influenceConnected) {
		// With the external Ego path selected, an audio signal at Influence
		// produces a rough frequency-to-voltage response.
		if (c.egoConnected && c.egoId < 0.20f) {
			if (lastInfluence <= 0.f && c.influence > 0.f) {
				if (pitchPeriod > 0.f)
					pitchCv = clamp01(std::log2(1.f + sampleRate / pitchPeriod) / 10.f);
				pitchPeriod = 0.f;
			}
			pitchPeriod += dt;
			target = 0.12f * smooth + 0.88f * clamp01(pitchCv + influenceNorm * 0.25f);
		}
		else {
			target = smooth + (influenceNorm - 0.5f) * 0.08f;
		}
	}
	lastInfluence = c.influence;

	float fast = 1.f - woggleNorm;
	float wn = 2.f * PI * (1.2f + 10.f * fast);
	float zeta = 0.07f + 1.55f * woggleNorm;
	woggleVel += (wn * wn * (target - woggle) - 2.f * zeta * wn * woggleVel) * dt;
	woggleVel = std::max(-40.f, std::min(40.f, woggleVel));
	woggle += woggleVel * dt;
	if (woggle < 0.f) { woggle = 0.f; woggleVel *= 0.2f; }
	if (woggle > 1.f) { woggle = 1.f; woggleVel *= 0.2f; }

	// Audio VCOs. These are intentionally not 1V/oct; they are raw, coupled
	// oscillators whose pitch follows the state of the random system.
	float influenceAudio = c.influenceConnected ? c.influence / 5.f : 0.f;
	float egoAudio = c.egoConnected ? c.ego / 5.f : 0.f;
	float smoothFreq = 22.f * std::pow(2.f, 5.2f * speedNorm + 2.4f * clamp01(c.egoId) + 0.55f * influenceNorm + 0.35f * egoAudio);
	float woggleFreq = 22.f * std::pow(2.f, 4.2f * (1.f - woggleNorm) + 1.4f * clamp01(c.egoId) + 0.8f * woggle + 0.55f * influenceNorm + 0.35f * influenceAudio);
	smoothFreq = std::max(12.f, std::min(12000.f, smoothFreq));
	woggleFreq = std::max(12.f, std::min(12000.f, woggleFreq));

	smoothVcoPhase += smoothFreq * dt;
	smoothVcoPhase -= std::floor(smoothVcoPhase);
	woggleVcoPhase += woggleFreq * dt;
	woggleVcoPhase -= std::floor(woggleVcoPhase);

	// Sharktooth: a long rising fin and a short, steep falling edge.
	float p = smoothVcoPhase;
	if (p < 0.82f)
		shark = 2.f * (p / 0.82f) - 1.f;
	else
		shark = 1.f - 2.f * ((p - 0.82f) / 0.18f);
	shark = shark - 0.10f * std::sin(2.f * PI * p);
	square = woggleVcoPhase < 0.5f ? 1.f : -1.f;

	float ring = shark >= 0.f ? 1.f : -1.f;
	ring *= square >= 0.f ? 1.f : -1.f;
	if (c.influenceConnected)
		ring *= influenceAudio >= 0.f ? 1.f : -1.f;

	// Random gate burst. The probability and gate length are steered by the
	// three CV states, but remain clock-quantized.
	if ((internalTick || extRising) && !disturbHeld) {
		if (burstRemaining > 0) {
			burstRemaining--;
			burstGate = 1.f;
		}
		else {
			float pGate = 0.08f + 0.42f * clamp01((stepped + smooth + woggle) / 3.f);
			if (rand01() < pGate) {
				burstRemaining = 1 + (rand01() < 0.45f ? 1 : 0);
				burstGate = 1.f;
			}
			else {
				burstGate = 0.f;
			}
		}
	}
	if (disturbHeld)
		burstGate = burstGate > 0.5f ? 1.f : 0.f;

	out.smoothVco = shark * 5.f;
	out.ringMod = ring * 5.f;
	out.woggleVco = square * 5.f;
	out.steppedCv = stepped * 10.f;
	out.smoothCv = smooth * 10.f;
	out.woggleCv = clamp01(woggle + (c.influenceConnected ? influenceNorm * 0.10f : 0.f)) * 10.f;
	out.burst = burstGate * 10.f;
	out.clock = clockHigh ? 10.f : 0.f;

	status.egoId = c.egoId;
	status.woggle = c.woggle;
	status.speed = speedNorm;
	status.clockHz = rate;
	status.stepped = stepped;
	status.smooth = smooth;
	status.woggleCv = woggle;
	status.burstGate = burstGate;
	status.clockHigh = clockHigh;
	status.extClockHigh = extHigh;
	status.sampleTick = sampleTick;
	status.samplePulse = samplePulse;
	status.frozen = disturbHeld;
	status.sampleCount = sampleCount;
}

} // namespace tapefield
