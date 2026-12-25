#include "QuadPeakEngine.hpp"

#include <algorithm>
#include <cmath>
#include <complex>

namespace tapefield {

constexpr float QuadPeakEngine::Q_ZERO;
constexpr float QuadPeakEngine::K_ZERO;
constexpr float QuadPeakEngine::K_MIN;
constexpr float QuadPeakEngine::K_MAX;
constexpr float QuadPeakEngine::K_LEVEL;
constexpr float QuadPeakEngine::MAX_SPREAD_OCT;
constexpr float QuadPeakEngine::DRIVE_KNEE;
constexpr float QuadPeakEngine::DRIVE_CEIL;
constexpr float QuadPeakEngine::OUT_KNEE;
constexpr float QuadPeakEngine::OUT_CEIL;
constexpr float QuadPeakEngine::LEVEL_UNITY;
constexpr float QuadPeakEngine::LEVEL_CURVE;
constexpr float QuadPeakEngine::ACCENT_HIGH;
constexpr float QuadPeakEngine::ACCENT_LOW;
constexpr float QuadPeakEngine::ACCENT_SWITCH_OCT;
constexpr float QuadPeakEngine::ACCENT_SWITCH_DAMP;
constexpr float QuadPeakEngine::ACCENT_SWEEP_OCT;
constexpr float QuadPeakEngine::ACCENT_SWEEP_DAMP;
constexpr float QuadPeakEngine::ACCENT_DECAY_SECONDS;
constexpr float QuadPeakEngine::ACCENT_PING;
constexpr float QuadPeakEngine::WILD_THROW_OCT;
constexpr float QuadPeakEngine::WILD_REACH_OCT;
constexpr float QuadPeakEngine::WILD_REIN_PER_S;
constexpr float QuadPeakEngine::WILD_HUNT_OCT_PER_S;
constexpr float QuadPeakEngine::WILD_RETURN_PER_S;
constexpr float QuadPeakEngine::WILD_ELBOW_OCT;
constexpr float QuadPeakEngine::WILD_ELBOW_PER_S;
constexpr float QuadPeakEngine::WILD_HIT_LEVEL;
constexpr float QuadPeakEngine::WILD_HIT_GAP;
constexpr float QuadPeakEngine::WILD_THROW_GAP;

namespace {
const float kPi = 3.14159265358979323846f;
const float kPingSeconds = 0.00025f;

inline float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

inline float finiteOr(float x, float fallback) {
	return std::isfinite(x) ? x : fallback;
}

// Linear up to the knee, then a tanh shoulder approaching the ceiling.
inline float softClip(float x, float knee, float ceil) {
	float a = std::fabs(x);
	if (a <= knee)
		return x;
	float span = ceil - knee;
	float y = knee + span * std::tanh((a - knee) / span);
	return x < 0.f ? -y : y;
}
} // namespace

float QuadPeakEngine::dampingForQ(float q) {
	q = clampf(q, 0.f, 1.f);
	float k;
	if (q < Q_ZERO)
		k = K_ZERO * std::pow(K_MAX / K_ZERO, (Q_ZERO - q) / Q_ZERO);
	else
		k = K_ZERO * std::pow(K_MIN / K_ZERO, (q - Q_ZERO) / (1.f - Q_ZERO));
	return clampf(k, K_MIN, K_MAX);
}

float QuadPeakEngine::levelGainFor(float level, float levelCv, bool cvConnected) {
	auto curve = [](float x) {
		return (std::pow(2.f, LEVEL_CURVE * x) - 1.f) / (std::pow(2.f, LEVEL_CURVE * LEVEL_UNITY) - 1.f);
	};
	level = clampf(level, 0.f, 1.f);
	float g;
	if (cvConnected) {
		// The knob attenuates the CV; 8 V is the top of the knob's own range.
		float cv = clampf(finiteOr(levelCv, 0.f) / 8.f, 0.f, 1.25f);
		g = level * curve(cv);
	}
	else {
		g = curve(level);
	}
	return clampf(g, 0.f, 4.f);
}

QuadPeakEngine::QuadPeakEngine() {
	accentModel = ACCENT_FULL;
	oversample = 2;
	sampleRate = 48000.f;
	prepared = false;
	accentDecay = 0.f;
	statusCounter = 0;
	ping[0] = ping[1] = 0.f;
	for (int b = 0; b < QUAD_BINS; ++b)
		binHz[b] = 20.f * std::pow(2.f, 10.f * (float) b / (float) (QUAD_BINS - 1));
}

void QuadPeakEngine::prepare(float rate) {
	setSampleRate(rate);
	prepared = true;
	reset();
}

void QuadPeakEngine::setSampleRate(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	accentDecay = std::exp(-1.f / (ACCENT_DECAY_SECONDS * sampleRate));
}

void QuadPeakEngine::reset() {
	for (int i = 0; i < QUAD_CORES; ++i)
		cores[i] = Core();
	accents[0] = accents[1] = Accent();
	ping[0] = ping[1] = 0.f;
	for (int i = 0; i < QUAD_CORES; ++i)
		hunt[i] = coreLevel[i] = 0.f;
	hunting = false;
	onset = WildOnset();
	lastIn[0] = lastIn[1] = 0.f;
	for (int i = 0; i < O_COUNT; ++i)
		lastOut[i] = 0.f;
	for (int ch = 0; ch < 2; ++ch) {
		upA[ch].reset();
		upB[ch][0].reset();
		upB[ch][1].reset();
	}
	for (int i = 0; i < O_COUNT; ++i) {
		downA[i].reset();
		downB[i][0].reset();
		downB[i][1].reset();
	}
	statusCounter = 0;
	status = QuadfilterStatus();
	status.oversample = oversample;
}

void QuadPeakEngine::throwPeaks(int pair, float octaves) {
	// Peaks 0/2 (lower) or 1/3 (upper) land somewhere new, chosen by what is
	// ringing in all four cores right now.
	for (int i = pair; i < QUAD_CORES; i += 2) {
		float x = fold.next(41.f * cores[(i + 1) & 3].svf.bpPrev + 23.f * cores[i].svf.bpPrev);
		const float reach = WILD_REACH_OCT * wild.now;
		hunt[i] = clampf(hunt[i] + octaves * (x - 0.5f), -reach, reach);
	}
	hunting = true;
}

void QuadPeakEngine::wander(float oct[QUAD_CORES]) {
	const float dt = 1.f / sampleRate;
	// Back to the knobs: slowly while Wild is up, quickly once it is at zero.
	const float back = std::min(1.f, dt * (wild.home() ? 20.f : WILD_RETURN_PER_S));
	const float reach = WILD_REACH_OCT * wild.smooth;
	const float rein = std::min(1.f, dt * WILD_REIN_PER_S);
	float furthest = 0.f;
	for (int i = 0; i < QUAD_CORES; ++i) {
		hunt[i] -= hunt[i] * back;
		if (wild.now > 0.f && std::fabs(hunt[i]) > reach)
			hunt[i] -= (hunt[i] - (hunt[i] > 0.f ? reach : -reach)) * rein;
		hunt[i] = std::isfinite(hunt[i]) ? clampf(hunt[i], -WILD_REACH_OCT, WILD_REACH_OCT) : 0.f;
		furthest = std::max(furthest, std::fabs(hunt[i]));
		oct[i] += hunt[i];
	}
	if (wild.smooth > 0.f) {
		for (int i = 0; i < QUAD_CORES; ++i) {
			for (int j = 0; j < i; ++j) {
				float gap = oct[i] - oct[j];
				float overlap = WILD_ELBOW_OCT - std::fabs(gap);
				if (overlap > 0.f) {
					float push = wild.smooth * WILD_ELBOW_PER_S * dt * overlap * (gap >= 0.f ? 1.f : -1.f);
					hunt[i] += push;
					hunt[j] -= push;
				}
			}
		}
	}
	else if (furthest < 1e-4f) {
		for (int i = 0; i < QUAD_CORES; ++i)
			hunt[i] = 0.f;
		hunting = false;
	}
}

void QuadPeakEngine::processCores(float inL, float inR, float fs, float o[O_COUNT]) {
	const bool drifting = wild.smooth > 0.f;
	const float dtCore = 1.f / fs;
	const float levelA = std::min(1.f, dtCore / 0.02f);
	const float drift = wild.smooth * WILD_HUNT_OCT_PER_S * dtCore;
	float xL = softClip(inL, DRIVE_KNEE, DRIVE_CEIL);
	float xR = softClip(inR, DRIVE_KNEE, DRIVE_CEIL);
	float lp[QUAD_CORES], bp[QUAD_CORES], hp[QUAD_CORES], pk[QUAD_CORES];
	for (int i = 0; i < QUAD_CORES; ++i) {
		Core& core = cores[i];
		// Accent A pings the lower peaks (0, 2), Accent B the upper (1, 3).
		float x = ((i < 2) ? xL : xR) + ping[i & 1];
		// Level-dependent damping: the louder a core rings, the more it is
		// damped, so quiet inputs resonate relatively more and loud ones crunch.
		float b = core.svf.bpPrev;
		float kEff = clampf(core.k + K_LEVEL * b * b, 0.5f * K_MIN, K_MAX);
		core.svf.process(x, core.g, kEff, lp[i], bp[i], hp[i]);
		pk[i] = x + (1.f - kEff) * bp[i];
		if (drifting) {
			// x * lp is positive while the sound sits below this peak and
			// negative while it sits above, so the peak hunts for energy.
			coreLevel[i] += (x * x + lp[i] * lp[i] - coreLevel[i]) * levelA;
			hunt[i] -= drift * x * lp[i] / (coreLevel[i] + 0.002f);
		}
	}
	o[O_LP_L] = softClip(0.5f * (lp[0] + lp[1]), OUT_KNEE, OUT_CEIL);
	o[O_LP_R] = softClip(0.5f * (lp[2] + lp[3]), OUT_KNEE, OUT_CEIL);
	o[O_BP_L] = softClip(0.5f * (bp[0] + bp[1]), OUT_KNEE, OUT_CEIL);
	o[O_BP_R] = softClip(0.5f * (bp[2] + bp[3]), OUT_KNEE, OUT_CEIL);
	o[O_HP_L] = softClip(0.5f * (hp[0] + hp[1]), OUT_KNEE, OUT_CEIL);
	o[O_HP_R] = softClip(0.5f * (hp[2] + hp[3]), OUT_KNEE, OUT_CEIL);
	o[O_PK_L] = softClip(0.5f * (pk[0] + pk[1]), OUT_KNEE, OUT_CEIL);
	o[O_PK_R] = softClip(0.5f * (pk[2] + pk[3]), OUT_KNEE, OUT_CEIL);
}

void QuadPeakEngine::process(const QuadfilterControls& c, QuadfilterOutputs& out) {
	if (!prepared)
		prepare(sampleRate);
	int os = oversample >= 4 ? 4 : (oversample >= 2 ? 2 : 1);
	if (os != status.oversample) {
		// The filter cores keep their state. Resamplers that were idle start
		// from the current levels so the change does not click.
		float inNow[2] = {lastIn[0], lastIn[1]};
		for (int ch = 0; ch < 2; ++ch) {
			if (status.oversample < 2)
				upA[ch].prime(inNow[ch]);
			if (status.oversample < 4) {
				upB[ch][0].prime(inNow[ch]);
				upB[ch][1].prime(inNow[ch]);
			}
		}
		for (int i = 0; i < O_COUNT; ++i) {
			if (status.oversample < 2)
				downA[i].prime(lastOut[i]);
			if (status.oversample < 4) {
				downB[i][0].prime(lastOut[i]);
				downB[i][1].prime(lastOut[i]);
			}
		}
		status.oversample = os;
	}

	// ---- Accent inputs: Schmitt trigger, decaying sweep, ping on each rising edge.
	const float in[2] = {finiteOr(c.accentA, 0.f), finiteOr(c.accentB, 0.f)};
	const bool useSwitch = accentModel == ACCENT_FULL || accentModel == ACCENT_SWITCH;
	const bool useSweep = accentModel == ACCENT_FULL || accentModel == ACCENT_SWEEP;
	const bool usePing = accentModel == ACCENT_FULL;
	wild.process(c.wild, 1.f / sampleRate);
	const bool accentsPlay = c.accentConnected && accentModel != ACCENT_OFF;
	float accOct[2], accDamp[2];
	for (int a = 0; a < 2; ++a) {
		Accent& acc = accents[a];
		bool rising = false;
		if (!acc.high && in[a] >= ACCENT_HIGH) {
			acc.high = true;
			rising = true;
		}
		else if (acc.high && in[a] <= ACCENT_LOW) {
			acc.high = false;
		}
		acc.env = rising ? 1.f : acc.env * accentDecay;
		if (acc.env < 1e-6f)
			acc.env = 0.f;
		sinceThrow[a] = std::min(1.f, sinceThrow[a] + 1.f / sampleRate);
		if (rising && accentsPlay && wild.now > 0.f && sinceThrow[a] >= WILD_THROW_GAP) {
			sinceThrow[a] = 0.f;
			throwPeaks(a, wild.now * WILD_THROW_OCT);
		}
		if (rising && usePing)
			ping[a] = ACCENT_PING;
		bool sw = useSwitch && acc.high;
		float sweep = useSweep ? acc.env : 0.f;
		accOct[a] = (sw ? ACCENT_SWITCH_OCT : 0.f) + sweep * ACCENT_SWEEP_OCT;
		accDamp[a] = (sw ? ACCENT_SWITCH_DAMP : 1.f) * (1.f - sweep * (1.f - ACCENT_SWEEP_DAMP));
	}

	// ---- Level VCA.
	float levelGain = levelGainFor(c.level, c.levelCv, c.levelCvConnected);
	float inL = finiteOr(c.inL, 0.f) * levelGain;
	float inR = finiteOr(c.inR, 0.f) * levelGain;

	// Wild with no accents patched: strong hits in the audio throw the lower and
	// upper peaks in turn.
	bool hit = onset.process(std::fabs(inL) + std::fabs(inR), 1.f / sampleRate, WILD_HIT_LEVEL, WILD_HIT_GAP);
	if (hit && !accentsPlay && wild.now > 0.f) {
		throwPeaks(hitPair, wild.now * WILD_THROW_OCT);
		hitPair ^= 1;
	}

	// ---- Frequency, Q and Spread (CV is applied every sample, unsmoothed).
	float freqOct = clampf(c.freq, 0.f, 1.f) * 10.f + finiteOr(c.freq1Att * c.freq1Cv, 0.f) + finiteOr(c.freq2Cv, 0.f);
	float baseHz = clampf(20.f * std::pow(2.f, freqOct), 10.f, sampleRate * 0.45f);
	float qBase = clampf(c.q + finiteOr(c.qAtt * c.qCv * 0.1f, 0.f), 0.f, 1.f);
	float cvL = finiteOr(c.spreadLCv, 0.f);
	float cvR = c.spreadRCvConnected ? finiteOr(c.spreadRCv, 0.f) : cvL;
	float spreadL = clampf(c.spreadL + finiteOr(c.spreadLAtt * cvL * 0.1f, 0.f), 0.f, 1.f);
	float spreadR = clampf(c.spreadR + finiteOr(c.spreadRAtt * cvR * 0.1f, 0.f), 0.f, 1.f);

	float oct[QUAD_CORES];
	oct[0] = freqOct - spreadL * MAX_SPREAD_OCT + accOct[0];
	oct[1] = freqOct + spreadL * MAX_SPREAD_OCT + accOct[1];
	oct[2] = freqOct - spreadR * MAX_SPREAD_OCT + accOct[0];
	oct[3] = freqOct + spreadR * MAX_SPREAD_OCT + accOct[1];
	if (hunting || wild.smooth > 0.f) {
		hunting = true;
		wander(oct);
	}
	float kBase = dampingForQ(qBase);
	const float fsProc = sampleRate * (float) os;
	for (int i = 0; i < QUAD_CORES; ++i) {
		Core& core = cores[i];
		core.fc = clampf(20.f * std::pow(2.f, oct[i]), 10.f, sampleRate * 0.45f);
		core.k = clampf(kBase * accDamp[i & 1], 0.5f * K_MIN, K_MAX);
		core.g = std::tan(kPi * core.fc / fsProc);
	}

	// ---- Cores, oversampled with every nonlinearity inside.
	float o[O_COUNT];
	if (os == 1) {
		processCores(inL, inR, fsProc, o);
	}
	else {
		float l2[2], r2[2];
		upA[0].process(inL, l2[0], l2[1]);
		upA[1].process(inR, r2[0], r2[1]);
		if (os == 2) {
			float a[O_COUNT], b[O_COUNT];
			processCores(l2[0], r2[0], fsProc, a);
			processCores(l2[1], r2[1], fsProc, b);
			for (int i = 0; i < O_COUNT; ++i)
				o[i] = downA[i].process(a[i], b[i]);
		}
		else {
			float l4[4], r4[4];
			upB[0][0].process(l2[0], l4[0], l4[1]);
			upB[0][1].process(l2[1], l4[2], l4[3]);
			upB[1][0].process(r2[0], r4[0], r4[1]);
			upB[1][1].process(r2[1], r4[2], r4[3]);
			float s[4][O_COUNT];
			for (int k = 0; k < 4; ++k)
				processCores(l4[k], r4[k], fsProc, s[k]);
			for (int i = 0; i < O_COUNT; ++i) {
				float m0 = downB[i][0].process(s[0][i], s[1][i]);
				float m1 = downB[i][1].process(s[2][i], s[3][i]);
				o[i] = downA[i].process(m0, m1);
			}
		}
	}
	lastIn[0] = inL;
	lastIn[1] = inR;
	for (int i = 0; i < O_COUNT; ++i)
		lastOut[i] = o[i];
	// The ping is a short pulse of fixed duration at any sample rate.
	for (int a = 0; a < 2; ++a) {
		if (ping[a] > 0.f) {
			ping[a] -= ACCENT_PING / std::max(1.f, kPingSeconds * sampleRate);
			if (ping[a] < 1e-6f)
				ping[a] = 0.f;
		}
	}

	// ---- Outputs. With only the left jack of a pair patched, it carries the
	// average of both sides (all four peaks) at the same level.
	out.lpL = c.lpRightConnected ? o[O_LP_L] : 0.5f * (o[O_LP_L] + o[O_LP_R]);
	out.bpL = c.bpRightConnected ? o[O_BP_L] : 0.5f * (o[O_BP_L] + o[O_BP_R]);
	out.hpL = c.hpRightConnected ? o[O_HP_L] : 0.5f * (o[O_HP_L] + o[O_HP_R]);
	out.lpR = o[O_LP_R];
	out.bpR = o[O_BP_R];
	out.hpR = o[O_HP_R];
	out.pkL = o[O_PK_L];
	out.pkR = o[O_PK_R];

	if (++statusCounter >= 32) {
		statusCounter = 0;
		updateStatus(baseHz, qBase, spreadL, spreadR, levelGain);
		status.accentA = accents[0].env;
		status.accentB = accents[1].env;
	}
}

void QuadPeakEngine::updateStatus(float baseHz, float qBase, float spreadL, float spreadR, float levelGain) {
	status.freqHz = baseHz;
	status.q = qBase;
	status.spreadL = spreadL;
	status.spreadR = spreadR;
	status.levelGain = levelGain;
	for (int i = 0; i < QUAD_CORES; ++i) {
		status.peakHz[i] = cores[i].fc;
		status.peakGain[i] = 1.f / std::max(cores[i].k, 1e-3f);
	}
	// Complex sum of each pair's two low-pass responses (analog prototype),
	// so peaks that cancel are shown cancelling.
	for (int side = 0; side < 2; ++side) {
		int c0 = side == 0 ? 0 : 2;
		for (int b = 0; b < QUAD_BINS; ++b) {
			std::complex<float> h(0.f, 0.f);
			for (int k = 0; k < 2; ++k) {
				const Core& core = cores[c0 + k];
				float r = binHz[b] / std::max(core.fc, 1.f);
				h += 1.f / std::complex<float>(1.f - r * r, core.k * r);
			}
			status.lpResponse[side][b] = std::abs(h) * 0.5f;
		}
	}
}

} // namespace tapefield
