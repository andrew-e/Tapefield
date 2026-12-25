#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <vector>

#include "dsp/Halfband.hpp"
#include "dsp/QuadPeakEngine.hpp"
#include "dsp/StateVariableFilter.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static const double TWO_PI = 6.283185307179586;

static float knobForHz(float hz) {
	return std::log(hz / 20.f) / std::log(2.f) / 10.f;
}

static float rms(const std::vector<float>& v) {
	double s = 0.0;
	for (size_t i = 0; i < v.size(); ++i)
		s += (double) v[i] * v[i];
	return (float) std::sqrt(s / std::max<size_t>(1, v.size()));
}

static double tone(const std::vector<float>& y, double hz, double sr) {
	double re = 0.0, im = 0.0;
	size_t n = y.size();
	for (size_t i = 0; i < n; ++i) {
		double w = 0.5 - 0.5 * std::cos(TWO_PI * (double) i / (double) n); // Hann
		re += w * y[i] * std::cos(TWO_PI * hz * (double) i / sr);
		im += w * y[i] * std::sin(TWO_PI * hz * (double) i / sr);
	}
	return std::sqrt(re * re + im * im) / (0.25 * (double) n);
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

enum Tap { LP_L, BP_L, HP_L, PK_L, LP_R };

static float pick(const QuadfilterOutputs& o, Tap t) {
	switch (t) {
		case LP_L: return o.lpL;
		case BP_L: return o.bpL;
		case HP_L: return o.hpL;
		case PK_L: return o.pkL;
		default: return o.lpR;
	}
}

// Runs a sine through the engine; returns the last half of the chosen output.
static std::vector<float> sineThrough(QuadfilterControls c, Tap tap, float hz, float amp, float sr, int os,
	float seconds = 0.5f) {
	QuadPeakEngine e;
	e.oversample = os;
	e.prepare(sr);
	QuadfilterOutputs o;
	int n = (int) (seconds * sr);
	std::vector<float> y;
	for (int i = 0; i < n; ++i) {
		float x = amp * (float) std::sin(TWO_PI * hz * (double) i / sr);
		c.inL = c.inR = x;
		e.process(c, o);
		if (i >= n / 2)
			y.push_back(pick(o, tap));
	}
	return y;
}

static QuadfilterControls stereoControls() {
	QuadfilterControls c;
	c.level = QuadPeakEngine::LEVEL_UNITY;
	c.spreadL = c.spreadR = 0.f;
	c.lpRightConnected = c.bpRightConnected = c.hpRightConnected = true;
	return c;
}

static void testSVFResponse() {
	const float sr = 48000.f;
	const float fc = 1000.f;
	StateVariableFilter svf;
	float g = std::tan(3.14159265358979323846f * fc / sr);
	const float k = 1.41421356f;
	auto sineAmp = [&](float hz) {
		svf.reset();
		double sum = 0.0;
		for (int i = 0; i < 48000; ++i) {
			float x = (float) std::sin(TWO_PI * hz * i / sr);
			float lp, bp, hp;
			svf.process(x, g, k, lp, bp, hp);
			if (i > 24000)
				sum += (double) lp * lp;
		}
		return (float) std::sqrt(sum / 24000.0) * 1.41421356f;
	};
	CHECK(std::fabs(sineAmp(fc) - 0.7071f) < 0.01f);
	float at2 = sineAmp(2.f * fc), at4 = sineAmp(4.f * fc);
	CHECK(at2 / at4 > 3.0f && at2 / at4 < 5.0f);

	// A non-finite sample resets the core instead of latching.
	float lp, bp, hp;
	svf.process(std::numeric_limits<float>::quiet_NaN(), g, k, lp, bp, hp);
	svf.process(0.5f, g, k, lp, bp, hp);
	CHECK(std::isfinite(lp) && std::isfinite(bp) && std::isfinite(hp) && std::isfinite(svf.bpPrev));
}

static void testHalfband() {
	// Up then down is transparent in the audio band; images are rejected.
	for (float hz : {100.f, 5000.f, 15000.f, 19000.f}) {
		Upsampler2x up;
		Decimator2x down;
		std::vector<float> in, out, hi;
		for (int i = 0; i < 48000; ++i) {
			float x = (float) std::sin(TWO_PI * hz * i / 48000.0);
			float a, b;
			up.process(x, a, b);
			float y = down.process(a, b);
			if (i >= 24000) {
				in.push_back(x);
				out.push_back(y);
				hi.push_back(a);
				hi.push_back(b);
			}
		}
		CHECK(std::fabs(20.f * std::log10(rms(out) / rms(in))) < 0.05f);
		double sig = tone(hi, hz, 96000.0);
		double img = tone(hi, 48000.0 - hz, 96000.0);
		CHECK(20.0 * std::log10(img / sig) < -70.0);
	}
}

static void testDampingLaw() {
	CHECK(std::fabs(QuadPeakEngine::dampingForQ(QuadPeakEngine::Q_ZERO) - QuadPeakEngine::K_ZERO) < 1e-4f);
	CHECK(std::fabs(QuadPeakEngine::dampingForQ(1.f) - QuadPeakEngine::K_MIN) < 1e-5f);
	CHECK(std::fabs(QuadPeakEngine::dampingForQ(0.f) - QuadPeakEngine::K_MAX) < 1e-3f);
	float prev = 1e9f;
	for (float q = 0.f; q <= 1.0001f; q += 0.01f) {
		float k = QuadPeakEngine::dampingForQ(q);
		CHECK(k < prev);
		prev = k;
	}
	// Zero resonance sits at 9:00 on a standard knob (-90 degrees of +-150).
	CHECK(std::fabs(QuadPeakEngine::Q_ZERO - (60.f / 300.f)) < 1e-6f);
}

static void testResonanceRisesToTheEnd() {
	// Small signal (no level-dependent damping): the band-pass peak keeps
	// rising by at least 3 dB per tenth of the knob up to full.
	float prevDb = -100.f;
	for (float q : {0.8f, 0.9f, 1.0f}) {
		QuadfilterControls c = stereoControls();
		c.freq = knobForHz(1000.f);
		c.q = q;
		std::vector<float> y = sineThrough(c, BP_L, 1000.f, 0.002f, 48000.f, 2, 2.f);
		float db = 20.f * std::log10(rms(y) * 1.41421356f / 0.002f);
		CHECK(db > prevDb + 3.f);
		prevDb = db;
	}
}

static void testLoudRingsLess() {
	QuadfilterControls c = stereoControls();
	c.freq = knobForHz(1000.f);
	c.q = 1.f;
	std::vector<float> quiet = sineThrough(c, BP_L, 1000.f, 0.01f, 48000.f, 2, 2.f);
	std::vector<float> loud = sineThrough(c, BP_L, 1000.f, 1.0f, 48000.f, 2, 2.f);
	float gq = rms(quiet) / 0.01f, gl = rms(loud) / 1.0f;
	CHECK(gq > 3.f * gl);
	// Loud input at full resonance stays inside +-10 V.
	float peak = 0.f;
	for (float v : loud)
		peak = std::max(peak, std::fabs(v));
	CHECK(peak * 5.f < 10.01f);
}

static void testNoSelfOscillation() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c = stereoControls();
	c.freq = knobForHz(220.f);
	c.q = 1.f;
	QuadfilterOutputs o;
	c.inL = c.inR = 1.f;
	e.process(c, o);
	c.inL = c.inR = 0.f;
	std::vector<float> early, late;
	for (int i = 0; i < 48000 * 6; ++i) {
		e.process(c, o);
		if (i < 4800)
			early.push_back(o.bpL);
		if (i > 48000 * 5)
			late.push_back(o.bpL);
	}
	CHECK(rms(early) > 1e-3f);
	CHECK(rms(late) < rms(early) * 1e-3f);
}

static void testNaNRecovery() {
	for (int which = 0; which < 6; ++which) {
		QuadPeakEngine e;
		e.prepare(48000.f);
		QuadfilterControls c = stereoControls();
		c.freq = knobForHz(500.f);
		c.q = 0.6f;
		c.freq1Att = 1.f;
		c.qAtt = 1.f;
		c.spreadLAtt = c.spreadRAtt = 1.f;
		c.levelCvConnected = which == 5;
		c.levelCv = 5.f;
		QuadfilterOutputs o;
		int bad = 0;
		for (int i = 0; i < 9600; ++i) {
			c.inL = c.inR = 0.5f * (float) std::sin(TWO_PI * 300.0 * i / 48000.0);
			float nan = (i == 2000) ? std::numeric_limits<float>::quiet_NaN() : 0.f;
			c.freq1Cv = which == 0 ? nan : 0.f;
			c.freq2Cv = which == 1 ? nan : 0.f;
			c.qCv = which == 2 ? nan : 0.f;
			c.spreadLCv = which == 3 ? nan : 0.f;
			c.spreadRCv = which == 4 ? nan : 0.f;
			c.spreadRCvConnected = which == 4;
			c.levelCv = which == 5 && i == 2000 ? nan : 5.f;
			e.process(c, o);
			if (!std::isfinite(o.lpL) || !std::isfinite(o.bpR) || !std::isfinite(o.pkL) || !std::isfinite(o.hpR))
				bad++;
		}
		CHECK(bad == 0);
		CHECK(std::fabs(o.lpL) > 1e-4f);
	}
}

static void testTopOctaveFlat() {
	// High-pass at the lowest cutoff passes the top octave unchanged at every
	// oversampling setting.
	for (float sr : {44100.f, 48000.f, 96000.f}) {
		for (int os : {1, 2, 4}) {
			for (float hz : {1000.f, 15000.f, 18000.f}) {
				QuadfilterControls c = stereoControls();
				c.freq = 0.f;
				c.q = QuadPeakEngine::Q_ZERO;
				std::vector<float> y = sineThrough(c, HP_L, hz, 0.2f, sr, os, 0.25f);
				float db = 20.f * std::log10(rms(y) * 1.41421356f / 0.2f);
				CHECK(std::fabs(db) < 0.5f);
			}
		}
	}
}

static void testAliasing() {
	// Driven input at 7.01 kHz: the 5th harmonic folds to 12.95 kHz at 48 kHz.
	auto alias = [](int os) {
		QuadfilterControls c = stereoControls();
		c.level = 1.f;
		c.freq = 1.f;
		c.q = QuadPeakEngine::Q_ZERO;
		std::vector<float> y = sineThrough(c, LP_L, 7010.f, 1.f, 48000.f, os, 1.f);
		return 20.0 * std::log10(tone(y, 48000.0 - 5 * 7010.0, 48000.0) / tone(y, 7010.0, 48000.0));
	};
	double a1 = alias(1), a2 = alias(2), a4 = alias(4);
	CHECK(a2 < -50.0);
	CHECK(a4 < -60.0);
	CHECK(a2 < a1 - 10.0);
}

static void testHeadroom() {
	// 5 V at unity is clean.
	QuadfilterControls c = stereoControls();
	c.freq = knobForHz(10000.f);
	c.q = QuadPeakEngine::Q_ZERO;
	std::vector<float> y = sineThrough(c, LP_L, 100.f, 1.f, 48000.f, 2, 1.f);
	double h1 = tone(y, 100.0, 48000.0);
	double hh = 0.0;
	for (int k = 2; k <= 7; ++k)
		hh += std::pow(tone(y, 100.0 * k, 48000.0), 2.0);
	CHECK(20.0 * std::log10(std::sqrt(hh) / h1) < -60.0);
	CHECK(std::fabs(h1 - 1.0) < 0.02);
}

static void testMonoSumLevel() {
	QuadfilterControls c = stereoControls();
	c.freq = knobForHz(2000.f);
	std::vector<float> stereo = sineThrough(c, LP_L, 100.f, 0.2f, 48000.f, 2);
	c.lpRightConnected = false;
	std::vector<float> mono = sineThrough(c, LP_L, 100.f, 0.2f, 48000.f, 2);
	CHECK(std::fabs(20.f * std::log10(rms(mono) / rms(stereo))) < 0.5f);
}

static void testLevelLaw() {
	CHECK(QuadPeakEngine::levelGainFor(0.f, 0.f, false) == 0.f);
	CHECK(std::fabs(QuadPeakEngine::levelGainFor(QuadPeakEngine::LEVEL_UNITY, 0.f, false) - 1.f) < 1e-4f);
	CHECK(QuadPeakEngine::levelGainFor(1.f, 0.f, false) > 2.f);
	float prev = -1.f;
	for (float l = 0.f; l <= 1.f; l += 0.05f) {
		float g = QuadPeakEngine::levelGainFor(l, 0.f, false);
		CHECK(g > prev);
		prev = g;
	}
	// With CV patched, the knob scales the CV.
	CHECK(QuadPeakEngine::levelGainFor(1.f, 0.f, true) == 0.f);
	float full = QuadPeakEngine::levelGainFor(1.f, 8.f, true);
	float half = QuadPeakEngine::levelGainFor(0.5f, 8.f, true);
	CHECK(std::fabs(half - 0.5f * full) < 1e-4f);
}

static void testSpread() {
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c;
	c.freq = knobForHz(1000.f);
	c.spreadL = 0.f;
	c.spreadR = 0.f;
	QuadfilterOutputs o;
	for (int i = 0; i < 64; ++i)
		e.process(c, o);
	CHECK(std::fabs(e.status.peakHz[0] / 1000.f - 1.f) < 0.02f);
	CHECK(std::fabs(e.status.peakHz[1] / 1000.f - 1.f) < 0.02f);
	c.spreadL = 1.f;
	c.spreadR = 0.5f;
	for (int i = 0; i < 64; ++i)
		e.process(c, o);
	CHECK(std::fabs(e.status.peakHz[0] / 250.f - 1.f) < 0.03f);
	CHECK(std::fabs(e.status.peakHz[1] / 4000.f - 1.f) < 0.03f);
	CHECK(std::fabs(e.status.peakHz[2] / 500.f - 1.f) < 0.03f);
	CHECK(std::fabs(e.status.peakHz[3] / 2000.f - 1.f) < 0.03f);
	// Spread R CV is normalled to Spread L CV.
	c.spreadL = c.spreadR = 0.f;
	c.spreadLAtt = c.spreadRAtt = 1.f;
	c.spreadLCv = 5.f;
	for (int i = 0; i < 64; ++i)
		e.process(c, o);
	CHECK(e.status.spreadR > 0.49f);
}

static void testStereoFromMono() {
	auto corr = [](float sL, float sR) {
		QuadPeakEngine e;
		e.prepare(48000.f);
		QuadfilterControls c = stereoControls();
		c.freq = knobForHz(800.f);
		c.q = 0.65f;
		c.spreadL = sL;
		c.spreadR = sR;
		QuadfilterOutputs o;
		uint32_t rng = 0x12345678u;
		std::vector<float> l, r;
		for (int i = 0; i < 48000; ++i) {
			rng = rng * 1664525u + 1013904223u;
			float x = ((float) (rng & 0xffff) / 32768.f) - 1.f;
			c.inL = c.inR = 0.4f * x;
			e.process(c, o);
			if (i > 12000) {
				l.push_back(o.lpL);
				r.push_back(o.lpR);
			}
		}
		return correlation(l, r);
	};
	CHECK(corr(0.2f, 0.85f) < 0.95f);
	CHECK(corr(0.5f, 0.5f) > 0.995f);
}

static void testPeakPass() {
	// Peak pass is the input with the resonant peaks added: flat far from the
	// peaks, boosted at the peak when resonance is up.
	QuadfilterControls c = stereoControls();
	c.freq = knobForHz(1000.f);
	c.q = 0.7f;
	float far = rms(sineThrough(c, PK_L, 100.f, 0.05f, 48000.f, 2)) * 1.41421356f / 0.05f;
	float atPeak = rms(sineThrough(c, PK_L, 1000.f, 0.05f, 48000.f, 2)) * 1.41421356f / 0.05f;
	CHECK(std::fabs(20.f * std::log10(far)) < 0.5f);
	CHECK(atPeak > 4.f);
}

static void testAccents() {
	// Rising edge: sweep envelope; rate independent.
	auto envAfter = [](float sr, float seconds) {
		QuadPeakEngine e;
		e.prepare(sr);
		QuadfilterControls c;
		QuadfilterOutputs o;
		c.accentA = 5.f;
		e.process(c, o);
		int n = (int) (seconds * sr);
		for (int i = 0; i < n; ++i)
			e.process(c, o);
		for (int i = 0; i < 64; ++i)
			e.process(c, o);
		return e.status.accentA;
	};
	float a48 = envAfter(48000.f, 0.05f), a96 = envAfter(96000.f, 0.05f), a192 = envAfter(192000.f, 0.05f);
	CHECK(a48 > 0.6f && a48 < 0.8f);
	CHECK(std::fabs(a96 - a48) < 0.02f && std::fabs(a192 - a48) < 0.02f);

	// Hysteresis: 1.5 V plus 20 mV of noise triggers once, not continuously.
	{
		QuadPeakEngine e;
		e.prepare(48000.f);
		QuadfilterControls c;
		QuadfilterOutputs o;
		uint32_t rng = 1u;
		for (int i = 0; i < 48000; ++i) {
			rng = rng * 1664525u + 1013904223u;
			c.accentB = 1.5f + 0.02f * (((float) (rng & 0xffff) / 32768.f) - 1.f);
			e.process(c, o);
		}
		CHECK(e.status.accentB < 0.01f);
	}

	// Targets: A moves the lower peak of each pair, B the upper.
	{
		QuadPeakEngine e;
		e.accentModel = QuadPeakEngine::ACCENT_SWITCH;
		e.prepare(48000.f);
		QuadfilterControls c;
		c.freq = knobForHz(1000.f);
		c.spreadL = c.spreadR = 0.f;
		QuadfilterOutputs o;
		for (int i = 0; i < 64; ++i)
			e.process(c, o);
		float before[4];
		for (int i = 0; i < 4; ++i)
			before[i] = e.status.peakHz[i];
		c.accentA = 5.f;
		for (int i = 0; i < 64; ++i)
			e.process(c, o);
		CHECK(e.status.peakHz[0] > before[0] * 1.3f);
		CHECK(e.status.peakHz[2] > before[2] * 1.3f);
		CHECK(std::fabs(e.status.peakHz[1] - before[1]) < 1.f);
		CHECK(std::fabs(e.status.peakHz[3] - before[3]) < 1.f);
	}

	// Ping: an edge alone makes a resonant core ring, with no audio input.
	{
		QuadPeakEngine e;
		e.prepare(48000.f);
		QuadfilterControls c = stereoControls();
		c.freq = knobForHz(800.f);
		c.q = 0.85f;
		QuadfilterOutputs o;
		for (int i = 0; i < 100; ++i)
			e.process(c, o);
		c.accentA = 5.f;
		float peak = 0.f;
		for (int i = 0; i < 4800; ++i) {
			e.process(c, o);
			peak = std::max(peak, std::fabs(o.bpL));
		}
		CHECK(peak * 5.f > 0.2f);
	}

	// Audio-rate switching makes sidebands around a tone.
	{
		QuadPeakEngine e;
		e.accentModel = QuadPeakEngine::ACCENT_SWITCH;
		e.prepare(48000.f);
		QuadfilterControls c = stereoControls();
		c.freq = knobForHz(1000.f);
		c.q = 0.7f;
		QuadfilterOutputs o;
		std::vector<float> y;
		for (int i = 0; i < 48000; ++i) {
			c.inL = c.inR = 0.2f * (float) std::sin(TWO_PI * 1000.0 * i / 48000.0);
			c.accentA = c.accentB = std::fmod(i * 330.0 / 48000.0, 1.0) < 0.5 ? 5.f : 0.f;
			e.process(c, o);
			if (i >= 24000)
				y.push_back(o.bpL);
		}
		double carrier = tone(y, 1000.0, 48000.0);
		double side = tone(y, 1330.0, 48000.0) + tone(y, 670.0, 48000.0);
		CHECK(20.0 * std::log10(side / carrier) > -30.0);
	}
}

static void testRatesAndToggles() {
	for (float sr : {44100.f, 96000.f, 192000.f}) {
		QuadPeakEngine e;
		e.prepare(sr);
		QuadfilterControls c = stereoControls();
		c.freq = 1.f;
		c.q = 1.f;
		c.freq2Cv = 3.f;
		QuadfilterOutputs o;
		for (int i = 0; i < (int) sr / 4; ++i) {
			c.inL = c.inR = (float) std::sin(TWO_PI * 3000.0 * i / sr);
			e.process(c, o);
			CHECK(std::isfinite(o.lpL) && std::isfinite(o.pkR));
		}
	}
	// Changing oversampling keeps the filter running without a large jump.
	QuadPeakEngine e;
	e.prepare(48000.f);
	QuadfilterControls c = stereoControls();
	c.freq = knobForHz(2000.f);
	QuadfilterOutputs o;
	float prev = 0.f, maxStep = 0.f, steadyStep = 0.f;
	for (int i = 0; i < 48000; ++i) {
		if (i == 24000)
			e.oversample = 4;
		if (i == 36000)
			e.oversample = 1;
		c.inL = c.inR = 0.8f * (float) std::sin(TWO_PI * 1000.0 * i / 48000.0);
		e.process(c, o);
		float step = std::fabs(o.lpL - prev);
		prev = o.lpL;
		if (i > 1000 && i < 24000)
			steadyStep = std::max(steadyStep, step);
		if (i >= 24000)
			maxStep = std::max(maxStep, step);
	}
	CHECK(maxStep < 1.5f * steadyStep);
}

// Wild: accents (or, with none patched, strong hits) throw the peaks; they stay
// within reach and come back exactly to the knobs at zero.
static void testWild() {
	for (int patched = 0; patched < 2; ++patched) {
		QuadPeakEngine e;
		e.prepare(48000.f);
		e.accentModel = QuadPeakEngine::ACCENT_SWITCH; // no sweep of its own
		QuadfilterControls c;
		c.q = 0.8f;
		c.freq = knobForHz(800.f);
		c.accentConnected = patched == 1;
		QuadfilterOutputs o;
		float home[QUAD_CORES];
		float furthest = 0.f;
		auto run = [&](float wild, float seconds, bool hits) {
			c.wild = wild;
			furthest = 0.f;
			for (int i = 0; i < (int) (48000 * seconds); ++i) {
				int k = i % 12000;
				bool gate = hits && patched && k < 480;
				c.accentA = gate ? 5.f : 0.f;
				c.accentB = gate && (i / 12000) % 2 ? 5.f : 0.f;
				c.inL = c.inR = hits ? 0.8f * std::exp(-k / 3000.f) * (float) std::sin(TWO_PI * 220.0 * i / 48000.0) : 0.f;
				e.process(c, o);
				CHECK(std::isfinite(o.bpL) && std::fabs(o.bpL) < 2.01f && std::isfinite(o.pkR));
				if (!hits || k > 600) // not while an accent is held
					for (int p = 0; p < QUAD_CORES; ++p)
						furthest = std::max(furthest, std::fabs(std::log2(e.status.peakHz[p] / home[p])));
			}
		};
		for (int p = 0; p < QUAD_CORES; ++p)
			home[p] = 1.f;
		run(0.f, 2.f, false);
		for (int p = 0; p < QUAD_CORES; ++p)
			home[p] = e.status.peakHz[p];
		run(0.f, 1.f, true);
		CHECK(furthest < 0.05f);
		run(WILD_DEFAULT, 6.f, true);
		CHECK(furthest > 0.15f && furthest < 1.f);
		run(1.f, 10.f, true);
		CHECK(furthest > 0.8f && furthest < QuadPeakEngine::WILD_REACH_OCT + 0.1f);
		run(0.f, 3.f, false);
		run(0.f, 0.1f, false);
		CHECK(furthest < 1e-5f);
	}
}

int main() {
	testSVFResponse();
	testHalfband();
	testDampingLaw();
	testResonanceRisesToTheEnd();
	testLoudRingsLess();
	testNoSelfOscillation();
	testNaNRecovery();
	testTopOctaveFlat();
	testAliasing();
	testHeadroom();
	testMonoSumLevel();
	testLevelLaw();
	testSpread();
	testStereoFromMono();
	testPeakPass();
	testAccents();
	testRatesAndToggles();
	testWild();
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return 1;
	}
	std::cout << "quadfilterweave tests passed\n";
	return 0;
}
