#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <vector>

#include "dsp/WobbleEngine.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) { return std::isfinite(x); }

static float settledClock(float speed, float atten, bool cvConnected = false, float cv = 0.f) {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	c.speed = speed;
	c.speedAtten = atten;
	c.speedCvConnected = cvConnected;
	c.speedCv = cv;
	WobbleOutputs o;
	for (int i = 0; i < 9600; ++i)
		e.process(c, o);
	return e.status.clockHz;
}

// Knob alone: about one cycle per minute to about 40 Hz. The Speed CV input is
// normalled to +8 V, so the amount control alone pushes the top to ~200 Hz.
static void testClockRange() {
	float lo = settledClock(0.f, 0.f);
	CHECK(lo > 0.014f && lo < 0.02f);
	float hi = settledClock(1.f, 0.f);
	CHECK(hi > 35.f && hi < 45.f);
	float boosted = settledClock(1.f, 1.f);
	CHECK(boosted > 180.f && boosted < 220.f);
	// Patched CV at 0 V removes the normalled boost.
	float patched = settledClock(1.f, 1.f, true, 0.f);
	CHECK(patched > 35.f && patched < 45.f);
}

static std::vector<float> collectSamples(float egoId, float speed, uint32_t seed, int seconds = 60) {
	WobbleEngine e;
	e.prepare(48000.f);
	e.seed(seed);
	WobbleControls c;
	c.speed = speed;
	c.egoId = egoId;
	WobbleOutputs o;
	std::vector<float> st;
	for (long i = 0; i < 48000L * seconds; ++i) {
		e.process(c, o);
		CHECK(finite(o.steppedCv));
		if (e.status.sampleTick)
			st.push_back(o.steppedCv);
	}
	return st;
}

// Spread fully clockwise gives full-range values.
static void testFullRange() {
	std::vector<float> st = collectSamples(1.f, 0.9f, 1234u);
	CHECK(st.size() > 500);
	std::sort(st.begin(), st.end());
	CHECK(st[st.size() / 100] < 0.8f);
	CHECK(st[st.size() * 99 / 100] > 9.2f);
}

// Spread counterclockwise makes values cluster: successive samples are
// correlated (rho ~ 1 - spread) and the spread shrinks.
static void testClustering() {
	auto stats = [](const std::vector<float>& v, double& sd, double& rho) {
		double m = 0;
		for (float x : v) m += x;
		m /= v.size();
		double var = 0, cov = 0;
		for (size_t i = 0; i < v.size(); ++i) {
			var += (v[i] - m) * (v[i] - m);
			if (i)
				cov += (v[i] - m) * (v[i - 1] - m);
		}
		sd = std::sqrt(var / v.size());
		rho = cov / var;
	};
	double sdFull, rhoFull, sdNarrow, rhoNarrow;
	stats(collectSamples(1.f, 0.9f, 99u), sdFull, rhoFull);
	stats(collectSamples(0.3f, 0.9f, 99u), sdNarrow, rhoNarrow);
	CHECK(sdNarrow < sdFull * 0.6);
	CHECK(rhoNarrow > 0.55 && rhoNarrow < 0.85);
	CHECK(std::fabs(rhoFull) < 0.25);
}

// Two instances with different seeds must not produce the same sequence, and a
// sample-rate change must not reset state.
static void testSeedingAndRateChange() {
	WobbleEngine a, b;
	a.prepare(48000.f);
	b.prepare(48000.f);
	a.seed(1u);
	b.seed(2u);
	WobbleControls c;
	c.speed = 0.9f;
	c.egoId = 1.f;
	WobbleOutputs oa, ob;
	int same = 0, total = 0;
	for (int i = 0; i < 48000 * 4; ++i) {
		a.process(c, oa);
		b.process(c, ob);
		if (i > 4800) {
			total++;
			if (oa.steppedCv == ob.steppedCv)
				same++;
		}
	}
	CHECK(same < total / 100);
	float before = oa.steppedCv;
	a.setSampleRate(96000.f);
	a.process(c, oa);
	CHECK(std::fabs(oa.steppedCv - before) < 0.01f || a.status.sampleTick);
}

// Holding: no new samples, and the held value only leaks by millivolts.
static void testExternalClockAndHold() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	c.speed = 0.f;
	c.externalClockConnected = true;
	c.egoId = 1.f;
	WobbleOutputs o;
	for (int i = 0; i < 48000; ++i) {
		c.externalClock = ((i / 2400) % 2) ? 10.f : 0.f;
		e.process(c, o);
	}
	CHECK(e.status.sampleCount >= 9 && e.status.sampleCount <= 11);
	uint32_t before = e.status.sampleCount;
	c.disturb = true;
	e.process(c, o);
	float held = o.steppedCv;
	for (int i = 0; i < 48000 * 10; ++i) {
		c.externalClock = ((i / 2400) % 2) ? 10.f : 0.f;
		e.process(c, o);
	}
	CHECK(e.status.sampleCount == before + 1);
	CHECK(e.status.frozen);
	CHECK(std::fabs(o.steppedCv - held) < 0.03f);
}

// A slow sine into the clock input must not double-trigger (Schmitt trigger).
static void testSchmittClock() {
	WobbleEngine e;
	e.prepare(48000.f);
	WobbleControls c;
	c.externalClockConnected = true;
	WobbleOutputs o;
	for (int i = 0; i < 48000 * 10; ++i) {
		c.externalClock = 1.f + 0.7f * std::sin(2.f * 3.14159265f * (float) i / 48000.f) + 0.01f * (float) ((int) (((unsigned) i * 7919u) % 13u) - 6);
		e.process(c, o);
	}
	CHECK(e.status.sampleCount >= 9 && e.status.sampleCount <= 11);
}

// The Wobble CV is a separate loop voltage: it differs from Smooth and
// overshoots more when the loop is fast.
static void testWobbleLoop() {
	float overshoot[2];
	int idx = 0;
	for (float w : {0.f, 1.f}) {
		WobbleEngine e;
		e.prepare(48000.f);
		WobbleControls c;
		c.speed = 0.f;
		c.egoId = 0.f;
		c.egoConnected = true;
		c.ego = 3.f;
		c.woggle = w;
		WobbleOutputs o;
		c.disturb = true;
		e.process(c, o);
		c.disturb = false;
		for (int i = 0; i < 48000 * 8; ++i)
			e.process(c, o);
		float before = o.woggleCv;
		c.ego = 7.f;
		c.disturb = true;
		e.process(c, o);
		c.disturb = false;
		float mn = 1e9f;
		for (int i = 0; i < 48000 * 6; ++i) {
			e.process(c, o);
			mn = std::min(mn, o.woggleCv);
		}
		float after = o.woggleCv;
		CHECK(after < before - 0.5f); // Stepped up -> Wobble range up -> loop voltage down
		overshoot[idx++] = (after - mn) / (before - after);
	}
	CHECK(overshoot[0] > 0.08f);
	CHECK(overshoot[0] > overshoot[1] + 0.05f);
}

static void testAudioAndRanges() {
	WobbleEngine e;
	e.prepare(48000.f);
	e.seed(5u);
	WobbleControls c;
	c.speed = 1.f;
	c.egoId = 0.7f;
	c.woggle = 0.0f;
	WobbleOutputs o;
	float wmin = 10.f, wmax = 0.f;
	int bursts = 0;
	float prevBurst = 0.f;
	for (int i = 0; i < 48000 * 4; ++i) {
		e.process(c, o);
		CHECK(finite(o.steppedCv) && finite(o.smoothCv) && finite(o.woggleCv));
		CHECK(finite(o.smoothVco) && finite(o.ringMod) && finite(o.woggleVco) && finite(o.burst));
		CHECK(std::fabs(o.smoothVco) <= 5.01f);
		CHECK(std::fabs(o.woggleVco) <= 5.6f);
		CHECK(std::fabs(o.ringMod) <= 5.6f);
		CHECK(o.woggleCv >= 0.f && o.woggleCv <= 10.f);
		wmin = std::min(wmin, o.woggleCv);
		wmax = std::max(wmax, o.woggleCv);
		if (o.burst > 5.f && prevBurst < 5.f)
			bursts++;
		prevBurst = o.burst;
	}
	CHECK(wmax > wmin + 1.f);
	// Burst gates are clock-synced: never more rising edges than clock cycles.
	CHECK(bursts > 4 && bursts <= 4 * 41);
}

// Wild: the Wobble CV bends the internal clock. The clock stays regular at
// zero, spreads as Wild goes up, and is regular again afterwards.
static void testWild() {
	auto spread = [](WobbleEngine& e, float wild, int seconds) {
		WobbleControls c;
		c.speed = 0.7f;
		c.wild = wild;
		WobbleOutputs o;
		std::vector<double> gaps;
		int last = -1;
		bool prev = false;
		for (int i = 0; i < 48000 * seconds; ++i) {
			e.process(c, o);
			CHECK(finite(o.steppedCv) && finite(o.smoothCv) && finite(o.woggleCv));
			bool high = o.clock > 5.f;
			if (high && !prev && i > 24000) {
				if (last >= 0)
					gaps.push_back(i - last);
				last = i;
			}
			prev = high;
		}
		double mean = 0.0, var = 0.0;
		for (double g : gaps)
			mean += g / gaps.size();
		for (double g : gaps)
			var += (g - mean) * (g - mean) / gaps.size();
		return std::sqrt(var) / mean;
	};
	WobbleEngine e;
	e.prepare(48000.f);
	e.seed(5);
	CHECK(spread(e, 0.f, 30) < 0.001);
	double quarter = spread(e, WILD_DEFAULT, 30);
	double full = spread(e, 1.f, 30);
	CHECK(quarter > 0.03 && quarter < 0.2);
	CHECK(full > 0.2 && full > 2.0 * quarter);
	CHECK(spread(e, 0.f, 30) < 0.001);
	CHECK(spread(e, NAN, 30) < 0.001);
}

int main() {
	testClockRange();
	testFullRange();
	testClustering();
	testSeedingAndRateChange();
	testExternalClockAndHold();
	testSchmittClock();
	testWobbleLoop();
	testAudioAndRanges();
	testWild();
	if (failures) {
		std::cerr << failures << " Wobbleweave test(s) failed\n";
		return 1;
	}
	std::cout << "All Wobbleweave tests passed\n";
	return 0;
}
