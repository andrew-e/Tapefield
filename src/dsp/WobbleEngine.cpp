#include "WobbleEngine.hpp"

#include <algorithm>

namespace tapefield {

namespace {
constexpr float PI = 3.14159265358979323846f;

// Calibration constants. These are starting points derived from the circuit
// topology and component data; see dev/calibration.md.
constexpr float kKnobCurrentRange = 2400.f; // knob spans 1..2400 -> 1/60 Hz .. 40 Hz
constexpr float kCvCurrent = 9600.f;        // +8 V x full amount adds 160 Hz
constexpr float kVactrolOn = 0.0025f;       // s, LED-current rise
constexpr float kVactrolOff = 0.035f;       // s, LED-current fall
constexpr float kSmoothRatio = 0.3f;        // Smooth cutoff / clock-control rate
constexpr float kSmoothQ = 0.55f;
constexpr float kVcoMinHz = 30.f;
constexpr float kVcoHzPerVolt = 200.f;
constexpr float kRangeBase = 0.6f;          // Wobble oscillator range at Stepped = 0 V
constexpr float kRangePerVolt = 0.08f;      // ...per volt of Stepped
constexpr float kSteerToOsc = 0.5f;         // Steer volts into the Smooth oscillator
constexpr float kSteerToCv = 0.1f;          // Steer volts added to the Wobble CV
constexpr float kDroopVoltsPerSecond = 0.002f;
constexpr float kAnalogNoise = 0.02f;       // V RMS on the sampled waveform
constexpr float kSharkPeak = 0.75f;         // fraction of the cycle spent rising
constexpr float kSharkCurve = 3.f;
constexpr float kWildClockOct = 0.5f;       // Wild: clock octaves per volt of Wobble CV away from 5 V
constexpr int kControlInterval = 16;

float tri(float p) {
	return p < 0.5f ? 2.f * p : 2.f - 2.f * p;
}

float shark(float p) {
	static const float norm = 1.f / (1.f - std::exp(-kSharkCurve));
	if (p < kSharkPeak)
		return (1.f - std::exp(-kSharkCurve * p / kSharkPeak)) * norm;
	float q = (p - kSharkPeak) / (1.f - kSharkPeak);
	return (1.f - q) * (1.f - q);
}
} // namespace

void WobbleEngine::setSampleRate(float rate) {
	sampleRate = std::max(1000.f, rate);
	dt = 1.f / sampleRate;
	vactrolOnCoeff = 1.f - std::exp(-dt / kVactrolOn);
	vactrolOffCoeff = 1.f - std::exp(-dt / kVactrolOff);
	samplePulseCoeff = std::exp(-dt / 0.035f);
	svfK = 1.f / kSmoothQ;
	controlCounter = 0;
}

void WobbleEngine::reset() {
	ldrG = 1.f;
	clockPhase = 0.f;
	clockHz = 1.f / 60.f;
	clockHigh = false;
	internalTick = false;
	wobbleHeld = 5.f;
	extState = false;
	disturbPrev = false;
	frozen = false;
	inflState = false;
	inflPrev = 0.f;
	stepped = 5.f;
	s1 = 0.f;
	s2 = 5.f;
	smooth = 5.f;
	phS = 0.f;
	phW = 0.25f;
	vc = 5.f;
	vloop = 5.f;
	up = dn = false;
	refPrev = false;
	squareBlep = Blep();
	ringBlep = Blep();
	squareLevel = 1.f;
	ringLevel = -1.f;
	burstEnable = false;
	burstGate = 0.f;
	sampleCount = 0;
	controlCounter = 0;
	samplePulse = 0.f;
	status = WobbleStatus();
}

float WobbleEngine::rand01() {
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return (float) (rng & 0x00ffffffu) / 16777215.f;
}

float WobbleEngine::gaussian() {
	// Irwin-Hall approximation, unit variance.
	float s = rand01() + rand01() + rand01() + rand01() - 2.f;
	return s * 1.7320508f;
}

void WobbleEngine::updateCoefficients(const WobbleControls& c) {
	// Smooth: 2-pole TPT state-variable low-pass whose cutoff follows the
	// clock *control* (the shared vactrol), not an external clock.
	float fc = clampf(kSmoothRatio * ldrG / 60.f, 0.0005f, 0.2f * sampleRate);
	svfG = std::tan(PI * fc * dt);
	svfDen = 1.f / (1.f + svfK * svfG + svfG * svfG);

	// Wobble loop: Wobble knob sets the lag-lead loop time, 20 ms .. 1 s.
	float tauW = 0.02f * std::pow(50.f, clamp01(c.woggle));
	loopCoeff = 1.f - std::exp(-dt / tauW);
	leadRatio = 0.1f;
}

void WobbleEngine::process(const WobbleControls& c, WobbleOutputs& out) {
	if (controlCounter <= 0) {
		controlCounter = kControlInterval;
		updateCoefficients(c);
	}
	controlCounter--;

	// 1. Clock: knob and Speed CV sum as LED currents into one vactrol.
	float iKnob = std::pow(kKnobCurrentRange, clamp01(c.speed));
	wild.process(c.wild, dt);
	if (wild.smooth > 0.f) {
		// Wild: the loop leans on the clock that drives it, so time bunches up
		// and hesitates.
		iKnob *= std::exp2(wild.smooth * kWildClockOct * (wobbleHeld - 5.f));
	}
	float cvV = c.speedCvConnected ? clampf(c.speedCv, 0.f, 8.f) : 8.f;
	float iLed = iKnob + kCvCurrent * (cvV / 8.f) * clamp01(c.speedAtten);
	ldrG += (iLed - ldrG) * (iLed > ldrG ? vactrolOnCoeff : vactrolOffCoeff);
	clockHz = ldrG / 60.f;
	clockPhase += clockHz * dt;
	internalTick = false;
	if (clockPhase >= 1.f) {
		clockPhase -= std::floor(clockPhase);
		internalTick = true;
		wobbleHeld = vc;
	}
	clockHigh = clockPhase < 0.5f;

	// 2. External clock (Schmitt trigger) and Sample button.
	bool extRising = false;
	if (c.externalClockConnected) {
		if (!extState && c.externalClock >= 1.f) {
			extState = true;
			extRising = true;
		}
		else if (extState && c.externalClock <= 0.4f) {
			extState = false;
		}
	}
	else {
		extState = false;
	}

	bool disturbPress = c.disturb && !disturbPrev;
	disturbPrev = c.disturb;
	bool disturbHeld = c.disturb && !disturbPress;
	frozen = c.disturb;

	bool sampleTick = c.externalClockConnected ? extRising : internalTick;
	if (disturbPress)
		sampleTick = true;
	else if (disturbHeld)
		sampleTick = false;

	// 3. Sample & hold with Spread as self-feedback clustering.
	if (sampleTick) {
		float internal;
		if (sampleSource == SOURCE_SMOOTH_OSC)
			internal = 10.f * shark(phS);
		else
			internal = 10.f * tri(phW);
		internal += kAnalogNoise * gaussian();
		float id = clamp01(c.egoId);
		float idEff = 0.003f + 0.997f * id; // never fully zero, so lock-ups stay escapable
		float egoSrc = c.egoConnected ? clampf(c.ego, -10.f, 10.f) : stepped;
		stepped = egoSrc + idEff * (internal - egoSrc);
		sampleCount++;
		samplePulse = 1.f;
	}
	else {
		samplePulse *= samplePulseCoeff;
	}

	// Hold-capacitor leakage: millivolts per second, linear, also while held.
	float droop = kDroopVoltsPerSecond * dt;
	if (stepped > droop)
		stepped -= droop;
	else if (stepped < -droop)
		stepped += droop;

	// 4. Smooth.
	{
		float g = svfG;
		float hp = (stepped - (svfK + g) * s1 - s2) * svfDen;
		float bp = g * hp + s1;
		s1 = g * hp + bp;
		float lp = g * bp + s2;
		s2 = g * bp + lp;
		smooth = lp;
	}

	// 5. Steer input: CV shifts the Smooth oscillator; its zero-crossings
	// enter the phase detector and the ring modulator.
	float inflV = c.influenceConnected ? clampf(c.influence, -10.f, 10.f) : 0.f;
	bool inflFlip = false;
	float inflD = 0.f;
	if (c.influenceConnected) {
		bool nextState = inflState ? (inflV > -0.05f) : (inflV > 0.05f);
		if (nextState != inflState) {
			inflFlip = true;
			float span = inflV - inflPrev;
			inflD = (std::fabs(span) > 1e-6f) ? clamp01(inflV / span) : 0.f;
			inflState = nextState;
		}
	}
	else {
		inflState = false;
	}
	inflPrev = inflV;

	// 6. Oscillators (linear, 4046-like).
	float fS = kVcoMinHz + kVcoHzPerVolt * clampf(smooth + kSteerToOsc * inflV, 0.f, 10.f);
	float gW = kRangeBase + kRangePerVolt * clampf(stepped, 0.f, 10.f);
	float fW = kVcoMinHz + kVcoHzPerVolt * gW * clampf(vloop, 0.f, 10.f);
	float incS = std::min(0.45f, fS * dt);
	float incW = std::min(0.45f, fW * dt);

	bool sqSPrev = phS < 0.5f;
	bool sqWPrev = phW < 0.5f;
	bool wobbleRise = false;
	float dS = 0.f, dW = 0.f;
	phS += incS;
	bool flipS = false;
	if (phS >= 1.f) {
		phS -= 1.f;
		flipS = true;
		dS = phS / incS;
	}
	else if (sqSPrev && phS >= 0.5f) {
		flipS = true;
		dS = (phS - 0.5f) / incS;
	}
	phW += incW;
	bool flipW = false;
	if (phW >= 1.f) {
		phW -= 1.f;
		flipW = true;
		wobbleRise = true;
		dW = phW / incW;
	}
	else if (sqWPrev && phW >= 0.5f) {
		flipW = true;
		dW = (phW - 0.5f) / incW;
	}
	bool sqS = phS < 0.5f;
	bool sqW = phW < 0.5f;

	// 7. Phase detector + lag-lead loop filter -> Wobble CV.
	bool ref = sqS != inflState;
	bool refRise = ref && !refPrev;
	refPrev = ref;
	if (detector == DETECTOR_XOR) {
		float drive = (ref != sqW) ? 10.f : 0.f;
		vc += (drive - vc) * loopCoeff;
		vloop = vc + leadRatio * (drive - vc);
	}
	else {
		if (refRise)
			up = true;
		if (wobbleRise)
			dn = true;
		if (up && dn)
			up = dn = false;
		if (up || dn) {
			float drive = up ? 10.f : 0.f;
			vc += (drive - vc) * loopCoeff;
			vloop = vc + leadRatio * (drive - vc);
		}
		else {
			vloop = vc;
		}
	}
	vc = clampf(vc, 0.f, 10.f);
	float woggleOut = clampf(vc + kSteerToCv * inflV, 0.f, 10.f);

	// 8. Audio outputs, band-limited on every hard edge.
	float squareNaive = sqW ? 1.f : -1.f;
	if (flipW)
		squareBlep.edge(squareNaive - squareLevel, dW);
	squareLevel = squareNaive;

	// Ring = XOR of both squares and the Steer comparator. Edges are applied
	// in time order (largest elapsed fraction first) so the deltas carry the
	// right sign when two edges land in the same sample.
	float edgeD[3];
	int edges = 0;
	if (flipS)
		edgeD[edges++] = dS;
	if (flipW)
		edgeD[edges++] = dW;
	if (inflFlip)
		edgeD[edges++] = inflD;
	std::sort(edgeD, edgeD + edges, [](float a, float b) { return a > b; });
	float ringNow = ringLevel;
	for (int k = 0; k < edges; ++k) {
		ringBlep.edge(-2.f * ringNow, edgeD[k]);
		ringNow = -ringNow;
	}
	float ringNaive = ((sqS != sqW) != inflState) ? 1.f : -1.f;
	ringLevel = ringNaive;

	float squareOut = squareBlep.process(squareNaive);
	float ringOut = ringBlep.process(ringNaive);
	float sharkOut = 2.f * shark(phS) - 1.f;

	// 9. Burst: random gates synced to the internal clock.
	if (internalTick && !frozen) {
		if (burstRule == BURST_RUNS) {
			if (burstEnable)
				burstEnable = rand01() >= 0.35f;
			else
				burstEnable = rand01() < 0.15f + 0.05f * clampf(stepped, 0.f, 10.f);
		}
		else {
			burstEnable = woggleOut > smooth + 0.05f;
		}
	}
	burstGate = (burstEnable && clockHigh) ? 1.f : 0.f;

	out.smoothVco = sharkOut * 5.f;
	out.ringMod = ringOut * 5.f;
	out.woggleVco = squareOut * 5.f;
	out.steppedCv = clampf(stepped, -10.f, 10.f);
	out.smoothCv = clampf(smooth, -10.f, 10.f);
	out.woggleCv = woggleOut;
	out.burst = burstGate * 10.f;
	out.clock = clockHigh ? 10.f : 0.f;

	status.egoId = c.egoId;
	status.woggle = c.woggle;
	status.speed = c.speed;
	status.clockHz = clockHz;
	status.stepped = stepped * 0.1f;
	status.smooth = smooth * 0.1f;
	status.woggleCv = woggleOut * 0.1f;
	status.burstGate = burstGate;
	status.clockHigh = clockHigh;
	status.extClockHigh = extState;
	status.sampleTick = sampleTick;
	status.samplePulse = samplePulse;
	status.frozen = frozen;
	status.locked = std::fabs(fW - fS) < 1.f;
	status.sampleCount = sampleCount;
}

} // namespace tapefield
