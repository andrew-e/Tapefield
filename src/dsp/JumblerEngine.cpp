#include "JumblerEngine.hpp"

#include <algorithm>

namespace tapefield {

namespace {
inline float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}
} // namespace

JumblerEngine::JumblerEngine() {
	sampleRate = 48000.f;
	prepared = false;
	smoothRotate = 0.f;
	smoothRadiate = 0.f;
	smoothCoeff = 0.f;
	levelDecay = 0.f;
	for (int o = 0; o < JUMBLER_CHANNELS; ++o)
		for (int i = 0; i < JUMBLER_CHANNELS; ++i)
			gains[o][i] = (o == i) ? 1.f : 0.f;
	updateMatrix(0.f, 0.f);
}

int JumblerEngine::wrap(int i) {
	i %= JUMBLER_CHANNELS;
	if (i < 0)
		i += JUMBLER_CHANNELS;
	return i;
}

void JumblerEngine::prepare(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	prepared = true;
	smoothCoeff = 1.f - std::exp(-1.f / (0.0005f * sampleRate));
	levelDecay = std::exp(-1.f / (0.08f * sampleRate));
	reset();
}

void JumblerEngine::setSampleRate(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	smoothCoeff = 1.f - std::exp(-1.f / (0.0005f * sampleRate));
	levelDecay = std::exp(-1.f / (0.08f * sampleRate));
}

void JumblerEngine::reset() {
	smoothRotate = 0.f;
	smoothRadiate = 0.f;
	for (int o = 0; o < JUMBLER_CHANNELS; ++o) {
		for (int i = 0; i < JUMBLER_CHANNELS; ++i)
			gains[o][i] = (o == i) ? 1.f : 0.f;
		status.outputLevel[o] = 0.f;
		status.outputSign[o] = 0;
	}
	status = JumblerStatus();
	updateMatrix(0.f, 0.f);
}

void JumblerEngine::updateMatrix(float rotate, float radiate) {
	float k = rotate * 6.f;
	float fade = clampf(6.f - std::fabs(k), 0.f, 1.f);
	float radius = radiate * 3.f;

	float kernel[7];
	float kernelSum = 0.f;
	for (int d = -3; d <= 3; ++d) {
		float w = 1.f - std::fabs((float) d) / (radius + 1.f);
		if (w < 0.f)
			w = 0.f;
		kernel[d + 3] = w;
		kernelSum += w;
	}
	if (kernelSum > 0.f) {
		float inv = 1.f / kernelSum;
		for (int d = 0; d < 7; ++d)
			kernel[d] *= inv;
	}

	for (int in = 0; in < JUMBLER_CHANNELS; ++in) {
		float x = (float) in - k;
		int base = (int) std::floor(x);
		float frac = x - (float) base;
		float dist[JUMBLER_CHANNELS] = {};
		dist[wrap(base)] += (1.f - frac) * fade;
		dist[wrap(base + 1)] += frac * fade;

		for (int out = 0; out < JUMBLER_CHANNELS; ++out) {
			float g = 0.f;
			for (int d = -3; d <= 3; ++d) {
				int src = wrap(out - d);
				g += dist[src] * kernel[d + 3];
			}
			gains[out][in] = g;
		}
	}

	status.rotate = rotate;
	status.radiate = radiate;
	status.primary = -1;
	if (fade > 1e-4f) {
		int p = (int) std::floor(-k + 0.5f);
		status.primary = wrap(p);
	}
}

void JumblerEngine::process(const JumblerControls& c, JumblerOutputs& out) {
	if (!prepared)
		prepare(sampleRate);

	smoothRotate += (c.rotateKnob - smoothRotate) * smoothCoeff;
	smoothRadiate += (c.radiateKnob - smoothRadiate) * smoothCoeff;

	float rotate = clampf(smoothRotate + c.rotateAtt * c.rotateCv / 10.f, -1.f, 1.f);
	float radiate = clampf(smoothRadiate + c.radiateAtt * c.radiateCv / 10.f, 0.f, 1.f);
	updateMatrix(rotate, radiate);

	for (int o = 0; o < JUMBLER_CHANNELS; ++o) {
		float sum = 0.f;
		for (int i = 0; i < JUMBLER_CHANNELS; ++i)
			sum += gains[o][i] * c.in[i];
		out.out[o] = sum;

		float a = std::fabs(sum);
		if (!std::isfinite(a))
			a = 0.f;
		status.outputLevel[o] = std::max(a, status.outputLevel[o] * levelDecay);
		if (a > 1e-4f)
			status.outputSign[o] = sum >= 0.f ? 1 : -1;
		else
			status.outputSign[o] = 0;
	}
}

} // namespace tapefield
