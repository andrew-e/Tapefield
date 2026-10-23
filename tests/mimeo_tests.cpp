#include <cmath>
#include <iostream>

#include "dsp/MimeoEngine.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) { return std::isfinite(x); }

static void settle(MimeoEngine& e, MimeoControls c, int samples = 24000) {
	MimeoOutputs o;
	c.audioL = 0.f;
	c.audioR = 0.f;
	for (int i = 0; i < samples; ++i)
		e.process(c, MimeoOutputs(), o);
}

static void testZones() {
	const float lo[8] = {1.3f, 20.4f, 81.6f, 163.3f, 326.5f, 653.1f, 1306.f, 2612.f};
	const float hi[8] = {20.4f, 81.6f, 326.5f, 653.1f, 1306.f, 2612.f, 5225.f, 41796.f};
	for (int z = 0; z < 8; ++z) {
		MimeoEngine e;
		e.prepare(48000.f);
		MimeoControls c;
		c.zone = z / 7.f;
		c.rate = 0.f;
		c.repeats = 0.2f;
		settle(e, c);
		CHECK(e.status.delayMs >= lo[z] * 0.75f);
		CHECK(e.status.delayMs <= (z == 7 ? hi[z] * 1.02f : hi[z] * 1.30f));
		c.rate = 1.f;
		e.reset();
		settle(e, c);
		CHECK(e.status.delayMs >= lo[z] * 0.95f);
		CHECK(e.status.delayMs <= hi[z] * 1.05f);
	}
}

static void testImpulseAndFeedback() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c;
	c.zone = 2.f / 7.f;
	c.rate = 0.5f;
	c.repeats = 0.9f;
	c.mix = 1.f;
	c.halo = 0.2f;
	c.color = 0.75f;
	c.audioL = 1.f;
	c.audioR = 1.f;
	c.leftConnected = true;
	c.rightConnected = true;
	MimeoOutputs o;
	float peak = 0.f;
	for (int i = 0; i < 48000 * 3; ++i) {
		c.audioL = i == 10 ? 1.f : 0.f;
		c.audioR = c.audioL;
		e.process(c, MimeoOutputs(), o);
		CHECK(finite(o.l));
		CHECK(finite(o.r));
		peak = std::max(peak, std::fabs(o.l));
	}
	CHECK(peak > 0.001f);
	CHECK(peak < 5.f);
}

static void testMaxFeedback() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c;
	c.zone = 0.f;
	c.rate = 0.5f;
	c.repeats = 1.f;
	c.mix = 1.f;
	c.halo = 0.5f;
	c.color = 0.5f;
	c.leftConnected = true;
	c.rightConnected = true;
	MimeoOutputs o;
	float peak = 0.f;
	for (int i = 0; i < 48000 * 4; ++i) {
		c.audioL = i < 64 ? 0.5f : 0.f;
		c.audioR = c.audioL;
		e.process(c, MimeoOutputs(), o);
		CHECK(finite(o.l));
		CHECK(finite(o.r));
		peak = std::max(peak, std::fabs(o.l));
	}
	CHECK(peak < 5.f);
}

static void testHoldFlipTempo() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c;
	c.zone = 3.f / 7.f;
	c.rate = 0.4f;
	c.repeats = 0.6f;
	c.mix = 1.f;
	c.leftConnected = true;
	c.rightConnected = true;
	c.audioL = 0.5f;
	c.audioR = 0.5f;
	MimeoOutputs o;
	for (int i = 0; i < 24000; ++i) {
		e.process(c, MimeoOutputs(), o);
		CHECK(finite(o.l));
	}
	c.hold = true;
	for (int i = 0; i < 12000; ++i) {
		e.process(c, MimeoOutputs(), o);
		CHECK(finite(o.l));
		CHECK(finite(o.rate));
	}
	c.hold = false;
	c.flip = true;
	for (int i = 0; i < 12000; ++i) {
		e.process(c, MimeoOutputs(), o);
		CHECK(finite(o.l));
	}
	c.flip = false;
	c.tempoConnected = true;
	for (int i = 0; i < 12000; ++i) {
		c.tempo = ((i / 2400) % 2) ? 8.f : 0.f;
		e.process(c, MimeoOutputs(), o);
		CHECK(finite(o.l));
	}
}

int main() {
	testZones();
	testImpulseAndFeedback();
	testMaxFeedback();
	testHoldFlipTempo();
	if (failures) {
		std::cerr << failures << " Mimeoweave test(s) failed\n";
		return 1;
	}
	std::cout << "All Mimeoweave tests passed\n";
	return 0;
}
