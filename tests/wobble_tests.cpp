#include <cmath>
#include <iostream>

#include "dsp/WobbleEngine.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) { return std::isfinite(x); }

static void testClockRange() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	WobbleOutputs o;
	c.speed = 0.f;
	e.process(c, o);
	CHECK(e.status.clockHz < 0.02f);
	c.speed = 1.f;
	e.process(c, o);
	CHECK(e.status.clockHz > 150.f);
}

static void testSampleHold() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	WobbleOutputs o;
	c.speed = 1.f;
	c.egoId = 1.f;
	for (int i = 0; i < 48000; ++i)
		e.process(c, o);
	CHECK(e.status.sampleCount > 100);
	CHECK(e.status.stepped > 0.f);
	CHECK(finite(o.steppedCv));
}

static void testExternalClockAndFreeze() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	WobbleOutputs o;
	c.speed = 0.f;
	c.externalClockConnected = true;
	c.egoId = 1.f;
	for (int i = 0; i < 48000; ++i) {
		c.externalClock = ((i / 2400) % 2) ? 10.f : 0.f;
		e.process(c, o);
	}
	CHECK(e.status.sampleCount > 5);
	uint32_t before = e.status.sampleCount;
	c.disturb = true;
	for (int i = 0; i < 48000; ++i)
		e.process(c, o);
	CHECK(e.status.sampleCount <= before + 1);
	CHECK(e.status.frozen);
}

static void testWoggleAndAudio() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	WobbleOutputs o;
	c.speed = 1.f;
	c.egoId = 0.7f;
	c.woggle = 0.0f;
	float wmin = 1.f, wmax = 0.f;
	for (int i = 0; i < 48000 * 2; ++i) {
		e.process(c, o);
		CHECK(finite(o.steppedCv));
		CHECK(finite(o.smoothCv));
		CHECK(finite(o.woggleCv));
		CHECK(finite(o.smoothVco));
		CHECK(finite(o.ringMod));
		CHECK(finite(o.woggleVco));
		CHECK(finite(o.burst));
		wmin = std::min(wmin, o.woggleCv);
		wmax = std::max(wmax, o.woggleCv);
	}
	CHECK(wmax > wmin + 0.1f);
	CHECK(std::fabs(o.smoothVco) <= 5.01f);
	CHECK(std::fabs(o.woggleVco) <= 5.01f);
}

static void testEgoRange() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	WobbleOutputs o;
	c.speed = 1.f;
	c.egoId = 0.f;
	for (int i = 0; i < 24000; ++i)
		e.process(c, o);
	CHECK(o.steppedCv < 0.01f);
}

int main() {
	testClockRange();
	testSampleHold();
	testExternalClockAndFreeze();
	testWoggleAndAudio();
	testEgoRange();
	if (failures) {
		std::cerr << failures << " Wobbleweave test(s) failed\n";
		return 1;
	}
	std::cout << "All Wobbleweave tests passed\n";
	return 0;
}
