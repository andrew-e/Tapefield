#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "dsp/SpectralEngine.hpp"
#include "io/SpectralArrayWav.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static const float SR = 48000.f;
static const double PI_D = 3.141592653589793;

static float voctFor(float hz) {
	return std::log2(hz / 16.351597f);
}

// Power spectrum with 1 Hz bins for exactly SR samples (radix-2 padded FFT
// would blur bins, so this uses a plain DFT restricted to the bins asked for).
struct Spectrum {
	std::vector<double> power; // index = Hz
};

static void fft(std::vector<std::complex<double>>& a) {
	size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; ++i) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
			std::swap(a[i], a[j]);
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		double ang = -2.0 * PI_D / (double) len;
		std::complex<double> wl(std::cos(ang), std::sin(ang));
		for (size_t i = 0; i < n; i += len) {
			std::complex<double> w(1.0);
			for (size_t k = 0; k < len / 2; ++k) {
				std::complex<double> u = a[i + k], v = a[i + k + len / 2] * w;
				a[i + k] = u + v;
				a[i + k + len / 2] = u - v;
				w *= wl;
			}
		}
	}
}

// Hann-windowed power spectrum of 65536 samples at 48 kHz (0.73 Hz bins).
static std::vector<double> powerSpectrum(const std::vector<float>& y) {
	const size_t n = 65536;
	std::vector<std::complex<double>> a(n);
	for (size_t i = 0; i < n; ++i) {
		double w = 0.5 - 0.5 * std::cos(2.0 * PI_D * (double) i / (double) n);
		a[i] = std::complex<double>(i < y.size() ? (double) y[i] * w : 0.0, 0.0);
	}
	fft(a);
	std::vector<double> p(n / 2);
	for (size_t i = 0; i < n / 2; ++i)
		p[i] = std::norm(a[i]);
	return p;
}

static double binHz() {
	return (double) SR / 65536.0;
}

// Fraction of the energy lying within +-tol Hz of multiples of grid Hz.
static double onGridFraction(const std::vector<double>& p, double grid, double tol) {
	double on = 0.0, all = 0.0;
	for (size_t i = 1; i < p.size(); ++i) {
		double f = (double) i * binHz();
		double k = std::round(f / grid);
		all += p[i];
		// DC counts as on the grid (a synced or asymmetric wave has an offset).
		if (std::fabs(f - k * grid) <= tol)
			on += p[i];
	}
	return all > 0.0 ? on / all : 0.0;
}

static double offGridDb(const std::vector<double>& p, double grid, double tol) {
	double frac = onGridFraction(p, grid, tol);
	return 10.0 * std::log10(std::max(1e-15, (1.0 - frac) / std::max(frac, 1e-15)));
}

struct Run {
	std::unique_ptr<SpectralEngine> e;
	SpectralControls c;
	SpectralOutputs o;
	Run() : e(new SpectralEngine()) {
		e->prepare(SR);
	}
	std::vector<float> capture(int which, int side, int skip, int n) {
		std::vector<float> y;
		y.reserve(n);
		for (int i = 0; i < skip + n; ++i) {
			e->process(c, o);
			if (i < skip)
				continue;
			float v = 0.f;
			switch (which) {
				case 0: v = o.sine[side]; break;
				case 1: v = o.odd[side]; break;
				case 2: v = o.even[side]; break;
				case 3: v = o.odd[side] + o.even[side]; break;
				default: v = o.sub[side]; break;
			}
			y.push_back(v);
		}
		return y;
	}
};

static float peak(const std::vector<float>& y) {
	float p = 0.f;
	for (float v : y)
		p = std::max(p, std::fabs(v));
	return p;
}

static double zeroCrossingHz(const std::vector<float>& y) {
	int first = -1, last = -1, count = 0;
	double firstT = 0.0, lastT = 0.0;
	for (size_t i = 1; i < y.size(); ++i) {
		if (y[i - 1] < 0.f && y[i] >= 0.f) {
			double t = (double) (i - 1) + (double) (-y[i - 1] / (y[i] - y[i - 1]));
			if (first < 0) {
				first = (int) i;
				firstT = t;
			}
			last = (int) i;
			lastT = t;
			count++;
		}
	}
	if (count < 2)
		return 0.0;
	(void) last;
	return (double) (count - 1) * SR / (lastT - firstT);
}

// ---------------------------------------------------------------- tests

static void testFrequencyMapping() {
	float c0 = SpectralEngine::noteToHz(0.f, 0.f, 0.f);
	CHECK(std::fabs(c0 - 16.351597f) < 0.01f);
	CHECK(std::fabs(SpectralEngine::noteToHz(0.f, 0.f, 1.f) / c0 - 2.f) < 1e-4f);
	CHECK(std::fabs(SpectralEngine::noteToHz(1.f, 0.f, 0.f) - 16.351597f * 512.f) < 0.5f);
}

static void testPitchTracking() {
	for (float v : {0.f, 1.f, 3.f, 6.f, 9.f}) {
		Run r;
		r.c.freq[0] = 0.f;
		r.c.voct[0] = v;
		std::vector<float> y = r.capture(0, 0, 100, 48000);
		double hz = zeroCrossingHz(y);
		double expect = 16.351597 * std::pow(2.0, v);
		CHECK(std::fabs(1200.0 * std::log2(hz / expect)) < 0.5);
		CHECK(std::fabs(peak(y) - 1.f) < 0.02f); // 5 V sine
	}
}

static void testPartialsLaw() {
	CHECK(spectralPartialGain(0, 0.f) == 0.f);
	CHECK(spectralPartialGain(127, 1.f) == 1.f);
	// Harmonics open one at a time, in order: odd and even alternate.
	for (int n = 0; n < 127; ++n) {
		float p = std::sqrt(((float) n + 1.f) / 128.f); // harmonic n just fully open
		CHECK(spectralPartialGain(n, p) > 0.999f);
		CHECK(spectralPartialGain(n + 1, p) < 0.001f);
	}
}

static void testDefaultIsHarmonic() {
	Run r;
	r.c.freq[0] = 0.f;
	r.c.voct[0] = voctFor(220.f);
	std::vector<float> y = r.capture(3, 0, 4800, 65536);
	std::vector<double> p = powerSpectrum(y);
	CHECK(onGridFraction(p, 220.0, 3.0) > 0.999);
	// Level: about 5 V at the default array position.
	float pk = peak(y) * 5.f;
	CHECK(pk > 3.5f && pk < 8.f);
}

static void testEvenDetune() {
	CHECK(SpectralEngine::evenDetune(SPECTRAL_ARRAY, 0.f, 0.f, false) == 0.f);
	CHECK(std::fabs(SpectralEngine::evenDetune(SPECTRAL_ARRAY, 1.f, 0.f, false) + 1.f) < 1e-6f);
	CHECK(std::fabs(SpectralEngine::evenDetune(SPECTRAL_NOISE, 1.f, 0.f, false) - 1.f) < 1e-6f);
	CHECK(std::fabs(SpectralEngine::evenDetune(SPECTRAL_CHAOS, 0.5f, 0.f, false) - 0.5f) < 1e-6f);
	CHECK(std::fabs(SpectralEngine::evenDetune(SPECTRAL_ARRAY, 1.f, 1.f, true) - 1.f) < 1e-6f);
	CHECK(SpectralEngine::evenDetune(SPECTRAL_LIVE, 1.f, 0.f, false) == 0.f);
	// Array, In fully clockwise: even partials an octave down land on the f0 grid.
	Run r;
	r.c.freq[0] = 0.f;
	r.c.voct[0] = voctFor(220.f);
	r.c.inLevel[0] = 1.f;
	std::vector<double> p = powerSpectrum(r.capture(2, 0, 4800, 65536));
	CHECK(onGridFraction(p, 220.0, 3.0) > 0.999);
	// Noise mode, In clockwise, no sidebands: the Even sine sits an octave up.
	Run n;
	n.e->mode[0] = SPECTRAL_NOISE;
	n.c.freq[0] = 0.f;
	n.c.voct[0] = voctFor(220.f);
	n.c.inLevel[0] = 1.f;
	n.c.partials[0] = 0.f;
	double hz = zeroCrossingHz(n.capture(2, 0, 4800, 48000));
	CHECK(std::fabs(1200.0 * std::log2(hz / 440.0)) < 1.0);
}

static void testFmBandLimit() {
	// A at 210 Hz modulated by B at 630 Hz: every true component lies on the
	// 210 Hz grid; anything else is aliasing.
	for (float index : {0.25f, 0.5f, 1.0f}) {
		Run r;
		r.c.freq[0] = r.c.freq[1] = 0.f;
		r.c.voct[0] = voctFor(210.f);
		r.c.voct[1] = voctFor(630.f);
		r.c.slide[0] = 0.4f;
		r.c.fmA = index;
		std::vector<double> p = powerSpectrum(r.capture(3, 0, 4800, 65536));
		CHECK(offGridDb(p, 210.0, 6.0) < -50.0);
	}
}

static void testSyncAntiAliased() {
	for (float a : {210.f, 1010.f}) {
		Run r;
		r.e->followMode = SPECTRAL_FOLLOW_SYNC;
		r.c.freq[0] = 0.f;
		r.c.voct[0] = voctFor(a);
		r.c.freq[1] = 0.5f + std::log2(1.37f) / 8.f; // B follows A at 1.37x, synced
		r.c.slide[1] = 0.4f;
		std::vector<float> y = r.capture(3, 1, 4800, 65536);
		std::vector<double> p = powerSpectrum(y);
		CHECK(offGridDb(p, a, 6.0) < (a < 500.f ? -45.0 : -35.0));
		// Sine B is never synced.
		std::vector<float> sb = r.capture(0, 1, 0, 9600);
		float maxStep = 0.f;
		for (size_t i = 1; i < sb.size(); ++i)
			maxStep = std::max(maxStep, std::fabs(sb[i] - sb[i - 1]));
		CHECK(maxStep < 2.f * 6.2832f * a * 1.37f / SR + 0.01f);
	}
}

static void testNoiseMode() {
	auto run = [](float partials, float slide, float focus, float hz) {
		Run r;
		r.e->mode[0] = SPECTRAL_NOISE;
		r.c.freq[0] = 0.f;
		r.c.voct[0] = voctFor(hz);
		r.c.partials[0] = partials;
		r.c.slide[0] = slide;
		r.c.focus[0] = focus;
		return powerSpectrum(r.capture(1, 0, 4800, 65536));
	};
	auto fractionNear = [](const std::vector<double>& p, double hz, double width) {
		double near = 0.0, all = 0.0;
		for (size_t i = 1; i < p.size(); ++i) {
			double f = (double) i * binHz();
			all += p[i];
			if (std::fabs(f - hz) <= width)
				near += p[i];
		}
		return near / all;
	};
	std::vector<double> broad = run(1.f, 1.f, 0.f, 440.f);
	CHECK(fractionNear(broad, 440.0, 100.0) < 0.2);
	std::vector<double> clean = run(0.f, 1.f, 0.f, 440.f);
	CHECK(fractionNear(clean, 440.0, 2.0) > 0.999);
	// Lowering Slide (the noise low-pass) narrows the sidebands.
	double wide = fractionNear(run(0.6f, 1.f, 0.f, 440.f), 440.0, 200.0);
	double narrow = fractionNear(run(0.6f, 0.3f, 0.f, 440.f), 440.0, 200.0);
	CHECK(narrow > wide + 0.1);
}

static void testFineScan() {
	Run r;
	r.e->fineScan[0] = true;
	auto posAt = [&](float slide, float focus) {
		r.c.slide[0] = slide;
		r.c.focus[0] = focus;
		for (int i = 0; i < 64; ++i)
			r.e->process(r.c, r.o);
		return r.e->status.arrayPos[0];
	};
	float lo = posAt(0.f, 0.5f), hi = posAt(1.f, 0.5f);
	CHECK(hi - lo > 0.95f * 1023.f);
	float f0 = posAt(0.5f, 0.f), f1 = posAt(0.5f, 1.f);
	CHECK(std::fabs((f1 - f0) - 32.f) < 1.f);
	// Smooth: no jumps over a fine Focus sweep.
	float prev = posAt(0.5f, 0.f), maxJump = 0.f;
	for (int i = 1; i <= 200; ++i) {
		float p = posAt(0.5f, (float) i / 200.f);
		maxJump = std::max(maxJump, std::fabs(p - prev));
		prev = p;
	}
	CHECK(maxJump < 0.5f);
}

static void testClockAndSteps() {
	Run r;
	// Long uptime: the clock still measures time correctly.
	r.e->debugSetTime((int64_t) 3600 * 192000);
	r.e->subMode[0] = SPECTRAL_SUB_TRIANGLE;
	int period = (int) (SR / 4.f);
	for (int k = 0; k < 6; ++k) {
		r.e->clockEdge(0);
		for (int i = 0; i < period; ++i)
			r.e->process(r.c, r.o);
	}
	CHECK(std::fabs(r.e->cvRate(0) - 4.f) < 0.01f);

	// Array mode: each clock steps one spectrum; the steps wrap.
	Run a;
	a.c.slide[0] = 0.f;
	a.c.focus[0] = 0.5f;
	for (int i = 0; i < 1030; ++i) {
		a.e->clockEdge(0);
		a.e->process(a.c, a.o);
	}
	CHECK(a.e->clockSteps(0) == 1030 % 1024);
}

static void testClockedRandom() {
	Run r;
	r.e->subMode[0] = SPECTRAL_SUB_STEPPED;
	const int edges[] = {4000, 9000, 13000, 18500, 23000, 28000};
	float prev = -1.f;
	int changes = 0, offEdge = 0;
	size_t next = 0;
	const int lat = SyncCorrector::LATENCY; // outputs are delayed by this much
	for (int i = 0; i < 40000; ++i) {
		if (next < 6 && i == edges[next]) {
			r.e->clockEdge(0);
			next++;
		}
		r.e->process(r.c, r.o);
		float v = r.o.sub[0];
		if (i <= lat) {
			prev = v; // delay line filling
			continue;
		}
		if (v != prev) {
			changes++;
			bool atEdge = false;
			for (int k = 0; k < 6; ++k)
				atEdge = atEdge || i == edges[k] + lat;
			if (!atEdge)
				offEdge++;
		}
		prev = v;
	}
	CHECK(changes >= 5);
	CHECK(offEdge == 0);
}

static void testTuningLight() {
	auto at = [](float cents) { return SpectralEngine::tuningFor(220.f, 220.f * std::exp2(cents / 1200.f)); };
	for (float base : {0.f, 1200.f, 701.955f, 498.045f, -1200.f})
		for (float off : {-5.f, 0.f, 5.f})
			CHECK(at(base + off) == 1);
	for (float base : {386.314f, 884.359f})
		for (float off : {-5.f, 5.f})
			CHECK(at(base + off) == 2);
	for (float c : {20.f, 1180.f, 600.f, 250.f})
		CHECK(at(c) == 0);
}

static void testRecording() {
	Run r;
	r.e->mode[0] = SPECTRAL_LIVE;
	r.e->arraySlot[0] = 3;
	r.c.inLevel[0] = 0.5f;
	r.c.slide[0] = std::log2(220.f / 16.351597f) / 9.f;
	r.c.focus[0] = 0.2f;
	const SpectralArrayData* before = r.e->bank.get(0, 3);
	// Abort: Initialize during capture leaves the slot untouched.
	r.e->startRecording(0);
	for (int i = 0; i < 14400; ++i) {
		r.c.audioIn[0] = 0.8f * (float) std::sin(2.0 * PI_D * 220.0 * i / SR);
		r.e->process(r.c, r.o);
	}
	CHECK(r.e->isRecording(0));
	r.e->reset();
	CHECK(r.e->bank.get(0, 3) == before);
	CHECK(!r.e->isRecording(0));
	// Full automatic capture: 1024 spectra in about 1.03 s.
	r.e->mode[0] = SPECTRAL_LIVE;
	r.e->startRecording(0);
	int n = 0;
	while (r.e->isRecording(0) && n < 2 * (int) SR) {
		r.c.audioIn[0] = 0.8f * (float) std::sin(2.0 * PI_D * 220.0 * n / SR);
		r.e->process(r.c, r.o);
		n++;
	}
	CHECK(!r.e->isRecording(0));
	CHECK(std::fabs((float) n / SR - 1.024f) < 0.02f);
	// A manual clock just before (the Shift press of Shift + Mode) does not
	// make the capture wait for clocks; an external clock does.
	{
		Run m;
		m.e->mode[0] = SPECTRAL_LIVE;
		m.e->arraySlot[0] = 5;
		m.e->clockEdge(0, true);
		m.e->process(m.c, m.o);
		m.e->startRecording(0);
		for (int i = 0; i < (int) (1.1f * SR); ++i)
			m.e->process(m.c, m.o);
		CHECK(!m.e->isRecording(0));
		m.e->clockEdge(0);
		m.e->process(m.c, m.o);
		m.e->startRecording(0);
		for (int i = 0; i < (int) (1.1f * SR); ++i)
			m.e->process(m.c, m.o);
		CHECK(m.e->isRecording(0));
		CHECK(m.e->recordedCount(0) == 0);
		m.e->clockEdge(0);
		m.e->process(m.c, m.o);
		CHECK(m.e->recordedCount(0) == 1);
	}
	const SpectralArrayData* a = r.e->bank.get(0, 3);
	CHECK(a != before && a->user && a->count == 1024);
	float maxL2 = 0.f;
	for (int i = 0; i < a->count; ++i) {
		float e = 0.f;
		for (int k = 0; k < SPECTRAL_PARTIALS; ++k)
			e += a->frame(i)[k] * a->frame(i)[k];
		maxL2 = std::max(maxL2, std::sqrt(e) * a->gain);
	}
	CHECK(std::fabs(maxL2 - 0.9f) < 0.01f);
	// The captured spectrum is dominated by the first harmonic.
	CHECK(a->frame(1000)[0] > 5.f * a->frame(1000)[3]);
	uint32_t v = r.e->bank.version(0, 3);
	r.e->deleteArray(0, 3);
	CHECK(r.e->bank.get(0, 3) == r.e->bank.defaultArray());
	CHECK(r.e->bank.version(0, 3) != v);
}

static void testLiveAnalysis() {
	// A sine at the analysis fundamental: quick, steady response at low Focus.
	Run r;
	r.e->mode[0] = SPECTRAL_LIVE;
	r.c.inLevel[0] = 0.5f;
	r.c.slide[0] = std::log2(100.f / 16.351597f) / 9.f;
	r.c.focus[0] = 0.f;
	int rise = -1;
	float steady = 0.f, ripLo = 1e9f, ripHi = 0.f;
	for (int i = 0; i < 24000; ++i) {
		r.c.audioIn[0] = 0.5f * (float) std::sin(2.0 * PI_D * 100.0 * i / SR);
		r.e->process(r.c, r.o);
		float a = r.e->debugPartial(0, 0);
		if (i == 23999)
			steady = a;
		if (i > 12000) {
			ripLo = std::min(ripLo, a);
			ripHi = std::max(ripHi, a);
		}
	}
	Run r2;
	r2.e->mode[0] = SPECTRAL_LIVE;
	r2.c = r.c;
	for (int i = 0; i < 24000 && rise < 0; ++i) {
		r2.c.audioIn[0] = 0.5f * (float) std::sin(2.0 * PI_D * 100.0 * i / SR);
		r2.e->process(r2.c, r2.o);
		if (r2.e->debugPartial(0, 0) > 0.9f * steady)
			rise = i;
	}
	CHECK(rise > 0 && rise < (int) (0.025f * SR));
	CHECK((ripHi - ripLo) / steady < 0.02f);
	// A lone 20th harmonic barely spills into its neighbours at low Focus.
	Run h;
	h.e->mode[0] = SPECTRAL_LIVE;
	h.c.inLevel[0] = 0.5f;
	h.c.slide[0] = r.c.slide[0];
	h.c.focus[0] = 0.f;
	for (int i = 0; i < 48000; ++i) {
		h.c.audioIn[0] = 0.5f * (float) std::sin(2.0 * PI_D * 2000.0 * i / SR);
		h.e->process(h.c, h.o);
	}
	float main = h.e->debugPartial(0, 19);
	CHECK(main > 0.05f);
	CHECK(h.e->debugPartial(0, 18) < 0.1f * main);
	CHECK(h.e->debugPartial(0, 20) < 0.1f * main);
	// Silent without input.
	Run s;
	s.e->mode[0] = SPECTRAL_LIVE;
	std::vector<float> y = s.capture(3, 0, 0, 4800);
	CHECK(peak(y) < 1e-6f);
}

static void testModeReentryIsQuiet() {
	Run r;
	r.e->mode[0] = SPECTRAL_LIVE;
	r.c.inLevel[0] = 0.5f;
	r.c.focus[0] = 1.f;
	for (int i = 0; i < 24000; ++i) {
		r.c.audioIn[0] = 0.8f * (float) std::sin(2.0 * PI_D * 110.0 * i / SR);
		r.e->process(r.c, r.o);
	}
	r.e->mode[0] = SPECTRAL_ARRAY;
	r.c.audioIn[0] = 0.f;
	for (int i = 0; i < 48000; ++i)
		r.e->process(r.c, r.o);
	r.e->mode[0] = SPECTRAL_LIVE;
	// After the 3 ms mode crossfade, nothing from the earlier Live session remains.
	std::vector<float> y = r.capture(3, 0, 480, 4800);
	CHECK(peak(y) * 5.f < 0.01f);
}

static void testNonFinite() {
	Run r;
	float nan = std::numeric_limits<float>::quiet_NaN();
	for (int i = 0; i < 4800; ++i) {
		bool bad = i == 1000;
		r.c.voct[0] = bad ? nan : 0.f;
		r.c.slide[0] = bad ? nan : 0.5f;
		r.c.focus[1] = bad ? nan : 0.5f;
		r.c.inCv[0] = bad ? nan : 0.f;
		r.c.fmB = bad ? nan : 0.2f;
		r.c.audioIn[1] = bad ? std::numeric_limits<float>::infinity() : 0.f;
		r.e->process(r.c, r.o);
		for (int s = 0; s < 2; ++s)
			CHECK(std::isfinite(r.o.odd[s]) && std::isfinite(r.o.even[s]) && std::isfinite(r.o.sine[s]) && std::isfinite(r.o.sub[s]));
	}
	r.e->fineScan[0] = true;
	r.c.slide[0] = nan;
	r.e->process(r.c, r.o);
	CHECK(std::isfinite(r.o.odd[0]));
}

static void testBankLoadCopy() {
	SpectralEngine e;
	e.prepare(SR);
	std::vector<float> data((size_t) 10 * SPECTRAL_PARTIALS, 0.f);
	for (int i = 0; i < 10; ++i)
		data[(size_t) i * SPECTRAL_PARTIALS] = 1.f;
	uint32_t v0 = e.bank.version(1, 5);
	CHECK(e.bank.load(1, 5, data.data(), 10, 0.5f, 0));
	CHECK(e.bank.version(1, 5) != v0);
	std::vector<float> back;
	float gain = 0.f;
	CHECK(e.bank.copy(1, 5, back, gain) == 10);
	CHECK(gain == 0.5f && back.size() == data.size() && back[0] == 1.f);
	CHECK(e.bank.copy(1, 6, back, gain) == 0);
	// Every slot can hold a user array at once.
	SpectralControls c;
	SpectralOutputs o;
	for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
		for (int k = 0; k < 4; ++k)
			e.process(c, o);
		CHECK(e.bank.load(0, slot, data.data(), 10, 1.f, e.bank.epoch.load()));
	}
}

static void testWavIo() {
	std::string dir = "/tmp/spectraweave-test";
	if (std::system(("mkdir -p " + dir).c_str()) != 0)
		return;
	std::string path = dir + "/a.wav";
	std::vector<float> data((size_t) 4 * 128, 0.25f);
	data[5] = std::numeric_limits<float>::quiet_NaN();
	CHECK(SpectralArrayWav::write(path, data.data(), 4, 128));
	std::vector<float> back;
	int frames = 0, channels = 0;
	CHECK(SpectralArrayWav::read(path, back, frames, channels));
	CHECK(frames == 4 && channels == 128);
	CHECK(back[5] == 0.f && back[6] == 0.25f);
	// Malformed: absurd chunk sizes are rejected quickly without huge allocations.
	auto writeBytes = [](const std::string& p, const std::vector<unsigned char>& b) {
		FILE* f = std::fopen(p.c_str(), "wb");
		std::fwrite(b.data(), 1, b.size(), f);
		std::fclose(f);
	};
	std::vector<unsigned char> bad = {'R', 'I', 'F', 'F', 100, 0, 0, 0, 'W', 'A', 'V', 'E',
		'f', 'm', 't', ' ', 0, 0, 0, 0xF0, 3, 0, 128, 0};
	writeBytes(dir + "/bad1.wav", bad);
	CHECK(!SpectralArrayWav::read(dir + "/bad1.wav", back, frames, channels));
	std::vector<unsigned char> bad2 = {'R', 'I', 'F', 'F', 100, 0, 0, 0, 'W', 'A', 'V', 'E',
		'f', 'm', 't', ' ', 16, 0, 0, 0, 3, 0, 128, 0, 0x80, 0xBB, 0, 0, 0, 0, 0, 0, 0, 2, 32, 0,
		'd', 'a', 't', 'a', 0xF0, 0xFF, 0xFF, 0xFF, 1, 2, 3, 4};
	writeBytes(dir + "/bad2.wav", bad2);
	bool ok = SpectralArrayWav::read(dir + "/bad2.wav", back, frames, channels);
	CHECK(!ok || frames == 0);
	CHECK(back.size() < 1000000);
}

static void benchmark() {
	Run r;
	r.c.freq[0] = r.c.freq[1] = 0.f;
	r.c.voct[0] = voctFor(55.f);
	r.c.voct[1] = voctFor(82.f);
	auto t0 = std::chrono::steady_clock::now();
	const int n = 96000;
	for (int i = 0; i < n; ++i)
		r.e->process(r.c, r.o);
	double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / n;
	std::printf("spectraweave: %.0f ns/sample (Array/Array at 55 Hz) = %.1f%% of a 48 kHz core\n", ns, ns / 20833.0 * 100.0);
	Run l;
	l.e->mode[0] = l.e->mode[1] = SPECTRAL_LIVE;
	l.c.inLevel[0] = l.c.inLevel[1] = 0.5f;
	t0 = std::chrono::steady_clock::now();
	for (int i = 0; i < n; ++i) {
		l.c.audioIn[0] = l.c.audioIn[1] = 0.5f * (float) std::sin(0.01 * i);
		l.e->process(l.c, l.o);
	}
	ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / n;
	std::printf("spectraweave: %.0f ns/sample (Live/Live) = %.1f%% of a 48 kHz core\n", ns, ns / 20833.0 * 100.0);
}

// Wild: in Array mode the Even bank only takes intervals that fuse with the
// Odd bank, and Sine never moves. Chaos stays bounded. Zero is the plain module.
static void testWild() {
	for (int md = 0; md < SPECTRAL_NUM_MODES; ++md) {
		std::unique_ptr<SpectralEngine> plain(new SpectralEngine), wild(new SpectralEngine);
		for (SpectralEngine* e : {plain.get(), wild.get()}) {
			e->prepare(SR);
			e->seed(3);
			e->mode[0] = e->mode[1] = md;
		}
		SpectralControls c;
		c.evenConnected[0] = c.evenConnected[1] = true;
		c.partials[0] = c.partials[1] = 0.5f;
		if (md == SPECTRAL_LIVE)
			c.inLevel[0] = c.inLevel[1] = 0.5f;
		SpectralOutputs a, b;
		double diff = 0.0, level = 0.0, sine = 0.0;
		float peak = 0.f;
		auto run = [&](float amount, float seconds) {
			diff = level = sine = 0.0;
			for (int i = 0; i < (int) (SR * seconds); ++i) {
				c.voct[0] = (float) ((i / 12000) % 5) / 12.f * 3.f;
				c.audioIn[0] = c.audioIn[1] = 0.4f * (float) std::sin(2.0 * PI_D * 220.0 * i / SR) + 0.2f * (float) std::sin(2.0 * PI_D * 660.0 * i / SR);
				c.wild = 0.f;
				plain->process(c, a);
				c.wild = amount;
				wild->process(c, b);
				CHECK(std::isfinite(b.odd[0]) && std::isfinite(b.even[0]));
				peak = std::max(peak, std::max(std::fabs(b.odd[0]), std::fabs(b.even[0])));
				diff += std::fabs(a.even[0] - b.even[0]);
				level += std::fabs(a.even[0]);
				sine = std::max(sine, (double) std::fabs(a.sine[0] - b.sine[0]));
			}
		};
		run(0.f, 0.5f);
		CHECK(diff == 0.0);
		run(1.f, 4.f);
		CHECK(diff > 0.2 * level);
		CHECK(sine < 1e-6);
		CHECK(peak < 1.61f);
	}
	// Back at zero the Even bank returns to its own pitch.
	std::unique_ptr<SpectralEngine> e(new SpectralEngine);
	e->prepare(SR);
	SpectralControls c;
	c.evenConnected[0] = true;
	c.freq[0] = 0.f;
	c.voct[0] = voctFor(200.f);
	SpectralOutputs o;
	c.wild = 1.f;
	for (int i = 0; i < 48000 * 3; ++i)
		e->process(c, o);
	c.wild = 0.f;
	for (int i = 0; i < 48000; ++i)
		e->process(c, o);
	double onGrid = 0.0, offGrid = 0.0;
	std::vector<double> y(48000);
	for (int i = 0; i < 48000; ++i) {
		e->process(c, o);
		y[i] = o.even[0];
	}
	for (int hz = 100; hz <= 1600; hz += 100) {
		double re = 0.0, im = 0.0;
		for (int i = 0; i < 48000; ++i) {
			re += y[i] * std::cos(2.0 * PI_D * hz * i / SR);
			im += y[i] * std::sin(2.0 * PI_D * hz * i / SR);
		}
		(hz % 400 == 0 ? onGrid : offGrid) += std::sqrt(re * re + im * im);
	}
	CHECK(offGrid < 0.01 * onGrid);
}

int main() {
	testFrequencyMapping();
	testPitchTracking();
	testPartialsLaw();
	testDefaultIsHarmonic();
	testEvenDetune();
	testFmBandLimit();
	testSyncAntiAliased();
	testNoiseMode();
	testFineScan();
	testClockAndSteps();
	testClockedRandom();
	testTuningLight();
	testRecording();
	testLiveAnalysis();
	testModeReentryIsQuiet();
	testNonFinite();
	testWild();
	testBankLoadCopy();
	testWavIo();
	benchmark();
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return 1;
	}
	std::cout << "spectraweave tests passed\n";
	return 0;
}
