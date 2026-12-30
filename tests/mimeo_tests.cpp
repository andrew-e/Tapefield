#include <algorithm>
#include <cmath>
#include <initializer_list>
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


static MimeoControls monoWet() {
	MimeoControls c;
	c.leftConnected = true;
	c.mix = 1.f;
	c.repeats = 0.f;
	c.halo = 0.f;
	c.color = 0.8f;
	c.zone = 0.43f;
	c.rate = 0.5f;
	return c;
}

// Rate Out fires once per repeat, not constantly.
static void testRateOut() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c = monoWet();
	MimeoOutputs o;
	int rises = 0, high = 0;
	float prev = 0.f;
	for (int i = 0; i < 96000; ++i) {
		e.process(c, MimeoOutputs(), o);
		if (o.rate > 4.f && prev < 4.f)
			rises++;
		if (o.rate > 4.f)
			high++;
		prev = o.rate;
	}
	float expected = 2.f * 1000.f / e.status.delayMs;
	CHECK(std::fabs(rises - expected) <= 1.5f);
	CHECK(high < 96000 / 5);
}

// Color and Smear are heard on the output even with Repeats at zero.
static void testColorAndSmearOnOutput() {
	auto rms1k = [](float color, float halo) {
		MimeoEngine e;
		e.prepare(48000.f);
		MimeoControls c = monoWet();
		c.color = color;
		c.halo = halo;
		MimeoOutputs o;
		double s = 0.0;
		for (int i = 0; i < 96000; ++i) {
			c.audioL = 0.5f * std::sin(2.f * 3.14159265f * 1000.f * i / 48000.f);
			e.process(c, MimeoOutputs(), o);
			if (i >= 48000)
				s += o.l * o.l;
		}
		return std::sqrt(s / 48000.0);
	};
	double neutral = rms1k(0.8f, 0.f);
	double dark = rms1k(0.f, 0.f);
	CHECK(std::fabs(neutral - 0.3536) < 0.005);
	CHECK(20.0 * std::log10(neutral / dark) > 15.0);

	// Smear decorrelates a mono input.
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c = monoWet();
	c.halo = 1.f;
	c.zone = 0.3f;
	MimeoOutputs o;
	double diff = 0.0;
	for (int i = 0; i < 48000; ++i) {
		c.audioL = i == 10 ? 1.f : 0.f;
		e.process(c, MimeoOutputs(), o);
		diff += (o.l - o.r) * (o.l - o.r);
	}
	CHECK(diff > 0.05);
}

// Doppler CV is 1 V/oct in Zone 0 with +V = higher pitch (shorter delay).
static void testDopplerCv() {
	float d[3];
	int k = 0;
	for (float v : {0.f, 1.f, -1.f}) {
		MimeoEngine e;
		e.prepare(48000.f);
		MimeoControls c = monoWet();
		c.zone = 0.05f;
		c.microRate = v;
		MimeoOutputs o;
		for (int i = 0; i < 24000; ++i)
			e.process(c, MimeoOutputs(), o);
		d[k++] = e.status.delayMs;
	}
	CHECK(std::fabs(d[1] / d[0] - 0.5f) < 0.005f);
	CHECK(std::fabs(d[2] / d[0] - 2.f) < 0.01f);
}

// Clockwise Rate is faster both free-running and clocked.
static void testRateDirection() {
	float freeMs[2], clockMs[2];
	for (int k = 0; k < 2; ++k) {
		MimeoEngine e;
		e.prepare(48000.f);
		MimeoControls c = monoWet();
		c.rate = k == 0 ? 0.1f : 0.9f;
		MimeoOutputs o;
		for (int i = 0; i < 48000; ++i)
			e.process(c, MimeoOutputs(), o);
		freeMs[k] = e.status.delayMs;
		c.tempoConnected = true;
		for (int i = 0; i < 48000 * 4; ++i) {
			c.tempo = (i % 24000) < 1000 ? 5.f : 0.f;
			e.process(c, MimeoOutputs(), o);
		}
		clockMs[k] = e.status.delayMs;
		CHECK(e.status.tempo);
	}
	CHECK(freeMs[1] < freeMs[0]);
	CHECK(clockMs[1] < clockMs[0]);
}

// A slow 0.25 Hz clock is accepted.
static void testSlowTempo() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c = monoWet();
	c.tempoConnected = true;
	c.rate = 0.55f;
	MimeoOutputs o;
	for (int i = 0; i < 48000 * 9; ++i) {
		c.tempo = (i % 192000) < 2000 ? 5.f : 0.f;
		e.process(c, MimeoOutputs(), o);
	}
	CHECK(e.status.tempo);
}

// Engaging Skew without touching Rate leaves L == R; moving Rate splits them.
static void testSkew() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c = monoWet();
	c.rate = 0.8f;
	MimeoOutputs o;
	for (int i = 0; i < 48000; ++i)
		e.process(c, MimeoOutputs(), o);
	c.skewOn = true;
	for (int i = 0; i < 24000; ++i)
		e.process(c, MimeoOutputs(), o);
	CHECK(std::fabs(e.cur[0].delay - e.cur[1].delay) < 1.0);
	c.rate = 1.f;
	for (int i = 0; i < 48000; ++i)
		e.process(c, MimeoOutputs(), o);
	CHECK(e.cur[1].delay > e.cur[0].delay * 1.5);
	double sep = e.cur[1].delay / e.cur[0].delay;
	c.skewOn = false;
	for (int i = 0; i < 24000; ++i)
		e.process(c, MimeoOutputs(), o);
	CHECK(std::fabs(e.cur[1].delay / e.cur[0].delay - sep) < 0.05 * sep);
}

// Hold never reads ahead of the frozen write head.
static void testHoldWindow() {
	for (float rep : {0.f, 0.4f, 1.f}) {
		MimeoEngine e;
		e.prepare(48000.f);
		MimeoControls c = monoWet();
		c.zone = 0.6f;
		c.repeats = rep;
		MimeoOutputs o;
		for (int i = 0; i < 48000 * 2; ++i)
			e.process(c, MimeoOutputs(), o);
		c.hold = true;
		for (int i = 0; i < 48000 * 3; ++i) {
			e.process(c, MimeoOutputs(), o);
			CHECK(e.holdStartOff[0] - e.holdLen[0] >= -0.5);
		}
	}
}

// Self-oscillation from the noise floor near the top of Repeats; decays below.
static void testSelfOscillation() {
	auto level = [](float rep) {
		MimeoEngine e;
		e.prepare(48000.f);
		MimeoControls c = monoWet();
		c.leftConnected = false;
		c.repeats = rep;
		c.zone = 0.3f;
		MimeoOutputs o;
		double s = 0.0;
		for (int i = 0; i < 48000 * 12; ++i) {
			e.process(c, MimeoOutputs(), o);
			if (i > 48000 * 10)
				s += o.l * o.l;
			CHECK(std::fabs(o.l) < 2.01f);
		}
		return std::sqrt(s / (48000.0 * 2.0));
	};
	CHECK(level(0.6f) < 0.001);
	CHECK(level(1.f) > 0.1);
}

// Wild: repeats are misheard as musical multiples of the repeat time. Short
// (pitched) repeats and Hold are left alone, and zero brings the time back.
static void testWild() {
	MimeoEngine e;
	e.prepare(48000.f);
	MimeoControls c;
	c.zone = 0.3f;
	c.repeats = 0.8f;
	c.mix = 1.f;
	c.leftConnected = c.rightConnected = true;
	MimeoOutputs o;
	double plain = 0.0;
	int plainTicks = 0, otherTicks = 0;
	auto run = [&](float wild, float seconds) {
		c.wild = wild;
		plainTicks = otherTicks = 0;
		for (int i = 0; i < (int) (48000 * seconds); ++i) {
			float env = std::exp(-(float) (i % 21000) / 2000.f);
			c.audioL = c.audioR = 0.6f * env * std::sin(2.f * 3.14159265f * 300.f * i / 48000.f);
			e.process(c, MimeoOutputs(), o);
			CHECK(finite(o.l) && finite(o.r) && std::fabs(o.l) < 2.01f);
			(std::fabs(e.cur[0].delay - plain) < 2.0 ? plainTicks : otherTicks)++;
		}
	};
	run(0.f, 1.f);
	plain = e.cur[0].delay;
	run(1.f, 20.f);
	CHECK(otherTicks > plainTicks);
	run(WILD_DEFAULT, 40.f);
	CHECK(otherTicks > 0 && plainTicks > 2 * otherTicks); // a bit wild: mostly in time
	run(0.f, 1.f);
	CHECK(e.mishear[0] == 1.0 && e.mishear[1] == 1.0);
	CHECK(std::fabs(e.cur[0].delay - plain) < 1.0);
	run(NAN, 1.f);
	CHECK(e.mishear[0] == 1.0);
	// Hold keeps its loop.
	c.hold = true;
	run(1.f, 5.f);
	CHECK(otherTicks == 0);
	c.hold = false;
	// Zone 0 is a pitch.
	c.zone = 0.f;
	run(0.f, 1.f);
	run(1.f, 5.f);
	CHECK(e.mishear[0] == 1.0 && e.mishear[1] == 1.0);
}

// Below its take-off point (about 2:00) Repeats always dies away, at every
// Color: no resonance of the filter may build up into a whistle of its own.
static void testColorDoesNotTakeOff() {
	const float zones[2] = {0.05f, 0.45f};
	for (float zone : zones) {
		for (int i = 0; i <= 20; ++i) {
			MimeoEngine e;
			e.noiseFloor = 2;
			e.prepare(44100.f);
			MimeoControls c;
			c.zone = zone;
			c.rate = 0.5f;
			c.mix = 1.f;
			c.color = i / 20.f;
			c.repeats = 0.66f;
			c.leftConnected = c.rightConnected = true;
			MimeoOutputs out;
			uint32_t seed = 7;
			float early = 0.f, late = 0.f;
			const int N = 44100 * 12;
			for (int k = 0; k < N; ++k) {
				seed = seed * 1664525u + 1013904223u;
				c.audioL = c.audioR = k < 4410 ? 0.3f * ((int32_t) seed / 2147483648.f) : 0.f;
				e.process(c, MimeoOutputs(), out);
				if (k < 44100)
					early = std::max(early, std::fabs(out.l));
				if (k > N - 22050)
					late = std::max(late, std::fabs(out.l));
			}
			CHECK(early > 0.05f);
			CHECK(late < 0.1f * early);
		}
	}
}

int main() {
	testColorDoesNotTakeOff();
	testZones();
	testImpulseAndFeedback();
	testMaxFeedback();
	testHoldFlipTempo();
	testRateOut();
	testColorAndSmearOnOutput();
	testDopplerCv();
	testRateDirection();
	testSlowTempo();
	testSkew();
	testHoldWindow();
	testSelfOscillation();
	testWild();
	if (failures) {
		std::cerr << failures << " Mimeoweave test(s) failed\n";
		return 1;
	}
	std::cout << "All Mimeoweave tests passed\n";
	return 0;
}
