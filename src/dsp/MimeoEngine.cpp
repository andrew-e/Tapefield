#include "MimeoEngine.hpp"

#include <algorithm>
#include <complex>

namespace tapefield {

namespace {
constexpr float PI = 3.14159265358979323846f;

// Zone edges are powers of two at a 50,176 Hz reference rate (2^k / 50176 s).
constexpr float kZoneRef = 50176.f;
const int ZONE_LO_POW[8] = {6, 10, 12, 13, 14, 15, 16, 17};
const int ZONE_HI_POW[8] = {10, 12, 14, 15, 16, 17, 18, 21};

// Tempo divisions: index 0 = twice the clock period, 6 = 1/1, 12 = half.
const float TEMPO_DIV[13] = {
	2.f, 1.75f, 1.6666667f, 1.5f, 1.3333333f, 1.25f, 1.f,
	0.8f, 0.75f, 0.6666667f, 0.6f, 0.5714286f, 0.5f
};

// Wild.
constexpr float kWildMinSeconds = 0.02f;    // shorter repeats are heard as a pitch and left alone
constexpr float kWildChance = 0.75f;        // chance per repeat of picking a new multiple at full Wild
constexpr float kWildReturn = 0.75f;        // chance per repeat of hearing right again, times 1 - Wild
constexpr float kWildMemorySeconds = 0.02f;
const double MISHEAR[8] = {1.0, 0.5, 1.5, 2.0 / 3.0, 1.0, 0.75, 1.25, 0.25};

// Color breakpoints (knob position -> character). Starting points to fit
// against impulse responses; see dev/calibration.md.
constexpr int kColorPoints = 6;
const float C_POS[kColorPoints] = {0.f, 0.2f, 0.45f, 0.65f, 0.8f, 1.f};
const float C_LP[kColorPoints] = {700.f, 2800.f, 3500.f, 7000.f, 11000.f, 8000.f};
const float C_LPQ[kColorPoints] = {0.7f, 0.7f, 1.25f, 0.8f, 0.707f, 0.707f};
const float C_4P[kColorPoints] = {1.f, 1.f, 0.f, 0.f, 0.f, 0.f};
const float C_HP[kColorPoints] = {150.f, 80.f, 300.f, 45.f, 5.f, 450.f};
const float C_BELLHZ[kColorPoints] = {1200.f, 1200.f, 1200.f, 100.f, 100.f, 100.f};
const float C_BELLDB[kColorPoints] = {0.f, 0.f, 2.5f, 1.5f, 0.f, 0.f};
const float C_SHELFDB[kColorPoints] = {0.f, 0.f, 0.f, 0.f, 0.f, 5.f};
const float C_PREGAIN[kColorPoints] = {1.5f, 1.2f, 2.f, 1.3f, 1.f, 1.f};
const float C_DRIVE[kColorPoints] = {1.f, 1.f, 1.f, 1.f, 0.f, 0.f};
const float C_LEVEL[kColorPoints] = {0.6f, 0.8f, 0.9f, 0.95f, 1.f, 1.f};
const float C_CRUSH[kColorPoints] = {0.f, 0.f, 0.f, 0.f, 0.f, 1.f};
const float C_WOW[kColorPoints] = {0.003f, 0.0015f, 0.0008f, 0.001f, 0.f, 0.f};
constexpr float kColorNeutral = 0.8f;
constexpr float kShelfHz = 5000.f;
constexpr float kBellQ = 0.9f;

const int HALO_LEN[2][4] = {{113, 337, 509, 761}, {127, 353, 541, 797}};

inline float coeff(float seconds, float sr) {
	if (seconds <= 0.f)
		return 1.f;
	return 1.f - std::exp(-1.f / (seconds * sr));
}

inline int nextPow2(int n) {
	int p = 1;
	while (p < n)
		p <<= 1;
	return p;
}

float interp(const float* table, float x, bool logInterp) {
	if (x <= C_POS[0])
		return table[0];
	for (int i = 1; i < kColorPoints; ++i) {
		if (x <= C_POS[i]) {
			float t = (x - C_POS[i - 1]) / (C_POS[i] - C_POS[i - 1]);
			if (logInterp)
				return table[i - 1] * std::pow(table[i] / table[i - 1], t);
			return table[i - 1] + (table[i] - table[i - 1]) * t;
		}
	}
	return table[kColorPoints - 1];
}

inline float dbToGain(float db) {
	return std::pow(10.f, db / 20.f);
}

inline float logCosh(float u) {
	float a = std::fabs(u);
	return a + std::log1p(std::exp(-2.f * a)) - 0.6931472f;
}
} // namespace

float MimeoEngine::zoneLo(int z) {
	return std::ldexp(1.f, ZONE_LO_POW[std::max(0, std::min(7, z))]) / kZoneRef;
}

float MimeoEngine::zoneHi(int z) {
	return std::ldexp(1.f, ZONE_HI_POW[std::max(0, std::min(7, z))]) / kZoneRef;
}

float MimeoEngine::tempoDivision(int idx) {
	return TEMPO_DIV[std::max(0, std::min(12, idx))];
}

// ---------------------------------------------------------------- buffers

void MimeoEngine::DelayBuffer::prepare(int capacityPow2) {
	data.assign((size_t) capacityPow2, 0.f);
	mask = capacityPow2 - 1;
}

void MimeoEngine::DelayBuffer::reset() {
	std::fill(data.begin(), data.end(), 0.f);
}

float MimeoEngine::DelayBuffer::read(int w, double delay) const {
	// Hermite read at (w - delay). Requires delay >= 2.
	int di = (int) std::floor(delay);
	float f = (float) (delay - (double) di);
	int i1 = w - di;
	float xm1 = data[(size_t) ((i1 - 2) & mask)];
	float x0 = data[(size_t) ((i1 - 1) & mask)];
	float x1 = data[(size_t) (i1 & mask)];
	float x2 = data[(size_t) ((i1 + 1) & mask)];
	float t = 1.f - f;
	float c1 = 0.5f * (x1 - xm1);
	float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
	float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
	return ((c3 * t + c2) * t + c1) * t + x0;
}

void MimeoEngine::TptSvf::set(float fc, float q, float sr) {
	fc = std::max(1.f, std::min(fc, 0.49f * sr));
	g = std::tan(PI * fc / sr);
	k = 1.f / std::max(0.1f, q);
	a1 = 1.f / (1.f + g * (g + k));
	a2 = g * a1;
	a3 = g * a2;
}

float MimeoEngine::TptSvf::process(float x, float& bp, float& hp) {
	float v3 = x - s2;
	float v1 = a1 * s1 + a2 * v3;
	float v2 = s2 + a2 * s1 + a3 * v3;
	s1 = 2.f * v1 - s1;
	s2 = 2.f * v2 - s2;
	bp = v1;
	hp = x - k * v1 - v2;
	return v2;
}

void MimeoEngine::ColorChannel::reset() {
	lp1.reset();
	lp2.reset();
	hp.reset();
	bell.reset();
	shelf.reset();
	holdSample = 0.f;
	holdPhase = 0.f;
}

float MimeoEngine::ColorChannel::process(float x, const ColorParams& p, float sampleRate) {
	if (p.wet <= 0.f)
		return x;
	float bp, hpOut;
	float y = x;
	// High-pass.
	hp.process(y, bp, hpOut);
	y = hpOut;
	// Low-pass, morphing 2 -> 4 pole.
	float l1 = lp1.process(y, bp, hpOut);
	float l2 = lp2.process(l1, bp, hpOut);
	y = l1 + (l2 - l1) * p.fourPole;
	// Mid bell / head bump.
	if (p.bellGain != 0.f) {
		bell.process(y, bp, hpOut);
		y += (dbToGain(p.bellGain) - 1.f) * bp * bell.k;
	}
	// High shelf (early digital sparkle).
	if (p.shelfGain != 0.f) {
		shelf.process(y, bp, hpOut);
		y += (dbToGain(p.shelfGain) - 1.f) * hpOut;
	}
	// Saturation.
	if (p.drive > 0.f) {
		float pg = std::max(1.f, p.pregain);
		y += (std::tanh(pg * y) / pg - y) * p.drive;
	}
	y *= p.level;
	// Early digital: 12-bit quantise and un-filtered decimation to ~20 kHz.
	if (p.crush > 0.f) {
		holdPhase += 20000.f / sampleRate;
		if (holdPhase >= 1.f) {
			holdPhase -= 1.f;
			holdSample = std::round(y * 2048.f) / 2048.f;
		}
		y += (holdSample - y) * p.crush;
	}
	return x + (y - x) * p.wet;
}

void MimeoEngine::ModAllpass::prepare(int maxSamples) {
	int n = nextPow2(std::max(8, maxSamples + 4));
	data.assign((size_t) n, 0.f);
	mask = n - 1;
	w = 0;
}

void MimeoEngine::ModAllpass::reset() {
	std::fill(data.begin(), data.end(), 0.f);
	w = 0;
}

float MimeoEngine::ModAllpass::process(float x, float delaySamples, float g) {
	float d = std::max(1.f, std::min((float) mask - 2.f, delaySamples));
	int di = (int) d;
	float f = d - (float) di;
	float a = data[(size_t) ((w - di) & mask)];
	float b = data[(size_t) ((w - di - 1) & mask)];
	float vd = a + (b - a) * f;
	float v = x + g * vd;
	float y = vd - g * v;
	data[(size_t) w] = v;
	w = (w + 1) & mask;
	return y;
}

// ---------------------------------------------------------------- engine

void MimeoEngine::prepare(float rate) {
	sampleRate = std::max(1000.f, rate);
	dt = 1.f / sampleRate;
	capacity = nextPow2((int) std::ceil(MAX_SECONDS * sampleRate) + 1024);
	for (int ch = 0; ch < 2; ++ch) {
		buf[ch].prepare(capacity);
		for (int i = 0; i < 4; ++i) {
			float maxLen = HALO_LEN[ch][i] * 1.4f * sampleRate / 48000.f + 0.0003f * sampleRate;
			haloAp[ch][i].prepare((int) std::ceil(maxLen) + 4);
		}
	}
	prepareLoopTrim();
	kKnob30 = coeff(0.03f, sampleRate);
	kCv1 = coeff(0.001f, sampleRate);
	kMicro = coeff(0.0003f, sampleRate);
	kParam = coeff(0.02f, sampleRate);
	kDelay = coeff(0.002f, sampleRate);
	kMix = coeff(0.01f, sampleRate);
	limAttack = coeff(0.001f, sampleRate);
	limRelease = coeff(0.15f, sampleRate);
	prepared = true;
	reset();
}

void MimeoEngine::reset() {
	for (int ch = 0; ch < 2; ++ch) {
		buf[ch].reset();
		colorCh[ch].reset();
		for (int i = 0; i < 4; ++i)
			haloAp[ch][i].reset();
		cur[ch].delay = nxt[ch].delay = 1000.0;
		pendDelay[ch] = 0.0;
		revPhase[ch] = 0.0;
		revSeg[ch] = 1000.0;
		holdPhase[ch] = 0.0;
		holdStartOff[ch] = 0.0;
		holdLen[ch] = 1000.0;
		holdNextStart[ch] = 0.0;
		holdNextLen[ch] = 1000.0;
		holdXPhase[ch] = -1.0;
		adaaPrev[ch] = 0.f;
		ratePhase[ch] = 0.0;
		ratePulse[ch] = 0.f;
		mishear[ch] = 1.0;
		plainDelay[ch] = 0.0;
	}
	misheard = false;
	heard = 0.f;
	writeIdx = 0;
	xf = 1.f;
	fading = pending = false;
	firstRun = true;
	skewPrev = false;
	skewBase = 0.5f;
	skewOffset = 0.f;
	skewOffL = skewOffR = 0.f;
	tempoState = tempoActive = tempoRunning = false;
	tempoPeriod = tempoTimer = 0.0;
	tempoEdges = 0;
	tempoLockIndex = -1;
	lastTempoTarget = 0.0;
	flipPrev = holdPrev = false;
	flipMix = holdMix = 0.f;
	tprCount = 0;
	limEnv = 0.f;
	lfoPhase = wowPhase = 0.f;
	controlCounter = 0;
	zone = 3;
	rateIndex = 6;
	baseZone = -1;
	lastColor = -1.f;
	status = MimeoStatus();
}

float MimeoEngine::noise() {
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return ((float) (rng & 0x00ffffffu) / 8388607.5f - 1.f) * 1.7320508f;
}

float MimeoEngine::repeatsGain(float r) const {
	if (r < 0.001f)
		return 0.f;
	if (r <= 0.70f)
		return 0.985f * std::pow(r / 0.70f, 1.3f);
	return 0.985f + (r - 0.70f) / 0.30f * 0.45f;
}

void MimeoEngine::readColorTables(float color, ColorParams& p) {
	p.lpHz = interp(C_LP, color, true);
	p.lpQ = interp(C_LPQ, color, false);
	p.fourPole = interp(C_4P, color, false);
	p.hpHz = interp(C_HP, color, true);
	p.bellHz = interp(C_BELLHZ, color, true);
	p.bellGain = interp(C_BELLDB, color, false);
	p.shelfGain = interp(C_SHELFDB, color, false);
	p.pregain = interp(C_PREGAIN, color, false);
	p.drive = interp(C_DRIVE, color, false);
	p.level = interp(C_LEVEL, color, false);
	p.crush = interp(C_CRUSH, color, false);
	p.wow = interp(C_WOW, color, false);
	// Exactly transparent at the neutral point, blending in over +-0.04.
	p.wet = std::min(1.f, std::fabs(color - kColorNeutral) / 0.04f);
}

// The most the Color filter raises any frequency, for small signals. Follows
// ColorChannel::process(); the saturation there has unity gain at low level.
float MimeoEngine::colorPeak(float color) const {
	typedef std::complex<float> cf;
	ColorParams p;
	readColorTables(color, p);
	const int POINTS = 160;
	const float top = std::min(20000.f, 0.45f * sampleRate);
	float peak = 0.f;
	for (int i = 0; i < POINTS; ++i) {
		const float f = 30.f * std::pow(top / 30.f, (float) i / (POINTS - 1));
		const float w = std::tan(PI * f / sampleRate);
		auto svf = [&](float fc, float q, cf& bp, cf& hp) {
			const float g = std::tan(PI * std::min(fc, 0.49f * sampleRate) / sampleRate);
			const cf s(0.f, w / g);
			const cf lp = 1.f / (1.f + s / q + s * s);
			bp = s * lp;
			hp = s * s * lp;
			return lp;
		};
		cf bp, hpOut, y, shelfHp;
		svf(p.hpHz, 0.707f, bp, y);
		const cf l1 = svf(p.lpHz, p.lpQ, bp, hpOut);
		const cf l2 = l1 * svf(p.lpHz, 0.707f, bp, hpOut);
		y *= l1 + (l2 - l1) * p.fourPole;
		svf(p.bellHz, kBellQ, bp, hpOut);
		y *= 1.f + (dbToGain(p.bellGain) - 1.f) * bp / kBellQ;
		svf(kShelfHz, 0.707f, bp, shelfHp);
		y *= 1.f + (dbToGain(p.shelfGain) - 1.f) * shelfHp;
		y *= p.level;
		peak = std::max(peak, std::abs(1.f + (y - 1.f) * p.wet));
	}
	return peak;
}

void MimeoEngine::prepareLoopTrim() {
	for (int i = 0; i <= TRIM_STEPS; ++i)
		loopTrim[i] = 1.f / std::max(1.f, colorPeak((float) i / TRIM_STEPS));
}

void MimeoEngine::computeColor(float color) {
	color = clamp01(color);
	ColorParams& p = colorParams;
	readColorTables(color, p);
	const float at = color * TRIM_STEPS;
	const int step = std::min(TRIM_STEPS - 1, (int) at);
	p.loopTrim = loopTrim[step] + (loopTrim[step + 1] - loopTrim[step]) * (at - step);
	for (int ch = 0; ch < 2; ++ch) {
		ColorChannel& cc = colorCh[ch];
		cc.hp.set(p.hpHz, 0.707f, sampleRate);
		cc.lp1.set(p.lpHz, p.lpQ, sampleRate);
		cc.lp2.set(p.lpHz, 0.707f, sampleRate);
		cc.bell.set(p.bellHz, kBellQ, sampleRate);
		cc.shelf.set(kShelfHz, 0.707f, sampleRate);
	}
}

double MimeoEngine::freeDelay(float r) const {
	// Clockwise = shorter delay (higher repeat rate), matching the tempo map.
	float lo = zoneLo(zone);
	float hi = zoneHi(zone);
	return (double) lo * std::pow((double) hi / lo, (double) (1.f - clamp01(r)));
}

void MimeoEngine::requestJump(const double target[2]) {
	if (!fading) {
		nxt[0].delay = target[0];
		nxt[1].delay = target[1];
		xf = 0.f;
		fading = true;
	}
	else {
		pendDelay[0] = target[0];
		pendDelay[1] = target[1];
		pending = true;
	}
}

void MimeoEngine::listenAgain(int ch, bool holding) {
	// Below 20 ms the repeats are a pitch; Hold keeps what it holds.
	if (wild.now <= 0.f || holding || std::fabs(heard) < 1e-4f || plainDelay[ch] < kWildMinSeconds * sampleRate)
		return;
	float x = fold.next(53.f * heard);
	float chance = kWildChance * wild.now;
	double m = mishear[ch];
	if (x < chance)
		m = MISHEAR[(int) (x / chance * 8.f) & 7];
	else if (WildFold::frac(11.3f * x) < kWildReturn * (1.f - wild.now))
		m = 1.0; // the lower Wild is, the sooner it hears right again
	if (m != mishear[ch]) {
		mishear[ch] = m;
		misheard = true;
	}
}

void MimeoEngine::process(const MimeoControls& c, const MimeoOutputs&, MimeoOutputs& out) {
	if (!prepared)
		prepare(sampleRate);

	// ---- Controls. CV inputs span 0..5 V (Mix 0..8 V).
	const float cvScale = 1.f / 5.f;
	float mix = c.mixCvConnected ? clamp01(c.mixCv / 8.f * c.mixAtten) : clamp01(c.mix);
	float repeats = clamp01(c.repeats + (c.repeatsCvConnected ? c.repeatsCv * cvScale : 0.f));
	float halo = clamp01(c.halo + (c.haloCvConnected ? c.haloCv * cvScale : 0.f));
	float zoneCtl = clamp01(c.zone + (c.zoneCvConnected ? c.zoneCv * cvScale * c.zoneAtten : 0.f));
	float color = clamp01(c.color + (c.colorCvConnected ? c.colorCv * cvScale * c.colorAtten : 0.f));
	float rateCvTarget = c.rateCvConnected ? c.rateCv * cvScale * c.rateAtten : 0.f;

	// Rate knob: second-order slew for tape-like inertia. Rate CV: fast.
	rateKnob1 += (c.rate - rateKnob1) * kKnob30;
	rateKnob2 += (rateKnob1 - rateKnob2) * kKnob30;
	rateCvSmooth += (rateCvTarget - rateCvSmooth) * kCv1;
	float rateNorm = clamp01(rateKnob2 + rateCvSmooth);

	repeatsSmooth += (repeats - repeatsSmooth) * kParam;
	haloSmooth += (halo - haloSmooth) * kParam;
	colorSmooth += (color - colorSmooth) * kParam;
	mixSmooth += (mix - mixSmooth) * kMix;
	float micro = std::max(-3.f, std::min(3.f, c.microRate));
	microSmooth += (micro - microSmooth) * kMicro;

	bool controlTick = controlCounter <= 0;
	if (controlTick) {
		controlCounter = 16;
		if (std::fabs(colorSmooth - lastColor) > 1e-5f) {
			computeColor(colorSmooth);
			lastColor = colorSmooth;
		}
		inputGainLin = std::pow(10.f, c.inputGainDb / 20.f);
		feedbackGain = repeatsGain(repeatsSmooth);
	}
	controlCounter--;

	// ---- Zone quantiser: equal travel per zone, hysteresis of 0.15 zone.
	bool jump = false;
	{
		float zf = zoneCtl * 8.f;
		if (zf < (float) zone - 0.15f || zf > (float) zone + 1.15f) {
			int nz = std::max(0, std::min(7, (int) std::floor(zf * 0.99999f)));
			if (nz != zone) {
				zone = nz;
				jump = true;
			}
		}
	}

	// ---- Tempo clock: Schmitt 1.0 / 2.5 V, 20 ms .. 4.1 s periods.
	bool tempoEdge = false;
	if (c.tempoConnected) {
		if (!tempoState && c.tempo >= 2.5f) {
			tempoState = true;
			tempoEdge = true;
		}
		else if (tempoState && c.tempo <= 1.f) {
			tempoState = false;
		}
	}
	else {
		tempoState = false;
	}
	bool wasActive = tempoActive;
	if (tempoEdge) {
		if (tempoEdges > 0 && tempoTimer >= 0.02 && tempoTimer <= 4.1) {
			double change = tempoPeriod > 0.0 ? std::fabs(tempoTimer - tempoPeriod) / tempoPeriod : 1.0;
			if (change > 0.02)
				jump = jump || tempoActive;
			tempoPeriod = tempoTimer;
			tempoActive = true;
			tempoRunning = true;
			tempoLockIndex = -1;
		}
		tempoEdges = std::min(tempoEdges + 1, 2);
		tempoTimer = 0.0;
	}
	else {
		tempoTimer += dt;
		if (tempoTimer > 4.1 || !c.tempoConnected) {
			tempoRunning = false;
			if (tempoTimer > 4.1)
				tempoEdges = 0;
		}
	}

	// Tempo division index (1/1 at ~12:30) with hysteresis.
	{
		float fIdx = rateNorm < 0.55f ? 6.f * rateNorm / 0.55f : 6.f + 6.f * (rateNorm - 0.55f) / 0.45f;
		if (std::fabs(fIdx - (float) rateIndex) > 0.6f) {
			int ni = std::max(0, std::min(12, (int) std::lround(fIdx)));
			if (ni != rateIndex) {
				rateIndex = ni;
				if (tempoActive)
					jump = true;
			}
		}
	}
	// Stays locked after the clock stops, until Rate moves a step.
	if (tempoActive && !tempoRunning) {
		if (tempoLockIndex < 0)
			tempoLockIndex = rateIndex;
		else if (rateIndex != tempoLockIndex) {
			tempoActive = false;
			tempoLockIndex = -1;
		}
	}
	if (tempoActive != wasActive)
		jump = true;

	// ---- Skew: Rate moves L and R apart from the point where Skew engaged.
	// Engaging resets L and R to the current Rate; while engaged Rate moves
	// them apart; disengaging keeps the separation.
	if (c.skewOn && !skewPrev) {
		skewBase = rateNorm;
		skewOffset = 0.f;
	}
	if (!c.skewOn && skewPrev) {
		skewOffL = (skewBase + skewOffset) - rateNorm;
		skewOffR = (skewBase - skewOffset) - rateNorm;
	}
	skewPrev = c.skewOn;
	if (c.skewOn)
		skewOffset = rateNorm - skewBase;
	float rCh[2];
	if (c.skewOn) {
		rCh[0] = clamp01(skewBase + skewOffset);
		rCh[1] = clamp01(skewBase - skewOffset);
	}
	else {
		rCh[0] = clamp01(rateNorm + skewOffL);
		rCh[1] = clamp01(rateNorm + skewOffR);
	}

	// ---- Delay targets.
	float wow = 1.f;
	if (colorParams.wow > 0.f) {
		wowPhase += 0.7f * dt;
		if (wowPhase >= 1.f)
			wowPhase -= 1.f;
		wow += colorParams.wow * std::sin(2.f * PI * wowPhase);
	}
	wild.process(c.wild, dt);
	if (misheard) {
		jump = true;
		misheard = false;
	}
	for (int ch = 0; ch < 2; ++ch) {
		if (mishear[ch] != 1.0 && (wild.home() || (plainDelay[ch] > 0.0 && plainDelay[ch] < kWildMinSeconds * sampleRate))) {
			mishear[ch] = 1.0;
			jump = true;
		}
	}
	bool expZone = zone == 0 || (zone == 1 && zone1Exponential);
	int skewSteps = (int) std::lround((c.skewOn ? skewOffset : 0.5f * (skewOffL - skewOffR)) * 12.f);
	double target[2];
	if (controlTick || zone != baseZone) {
		baseDelay[0] = freeDelay(rCh[0]);
		baseDelay[1] = freeDelay(rCh[1]);
		baseZone = zone;
	}
	for (int ch = 0; ch < 2; ++ch) {
		double d;
		if (tempoActive && tempoPeriod > 0.0) {
			int idx = rateIndex + (ch == 0 ? skewSteps : -skewSteps);
			// The zone picks the octave of the 1/1 period (zone centre), and
			// the 13 divisions keep their ratios around it, so x2 and /2 land
			// on the zone edges.
			double lo = zoneLo(zone), hi = zoneHi(zone);
			double k = std::round(std::log2(std::sqrt(lo * hi) / tempoPeriod));
			double T = tempoPeriod * std::exp2(k) * tempoDivision(idx);
			d = std::max(lo * 0.5, std::min(hi * 2.0, T));
		}
		else {
			d = baseDelay[ch];
		}
		float v = microSmooth;
		if (expZone) {
			if (v != 0.f)
				d *= std::exp2(-v);
		}
		else {
			if (c.skewOn && ch == 1)
				v = -v;
			d *= std::max(0.05f, 1.f - 0.033f * v);
		}
		d *= wow;
		plainDelay[ch] = d * sampleRate;
		d *= mishear[ch];
		target[ch] = std::max(3.0, std::min((double) capacity - 16.0, d * sampleRate));
	}

	// ---- Read heads: Doppler glide for free Rate, crossfade for jumps.
	if (firstRun) {
		for (int ch = 0; ch < 2; ++ch)
			cur[ch].delay = nxt[ch].delay = target[ch];
		firstRun = false;
		jump = false;
	}
	if (jump)
		requestJump(target);
	if (fading) {
		if (!pending) {
			for (int ch = 0; ch < 2; ++ch)
				nxt[ch].delay += (target[ch] - nxt[ch].delay) * kDelay;
		}
		xf += dt / std::max(0.001f, crossfadeSeconds);
		if (xf >= 1.f) {
			cur[0] = nxt[0];
			cur[1] = nxt[1];
			xf = 1.f;
			fading = false;
			if (pending) {
				nxt[0].delay = pendDelay[0];
				nxt[1].delay = pendDelay[1];
				xf = 0.f;
				fading = true;
				pending = false;
			}
		}
	}
	else {
		for (int ch = 0; ch < 2; ++ch)
			cur[ch].delay += (target[ch] - cur[ch].delay) * kDelay;
	}
	float gA = fading ? std::cos(0.5f * PI * xf) : 1.f;
	float gB = fading ? std::sin(0.5f * PI * xf) : 0.f;

	// ---- Input.
	float inputGain = inputGainLin;
	float dryL = c.audioL;
	float dryR = c.audioR;
	if (!c.leftConnected && !c.rightConnected) {
		dryL = dryR = 0.f;
	}
	else if (!c.rightConnected) {
		dryR = dryL;
	}
	else if (!c.leftConnected) {
		dryL = dryR;
	}
	float inL = dryL * inputGain;
	float inR = dryR * inputGain;

	// ---- Flip and Hold fades.
	bool flipEdge = c.flip && !flipPrev;
	flipPrev = c.flip;
	flipMix += ((c.flip ? 1.f : 0.f) - flipMix) * std::min(1.f, dt / 0.01f * 3.f);
	if (!c.flip && flipMix < 1e-4f)
		flipMix = 0.f;
	if (flipEdge) {
		for (int ch = 0; ch < 2; ++ch) {
			revPhase[ch] = 0.0;
			revSeg[ch] = std::min(cur[ch].delay, (double) (capacity - 64) * 0.5);
		}
		tprCount = 0;
	}

	bool holdEdge = c.hold && !holdPrev;
	holdPrev = c.hold;
	double hiSamples = (double) zoneHi(zone) * sampleRate;
	auto holdWindow = [&](int ch, double& start, double& len) {
		len = std::max(64.0, cur[ch].delay);
		double S = len + repeatsSmooth * std::max(0.0, hiSamples - len);
		start = std::min(S, (double) capacity - 64.0);
		len = std::min(len, start);
	};
	if (holdEdge) {
		for (int ch = 0; ch < 2; ++ch) {
			holdWindow(ch, holdStartOff[ch], holdLen[ch]);
			holdPhase[ch] = 0.0;
			holdXPhase[ch] = -1.0;
		}
	}
	holdMix += ((c.hold ? 1.f : 0.f) - holdMix) * std::min(1.f, dt / 0.005f * 3.f);
	if (!c.hold && holdMix < 1e-4f)
		holdMix = 0.f;

	// ---- Read.
	const int B = std::max(8, (int) std::lround(70.f * sampleRate / kZoneRef));
	float raw[2];
	for (int ch = 0; ch < 2; ++ch) {
		float fwd = gA * readHead(ch, cur[ch].delay);
		if (fading)
			fwd += gB * readHead(ch, nxt[ch].delay);

		float wet = fwd;
		if (flipMix > 0.f) {
			float rev;
			if (zone <= 1) {
				// Rapid reversal: short backwards blocks.
				rev = readHead(ch, cur[ch].delay + 2.0 * (double) tprCount);
			}
			else {
				double L = revSeg[ch];
				double pa = revPhase[ch];
				double pb = pa + 0.5;
				if (pb >= 1.0)
					pb -= 1.0;
				float wa = std::sin(PI * (float) pa);
				wa *= wa;
				float wb = 1.f - wa;
				rev = wa * readHead(ch, std::max(3.0, 2.0 * L * pa)) + wb * readHead(ch, std::max(3.0, 2.0 * L * pb));
				revPhase[ch] += 1.0 / L;
				if (revPhase[ch] >= 1.0) {
					revPhase[ch] -= 1.0;
					revSeg[ch] = std::min(cur[ch].delay, (double) (capacity - 64) * 0.5);
				}
			}
			wet = fwd + (rev - fwd) * flipMix;
		}

		if (holdMix > 0.f) {
			// Loop window [W - S, W - S + L), always behind the frozen write head.
			auto holdRead = [&](double start, double len, double phase) {
				double pos = c.flip ? (len - phase) : phase;
				return readHead(ch, std::max(3.0, start - pos));
			};
			const double X = std::max(16.0, 0.005 * sampleRate);
			float h = holdRead(holdStartOff[ch], holdLen[ch], holdPhase[ch]);
			if (holdXPhase[ch] >= 0.0) {
				float t = (float) (holdXPhase[ch] / X);
				float wb = 0.5f - 0.5f * std::cos(PI * std::min(1.f, t));
				float hb = holdRead(holdNextStart[ch], holdNextLen[ch], holdXPhase[ch]);
				h = h + (hb - h) * wb;
				holdXPhase[ch] += 1.0;
				if (holdXPhase[ch] >= X) {
					holdStartOff[ch] = holdNextStart[ch];
					holdLen[ch] = holdNextLen[ch];
					holdPhase[ch] = holdXPhase[ch];
					holdXPhase[ch] = -1.0;
				}
			}
			if (c.hold) {
				holdPhase[ch] += 1.0;
				if (holdXPhase[ch] < 0.0 && holdPhase[ch] >= holdLen[ch] - X) {
					holdWindow(ch, holdNextStart[ch], holdNextLen[ch]);
					holdXPhase[ch] = 0.0;
				}
			}
			wet = wet + (h - wet) * holdMix;
		}
		raw[ch] = wet;
	}
	if (flipMix > 0.f && zone <= 1) {
		if (++tprCount >= B)
			tprCount = 0;
	}

	// ---- Color -> Halo -> (output and feedback).
	float col[2];
	for (int ch = 0; ch < 2; ++ch)
		col[ch] = colorCh[ch].process(raw[ch], colorParams, sampleRate);

	heard += (0.6f * col[0] + 0.4f * col[1] - heard) * std::min(1.f, dt / kWildMemorySeconds);
	float hL = col[0], hR = col[1];
	if (haloSmooth > 0.0005f) {
		lfoPhase += 0.37f * dt;
		if (lfoPhase >= 1.f)
			lfoPhase -= 1.f;
		float lfoS = std::sin(2.f * PI * lfoPhase);
		float lfoC = std::cos(2.f * PI * lfoPhase);
		float g = 0.45f + 0.25f * haloSmooth;
		float scale = (0.6f + 0.8f * haloSmooth) * sampleRate / 48000.f;
		float modDepth = 0.0002f * sampleRate;
		float theta = 0.6f * haloSmooth;
		float cs = std::cos(theta), sn = std::sin(theta);
		for (int i = 0; i < 4; ++i) {
			float phaseOff = (i & 1) ? lfoC : lfoS;
			hL = haloAp[0][i].process(hL, HALO_LEN[0][i] * scale + modDepth * phaseOff, g);
			hR = haloAp[1][i].process(hR, HALO_LEN[1][i] * scale - modDepth * phaseOff, g);
			if (i == 1 || i == 3) {
				float a = cs * hL - sn * hR;
				float b = sn * hL + cs * hR;
				hL = a;
				hR = b;
			}
		}
	}
	float wetL = col[0] + haloSmooth * (hL - col[0]);
	float wetR = col[1] + haloSmooth * (hR - col[1]);
	// Halo sits mostly outside the loop and re-enters near maximum.
	float hx = clamp01((haloSmooth - 0.5f) / 0.5f);
	float haloFb = hx * hx * (3.f - 2.f * hx);
	float fbL = col[0] + haloFb * (hL - col[0]);
	float fbR = col[1] + haloFb * (hR - col[1]);

	// ---- Feedback gain, linked limiter, soft saturation.
	// Color shapes the repeats, but Repeats alone decides whether they grow.
	float g = feedbackGain * colorParams.loopTrim;
	fbL *= g;
	fbR *= g;
	float peak = std::max(std::fabs(fbL), std::fabs(fbR));
	limEnv += (peak - limEnv) * (peak > limEnv ? limAttack : limRelease);
	if (limEnv > 0.5f) {
		float target = 0.5f + 0.5f * std::tanh((limEnv - 0.5f) / 0.5f);
		float gr = target / limEnv;
		fbL *= gr;
		fbR *= gr;
	}
	auto adaa = [&](int ch, float x) {
		const float s = 1.5f;
		float u = x / s;
		float up = adaaPrev[ch];
		adaaPrev[ch] = u;
		float du = u - up;
		if (std::fabs(u) < 0.4f && std::fabs(up) < 0.4f) {
			// Small signals: tanh is nearly linear, no aliasing to treat.
			return s * (u - u * u * u * (1.f / 3.f));
		}
		if (std::fabs(du) < 1e-5f)
			return s * std::tanh(0.5f * (u + up));
		return s * (logCosh(u) - logCosh(up)) / du;
	};
	fbL = adaa(0, fbL);
	fbR = adaa(1, fbR);
	if (g <= 0.f)
		fbL = fbR = 0.f;

	// ---- Write (frozen while holding).
	if (!c.hold) {
		float nAmp = noiseFloor == 0 ? 1.58e-5f : (noiseFloor == 1 ? 6.3e-5f : 0.f);
		float wL, wR;
		if (c.pingPong) {
			wL = 0.5f * (inL + inR) + fbR;
			wR = fbL;
		}
		else if (c.swap) {
			wL = inL + fbR;
			wR = inR + fbL;
		}
		else {
			wL = inL + fbL;
			wR = inR + fbR;
		}
		if (nAmp > 0.f) {
			wL += nAmp * noise();
			wR += nAmp * noise();
		}
		buf[0].data[(size_t) writeIdx] = wL;
		buf[1].data[(size_t) writeIdx] = wR;
		writeIdx = (writeIdx + 1) & buf[0].mask;
	}

	// ---- Output: equal-power mix, soft clip transparent to +-8 V.
	float dryGain = std::cos(mixSmooth * PI * 0.5f);
	float wetGain = std::sin(mixSmooth * PI * 0.5f);
	auto softClip = [](float x) {
		float a = std::fabs(x);
		if (a <= 1.6f)
			return x;
		float y = 1.6f + 0.4f * std::tanh((a - 1.6f) / 0.4f);
		return x < 0.f ? -y : y;
	};
	out.l = softClip(inL * dryGain + wetL * wetGain);
	out.r = softClip(inR * dryGain + wetR * wetGain);

	// ---- Rate output: 12 ms trigger at the repeat rate (OR of channels when skewed).
	bool rateHigh = false;
	for (int ch = 0; ch < 2; ++ch) {
		double d = std::max(2.0, cur[ch].delay);
		ratePhase[ch] += 1.0 / d;
		if (ratePhase[ch] >= 1.0) {
			ratePhase[ch] -= std::floor(ratePhase[ch]);
			ratePulse[ch] = 0.012f;
			listenAgain(ch, c.hold);
		}
		else {
			ratePulse[ch] = std::max(0.f, ratePulse[ch] - dt);
		}
		if ((ch == 0 || c.skewOn) && ratePulse[ch] > 0.f)
			rateHigh = true;
	}
	out.rate = rateHigh ? 8.f : 0.f;

	status.zone = (float) zone;
	status.rate = rateNorm;
	status.delayMs = (float) (cur[0].delay / sampleRate * 1000.0);
	status.repeats = repeatsSmooth;
	status.halo = haloSmooth;
	status.color = colorSmooth;
	status.mix = mixSmooth;
	status.rateHz = (float) (sampleRate / std::max(2.0, cur[0].delay));
	status.inputGainDb = c.inputGainDb;
	status.hold = c.hold;
	status.flip = c.flip;
	status.skew = c.skewOn;
	status.pingPong = c.pingPong;
	status.swap = c.swap;
	status.tempo = tempoActive;
	status.rateHigh = rateHigh;
}

} // namespace tapefield
