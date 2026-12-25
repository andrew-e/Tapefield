#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <vector>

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


static PlexusControls wetOnly() {
	PlexusControls c;
	c.level = 0.75f;
	c.mix = 1.f;
	c.size = 0.5f;
	c.plexus = 0.f;
	c.decay = 0.45f;
	c.diffuse = 0.f;
	c.color = 0.55f;
	c.send = true;
	c.leftConnected = true;
	c.rightConnected = true;
	return c;
}

static void impulse(PlexusControls c, int n, std::vector<float>& L, std::vector<float>& R, float amp = 0.5f) {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusIO in, out;
	for (int i = 0; i < 24000; ++i)
		e.process(c, in, out);
	L.assign(n, 0.f);
	R.assign(n, 0.f);
	for (int i = 0; i < n; ++i) {
		in.l = i == 0 ? amp : 0.f;
		in.r = 0.f;
		e.process(c, in, out);
		L[i] = out.l;
		R[i] = out.r;
	}
}

static float rt60(const std::vector<float>& L, const std::vector<float>& R) {
	int n = (int) L.size();
	std::vector<double> edc(n);
	double s = 0.0;
	for (int i = n - 1; i >= 0; --i) {
		s += L[i] * L[i] + R[i] * R[i];
		edc[i] = s;
	}
	int i5 = -1, i35 = -1;
	for (int i = 0; i < n; ++i) {
		double db = 10.0 * std::log10(edc[i] / edc[0] + 1e-30);
		if (i5 < 0 && db <= -5.0)
			i5 = i;
		if (db <= -35.0) {
			i35 = i;
			break;
		}
	}
	if (i5 < 0 || i35 < 0)
		return -1.f;
	return 2.f * (i35 - i5) / 48000.f;
}

// Decay time must not change as Weave sweeps from dense to echoes, or with Link.
static void testDecayFlatAcrossWeaveAndLink() {
	std::vector<float> L, R;
	float lo = 1e9f, hi = 0.f;
	for (float p : {0.f, 0.35f, 0.5f, 0.65f, 0.85f}) {
		PlexusControls c = wetOnly();
		c.plexus = p;
		impulse(c, 48000 * 6, L, R);
		float t = rt60(L, R);
		lo = std::min(lo, t);
		hi = std::max(hi, t);
	}
	CHECK(lo > 0.f && hi / lo < 1.15f);
	lo = 1e9f;
	hi = 0.f;
	for (float cp : {0.f, 0.5f, 1.f}) {
		PlexusControls c = wetOnly();
		c.couple = cp;
		impulse(c, 48000 * 6, L, R);
		float t = rt60(L, R);
		lo = std::min(lo, t);
		hi = std::max(hi, t);
	}
	CHECK(lo > 0.f && hi / lo < 1.1f);
}

// Bright Color must never keep the network ringing.
static void testColorStable() {
	std::vector<float> L, R;
	for (float col : {0.f, 1.f}) {
		for (float p : {0.f, 1.f}) {
			PlexusControls c = wetOnly();
			c.color = col;
			c.decay = 0.85f;
			c.plexus = p;
			impulse(c, 48000 * 9, L, R, 0.1f);
			double s = 0.0;
			for (int i = 48000 * 8; i < 48000 * 9; ++i)
				s += L[i] * L[i];
			CHECK(10.0 * std::log10(s / 48000.0 + 1e-30) < -60.0);
		}
	}
}

// Echo side: the number of audible repeats depends on Decay, not on Size.
static void testRepeatsIndependentOfSize() {
	std::vector<float> L, R;
	int lo = 1000, hi = 0;
	for (float sz : {0.1f, 0.5f, 0.9f}) {
		PlexusControls c = wetOnly();
		c.plexus = 1.f;
		c.size = sz;
		impulse(c, 48000 * 12, L, R);
		float pk = 0.f;
		for (float v : L)
			pk = std::max(pk, std::fabs(v));
		int count = 0;
		bool above = false;
		for (float v : L) {
			bool a = std::fabs(v) > pk * 0.01f;
			if (a && !above)
				count++;
			above = a;
		}
		lo = std::min(lo, count);
		hi = std::max(hi, count);
	}
	CHECK(lo >= 5 && hi - lo <= 3);
}

// Mix fully dry is exactly the input; CV Out is a smooth envelope.
static void testDryAndEnvelope() {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusControls c = wetOnly();
	c.mix = 0.f;
	PlexusIO in, out;
	double err = 0.0;
	for (int i = 0; i < 48000; ++i) {
		in.l = in.r = std::sin(2.f * 3.14159265f * 100.f * i / 48000.f);
		e.process(c, in, out);
		if (i > 24000)
			err = std::max(err, (double) std::fabs(out.l - in.l));
	}
	CHECK(err < 1e-4);

	PlexusEngine e2;
	e2.prepare(48000.f);
	c = wetOnly();
	float mn = 1e9f, mx = -1e9f;
	for (int i = 0; i < 48000 * 3; ++i) {
		in.l = in.r = std::sin(2.f * 3.14159265f * 100.f * i / 48000.f);
		e2.process(c, in, out);
		if (i > 48000 * 2) {
			mn = std::min(mn, e2.status.envelope);
			mx = std::max(mx, e2.status.envelope);
		}
	}
	CHECK((mx - mn) * 8.f < 0.2f);
	CHECK(mx > 0.05f);
}

// Infinite Decay holds its level instead of running away.
static void testInfiniteDecayHolds() {
	for (float p : {0.f, 1.f}) {
		PlexusEngine e;
		e.prepare(48000.f);
		PlexusControls c = wetOnly();
		c.decay = 1.f;
		c.plexus = p;
		PlexusIO in, out;
		double s1 = 0.0, s10 = 0.0;
		for (int i = 0; i < 48000 * 11; ++i) {
			in.l = in.r = (i < 2400) ? 0.5f * std::sin(2.f * 3.14159265f * 300.f * i / 48000.f) : 0.f;
			e.process(c, in, out);
			if (i > 48000 && i < 48000 * 2)
				s1 += out.l * out.l;
			if (i > 48000 * 10)
				s10 += out.l * out.l;
		}
		CHECK(s1 > 0.0);
		CHECK(std::fabs(10.0 * std::log10(s10 / s1)) < 3.0);
	}
}

// Send toggles without clicks.
static void testSendRamp() {
	PlexusEngine e;
	e.prepare(48000.f);
	PlexusControls c = wetOnly();
	c.decay = 0.f;
	PlexusIO in, out;
	float prev = 0.f, mx = 0.f;
	for (int i = 0; i < 48000; ++i) {
		c.send = (i / 4800) % 2 == 0;
		in.l = in.r = 0.5f * std::sin(2.f * 3.14159265f * 220.f * i / 48000.f);
		e.process(c, in, out);
		if (i > 24000)
			mx = std::max(mx, std::fabs(out.l - prev));
		prev = out.l;
	}
	CHECK(mx < 2.f * 0.5f * 2.f * 3.14159265f * 220.f / 48000.f);
}

// Wild: hits deal the path lengths again; the network stays bounded and
// returns exactly to its plain delays at zero.
static void testWild() {
	for (float sr : {44100.f, 96000.f}) {
		PlexusEngine e;
		e.prepare(sr);
		PlexusControls c;
		c.mix = 1.f;
		c.size = 1.f;
		c.decay = 1.f;
		c.leftConnected = c.rightConnected = true;
		PlexusIO in, out;
		auto run = [&](float wild, float seconds) {
			c.wild = wild;
			float peak = 0.f;
			for (int i = 0; i < (int) (sr * seconds); ++i) {
				int k = i % (int) (sr * 0.31f);
				float env = std::exp(-(float) k / (0.03f * sr));
				in.l = 0.8f * env * std::sin(2.f * 3.14159265f * 330.f * i / sr);
				in.r = 0.7f * env * std::sin(2.f * 3.14159265f * 247.f * i / sr);
				e.process(c, in, out);
				if (!finite(out.l) || !finite(out.r))
					return 1e9f;
				peak = std::max(peak, std::max(std::fabs(out.l), std::fabs(out.r)));
			}
			return peak;
		};
		run(0.f, 1.f);
		float plain[8];
		for (int i = 0; i < 8; ++i)
			plain[i] = e.delays[0][i];
		CHECK(!e.shaping);
		CHECK(run(1.f, 6.f) < 1.6f);
		float moved = 0.f;
		for (int i = 0; i < 8; ++i)
			moved = std::max(moved, std::fabs(e.delays[0][i] / plain[i] - 1.f));
		CHECK(moved > 0.05f);
		run(0.f, 1.5f);
		CHECK(!e.shaping);
		for (int i = 0; i < 8; ++i)
			CHECK(e.delays[0][i] == plain[i]);
	}
}

int main() {
	testStability();
	testInfiniteDecay();
	testNormalizing();
	testPlexusAndSkew();
	testDecayFlatAcrossWeaveAndLink();
	testColorStable();
	testRepeatsIndependentOfSize();
	testDryAndEnvelope();
	testInfiniteDecayHolds();
	testSendRamp();
	testWild();
	if (failures) {
		std::cerr << failures << " Plexweave test(s) failed\n";
		return 1;
	}
	std::cout << "All Plexweave tests passed\n";
	return 0;
}
