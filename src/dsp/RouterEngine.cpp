#include "RouterEngine.hpp"

#include <algorithm>
#include <cstdlib>

namespace tapefield {

namespace {
inline float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

// Window of one Rotate position: flat top of width p, linear ramps that
// overlap the neighbouring windows so adjacent positions always sum to 1.
inline float window(float x, float p) {
	float a = std::fabs(x);
	return clampf((1.f - 0.5f * p - a) / (1.f - p), 0.f, 1.f);
}
} // namespace

constexpr int RouterEngine::MAX_SHIFT;
constexpr float RouterEngine::KNOB_SMOOTH_SECONDS;
constexpr float RouterEngine::LED_DECAY_SECONDS;
constexpr float RouterEngine::PLATEAU;
constexpr float RouterEngine::PLATEAU_BLEND;

RouterEngine::RouterEngine() {
	sampleRate = 48000.f;
	prepared = false;
	cleanSteps = true;
	smoothRotate = 0.f;
	smoothBlend = 0.f;
	smoothCoeff = 0.f;
	levelDecay = 0.f;
	lastRotate = 0.f;
	lastBlend = 0.f;
	lastClean = true;
	matrixValid = false;
	for (int d = 0; d < ROUTER_CHANNELS; ++d)
		coeff[d] = d == 0 ? 1.f : 0.f;
}

void RouterEngine::prepare(float rate) {
	setSampleRate(rate);
	prepared = true;
	smoothRotate = 0.f;
	smoothBlend = 0.f;
	matrixValid = false;
	status = RouterStatus();
}

void RouterEngine::setSampleRate(float rate) {
	sampleRate = rate > 1000.f ? rate : 48000.f;
	smoothCoeff = 1.f - std::exp(-1.f / (KNOB_SMOOTH_SECONDS * sampleRate));
	levelDecay = std::exp(-1.f / (LED_DECAY_SECONDS * sampleRate));
}

void RouterEngine::reset() {
	for (int o = 0; o < ROUTER_CHANNELS; ++o) {
		status.outputPos[o] = 0.f;
		status.outputNeg[o] = 0.f;
	}
}

void RouterEngine::computeCoefficients(float rotate, float blend, bool cleanSteps, float out[ROUTER_CHANNELS], int* primaryOut) {
	rotate = clampf(rotate, -1.f, 1.f);
	blend = clampf(blend, 0.f, 1.f);
	float k = rotate * (float) (MAX_SHIFT + 1);

	// Rotate: weights of the two nearest shifts; shifts beyond +-5 are "off".
	float p = cleanSteps ? PLATEAU * std::max(0.f, 1.f - blend / PLATEAU_BLEND) : 0.f;
	int sLo = (int) std::floor(k);
	float wLo = std::abs(sLo) <= MAX_SHIFT ? window(k - (float) sLo, p) : 0.f;
	float wHi = std::abs(sLo + 1) <= MAX_SHIFT ? window(k - (float) (sLo + 1), p) : 0.f;

	float pre[ROUTER_CHANNELS] = {};
	// Input i reaches output i + shift.
	pre[wrap(sLo)] += wLo;
	pre[wrap(sLo + 1)] += wHi;

	// Blend: weight per circular distance 0..3 (the opposite output once).
	float r = blend * 3.f;
	float wd[4];
	for (int d = 0; d <= 3; ++d)
		wd[d] = clampf(r + 1.f - (float) d, 0.f, 1.f);
	float norm = wd[0] + 2.f * wd[1] + 2.f * wd[2] + wd[3];
	float ker[ROUTER_CHANNELS];
	for (int d = 0; d < ROUTER_CHANNELS; ++d)
		ker[d] = wd[std::min(d, ROUTER_CHANNELS - d)] / norm;

	for (int d = 0; d < ROUTER_CHANNELS; ++d) {
		float g = 0.f;
		for (int e = 0; e < ROUTER_CHANNELS; ++e)
			g += pre[e] * ker[wrap(d - e)];
		out[d] = g;
	}

	if (primaryOut) {
		int primary = -1;
		if (wLo + wHi > 1e-4f) {
			int s = wHi > wLo ? sLo + 1 : sLo;
			s = std::max(-MAX_SHIFT, std::min(MAX_SHIFT, s));
			primary = wrap(s);
		}
		*primaryOut = primary;
	}
}

void RouterEngine::updateControls(const RouterControls& c) {
	if (!prepared)
		prepare(sampleRate);

	smoothRotate += (clampf(c.rotateKnob, -1.f, 1.f) - smoothRotate) * smoothCoeff;
	smoothBlend += (clampf(c.blendKnob, 0.f, 1.f) - smoothBlend) * smoothCoeff;

	// A non-finite CV term is ignored rather than poisoning every gain.
	float rotCv = c.rotateAtt * c.rotateCv * 0.1f;
	float blendCv = c.blendAtt * c.blendCv * 0.1f;
	if (!std::isfinite(rotCv))
		rotCv = 0.f;
	if (!std::isfinite(blendCv))
		blendCv = 0.f;
	float rotate = clampf(smoothRotate + rotCv, -1.f, 1.f);
	float blend = clampf(smoothBlend + blendCv, 0.f, 1.f);

	status.rotate = rotate;
	status.blend = blend;
	if (matrixValid && rotate == lastRotate && blend == lastBlend && cleanSteps == lastClean)
		return;
	matrixValid = true;
	lastRotate = rotate;
	lastBlend = blend;
	lastClean = cleanSteps;
	computeCoefficients(rotate, blend, cleanSteps, coeff, &status.primary);
}

void RouterEngine::mix(const float* in, float* out) const {
	for (int o = 0; o < ROUTER_CHANNELS; ++o) {
		float sum = 0.f;
		for (int i = 0; i < ROUTER_CHANNELS; ++i)
			sum += coeff[wrap(o - i)] * in[i];
		out[o] = sum;
	}
}

void RouterEngine::process(const RouterControls& c, RouterOutputs& out) {
	updateControls(c);
	mix(c.in, out.out);
	for (int o = 0; o < ROUTER_CHANNELS; ++o) {
		float v = out.out[o];
		if (!std::isfinite(v))
			v = 0.f;
		float pos = v > 0.f ? v : 0.f;
		float neg = v < 0.f ? -v : 0.f;
		status.outputPos[o] = std::max(pos, status.outputPos[o] * levelDecay);
		status.outputNeg[o] = std::max(neg, status.outputNeg[o] * levelDecay);
	}
}

} // namespace tapefield
