#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

#include "dsp/QuadPeakEngine.hpp"
#include "dsp/StateVariableFilter.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) { return std::isfinite(x); }

static float knobForHz(float hz) {
	return std::log(hz / 20.f) / std::log(2.f) / 10.f;
}

static float rms(const std::vector<float>& v) {
	double s = 0.0;
	for (size_t i = 0; i < v.size(); ++i)
		s += (double) v[i] * v[i];
	return (float) std::sqrt(s / std::max<size_t>(1, v.size()));
}

static float correlation(const std::vector<float>& a, const std::vector<float>& b) {
	size_t n = std::min(a.size(), b.size());
	double sa = 0.0, sb = 0.0, sab = 0.0;
	for (size_t i = 0; i < n; ++i) {
		sa += a[i] * a[i];
		sb += b[i] * b[i];
		sab += a[i] * b[i];
	}
	return (float) (sab / std::sqrt(std::max(1e-12, sa * sb)));
}

static void testSVFResponse() {
	const float sr = 48000.f;
	const float fc = 1000.f;
	StateVariableFilter svf;
	float g = std::tan(3.14159265358979323846f * fc / sr);
	const float k = 1.41421356f;
	auto sineRms = [&](float hz) {
		svf.reset();
		float phase = 0.f;
		float inc = hz / sr;
		double sum = 0.0;
		int n = 48000;
		for (int i = 0; i < n; ++i) {
			phase += inc;
			if (phase >= 1.f) phase -= 1.f;
			float x = std::sin(6.2831853f * phase);
			float lp, bp, hp;
			svf.process(x, g, k, lp, bp, hp);
			if (i > 24000)
				sum += (double) lp * lp;
		}
		return (float) std::sqrt(sum / 24000.0) * 1.41421356f;
	};
	float atCut = sineRms(fc);
	float at2 = sineRms(2.f * fc);
	float at4 = sineRms(4.f * fc);
	CHECK(atCut > 0.65f && atCut < 0.75f);
	CHECK(at2 > 0.20f && at2 < 0.28f);
	CHECK(at4 > 0.05f && at4 < 0.08f);
	// 12 dB/oct: each octave above cutoff should drop about 4x.
	CHECK(at2 / at4 > 3.0f && at2 / at4 < 5.0f);
}

static void testQBehavior() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(1000.f);
	c.radL = 0.f;
	c.radR = 0.f;
	c.level = 0.8f;
	c.inL = 0.f;
	c.inR = 0.f;
	QuadfilterOutputs o;
	auto measure = [&](float q) {
		c.q = q;
		float phase = 0.f;
		float inc = 1000.f / 48000.f;
		std::vector<float> bp;
		for (int i = 0; i < 48000; ++i) {
			phase += inc;
			if (phase >= 1.f) phase -= 1.f;
			c.inL = 0.5f * std::sin(6.2831853f * phase);
			c.inR = c.inL;
			e.process(c, o);
			if (i > 24000)
				bp.push_back(o.bpL);
		}
		return rms(bp);
	};
	float zero = measure(0.25f);
	float zeroGain = e.status.peakGain[0];
	float high = measure(0.65f);
	float highGain = e.status.peakGain[0];
	float negative = measure(0.0f);
	float negativeGain = e.status.peakGain[0];
	CHECK(high > zero * 1.3f);
	CHECK(negative < zero);
	CHECK(highGain > zeroGain * 4.f);
	CHECK(negativeGain < zeroGain);
	CHECK(finite(high));
}

static void testNoSelfOscillation() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(120.f);
	c.q = 1.f;
	c.level = 0.5f;
	c.inL = 0.f;
	c.inR = 0.f;
	QuadfilterOutputs o;
	std::vector<float> tail;
	for (int i = 0; i < 48000 * 2; ++i) {
		e.process(c, o);
		if (i > 48000)
			tail.push_back(o.lpL);
	}
	CHECK(rms(tail) < 1e-4f);
	// An impulse should ring and then decay.
	std::vector<float> ping;
	for (int i = 0; i < 48000; ++i) {
		c.inL = (i == 0) ? 1.f : 0.f;
		c.inR = c.inL;
		e.process(c, o);
		ping.push_back(o.lpL);
	}
	float early = rms(std::vector<float>(ping.begin() + 100, ping.begin() + 1000));
	float late = rms(std::vector<float>(ping.begin() + 36000, ping.end()));
	CHECK(early > 0.001f);
	CHECK(late < early * 0.1f);
}

static void testRadiate() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(1000.f);
	c.q = 0.6f;
	QuadfilterOutputs o;
	c.radL = 0.f;
	c.radR = 0.f;
	for (int i = 0; i < 100; ++i)
		e.process(c, o);
	CHECK(std::fabs(e.status.peakHz[0] / 1000.f - 1.f) < 0.02f);
	CHECK(std::fabs(e.status.peakHz[1] / 1000.f - 1.f) < 0.02f);
	c.radL = 1.f;
	c.radR = 0.5f;
	for (int i = 0; i < 100; ++i)
		e.process(c, o);
	CHECK(std::fabs(e.status.peakHz[0] / 250.f - 1.f) < 0.03f);
	CHECK(std::fabs(e.status.peakHz[1] / 4000.f - 1.f) < 0.03f);
	CHECK(std::fabs(e.status.peakHz[2] / 500.f - 1.f) < 0.03f);
	CHECK(std::fabs(e.status.peakHz[3] / 2000.f - 1.f) < 0.03f);
}

static void testStereoFromMono() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(800.f);
	c.q = 0.65f;
	c.level = 0.8f;
	c.radL = 0.2f;
	c.radR = 0.85f;
	c.lpRightConnected = true;
	QuadfilterOutputs o;
	uint32_t rng = 0x12345678u;
	std::vector<float> l, r;
	for (int i = 0; i < 48000; ++i) {
		rng = rng * 1664525u + 1013904223u;
		float x = ((float) (rng & 0xffff) / 32768.f) - 1.f;
		c.inL = 0.4f * x;
		c.inR = c.inL; // mono normalled to right
		e.process(c, o);
		if (i > 12000) {
			l.push_back(o.lpL);
			r.push_back(o.lpR);
		}
	}
	float corrWide = correlation(l, r);
	CHECK(corrWide < 0.95f);

	QuadPeakEngine e2;
	e2.prepare(48000.f);
	c.radL = 0.5f;
	c.radR = 0.5f;
	l.clear();
	r.clear();
	rng = 0x12345678u;
	for (int i = 0; i < 48000; ++i) {
		rng = rng * 1664525u + 1013904223u;
		float x = ((float) (rng & 0xffff) / 32768.f) - 1.f;
		c.inL = 0.4f * x;
		c.inR = c.inL;
		e2.process(c, o);
		if (i > 12000) {
			l.push_back(o.lpL);
			r.push_back(o.lpR);
		}
	}
	float corrMono = correlation(l, r);
	CHECK(corrMono > 0.995f);
}

static void testOutputNormalizing() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(500.f);
	c.q = 0.6f;
	c.level = 0.8f;
	c.radL = 0.5f;
	c.radR = 0.5f;
	c.inL = 0.2f;
	c.inR = c.inL;
	QuadfilterOutputs o;
	c.lpRightConnected = true;
	std::vector<float> two;
	for (int i = 0; i < 12000; ++i) {
		e.process(c, o);
		if (i > 6000) two.push_back(o.lpL);
	}
	c.lpRightConnected = false;
	std::vector<float> four;
	for (int i = 0; i < 12000; ++i) {
		e.process(c, o);
		if (i > 6000) four.push_back(o.lpL);
	}
	CHECK(rms(four) > rms(two) * 1.5f);
}

static void testLevelVCA() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(1000.f);
	c.q = 0.25f;
	c.radL = 0.f;
	c.radR = 0.f;
	c.level = 0.5f;
	c.levelCvConnected = true;
	c.levelCv = 0.f;
	QuadfilterOutputs o;
	float phase = 0.f;
	auto measure = [&]() {
		std::vector<float> v;
		for (int i = 0; i < 24000; ++i) {
			phase += 1000.f / 48000.f;
			if (phase >= 1.f) phase -= 1.f;
			c.inL = 0.5f * std::sin(6.2831853f * phase);
			c.inR = c.inL;
			e.process(c, o);
			if (i > 12000) v.push_back(o.lpL);
		}
		return rms(v);
	};
	float closed = measure();
	c.levelCv = 5.f;
	float unity = measure();
	c.levelCv = 10.f;
	float driven = measure();
	CHECK(closed < 1e-4f);
	CHECK(unity > 0.01f);
	CHECK(driven > unity * 1.5f);
}

static void testSmilePass() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(1000.f);
	c.radL = 0.f;
	c.radR = 0.f;
	c.level = 0.8f;
	c.inL = 0.f;
	c.inR = 0.f;
	QuadfilterOutputs o;
	auto measure = [&](float q) {
		c.q = q;
		float phase = 0.f;
		std::vector<float> v;
		for (int i = 0; i < 24000; ++i) {
			phase += 1000.f / 48000.f;
			if (phase >= 1.f) phase -= 1.f;
			c.inL = 0.5f * std::sin(6.2831853f * phase);
			c.inR = c.inL;
			e.process(c, o);
			if (i > 12000) v.push_back(o.spL);
		}
		return rms(v);
	};
	float notch = measure(0.25f);
	float peak = measure(0.75f);
	CHECK(peak > notch * 2.f);
}

static void testWildcards() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	e.wildcardMode = 1; // cutoff only
	QuadfilterControls c;
	c.freq = knobForHz(500.f);
	c.q = 0.6f;
	c.radL = 0.5f;
	c.radR = 0.5f;
	QuadfilterOutputs o;
	c.wildR = 0.f;
	for (int i = 0; i < 100; ++i)
		e.process(c, o);
	float upperBefore = e.status.peakHz[1];
	c.wildR = 5.f;
	for (int i = 0; i < 100; ++i)
		e.process(c, o);
	float upperAfter = e.status.peakHz[1];
	CHECK(upperAfter > upperBefore * 1.5f);
	c.wildR = 0.f;
	c.wildL = 0.f;
	for (int i = 0; i < 100; ++i)
		e.process(c, o);
	float lowerBefore = e.status.peakHz[0];
	c.wildL = 5.f;
	for (int i = 0; i < 100; ++i)
		e.process(c, o);
	float lowerAfter = e.status.peakHz[0];
	CHECK(lowerAfter > lowerBefore * 1.1f);
	// Audio-rate wildcard must stay finite.
	e.wildcardMode = 0;
	for (int i = 0; i < 48000; ++i) {
		float ph = fmodf((float) i * 0.02f, 1.f);
		c.wildL = 5.f * std::sin(6.2831853f * ph);
		c.wildR = c.wildL;
		e.process(c, o);
		CHECK(finite(o.lpL));
	}
}

static void testSampleRates() {
	for (int sr : {44100, 96000}) {
		QuadPeakEngine e;
		e.prepare((float) sr);
		QuadfilterControls c;
		c.freq = knobForHz(1000.f);
		c.q = 0.7f;
		c.radL = 0.4f;
		c.radR = 0.7f;
		c.level = 0.7f;
		QuadfilterOutputs o;
		for (int i = 0; i < sr; ++i) {
			float ph = fmodf((float) i * 220.f / (float) sr, 1.f);
			c.inL = 0.4f * std::sin(6.2831853f * ph);
			c.inR = c.inL;
			e.process(c, o);
			CHECK(finite(o.lpL));
			CHECK(finite(o.spR));
		}
	}
}

int main() {
	testSVFResponse();
	testQBehavior();
	testNoSelfOscillation();
	testRadiate();
	testStereoFromMono();
	testOutputNormalizing();
	testLevelVCA();
	testSmilePass();
	testWildcards();
	testSampleRates();
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return 1;
	}
	std::cout << "quadfilterweave tests passed\n";
	return 0;
}
