#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "dsp/GeneSizeMap.hpp"
#include "dsp/MorphMap.hpp"
#include "dsp/ReelBuffer.hpp"
#include "dsp/SpliceMap.hpp"
#include "dsp/TapeEngine.hpp"
#include "dsp/VariSpeedMap.hpp"
#include "io/WavReel.hpp"

using namespace tapefield;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __LINE__ << ": " #cond "\n"; failures++; } } while (0)

static void testReelAndSplices() {
	ReelBuffer r;
	r.resize(48000);
	CHECK(r.capacityFrames > 8000000);
	r.lengthFrames = 1000;
	for (int i = 0; i < 1000; i++) {
		float* f = r.frame(i);
		f[0] = (float) i / 1000.f;
		f[1] = -f[0];
	}
	float l, rr;
	r.readFrameCubic(100.5f, l, rr);
	CHECK(std::fabs(l - 0.1005f) < 0.002f);
	CHECK(std::fabs(rr + 0.1005f) < 0.002f);

	SpliceMap s;
	CHECK(s.spliceCount() == 1);
	CHECK(s.addMarker(200, r.lengthFrames));
	CHECK(s.addMarker(500, r.lengthFrames));
	CHECK(s.spliceCount() == 3);
	CHECK(s.spliceStart(1, r.lengthFrames) == 200);
	CHECK(s.spliceEnd(1, r.lengthFrames) == 500);
	s.selected = 1;
	CHECK(s.deleteNextMarker());
	CHECK(s.spliceCount() == 2);

	// Deleting a middle splice preserves the opening boundary.
	ReelBuffer d;
	d.resize(48000);
	d.lengthFrames = 1000;
	SpliceMap dm;
	dm.addMarker(250, d.lengthFrames);
	dm.addMarker(500, d.lengthFrames);
	dm.addMarker(750, d.lengthFrames);
	dm.selected = 1;
	dm.deleteSpliceAudio(d);
	CHECK(d.lengthFrames == 750);
	CHECK(dm.markerCount == 2);
	CHECK(dm.markers[0] == 250);
	CHECK(dm.markers[1] == 500);
}

static void testMaps() {
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(0.5f)) < 1e-6f);
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(VariSpeedMap::unityForward()) - 1.f) < 1e-5f);
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(VariSpeedMap::unityReverse()) + 1.f) < 1e-5f);
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(1.f) - 2.f) < 1e-4f);
	// Full counterclockwise is a fast reverse, and speed grows monotonically away from the stop.
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(0.f) + 2.f) < 1e-4f);
	float prevF = 0.f, prevR = 0.f;
	bool monotonic = true;
	for (int i = 0; i <= 1000; i++) {
		float x = 0.5f + 0.5f * i / 1000.f;
		float f = VariSpeedMap::knobToSpeed(x);
		float r = -VariSpeedMap::knobToSpeed(1.f - x);
		if (f < prevF - 1e-6f || r < prevR - 1e-6f)
			monotonic = false;
		prevF = f;
		prevR = r;
	}
	CHECK(monotonic);
	// Just past the stop is about 26 semitones below unity.
	float nearStop = VariSpeedMap::knobToSpeed(0.5f + 6.1f / 298.8f);
	CHECK(nearStop > 0.2f && nearStop < 0.28f);
	CHECK(std::fabs(GeneSizeMap::knobToSeconds(0.f, 10.f) - 10.f) < 1e-5f);
	CHECK(GeneSizeMap::knobToSeconds(1.f, 10.f) < 0.001f);
	CHECK(std::fabs(MorphMap::density(MorphMap::seamless()) - 1.f) < 1e-5f);
	CHECK(MorphMap::density(0.f) < 0.9f);
	CHECK(std::fabs(MorphMap::density(MorphMap::X(-30.f)) - 2.f) < 1e-3f);
	CHECK(std::fabs(MorphMap::density(MorphMap::X(30.f)) - 3.f) < 1e-3f);
	CHECK(std::fabs(MorphMap::density(1.f) - 4.f) < 1e-3f);
	CHECK(MorphMap::evaluate(MorphMap::X(70.f)).pitchProb == 0.f);
	CHECK(MorphMap::evaluate(1.f).pitchProb > 0.99f);
}

static void testWav(const ReelBuffer& r, const SpliceMap& s) {
	std::string err;
	std::string path = "build-test-reel.wav";
	CHECK(saveWavReel(path, r, s, err));
	WavReelData d;
	CHECK(loadWavReel(path, d, err));
	CHECK(d.frames == r.lengthFrames);
	CHECK(d.cueFrames.size() == (size_t) s.markerCount);
	for (size_t i = 0; i < d.cueFrames.size() && i < (size_t) s.markerCount; ++i)
		CHECK(d.cueFrames[i] == s.markers[i]);
	// Byte layout: 18-byte fmt with cbSize, and dwPosition == dwSampleOffset.
	FILE* f = std::fopen(path.c_str(), "rb");
	CHECK(f != nullptr);
	if (f) {
		std::vector<unsigned char> b(4096);
		size_t n = std::fread(b.data(), 1, b.size(), f);
		std::fseek(f, 0, SEEK_END);
		long size = std::ftell(f);
		std::fseek(f, size - (long) (12 + 24 * s.markerCount), SEEK_SET);
		std::vector<unsigned char> cue((size_t) (12 + 24 * s.markerCount));
		size_t m = std::fread(cue.data(), 1, cue.size(), f);
		std::fclose(f);
		CHECK(n > 40 && m == cue.size());
		auto u32 = [](const unsigned char* p) { return (unsigned) p[0] | (unsigned) p[1] << 8 | (unsigned) p[2] << 16 | (unsigned) p[3] << 24; };
		CHECK(std::memcmp(&b[12], "fmt ", 4) == 0 && u32(&b[16]) == 18);
		CHECK(std::memcmp(cue.data(), "cue ", 4) == 0);
		for (int i = 0; i < s.markerCount; ++i) {
			const unsigned char* pt = &cue[12 + 24 * i];
			CHECK(u32(pt + 4) == (unsigned) s.markers[i]);
			CHECK(std::memcmp(pt + 8, "data", 4) == 0);
			CHECK(u32(pt + 20) == (unsigned) s.markers[i]);
		}
	}
	// Markers closer than the interactive minimum gap still survive import.
	SpliceMap close;
	close.addMarker(100, r.lengthFrames, 1);
	close.addMarker(101, r.lengthFrames, 1);
	CHECK(saveWavReel(path, r, close, err));
	CHECK(loadWavReel(path, d, err));
	CHECK(d.cueFrames.size() == 2);
	SpliceMap restored;
	restored.setMarkers(d.cueFrames.data(), (int) d.cueFrames.size(), d.frames);
	CHECK(restored.markerCount == 2);
	std::remove(path.c_str());
}

static void testEngine() {
	ReelState st;
	st.reel.resize(48000);
	TapeEngine e;
	e.setState(&st);
	st.reel.lengthFrames = 0;

	TapeControls c;
	c.sos = 0.f;
	c.variSpeed = VariSpeedMap::unityForward();
	c.gene = 0.f;
	c.morph = MorphMap::seamless();

	TapeIO in, out;
	in.audioL = 0.f;
	in.audioR = 0.f;

	// REC press then release starts recording.
	c.recButton = true;
	for (int i = 0; i < 4; i++)
		e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.recording);

	for (int i = 0; i < 24000; i++) {
		in.audioL = 0.4f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
		in.audioR = in.audioL;
		e.process(c, in, out, 1.f / 48000.f);
	}
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(!e.recording);
	CHECK(st.reel.lengthFrames > 20000);

	c.sos = 1.f;
	float peak = 0.f;
	for (int i = 0; i < 4800; i++) {
		in.audioL = in.audioR = 0.f;
		e.process(c, in, out, 1.f / 48000.f);
		peak = std::max(peak, std::fabs(out.audioL));
	}
	CHECK(peak > 0.05f);
	CHECK(e.status.spliceCount == 1);

	// TLA should overwrite inside the existing splice without extending it.
	int before = st.reel.lengthFrames;
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.recording);
	for (int i = 0; i < 4800; i++) {
		in.audioL = in.audioR = 0.1f;
		e.process(c, in, out, 1.f / 48000.f);
	}
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(!e.recording);
	CHECK(st.reel.lengthFrames == before);

	// Record-into-new-splice adds a marker and extends the reel.
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.recording);
	for (int i = 0; i < 4800; i++)
		e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(!e.recording);
	CHECK(st.splices.spliceCount() == 2);
	CHECK(st.reel.lengthFrames > before);
}


static void testTimeStretchAndCombos() {
	ReelState st;
	st.reel.resize(48000);
	st.reel.lengthFrames = 48000;
	for (int i = 0; i < 48000; i++) {
		float* f = st.reel.frame(i);
		f[0] = f[1] = 0.3f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
	}
	TapeEngine e;
	e.setState(&st);

	TapeControls c;
	c.sos = 1.f;
	c.gene = 0.30f;
	c.variSpeed = VariSpeedMap::unityForward();
	c.morph = 0.70f;
	c.clockConnected = true;
	c.reelBankCount = 3;
	c.activeReelSlot = 1;

	TapeIO in, out;
	in.audioL = in.audioR = 0.f;
	float peak = 0.f;
	for (int i = 0; i < 48000 * 2; i++) {
		bool clk = (i % 4800) == 0;
		c.clockGate = clk;
		e.process(c, in, out, 1.f / 48000.f);
		peak = std::max(peak, std::fabs(out.audioL));
	}
	CHECK(e.status.timeStretch);
	CHECK(e.status.stretchFactor > 0.05f && e.status.stretchFactor < 20.f);
	CHECK(peak > 0.01f);

	// Enter and exit Reel Mode with SPLICE + REC.
	c.clockConnected = false;
	c.clockGate = false;
	c.spliceButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.reelMode);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(!e.reelMode);

	// Hold REC, press SHIFT requests an input gain step.
	c.recButton = false;
	c.spliceButton = false;
	c.shiftButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	uint32_t beforeGain = e.status.inputGainCycleRequest;
	c.shiftButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.status.inputGainCycleRequest == beforeGain + 1);
	c.shiftButton = false;
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
}


static void testHoldCombos() {
	ReelState st;
	st.reel.resize(48000);
	st.reel.lengthFrames = 48000;
	st.splices.addMarker(12000, 48000);
	st.splices.addMarker(24000, 48000);
	st.splices.addMarker(36000, 48000);
	TapeEngine e;
	e.setState(&st);
	TapeControls c;
	TapeIO in, out;

	// A short SHIFT + SPLICE press deletes one marker.
	c.shiftButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.shiftButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(st.splices.markerCount == 2);

	// SHIFT + SPLICE held for 3 s deletes all markers, keeps audio.
	c.shiftButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = true;
	for (int i = 0; i < 48000 * 3 + 4800; i++)
		e.process(c, in, out, 1.f / 48000.f);
	c.spliceButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.shiftButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(st.splices.markerCount == 0);
	CHECK(st.reel.lengthFrames == 48000);

	// SHIFT + REC held for 3 s clears the reel.
	c.shiftButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	for (int i = 0; i < 48000 * 3 + 4800; i++)
		e.process(c, in, out, 1.f / 48000.f);
	c.recButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	c.shiftButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	// Clearing the reel is heavy work, handed to the module's worker thread.
	CHECK(e.status.heavyType == TapeEngine::HEAVY_CLEAR_REEL);
	CHECK(e.status.heavyRequest >= 1);
	st.splices.clearReel(st.reel);

	// Reel-mode delete request is raised by SHIFT + REC.
	c.reelBankCount = 2;
	c.activeReelSlot = 0;
	c.spliceButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.reelMode);
	c.recButton = false;
	c.spliceButton = false;
	e.process(c, in, out, 1.f / 48000.f);
	uint32_t before = e.status.reelDeleteRequest;
	c.shiftButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	c.recButton = true;
	e.process(c, in, out, 1.f / 48000.f);
	CHECK(e.status.reelDeleteRequest == before + 1);
}


static void testSlowReversePrecision() {
	ReelState st;
	st.reel.resize(48000);
	st.reel.lengthFrames = 48000 * 8;
	for (int i = 0; i < st.reel.lengthFrames; i++) {
		float* f = st.reel.frame(i);
		f[0] = f[1] = 0.35f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
	}
	float knob = 0.5f - 20.f / 298.8f; // slow reverse
	float speed = std::fabs(VariSpeedMap::knobToSpeed(knob));
	TapeEngine e;
	e.vari = knob;
	e.setHostRate(48000.f);
	e.setState(&st);
	TapeControls c;
	c.sos = 1.f;
	c.gene = 0.f;
	c.variSpeed = knob;
	c.morph = MorphMap::seamless();
	TapeIO in, out;
	std::vector<float> rendered;
	for (int i = 0; i < 48000 * 4; i++) {
		e.process(c, in, out, 1.f / 48000.f);
		rendered.push_back(out.audioL);
	}
	int crossings = 0;
	for (int i = 48000 * 3 + 1; i < 48000 * 4; i++)
		if ((rendered[i - 1] < 0.f) != (rendered[i] < 0.f))
			crossings++;
	float freq = crossings / 2.f;
	CHECK(std::fabs(freq - 220.f * speed) < 1.5f);
}


static void testTransparentLoop() {
	ReelState st;
	st.reel.resize(48000);
	st.reel.lengthFrames = 48000 * 2;
	for (int i = 0; i < st.reel.lengthFrames; i++) {
		float* f = st.reel.frame(i);
		f[0] = f[1] = 0.35f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
	}
	TapeEngine e;
	e.vari = VariSpeedMap::unityForward();
	e.setState(&st);
	TapeControls c;
	c.sos = 1.f;
	c.gene = 0.f;
	c.variSpeed = VariSpeedMap::unityForward();
	c.morph = MorphMap::seamless();
	TapeIO in, out;
	float maxErr = 0.f;
	for (int i = 0; i < 48000; i++) {
		e.process(c, in, out, 1.f / 48000.f);
		if (i > 1000) {
			float expected = 0.35f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
			maxErr = std::max(maxErr, std::fabs(out.audioL - expected));
		}
	}
	CHECK(maxErr < 5e-3f); // only the 2 Hz AC coupling differs
}


static const float DT = 1.f / 48000.f;

static std::unique_ptr<ReelState> makeReel(int frames, bool noise) {
	std::unique_ptr<ReelState> st(new ReelState);
	st->reel.allocate();
	st->reel.lengthFrames = frames;
	uint32_t r = 1;
	for (int i = 0; i < frames; i++) {
		float v;
		if (noise) {
			r = r * 1664525u + 1013904223u;
			v = ((r >> 8) / 16777216.f * 2.f - 1.f) * 0.5f;
		}
		else {
			v = 0.5f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
		}
		float* f = st->reel.frame(i);
		f[0] = f[1] = v;
	}
	return st;
}

static TapeControls unityControls() {
	TapeControls c;
	c.sos = 1.f;
	c.variSpeed = VariSpeedMap::unityForward();
	c.morph = MorphMap::seamless();
	return c;
}

static double rmsOf(const std::vector<float>& x, size_t a, size_t b) {
	double s = 0.0;
	for (size_t i = a; i < b; i++)
		s += x[i] * x[i];
	return std::sqrt(s / (double) (b - a));
}

// Gene playback keeps unity gain and seamless genes have no level dips.
static void testGeneLevels() {
	auto level = [](float gene, float morph) {
		auto st = makeReel(48000 * 2, true);
		TapeEngine e;
		e.setHostRate(48000.f);
		e.setState(st.get());
		TapeControls c = unityControls();
		c.gene = gene;
		c.morph = morph;
		TapeIO in, out;
		std::vector<float> y;
		for (int i = 0; i < 48000 * 3; i++) {
			e.process(c, in, out, DT);
			y.push_back(out.audioL);
		}
		return 20.0 * std::log10(rmsOf(y, 48000, 48000 * 3) / 0.288675);
	};
	double cont = level(0.f, MorphMap::seamless());
	for (float g : {0.f, 0.3f}) {
		for (float m : {0.3f, MorphMap::seamless(), 0.6f}) {
			double l = level(g, m);
			CHECK(std::fabs(l - cont) < 1.5);
		}
	}

	auto st = makeReel(48000 * 4, true);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	c.gene = 0.25f;
	TapeIO in, out;
	std::vector<float> y;
	for (int i = 0; i < 48000 * 4; i++) {
		e.process(c, in, out, DT);
		y.push_back(out.audioL);
	}
	float mn = 1e9f, mx = -1e9f;
	for (size_t i = 48000; i + 240 < y.size(); i += 240) {
		float db = 20.f * std::log10((float) rmsOf(y, i, i + 240) + 1e-9f);
		mn = std::min(mn, db);
		mx = std::max(mx, db);
	}
	CHECK(mx - mn < 6.f); // the old engine dipped 37 dB at each gene boundary
}

// Without a clock, genes loop at the Slide position instead of scanning.
static void testGenesLoop() {
	auto st = makeReel(48000 * 4, true);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	c.gene = 0.6f;
	c.slide = 0.5f;
	TapeIO in, out;
	std::vector<double> starts;
	for (int i = 0; i < 48000 * 2; i++) {
		e.process(c, in, out, DT);
		if (i > 24000 && e.leadAge < 1.5 * DT)
			starts.push_back(e.leadPos);
	}
	CHECK(starts.size() > 10);
	double lo = 1e18, hi = -1e18;
	for (double p : starts) {
		lo = std::min(lo, p);
		hi = std::max(hi, p);
	}
	CHECK(hi - lo < 2.0);
	CHECK(lo > 48000.0); // around the middle of the splice

	// With a clock, each pulse steps the anchor forward by one gene.
	c.clockConnected = true;
	std::vector<double> clocked;
	for (int i = 0; i < 48000 * 2; i++) {
		c.clockGate = (i % 4800) < 50;
		e.process(c, in, out, DT);
		if (e.leadAge < 1.5 * DT && (i % 4800) == 0)
			clocked.push_back(e.leadPos);
	}
	CHECK(clocked.size() >= 5);
	if (clocked.size() >= 3)
		CHECK(clocked[2] > clocked[1] && clocked[1] > clocked[0]);
}

// Pitch transposition only appears near the top of Morph.
static void testMorphPitch() {
	for (float m : {0.5f, 0.7f, 1.f}) {
		auto st = makeReel(48000 * 4, false);
		TapeEngine e;
		e.setHostRate(48000.f);
		e.setState(st.get());
		TapeControls c = unityControls();
		c.morph = m;
		c.gene = 0.4f;
		TapeIO in, out;
		int transposed = 0, total = 0;
		for (int i = 0; i < 48000 * 4; i++) {
			e.process(c, in, out, DT);
			for (auto& v : e.voices) {
				if (v.active && !v.tail && v.age < 1.5 * DT) {
					total++;
					if (v.ratio != 1.f)
						transposed++;
				}
			}
		}
		CHECK(total > 50);
		if (m < 0.75f)
			CHECK(transposed == 0);
		else
			CHECK(transposed > total / 10);
	}
}

// Sound-on-sound fully clockwise with nothing at the input leaves the reel untouched.
static void testFrozenLoop() {
	for (float gene : {0.f, 0.3f}) {
		auto st = makeReel(48000, true);
		std::vector<float> orig(st->reel.samples.begin(), st->reel.samples.begin() + 96000);
		TapeEngine e;
		e.setHostRate(48000.f);
		e.setState(st.get());
		TapeControls c = unityControls();
		c.gene = gene;
		TapeIO in, out;
		c.recButton = true;
		e.process(c, in, out, DT);
		c.recButton = false;
		e.process(c, in, out, DT);
		CHECK(e.recording);
		for (int i = 0; i < 48000 * 5; i++)
			e.process(c, in, out, DT);
		double err = 0.0, ref = 0.0;
		for (int i = 0; i < 96000; i++) {
			err += (st->reel.samples[i] - orig[i]) * (st->reel.samples[i] - orig[i]);
			ref += orig[i] * orig[i];
		}
		CHECK(10.0 * std::log10(err / ref + 1e-30) < -60.0);
	}
}

// Time-lag accumulation stays in the splice where recording started.
static void testRecordStaysInSplice() {
	auto st = makeReel(48000 * 2, true);
	st->splices.addMarker(48000, st->reel.lengthFrames, 1);
	std::vector<float> second(st->reel.samples.begin() + 96000, st->reel.samples.begin() + 192000);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	c.sos = 0.5f;
	TapeIO in, out;
	in.audioL = in.audioR = 0.2f;
	c.recButton = true;
	e.process(c, in, out, DT);
	c.recButton = false;
	e.process(c, in, out, DT);
	CHECK(e.recording);
	c.organize = 1.f; // move Organize to the second splice while recording
	for (int i = 0; i < 48000 * 3; i++)
		e.process(c, in, out, DT);
	bool same = std::equal(second.begin(), second.end(), st->reel.samples.begin() + 96000);
	CHECK(same);
}

// Play held high keeps looping; low stops at the end of the gene or splice.
static void testPlayGate() {
	auto st = makeReel(48000, false);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	c.playConnected = true;
	c.playGate = true;
	TapeIO in, out;
	for (int i = 0; i < 48000 * 3; i++)
		e.process(c, in, out, DT);
	CHECK(e.playing);
	c.playGate = false;
	int last = -1;
	for (int i = 0; i < 48000 * 2; i++) {
		e.process(c, in, out, DT);
		if (std::fabs(out.audioL) > 1e-3f)
			last = i;
	}
	CHECK(!e.playing);
	CHECK(last < 48000 + 2400);

	// Momentary: silence a few ms after the gate falls.
	TapeEngine m;
	m.setHostRate(48000.f);
	m.setState(st.get());
	m.opt.pmod = 1;
	c.playGate = true;
	for (int i = 0; i < 24000; i++)
		m.process(c, in, out, DT);
	c.playGate = false;
	last = -1;
	for (int i = 0; i < 4800; i++) {
		m.process(c, in, out, DT);
		if (std::fabs(out.audioL) > 1e-3f)
			last = i;
	}
	CHECK(last < 480);
}

// More Morph = more gene ends = more EOSG edges, never merged into a constant high.
static void testEosgRate() {
	int prev = 0;
	for (float m : {MorphMap::seamless(), 0.4f, 0.6f, 1.f}) {
		auto st = makeReel(48000 * 4, false);
		TapeEngine e;
		e.setHostRate(48000.f);
		e.setState(st.get());
		TapeControls c = unityControls();
		c.morph = m;
		c.gene = 0.5f;
		TapeIO in, out;
		int edges = 0;
		bool pe = false;
		for (int i = 48000; i < 48000 * 5; i++) {
			e.process(c, in, out, DT);
			bool g = e.eosgTimer > 0.f && e.eosgGap <= 0.f;
			if (g && !pe)
				edges++;
			pe = g;
		}
		CHECK(edges > prev);
		prev = edges;
	}
}

// Organize lands at the end of the current gene, not the end of the splice.
static void testOrganizeAtGeneEnd() {
	auto st = makeReel(48000 * 8, false);
	st->splices.addMarker(48000 * 4, st->reel.lengthFrames, 1);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	c.gene = 0.5f;
	TapeIO in, out;
	for (int i = 0; i < 4800; i++)
		e.process(c, in, out, DT);
	c.organize = 1.f;
	int changedAt = -1;
	for (int i = 0; i < 48000; i++) {
		e.process(c, in, out, DT);
		if (e.currentSplice == 1 && changedAt < 0)
			changedAt = i;
	}
	CHECK(changedAt >= 0 && changedAt < 9600);
}

// The reel runs at 48 kHz whatever the host rate.
static void testHostRate() {
	auto st = makeReel(48000, false);
	TapeEngine e;
	e.setHostRate(44100.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	TapeIO in, out;
	int zc = 0;
	float p = 0.f;
	for (int i = 0; i < 44100 * 2; i++) {
		e.process(c, in, out, 1.f / 44100.f);
		if (p < 0.f && out.audioL >= 0.f)
			zc++;
		p = out.audioL;
	}
	CHECK(std::abs(zc - 440) <= 3);
}

// A clock on Play locks deletes.
static void testDeleteLock() {
	auto st = makeReel(48000, false);
	st->splices.addMarker(24000, 48000, 1);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c = unityControls();
	c.playConnected = true;
	TapeIO in, out;
	for (int i = 0; i < 48000; i++) {
		c.playGate = (i % 12000) < 100;
		e.process(c, in, out, DT);
	}
	CHECK(e.status.deleteLocked);
	c.shiftButton = true;
	e.process(c, in, out, DT);
	c.spliceButton = true;
	e.process(c, in, out, DT);
	c.spliceButton = false;
	e.process(c, in, out, DT);
	c.shiftButton = false;
	e.process(c, in, out, DT);
	CHECK(st->splices.markerCount == 1);
}

// rsop swaps REC and REC+SPLICE.
static void testRsop() {
	auto st = makeReel(48000, false);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	e.opt.rsop = 1;
	TapeControls c = unityControls();
	TapeIO in, out;
	c.recButton = true;
	e.process(c, in, out, DT);
	c.recButton = false;
	e.process(c, in, out, DT);
	for (int i = 0; i < 4800; i++)
		e.process(c, in, out, DT);
	c.recButton = true;
	e.process(c, in, out, DT);
	c.recButton = false;
	e.process(c, in, out, DT);
	CHECK(st->splices.spliceCount() == 2);
}

// Wild: genes start somewhere new, a looping splice keeps its length, an
// overdub is left alone, and two reels that differ by a hair part company.
static void testWild() {
	const int L = 48000;
	auto makeReel = [&](float offset) {
		std::unique_ptr<ReelState> st(new ReelState());
		st->reel.allocate();
		for (int i = 0; i < 2 * L; ++i) {
			float* f = st->reel.frame(i);
			f[0] = f[1] = 0.4f * std::sin(2.f * 3.14159265f * (100.f * i / 48000.f + 60.f * (i / 48000.f) * (i / 48000.f))) + offset;
		}
		st->reel.lengthFrames = 2 * L;
		return st;
	};
	// Gene mode: where each gene starts, 0..1 across the reel.
	auto geneStarts = [&](float wild, float offset) {
		std::unique_ptr<ReelState> st = makeReel(offset);
		TapeEngine e;
		e.setHostRate(48000.f);
		e.setState(st.get());
		TapeControls c;
		c.gene = 0.6f;
		c.wild = wild;
		TapeIO in, out;
		std::vector<double> starts;
		uint32_t seen = e.instanceCounter;
		for (int i = 0; i < 48000 * 6; ++i) {
			e.process(c, in, out, 1.f / 48000.f);
			CHECK(std::isfinite(out.audioL) && std::fabs(out.audioL) <= 2.f);
			if (e.instanceCounter != seen) {
				seen = e.instanceCounter;
				starts.push_back(e.leadPos / (2.0 * L));
			}
		}
		return starts;
	};
	auto range = [](const std::vector<double>& v) {
		return *std::max_element(v.begin(), v.end()) - *std::min_element(v.begin(), v.end());
	};
	CHECK(range(geneStarts(0.f, 0.f)) < 1e-3);
	CHECK(range(geneStarts(NAN, 0.f)) < 1e-3);
	double quarter = range(geneStarts(WILD_DEFAULT, 0.f));
	CHECK(quarter > 0.12 && quarter < 0.26);
	std::vector<double> a = geneStarts(1.f, 0.f), b = geneStarts(1.f, 1e-4f);
	CHECK(range(a) > 0.8);
	double apart = 0.0;
	for (size_t i = a.size() / 2; i < std::min(a.size(), b.size()); ++i)
		apart = std::max(apart, std::fabs(a[i] - b[i]));
	CHECK(apart > 0.2);

	// Whole splice: passes move, but the loop keeps time and does not click.
	float start = 0.37f; // of the decision map
	auto loop = [&](float wild, bool overdub, int& ends, double& lastEnd, float& step, int& jumps) {
		std::unique_ptr<ReelState> st = makeReel(0.f);
		TapeEngine e;
		e.setHostRate(48000.f);
		e.setState(st.get());
		e.fold.seed(start);
		TapeControls c;
		c.wild = wild;
		c.sos = overdub ? 0.5f : 1.f;
		TapeIO in, out;
		ends = jumps = 0;
		lastEnd = 0.0;
		step = 0.f;
		float prev = 0.f, eosg = 0.f;
		double pos = e.sourcePos;
		for (int i = 0; i < 48000 * 30; ++i) {
			c.recButton = overdub && i >= 100 && i < 200;
			e.process(c, in, out, 1.f / 48000.f);
			if (e.eosgTimer > eosg) {
				++ends;
				lastEnd = i / 48000.0;
			}
			eosg = e.eosgTimer;
			double moved = std::fabs(e.sourcePos - pos);
			if (moved > 2.0 && moved < 2.0 * L - 400.0)
				++jumps;
			pos = e.sourcePos;
			if (i > 4800)
				step = std::max(step, std::fabs(out.audioL - prev));
			prev = out.audioL;
		}
	};
	int ends0, ends1, jumps0, jumps1;
	double last0, last1;
	float step0, step1;
	loop(0.f, false, ends0, last0, step0, jumps0);
	CHECK(jumps0 == 0);
	for (start = 0.f; start < 1.f; start += 0.04f) { // many paths, so jumps land everywhere
		loop(1.f, false, ends1, last1, step1, jumps1);
		CHECK(jumps1 >= 5);
		CHECK(ends0 == ends1 && std::fabs(last0 - last1) < 1e-3);
		CHECK(step1 < 1.5f * step0);
	}
	loop(1.f, true, ends1, last1, step1, jumps1);
	CHECK(jumps1 == 0);
}

// Whatever moves the playhead or a gene, the sound fades across. The reel is one
// steady tone cut at odd places, so a bare jump shows as a step.
static float worstStep(int move, bool genes, bool reverse, uint32_t seed) {
	const int L = 48000 * 6, COUNT = 12;
	std::unique_ptr<ReelState> st(new ReelState());
	st->reel.allocate();
	st->reel.lengthFrames = L;
	for (int i = 0; i < L; ++i) {
		float* f = st->reel.frame(i);
		f[0] = f[1] = 0.5f * std::cos(2.f * 3.14159265f * 200.f * (i % 48000) / 48000.f);
	}
	for (int k = 1; k < COUNT; ++k)
		st->splices.addMarker(k * (L / COUNT) + 37 * k, L, 1);
	for (int k = 0; k < COUNT; ++k)
		st->splices.addMarker(k * (L / COUNT) + 7000 + 613 * k, L, 1);
	TapeEngine e;
	e.setHostRate(48000.f);
	e.setState(st.get());
	TapeControls c;
	c.variSpeed = reverse ? 0.249f : VariSpeedMap::unityForward();
	c.sos = 1.f;
	c.gene = genes ? 0.35f : 0.f;
	c.morph = genes ? 0.55f : MorphMap::seamless();
	c.playConnected = true;
	c.playGate = true;
	c.wild = move == 5 ? 0.7f : 0.f;
	e.opt.pmod = 2;
	e.opt.omod = move == 1 ? 1 : 0;
	uint32_t r = seed;
	auto rnd = [&]() {
		r = r * 1664525u + 1013904223u;
		return (r >> 8) / 16777216.f;
	};
	TapeIO in, out;
	float prev = 0.f, worst = 0.f;
	int next = 6000;
	for (int i = 0; i < 48000 * 12; ++i) {
		if (i == next) {
			next += 900 + (int) (rnd() * 9000.f);
			switch (move) {
				case 0: // Organize, taken at the end of a pass or a gene
				case 1: // Organize, taken at once
					c.organize = rnd();
					break;
				case 2: // Play triggers with new splices
				case 5: // ...and with Wild
					c.organize = rnd();
					c.playGate = false;
					break;
				case 3: // a stepped Slide
					c.slide = rnd();
					break;
				case 4: // turning round
					c.variSpeed = c.variSpeed > 0.5f ? 0.249f : VariSpeedMap::unityForward();
					break;
				case 6: // markers dropped and pulled while it plays
					c.spliceGate = true;
					c.shiftButton = rnd() < 0.5f;
					break;
				case 7: // between whole splices and genes of every size
					c.gene = rnd() < 0.4f ? 0.f : rnd();
					break;
			}
		}
		e.process(c, in, out, 1.f / 48000.f);
		c.playGate = true;
		c.spliceGate = false;
		if (i > 5000)
			worst = std::max(worst, std::fabs(out.audioL - prev));
		prev = out.audioL;
	}
	return worst;
}

// What the knobs show can be typed back.
static void testKnobReadouts() {
	for (int mode = 0; mode < 3; ++mode) {
		for (int i = 0; i <= 200; ++i) {
			const float speed = VariSpeedMap::knobToSpeed(i / 200.f, mode);
			CHECK(std::fabs(VariSpeedMap::knobToSpeed(VariSpeedMap::speedToKnob(speed, mode), mode) - speed) < 1e-4f);
		}
		CHECK(VariSpeedMap::knobToSpeed(VariSpeedMap::speedToKnob(0.f, mode), mode) == 0.f);
		CHECK(VariSpeedMap::speedToKnob(99.f, mode) > 0.9999f);
	}
	CHECK(VariSpeedMap::speedToKnob(1.f) == VariSpeedMap::unityForward());
	CHECK(VariSpeedMap::speedToKnob(-1.f) == VariSpeedMap::unityReverse());
	CHECK(VariSpeedMap::speedToKnob(-99.f) < 0.0001f);
	CHECK(VariSpeedMap::speedToKnob(-1.f, 2) == 0.f);
	for (int i = 0; i <= 200; ++i) {
		const float n = MorphMap::density(i / 200.f);
		CHECK(std::fabs(MorphMap::density(MorphMap::knobForDensity(n)) - n) < 0.006f);
	}
	CHECK(MorphMap::knobForDensity(1.f) == MorphMap::seamless());
}

static void testJumpsFade() {
	for (int move = 0; move < 8; ++move)
		for (int genes = 0; genes < 2; ++genes)
			for (int reverse = 0; reverse < 2; ++reverse)
				for (uint32_t seed = 1; seed < 4; ++seed) {
					float w = worstStep(move, genes, reverse, seed * 7919u);
					if (std::getenv("SHOW"))
						std::printf("move %d genes %d reverse %d seed %u: %.4f\n", move, genes, reverse, seed, w);
					// The tone itself moves 0.013 a sample; genes add up, and the
					// tiniest of them are mostly fade.
					CHECK(w < (move == 7 ? 0.12f : genes ? 0.06f : 0.045f));
				}
}

// Play stops, starts and restarts a looping splice without clicks, in either
// direction and wherever the restart lands.
static void testPlayIsClean() {
	const int L = 48000;
	for (float vari : {0.7510040402f, 0.249f}) {
		for (int k = 0; k < 12; ++k) {
			std::unique_ptr<ReelState> st(new ReelState());
			st->reel.allocate();
			for (int i = 0; i < L; ++i) {
				float* f = st->reel.frame(i);
				f[0] = f[1] = 0.5f * std::cos(2.f * 3.14159265f * 200.f * i / 48000.f);
			}
			st->reel.lengthFrames = L;
			TapeEngine e;
			e.setHostRate(48000.f);
			e.setState(st.get());
			TapeControls c;
			c.variSpeed = vari;
			c.playConnected = true;
			TapeIO in, out;
			float prev = 0.f, step = 0.f;
			bool stopped = false;
			for (int i = 0; i < 48000 * 4; ++i) {
				int m = i % 90000;
				// Stop and start again, or restart around the loop's join.
				c.playGate = k % 2 ? m < 20000 + k * 997 : i % (47800 + k * 23) > 20;
				e.process(c, in, out, 1.f / 48000.f);
				if (i > 6000)
					step = std::max(step, std::fabs(out.audioL - prev));
				prev = out.audioL;
				stopped = stopped || (i > 6000 && !e.playing);
			}
			CHECK(stopped || k % 2 == 0);
			CHECK(step < 0.025f); // the sine itself moves 0.013 per sample
		}
	}
}

int main() {
	testReelAndSplices();
	testMaps();
	ReelBuffer r;
	r.resize(48000);
	r.lengthFrames = 1000;
	for (int i = 0; i < 1000; i++) {
		float* f = r.frame(i);
		f[0] = 0.1f;
		f[1] = -0.1f;
	}
	SpliceMap s;
	s.addMarker(250, 1000);
	s.addMarker(500, 1000);
	testWav(r, s);
	testEngine();
	testTimeStretchAndCombos();
	testHoldCombos();
	testSlowReversePrecision();
	testTransparentLoop();
	testGeneLevels();
	testGenesLoop();
	testMorphPitch();
	testFrozenLoop();
	testRecordStaysInSplice();
	testPlayGate();
	testEosgRate();
	testOrganizeAtGeneEnd();
	testHostRate();
	testDeleteLock();
	testRsop();
	testWild();
	testPlayIsClean();
	testJumpsFade();
	testKnobReadouts();

	if (failures) {
		std::cerr << failures << " test(s) failed\n";
		return 1;
	}
	std::cout << "All tests passed\n";
	return 0;
}
