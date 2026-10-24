#include "SpectralEngine.hpp"

#include <algorithm>
#include <cmath>

namespace tapefield {

namespace {
const float kPi = 3.14159265358979323846f;
const float kTwoPi = 6.28318530717958647692f;
const float kLfDivisor = 64.f;
const float kFmCycles = 4.f;

inline float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

void fillDefaultArray(SpectralArray& a) {
	a.count = SPECTRAL_MAX_SPECTRA;
	a.user = false;
	a.dirty = false;
	for (int i = 0; i < SPECTRAL_MAX_SPECTRA; ++i) {
		float t = (float) i / (float) (SPECTRAL_MAX_SPECTRA - 1);
		float* dst = a.frame(i);
		float duty = 0.5f - 0.4f * t;
		float sum = 0.f;
		for (int n = 1; n <= SPECTRAL_PARTIALS; ++n) {
			float sine = (n == 1) ? 1.f : 0.f;
			float saw = 1.f / (float) n;
			float square = (n & 1) ? 1.f / (float) n : 0.f;
			float pulse = std::sin(kPi * (float) n * duty) / (kPi * (float) n);
			float v;
			if (t < 0.333333f)
				v = sine + (saw - sine) * (t / 0.333333f);
			else if (t < 0.666666f)
				v = saw + (square - saw) * ((t - 0.333333f) / 0.333333f);
			else
				v = square + (pulse - square) * ((t - 0.666666f) / 0.333334f);
			dst[n - 1] = v;
			sum += v * v;
		}
		float norm = sum > 1e-12f ? 1.f / std::sqrt(sum) : 0.f;
		for (int n = 0; n < SPECTRAL_PARTIALS; ++n)
			dst[n] *= norm;
	}
}
} // namespace

SpectralEngine::SpectralEngine() {
	for (int s = 0; s < 2; ++s) {
		mode[s] = SPECTRAL_SAO;
		subMode[s] = SPECTRAL_SUB_AUTO;
		arraySlot[s] = 0;
		lowFreq[s] = false;
		planar[s] = false;
		samSub[s] = false;
		pendingClock[s] = false;
		pendingClockFromInput[s] = false;
		pendingManual[s] = false;
		pendingTapPeriod[s] = 0.f;
	}
	followMode = SPECTRAL_FOLLOW_OFF;
	sampleRate = 48000.f;
	prepared = false;
	arraysReady = false;
	timeSeconds = 0.f;
	rngState = 0x9e3779b9u;
}

void SpectralEngine::setSampleRate(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	// Coefficients are recomputed in process(); state survives.
	for (int s = 0; s < 2; ++s)
		sides[s].coefCounter = 0;
}

void SpectralEngine::seed(uint32_t s) {
	rngState = s ? s : 0x9e3779b9u;
	sides[0].rng = rngState;
	sides[1].rng = rngState ^ 0x85ebca6bu;
}

void SpectralEngine::initSide(int s) {
	Side fresh;
	fresh.rng = 0x9e3779b9u ^ (uint32_t) (s * 0x85ebca6bu);
	sides[s] = fresh;
}

void SpectralEngine::prepare(float rate) {
	setSampleRate(rate);
	for (int s = 0; s < 2; ++s)
		initSide(s);
	if (!arraysReady)
		makeDefaultArrays();
	prepared = true;
}

void SpectralEngine::reset() {
	for (int s = 0; s < 2; ++s)
		initSide(s);
	timeSeconds = 0.f;
	status = SpectralStatus();
	for (int s = 0; s < 2; ++s) {
		pendingClock[s] = false;
		pendingManual[s] = false;
		pendingTapPeriod[s] = 0.f;
	}
}

void SpectralEngine::makeDefaultArrays() {
	fillDefaultArray(defaultTemplate);
	for (int s = 0; s < 2; ++s) {
		for (int slot = 0; slot < SLOTS; ++slot) {
			arrays[s][slot].data = defaultTemplate.data;
			arrays[s][slot].count = defaultTemplate.count;
			arrays[s][slot].user = false;
			arrays[s][slot].dirty = false;
		}
	}
	arraysReady = true;
}

void SpectralEngine::makeDefaultArray(int side, int slot) {
	if (slot < 0 || slot >= SLOTS)
		return;
	if (defaultTemplate.count == 0)
		fillDefaultArray(defaultTemplate);
	arrays[side][slot].data = defaultTemplate.data;
	arrays[side][slot].count = defaultTemplate.count;
	arrays[side][slot].user = false;
	arrays[side][slot].dirty = true;
}

void SpectralEngine::deleteArray(int side, int slot) {
	makeDefaultArray(side, slot);
}

void SpectralEngine::loadArray(int side, int slot, const float* data, int count) {
	if (slot < 0 || slot >= SLOTS)
		return;
	if (!data || count <= 0) {
		makeDefaultArray(side, slot);
		return;
	}
	count = std::min(count, SPECTRAL_MAX_SPECTRA);
	SpectralArray& a = arrays[side][slot];
	std::fill(a.data.begin(), a.data.end(), 0.f);
	for (int i = 0; i < count; ++i)
		for (int n = 0; n < SPECTRAL_PARTIALS; ++n)
			a.frame(i)[n] = data[i * SPECTRAL_PARTIALS + n];
	a.count = count;
	a.user = true;
	a.dirty = false;
}

int SpectralEngine::copyArray(int side, int slot, float* data, int maxFrames) const {
	if (slot < 0 || slot >= SLOTS || !data)
		return 0;
	const SpectralArray& a = arrays[side][slot];
	int n = std::min(a.count, std::min(maxFrames, SPECTRAL_MAX_SPECTRA));
	for (int i = 0; i < n; ++i)
		for (int k = 0; k < SPECTRAL_PARTIALS; ++k)
			data[i * SPECTRAL_PARTIALS + k] = a.frame(i)[k];
	return n;
}

void SpectralEngine::clockEdge(int side, bool fromInput) {
	if (side < 0 || side > 1)
		return;
	pendingClock[side] = true;
	pendingClockFromInput[side] = fromInput;
}

void SpectralEngine::manualClock(int side) {
	if (side < 0 || side > 1)
		return;
	pendingManual[side] = true;
}

void SpectralEngine::tapTempo(int side, float periodSeconds) {
	if (side < 0 || side > 1)
		return;
	if (periodSeconds > 0.01f)
		pendingTapPeriod[side] = periodSeconds;
}

bool SpectralEngine::startRecording(int side) {
	if (side < 0 || side > 1)
		return false;
	if (mode[side] != SPECTRAL_SAM)
		return false;
	Side& sd = sides[side];
	if (sd.recording)
		return true;
	sd.recording = true;
	sd.recordClocked = sd.clockConnected && (timeSeconds - sd.lastClockTime < 3.f);
	sd.recordCount = 0;
	sd.recordSlot = arraySlot[side];
	sd.recordPeak = 0.f;
	sd.recordTimer = 0.001;
	sd.recordTick = false;
	sd.recordStarted = true;
	return true;
}

void SpectralEngine::stopRecording(int side) {
	if (side < 0 || side > 1)
		return;
	if (sides[side].recording)
		finalizeRecording(side);
}

void SpectralEngine::finalizeRecording(int side) {
	Side& sd = sides[side];
	if (!sd.recording)
		return;
	sd.recording = false;
	sd.recordTick = false;
	if (sd.recordCount <= 0) {
		// Nothing was captured: keep the previous array rather than doing a
		// large default-table allocation from the audio thread.
		return;
	}
	float norm = 0.9f / std::max(sd.recordPeak, 1e-4f);
	norm = clampf(norm, 0.001f, 100.f);
	SpectralArray& a = arrays[side][sd.recordSlot];
	for (int i = 0; i < sd.recordCount; ++i)
		for (int n = 0; n < SPECTRAL_PARTIALS; ++n)
			a.frame(i)[n] *= norm;
	a.count = std::min(sd.recordCount, SPECTRAL_MAX_SPECTRA);
	a.user = true;
	a.dirty = true;
}

float SpectralEngine::rand01(int s) {
	uint32_t x = sides[s].rng;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	sides[s].rng = x ? x : 0x9e3779b9u;
	return (float) (x & 0x00ffffffu) / 16777215.f;
}

float SpectralEngine::softClip(float x) {
	return std::tanh(x);
}

float SpectralEngine::polyBlep(float t, float dt) {
	if (dt <= 0.f)
		return 0.f;
	if (t < dt) {
		float u = t / dt;
		return u + u - u * u - 1.f;
	}
	if (t > 1.f - dt) {
		float u = (t - 1.f) / dt;
		return u * u + u + u + 1.f;
	}
	return 0.f;
}

void SpectralEngine::updateAnalyzerCoefficients(int s, float f0, float focus) {
	Side& sd = sides[s];
	float q = 30.f * std::pow(2.f, -4.f * focus);
	float attack = 0.0005f + 0.1f * focus * focus;
	float release = 0.005f + 2.f * focus * focus;
	sd.envAtt = 1.f - std::exp(-1.f / (attack * sampleRate));
	sd.envRel = 1.f - std::exp(-1.f / (release * sampleRate));
	for (int n = 0; n < N; ++n) {
		float fc = (float) (n + 1) * f0;
		if (fc >= 0.45f * sampleRate || fc < 5.f) {
			sd.bandsA1[n] = 0.f;
			sd.bandsA2[n] = 0.f;
			sd.bandsA3[n] = 0.f;
			sd.bandsK[n] = 1.f;
			continue;
		}
		float bw = std::max(fc / q, 2.f);
		float qeff = fc / bw;
		float g = std::tan(kPi * fc / sampleRate);
		float k = 1.f / qeff;
		float den = 1.f / (1.f + g * (g + k));
		sd.bandsG[n] = g;
		sd.bandsK[n] = k;
		sd.bandsA1[n] = den;
		sd.bandsA2[n] = g * den;
		sd.bandsA3[n] = g * g * den;
	}
}

void SpectralEngine::analyze(int s, float input, float f0, float focus) {
	Side& sd = sides[s];
	if (sd.coefCounter-- <= 0) {
		updateAnalyzerCoefficients(s, f0, focus);
		sd.coefCounter = 32;
	}
	for (int n = 0; n < N; ++n) {
		Band& b = sd.bands[n];
		float fc = (float) (n + 1) * f0;
		if (fc >= 0.45f * sampleRate || fc < 5.f) {
			b.env *= 0.9995f;
			sd.spec[n] = b.env;
			continue;
		}
		float v3 = input - b.ic2;
		float v1 = sd.bandsA1[n] * b.ic1 + sd.bandsA2[n] * v3;
		float v2 = b.ic2 + sd.bandsA2[n] * b.ic1 + sd.bandsA3[n] * v3;
		b.ic1 = 2.f * v1 - b.ic1;
		b.ic2 = 2.f * v2 - b.ic2;
		float bp = sd.bandsK[n] * v1;
		float absBp = std::fabs(bp);
		if (!std::isfinite(absBp))
			absBp = 0.f;
		float coeff = absBp > b.env ? sd.envAtt : sd.envRel;
		b.env += (absBp - b.env) * coeff;
		if (!std::isfinite(b.env))
			b.env = 0.f;
		sd.spec[n] = clampf(b.env, 0.f, 8.f);
	}
}

void SpectralEngine::readArray(int s, float slide, float focus, float* out, float& posOut) {
	Side& sd = sides[s];
	const SpectralArray& a = arrays[s][arraySlot[s]];
	int count = a.count;
	if (count <= 0) {
		for (int n = 0; n < N; ++n)
			out[n] = 0.f;
		posOut = 0.f;
		return;
	}
	float pos = 0.f;
	if (!planar[s]) {
		pos = slide * (float) (count - 1) + (float) sd.clockSteps;
		pos = std::fmod(pos, (float) count);
		if (pos < 0.f)
			pos += (float) count;
		int i0 = (int) std::floor(pos);
		int i1 = (i0 + 1) % count;
		float f = pos - (float) i0;
		const float* f0 = a.frame(i0);
		const float* f1 = a.frame(i1);
		for (int n = 0; n < N; ++n)
			out[n] = f0[n] * (1.f - f) + f1[n] * f;
	}
	else {
		int dim = std::max(1, (int) std::floor(std::sqrt((double) count)));
		float x = slide * (float) (dim - 1);
		float y = focus * (float) (dim - 1);
		float linear = y * (float) dim + x + (float) sd.clockSteps;
		float span = (float) (dim * dim);
		linear = std::fmod(linear, span);
		if (linear < 0.f)
			linear += span;
		x = std::fmod(linear, (float) dim);
		y = std::floor(linear / (float) dim);
		int x0 = (int) std::floor(x);
		int y0 = (int) std::floor(y);
		int x1 = (x0 + 1) % dim;
		int y1 = std::min(y0 + 1, dim - 1);
		float fx = x - (float) x0;
		float fy = y - (float) y0;
		for (int n = 0; n < N; ++n) {
			int i00 = std::min(y0 * dim + x0, count - 1);
			int i10 = std::min(y0 * dim + x1, count - 1);
			int i01 = std::min(y1 * dim + x0, count - 1);
			int i11 = std::min(y1 * dim + x1, count - 1);
			float a0 = a.frame(i00)[n] * (1.f - fx) + a.frame(i10)[n] * fx;
			float a1 = a.frame(i01)[n] * (1.f - fx) + a.frame(i11)[n] * fx;
			out[n] = a0 * (1.f - fy) + a1 * fy;
		}
		pos = y * (float) dim + x;
	}

	// In Linear mode Focus is spectral compression/expansion. In Planar mode
	// Focus selects the second axis instead.
	if (!planar[s]) {
		float gamma = std::pow(2.f, (0.5f - focus) * 2.f);
		float rms0 = 0.f;
		for (int n = 0; n < N; ++n)
			rms0 += out[n] * out[n];
		float rms1 = 0.f;
		for (int n = 0; n < N; ++n) {
			float v = std::max(0.f, out[n]);
			float c;
			if (gamma < 1.f)
				c = v + (std::sqrt(v) - v) * ((1.f - gamma) / 0.5f);
			else
				c = v + (v * v - v) * (gamma - 1.f);
			out[n] = std::max(0.f, c);
			rms1 += out[n] * out[n];
		}
		float scale = std::sqrt((rms0 + 1e-9f) / (rms1 + 1e-9f));
		for (int n = 0; n < N; ++n)
			out[n] *= scale;
	}
	posOut = pos;
}

float SpectralEngine::updateCV(int s, int sm, float dt) {
	Side& sd = sides[s];
	sd.cvPhase += sd.cvRateHz * dt;
	if (sd.cvPhase >= 1.f) {
		sd.cvPhase -= std::floor(sd.cvPhase);
		sd.randStep = rand01(s);
		sd.randTarget = rand01(s);
	}
	float smoothCoeff = 1.f - std::exp(-1.f / (0.05f * sampleRate));
	sd.randSmooth += (sd.randTarget - sd.randSmooth) * smoothCoeff;
	switch (sm) {
		case SPECTRAL_SUB_STEPPED: return sd.randStep;
		case SPECTRAL_SUB_SMOOTH: return sd.randSmooth;
		case SPECTRAL_SUB_TRIANGLE: return 1.f - std::fabs(2.f * sd.cvPhase - 1.f);
		case SPECTRAL_SUB_RAMP: return sd.cvPhase;
		default: return 0.f;
	}
}

void SpectralEngine::captureSpectrum(int s, float partials) {
	Side& sd = sides[s];
	if (sd.recordCount >= SPECTRAL_MAX_SPECTRA)
		return;
	SpectralArray& a = arrays[s][sd.recordSlot];
	float* dst = a.frame(sd.recordCount);
	float peak = 0.f;
	for (int n = 0; n < N; ++n) {
		float g = sd.spec[n] * spectralPartialGain(n, partials);
		dst[n] = g;
		peak += g * g;
	}
	sd.recordPeak = std::max(sd.recordPeak, std::sqrt(peak));
	sd.recordCount++;
}

void SpectralEngine::processSide(int s, float f0, const SpectralControls& c, float fmDepth,
	float fmMod, bool syncOdd, bool syncEven, SpectralOutputs& out) {
	Side& sd = sides[s];
	const float dt = 1.f / sampleRate;
	const int md = mode[s];
	if (md != sd.lastMode) {
		for (int n = 0; n < N; ++n)
			sd.spec[n] = 0.f;
		sd.lastMode = md;
	}

	if (sd.recording && md != SPECTRAL_SAM)
		finalizeRecording(s);
	if (sd.recording && sd.recordSlot != arraySlot[s])
		finalizeRecording(s);

	float input = c.audioIn[s];
	if (!std::isfinite(input))
		input = 0.f;
	float fEven = f0;
	float detune = 0.f;

	if (md == SPECTRAL_SAM) {
		// In SAM the In jack is the audio input. The knob is the input gain;
		// there is no separate CV to modulate it. Full scale is +6 dB so line
		// and modular sources both have usable range.
		float gain = c.inLevel[s] * 2.f;
		input *= gain;
		float analysisHz = spectralNoteToHz(c.slide[s], 0.f, 0.f);
		analysisHz = clampf(analysisHz, 5.f, 0.45f * sampleRate);
		analyze(s, input, analysisHz, c.focus[s]);
	}
	else {
		detune = c.inLevel[s];
		if (c.inCvConnected[s])
			detune *= c.inCv[s] / 5.f;
		detune = clampf(detune, -2.f, 2.f);
		fEven = f0 * std::pow(2.f, detune);
		if (md == SPECTRAL_SAO) {
			float pos;
			readArray(s, c.slide[s], c.focus[s], sd.spec, pos);
			sd.arrayPos = pos;
		}
	}

	if (syncOdd) {
		sd.phaseOdd = 0.f;
		sd.cleanPhase = 0.f;
		sd.subPhase = 0.f;
		sd.pairOdd = 0.f;
	}
	if (syncEven) {
		sd.phaseEven = 0.f;
		sd.pairEven = 0.f;
	}

	sd.f0 = f0;
	sd.detune = detune;
	sd.wrapOdd = false;
	sd.wrapEven = false;

	if (md == SPECTRAL_NOISE) {
		float white = rand01(s) * 2.f - 1.f;
		float lpHz = clampf(20.f * std::pow(2.f, c.slide[s] * 10.f), 20.f, 0.45f * sampleRate);
		float hpHz = clampf(20.f * std::pow(2.f, c.focus[s] * 10.f), 20.f, 0.45f * sampleRate);
		float lpA = 1.f - std::exp(-kTwoPi * lpHz / sampleRate);
		float hpA = 1.f - std::exp(-kTwoPi * hpHz / sampleRate);
		sd.noiseLp += (white - sd.noiseLp) * lpA;
		sd.noiseHp += (white - sd.noiseHp) * hpA;
		float noise = (white - sd.noiseHp) * 0.8f;
		float depth = c.partials[s] * c.partials[s];
		float fOdd = std::max(0.01f, f0 * (1.f + noise * depth * 0.5f));
		float fNoiseEven = std::max(0.01f, fEven * (1.f + noise * depth * 0.5f));
		sd.phaseOdd += fOdd * dt;
		if (sd.phaseOdd >= 1.f) {
			sd.phaseOdd -= std::floor(sd.phaseOdd);
			sd.wrapOdd = true;
		}
		sd.phaseEven += fNoiseEven * dt;
		if (sd.phaseEven >= 1.f) {
			sd.phaseEven -= std::floor(sd.phaseEven);
			sd.wrapEven = true;
		}
		sd.cleanPhase += f0 * dt;
		if (sd.cleanPhase >= 1.f)
			sd.cleanPhase -= std::floor(sd.cleanPhase);
		float fmOffset = fmDepth * fmMod * kFmCycles;
		out.odd[s] = std::sin(kTwoPi * (sd.phaseOdd + fmOffset)) * 0.7f;
		out.even[s] = std::sin(kTwoPi * (sd.phaseEven + fmOffset)) * 0.7f;
	}
	else if (md == SPECTRAL_CHAOS) {
		float ratio = 1.f + 15.f * c.focus[s] * c.focus[s];
		sd.phaseOdd += f0 * dt;
		if (sd.phaseOdd >= 1.f) {
			sd.phaseOdd -= std::floor(sd.phaseOdd);
			sd.wrapOdd = true;
		}
		sd.phaseEven += fEven * dt;
		if (sd.phaseEven >= 1.f) {
			sd.phaseEven -= std::floor(sd.phaseEven);
			sd.wrapEven = true;
		}
		sd.pairOdd += f0 * ratio * dt;
		if (sd.pairOdd >= 1.f)
			sd.pairOdd -= std::floor(sd.pairOdd);
		sd.pairEven += fEven * ratio * dt;
		if (sd.pairEven >= 1.f)
			sd.pairEven -= std::floor(sd.pairEven);
		sd.cleanPhase += f0 * dt;
		if (sd.cleanPhase >= 1.f)
			sd.cleanPhase -= std::floor(sd.cleanPhase);
		float p = c.partials[s];
		float fmOffset = fmDepth * fmMod * kFmCycles;
		float s1 = std::sin(kTwoPi * sd.pairOdd);
		float s2 = std::sin(kTwoPi * sd.pairEven);
		float m1 = std::sin(kTwoPi * (sd.phaseOdd + fmOffset + p * 0.5f * s1));
		float m2 = std::sin(kTwoPi * (sd.phaseEven + fmOffset + p * 0.5f * s2));
		float fb = c.slide[s];
		float c1 = std::tanh(sd.chaosA + fb * (m2 + 0.5f * sd.chaosC));
		float c2 = std::tanh(sd.chaosB + fb * (m1 + 0.5f * sd.chaosD));
		float c3 = std::tanh(sd.chaosC + fb * (s1 + 0.4f * c1));
		float c4 = std::tanh(sd.chaosD + fb * (s2 + 0.4f * c2));
		sd.chaosA = 0.995f * c1;
		sd.chaosB = 0.995f * c2;
		sd.chaosC = 0.995f * c3;
		sd.chaosD = 0.995f * c4;
		out.odd[s] = softClip(0.5f * (m1 + 0.5f * s1 + 0.35f * c1));
		out.even[s] = softClip(0.5f * (m2 + 0.5f * s2 + 0.35f * c2));
	}
	else {
		sd.phaseOdd += f0 * dt;
		if (sd.phaseOdd >= 1.f) {
			sd.phaseOdd -= std::floor(sd.phaseOdd);
			sd.wrapOdd = true;
		}
		sd.phaseEven += fEven * dt;
		if (sd.phaseEven >= 1.f) {
			sd.phaseEven -= std::floor(sd.phaseEven);
			sd.wrapEven = true;
		}
		sd.cleanPhase += f0 * dt;
		if (sd.cleanPhase >= 1.f)
			sd.cleanPhase -= std::floor(sd.cleanPhase);

		if (std::fabs(c.partials[s] - sd.lastPartials) > 1e-4f) {
			sd.lastPartials = c.partials[s];
			for (int n = 0; n < N; ++n)
				sd.pg[n] = spectralPartialGain(n, c.partials[s]);
		}

		float fmCycles = fmDepth * fmMod * kFmCycles;
		float bandLimit = 1.f + std::fabs(fmDepth) * kFmCycles;
		float maxF = std::max(f0, fEven) * bandLimit;
		float oddSum = 0.f;
		float evenSum = 0.f;
		for (int n = 1; n <= N; ++n) {
			if ((float) n * maxF >= 0.45f * sampleRate)
				break;
			float g = sd.spec[n - 1] * sd.pg[n - 1];
			if (g < 1e-6f)
				continue;
			float phO = (float) n * (sd.phaseOdd + fmCycles);
			float phE = (float) n * (sd.phaseEven + fmCycles);
			if (n & 1)
				oddSum += std::sin(kTwoPi * phO) * g;
			else
				evenSum += std::sin(kTwoPi * phE) * g;
		}
		out.odd[s] = softClip(oddSum * 0.5f);
		out.even[s] = softClip(evenSum * 0.5f);
	}

	if (md == SPECTRAL_SAM || md == SPECTRAL_SAO) {
		sd.subPhase += f0 * 0.5f * dt;
		if (sd.subPhase >= 1.f)
			sd.subPhase -= std::floor(sd.subPhase);
	}
	else {
		sd.subPhase += f0 * 0.5f * dt;
		if (sd.subPhase >= 1.f)
			sd.subPhase -= std::floor(sd.subPhase);
	}
	out.sine[s] = std::sin(kTwoPi * sd.cleanPhase) * 0.7f;

	float subAudio;
	if (s == 0) {
		float naive = 2.f * sd.subPhase - 1.f;
		subAudio = (naive - polyBlep(sd.subPhase, f0 * 0.5f * dt)) * 0.7f;
	}
	else {
		subAudio = std::tanh(2.f * std::sin(kTwoPi * sd.subPhase)) * 0.7f;
	}

	float absIn = std::fabs(c.audioIn[s]);
	float atk = 1.f - std::exp(-1.f / (0.001f * sampleRate));
	float rel = 1.f - std::exp(-1.f / (0.12f * sampleRate));
	sd.ef += (absIn - sd.ef) * (absIn > sd.ef ? atk : rel);
	if (!std::isfinite(sd.ef))
		sd.ef = 0.f;

	float cv = updateCV(s, subMode[s], dt);
	bool isCv = false;
	float subVal = 0.f;
	float subScale = 5.f;
	if (subMode[s] == SPECTRAL_SUB_AUTO) {
		if (md == SPECTRAL_SAM && !samSub[s]) {
			subVal = sd.ef;
			isCv = true;
			subScale = 8.f;
		}
		else {
			subVal = subAudio;
			subScale = 5.f;
		}
	}
	else if (subMode[s] == SPECTRAL_SUB_OSC) {
		subVal = subAudio;
		subScale = 5.f;
	}
	else {
		subVal = cv;
		isCv = true;
		subScale = 10.f;
	}
	out.sub[s] = subVal;
	out.subIsCv[s] = isCv;
	out.subScale[s] = subScale;

	if (sd.recording) {
		if (sd.recordClocked) {
			if (sd.recordTick) {
				captureSpectrum(s, c.partials[s]);
				sd.recordTick = false;
			}
		}
		else {
			sd.recordTimer += dt;
			while (sd.recordTimer >= 0.001 && sd.recordCount < SPECTRAL_MAX_SPECTRA) {
				captureSpectrum(s, c.partials[s]);
				sd.recordTimer -= 0.001;
			}
		}
		if (sd.recordCount >= SPECTRAL_MAX_SPECTRA)
			finalizeRecording(s);
	}
}

void SpectralEngine::process(const SpectralControls& c, SpectralOutputs& out) {
	if (!prepared)
		prepare(sampleRate);
	const float dt = 1.f / sampleRate;
	timeSeconds += dt;

	for (int s = 0; s < 2; ++s) {
		sides[s].clockConnected = c.clockConnected[s];
		sides[s].clockHigh = c.clock[s] > 1.f;
		bool edge = pendingClock[s] || pendingManual[s];
		pendingClock[s] = false;
		pendingManual[s] = false;
		if (pendingTapPeriod[s] > 0.f) {
			sides[s].cvRateHz = clampf(1.f / pendingTapPeriod[s], 0.125f, 20.f);
			pendingTapPeriod[s] = 0.f;
		}
		if (edge) {
			sides[s].lastClockTime = timeSeconds;
			bool cvClock = subMode[s] >= SPECTRAL_SUB_STEPPED;
			if (cvClock) {
				if (sides[s].cvLastEdge >= 0.f) {
					float period = timeSeconds - sides[s].cvLastEdge;
					if (period > 0.01f)
						sides[s].cvRateHz = clampf(1.f / period, 0.125f, 20.f);
				}
				sides[s].cvLastEdge = timeSeconds;
			}
			else if (mode[s] == SPECTRAL_SAO) {
				sides[s].clockSteps++;
			}
			if (sides[s].recording && sides[s].recordClocked)
				sides[s].recordTick = true;
		}
	}

	float fA = spectralNoteToHz(c.freq[0], c.fine[0], c.voct[0]);
	if (lowFreq[0] && mode[0] != SPECTRAL_SAM)
		fA *= 1.f / kLfDivisor;
	float fB;
	if (followMode != SPECTRAL_FOLLOW_OFF) {
		float offset = (c.freq[1] - 0.5f) * 8.f + c.fine[1] + c.voct[1];
		fB = fA * std::pow(2.f, offset);
	}
	else {
		fB = spectralNoteToHz(c.freq[1], c.fine[1], c.voct[1]);
		if (lowFreq[1] && mode[1] != SPECTRAL_SAM)
			fB *= 1.f / kLfDivisor;
	}
	fA = clampf(fA, 0.01f, 0.45f * sampleRate);
	fB = clampf(fB, 0.01f, 0.45f * sampleRate);

	float modForA = std::sin(kTwoPi * sides[1].phaseOdd);
	float modForB = std::sin(kTwoPi * sides[0].phaseOdd);

	processSide(0, fA, c, c.fmA, modForA, false, false, out);
	bool syncOdd = false;
	bool syncEven = false;
	if (followMode == SPECTRAL_FOLLOW_SYNC) {
		syncOdd = sides[0].wrapOdd;
		syncEven = sides[0].wrapEven;
	}
	processSide(1, fB, c, c.fmB, modForB, syncOdd, syncEven, out);

	updateStatus(c, out);
}

void SpectralEngine::updateStatus(const SpectralControls& c, const SpectralOutputs& out) {
	for (int s = 0; s < 2; ++s) {
		status.mode[s] = mode[s];
		status.subMode[s] = subMode[s];
		status.arraySlot[s] = arraySlot[s];
		status.lowFreq[s] = lowFreq[s];
		status.planar[s] = planar[s];
		status.freqHz[s] = sides[s].f0;
		status.slideValue[s] = c.slide[s];
		status.focusValue[s] = c.focus[s];
		status.partialsValue[s] = c.partials[s];
		status.fmIndex[s] = s == 0 ? c.fmA : c.fmB;
		status.arrayPos[s] = sides[s].arrayPos;
		status.arrayCount[s] = arrays[s][arraySlot[s]].count;
		status.recording[s] = sides[s].recording;
		status.recordProgress[s] = (float) sides[s].recordCount / (float) SPECTRAL_MAX_SPECTRA;
		status.clockHigh[s] = sides[s].clockHigh;
		status.subIsCv[s] = out.subIsCv[s];
		status.ef[s] = sides[s].ef;
		status.subLevel[s] = out.subIsCv[s] ? out.sub[s] : std::fabs(out.sub[s]);
		for (int b = 0; b < SPECTRAL_DISPLAY_BINS; ++b) {
			int n0 = b * 2;
			int n1 = std::min(n0 + 1, N - 1);
			status.spectrum[s][b] = std::max(sides[s].spec[n0], sides[s].spec[n1]);
		}
	}
	status.followMode = followMode;

	float ratio = 0.f;
	if (sides[0].f0 > 1.f && sides[1].f0 > 1.f)
		ratio = sides[1].f0 / sides[0].f0;
	if (ratio <= 0.f) {
		status.tuning = 0;
	}
	else {
		while (ratio < 1.f)
			ratio *= 2.f;
		while (ratio >= 2.f)
			ratio *= 0.5f;
		const float targets[6] = {1.f, 1.5f, 4.f / 3.f, 5.f / 4.f, 6.f / 5.f, 5.f / 3.f};
		const int colors[6] = {1, 1, 1, 2, 2, 2};
		float best = 1e9f;
		int color = 0;
		for (int i = 0; i < 6; ++i) {
			float d = std::fabs(ratio - targets[i]);
			if (d < best) {
				best = d;
				color = colors[i];
			}
		}
		status.tuning = best < 0.008f ? color : 0;
	}
}

} // namespace tapefield
