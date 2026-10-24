#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include "dsp/JumblerEngine.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) { return std::isfinite(x); }

static void settle(JumblerEngine& e, JumblerControls& c, JumblerOutputs& o, int n = 2000) {
	for (int i = 0; i < n; ++i)
		e.process(c, o);
}

static void testIdentity() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	for (int i = 0; i < 6; ++i)
		c.in[i] = 0.1f * (float) (i + 1);
	settle(e, c, o);
	for (int i = 0; i < 6; ++i)
		CHECK(std::fabs(o.out[i] - c.in[i]) < 1e-4f);
	CHECK(e.status.primary == 0);
}

static void testRotateSteps() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.rotateKnob = 1.f / 6.f;
	c.in[0] = 1.f;
	settle(e, c, o);
	CHECK(std::fabs(o.out[5] - 1.f) < 1e-4f);
	for (int i = 0; i < 5; ++i)
		CHECK(std::fabs(o.out[i]) < 1e-4f);
	CHECK(e.status.primary == 5);

	JumblerEngine e2;
	e2.prepare(48000.f);
	JumblerControls c2;
	JumblerOutputs o2;
	c2.rotateKnob = 2.f / 6.f;
	c2.in[0] = 1.f;
	settle(e2, c2, o2);
	CHECK(std::fabs(o2.out[4] - 1.f) < 1e-4f);

	JumblerEngine e3;
	e3.prepare(48000.f);
	JumblerControls c3;
	JumblerOutputs o3;
	c3.rotateKnob = -1.f / 6.f;
	c3.in[0] = 1.f;
	settle(e3, c3, o3);
	CHECK(std::fabs(o3.out[1] - 1.f) < 1e-4f);
	CHECK(e3.status.primary == 1);
}

static void testExtremes() {
	for (float r : {1.f, -1.f}) {
		JumblerEngine e;
		e.prepare(48000.f);
		JumblerControls c;
		JumblerOutputs o;
		c.rotateKnob = r;
		c.radiateKnob = 1.f;
		for (int i = 0; i < 6; ++i)
			c.in[i] = 0.5f;
		settle(e, c, o);
		for (int i = 0; i < 6; ++i)
			CHECK(std::fabs(o.out[i]) < 1e-4f);
		CHECK(e.status.primary == -1);
	}
}

static void testRadiate() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.rotateKnob = 0.f;
	c.radiateKnob = 0.25f;
	c.in[0] = 1.f;
	settle(e, c, o);
	CHECK(o.out[0] > 0.2f);
	CHECK(o.out[1] > 0.1f);
	CHECK(o.out[5] > 0.1f);
	CHECK(o.out[2] < 1e-4f);
	CHECK(o.out[3] < 1e-4f);
	CHECK(o.out[4] < 1e-4f);

	JumblerEngine e2;
	e2.prepare(48000.f);
	JumblerControls c2;
	JumblerOutputs o2;
	c2.rotateKnob = 0.f;
	c2.radiateKnob = 1.f;
	c2.in[0] = 1.f;
	settle(e2, c2, o2);
	float sum = 0.f;
	for (int i = 0; i < 6; ++i) {
		CHECK(o2.out[i] > 1e-4f);
		sum += o2.out[i];
	}
	CHECK(std::fabs(sum - 1.f) < 1e-4f);
}

static void testGainSum() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.rotateKnob = 0.2f;
	c.radiateKnob = 0.7f;
	for (int in = 0; in < 6; ++in) {
		for (int i = 0; i < 6; ++i)
			c.in[i] = (i == in) ? 1.f : 0.f;
		settle(e, c, o, 500);
		float sum = 0.f;
		for (int i = 0; i < 6; ++i)
			sum += o.out[i];
		CHECK(std::fabs(sum - 1.f) < 1e-4f);
	}
}

static void testOneToSixAndSixToOne() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.rotateKnob = 0.f;
	c.radiateKnob = 1.f;
	c.in[0] = 1.f;
	settle(e, c, o);
	CHECK(o.out[0] > 0.1f);
	CHECK(o.out[1] > 0.1f);
	CHECK(o.out[2] > 0.1f);
	CHECK(o.out[3] > 0.1f);
	CHECK(o.out[4] > 0.1f);
	CHECK(o.out[5] > 0.1f);

	for (int i = 0; i < 6; ++i)
		c.in[i] = 0.1f;
	settle(e, c, o);
	CHECK(std::fabs(o.out[0] - 0.1f) < 0.01f);
}

static void testCV() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.rotateKnob = 0.f;
	c.rotateCv = 10.f / 6.f;
	c.rotateAtt = 1.f;
	c.in[0] = 1.f;
	settle(e, c, o);
	CHECK(std::fabs(o.out[5] - 1.f) < 1e-3f);
	CHECK(e.status.primary == 5);

	JumblerEngine e2;
	e2.prepare(48000.f);
	JumblerControls c2;
	JumblerOutputs o2;
	c2.rotateKnob = 0.f;
	c2.radiateKnob = 0.f;
	c2.radiateCv = 5.f;
	c2.radiateAtt = 1.f;
	c2.in[0] = 1.f;
	settle(e2, c2, o2);
	CHECK(o2.out[1] > 0.1f);
	CHECK(o2.out[5] > 0.1f);
}

static void testLedStatus() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.in[0] = 0.5f;
	settle(e, c, o);
	CHECK(e.status.outputLevel[0] > 0.1f);
	CHECK(e.status.outputSign[0] == 1);
	c.in[0] = -0.5f;
	settle(e, c, o);
	CHECK(e.status.outputSign[0] == -1);
}

static void testAudioRateCV() {
	JumblerEngine e;
	e.prepare(48000.f);
	JumblerControls c;
	JumblerOutputs o;
	c.in[0] = 0.5f;
	c.rotateAtt = 1.f;
	for (int i = 0; i < 48000; ++i) {
		float ph = std::fmod((float) i * 1000.f / 48000.f, 1.f);
		c.rotateCv = 5.f * std::sin(6.2831853f * ph);
		e.process(c, o);
		for (int k = 0; k < 6; ++k)
			CHECK(finite(o.out[k]));
	}
}

static void testSampleRates() {
	for (int sr : {44100, 96000}) {
		JumblerEngine e;
		e.prepare((float) sr);
		JumblerControls c;
		JumblerOutputs o;
		c.in[2] = 0.7f;
		for (int i = 0; i < sr / 2; ++i)
			e.process(c, o);
		CHECK(std::fabs(o.out[2] - 0.7f) < 1e-3f);
	}
}

int main() {
	testIdentity();
	testRotateSteps();
	testExtremes();
	testRadiate();
	testGainSum();
	testOneToSixAndSixToOne();
	testCV();
	testLedStatus();
	testAudioRateCV();
	testSampleRates();
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return 1;
	}
	std::cout << "jumbleweave tests passed\n";
	return 0;
}
