#include <cmath>
#include <cstdio>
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
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(0.5f + 75.f / 270.f) - 1.f) < 1e-6f);
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(0.5f - 75.f / 270.f) + 1.f) < 1e-6f);
	CHECK(VariSpeedMap::knobToSpeed(1.f) > 1.99f);
	CHECK(std::fabs(VariSpeedMap::knobToSpeed(0.f) + std::pow(2.f, -26.f / 12.f)) < 1e-5f);
	CHECK(std::fabs(GeneSizeMap::knobToSeconds(0.f, 10.f) - 10.f) < 1e-5f);
	CHECK(GeneSizeMap::knobToSeconds(1.f, 10.f) < 0.001f);
	CHECK(MorphMap::evaluate(0.25f, 1.f).density == 1.f);
	CHECK(std::fabs(MorphMap::evaluate(0.5f, 1.f).density - 2.f) < 1e-5f);
	CHECK(std::fabs(MorphMap::evaluate(1.f, 1.f).density - 4.f) < 1e-5f);
}

static void testWav(const ReelBuffer& r, const SpliceMap& s) {
	std::string err;
	std::string path = "/tmp/reelweave-test.wav";
	CHECK(saveWavReel(path, r, s, err));
	WavReelData d;
	CHECK(loadWavReel(path, 48000, d, err));
	CHECK(d.frames > 900);
	CHECK(d.cueFrames.size() == (size_t) s.markerCount);
}

static void testEngine() {
	ReelState st;
	st.reel.resize(48000);
	TapeEngine e;
	e.setState(&st);
	st.reel.lengthFrames = 0;

	TapeControls c;
	c.sos = 0.f;
	c.variSpeed = 0.5f + 75.f / 270.f;
	c.gene = 0.f;
	c.morph = 0.25f;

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
	c.variSpeed = 0.5f + 75.f / 270.f;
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
	CHECK(e.status.stretchFactor > 0.5f && e.status.stretchFactor < 2.0f);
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
	CHECK(st.reel.lengthFrames == 0);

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
	TapeEngine e;
	e.vari = 0.f;
	e.setState(&st);
	TapeControls c;
	c.sos = 1.f;
	c.gene = 0.f;
	c.variSpeed = 0.f;
	c.morph = 0.25f;
	TapeIO in, out;
	std::vector<float> rendered;
	for (int i = 0; i < 48000 * 4; i++) {
		e.process(c, in, out, 1.f / 48000.f);
		rendered.push_back(out.audioL);
	}
	// Count zero crossings in the final second; expect about 49 Hz, not 48 Hz.
	int crossings = 0;
	for (int i = 48000 * 3 + 1; i < 48000 * 4; i++)
		if ((rendered[i - 1] < 0.f) != (rendered[i] < 0.f))
			crossings++;
	float freq = crossings / 2.f;
	CHECK(std::fabs(freq - 49.f) < 1.5f);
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
	e.vari = 0.5f + 75.f / 270.f;
	e.setState(&st);
	TapeControls c;
	c.sos = 1.f;
	c.gene = 0.f;
	c.variSpeed = 0.5f + 75.f / 270.f;
	c.morph = 0.25f;
	TapeIO in, out;
	float maxErr = 0.f;
	for (int i = 0; i < 48000; i++) {
		e.process(c, in, out, 1.f / 48000.f);
		if (i > 1000) {
			float expected = 0.35f * std::sin(2.f * (float) M_PI * 220.f * i / 48000.f);
			maxErr = std::max(maxErr, std::fabs(out.audioL - expected));
		}
	}
	CHECK(maxErr < 1e-5f);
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

	if (failures) {
		std::cerr << failures << " test(s) failed\n";
		return 1;
	}
	std::cout << "All tests passed\n";
	return 0;
}
