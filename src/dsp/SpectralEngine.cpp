#include "SpectralEngine.hpp"

#include <algorithm>
#include <cmath>

namespace tapefield {

constexpr float SpectralEngine::LF_DIVISOR;
constexpr float SpectralEngine::FM_CYCLES;
constexpr float SpectralEngine::BANK_GAIN;
constexpr float SpectralEngine::NOISE_DEV_REL;
constexpr float SpectralEngine::NOISE_DEV_HZ;
constexpr float SpectralEngine::CHAOS_LEAK_PER_S;
constexpr float SpectralEngine::EF_SCALE;
constexpr float SpectralEngine::TUNING_CENTS;
constexpr float SpectralEngine::ANALYSIS_BW_MIN;
constexpr float SpectralEngine::ANALYSIS_BW_OCT;
constexpr float SpectralEngine::WILD_GLIDE_SECONDS;
constexpr float SpectralEngine::WILD_NOTE_RATIO;
constexpr float SpectralEngine::WILD_NOTE_GAP;
constexpr float SpectralEngine::WILD_DWELL_MIN;
constexpr float SpectralEngine::WILD_DWELL_RANGE;
constexpr float SpectralEngine::WILD_CHAOS_SLIDE;

namespace {
const double kTwoPiD = 6.283185307179586476925;
const float kTwoPi = 6.28318530717958647692f;
const float kLiveScale = 0.8f;   // Live analysis level into the banks
const float kCvScale = 8.f;      // random/LFO CV range, volts
const float kModeFadeSeconds = 0.003f;
const double kCaptureSeconds = 0.001; // one spectrum per millisecond when not clocked
const float kAutoClockWindow = 3.f;   // a clock within 3 s makes capture clocked
// Wild intervals, semitones. The Even bank keeps to intervals that fuse with
// the Odd bank, so a melody stays in tune.
const float kWildEven[8] = {12.f, 7.f, -12.f, -5.f, 12.f, 19.f, 7.f, -12.f};
const float kWildChaos[8] = {0.f, 7.f, -5.f, 12.f, 3.f, -12.f, 10.f, -2.f};

inline float clampf(float x, float lo, float hi) {
	return spectralClamp(x, lo, hi);
}

// Linear up to the knee, then a smooth shoulder to the ceiling.
inline float softClip(float x) {
	const float knee = 1.2f, ceil = 1.6f;
	float a = std::fabs(x);
	if (a <= knee)
		return x;
	float y = knee + (ceil - knee) * std::tanh((a - knee) / (ceil - knee));
	return x < 0.f ? -y : y;
}

inline double wrap01(double p) {
	return p - std::floor(p);
}

void fillDefaultArray(SpectralArrayData& a) {
	const float pi = 3.14159265358979323846f;
	a.count = SPECTRAL_MAX_SPECTRA;
	a.user = false;
	a.gain = 1.f;
	for (int i = 0; i < SPECTRAL_MAX_SPECTRA; ++i) {
		float t = (float) i / (float) (SPECTRAL_MAX_SPECTRA - 1);
		float* dst = a.frame(i);
		float duty = 0.5f - 0.4f * t;
		float sum = 0.f;
		for (int n = 1; n <= SPECTRAL_PARTIALS; ++n) {
			float sine = (n == 1) ? 1.f : 0.f;
			float saw = 1.f / (float) n;
			float square = (n & 1) ? 1.f / (float) n : 0.f;
			float pulse = std::fabs(std::sin(pi * (float) n * duty) / (pi * (float) n));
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

// Residual tables for the sync corrector: windowed-sinc step, ramp and
// parabola responses minus their ideal (discontinuous) shapes, over
// [-LATENCY, LATENCY] samples at 64 points per sample.
struct SyncTables {
	static const int RES = 64;
	static const int HALF = SyncCorrector::LATENCY;
	static const int LEN = 2 * HALF * RES + 1;
	float r0[LEN], r1[LEN], r2[LEN];

	SyncTables() {
		const int fine = 16; // integration substeps per table point
		const double dx = 1.0 / (RES * fine);
		const double cutoff = 0.92; // of Nyquist
		std::vector<double> h((size_t) (2 * HALF * RES * fine + 1));
		double area = 0.0;
		for (size_t i = 0; i < h.size(); ++i) {
			double x = -HALF + (double) i * dx;
			double sinc = std::fabs(x) < 1e-12 ? cutoff : std::sin(3.141592653589793 * cutoff * x) / (3.141592653589793 * x);
			double w = (x + HALF) / (2.0 * HALF); // 0..1
			double win = 0.35875 - 0.48829 * std::cos(2.0 * 3.141592653589793 * w) + 0.14128 * std::cos(4.0 * 3.141592653589793 * w) -
				0.01168 * std::cos(6.0 * 3.141592653589793 * w);
			h[i] = sinc * win;
			area += h[i] * dx;
		}
		double S = 0.0, R1 = 0.0, R2 = 0.0;
		for (size_t i = 0; i < h.size(); ++i) {
			double x = -HALF + (double) i * dx;
			S += h[i] / area * dx;
			R1 += S * dx;
			R2 += R1 * dx;
			if (i % fine == 0) {
				size_t k = i / fine;
				double xp = std::max(0.0, x);
				// r0 holds the (continuous) band-limited step itself; the ideal
				// step is subtracted after interpolation.
				r0[k] = (float) S;
				r1[k] = (float) (R1 - xp);
				r2[k] = (float) (R2 - 0.5 * xp * xp);
			}
		}
		r0[LEN - 1] = 1.f;
		r1[LEN - 1] = r2[LEN - 1] = 0.f;
	}

	static const SyncTables& get() {
		static const SyncTables tables;
		return tables;
	}
};
} // namespace

// ---------------------------------------------------------------- sync corrector

void SyncCorrector::add(float d, float jump0, float jump1, float jump2) {
	const SyncTables& t = SyncTables::get();
	// The event is at time -d relative to the current sample. Affected
	// samples are k = -LATENCY .. LATENCY-1 relative to now.
	for (int k = -LATENCY; k < LATENCY; ++k) {
		float x = (float) k + d; // time since the event
		float idx = (x + (float) SyncTables::HALF) * (float) SyncTables::RES;
		if (idx < 0.f || idx >= (float) (SyncTables::LEN - 1))
			continue;
		int i = (int) idx;
		float f = idx - (float) i;
		float r0 = t.r0[i] + (t.r0[i + 1] - t.r0[i]) * f - (x >= 0.f ? 1.f : 0.f);
		float r1 = t.r1[i] + (t.r1[i + 1] - t.r1[i]) * f;
		float r2 = t.r2[i] + (t.r2[i + 1] - t.r2[i]) * f;
		acc[(int) ((n + k) & (SIZE - 1))] += jump0 * r0 + jump1 * r1 + jump2 * r2;
	}
}

float SyncCorrector::push(float x) {
	acc[(int) (n & (SIZE - 1))] += x;
	int outIdx = (int) ((n - LATENCY) & (SIZE - 1));
	float y = acc[outIdx];
	acc[outIdx] = 0.f;
	n++;
	return y;
}

// ---------------------------------------------------------------- array bank

SpectralArrayBank::SpectralArrayBank() {
	defaults.reset(new SpectralArrayData());
	fillDefaultArray(*defaults);
	for (int s = 0; s < 2; ++s) {
		for (int i = 0; i < POOL; ++i)
			pool[s][i].reset(new SpectralArrayData());
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
			slots[s][slot].store(defaults.get());
			versions[s][slot].store(0);
		}
		scratchBuf[s] = pool[s][0].get();
	}
}

SpectralArrayData* SpectralArrayBank::findFree(int side, uint64_t now) {
	for (int i = 0; i < POOL; ++i) {
		SpectralArrayData* p = pool[side][i].get();
		if (p == scratchBuf[side])
			continue;
		bool used = false;
		for (int slot = 0; slot < SPECTRAL_SLOTS && !used; ++slot)
			used = slots[side][slot].load(std::memory_order_relaxed) == p;
		if (used)
			continue;
		uint64_t r = p->retiredAt.load(std::memory_order_relaxed);
		if (r != 0 && now < r + 2)
			continue;
		return p;
	}
	return nullptr;
}

void SpectralArrayBank::retire(SpectralArrayData* d, uint64_t now) {
	if (d && d != defaults.get())
		d->retiredAt.store(now + 1, std::memory_order_relaxed);
}

bool SpectralArrayBank::tryCommitScratch(int side, int slot, uint64_t now) {
	if (!mutex.try_lock())
		return false;
	SpectralArrayData* old = slots[side][slot].load(std::memory_order_relaxed);
	SpectralArrayData* next = (old != defaults.get()) ? old : findFree(side, now);
	if (!next) {
		mutex.unlock();
		return false;
	}
	SpectralArrayData* fresh = scratchBuf[side];
	fresh->retiredAt.store(0, std::memory_order_relaxed);
	slots[side][slot].store(fresh, std::memory_order_release);
	versions[side][slot].fetch_add(1, std::memory_order_acq_rel);
	scratchBuf[side] = next;
	mutex.unlock();
	return true;
}

bool SpectralArrayBank::tryClear(int side, int slot, uint64_t now) {
	if (!mutex.try_lock())
		return false;
	SpectralArrayData* old = slots[side][slot].exchange(defaults.get(), std::memory_order_acq_rel);
	if (old != defaults.get()) {
		retire(old, now);
		versions[side][slot].fetch_add(1, std::memory_order_acq_rel);
	}
	mutex.unlock();
	return true;
}

void SpectralArrayBank::clearLocked(int side, int slot, uint64_t now) {
	std::lock_guard<std::mutex> lock(mutex);
	SpectralArrayData* old = slots[side][slot].exchange(defaults.get(), std::memory_order_acq_rel);
	if (old != defaults.get()) {
		retire(old, now);
		versions[side][slot].fetch_add(1, std::memory_order_acq_rel);
	}
}

bool SpectralArrayBank::load(int side, int slot, const float* data, int frames, float gain, uint64_t now) {
	if (side < 0 || side > 1 || slot < 0 || slot >= SPECTRAL_SLOTS)
		return false;
	std::lock_guard<std::mutex> lock(mutex);
	if (!data || frames <= 0) {
		SpectralArrayData* old = slots[side][slot].exchange(defaults.get(), std::memory_order_acq_rel);
		if (old != defaults.get()) {
			retire(old, now);
			versions[side][slot].fetch_add(1, std::memory_order_acq_rel);
		}
		return true;
	}
	SpectralArrayData* buf = findFree(side, now);
	if (!buf)
		return false;
	frames = std::min(frames, SPECTRAL_MAX_SPECTRA);
	std::copy(data, data + (size_t) frames * SPECTRAL_PARTIALS, buf->data.begin());
	buf->count = frames;
	buf->gain = std::isfinite(gain) && gain > 0.f ? gain : 1.f;
	buf->user = true;
	buf->retiredAt.store(0, std::memory_order_relaxed);
	SpectralArrayData* old = slots[side][slot].exchange(buf, std::memory_order_acq_rel);
	retire(old, now);
	versions[side][slot].fetch_add(1, std::memory_order_acq_rel);
	return true;
}

int SpectralArrayBank::copy(int side, int slot, std::vector<float>& out, float& gain) {
	std::lock_guard<std::mutex> lock(mutex);
	const SpectralArrayData* d = slots[side][slot].load(std::memory_order_acquire);
	if (!d || d == defaults.get() || !d->user || d->count <= 0)
		return 0;
	out.assign(d->data.begin(), d->data.begin() + (size_t) d->count * SPECTRAL_PARTIALS);
	gain = d->gain;
	return d->count;
}

// ---------------------------------------------------------------- engine

SpectralEngine::Side::Side() {
	phaseOdd = phaseEven = corePhase = subPhase = analysisPhase = pairOdd = pairEven = 0.0;
	f0 = 0.f;
	fEven = 0.f;
	fmIndex = 0.f;
	for (int i = 0; i < N; ++i) {
		spec[i] = specTarget[i] = specStep[i] = 0.f;
		pg[i] = 0.f;
		hetRe1[i] = hetIm1[i] = hetRe2[i] = hetIm2[i] = 0.f;
		hetRe3[i] = hetIm3[i] = hetRe4[i] = hetIm4[i] = 0.f;
		env[i] = 0.f;
	}
	lastPartials = -1.f;
	hetCoef = 0.f;
	envAtt = envRel = 0.f;
	ef = 0.f;
	cvPhase = 0.0;
	cvRateHz = 1.f;
	cvLastEdge = -1;
	randStep = randTarget = randSmooth = 0.5f;
	lastClock = INT64_MIN / 2;
	clockSteps = 0;
	arrayPos = 0.f;
	recording = recordClocked = recordTick = finalizePending = false;
	recordCount = 0;
	recordSlot = 0;
	recordTimer = 0.0;
	recordPeak = 0.f;
	noiseLp = noiseHp = 0.f;
	chaosA = chaosB = chaosC = chaosD = 0.f;
	wrapOdd = wrapEven = false;
	wrapFracOdd = wrapFracEven = 0.f;
	pendingMode = -1;
	modeFade = 1.f;
	lastMode = -1;
	rng = 0x9e3779b9u;
	blockCounter = 0;
}

SpectralEngine::SpectralEngine() {
	for (int s = 0; s < 2; ++s) {
		mode[s] = SPECTRAL_ARRAY;
		subMode[s] = SPECTRAL_SUB_AUTO;
		arraySlot[s] = 0;
		lowFreq[s] = false;
		fineScan[s] = false;
		liveSub[s] = false;
		pendingClock[s] = false;
		pendingExternal[s] = false;
		pendingTapPeriod[s] = 0.f;
		deleteRequest[s] = -1;
	}
	followMode = SPECTRAL_FOLLOW_OFF;
	sampleRate = 48000.f;
	prepared = false;
	sampleCounter = 0;
	seed(0x9e3779b9u);
}

void SpectralEngine::setSampleRate(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	for (int s = 0; s < 2; ++s)
		sides[s].blockCounter = 0;
}

void SpectralEngine::seed(uint32_t s) {
	uint32_t base = s ? s : 0x9e3779b9u;
	sides[0].rng = base;
	sides[1].rng = (base ^ 0x85ebca6bu) ? (base ^ 0x85ebca6bu) : 0x1234567u;
	for (int i = 0; i < 2; ++i)
		sides[i].fold.seed((float) (sides[i].rng >> 8) / 16777216.f);
}

void SpectralEngine::initSide(int s) {
	uint32_t keepRng = sides[s].rng;
	float keepRate = sides[s].cvRateHz;
	WildFold keepFold = sides[s].fold;
	sides[s] = Side();
	sides[s].fold = keepFold;
	sides[s].rng = keepRng;
	sides[s].cvRateHz = keepRate;
}

void SpectralEngine::prepare(float rate) {
	setSampleRate(rate);
	for (int s = 0; s < 2; ++s)
		initSide(s);
	prepared = true;
}

void SpectralEngine::reset() {
	for (int s = 0; s < 2; ++s) {
		abortRecording(s);
		initSide(s);
		pendingClock[s] = false;
		pendingExternal[s] = false;
		pendingTapPeriod[s] = 0.f;
		deleteRequest[s] = -1;
	}
	status = SpectralStatus();
}

float SpectralEngine::evenDetune(int md, float knob, float cv, bool cvConnected) {
	// The In knob is an attenuator. Unpatched, the jack is normalled to a
	// fixed offset: Array mode detunes the Even harmonics down (to an octave
	// at full), Noise and Chaos detune the Even sine up. Patched, the knob
	// scales the CV at 1 V/oct.
	knob = clampf(knob, 0.f, 1.f);
	if (md == SPECTRAL_LIVE)
		return 0.f;
	if (cvConnected)
		return clampf(knob * spectralFinite(cv), -4.f, 4.f);
	return md == SPECTRAL_ARRAY ? -knob : knob;
}

float SpectralEngine::liveGain(float knob) {
	// Attenuator with gain: silent at 0, unity at noon, +12 dB at full.
	knob = clampf(knob, 0.f, 1.f);
	return 4.f * knob * knob;
}

int SpectralEngine::tuningFor(float fA, float fB) {
	if (!(fA > 1.f) || !(fB > 1.f))
		return 0;
	float cents = 1200.f * std::log2(fB / fA);
	cents = std::fmod(cents, 1200.f);
	if (cents < 0.f)
		cents += 1200.f;
	auto dist = [&](float target) {
		float d = std::fabs(cents - target);
		return std::min(d, 1200.f - d);
	};
	// Unison/octave, fifth, fourth.
	const float green[3] = {0.f, 701.955f, 498.045f};
	// Major third (5:4) and major sixth (5:3).
	const float red[2] = {386.314f, 884.359f};
	for (float t : green)
		if (dist(t) <= TUNING_CENTS)
			return 1;
	for (float t : red)
		if (dist(t) <= TUNING_CENTS)
			return 2;
	return 0;
}

void SpectralEngine::clockEdge(int side, bool manual) {
	if (side == 0 || side == 1) {
		pendingClock[side] = true;
		if (!manual)
			pendingExternal[side] = true;
	}
}

void SpectralEngine::tapTempo(int side, float periodSeconds) {
	if ((side == 0 || side == 1) && periodSeconds > 0.001f && std::isfinite(periodSeconds))
		pendingTapPeriod[side] = periodSeconds;
}

bool SpectralEngine::startRecording(int side) {
	if (side < 0 || side > 1 || mode[side] != SPECTRAL_LIVE)
		return false;
	Side& sd = sides[side];
	if (sd.recording)
		return true;
	sd.recording = true;
	sd.finalizePending = false;
	sd.recordClocked = (sampleCounter - sd.lastClock) < (int64_t) (kAutoClockWindow * sampleRate);
	sd.recordCount = 0;
	sd.recordSlot = arraySlot[side];
	sd.recordPeak = 0.f;
	sd.recordTimer = 0.0;
	sd.recordTick = false;
	return true;
}

void SpectralEngine::stopRecording(int side) {
	if (side < 0 || side > 1)
		return;
	if (sides[side].recording)
		finalizeRecording(side);
}

void SpectralEngine::abortRecording(int side) {
	Side& sd = sides[side];
	sd.recording = false;
	sd.finalizePending = false;
	sd.recordTick = false;
	sd.recordCount = 0;
}

void SpectralEngine::finalizeRecording(int side) {
	Side& sd = sides[side];
	if (!sd.recording)
		return;
	if (sd.recordCount <= 0) {
		// Nothing captured: keep the previous array.
		abortRecording(side);
		return;
	}
	SpectralArrayData* scratch = bank.scratch(side);
	scratch->count = std::min(sd.recordCount, SPECTRAL_MAX_SPECTRA);
	scratch->gain = clampf(0.9f / std::max(sd.recordPeak, 1e-4f), 0.001f, 1000.f);
	scratch->user = true;
	if (bank.tryCommitScratch(side, sd.recordSlot, bank.epoch.load(std::memory_order_relaxed))) {
		abortRecording(side);
	}
	else {
		// The bank is busy (a save or load is copying); retry next sample.
		sd.finalizePending = true;
	}
}

void SpectralEngine::deleteArray(int side, int slot) {
	if (side < 0 || side > 1 || slot < 0 || slot >= SPECTRAL_SLOTS)
		return;
	if (sides[side].recording && sides[side].recordSlot == slot)
		abortRecording(side);
	if (!bank.tryClear(side, slot, bank.epoch.load(std::memory_order_relaxed)))
		deleteRequest[side] = slot; // retry next sample
}

float SpectralEngine::rand01(int s) {
	uint32_t x = sides[s].rng;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	sides[s].rng = x ? x : 0x9e3779b9u;
	return (float) (x & 0x00ffffffu) / 16777215.f;
}

// ---------------------------------------------------------------- analysis

void SpectralEngine::analyze(int s, float x, float analysisHz) {
	Side& sd = sides[s];
	sd.analysisPhase = wrap01(sd.analysisPhase + (double) analysisHz / (double) sampleRate);
	const double th = kTwoPiD * sd.analysisPhase;
	const double c1 = std::cos(th), s1 = std::sin(th);
	double cn = c1, sn = s1;
	const float a = sd.hetCoef;
	const int nMax = std::min(N, (int) (0.45f * sampleRate / std::max(analysisHz, 1.f)));
	for (int n = 0; n < nMax; ++n) {
		float re = x * (float) cn;
		float im = -x * (float) sn;
		// Four one-pole stages per component: selective and still quick.
		sd.hetRe1[n] += (re - sd.hetRe1[n]) * a;
		sd.hetIm1[n] += (im - sd.hetIm1[n]) * a;
		sd.hetRe2[n] += (sd.hetRe1[n] - sd.hetRe2[n]) * a;
		sd.hetIm2[n] += (sd.hetIm1[n] - sd.hetIm2[n]) * a;
		sd.hetRe3[n] += (sd.hetRe2[n] - sd.hetRe3[n]) * a;
		sd.hetIm3[n] += (sd.hetIm2[n] - sd.hetIm3[n]) * a;
		sd.hetRe4[n] += (sd.hetRe3[n] - sd.hetRe4[n]) * a;
		sd.hetIm4[n] += (sd.hetIm3[n] - sd.hetIm4[n]) * a;
		double cNext = cn * c1 - sn * s1;
		sn = sn * c1 + cn * s1;
		cn = cNext;
	}
}

// ---------------------------------------------------------------- arrays

void SpectralEngine::readArray(int s, float slide, float focus, float* out) {
	Side& sd = sides[s];
	const SpectralArrayData* a = bank.get(s, arraySlot[s]);
	int count = a ? a->count : 0;
	if (count <= 0) {
		for (int n = 0; n < N; ++n)
			out[n] = 0.f;
		sd.arrayPos = 0.f;
		return;
	}
	if (sd.clockSteps >= count || sd.clockSteps < 0)
		sd.clockSteps = ((sd.clockSteps % count) + count) % count;
	double pos = (double) slide * (double) (count - 1) + (double) sd.clockSteps;
	if (fineScan[s]) {
		// Slide selects coarsely through the whole array; Focus moves finely
		// within a window of about sqrt(count) spectra around it.
		double span = std::sqrt((double) count);
		pos += ((double) focus - 0.5) * span;
	}
	pos = std::fmod(pos, (double) count);
	if (pos < 0.0)
		pos += (double) count;
	int i0 = (int) pos;
	if (i0 >= count)
		i0 = count - 1;
	int i1 = (i0 + 1) % count;
	float f = (float) (pos - (double) i0);
	const float* f0 = a->frame(i0);
	const float* f1 = a->frame(i1);
	const float g = a->gain;
	for (int n = 0; n < N; ++n) {
		float v = (f0[n] * (1.f - f) + f1[n] * f) * g;
		out[n] = std::isfinite(v) && v > 0.f ? v : 0.f;
	}
	sd.arrayPos = (float) pos;

	if (!fineScan[s]) {
		// Spectral contrast: a power law relative to the frame's loudest
		// harmonic, then the original RMS is restored, so the effect does not
		// depend on the frame's level.
		float gamma = std::exp2((0.5f - focus) * 2.f);
		if (std::fabs(gamma - 1.f) > 1e-3f) {
			float pk = 0.f, rms0 = 0.f;
			for (int n = 0; n < N; ++n) {
				pk = std::max(pk, out[n]);
				rms0 += out[n] * out[n];
			}
			if (pk > 1e-9f) {
				float inv = 1.f / pk, rms1 = 0.f;
				for (int n = 0; n < N; ++n) {
					out[n] = pk * std::pow(out[n] * inv, gamma);
					rms1 += out[n] * out[n];
				}
				float k = std::sqrt((rms0 + 1e-12f) / (rms1 + 1e-12f));
				for (int n = 0; n < N; ++n)
					out[n] *= k;
			}
		}
	}
}

void SpectralEngine::captureSpectrum(int s, float partials) {
	Side& sd = sides[s];
	if (sd.recordCount >= SPECTRAL_MAX_SPECTRA)
		return;
	float* dst = bank.scratch(s)->frame(sd.recordCount);
	float energy = 0.f;
	for (int n = 0; n < N; ++n) {
		float g = sd.spec[n] * spectralPartialGain(n, partials);
		dst[n] = g;
		energy += g * g;
	}
	sd.recordPeak = std::max(sd.recordPeak, std::sqrt(energy));
	sd.recordCount++;
}

// ---------------------------------------------------------------- Sub/CV

float SpectralEngine::updateCV(int s, float dt) {
	Side& sd = sides[s];
	const int sm = subMode[s];
	// Clocked if an edge arrived within about two periods; otherwise free-run.
	bool clocked = sd.cvLastEdge >= 0 &&
		(double) (sampleCounter - sd.cvLastEdge) < 2.0 * (double) sampleRate / std::max(0.125f, sd.cvRateHz);
	sd.cvPhase += (double) sd.cvRateHz * dt;
	if (sd.cvPhase >= 1.0) {
		sd.cvPhase -= std::floor(sd.cvPhase);
		if (clocked)
			sd.cvPhase = std::min(sd.cvPhase, 0.999999);
		else {
			sd.randStep = rand01(s);
			sd.randTarget = rand01(s);
		}
	}
	float smoothCoeff = 1.f - std::exp(-dt * std::max(1.f, 4.f * sd.cvRateHz));
	sd.randSmooth += (sd.randTarget - sd.randSmooth) * smoothCoeff;
	switch (sm) {
		case SPECTRAL_SUB_STEPPED: return sd.randStep;
		case SPECTRAL_SUB_SMOOTH: return sd.randSmooth;
		case SPECTRAL_SUB_TRIANGLE: return (float) (1.0 - std::fabs(2.0 * sd.cvPhase - 1.0));
		case SPECTRAL_SUB_RAMP: return (float) sd.cvPhase;
		default: return 0.f;
	}
}

// ---------------------------------------------------------------- synthesis

float SpectralEngine::bankSum(const Side& sd, double phase, int parity, float fBank, float fmCycles, float dev, float fmHz) const {
	// Sum of the odd (parity 1) or even (parity 2) harmonics of the current
	// spectrum, by a Chebyshev recurrence in steps of two harmonics. Each
	// harmonic fades out as its peak instantaneous frequency (including the
	// FM deviation and modulator sidebands) approaches Nyquist.
	const double th = kTwoPiD * (phase + (double) fmCycles);
	const double c2 = std::cos(2.0 * th);
	double sPrev, sCur;
	if (parity == 1) {
		sCur = std::sin(th);
		sPrev = -sCur;
	}
	else {
		sPrev = 0.0;
		sCur = std::sin(2.0 * th);
	}
	const float top = 0.48f * sampleRate;
	const float fadeW = 0.06f * sampleRate;
	const float perN = std::fabs(fBank) + dev;
	double sum = 0.0;
	for (int n = parity; n <= N; n += 2) {
		float fmax = (float) n * perN + fmHz;
		if (fmax >= top)
			break;
		float g = sd.spec[n - 1] * sd.pg[n - 1];
		float taper = (top - fmax) / fadeW;
		if (taper < 1.f)
			g *= taper;
		sum += (double) g * sCur;
		double sNext = 2.0 * c2 * sCur - sPrev;
		sPrev = sCur;
		sCur = sNext;
	}
	return (float) sum;
}

float SpectralEngine::bankDerivative(const Side& sd, double phase, int parity, float fBank, float fmCycles, float dev, float fmHz, int order) const {
	// Order 1: sum g n 2pi cos(n th). Order 2: -sum g (n 2pi)^2 sin(n th).
	const double th = kTwoPiD * (phase + (double) fmCycles);
	const double c2 = std::cos(2.0 * th);
	double prev, cur;
	if (order == 1) {
		if (parity == 1) {
			cur = std::cos(th);
			prev = cur;
		}
		else {
			prev = 1.0;
			cur = std::cos(2.0 * th);
		}
	}
	else {
		if (parity == 1) {
			cur = std::sin(th);
			prev = -cur;
		}
		else {
			prev = 0.0;
			cur = std::sin(2.0 * th);
		}
	}
	const float top = 0.48f * sampleRate;
	const float fadeW = 0.06f * sampleRate;
	const float perN = std::fabs(fBank) + dev;
	double sum = 0.0;
	for (int n = parity; n <= N; n += 2) {
		float fmax = (float) n * perN + fmHz;
		if (fmax >= top)
			break;
		float g = sd.spec[n - 1] * sd.pg[n - 1];
		float taper = (top - fmax) / fadeW;
		if (taper < 1.f)
			g *= taper;
		double w = kTwoPiD * (double) n;
		sum += (double) g * (order == 1 ? w : -w * w) * cur;
		double next = 2.0 * c2 * cur - prev;
		prev = cur;
		cur = next;
	}
	return (float) sum;
}

void SpectralEngine::controlBlock(int s, float f0, const SpectralControls& c) {
	Side& sd = sides[s];
	const int md = mode[s];
	// Partials gains.
	if (std::fabs(c.partials[s] - sd.lastPartials) > 1e-5f) {
		sd.lastPartials = c.partials[s];
		for (int n = 0; n < N; ++n)
			sd.pg[n] = spectralPartialGain(n, c.partials[s]);
	}
	if (md == SPECTRAL_LIVE) {
		float analysisHz = clampf(spectralNoteToHz(c.slide[s], 0.f, 0.f), 5.f, 0.45f * sampleRate);
		float focus = clampf(c.focus[s], 0.f, 1.f);
		// Focus widens each harmonic's capture band (relative to the
		// harmonic spacing) and slows its envelope.
		float bw = analysisHz * ANALYSIS_BW_MIN * std::exp2(ANALYSIS_BW_OCT * focus);
		sd.hetCoef = 1.f - std::exp(-kTwoPi * bw / sampleRate);
		float attack = 0.001f * std::exp2(5.f * focus);
		float release = 0.005f * std::exp2(8.f * focus);
		float blockDt = (float) BLOCK / sampleRate;
		sd.envAtt = 1.f - std::exp(-blockDt / attack);
		sd.envRel = 1.f - std::exp(-blockDt / release);
		int nMax = std::min(N, (int) (0.45f * sampleRate / analysisHz));
		for (int n = 0; n < N; ++n) {
			float amp = 0.f;
			if (n < nMax) {
				float re = sd.hetRe4[n], im = sd.hetIm4[n];
				amp = 2.f * std::sqrt(re * re + im * im);
			}
			if (!std::isfinite(amp))
				amp = 0.f;
			float coeff = amp > sd.env[n] ? sd.envAtt : sd.envRel;
			sd.env[n] += (amp - sd.env[n]) * coeff;
			sd.specTarget[n] = clampf(sd.env[n] * kLiveScale, 0.f, 4.f);
		}
		status.analysisHz[s] = analysisHz;
	}
	else if (md == SPECTRAL_ARRAY) {
		readArray(s, clampf(c.slide[s], 0.f, 1.f), clampf(c.focus[s], 0.f, 1.f), sd.specTarget);
	}
	else {
		for (int n = 0; n < N; ++n)
			sd.specTarget[n] = 0.f;
	}
	const float inv = 1.f / (float) BLOCK;
	for (int n = 0; n < N; ++n)
		sd.specStep[n] = (sd.specTarget[n] - sd.spec[n]) * inv;
	(void) f0;
}

void SpectralEngine::wildSide(int s, float f0, SpectralControls& c) {
	// Array, Live and Noise: every new note or clock, or every few seconds on a
	// held note, the Even bank may take a new interval and Slide a new place.
	// Chaos makes its own decisions in processSide().
	Side& sd = sides[s];
	const float dt = 1.f / sampleRate;
	const int md = sd.lastMode;
	if (md < 0 || md == SPECTRAL_CHAOS)
		return;
	sd.wildSince = std::min(1.f, sd.wildSince + dt);
	const bool note = f0 > sd.wildNoteHz * WILD_NOTE_RATIO || f0 * WILD_NOTE_RATIO < sd.wildNoteHz;
	if (wild.now > 0.f) {
		sd.wildDwell -= dt;
		const bool prompted = (note || sd.wildClock) && sd.wildSince >= WILD_NOTE_GAP;
		if (prompted || sd.wildDwell <= 0.f) {
			float x = sd.fold.next(29.f * (sd.heardOdd + 0.7f * sd.heardEven));
			float y = WildFold::frac(13.7f * x);
			sd.evenTo = x < wild.now ? kWildEven[(int) (x / wild.now * 8.f) & 7] / 12.f : 0.f;
			// Moving Slide in Live mode would only detune the analysis.
			sd.slideTo = md == SPECTRAL_LIVE ? 0.f : wild.now * (y - 0.5f);
			sd.wildDwell = WILD_DWELL_MIN + WILD_DWELL_RANGE * WildFold::frac(7.7f * y);
			sd.wildSince = 0.f;
			sd.wildClock = false;
			sd.wildNoteHz = f0;
		}
	}
	else {
		sd.wildClock = false;
		if (note)
			sd.wildNoteHz = f0;
		if (wild.home())
			sd.evenTo = sd.slideTo = 0.f;
	}
	const float glide = std::min(1.f, dt / WILD_GLIDE_SECONDS);
	auto follow = [&](float& now, float to) {
		now += (to - now) * glide;
		if (std::fabs(to - now) < 1e-6f)
			now = to;
	};
	follow(sd.evenNow, sd.evenTo);
	follow(sd.slideNow, sd.slideTo);
	if (sd.slideNow != 0.f && md != SPECTRAL_LIVE)
		c.slide[s] = clampf(c.slide[s] + sd.slideNow, 0.f, 1.f);
}

void SpectralEngine::processSide(int s, float f0, const SpectralControls& c, float fmDepth, float fmHz,
	float fmMod, bool syncOdd, float syncFracOdd, bool syncEven, float syncFracEven, SpectralOutputs& out) {
	Side& sd = sides[s];
	const float dt = 1.f / sampleRate;

	// ---- Mode changes: fade out, switch, fade back in.
	if (sd.pendingMode < 0 && mode[s] != sd.lastMode) {
		if (sd.lastMode < 0) {
			sd.lastMode = mode[s];
		}
		else {
			sd.pendingMode = mode[s];
		}
	}
	const float fadeStep = dt / kModeFadeSeconds;
	if (sd.pendingMode >= 0) {
		sd.modeFade -= fadeStep;
		if (sd.modeFade <= 0.f) {
			sd.modeFade = 0.f;
			int md = sd.pendingMode;
			sd.pendingMode = -1;
			sd.lastMode = md;
			for (int n = 0; n < N; ++n) {
				sd.spec[n] = sd.specTarget[n] = sd.specStep[n] = 0.f;
				sd.hetRe1[n] = sd.hetIm1[n] = sd.hetRe2[n] = sd.hetIm2[n] = 0.f;
				sd.hetRe3[n] = sd.hetIm3[n] = sd.hetRe4[n] = sd.hetIm4[n] = 0.f;
				sd.env[n] = 0.f;
			}
			sd.noiseLp = sd.noiseHp = 0.f;
			sd.chaosA = sd.chaosB = sd.chaosC = sd.chaosD = 0.f;
			sd.blockCounter = 0;
			sd.slideTo = sd.slideNow = sd.evenTo = sd.evenNow = 0.f;
			sd.bendTo[0] = sd.bendTo[1] = sd.bendNow[0] = sd.bendNow[1] = 0.f;
			sd.wildDwell = 0.f;
		}
	}
	else if (sd.modeFade < 1.f) {
		sd.modeFade = std::min(1.f, sd.modeFade + fadeStep);
	}
	const int md = sd.lastMode;

	if (sd.recording && (md != SPECTRAL_LIVE || sd.recordSlot != arraySlot[s]))
		finalizeRecording(s);
	if (sd.finalizePending)
		finalizeRecording(s);

	// ---- Inputs.
	float input = spectralFinite(c.audioIn[s]);
	float detune = evenDetune(md, c.inLevel[s], c.inCv[s], c.inCvConnected[s]);
	float fEven = f0 * std::exp2(detune + (md == SPECTRAL_CHAOS ? 0.f : sd.evenNow));
	sd.f0 = f0;
	sd.fEven = fEven;

	if (md == SPECTRAL_LIVE) {
		float analysisHz = clampf(spectralNoteToHz(clampf(c.slide[s], 0.f, 1.f), 0.f, 0.f), 5.f, 0.45f * sampleRate);
		analyze(s, input * liveGain(c.inLevel[s]), analysisHz);
	}

	if (sd.blockCounter-- <= 0) {
		sd.blockCounter = BLOCK - 1;
		controlBlock(s, f0, c);
	}
	for (int n = 0; n < N; ++n)
		sd.spec[n] += sd.specStep[n];

	// ---- Phases. The core (Sine/Sub) is never modulated or synced.
	const double incCore = (double) f0 * dt;
	sd.corePhase = wrap01(sd.corePhase + incCore);
	sd.subPhase = wrap01(sd.subPhase + 0.5 * incCore);

	// Noise: the banks' instantaneous frequency is modulated by filtered noise.
	float noiseOffset = 0.f;
	float noiseAm = 1.f;
	if (md == SPECTRAL_NOISE) {
		float white = rand01(s) * 2.f - 1.f;
		float lpHz = clampf(20.f * std::exp2(clampf(c.slide[s], 0.f, 1.f) * 10.f), 20.f, 0.45f * sampleRate);
		float hpHz = clampf(20.f * std::exp2(clampf(c.focus[s], 0.f, 1.f) * 10.f), 20.f, 0.45f * sampleRate);
		float lpA = 1.f - std::exp(-kTwoPi * lpHz / sampleRate);
		float hpA = 1.f - std::exp(-kTwoPi * hpHz / sampleRate);
		sd.noiseLp += (white - sd.noiseLp) * lpA;
		sd.noiseHp += (sd.noiseLp - sd.noiseHp) * hpA;
		float band = sd.noiseLp - sd.noiseHp;
		// Scale so a full-band noise has unit RMS at any sample rate; a
		// narrower band is proportionally quieter, so Slide CCW and Focus CW
		// narrow the sidebands.
		float norm = std::sqrt(3.f * sampleRate / (3.14159265f * 20000.f));
		band = clampf(band * norm, -4.f, 4.f);
		float p = clampf(c.partials[s], 0.f, 1.f);
		float dev = p * p * (NOISE_DEV_REL * f0 + NOISE_DEV_HZ);
		noiseOffset = band * dev;
		noiseAm = 1.f + 0.5f * p * band;
	}

	// FM index: lightly smoothed so index changes do not zipper.
	sd.fmIndex += (fmDepth - sd.fmIndex) * (1.f - std::exp(-dt / 0.004f));
	const float fmCycles = sd.fmIndex * FM_CYCLES * fmMod;
	const float devFm = std::fabs(sd.fmIndex) * FM_CYCLES * kTwoPi * fmHz;

	double incOdd = (double) (f0 + noiseOffset) * dt;
	double incEven = (double) (fEven + noiseOffset * (fEven / std::max(f0, 1e-3f))) * dt;
	double newOdd = sd.phaseOdd + incOdd;
	double newEven = sd.phaseEven + incEven;
	// Wrap detection for the other side's sync (fraction of a sample since the wrap).
	sd.wrapOdd = newOdd >= 1.0;
	sd.wrapEven = newEven >= 1.0;
	sd.wrapFracOdd = sd.wrapOdd && incOdd > 0.0 ? (float) ((newOdd - 1.0) / incOdd) : 0.f;
	sd.wrapFracEven = sd.wrapEven && incEven > 0.0 ? (float) ((newEven - 1.0) / incEven) : 0.f;
	newOdd = wrap01(newOdd);
	newEven = wrap01(newEven);
	// Hard sync (side B): restart at the sub-sample position of A's wrap.
	double syncedOdd = syncOdd ? wrap01((double) clampf(syncFracOdd, 0.f, 1.f) * incOdd) : newOdd;
	double syncedEven = syncEven ? wrap01((double) clampf(syncFracEven, 0.f, 1.f) * incEven) : newEven;

	float oddV = 0.f, evenV = 0.f;
	float pairV[2] = {0.f, 0.f}; // Chaos: the pairs without their modulators
	// Sync discontinuities: jumps in value, slope (per sample) and curvature.
	float oddJ[3] = {0.f, 0.f, 0.f}, evenJ[3] = {0.f, 0.f, 0.f};
	if (md == SPECTRAL_CHAOS) {
		sd.phaseOdd = syncedOdd;
		sd.phaseEven = syncedEven;
		float ratio = 1.f + 15.f * clampf(c.focus[s], 0.f, 1.f) * clampf(c.focus[s], 0.f, 1.f);
		sd.pairOdd = wrap01(sd.pairOdd + (double) (f0 * ratio) * dt);
		sd.pairEven = wrap01(sd.pairEven + (double) (fEven * ratio) * dt);
		float p = clampf(c.partials[s], 0.f, 1.f);
		float s1 = std::sin(kTwoPi * (float) sd.pairOdd);
		float s2 = std::sin(kTwoPi * (float) sd.pairEven);
		float fb = clampf(c.slide[s], 0.f, 1.f);
		float self1 = 0.f, self2 = 0.f;
		if (wild.smooth > 0.f || sd.bendNow[0] != 0.f || sd.bendNow[1] != 0.f) {
			// Wild: the two pairs argue over pitch. At uneven moments one of them
			// jumps to another interval, chosen by where both waveforms are.
			const float depth = wild.smooth * std::max(fb, WILD_CHAOS_SLIDE);
			sd.wildDwell -= dt;
			if (wild.now > 0.f && sd.wildDwell <= 0.f) {
				float x = sd.fold.next(29.f * (sd.heardOdd + 0.7f * sd.heardEven) + 7.f * sd.chaosA);
				float y = WildFold::frac(13.7f * x);
				sd.bendTo[y < 0.5f ? 0 : 1] = depth * kWildChaos[(int) (x * 8.f) & 7] / 12.f;
				sd.wildDwell = 0.05f + 0.6f * y * y;
			}
			else if (wild.home()) {
				sd.bendTo[0] = sd.bendTo[1] = 0.f;
			}
			for (int k = 0; k < 2; ++k) {
				sd.bendNow[k] += (sd.bendTo[k] - sd.bendNow[k]) * std::min(1.f, dt / WILD_GLIDE_SECONDS);
				if (std::fabs(sd.bendTo[k] - sd.bendNow[k]) < 1e-6f)
					sd.bendNow[k] = sd.bendTo[k];
			}
			const double upOdd = (std::exp2((double) sd.bendNow[0]) - 1.0) * dt;
			const double upEven = (std::exp2((double) sd.bendNow[1]) - 1.0) * dt;
			sd.phaseOdd = wrap01(sd.phaseOdd + upOdd * f0);
			sd.phaseEven = wrap01(sd.phaseEven + upEven * fEven);
			// Each modulator follows the other pair, so a jump is also a new timbre.
			sd.pairOdd = wrap01(sd.pairOdd + upEven * f0 * ratio);
			sd.pairEven = wrap01(sd.pairEven + upOdd * fEven * ratio);
			s1 = std::sin(kTwoPi * (float) sd.pairOdd);
			s2 = std::sin(kTwoPi * (float) sd.pairEven);
			self1 = depth * p * 0.25f * sd.heardEven;
			self2 = depth * p * 0.25f * sd.heardOdd;
		}
		float m1 = std::sin(kTwoPi * ((float) sd.phaseOdd + fmCycles + p * 0.5f * s1 + self1));
		float m2 = std::sin(kTwoPi * ((float) sd.phaseEven + fmCycles + p * 0.5f * s2 + self2));
		float c1 = std::tanh(sd.chaosA + fb * (m2 + 0.5f * sd.chaosC));
		float c2 = std::tanh(sd.chaosB + fb * (m1 + 0.5f * sd.chaosD));
		float c3 = std::tanh(sd.chaosC + fb * (s1 + 0.4f * c1));
		float c4 = std::tanh(sd.chaosD + fb * (s2 + 0.4f * c2));
		const float leak = std::exp(-CHAOS_LEAK_PER_S * dt);
		pairV[0] = m1;
		pairV[1] = m2;
		sd.chaosA = leak * c1;
		sd.chaosB = leak * c2;
		sd.chaosC = leak * c3;
		sd.chaosD = leak * c4;
		oddV = 0.75f * (m1 + 0.5f * s1 + 0.35f * c1);
		evenV = 0.75f * (m2 + 0.5f * s2 + 0.35f * c2);
	}
	else if (md == SPECTRAL_NOISE) {
		auto sine = [&](double ph, float inc, float out[3]) {
			float th = kTwoPi * ((float) ph + fmCycles);
			float w = kTwoPi * inc;
			out[0] = noiseAm * std::sin(th);
			out[1] = noiseAm * w * std::cos(th);
			out[2] = -noiseAm * w * w * std::sin(th);
		};
		float nO[3], nE[3];
		sine(syncedOdd, (float) incOdd, nO);
		sine(syncedEven, (float) incEven, nE);
		oddV = nO[0];
		evenV = nE[0];
		// Jumps are measured at the instant of the reset.
		if (syncOdd) {
			float a[3], b[3];
			sine(0.0, (float) incOdd, a);
			sine(wrap01(newOdd - (double) syncFracOdd * incOdd), (float) incOdd, b);
			for (int k = 0; k < 3; ++k)
				oddJ[k] = a[k] - b[k];
		}
		if (syncEven) {
			float a[3], b[3];
			sine(0.0, (float) incEven, a);
			sine(wrap01(newEven - (double) syncFracEven * incEven), (float) incEven, b);
			for (int k = 0; k < 3; ++k)
				evenJ[k] = a[k] - b[k];
		}
		sd.phaseOdd = syncedOdd;
		sd.phaseEven = syncedEven;
	}
	else {
		const float devEven = devFm * (fEven / std::max(f0, 1e-3f));
		oddV = BANK_GAIN * bankSum(sd, syncedOdd, 1, f0, fmCycles, devFm, fmHz);
		evenV = BANK_GAIN * bankSum(sd, syncedEven, 2, fEven, fmCycles, devEven, fmHz);
		// Jumps are measured at the instant of the reset: the new phase is 0
		// there, the old waveform would have been d samples earlier on.
		auto jumps = [&](double oldPh, int parity, float fBank, float dev, float inc, float J[3]) {
			J[0] = BANK_GAIN * (bankSum(sd, 0.0, parity, fBank, fmCycles, dev, fmHz) -
				bankSum(sd, oldPh, parity, fBank, fmCycles, dev, fmHz));
			J[1] = BANK_GAIN * inc * (bankDerivative(sd, 0.0, parity, fBank, fmCycles, dev, fmHz, 1) -
				bankDerivative(sd, oldPh, parity, fBank, fmCycles, dev, fmHz, 1));
			J[2] = BANK_GAIN * inc * inc * (bankDerivative(sd, 0.0, parity, fBank, fmCycles, dev, fmHz, 2) -
				bankDerivative(sd, oldPh, parity, fBank, fmCycles, dev, fmHz, 2));
		};
		if (syncOdd)
			jumps(wrap01(newOdd - (double) syncFracOdd * incOdd), 1, f0, devFm, (float) incOdd, oddJ);
		if (syncEven)
			jumps(wrap01(newEven - (double) syncFracEven * incEven), 2, fEven, devEven, (float) incEven, evenJ);
		sd.phaseOdd = syncedOdd;
		sd.phaseEven = syncedEven;
	}

	const float memory = std::min(1.f, kTwoPi * 1500.f * dt);
	sd.heardOdd += ((md == SPECTRAL_CHAOS ? pairV[0] : oddV) - sd.heardOdd) * memory;
	sd.heardEven += ((md == SPECTRAL_CHAOS ? pairV[1] : evenV) - sd.heardEven) * memory;

	// ---- Odd/Even pass through the sync corrector (a fixed latency of
	// SyncCorrector::LATENCY samples on every output, so both sides and the
	// Sine/Sub outputs stay aligned).
	if (syncOdd)
		sd.corrOdd.add(clampf(syncFracOdd, 0.f, 0.999999f), oddJ[0], oddJ[1], oddJ[2]);
	if (syncEven)
		sd.corrEven.add(clampf(syncFracEven, 0.f, 0.999999f), evenJ[0], evenJ[1], evenJ[2]);
	oddV = sd.corrOdd.push(oddV);
	evenV = sd.corrEven.push(evenV);

	out.odd[s] = softClip(oddV) * sd.modeFade;
	out.even[s] = softClip(evenV) * sd.modeFade;
	out.sine[s] = sd.delaySine.push(std::sin(kTwoPi * (float) sd.corePhase), SyncCorrector::LATENCY);

	// ---- Sub oscillator: A a saw, B a saturated sine, one octave down.
	float subAudio;
	const float subInc = 0.5f * f0 * dt;
	if (s == 0) {
		float t = (float) sd.subPhase;
		float naive = 2.f * t - 1.f;
		float blep = 0.f;
		if (subInc > 0.f) {
			if (t < subInc) {
				float u = t / subInc;
				blep = u + u - u * u - 1.f;
			}
			else if (t > 1.f - subInc) {
				float u = (t - 1.f) / subInc;
				blep = u * u + u + u + 1.f;
			}
		}
		subAudio = naive - blep;
	}
	else {
		subAudio = std::tanh(2.f * std::sin(kTwoPi * (float) sd.subPhase)) / std::tanh(2.f);
	}

	// ---- Envelope follower of the In signal (Live mode).
	{
		float absIn = std::fabs(input);
		float atk = 1.f - std::exp(-dt / 0.001f);
		float rel = 1.f - std::exp(-dt / 0.12f);
		sd.ef += (absIn - sd.ef) * (absIn > sd.ef ? atk : rel);
		if (!std::isfinite(sd.ef))
			sd.ef = 0.f;
	}

	float cv = updateCV(s, dt);
	bool isCv = false;
	float subVal = 0.f;
	float subScale = 5.f;
	const int sm = subMode[s];
	if (sm == SPECTRAL_SUB_AUTO) {
		if (md == SPECTRAL_LIVE && !liveSub[s]) {
			subVal = std::min(sd.ef, 1.f);
			isCv = true;
			subScale = EF_SCALE;
		}
		else {
			subVal = subAudio;
		}
	}
	else if (sm == SPECTRAL_SUB_OSC) {
		subVal = subAudio;
	}
	else {
		subVal = cv;
		isCv = true;
		subScale = kCvScale;
	}
	out.sub[s] = sd.delaySub.push(subVal, SyncCorrector::LATENCY);
	out.subIsCv[s] = isCv;
	out.subScale[s] = subScale;

	// ---- Array capture (Live mode).
	if (sd.recording && !sd.finalizePending) {
		if (sd.recordClocked) {
			if (sd.recordTick) {
				captureSpectrum(s, c.partials[s]);
				sd.recordTick = false;
			}
		}
		else {
			sd.recordTimer += dt;
			while (sd.recordTimer >= kCaptureSeconds && sd.recordCount < SPECTRAL_MAX_SPECTRA) {
				captureSpectrum(s, c.partials[s]);
				sd.recordTimer -= kCaptureSeconds;
			}
		}
		if (sd.recordCount >= SPECTRAL_MAX_SPECTRA)
			finalizeRecording(s);
	}

	// ---- Recover from any non-finite state instead of latching.
	double chk = sd.phaseOdd + sd.phaseEven + sd.corePhase + sd.subPhase + sd.pairOdd + sd.pairEven +
		sd.chaosA + sd.chaosB + sd.chaosC + sd.chaosD + sd.noiseLp + sd.noiseHp + sd.heardOdd + sd.heardEven;
	if (!std::isfinite(chk) || !std::isfinite(out.odd[s]) || !std::isfinite(out.even[s])) {
		sd.phaseOdd = sd.phaseEven = sd.corePhase = sd.subPhase = sd.pairOdd = sd.pairEven = 0.0;
		sd.chaosA = sd.chaosB = sd.chaosC = sd.chaosD = 0.f;
		sd.noiseLp = sd.noiseHp = 0.f;
		sd.heardOdd = sd.heardEven = 0.f;
		sd.corrOdd.reset();
		sd.corrEven.reset();
		sd.delaySine.reset();
		sd.delaySub.reset();
		for (int n = 0; n < N; ++n) {
			if (!std::isfinite(sd.spec[n]) || !std::isfinite(sd.env[n])) {
				sd.spec[n] = sd.specTarget[n] = sd.specStep[n] = sd.env[n] = 0.f;
				sd.hetRe1[n] = sd.hetIm1[n] = sd.hetRe2[n] = sd.hetIm2[n] = 0.f;
				sd.hetRe3[n] = sd.hetIm3[n] = sd.hetRe4[n] = sd.hetIm4[n] = 0.f;
			}
		}
		out.odd[s] = out.even[s] = 0.f;
	}
}

void SpectralEngine::process(const SpectralControls& cIn, SpectralOutputs& out) {
	if (!prepared)
		prepare(sampleRate);
	const float dt = 1.f / sampleRate;
	++sampleCounter;

	// Sanitise every control so a NaN can never reach an index or a phase.
	SpectralControls c = cIn;
	for (int s = 0; s < 2; ++s) {
		c.freq[s] = clampf(c.freq[s], 0.f, 1.f);
		c.fine[s] = clampf(c.fine[s], -1.f, 1.f);
		c.voct[s] = clampf(spectralFinite(c.voct[s]), -10.f, 10.f);
		c.slide[s] = clampf(c.slide[s], 0.f, 1.f);
		c.partials[s] = clampf(c.partials[s], 0.f, 1.f);
		c.focus[s] = clampf(c.focus[s], 0.f, 1.f);
		c.inLevel[s] = clampf(c.inLevel[s], 0.f, 1.f);
		c.inCv[s] = clampf(spectralFinite(c.inCv[s]), -10.f, 10.f);
		c.audioIn[s] = clampf(spectralFinite(c.audioIn[s]), -4.f, 4.f);
	}
	c.fmA = clampf(c.fmA, 0.f, 1.f);
	c.fmB = clampf(c.fmB, 0.f, 1.f);

	for (int s = 0; s < 2; ++s) {
		Side& sd = sides[s];
		if (deleteRequest[s] >= 0) {
			int slot = deleteRequest[s];
			deleteRequest[s] = -1;
			deleteArray(s, slot);
		}
		if (pendingTapPeriod[s] > 0.f) {
			sd.cvRateHz = clampf(1.f / pendingTapPeriod[s], 0.125f, 1000.f);
			pendingTapPeriod[s] = 0.f;
		}
		if (pendingClock[s]) {
			pendingClock[s] = false;
			sd.wildClock = true;
			if (pendingExternal[s])
				sd.lastClock = sampleCounter;
			pendingExternal[s] = false;
			if (subMode[s] >= SPECTRAL_SUB_STEPPED) {
				// CV modes: the clock sets the rate and restarts the cycle.
				if (sd.cvLastEdge >= 0) {
					double period = (double) (sampleCounter - sd.cvLastEdge) / (double) sampleRate;
					if (period > 0.0005)
						sd.cvRateHz = clampf((float) (1.0 / period), 0.125f, 1000.f);
				}
				sd.cvLastEdge = sampleCounter;
				sd.cvPhase = 0.0;
				sd.randStep = rand01(s);
				sd.randTarget = rand01(s);
			}
			else if (mode[s] == SPECTRAL_ARRAY) {
				// Sub modes: each clock steps the array by one spectrum.
				const SpectralArrayData* a = bank.get(s, arraySlot[s]);
				int count = a && a->count > 0 ? a->count : 1;
				sd.clockSteps = (sd.clockSteps + 1) % count;
			}
			if (sd.recording && sd.recordClocked)
				sd.recordTick = true;
		}
	}

	float fA = spectralNoteToHz(c.freq[0], c.fine[0], c.voct[0]);
	if (lowFreq[0] && mode[0] != SPECTRAL_LIVE)
		fA *= 1.f / LF_DIVISOR;
	float fB;
	if (followMode != SPECTRAL_FOLLOW_OFF) {
		// Follow: B's Frequency knob (zero at noon, +-4 octaves) and 1V/oct
		// offset A's pitch.
		float offset = (c.freq[1] - 0.5f) * 8.f + c.fine[1] + c.voct[1];
		fB = fA * std::exp2(offset);
	}
	else {
		fB = spectralNoteToHz(c.freq[1], c.fine[1], c.voct[1]);
		if (lowFreq[1] && mode[1] != SPECTRAL_LIVE)
			fB *= 1.f / LF_DIVISOR;
	}
	fA = clampf(fA, 0.01f, 0.45f * sampleRate);
	fB = clampf(fB, 0.01f, 0.45f * sampleRate);

	wild.process(c.wild, dt);
	wildSide(0, fA, c);
	wildSide(1, fB, c);

	// FM bus: each side's banks are modulated by the other side's core.
	float modForA = std::sin(kTwoPi * (float) sides[1].corePhase);
	float modForB = std::sin(kTwoPi * (float) sides[0].corePhase);

	processSide(0, fA, c, c.fmA, fB, modForA, false, 0.f, false, 0.f, out);
	bool sync = followMode == SPECTRAL_FOLLOW_SYNC;
	processSide(1, fB, c, c.fmB, fA, modForB, sync && sides[0].wrapOdd, sides[0].wrapFracOdd,
		sync && sides[0].wrapEven, sides[0].wrapFracEven, out);

	if ((sampleCounter & 31) == 0)
		updateStatus(c, out);
	bank.epoch.fetch_add(1, std::memory_order_release);
	(void) dt;
}

void SpectralEngine::updateStatus(const SpectralControls& c, const SpectralOutputs& out) {
	for (int s = 0; s < 2; ++s) {
		const SpectralArrayData* a = bank.get(s, arraySlot[s]);
		status.mode[s] = mode[s];
		status.subMode[s] = subMode[s];
		status.arraySlot[s] = arraySlot[s];
		status.lowFreq[s] = lowFreq[s];
		status.fineScan[s] = fineScan[s];
		status.freqHz[s] = sides[s].f0;
		status.slideValue[s] = c.slide[s];
		status.focusValue[s] = c.focus[s];
		status.partialsValue[s] = c.partials[s];
		status.fmIndex[s] = s == 0 ? c.fmA : c.fmB;
		status.arrayPos[s] = sides[s].arrayPos;
		status.arrayCount[s] = a ? a->count : 0;
		status.arrayUser[s] = a && a->user;
		status.recording[s] = sides[s].recording;
		status.recordProgress[s] = (float) sides[s].recordCount / (float) SPECTRAL_MAX_SPECTRA;
		status.subIsCv[s] = out.subIsCv[s];
		status.subLevel[s] = out.subIsCv[s] ? out.sub[s] : std::fabs(out.sub[s]);
		for (int b = 0; b < SPECTRAL_DISPLAY_BINS; ++b) {
			int n0 = b * 2;
			int n1 = std::min(n0 + 1, N - 1);
			status.spectrum[s][b] = std::max(sides[s].spec[n0] * sides[s].pg[n0], sides[s].spec[n1] * sides[s].pg[n1]);
		}
	}
	status.followMode = followMode;
	status.tuning = tuningFor(sides[0].f0, sides[1].f0);
}

} // namespace tapefield
