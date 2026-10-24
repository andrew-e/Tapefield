#include "QuadPeakEngine.hpp"

#include <algorithm>
#include <cmath>

namespace tapefield {

namespace {
const float kPi = 3.14159265358979323846f;
const float kQZero = 0.25f;
const float kKZero = 1.41421356f;
const float kQSlope = 11.f;
const float kKMin = 0.02f;
const float kKMax = 12.f;
const float kMaxSpreadOct = 2.f;
const float kLeftWildDepthOct = 0.5f;
const float kRightWildDepthOct = 2.f;
const float kLeftWildQ = 0.08f;
const float kRightWildQ = 0.12f;
const float kWildThreshold = 1.5f;
const float kPostCutoffRatio = 0.47f;

inline float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

inline float pow2f(float x) {
	return std::pow(2.f, x);
}

inline float softDrive(float x) {
	float a = std::fabs(x);
	if (a <= 0.8f)
		return x;
	float s = x < 0.f ? -1.f : 1.f;
	return s * (0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f));
}

inline float limit(float x) {
	float a = std::fabs(x);
	if (a <= 1.2f)
		return x;
	float s = x < 0.f ? -1.f : 1.f;
	return s * (1.2f + 0.8f * std::tanh((a - 1.2f) / 0.8f));
}

inline float dampingForQ(float q) {
	float k = kKZero * pow2f(-(q - kQZero) * kQSlope);
	return clampf(k, kKMin, kKMax);
}
} // namespace

QuadPeakEngine::QuadPeakEngine() {
	wildcardMode = 0;
	oversample = true;
	sampleRate = 48000.f;
	prepared = false;
	prevInL = 0.f;
	prevInR = 0.f;
	postRate = 0.f;
	statusCounter = 0;
}

void QuadPeakEngine::updatePost() {
	postRate = sampleRate * (oversample ? 2.f : 1.f);
	for (int i = 0; i < POST_COUNT; ++i) {
		post[i].setCutoff(sampleRate * kPostCutoffRatio, postRate);
		post[i].reset();
	}
}

void QuadPeakEngine::prepare(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	prepared = true;
	reset();
	updatePost();
}

void QuadPeakEngine::setSampleRate(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	updatePost();
}

void QuadPeakEngine::reset() {
	for (int i = 0; i < QUAD_CORES; ++i)
		cores[i] = Core();
	wildL.reset();
	wildR.reset();
	for (int i = 0; i < POST_COUNT; ++i)
		post[i].reset();
	prevInL = 0.f;
	prevInR = 0.f;
	statusCounter = 0;
	status = QuadfilterStatus();
	status.oversample = oversample;
}

float QuadPeakEngine::updateWildcard(Wildcard& w, float in, bool right, float dt) {
	float decay = std::exp(-dt / (right ? 0.12f : 0.25f));
	float env = w.env * decay;
	if (right) {
		if (w.prev < kWildThreshold && in >= kWildThreshold)
			env = 1.f;
	}
	else {
		float dv = in - w.prev;
		if (in >= kWildThreshold && dv > 0.002f) {
			float target = clampf(dv * 4.f, 0.f, 1.f);
			if (target > env)
				env = target;
		}
	}
	w.prev = in;
	w.env = clampf(env, 0.f, 1.f);
	return w.env;
}

void QuadPeakEngine::process(const QuadfilterControls& c, QuadfilterOutputs& out) {
	if (!prepared)
		prepare(sampleRate);
	if (postRate != sampleRate * (oversample ? 2.f : 1.f))
		updatePost();

	const float dt = 1.f / sampleRate;
	float wildLEnv = updateWildcard(wildL, c.wildL, false, dt);
	float wildREnv = updateWildcard(wildR, c.wildR, true, dt);

	float levelGain;
	if (c.levelCvConnected) {
		float cv = std::max(0.f, c.levelCv);
		levelGain = c.level * std::max(0.f, pow2f(cv / 5.f) - 1.f);
	}
	else {
		levelGain = 2.f * c.level * c.level;
	}
	levelGain = clampf(levelGain, 0.f, 4.f);

	float inL = softDrive(c.inL * levelGain);
	float inR = softDrive(c.inR * levelGain);
	if (!std::isfinite(inL))
		inL = 0.f;
	if (!std::isfinite(inR))
		inR = 0.f;

	float freqOct = c.freq * 10.f + c.freq1Att * c.freq1Cv + c.freq2Cv;
	float baseHz = 20.f * pow2f(freqOct);
	baseHz = clampf(baseHz, 10.f, sampleRate * 0.45f);

	float qBase = clampf(c.q + c.qAtt * c.qCv / 10.f, 0.f, 1.f);

	float cvL = c.radLCv;
	float cvR = c.radRCvConnected ? c.radRCv : cvL;
	float radL = clampf(c.radL + c.radLAtt * cvL / 10.f, 0.f, 1.f);
	float radR = clampf(c.radR + c.radRAtt * cvR / 10.f, 0.f, 1.f);

	float cutL = 0.f;
	float cutR = 0.f;
	float qL = 0.f;
	float qR = 0.f;
	if (wildcardMode == 0 || wildcardMode == 1) {
		cutL = wildLEnv * kLeftWildDepthOct;
		cutR = wildREnv * kRightWildDepthOct;
	}
	if (wildcardMode == 0 || wildcardMode == 2) {
		qL = wildLEnv * kLeftWildQ;
		qR = wildREnv * kRightWildQ;
	}

	float spreadL = radL * kMaxSpreadOct;
	float spreadR = radR * kMaxSpreadOct;
	float oct[QUAD_CORES];
	oct[0] = freqOct - spreadL + cutL;
	oct[1] = freqOct + spreadL + cutR;
	oct[2] = freqOct - spreadR + cutL;
	oct[3] = freqOct + spreadR + cutR;
	float q[QUAD_CORES];
	q[0] = clampf(qBase + qL, 0.f, 1.f);
	q[1] = clampf(qBase + qR, 0.f, 1.f);
	q[2] = clampf(qBase + qL, 0.f, 1.f);
	q[3] = clampf(qBase + qR, 0.f, 1.f);

	for (int i = 0; i < QUAD_CORES; ++i) {
		float hz = 20.f * pow2f(oct[i]);
		cores[i].fc = clampf(hz, 10.f, sampleRate * 0.45f);
		cores[i].q = q[i];
		cores[i].k = dampingForQ(q[i]);
	}

	const bool os = oversample;
	const int subs = os ? 2 : 1;
	float subInL[2];
	float subInR[2];
	if (os) {
		subInL[0] = 0.75f * prevInL + 0.25f * inL;
		subInL[1] = 0.25f * prevInL + 0.75f * inL;
		subInR[0] = 0.75f * prevInR + 0.25f * inR;
		subInR[1] = 0.25f * prevInR + 0.75f * inR;
	}
	else {
		subInL[0] = inL;
		subInR[0] = inR;
	}
	prevInL = inL;
	prevInR = inR;

	const float fsProc = sampleRate * (os ? 2.f : 1.f);
	float postOut[POST_COUNT] = {};
	for (int sub = 0; sub < subs; ++sub) {
		float lp[QUAD_CORES];
		float bp[QUAD_CORES];
		float hp[QUAD_CORES];
		float sp[QUAD_CORES];
		for (int i = 0; i < QUAD_CORES; ++i) {
			float kEff = cores[i].k + 0.001f * cores[i].svf.bpPrev * cores[i].svf.bpPrev;
			kEff = clampf(kEff, kKMin, kKMax);
			float g = std::tan(kPi * cores[i].fc / fsProc);
			float x = (i < 2) ? subInL[sub] : subInR[sub];
			cores[i].svf.process(x, g, kEff, lp[i], bp[i], hp[i]);
			sp[i] = lp[i] + hp[i] + bp[i];
		}
		float pair[POST_COUNT];
		pair[POST_LP_L] = lp[0] + lp[1];
		pair[POST_LP_R] = lp[2] + lp[3];
		pair[POST_BP_L] = bp[0] + bp[1];
		pair[POST_BP_R] = bp[2] + bp[3];
		pair[POST_HP_L] = hp[0] + hp[1];
		pair[POST_HP_R] = hp[2] + hp[3];
		pair[POST_SP_L] = sp[0] + sp[1];
		pair[POST_SP_R] = sp[2] + sp[3];
		for (int i = 0; i < POST_COUNT; ++i) {
			float y = post[i].process(pair[i]);
			if (sub == subs - 1)
				postOut[i] = y;
		}
	}

	const float scale = 0.5f;
	float lpL = postOut[POST_LP_L] * scale;
	float lpR = postOut[POST_LP_R] * scale;
	float bpL = postOut[POST_BP_L] * scale;
	float bpR = postOut[POST_BP_R] * scale;
	float hpL = postOut[POST_HP_L] * scale;
	float hpR = postOut[POST_HP_R] * scale;
	if (!c.lpRightConnected)
		lpL += lpR;
	if (!c.bpRightConnected)
		bpL += bpR;
	if (!c.hpRightConnected)
		hpL += hpR;

	out.lpL = limit(lpL);
	out.lpR = limit(lpR);
	out.bpL = limit(bpL);
	out.bpR = limit(bpR);
	out.hpL = limit(hpL);
	out.hpR = limit(hpR);
	out.spL = limit(postOut[POST_SP_L] * scale);
	out.spR = limit(postOut[POST_SP_R] * scale);

	if (++statusCounter >= 32) {
		statusCounter = 0;
		updateStatus(c, baseHz, qBase, radL, radR, levelGain);
		status.wildL = wildLEnv;
		status.wildR = wildREnv;
		status.oversample = oversample;
	}
}

void QuadPeakEngine::updateStatus(const QuadfilterControls&, float baseHz,
	float qBase, float radL, float radR, float levelGain) {
	status.freqHz = baseHz;
	status.q = qBase;
	status.radL = radL;
	status.radR = radR;
	status.levelGain = levelGain;
	for (int i = 0; i < QUAD_CORES; ++i) {
		status.peakHz[i] = cores[i].fc;
		status.peakGain[i] = 1.f / std::max(cores[i].k, 1e-3f);
	}
	for (int side = 0; side < 2; ++side) {
		int c0 = side == 0 ? 0 : 2;
		for (int b = 0; b < QUAD_BINS; ++b) {
			float f = 20.f * std::pow(2.f, 10.f * (float) b / (float) (QUAD_BINS - 1));
			float mag = 0.f;
			for (int k = 0; k < 2; ++k) {
				int i = c0 + k;
				float r = f / std::max(cores[i].fc, 1.f);
				float den = std::sqrt((1.f - r * r) * (1.f - r * r) + (cores[i].k * r) * (cores[i].k * r));
				mag += 1.f / std::max(den, 1e-4f);
			}
			status.lpResponse[side][b] = mag * 0.5f;
		}
	}
}

} // namespace tapefield
