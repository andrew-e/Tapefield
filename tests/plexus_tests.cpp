#include <cmath>
#include <iostream>

#include "dsp/PlexusEngine.hpp"

using namespace tapefield;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) {
	return std::isfinite(x);
}

static void testStability() {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusControls c;
	c.level = 0.75f;
	c.mix = 1.f;
	c.size = 0.5f;
	c.plexus = 0.f;
	c.decay = 0.4f;
	c.diffuse = 0.2f;
	c.color = 0.55f;
	c.send = true;
	c.leftConnected = true;
	c.rightConnected = true;

	PlexusIO in;
	in.l = 1.f;
	PlexusIO out;
	float peak = 0.f;
	for (int i = 0; i < 48000 * 2; ++i) {
		in.l = i == 0 ? 1.f : 0.f;
		e.process(c, in, out);
		CHECK(finite(out.l));
		CHECK(finite(out.r));
		peak = std::max(peak, std::fabs(out.l));
	}
	CHECK(peak > 0.001f);
	CHECK(peak < 10.f);
}

static void testInfiniteDecay() {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusControls c;
	c.level = 0.75f;
	c.mix = 1.f;
	c.size = 1.f;
	c.plexus = 1.f;
	c.decay = 1.f;
	c.diffuse = 0.5f;
	c.color = 0.55f;
	c.send = true;
	c.leftConnected = true;
	c.rightConnected = true;

	PlexusIO in;
	PlexusIO out;
	float peak = 0.f;
	for (int i = 0; i < 48000 * 4; ++i) {
		in.l = (i < 64) ? 0.5f : 0.f;
		in.r = in.l;
		e.process(c, in, out);
		CHECK(finite(out.l));
		CHECK(finite(out.r));
		peak = std::max(peak, std::fabs(out.l));
	}
	CHECK(peak < 10.f);
	CHECK(peak > 0.0001f);
}

static void testNormalizing() {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusControls c;
	c.level = 0.75f;
	c.mix = 1.f;
	c.size = 0.5f;
	c.plexus = 0.f;
	c.decay = 0.3f;
	c.send = true;
	c.leftConnected = false;
	c.rightConnected = true;

	PlexusIO in;
	in.r = 1.f;
	PlexusIO out;
	float energy = 0.f;
	for (int i = 0; i < 24000; ++i) {
		in.r = i == 0 ? 1.f : 0.f;
		e.process(c, in, out);
		energy += std::fabs(out.l) + std::fabs(out.r);
	}
	CHECK(energy > 0.001f);
	CHECK(finite(energy));
}

static void testPlexusAndSkew() {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusControls c;
	c.level = 0.75f;
	c.mix = 1.f;
	c.size = 0.6f;
	c.plexus = 1.f;
	c.decay = 0.5f;
	c.send = true;
	c.leftConnected = true;
	c.rightConnected = true;
	c.skew = 0.25f;
	c.skewMode = 1;

	PlexusIO in;
	in.l = 1.f;
	in.r = 1.f;
	PlexusIO out;
	for (int i = 0; i < 48000; ++i) {
		in.l = i == 0 ? 1.f : 0.f;
		in.r = in.l;
		e.process(c, in, out);
	}
	CHECK(e.status.activePaths >= 1);
	CHECK(e.status.echoMs > 1.f);
	CHECK(e.status.sizeMs > 0.f);
}

int main() {
	testStability();
	testInfiniteDecay();
	testNormalizing();
	testPlexusAndSkew();
	if (failures) {
		std::cerr << failures << " Plexweave test(s) failed\n";
		return 1;
	}
	std::cout << "All Plexweave tests passed\n";
	return 0;
}
