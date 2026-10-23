#include "PlexusEngine.hpp"

#include <algorithm>

namespace tapefield {

namespace {
constexpr float PI = 3.14159265358979323846f;

inline int wrapIndex(int i, int n) {
	i %= n;
	return i < 0 ? i + n : i;
}

inline float smoothCoeff(float seconds, float sampleRate) {
	if (seconds <= 0.f)
		return 1.f;
	return 1.f - std::exp(-1.f / (seconds * sampleRate));
}

inline float smoothstep(float x) {
	x = PlexusEngine::clamp01(x);
	return x * x * (3.f - 2.f * x);
}

inline float dbToGain(float db) {
	return std::pow(10.f, db / 20.f);
}

// Fixed, deliberately non-commensurate delay ratios. The ratios are scaled by
// Size, so the whole set moves together while avoiding simple integer locks.
const float DELAY_RATIOS[PlexusEngine::LINES] = {
	1.000f, 1.137f, 1.319f, 1.507f, 1.733f, 1.991f, 2.257f, 2.593f
};

const float EARLY_RATIOS[4] = {1.00f, 1.73f, 2.61f, 3.71f};

const float OUT_L[PlexusEngine::LINES] = {
	0.35355339f, 0.35355339f, 0.35355339f, 0.35355339f,
	-0.35355339f, -0.35355339f, -0.35355339f, -0.35355339f
};

const float OUT_R[PlexusEngine::LINES] = {
	0.35355339f, -0.35355339f, 0.35355339f, -0.35355339f,
	0.35355339f, -0.35355339f, 0.35355339f, -0.35355339f
};

void hadamard8(float* x) {
	for (int len = 1; len < 8; len <<= 1) {
		for (int base = 0; base < 8; base += len << 1) {
			for (int j = 0; j < len; ++j) {
				float a = x[base + j];
				float b = x[base + j + len];
				x[base + j] = a + b;
				x[base + j + len] = a - b;
			}
		}
	}
	const float scale = 0.3535533905932738f;
	for (int i = 0; i < 8; ++i)
		x[i] *= scale;
}
} // namespace

void PlexusEngine::DelayLine::prepare(int maxSamples) {
	size = std::max(8, maxSamples);
	buffer.assign((size_t) size, 0.f);
	write = 0;
}

void PlexusEngine::DelayLine::reset() {
	std::fill(buffer.begin(), buffer.end(), 0.f);
	write = 0;
}

void PlexusEngine::DelayLine::push(float x) {
	if (size <= 0)
		return;
	buffer[(size_t) write] = x;
	write = wrapIndex(write + 1, size);
}

float PlexusEngine::DelayLine::read(float delaySamples) const {
	if (size <= 4)
		return 0.f;
	delaySamples = std::max(1.f, std::min((float) size - 3.f, delaySamples));
	float pos = (float) write - delaySamples;
	float floorPos = std::floor(pos);
	int i = (int) floorPos;
	float f = pos - floorPos;
	auto at = [&](int idx) -> float {
		return buffer[(size_t) wrapIndex(idx, size)];
	};
	float xm1 = at(i - 1);
	float x0 = at(i);
	float x1 = at(i + 1);
	float x2 = at(i + 2);
	float c0 = x0;
	float c1 = 0.5f * (x1 - xm1);
	float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
	float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
	return ((c3 * f + c2) * f + c1) * f + c0;
}

void PlexusEngine::Allpass::prepare(int maxSamples, int delaySamples) {
	size = std::max(delaySamples + 1, std::min(maxSamples, 8192));
	buffer.assign((size_t) size, 0.f);
	write = 0;
}

void PlexusEngine::Allpass::reset() {
	std::fill(buffer.begin(), buffer.end(), 0.f);
	write = 0;
}

float PlexusEngine::Allpass::process(float x, float g) {
	if (size <= 0)
		return x;
	float delayed = buffer[(size_t) write];
	float y = -g * x + delayed;
	buffer[(size_t) write] = x + g * y;
	write = wrapIndex(write + 1, size);
	return y;
}

void PlexusEngine::EarlyLine::prepare(int maxSamples) {
	size = std::max(16, maxSamples);
	buffer.assign((size_t) size, 0.f);
	write = 0;
}

void PlexusEngine::EarlyLine::reset() {
	std::fill(buffer.begin(), buffer.end(), 0.f);
	write = 0;
}

void PlexusEngine::EarlyLine::push(float x) {
	if (size <= 0)
		return;
	buffer[(size_t) write] = x;
	write = wrapIndex(write + 1, size);
}

float PlexusEngine::EarlyLine::read(float delaySamples) const {
	if (size <= 2)
		return 0.f;
	delaySamples = std::max(1.f, std::min((float) size - 2.f, delaySamples));
	float pos = (float) write - delaySamples;
	float floorPos = std::floor(pos);
	int i = (int) floorPos;
	float f = pos - floorPos;
	float a = buffer[(size_t) wrapIndex(i, size)];
	float b = buffer[(size_t) wrapIndex(i + 1, size)];
	return a + (b - a) * f;
}

void PlexusEngine::Tilt::prepare(float sampleRate, float cutoff) {
	float a = 1.f - std::exp(-2.f * PI * cutoff / std::max(1.f, sampleRate));
	alpha = std::max(0.f, std::min(1.f, a));
	low = 0.f;
}

void PlexusEngine::Tilt::reset() {
	low = 0.f;
}

float PlexusEngine::Tilt::process(float x, float tilt) {
	low += (x - low) * alpha;
	float high = x - low;
	return low * (1.f - tilt * 0.82f) + high * (1.f + tilt * 0.82f);
}

float PlexusEngine::DcBlocker::process(float x) {
	float y = x - x1 + 0.995f * y1;
	x1 = x;
	y1 = y;
	return y;
}

float PlexusEngine::Compressor::process(float x, float sampleRate) {
	float level = std::fabs(x);
	float coeff = level > env ? smoothCoeff(0.002f, sampleRate) : smoothCoeff(0.12f, sampleRate);
	env += (level - env) * coeff;
	const float threshold = 0.75f;
	const float ratio = 4.f;
	if (env > threshold) {
		float target = threshold + (env - threshold) / ratio;
		x *= target / std::max(1e-6f, env);
	}
	return x;
}

void PlexusEngine::Compressor::reset() {
	env = 0.f;
}

float PlexusEngine::softLimit(float x) {
	if (x > 1.f)
		return 1.f + 0.5f * std::tanh((x - 1.f) * 2.f);
	if (x < -1.f)
		return -1.f - 0.5f * std::tanh((-x - 1.f) * 2.f);
	return x;
}

void PlexusEngine::prepare(float newSampleRate) {
	sampleRate = std::max(1000.f, newSampleRate);
	int maxDelay = (int) std::ceil(2.2f * sampleRate);
	for (int ch = 0; ch < CHANNELS; ++ch) {
		for (int i = 0; i < LINES; ++i)
			lines[ch][i].prepare(maxDelay);
		for (int i = 0; i < 4; ++i) {
			int delaySamples = (int) std::round((3.1f + i * 2.3f) * sampleRate / 1000.f);
			diffusers[ch][i].prepare((int) std::ceil(0.06f * sampleRate), delaySamples);
		}
		early[ch].prepare((int) std::ceil(0.45f * sampleRate));
		feedbackTilt[ch].prepare(sampleRate, 620.f);
		outputTilt[ch].prepare(sampleRate, 620.f);
		for (int i = 0; i < LINES; ++i)
			dc[ch][i] = DcBlocker();
		compressor[ch].reset();
	}
	prepared = true;
	reset();
}

void PlexusEngine::reset() {
	for (int ch = 0; ch < CHANNELS; ++ch) {
		for (int i = 0; i < LINES; ++i) {
			lines[ch][i].reset();
			dc[ch][i] = DcBlocker();
		}
		for (int i = 0; i < 4; ++i)
			diffusers[ch][i].reset();
		early[ch].reset();
		feedbackTilt[ch].reset();
		outputTilt[ch].reset();
		compressor[ch].reset();
	}
	for (int i = 0; i < LINES; ++i) {
		delaysL[i] = 0.f;
		delaysR[i] = 0.f;
		lowL[i] = 0.f;
		lowR[i] = 0.f;
	}
	delayInitialized = false;
	phase = 0.f;
	status = PlexusStatus();
}

void PlexusEngine::process(const PlexusControls& c, const PlexusIO& in, PlexusIO& out) {
	if (!prepared)
		prepare(sampleRate);

	auto cv = [](float base, float cvValue, float atten) {
		return clamp01(base + cvValue * 0.1f * atten);
	};

	float level = cv(c.level, c.levelCv, c.levelAtten);
	float mix = cv(c.mix, c.mixCv, c.mixAtten);
	float couple = cv(c.couple, c.coupleCv, c.coupleAtten);
	float plexus = cv(c.plexus, c.plexusCv, c.plexusAtten);
	float size = cv(c.size, c.sizeCv, c.sizeAtten);
	float diffuse = cv(c.diffuse, c.diffuseCv, c.diffuseAtten);
	float decay = cv(c.decay, c.decayCv, c.decayAtten);
	float color = cv(c.color, c.colorCv, c.colorAtten);

	float skew = std::max(0.f, std::min(0.5f, c.skew));
	float skewPlexusL = plexus;
	float skewPlexusR = plexus;
	float skewSizeL = size;
	float skewSizeR = size;
	float skewColorL = color;
	float skewColorR = color;
	if (c.skewMode != 0 && skew > 0.f) {
		float sign = c.skewMode == 1 ? -1.f : 1.f;
		skewPlexusL = clamp01(plexus + skew);
		skewPlexusR = clamp01(plexus + sign * skew);
		skewSizeL = clamp01(size + skew);
		skewSizeR = clamp01(size + sign * skew);
		skewColorL = clamp01(color + skew);
		skewColorR = clamp01(color + sign * skew);
	}

	sizeSmooth += (size - sizeSmooth) * smoothCoeff(0.04f, sampleRate);
	plexusSmooth += (plexus - plexusSmooth) * smoothCoeff(0.035f, sampleRate);
	decaySmooth += (decay - decaySmooth) * smoothCoeff(0.06f, sampleRate);
	diffuseSmooth += (diffuse - diffuseSmooth) * smoothCoeff(0.05f, sampleRate);
	colorSmooth += (color - colorSmooth) * smoothCoeff(0.05f, sampleRate);
	coupleSmooth += (couple - coupleSmooth) * smoothCoeff(0.04f, sampleRate);
	mixSmooth += (mix - mixSmooth) * smoothCoeff(0.025f, sampleRate);
	levelSmooth += (level - levelSmooth) * smoothCoeff(0.02f, sampleRate);

	float pBaseL = plexusSmooth + (skewPlexusL - plexus);
	float pBaseR = plexusSmooth + (skewPlexusR - plexus);
	float pL = smoothstep(pBaseL + 0.015f * std::sin(6.2831853f * pBaseL));
	float pR = smoothstep(pBaseR + 0.015f * std::sin(6.2831853f * pBaseR));
	pL = clamp01(pL);
	pR = clamp01(pR);

	float scaleL = std::exp2(-1.f + 5.f * sizeSmooth + (skewSizeL - size) * 5.f);
	float scaleR = std::exp2(-1.f + 5.f * sizeSmooth + (skewSizeR - size) * 5.f);

	float rt60Range = 0.06f * std::pow(500.f, decaySmooth);
	float colorBaseL = colorSmooth + (skewColorL - color);
	float colorBaseR = colorSmooth + (skewColorR - color);
	float tiltL = (clamp01(colorBaseL) - 0.55f) / 0.45f;
	float tiltR = (clamp01(colorBaseR) - 0.55f) / 0.45f;
	tiltL = std::max(-1.f, std::min(1.f, tiltL));
	tiltR = std::max(-1.f, std::min(1.f, tiltR));

	float levelGain = dbToGain(std::max(-60.f, std::min(12.f, (levelSmooth - 0.75f) * 48.f)));
	float inputL = c.leftConnected ? in.l : in.r;
	float inputR = c.rightConnected ? in.r : in.l;
	if (!c.leftConnected && !c.rightConnected) {
		inputL = 0.f;
		inputR = 0.f;
	}
	float dryL = inputL * levelGain;
	float dryR = inputR * levelGain;
	float netL = dryL;
	float netR = dryR;
	if (!c.send) {
		netL = 0.f;
		netR = 0.f;
	}

	netL = softLimit(netL);
	netR = softLimit(netR);

	// Early-reflection memory is fed from the input, before the delay network.
	early[0].push(netL);
	early[1].push(netR);

	// Diffuse the network input with a short allpass chain.
	float diffusedL = netL;
	float diffusedR = netR;
	float apG = 0.15f + 0.60f * diffuseSmooth;
	for (int i = 0; i < 4; ++i) {
		diffusedL = diffusers[0][i].process(diffusedL, apG);
		diffusedR = diffusers[1][i].process(diffusedR, apG);
	}
	diffusedL = netL * (1.f - diffuseSmooth) + diffusedL * diffuseSmooth;
	diffusedR = netR * (1.f - diffuseSmooth) + diffusedR * diffuseSmooth;

	float dampCutoff = 18000.f * std::pow(18000.f / 2000.f, -diffuseSmooth);
	float dampAlpha = 1.f - std::exp(-2.f * PI * dampCutoff / sampleRate);
	dampAlpha = std::max(0.001f, std::min(1.f, dampAlpha));

	float yL[LINES];
	float yR[LINES];
	for (int i = 0; i < LINES; ++i) {
		float dL = 0.005f * DELAY_RATIOS[i] * scaleL * sampleRate;
		float dR = 0.005f * DELAY_RATIOS[i] * scaleR * sampleRate;
		dL = std::max(1.f, std::min((float) lines[0][i].size - 3.f, dL * (1.f + 0.0007f * std::sin(phase * 0.00013f + i))));
		dR = std::max(1.f, std::min((float) lines[1][i].size - 3.f, dR));
		if (!delayInitialized) {
			delaysL[i] = dL;
			delaysR[i] = dR;
		}
		else {
			delaysL[i] += (dL - delaysL[i]) * smoothCoeff(0.045f, sampleRate);
			delaysR[i] += (dR - delaysR[i]) * smoothCoeff(0.045f, sampleRate);
		}
		yL[i] = lines[0][i].read(delaysL[i]);
		yR[i] = lines[1][i].read(delaysR[i]);
	}
	delayInitialized = true;
	phase += 1.f;

	float crossL[LINES];
	float crossR[LINES];
	for (int i = 0; i < LINES; ++i) {
		crossL[i] = yL[i] * (1.f - coupleSmooth) + yR[i] * coupleSmooth;
		crossR[i] = yR[i] * (1.f - coupleSmooth) + yL[i] * coupleSmooth;
	}

	float hL[LINES];
	float hR[LINES];
	for (int i = 0; i < LINES; ++i) {
		hL[i] = crossL[i];
		hR[i] = crossR[i];
	}
	hadamard8(hL);
	hadamard8(hR);

	float fbL[LINES];
	float fbR[LINES];
	for (int i = 0; i < LINES; ++i) {
		float chainL = crossL[(i + LINES - 1) % LINES];
		float chainR = crossR[(i + 1) % LINES];
		fbL[i] = hL[i] * (1.f - pL) + chainL * pL;
		fbR[i] = hR[i] * (1.f - pR) + chainR * pR;
	}

	float injAll = 0.35355339f;
	for (int i = 0; i < LINES; ++i) {
		float wl0 = injAll * (1.f - pL);
		float wr0 = injAll * (1.f - pR);
		float il = diffusedL * wl0;
		float ir = diffusedR * wr0;
		if (i == 0)
			il += diffusedL * pL;
		if (i == 4)
			ir += diffusedR * pR;
		fbL[i] += il;
		fbR[i] += ir;
	}

	float chainDelayL = 0.f;
	for (int i = 0; i < LINES; ++i)
		chainDelayL += delaysL[i] / sampleRate;

	for (int i = 0; i < LINES; ++i) {
		float delaySecL = delaysL[i] / sampleRate;
		float delaySecR = delaysR[i] / sampleRate;
		float gL = std::pow(10.f, -3.f * delaySecL / std::max(0.01f, rt60Range));
		float gR = std::pow(10.f, -3.f * delaySecR / std::max(0.01f, rt60Range));
		if (decaySmooth > 0.94f) {
			float over = (decaySmooth - 0.94f) / 0.06f;
			gL *= 1.f + over * 0.018f;
			gR *= 1.f + over * 0.018f;
		}
		gL = std::min(1.02f, gL);
		gR = std::min(1.02f, gR);

		fbL[i] = feedbackTilt[0].process(fbL[i], tiltL * 0.32f);
		fbR[i] = feedbackTilt[1].process(fbR[i], tiltR * 0.32f);
		lowL[i] += (fbL[i] - lowL[i]) * dampAlpha;
		lowR[i] += (fbR[i] - lowR[i]) * dampAlpha;
		fbL[i] = lowL[i] * gL;
		fbR[i] = lowR[i] * gR;
		fbL[i] = softLimit(dc[0][i].process(fbL[i]));
		fbR[i] = softLimit(dc[1][i].process(fbR[i]));
		lines[0][i].push(fbL[i]);
		lines[1][i].push(fbR[i]);
	}

	float wetL = 0.f;
	float wetR = 0.f;
	for (int i = 0; i < LINES; ++i) {
		wetL += yL[i] * OUT_L[i];
		wetR += yR[i] * OUT_R[i];
	}
	wetL = wetL * (1.f - pL) + yL[7] * pL;
	wetR = wetR * (1.f - pR) + yR[4] * pR;

	float erGain = 0.15f + 0.55f * sizeSmooth;
	float erDelayScale = std::sqrt(std::max(0.1f, scaleL));
	float erL = 0.f;
	float erR = 0.f;
	for (int i = 0; i < 4; ++i) {
		float d = 0.0021f * EARLY_RATIOS[i] * erDelayScale * sampleRate;
		float gain = (i & 1) ? -0.35f : 0.55f;
		erL += early[0].read(d) * gain;
		erR += early[1].read(d) * gain;
	}
	erL *= erGain;
	erR *= erGain;
	wetL += erL;
	wetR += erR;

	wetL = outputTilt[0].process(wetL, tiltL * 0.90f);
	wetR = outputTilt[1].process(wetR, tiltR * 0.90f);
	wetL += diffuseSmooth * 0.045f * (outputTilt[0].low - wetL);
	wetR += diffuseSmooth * 0.045f * (outputTilt[1].low - wetR);

	float dryGain = std::cos(mixSmooth * PI * 0.5f);
	float wetGain = std::sin(mixSmooth * PI * 0.5f);
	float outL = dryL * dryGain + wetL * wetGain;
	float outR = dryR * dryGain + wetR * wetGain;

	outL = compressor[0].process(outL, sampleRate);
	outR = compressor[1].process(outR, sampleRate);
	outL = softLimit(outL);
	outR = softLimit(outR);

	out.l = outL;
	out.r = outR;

	float env = std::max(std::fabs(outL), std::fabs(outR));
	env = env / (1.f + env * 0.35f);
	status.size = sizeSmooth;
	status.plexus = plexusSmooth;
	status.decay = decaySmooth;
	status.diffuse = diffuseSmooth;
	status.color = colorSmooth;
	status.couple = coupleSmooth;
	status.skew = skew;
	status.skewMode = c.skewMode;
	status.sizeMs = 5.f * scaleL;
	status.echoMs = chainDelayL * 1000.f;
	status.rt60 = rt60Range;
	status.envelope = env;
	status.wetL = wetL;
	status.wetR = wetR;
	status.activePaths = std::max(1, (int) std::round((1.f - pL) * 8.f));
	status.send = c.send;
}

} // namespace tapefield
