#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

#include "dsp/RouterEngine.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static const float SR = 48000.f;

// Settle by time: ten knob time constants.
static void settle(RouterEngine& e, RouterControls& c, RouterOutputs& o, float seconds = 0.06f) {
	int n = (int) (seconds * e.sampleRate);
	for (int i = 0; i < n; ++i)
		e.process(c, o);
}

static float g(float rotate, float blend, int out, int in, bool clean = true) {
	float co[ROUTER_CHANNELS];
	RouterEngine::computeCoefficients(rotate, blend, clean, co, nullptr);
	return co[RouterEngine::wrap(out - in)];
}

static int primaryAt(float rotate, float blend) {
	float co[ROUTER_CHANNELS];
	int p = -2;
	RouterEngine::computeCoefficients(rotate, blend, true, co, &p);
	return p;
}

static void testIdentity() {
	RouterEngine e;
	e.prepare(SR);
	RouterControls c;
	RouterOutputs o;
	for (int i = 0; i < 6; ++i)
		c.in[i] = 0.1f * (float) (i + 1);
	settle(e, c, o);
	for (int i = 0; i < 6; ++i)
		CHECK(std::fabs(o.out[i] - c.in[i]) < 1e-5f);
	CHECK(e.status.primary == 0);
}

static void testRotateDirection() {
	// Clockwise: input 1 moves up through outputs 2..6, then beyond output 6.
	for (int s = 1; s <= 5; ++s) {
		float r = (float) s / 6.f;
		CHECK(std::fabs(g(r, 0.f, s, 0) - 1.f) < 1e-6f);
		CHECK(primaryAt(r, 0.f) == s);
		// Every input moves by the same amount.
		CHECK(std::fabs(g(r, 0.f, (3 + s) % 6, 3) - 1.f) < 1e-6f);
	}
	// Counterclockwise mirrors it: input 1 to output 6, 5, ...
	for (int s = 1; s <= 5; ++s) {
		float r = -(float) s / 6.f;
		CHECK(std::fabs(g(r, 0.f, 6 - s, 0) - 1.f) < 1e-6f);
		CHECK(primaryAt(r, 0.f) == 6 - s);
	}
}

static void testCleanSteps() {
	// Each position has a clean region (+-0.25 step) at Blend 0.
	float r = 1.2f / 6.f;
	CHECK(std::fabs(g(r, 0.f, 1, 0) - 1.f) < 1e-6f);
	CHECK(g(r, 0.f, 2, 0) < 1e-6f);
	// Halfway is an even split.
	r = 1.5f / 6.f;
	CHECK(std::fabs(g(r, 0.f, 1, 0) - 0.5f) < 1e-5f);
	CHECK(std::fabs(g(r, 0.f, 2, 0) - 0.5f) < 1e-5f);
	// The continuous option crossfades across the whole step.
	r = 1.2f / 6.f;
	CHECK(std::fabs(g(r, 0.f, 1, 0, false) - 0.8f) < 1e-5f);
	CHECK(std::fabs(g(r, 0.f, 2, 0, false) - 0.2f) < 1e-5f);
	// With Blend the clean region shrinks: transitions get smoother.
	float a = g(1.2f / 6.f, 0.f, 2, 0);
	float b = g(1.2f / 6.f, 0.2f, 2, 0) + g(1.2f / 6.f, 0.2f, 1, 0) * 0.f;
	CHECK(b > a);
}

static void testBeyondIsOff() {
	// Past the last position the signal fades out; nothing returns to its own output.
	for (float k : {5.1f, 5.25f, 5.5f, 5.75f, 5.9f}) {
		for (float sign : {1.f, -1.f}) {
			float r = sign * k / 6.f;
			for (int i = 0; i < 6; ++i)
				CHECK(g(r, 0.f, i, i) < 1e-6f);
			float total = 0.f;
			for (int o = 0; o < 6; ++o)
				total += g(r, 0.f, o, 0, false);
			CHECK(std::fabs(total - (6.f - k)) < 1e-5f);
			// The blue LED stays on the last real position while fading, then goes off.
			int p = primaryAt(r, 0.f);
			CHECK(p == (sign > 0.f ? 5 : 1) || p == -1);
			if (k < 5.5f)
				CHECK(p == (sign > 0.f ? 5 : 1));
		}
	}
	for (float r : {1.f, -1.f}) {
		RouterEngine e;
		e.prepare(SR);
		RouterControls c;
		RouterOutputs o;
		c.rotateKnob = r;
		c.blendKnob = 1.f;
		for (int i = 0; i < 6; ++i)
			c.in[i] = 0.5f;
		settle(e, c, o, 0.2f);
		for (int i = 0; i < 6; ++i)
			CHECK(std::fabs(o.out[i]) < 1e-4f);
		CHECK(e.status.primary == -1);
	}
}

static void testBlend() {
	// Small Blend: only the neighbours.
	CHECK(g(0.f, 0.25f, 1, 0) > 0.1f);
	CHECK(g(0.f, 0.25f, 5, 0) > 0.1f);
	CHECK(g(0.f, 0.25f, 2, 0) < 1e-6f);
	CHECK(g(0.f, 0.25f, 3, 0) < 1e-6f);
	// Full Blend: every input in every output at equal level.
	for (int o = 0; o < 6; ++o)
		CHECK(std::fabs(g(0.f, 1.f, o, 0) - 1.f / 6.f) < 1e-6f);
	// The profile never rises with distance.
	for (float b = 0.f; b <= 1.f; b += 0.05f) {
		float d0 = g(0.f, b, 0, 0), d1 = g(0.f, b, 1, 0), d2 = g(0.f, b, 2, 0), d3 = g(0.f, b, 3, 0);
		CHECK(d0 >= d1 - 1e-6f && d1 >= d2 - 1e-6f && d2 >= d3 - 1e-6f);
		CHECK(std::fabs(g(0.f, b, 1, 0) - g(0.f, b, 5, 0)) < 1e-6f);
	}
}

static void testGainSum() {
	for (float r = -5.f / 6.f; r <= 5.f / 6.f; r += 0.037f) {
		for (float b = 0.f; b <= 1.f; b += 0.1f) {
			float total = 0.f;
			for (int o = 0; o < 6; ++o)
				total += g(r, b, o, 2);
			CHECK(std::fabs(total - 1.f) < 1e-5f);
		}
	}
}

static void testCV() {
	// 10/6 V with full amount moves one step.
	RouterEngine e;
	e.prepare(SR);
	RouterControls c;
	RouterOutputs o;
	c.rotateCv = 10.f / 6.f;
	c.rotateAtt = 1.f;
	c.in[0] = 1.f;
	settle(e, c, o);
	CHECK(std::fabs(o.out[1] - 1.f) < 1e-4f);
	CHECK(e.status.primary == 1);

	RouterEngine e2;
	e2.prepare(SR);
	RouterControls c2;
	RouterOutputs o2;
	c2.blendCv = 5.f;
	c2.blendAtt = 1.f;
	c2.in[0] = 1.f;
	settle(e2, c2, o2);
	CHECK(o2.out[1] > 0.1f);
	CHECK(o2.out[5] > 0.1f);

	// Non-finite CV is ignored.
	RouterEngine e3;
	e3.prepare(SR);
	RouterControls c3;
	RouterOutputs o3;
	c3.in[0] = 1.f;
	c3.rotateAtt = 1.f;
	c3.rotateCv = std::numeric_limits<float>::quiet_NaN();
	c3.blendAtt = 0.f;
	c3.blendCv = std::numeric_limits<float>::infinity();
	settle(e3, c3, o3);
	for (int i = 0; i < 6; ++i)
		CHECK(std::isfinite(o3.out[i]));
	CHECK(std::fabs(o3.out[0] - 1.f) < 1e-4f);
}

static void testSmoothKnobAndReset() {
	// A knob jump of one step glides over several milliseconds.
	RouterEngine e;
	e.prepare(SR);
	RouterControls c;
	RouterOutputs o;
	c.in[0] = 1.f;
	settle(e, c, o);
	c.rotateKnob = 1.f / 6.f;
	float prev = o.out[0];
	float maxStep = 0.f;
	for (int i = 0; i < (int) (0.05f * SR); ++i) {
		e.process(c, o);
		maxStep = std::max(maxStep, std::fabs(o.out[0] - prev));
		prev = o.out[0];
	}
	CHECK(maxStep < 0.02f);
	CHECK(o.out[1] > 0.99f);

	// Initialize: the module resets the knob to noon and the engine; no jump.
	e.reset();
	c.rotateKnob = 0.f;
	prev = o.out[1];
	maxStep = 0.f;
	for (int i = 0; i < (int) (0.05f * SR); ++i) {
		e.process(c, o);
		maxStep = std::max(maxStep, std::fabs(o.out[1] - prev));
		prev = o.out[1];
	}
	CHECK(maxStep < 0.02f);
	CHECK(o.out[0] > 0.99f);
}

static void testLedStatus() {
	RouterEngine e;
	e.prepare(SR);
	RouterControls c;
	RouterOutputs o;
	c.in[0] = 0.5f;
	settle(e, c, o);
	CHECK(e.status.outputPos[0] > 0.4f);
	CHECK(e.status.outputNeg[0] < 1e-6f);
	// Audio shows both polarities at once.
	for (int i = 0; i < 4800; ++i) {
		c.in[0] = 0.5f * std::sin(6.2831853f * 440.f * (float) i / SR);
		e.process(c, o);
	}
	CHECK(e.status.outputPos[0] > 0.3f);
	CHECK(e.status.outputNeg[0] > 0.3f);
}

static void testCacheMatchesFresh() {
	RouterEngine e;
	e.prepare(SR);
	RouterControls c;
	RouterOutputs o;
	std::srand(7);
	for (int step = 0; step < 200; ++step) {
		c.rotateKnob = (float) std::rand() / RAND_MAX * 2.f - 1.f;
		c.blendKnob = (float) std::rand() / RAND_MAX;
		c.rotateCv = (float) std::rand() / RAND_MAX * 10.f - 5.f;
		c.rotateAtt = (std::rand() % 2) ? 0.5f : 0.f;
		int n = std::rand() % 400;
		for (int i = 0; i < n; ++i)
			e.process(c, o);
		float fresh[ROUTER_CHANNELS];
		RouterEngine::computeCoefficients(e.status.rotate, e.status.blend, e.cleanSteps, fresh, nullptr);
		for (int d = 0; d < 6; ++d)
			CHECK(std::fabs(fresh[d] - e.coefficients()[d]) < 1e-6f);
	}
}

static void testAudioRateCV() {
	RouterEngine e;
	e.prepare(SR);
	RouterControls c;
	RouterOutputs o;
	c.in[0] = 0.5f;
	c.rotateAtt = 1.f;
	for (int i = 0; i < 48000; ++i) {
		float ph = std::fmod((float) i * 1000.f / SR, 1.f);
		c.rotateCv = 5.f * std::sin(6.2831853f * ph);
		e.process(c, o);
		for (int k = 0; k < 6; ++k)
			CHECK(std::isfinite(o.out[k]));
	}
}

static void testSampleRates() {
	for (int sr : {44100, 96000, 192000}) {
		RouterEngine e;
		e.prepare((float) sr);
		RouterControls c;
		RouterOutputs o;
		c.in[2] = 0.7f;
		settle(e, c, o);
		CHECK(std::fabs(o.out[2] - 0.7f) < 1e-4f);
	}
}

// Wild: outputs are swapped, never lost or doubled; swaps happen between hits,
// low settings stay mostly at home, and zero restores the plain routing.
static void testWild() {
	for (float amount : {0.f, WILD_DEFAULT, 1.f}) {
		RouterEngine e;
		e.prepare(SR);
		RouterControls c;
		RouterOutputs o;
		c.wild = amount;
		int home = 0, total = 0, swaps = 0;
		int order[ROUTER_CHANNELS] = {0, 1, 2, 3, 4, 5};
		for (int i = 0; i < 48000 * 120; ++i) {
			int step = i / 6000;
			bool gate = i % 6000 < 2400;
			for (int k = 0; k < ROUTER_CHANNELS; ++k)
				c.in[k] = gate && (step * (k + 2) + k) % 3 == 0 ? 2.f : 0.f;
			e.process(c, o);
			if (i % 6000 == 1200) {
				// In the middle of a gate each input is in exactly one output.
				float in = 0.f, out = 0.f;
				for (int k = 0; k < ROUTER_CHANNELS; ++k) {
					in += c.in[k];
					out += o.out[k];
					CHECK(o.out[k] == 0.f || o.out[k] == 2.f);
					home += e.outputOrder(k) == k;
					++total;
				}
				CHECK(std::fabs(in - out) < 1e-5f);
				CHECK(e.outputOrder(e.status.primary) == 0);
			}
			for (int k = 0; k < ROUTER_CHANNELS; ++k) {
				if (e.outputOrder(k) != order[k]) {
					order[k] = e.outputOrder(k);
					CHECK(!gate); // never cuts a gate in two
					++swaps;
				}
			}
		}
		float athome = (float) home / (float) total;
		if (amount == 0.f)
			CHECK(swaps == 0 && athome == 1.f);
		else if (amount < 0.5f)
			CHECK(swaps > 0 && athome > 0.6f && athome < 0.98f);
		else
			CHECK(swaps > 100 && athome < 0.4f);
		c.wild = std::numeric_limits<float>::quiet_NaN();
		for (int i = 0; i < 48000; ++i)
			e.process(c, o);
		for (int k = 0; k < ROUTER_CHANNELS; ++k)
			CHECK(e.outputOrder(k) == k);
	}
}

int main() {
	testIdentity();
	testRotateDirection();
	testCleanSteps();
	testBeyondIsOff();
	testBlend();
	testGainSum();
	testCV();
	testSmoothKnobAndReset();
	testLedStatus();
	testCacheMatchesFresh();
	testAudioRateCV();
	testSampleRates();
	testWild();
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return 1;
	}
	std::cout << "jumbleweave tests passed\n";
	return 0;
}
