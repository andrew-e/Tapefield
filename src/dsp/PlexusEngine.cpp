#include "PlexusEngine.hpp"

#include <algorithm>

namespace tapefield {

namespace {
constexpr float PI = 3.14159265358979323846f;
constexpr float INV_SQRT8 = 0.35355339f;
constexpr float kBaseDelay = 0.005f;   // s, line 0 at Size noon-ish scale 1
constexpr float kMaxLineSeconds = 1.0f;
constexpr int kControlInterval = 16;
constexpr float kAgcThreshold = 0.35f;
constexpr float kColorCut = 0.25f;

// Wild.
constexpr float kWildStretchOct = 1.2f;    // largest change of network size, +- octaves
constexpr float kWildGlideSeconds = 0.03f; // path lengths glide to their new values
constexpr float kWildMemorySeconds = 0.03f;
constexpr float kWildHitLevel = 0.08f;     // onset threshold (1.0 = 5 V on both sides)
constexpr float kWildHitGap = 0.09f;       // s, shortest time between two deals

// Delay ratios chosen to stay >1 % away from simple p/q ratios (p, q <= 7).
const float RATIOS[PlexusEngine::LINES] = {1.000f, 1.139f, 1.352f, 1.448f, 1.780f, 2.052f, 2.195f, 2.597f};
const float JITTER_R[PlexusEngine::LINES] = {1.011f, 0.993f, 1.007f, 0.989f, 1.013f, 0.995f, 1.009f, 0.991f};

// Allpass lengths in samples at 48 kHz (scaled with the sample rate).
const int LOOP_AP[PlexusEngine::CHANNELS][PlexusEngine::LINES] = {
	{61, 139, 227, 293, 379, 467, 541, 607},
	{67, 149, 233, 307, 389, 479, 557, 619}};
const int INPUT_AP[PlexusEngine::CHANNELS][4] = {{149, 257, 367, 479}, {139, 227, 379, 467}};

const float EARLY_RATIOS[4] = {1.00f, 1.73f, 2.61f, 3.71f};
const float EARLY_GAINS[4] = {0.55f, -0.35f, 0.55f, -0.35f};

// Sign patterns for spreading injection and output across the lines.
const float INJ_PATTERN[PlexusEngine::CHANNELS][PlexusEngine::LINES] = {
	{1, -1, 1, 1, -1, 1, -1, -1}, {1, 1, -1, 1, -1, -1, 1, -1}};
const float OUT_PATTERN[PlexusEngine::CHANNELS][PlexusEngine::LINES] = {
	{1, 1, -1, -1, 1, -1, 1, -1}, {1, -1, -1, 1, 1, 1, -1, -1}};

inline float coeff(float seconds, float sr) {
	if (seconds <= 0.f)
		return 1.f;
	return 1.f - std::exp(-1.f / (seconds * sr));
}

inline float smoothstep01(float x) {
	x = PlexusEngine::clamp01(x);
	return x * x * (3.f - 2.f * x);
}

inline float seg(float x, float a, float b) {
	return smoothstep01((x - a) / (b - a));
}

inline int nextPow2(int n) {
	int p = 1;
	while (p < n)
		p <<= 1;
	return p;
}

inline float saturate(float x) {
	// Cubic soft saturator, exactly +-1 beyond |x| = 1.5.
	if (x > 1.5f)
		return 1.f;
	if (x < -1.5f)
		return -1.f;
	return x - x * x * x * (1.f / 6.75f);
}

inline void rotate(float* v, int stride, float c, float s) {
	for (int base = 0; base < PlexusEngine::LINES; base += stride * 2) {
		for (int j = 0; j < stride; ++j) {
			float a = v[base + j];
			float b = v[base + j + stride];
			v[base + j] = c * a - s * b;
			v[base + j + stride] = s * a + c * b;
		}
	}
}
} // namespace

// ---------------------------------------------------------------- parts

void PlexusEngine::DelayLine::prepare(int maxSamples) {
	int n = nextPow2(std::max(16, maxSamples + 8));
	buffer.assign((size_t) n, 0.f);
	mask = n - 1;
	write = 0;
}

void PlexusEngine::DelayLine::reset() {
	std::fill(buffer.begin(), buffer.end(), 0.f);
	write = 0;
}

float PlexusEngine::DelayLine::read(float delaySamples) const {
	float d = std::max(2.f, std::min((float) mask - 4.f, delaySamples));
	int di = (int) d;
	float f = d - (float) di;
	int i1 = write - di;
	float xm1 = buffer[(size_t) ((i1 - 2) & mask)];
	float x0 = buffer[(size_t) ((i1 - 1) & mask)];
	float x1 = buffer[(size_t) (i1 & mask)];
	float x2 = buffer[(size_t) ((i1 + 1) & mask)];
	float t = 1.f - f;
	float c1 = 0.5f * (x1 - xm1);
	float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
	float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
	return ((c3 * t + c2) * t + c1) * t + x0;
}

void PlexusEngine::Allpass::prepare(int maxSamples) {
	int n = nextPow2(std::max(16, maxSamples + 8));
	buffer.assign((size_t) n, 0.f);
	mask = n - 1;
	write = 0;
}

void PlexusEngine::Allpass::reset() {
	std::fill(buffer.begin(), buffer.end(), 0.f);
	write = 0;
}

float PlexusEngine::Allpass::process(float x, float delaySamples, float g) {
	if (g <= 0.f) {
		// Pure delay of the same length keeps line timing continuous.
		float d = std::max(1.f, std::min((float) mask - 2.f, delaySamples));
		int di = (int) d;
		float f = d - (float) di;
		float a = buffer[(size_t) ((write - di) & mask)];
		float b = buffer[(size_t) ((write - di - 1) & mask)];
		buffer[(size_t) write] = x;
		write = (write + 1) & mask;
		return a + (b - a) * f;
	}
	float d = std::max(1.f, std::min((float) mask - 2.f, delaySamples));
	int di = (int) d;
	float f = d - (float) di;
	float a = buffer[(size_t) ((write - di) & mask)];
	float b = buffer[(size_t) ((write - di - 1) & mask)];
	float vd = a + (b - a) * f;
	float v = x + g * vd;
	float y = vd - g * v;
	buffer[(size_t) write] = v;
	write = (write + 1) & mask;
	return y;
}

float PlexusEngine::softLimit(float x) {
	if (x > 1.f)
		return 1.f + 0.5f * std::tanh((x - 1.f) * 2.f);
	if (x < -1.f)
		return -1.f - 0.5f * std::tanh((-x - 1.f) * 2.f);
	return x;
}

float PlexusEngine::feedbackForDecay(float decay) {
	decay = clamp01(decay);
	if (decay <= 0.9f)
		return 0.98f * std::pow(decay, 0.7f);
	float at09 = 0.98f * std::pow(0.9f, 0.7f);
	if (decay <= 0.95f)
		return at09 + (1.f - at09) * (decay - 0.9f) / 0.05f;
	return 1.f + 0.03f * (decay - 0.95f) / 0.05f;
}

// ---------------------------------------------------------------- engine

void PlexusEngine::prepare(float newSampleRate) {
	sampleRate = std::max(1000.f, newSampleRate);
	dt = 1.f / sampleRate;
	float fsScale = sampleRate / 48000.f;
	int maxLine = (int) std::ceil(kMaxLineSeconds * sampleRate);
	for (int ch = 0; ch < CHANNELS; ++ch) {
		for (int i = 0; i < LINES; ++i) {
			lines[ch][i].prepare(maxLine);
			loopAp[ch][i].prepare((int) std::ceil(LOOP_AP[ch][i] * fsScale) + 4);
			float f = 0.07f * std::pow(0.6f / 0.07f, i / 7.f) * (ch ? 1.07f : 1.f);
			mod[ch][i] = Phasor();
			float ph = 2.f * PI * (i * 0.137f + ch * 0.31f);
			mod[ch][i].c = std::cos(ph);
			mod[ch][i].s = std::sin(ph);
			mod[ch][i].setFrequency(f, sampleRate);
		}
		for (int i = 0; i < 4; ++i) {
			inApLen[ch][i] = INPUT_AP[ch][i] * fsScale;
			inputAp[ch][i].prepare((int) std::ceil(inApLen[ch][i]) + 4);
		}
		early[ch].prepare((int) std::ceil(0.2f * sampleRate));
	}
	kKnob20 = coeff(0.02f, sampleRate);
	kCv1 = coeff(0.001f, sampleRate);
	kPlexus = coeff(0.035f, sampleRate);
	kParam = coeff(0.05f, sampleRate);
	kMix = coeff(0.025f, sampleRate);
	kAgcDetect = coeff(0.05f, sampleRate);
	kAgcAttack = coeff(0.01f, sampleRate);
	kAgcRelease = coeff(0.3f, sampleRate);
	kEnvAttack = coeff(0.005f, sampleRate);
	kEnvRelease = coeff(0.12f, sampleRate);
	colorA = 1.f - std::exp(-2.f * PI * 800.f / sampleRate);
	outTiltA = 1.f - std::exp(-2.f * PI * 620.f / sampleRate);
	dcR = std::exp(-2.f * PI * 5.f / sampleRate);
	wetEnv.attack = 0.005f;
	wetEnv.release = 0.12f;
	inEnv.attack = 0.005f;
	inEnv.release = 0.12f;
	prepared = true;
	reset();
}

void PlexusEngine::reset() {
	for (int ch = 0; ch < CHANNELS; ++ch) {
		for (int i = 0; i < LINES; ++i) {
			lines[ch][i].reset();
			loopAp[ch][i].reset();
			colorLp[ch][i] = OnePole();
			damp[ch][i] = OnePole();
			dc[ch][i] = DcBlocker();
			delays[ch][i] = 0.f;
		}
		for (int i = 0; i < 4; ++i)
			inputAp[ch][i].reset();
		early[ch].reset();
		outTiltLp[ch] = OnePole();
		agc[ch] = 1.f;
		agcEnergy[ch] = 0.f;
		plexusS[ch] = 0.f;
		sizeOffS[ch] = 0.f;
		colorS[ch] = 0.55f;
		heard[ch] = 0.f;
		dealStart[ch] = 0;
		dealStride[ch] = 1;
		stretchOct[ch] = 0.f;
		for (int i = 0; i < LINES; ++i)
			shape[ch][i] = 0.f;
	}
	shaping = false;
	onset = WildOnset();
	wetEnv.reset();
	inEnv.reset();
	sendGain = 1.f;
	levelGainLin = 1.f;
	controlCounter = 0;
	normCounter = 0;
	status = PlexusStatus();
}

void PlexusEngine::updateControl(const PlexusControls& c, float plexusT[CHANNELS], float colorT[CHANNELS]) {
	(void) plexusT;
	(void) colorT;
	float fb = feedbackForDecay(decaySmooth);
	fbAmount = fb;
	float t60 = 0.06f * std::pow(500.f, decaySmooth);
	float logFb = std::log(std::max(1e-4f, fb));

	float dampHz = 18000.f * std::pow(2000.f / 18000.f, diffuseSmooth);
	dampA = 1.f - std::exp(-2.f * PI * std::min(dampHz, 0.45f * sampleRate) / sampleRate);
	apG = 0.7f * diffuseSmooth;
	inApG = 0.7f * diffuseSmooth;

	float thc = coupleSmooth * PI * 0.25f;
	coupleC = std::cos(thc);
	coupleS = std::sin(thc);

	int paths = 1;
	for (int ch = 0; ch < CHANNELS; ++ch) {
		float p = clamp01(plexusS[ch]);
		float x = echoAtClockwise ? 1.f - p : p; // x: 0 = echoes, 1 = dense
		float tapMix = seg(x, 0.f, 0.15f);
		float a1 = seg(x, 0.15f, 0.42f) * PI * 0.25f;
		float a2 = seg(x, 0.42f, 0.70f) * PI * 0.25f;
		float a3 = seg(x, 0.70f, 1.00f) * PI * 0.25f;
		th1c[ch] = std::cos(a1);
		th1s[ch] = std::sin(a1);
		th2c[ch] = std::cos(a2);
		th2s[ch] = std::sin(a2);
		th3c[ch] = std::cos(a3);
		th3s[ch] = std::sin(a3);
		if (ch == 0)
			paths = 1 << ((a1 > 0.1f) + (a2 > 0.1f) + (a3 > 0.1f));

		// Injection: line 0 only at the echo end, spread across all lines when dense.
		float w = seg(x, 0.1f, 0.5f);
		float norm = 0.f;
		for (int i = 0; i < LINES; ++i) {
			inj[ch][i] = (i == 0 ? 1.f - w : 0.f) + w * INJ_PATTERN[ch][i] * INV_SQRT8;
			norm += inj[ch][i] * inj[ch][i];
		}
		norm = 1.f / std::sqrt(std::max(1e-6f, norm));
		for (int i = 0; i < LINES; ++i)
			inj[ch][i] *= norm;

		// Output: last line (single repeat) -> cumulative taps -> dense pattern.
		float dense = seg(x, 0.15f, 0.6f);
		norm = 0.f;
		for (int i = 0; i < LINES; ++i) {
			float echo = (i == LINES - 1 ? 1.f - tapMix : 0.f) + tapMix * INV_SQRT8;
			outW[ch][i] = echo + (OUT_PATTERN[ch][i] * INV_SQRT8 - echo) * dense;
			norm += outW[ch][i] * outW[ch][i];
		}
		norm = 1.f / std::sqrt(std::max(1e-6f, norm));
		for (int i = 0; i < LINES; ++i)
			outW[ch][i] *= norm;

		float echoness = 1.f - seg(x, 0.f, 0.5f);
		float size = clamp01(sizeKnob + sizeCvS);
		erAmount[ch] = (0.1f + 0.5f * diffuseSmooth) * (0.5f + 0.5f * size) * (1.f - echoness);
		modDepth[ch] = (0.001f + 0.002f * diffuseSmooth) * (1.f - echoness);

		// Per-line gain: per-cycle feedback (default) or a fixed decay time.
		float S = 0.f;
		for (int i = 0; i < LINES; ++i)
			S += std::max(1.f, delays[ch][i]);
		float tilt = std::max(-1.f, std::min(1.f, (clamp01(colorS[ch]) - 0.55f) / 0.45f));
		float gl = tilt > 0.f ? 1.f - kColorCut * tilt : 1.f;
		float gh = tilt < 0.f ? 1.f + kColorCut * tilt : 1.f;
		float logGl = std::log(gl), logGh = std::log(gh);
		for (int i = 0; i < LINES; ++i) {
			float d = std::max(1.f, delays[ch][i]);
			float e = d / S;
			if (decayLaw == 1)
				lineGain[ch][i] = std::pow(10.f, -3.f * d / sampleRate / std::max(0.01f, t60));
			else
				lineGain[ch][i] = std::exp(e * logFb);
			// Cut-only colour per line, scaled so every line loses the same per second.
			gLow[ch][i] = std::exp(8.f * e * logGl);
			gHigh[ch][i] = std::exp(8.f * e * logGh);
			apLen[ch][i] = std::min(LOOP_AP[ch][i] * sampleRate / 48000.f, 0.45f * d);
		}
		outTilt[ch] = tilt * 0.9f;
	}
	status.activePaths = paths;
	if (decayLaw == 1)
		status.rt60 = t60;
	else {
		float S = 0.f;
		for (int i = 0; i < LINES; ++i)
			S += delays[0][i];
		status.rt60 = fb < 0.9999f ? std::min(99.f, 3.f * S / sampleRate / -std::log10(std::max(1e-4f, fb))) : 99.f;
	}
	(void) c;
}

void PlexusEngine::dealPaths() {
	for (int ch = 0; ch < CHANNELS; ++ch) {
		float x = fold.next(37.f * heard[ch]);
		dealStart[ch] = (int) (x * 8.f) & (LINES - 1);
		float y = WildFold::frac(11.3f * x + 5.1f * heard[1 - ch]);
		dealStride[ch] = 1 + 2 * ((int) (y * 4.f) & 3); // odd, so every length is used once
		stretchOct[ch] = 2.f * kWildStretchOct * (y - 0.5f);
	}
}

void PlexusEngine::process(const PlexusControls& c, const PlexusIO& in, PlexusIO& out) {
	if (!prepared)
		prepare(sampleRate);

	auto cvSum = [](float base, float cvValue, float atten) {
		return clamp01(base + cvValue * 0.1f * atten);
	};
	float level = cvSum(c.level, c.levelCv, c.levelAtten);
	float mix = cvSum(c.mix, c.mixCv, c.mixAtten);
	float couple = cvSum(c.couple, c.coupleCv, c.coupleAtten);
	float plexus = cvSum(c.plexus, c.plexusCv, c.plexusAtten);
	float diffuse = cvSum(c.diffuse, c.diffuseCv, c.diffuseAtten);
	float decay = cvSum(c.decay, c.decayCv, c.decayAtten);
	float color = cvSum(c.color, c.colorCv, c.colorAtten);

	// Size: knob slewed (20 ms), CV fast (1 ms) so Size can be modulated quickly.
	sizeKnob += (clamp01(c.size) - sizeKnob) * kKnob20;
	sizeCvS += (c.sizeCv * 0.1f * c.sizeAtten - sizeCvS) * kCv1;

	// Skew: per-channel targets, smoothed (no clicks on knob or mode changes).
	float skew = std::max(0.f, std::min(0.5f, c.skew));
	float offL = 0.f, offR = 0.f;
	if (c.skewMode == 1) {
		offL = skew;
		offR = -skew;
	}
	else if (c.skewMode == 2) {
		offL = skew;
		offR = skew;
	}
	float plexusT[CHANNELS] = {clamp01(plexus + offL), clamp01(plexus + offR)};
	float colorT[CHANNELS] = {clamp01(color + offL), clamp01(color + offR)};
	float sizeOffT[CHANNELS] = {offL * 2.f, offR * 2.f}; // octaves, +-1 max
	for (int ch = 0; ch < CHANNELS; ++ch) {
		plexusS[ch] += (plexusT[ch] - plexusS[ch]) * kPlexus;
		colorS[ch] += (colorT[ch] - colorS[ch]) * kParam;
		sizeOffS[ch] += (sizeOffT[ch] - sizeOffS[ch]) * kPlexus;
	}
	decaySmooth += (decay - decaySmooth) * kParam;
	diffuseSmooth += (diffuse - diffuseSmooth) * kParam;
	coupleSmooth += (couple - coupleSmooth) * kParam;
	mixSmooth += (mix - mixSmooth) * kMix;
	levelSmooth += (level - levelSmooth) * kMix;

	// Line delays (per sample, so Size CV can run fast).
	float size = clamp01(sizeKnob + sizeCvS);
	bool firstDelays = delays[0][0] <= 0.f;
	wild.process(c.wild, dt);
	if (wild.smooth > 0.f)
		shaping = true;
	float unsettled = 0.f;
	const float wildGlide = std::min(1.f, dt / kWildGlideSeconds);
	for (int ch = 0; ch < CHANNELS; ++ch) {
		scaleCh[ch] = std::exp2(-1.f + 5.f * size + sizeOffS[ch]);
		float base = kBaseDelay * scaleCh[ch] * sampleRate;
		float stretch = wild.smooth > 0.f ? std::exp2(wild.smooth * stretchOct[ch]) : 1.f;
		for (int i = 0; i < LINES; ++i) {
			float d = base * RATIOS[i] * (ch ? JITTER_R[i] : 1.f);
			if (shaping) {
				// Only the shape glides: Size and its CV keep their full speed.
				float target = 0.f;
				if (wild.smooth > 0.f) {
					int j = (i * dealStride[ch] + dealStart[ch]) & (LINES - 1);
					target = (1.f + (RATIOS[j] / RATIOS[i] - 1.f) * wild.smooth) * stretch - 1.f;
				}
				shape[ch][i] += (target - shape[ch][i]) * wildGlide;
				unsettled = std::max(unsettled, std::fabs(shape[ch][i]));
				d *= 1.f + shape[ch][i];
			}
			delays[ch][i] = d;
		}
	}
	if (shaping && wild.smooth <= 0.f && unsettled < 1e-6f) {
		shaping = false;
		for (int ch = 0; ch < CHANNELS; ++ch)
			for (int i = 0; i < LINES; ++i)
				shape[ch][i] = 0.f;
	}
	if (controlCounter <= 0 || firstDelays) {
		controlCounter = kControlInterval;
		updateControl(c, plexusT, colorT);
	}
	controlCounter--;

	// Input: level, mono normalisation, send ramp (no clicks).
	if (controlCounter == kControlInterval - 1)
		levelGainLin = std::pow(10.f, std::max(-60.f, std::min(12.f, (levelSmooth - 0.75f) * 48.f)) / 20.f);
	float levelGain = levelGainLin;
	float inputL = c.leftConnected ? in.l : in.r;
	float inputR = c.rightConnected ? in.r : in.l;
	if (!c.leftConnected && !c.rightConnected)
		inputL = inputR = 0.f;
	float dryL = inputL * levelGain;
	float dryR = inputR * levelGain;
	float sendTarget = c.send ? 1.f : 0.f;
	float step = dt / 0.003f;
	sendGain += std::max(-step, std::min(step, sendTarget - sendGain));
	float netIn[CHANNELS] = {softLimit(dryL * sendGain), softLimit(dryR * sendGain)};

	// Input diffusion: four allpasses whose gain (not a dry/wet blend) follows Diffuse.
	float diffused[CHANNELS];
	for (int ch = 0; ch < CHANNELS; ++ch) {
		early[ch].push(netIn[ch]);
		float x = netIn[ch];
		for (int i = 0; i < 4; ++i)
			x = inputAp[ch][i].process(x, inApLen[ch][i], inApG);
		diffused[ch] = x;
	}

	// Wild: a strong hit deals the path lengths again.
	bool hit = onset.process(std::fabs(netIn[0]) + std::fabs(netIn[1]), dt, kWildHitLevel, kWildHitGap);
	if (hit && wild.now > 0.f)
		dealPaths();

	// Read lines (with gentle per-line modulation in the dense region).
	float y[CHANNELS][LINES];
	for (int ch = 0; ch < CHANNELS; ++ch) {
		float depth = modDepth[ch];
		float samplesDepth = depth > 0.f ? 0.3f * depth / 0.003f : 0.f;
		for (int i = 0; i < LINES; ++i) {
			mod[ch][i].step();
			float m = mod[ch][i].s;
			float d = delays[ch][i] * (1.f + depth * m) + samplesDepth * m - apLen[ch][i];
			y[ch][i] = lines[ch][i].read(d);
		}
	}
	if (++normCounter >= 4096) {
		normCounter = 0;
		for (int ch = 0; ch < CHANNELS; ++ch)
			for (int i = 0; i < LINES; ++i)
				mod[ch][i].normalize();
	}

	// Couple: orthogonal rotation of each L/R line pair (dual mono -> interlaced).
	float u[CHANNELS][LINES];
	for (int i = 0; i < LINES; ++i) {
		u[0][i] = coupleC * y[0][i] + coupleS * y[1][i];
		u[1][i] = -coupleS * y[0][i] + coupleC * y[1][i];
	}

	for (int ch = 0; ch < CHANNELS; ++ch) {
		// Plexus: cyclic chain, then butterfly stages opening in turn.
		float v[LINES];
		for (int i = 0; i < LINES; ++i)
			v[i] = u[ch][(i + LINES - 1) & (LINES - 1)];
		rotate(v, 1, th1c[ch], th1s[ch]);
		rotate(v, 2, th2c[ch], th2s[ch]);
		rotate(v, 4, th3c[ch], th3s[ch]);

		// Level-dependent feedback reduction (keeps "infinite" decay stable).
		float energy = 0.f;
		for (int i = 0; i < LINES; ++i)
			energy += v[i] * v[i];
		agcEnergy[ch] += (energy - agcEnergy[ch]) * kAgcDetect;
		float rms = std::sqrt(agcEnergy[ch] * 0.125f);
		float agcTarget = rms > kAgcThreshold ? std::sqrt(kAgcThreshold / rms) : 1.f;
		agc[ch] += (agcTarget - agc[ch]) * (agcTarget < agc[ch] ? kAgcAttack : kAgcRelease);

		for (int i = 0; i < LINES; ++i) {
			float z = v[i];
			float lo = colorLp[ch][i].process(z, colorA);
			z = lo * gLow[ch][i] + (z - lo) * gHigh[ch][i];
			z = damp[ch][i].process(z, dampA);
			z = z * lineGain[ch][i] * agc[ch] + inj[ch][i] * diffused[ch];
			z = saturate(z);
			z = dc[ch][i].process(z, dcR);
			z = loopAp[ch][i].process(z, apLen[ch][i], apG);
			lines[ch][i].push(z);
		}
	}

	// Wet output: weighted line taps plus early reflections (dense side only).
	float wet[CHANNELS];
	for (int ch = 0; ch < CHANNELS; ++ch) {
		float w = 0.f;
		for (int i = 0; i < LINES; ++i)
			w += outW[ch][i] * y[ch][i];
		if (erAmount[ch] > 0.f) {
			float erScale = std::sqrt(std::max(0.1f, scaleCh[ch]));
			float er = 0.f;
			for (int k = 0; k < 4; ++k)
				er += early[ch].read(0.0021f * EARLY_RATIOS[k] * erScale * sampleRate) * EARLY_GAINS[k];
			w += er * erAmount[ch];
		}
		// Output tilt for immediate brightness/darkness.
		float lo = outTiltLp[ch].process(w, outTiltA);
		float t = outTilt[ch];
		w = lo * (1.f - t * 0.82f) + (w - lo) * (1.f + t * 0.82f);
		wet[ch] = softLimit(w);
	}

	const float memory = std::min(1.f, dt / kWildMemorySeconds);
	for (int ch = 0; ch < CHANNELS; ++ch)
		heard[ch] += (wet[ch] - heard[ch]) * memory;

	// Mix: the dry path is untouched.
	float dryGain = std::cos(mixSmooth * PI * 0.5f);
	float wetGain = std::sin(mixSmooth * PI * 0.5f);
	out.l = dryL * dryGain + wet[0] * wetGain;
	out.r = dryR * dryGain + wet[1] * wetGain;

	auto follow = [&](float& v, float x) {
		v += (x - v) * (x > v ? kEnvAttack : kEnvRelease);
		return v;
	};
	float envWet = follow(wetEnv.value, 0.5f * (std::fabs(wet[0]) + std::fabs(wet[1])));
	float envIn = follow(inEnv.value, 0.5f * (std::fabs(dryL) + std::fabs(dryR)));

	status.size = size;
	status.plexus = plexusS[0];
	status.density = echoAtClockwise ? 1.f - clamp01(plexusS[0]) : clamp01(plexusS[0]);
	status.decay = decaySmooth;
	status.diffuse = diffuseSmooth;
	status.color = colorS[0];
	status.couple = coupleSmooth;
	status.skew = skew;
	status.skewMode = c.skewMode;
	status.sizeMs = kBaseDelay * scaleCh[0] * 1000.f;
	float S = 0.f;
	for (int i = 0; i < LINES; ++i)
		S += delays[0][i];
	status.echoMs = S / sampleRate * 1000.f;
	status.envelope = envWet;
	status.inputEnvelope = envIn;
	status.wetL = wet[0];
	status.wetR = wet[1];
	status.send = c.send;
}

} // namespace tapefield
