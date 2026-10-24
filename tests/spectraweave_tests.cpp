#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <memory>
#include <vector>

#include "dsp/SpectralEngine.hpp"
#include "io/SpectralArrayWav.hpp"

using namespace tapefield;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static bool finite(float x) { return std::isfinite(x); }

static float knobForHz(float hz) {
	return std::log(hz / 16.351597f) / std::log(2.f) / 9.f;
}

static float rms(const std::vector<float>& v) {
	double s = 0.0;
	for (size_t i = 0; i < v.size(); ++i)
		s += (double) v[i] * v[i];
	return (float) std::sqrt(s / std::max<size_t>(1, v.size()));
}

static void testFrequencyMapping() {
	float c0 = SpectralEngine::noteToHz(0.f, 0.f, 0.f);
	float c1 = SpectralEngine::noteToHz(0.f, 0.f, 1.f);
	float c5 = SpectralEngine::noteToHz(0.f, 0.f, 5.f);
	CHECK(std::fabs(c0 - 16.351597f) < 0.01f);
	CHECK(std::fabs(c1 / c0 - 2.f) < 1e-4f);
	CHECK(std::fabs(c5 / c0 - 32.f) < 1e-3f);
	CHECK(std::fabs(SpectralEngine::noteToHz(1.f, 0.f, 0.f) - 16.351597f * 512.f) < 0.5f);
}

static void testPartialsMap() {
	CHECK(spectralPartialGain(0, 0.f) < 1e-6f);
	CHECK(spectralPartialGain(127, 0.f) < 1e-6f);
	CHECK(spectralPartialGain(0, 1.f) > 0.999f);
	CHECK(spectralPartialGain(127, 1.f) > 0.999f);
	float prev = -1.f;
	for (int i = 0; i <= 20; ++i) {
		float p = (float) i / 20.f;
		float g = spectralPartialGain(0, p);
		CHECK(g >= prev - 1e-5f);
		prev = g;
	}
	// The first harmonic opens before a high harmonic.
	CHECK(spectralPartialGain(0, 0.25f) > spectralPartialGain(100, 0.25f));
}

static void testOscillatorFrequency() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	e->mode[1] = SPECTRAL_SAO;
	SpectralControls c;
	c.freq[0] = knobForHz(440.f);
	c.slide[0] = 0.f; // default array starts with a sine
	c.partials[0] = 1.f;
	c.focus[0] = 0.5f;
	c.evenConnected[0] = true;
	SpectralOutputs o;
	int crossings = 0;
	float prev = 0.f;
	int n = 48000;
	for (int i = 0; i < n; ++i) {
		e->process(c, o);
		if (i > 100 && ((prev < 0.f && o.sine[0] >= 0.f) || (prev > 0.f && o.sine[0] <= 0.f)))
			crossings++;
		prev = o.sine[0];
	}
	float hz = (float) crossings * 0.5f;
	CHECK(hz > 420.f && hz < 460.f);
}

static void testPartialsGate() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	SpectralControls c;
	c.freq[0] = knobForHz(220.f);
	c.slide[0] = 0.4f;
	c.focus[0] = 0.5f;
	c.partials[0] = 0.f;
	SpectralOutputs o;
	std::vector<float> buf;
	for (int i = 0; i < 4800; ++i) {
		e->process(c, o);
		buf.push_back(o.odd[0]);
	}
	CHECK(rms(buf) < 1e-4f);
	c.partials[0] = 1.f;
	buf.clear();
	for (int i = 0; i < 4800; ++i) {
		e->process(c, o);
		buf.push_back(o.odd[0]);
	}
	CHECK(rms(buf) > 0.01f);
}

static void testOddEvenSplit() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	SpectralControls c;
	c.freq[0] = knobForHz(220.f);
	c.slide[0] = 0.f; // sine spectrum: odd only
	c.partials[0] = 1.f;
	c.focus[0] = 0.5f;
	SpectralOutputs o;
	std::vector<float> odd, even;
	for (int i = 0; i < 4800; ++i) {
		e->process(c, o);
		odd.push_back(o.odd[0]);
		even.push_back(o.even[0]);
	}
	CHECK(rms(odd) > 0.05f);
	CHECK(rms(even) < 1e-3f);
	c.slide[0] = 0.5f; // saw/square region: both
	odd.clear();
	even.clear();
	for (int i = 0; i < 4800; ++i) {
		e->process(c, o);
		odd.push_back(o.odd[0]);
		even.push_back(o.even[0]);
	}
	CHECK(rms(odd) > 0.01f);
	CHECK(rms(even) > 0.01f);
}

static void testSamAnalysis() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAM;
	SpectralControls c;
	c.slide[0] = knobForHz(1000.f);
	c.focus[0] = 0.2f;
	c.partials[0] = 1.f;
	c.inLevel[0] = 1.f;
	float phase = 0.f;
	float inc = 1000.f / 48000.f;
	SpectralOutputs o;
	for (int i = 0; i < 24000; ++i) {
		phase += inc;
		if (phase >= 1.f)
			phase -= 1.f;
		c.audioIn[0] = 0.8f * std::sin(6.2831853f * phase);
		e->process(c, o);
	}
	float h1 = e->debugPartial(0, 0);
	float h2 = e->debugPartial(0, 1);
	float h3 = e->debugPartial(0, 2);
	CHECK(h1 > 0.1f);
	CHECK(h2 < 0.08f);
	CHECK(h3 < 0.08f);
	// The analyzer is pitch-independent: the output pitch is the Frequency
	// control, not the analysis fundamental.
	CHECK(e->status.freqHz[0] > 300.f);
}

static void testArrayRecordAndPlayback() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAM;
	SpectralControls c;
	c.slide[0] = knobForHz(500.f);
	c.focus[0] = 0.3f;
	c.partials[0] = 1.f;
	c.inLevel[0] = 1.f;
	SpectralOutputs o;
	float phase = 0.f;
	float inc = 500.f / 48000.f;
	for (int i = 0; i < 4800; ++i) {
		phase += inc;
		if (phase >= 1.f)
			phase -= 1.f;
		c.audioIn[0] = 0.7f * std::sin(6.2831853f * phase);
		e->process(c, o);
	}
	CHECK(e->startRecording(0));
	for (int i = 0; i < 53500; ++i) {
		phase += inc;
		if (phase >= 1.f)
			phase -= 1.f;
		c.audioIn[0] = 0.7f * std::sin(6.2831853f * phase);
		e->process(c, o);
	}
	CHECK(e->array(0, 0).count == 1024);
	CHECK(e->array(0, 0).user);
	// A captured sine spectrum should play back as an odd-only spectrum.
	e->mode[0] = SPECTRAL_SAO;
	c.slide[0] = 0.f;
	c.freq[0] = knobForHz(300.f);
	std::vector<float> odd, even;
	for (int i = 0; i < 9600; ++i) {
		e->process(c, o);
		odd.push_back(o.odd[0]);
		even.push_back(o.even[0]);
	}
	CHECK(rms(odd) > 0.005f);
	CHECK(rms(even) < rms(odd) * 0.2f);
}

static void testArrayRoundTrip() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	std::vector<float> data(8 * SPECTRAL_PARTIALS, 0.f);
	for (int i = 0; i < 8; ++i)
		for (int n = 0; n < SPECTRAL_PARTIALS; ++n)
			data[i * SPECTRAL_PARTIALS + n] = (float) (i + 1) / (float) (n + 1);
	e->loadArray(1, 3, data.data(), 8);
	CHECK(e->array(1, 3).count == 8);
	CHECK(e->array(1, 3).user);
	std::vector<float> out(8 * SPECTRAL_PARTIALS, 0.f);
	int n = e->copyArray(1, 3, out.data(), 8);
	CHECK(n == 8);
	bool same = true;
	for (size_t i = 0; i < data.size(); ++i)
		if (std::fabs(data[i] - out[i]) > 1e-6f)
			same = false;
	CHECK(same);
}

static void testWavRoundTrip() {
	const int frames = 4;
	std::vector<float> data(frames * SPECTRAL_PARTIALS, 0.f);
	for (int i = 0; i < frames; ++i)
		for (int n = 0; n < SPECTRAL_PARTIALS; ++n)
			data[i * SPECTRAL_PARTIALS + n] = std::sin((float) (i * 17 + n) * 0.013f);
	std::string path = "/tmp/spectraweave-test-array.wav";
	CHECK(SpectralArrayWav::write(path, data.data(), frames, SPECTRAL_PARTIALS));
	std::vector<float> read;
	int f = 0, ch = 0;
	CHECK(SpectralArrayWav::read(path, read, f, ch));
	CHECK(f == frames);
	CHECK(ch == SPECTRAL_PARTIALS);
	bool same = read.size() == data.size();
	if (same)
		for (size_t i = 0; i < data.size(); ++i)
			if (std::fabs(data[i] - read[i]) > 1e-6f)
				same = false;
	CHECK(same);
	std::remove(path.c_str());
}

static void testCVOutputs() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	e->subMode[0] = SPECTRAL_SUB_TRIANGLE;
	SpectralControls c;
	SpectralOutputs o;
	float lo = 10.f, hi = -10.f;
	for (int i = 0; i < 24000; ++i) {
		e->process(c, o);
		CHECK(finite(o.sub[0]));
		lo = std::min(lo, o.sub[0]);
		hi = std::max(hi, o.sub[0]);
		CHECK(o.subIsCv[0]);
	}
	CHECK(lo < 0.05f);
	CHECK(hi > 0.95f);
	e->subMode[0] = SPECTRAL_SUB_STEPPED;
	for (int i = 0; i < 24000; ++i) {
		e->process(c, o);
		CHECK(finite(o.sub[0]));
		CHECK(o.sub[0] >= 0.f && o.sub[0] <= 1.f);
	}
}

static void testNoiseChaosStability() {
	for (int md = SPECTRAL_NOISE; md <= SPECTRAL_CHAOS; ++md) {
		std::unique_ptr<SpectralEngine> e(new SpectralEngine());
		e->prepare(48000.f);
		e->mode[0] = md;
		SpectralControls c;
		c.freq[0] = 0.95f;
		c.slide[0] = 1.f;
		c.focus[0] = 1.f;
		c.partials[0] = 1.f;
		c.inLevel[0] = 1.f;
		c.fmA = 1.f;
		SpectralOutputs o;
		for (int i = 0; i < 96000; ++i) {
			e->process(c, o);
			CHECK(finite(o.odd[0]));
			CHECK(finite(o.even[0]));
			CHECK(finite(o.sine[0]));
			CHECK(std::fabs(o.odd[0]) <= 1.001f);
			CHECK(std::fabs(o.even[0]) <= 1.001f);
		}
	}
}

static void testSampleRates() {
	for (int rate : {44100, 96000}) {
		std::unique_ptr<SpectralEngine> e(new SpectralEngine());
		e->prepare((float) rate);
		e->mode[0] = SPECTRAL_SAO;
		SpectralControls c;
		c.freq[0] = knobForHz(440.f);
		c.slide[0] = 0.f;
		c.partials[0] = 1.f;
		SpectralOutputs o;
		int crossings = 0;
		float prev = 0.f;
		int n = rate;
		for (int i = 0; i < n; ++i) {
			e->process(c, o);
			if (i > 100 && ((prev < 0.f && o.sine[0] >= 0.f) || (prev > 0.f && o.sine[0] <= 0.f)))
				crossings++;
			prev = o.sine[0];
		}
		float hz = (float) crossings * 0.5f;
		CHECK(hz > 420.f && hz < 460.f);
	}
}

static void testClockedArrayRecord() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAM;
	SpectralControls c;
	c.clockConnected[0] = true;
	c.slide[0] = knobForHz(500.f);
	c.focus[0] = 0.3f;
	c.partials[0] = 1.f;
	c.inLevel[0] = 1.f;
	SpectralOutputs o;
	float phase = 0.f;
	float inc = 500.f / 48000.f;
	for (int i = 0; i < 200; ++i) {
		phase += inc;
		if (phase >= 1.f)
			phase -= 1.f;
		c.audioIn[0] = 0.7f * std::sin(6.2831853f * phase);
		e->process(c, o);
	}
	// A recent clock edge makes the next recording clocked.
	e->clockEdge(0, true);
	e->process(c, o);
	CHECK(e->startRecording(0));
	for (int k = 0; k < 10; ++k) {
		e->clockEdge(0, true);
		for (int i = 0; i < 20; ++i) {
			phase += inc;
			if (phase >= 1.f)
				phase -= 1.f;
			c.audioIn[0] = 0.7f * std::sin(6.2831853f * phase);
			e->process(c, o);
		}
	}
	CHECK(e->recordedCount(0) == 10);
	e->stopRecording(0);
	CHECK(e->array(0, 0).count == 10);
	CHECK(e->array(0, 0).user);
}

static void testPlanarArray() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	e->planar[0] = true;
	SpectralControls c;
	c.freq[0] = knobForHz(220.f);
	c.slide[0] = 0.3f;
	c.focus[0] = 0.7f;
	c.partials[0] = 1.f;
	SpectralOutputs o;
	float peak = 0.f;
	for (int i = 0; i < 9600; ++i) {
		e->process(c, o);
		CHECK(finite(o.odd[0]));
		peak = std::max(peak, std::fabs(o.odd[0]));
	}
	CHECK(peak > 0.01f);
	CHECK(e->status.arrayPos[0] >= 0.f);
}

static void testTuningBeacon() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	e->mode[1] = SPECTRAL_SAO;
	SpectralControls c;
	c.freq[0] = knobForHz(220.f);
	c.freq[1] = knobForHz(330.f);
	SpectralOutputs o;
	for (int i = 0; i < 100; ++i)
		e->process(c, o);
	CHECK(e->status.tuning == 1);
	c.freq[1] = knobForHz(275.f); // 5:4
	for (int i = 0; i < 100; ++i)
		e->process(c, o);
	CHECK(e->status.tuning == 2);
}

static void testFollow() {
	std::unique_ptr<SpectralEngine> e(new SpectralEngine());
	e->prepare(48000.f);
	e->mode[0] = SPECTRAL_SAO;
	e->mode[1] = SPECTRAL_SAO;
	e->followMode = SPECTRAL_FOLLOW_ON;
	SpectralControls c;
	c.freq[0] = knobForHz(220.f);
	c.freq[1] = 0.5f; // zero offset
	SpectralOutputs o;
	for (int i = 0; i < 100; ++i)
		e->process(c, o);
	CHECK(std::fabs(e->status.freqHz[1] / e->status.freqHz[0] - 1.f) < 0.001f);
	c.freq[1] = 0.625f; // +1 octave in the Follow law (0.125 * 8)
	for (int i = 0; i < 100; ++i)
		e->process(c, o);
	CHECK(std::fabs(e->status.freqHz[1] / e->status.freqHz[0] - 2.f) < 0.01f);
}

int main() {
	testFrequencyMapping();
	testPartialsMap();
	testOscillatorFrequency();
	testPartialsGate();
	testOddEvenSplit();
	testSamAnalysis();
	testArrayRecordAndPlayback();
	testArrayRoundTrip();
	testWavRoundTrip();
	testCVOutputs();
	testNoiseChaosStability();
	testSampleRates();
	testClockedArrayRecord();
	testPlanarArray();
	testTuningBeacon();
	testFollow();
	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return 1;
	}
	std::cout << "spectraweave tests passed\n";
	return 0;
}
