#include "Spectraweave.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "io/SpectralArrayWav.hpp"
#include "ui/SpectraweaveWidget.hpp"

namespace tapefield {

static float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

Spectraweave::Spectraweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(FREQ_A_PARAM, 0.f, 1.f, 0.5f, "Frequency A", " Hz", 512.f, 16.351597f);
	configParam(FINE_A_PARAM, -1.f, 1.f, 0.f, "Fine tune A", " cents", 0.f, 100.f);
	configParam(SLIDE_A_PARAM, 0.f, 1.f, 0.5f, "Slide A", "%", 0.f, 100.f);
	configParam(SLIDE_ATT_A_PARAM, -1.f, 1.f, 1.f, "Slide A CV amount", "%", 0.f, 100.f);
	configParam(PARTIALS_A_PARAM, 0.f, 1.f, 1.f, "Partials A", "%", 0.f, 100.f);
	configParam(PARTIALS_ATT_A_PARAM, -1.f, 1.f, 1.f, "Partials A CV amount", "%", 0.f, 100.f);
	configParam(FOCUS_A_PARAM, 0.f, 1.f, 0.5f, "Focus A", "%", 0.f, 100.f);
	configParam(FOCUS_ATT_A_PARAM, -1.f, 1.f, 1.f, "Focus A CV amount", "%", 0.f, 100.f);
	configParam(IN_A_PARAM, 0.f, 1.f, 0.5f, "In A level / Even detune", "%", 0.f, 100.f);

	configParam(FREQ_B_PARAM, 0.f, 1.f, 0.5f, "Frequency B", " Hz", 512.f, 16.351597f);
	configParam(FINE_B_PARAM, -1.f, 1.f, 0.f, "Fine tune B", " cents", 0.f, 100.f);
	configParam(SLIDE_B_PARAM, 0.f, 1.f, 0.5f, "Slide B", "%", 0.f, 100.f);
	configParam(SLIDE_ATT_B_PARAM, -1.f, 1.f, 1.f, "Slide B CV amount", "%", 0.f, 100.f);
	configParam(PARTIALS_B_PARAM, 0.f, 1.f, 1.f, "Partials B", "%", 0.f, 100.f);
	configParam(PARTIALS_ATT_B_PARAM, -1.f, 1.f, 1.f, "Partials B CV amount", "%", 0.f, 100.f);
	configParam(FOCUS_B_PARAM, 0.f, 1.f, 0.5f, "Focus B", "%", 0.f, 100.f);
	configParam(FOCUS_ATT_B_PARAM, -1.f, 1.f, 1.f, "Focus B CV amount", "%", 0.f, 100.f);
	configParam(IN_B_PARAM, 0.f, 1.f, 0.5f, "In B level / Even detune", "%", 0.f, 100.f);

	configParam(FM_A_PARAM, 0.f, 1.f, 0.f, "A FM Index (B to A)", "%", 0.f, 100.f);
	configParam(FM_A_ATT_PARAM, -1.f, 1.f, 1.f, "A FM Index CV amount", "%", 0.f, 100.f);
	configParam(FM_B_PARAM, 0.f, 1.f, 0.f, "B FM Index (A to B)", "%", 0.f, 100.f);

	configButton(MODE_A_PARAM, "Side A mode (SAM / SAO / Noise / Chaos)");
	configButton(SHIFT_A_PARAM, "Side A shift / manual clock");
	configButton(MODE_B_PARAM, "Side B mode (SAM / SAO / Noise / Chaos)");
	configButton(SHIFT_B_PARAM, "Side B shift / manual clock");
	configButton(FOLLOW_PARAM, "Follow / Sync");

	configInput(VOCT_A_INPUT, "Side A 1V/oct");
	configInput(SLIDE_CV_A_INPUT, "Side A Slide CV");
	configInput(PARTIALS_CV_A_INPUT, "Side A Partials CV");
	configInput(FOCUS_CV_A_INPUT, "Side A Focus CV");
	configInput(IN_A_INPUT, "Side A input / Even detune CV");
	configInput(CLOCK_A_INPUT, "Side A clock");
	configInput(VOCT_B_INPUT, "Side B 1V/oct");
	configInput(SLIDE_CV_B_INPUT, "Side B Slide CV");
	configInput(PARTIALS_CV_B_INPUT, "Side B Partials CV");
	configInput(FOCUS_CV_B_INPUT, "Side B Focus CV");
	configInput(IN_B_INPUT, "Side B input / Even detune CV");
	configInput(CLOCK_B_INPUT, "Side B clock");
	configInput(FM_A_CV_INPUT, "A FM Index CV");
	configInput(FM_B_CV_INPUT, "B FM Index CV");

	configOutput(SINE_A_OUTPUT, "Side A sine");
	configOutput(SUB_A_OUTPUT, "Side A Sub/CV");
	configOutput(ODD_A_OUTPUT, "Side A odd harmonics");
	configOutput(EVEN_A_OUTPUT, "Side A even harmonics (normalled to Odd)");
	configOutput(SINE_B_OUTPUT, "Side B sine");
	configOutput(SUB_B_OUTPUT, "Side B Sub/CV");
	configOutput(ODD_B_OUTPUT, "Side B odd harmonics");
	configOutput(EVEN_B_OUTPUT, "Side B even harmonics (normalled to Odd)");

	configLight(MODE_A_LIGHT, "Side A mode");
	configLight(SHIFT_A_LIGHT, "Side A shift / low frequency");
	configLight(MODE_B_LIGHT, "Side B mode");
	configLight(SHIFT_B_LIGHT, "Side B shift / low frequency");
	configLight(FOLLOW_LIGHT, "Follow / Sync");

	getParamQuantity(SLIDE_A_PARAM)->description =
		"SAM: analysis fundamental. SAO Linear: array position. SAO Planar: coarse X. Noise: low-pass cutoff. Chaos: feedback amount.";
	getParamQuantity(FOCUS_A_PARAM)->description =
		"SAM: analysis bandwidth and response time. SAO Linear: spectral compression/expansion. SAO Planar: fine Y. Noise: high-pass cutoff. Chaos: paired-sine ratio.";
	getParamQuantity(PARTIALS_A_PARAM)->description =
		"Combined amplitude and timbre gate for the Odd/Even outputs. Counterclockwise is silent; clockwise opens all harmonics.";
	getParamQuantity(IN_A_PARAM)->description =
		"SAM: input gain. SAO/Noise/Chaos: Even-harmonic detune, up to one octave. The CV input attenuates this control when patched.";
	getParamQuantity(FREQ_A_PARAM)->description = "Core frequency, summed with Fine Tune and 1V/oct.";
	getParamQuantity(FM_A_PARAM)->description = "Depth of internal frequency modulation from Side B to Side A. Affects Odd/Even only.";
	getParamQuantity(FM_B_PARAM)->description =
		"Depth of internal frequency modulation from Side A to Side B. When CV is patched, this knob becomes the CV attenuator.";
	getParamQuantity(FOLLOW_PARAM)->description =
		"Off, Follow (B pitch follows A) or Sync (Follow plus hard sync).";

	// Harmonics above the audio band are muted by the engine. The switches are
	// not random-friendly: they change modes and can start array recording.
	getParamQuantity(MODE_A_PARAM)->randomizeEnabled = false;
	getParamQuantity(MODE_B_PARAM)->randomizeEnabled = false;
	getParamQuantity(SHIFT_A_PARAM)->randomizeEnabled = false;
	getParamQuantity(SHIFT_B_PARAM)->randomizeEnabled = false;
	getParamQuantity(FOLLOW_PARAM)->randomizeEnabled = false;
	getParamQuantity(IN_A_PARAM)->randomizeEnabled = false;
	getParamQuantity(IN_B_PARAM)->randomizeEnabled = false;

	for (int s = 0; s < 2; ++s) {
		modePrev[s] = false;
		shiftPrev[s] = false;
		shiftHold[s] = 0.f;
		lastTapTime[s] = -10.f;
		shiftModifier[s] = false;
		shiftLongFired[s] = false;
		shiftCombo[s] = false;
		clockEdge[s] = false;
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot)
			deleted[s][slot] = false;
	}
	followPrev = false;
	bothShiftHold = 0.f;
	bothShiftActive = false;
	deleteFired = false;
	firstShiftSide = 0;
	slotDisplayValue = 0;
	slotDisplayTimer = 0.f;
	followBlink = 1.f;
	tapClock = 0.0;

	engine.prepare(48000.f);
	engine.seed(random::u32() | 1u);
	loadArrays();
}

std::string Spectraweave::arrayPath(int side, int slot) const {
	return asset::user(string::f("Spectraweave/spec%c%02d.wav", side == 0 ? 'A' : 'B', slot).c_str());
}

void Spectraweave::loadArrays() {
	system::createDirectory(asset::user("Spectraweave"));
	for (int s = 0; s < 2; ++s) {
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
			std::string path = arrayPath(s, slot);
			if (!system::isFile(path))
				continue;
			std::vector<float> data;
			int frames = 0;
			int channels = 0;
			if (!SpectralArrayWav::read(path, data, frames, channels))
				continue;
			if (frames <= 0 || channels <= 0)
				continue;
			int count = std::min(frames, SPECTRAL_MAX_SPECTRA);
			std::vector<float> adapted((size_t) count * SPECTRAL_PARTIALS, 0.f);
			for (int i = 0; i < count; ++i) {
				for (int n = 0; n < SPECTRAL_PARTIALS; ++n) {
					if (n < channels)
						adapted[(size_t) i * SPECTRAL_PARTIALS + n] = data[(size_t) i * channels + n];
				}
			}
			engine.loadArray(s, slot, adapted.data(), count);
		}
	}
}

void Spectraweave::saveArrays() {
	system::createDirectory(asset::user("Spectraweave"));
	for (int s = 0; s < 2; ++s) {
		if (engine.isRecording(s))
			continue;
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
			if (deleted[s][slot]) {
				std::remove(arrayPath(s, slot).c_str());
				deleted[s][slot] = false;
				continue;
			}
			SpectralArray& a = engine.array(s, slot);
			if (!a.user || a.count <= 0)
				continue;
			SpectralArrayWav::write(arrayPath(s, slot), a.data.data(), a.count, SPECTRAL_PARTIALS);
			a.dirty = false;
		}
	}
}

void Spectraweave::cycleMode(int side) {
	if (engine.isRecording(side))
		engine.stopRecording(side);
	engine.mode[side] = (engine.mode[side] + 1) % 4;
}

void Spectraweave::cycleSubMode(int side) {
	engine.subMode[side] = (engine.subMode[side] + 1) % 6;
}

void Spectraweave::cycleFollow() {
	engine.followMode = (engine.followMode + 1) % 3;
}

void Spectraweave::cycleSlot(int side) {
	if (engine.isRecording(side))
		engine.stopRecording(side);
	engine.arraySlot[side] = (engine.arraySlot[side] + 1) % SPECTRAL_SLOTS;
	showSlot(side);
}

void Spectraweave::showSlot(int side) {
	slotDisplayValue = engine.arraySlot[side];
	slotDisplayTimer = 2.f;
}

void Spectraweave::deleteArrayFile(int side, int slot) {
	engine.deleteArray(side, slot);
	std::remove(arrayPath(side, slot).c_str());
	deleted[side][slot] = false;
	showSlot(side);
}

void Spectraweave::startStopRecording(int side) {
	if (engine.mode[side] != SPECTRAL_SAM)
		return;
	if (engine.isRecording(side)) {
		engine.stopRecording(side);
	}
	else {
		if (engine.startRecording(side))
			deleted[side][engine.arraySlot[side]] = false;
		showSlot(side);
	}
}

void Spectraweave::togglePlanar(int side) {
	engine.planar[side] = !engine.planar[side];
}

void Spectraweave::toggleLowFreq(int side) {
	engine.lowFreq[side] = !engine.lowFreq[side];
}

void Spectraweave::process(const ProcessArgs& args) {
	const float dt = args.sampleTime;
	if (engine.sampleRate != args.sampleRate)
		engine.setSampleRate(args.sampleRate);
	slotDisplayTimer = std::max(0.f, slotDisplayTimer - dt);
	followBlink += dt;
	if (followBlink > 2.f)
		followBlink -= 2.f;

	bool shiftNow[2];
	for (int s = 0; s < 2; ++s) {
		int shiftId = s == 0 ? SHIFT_A_PARAM : SHIFT_B_PARAM;
		shiftNow[s] = params[shiftId].getValue() > 0.5f;
	}

	// Shift buttons: press, hold and release.
	tapClock += dt;
	for (int s = 0; s < 2; ++s) {
		bool press = shiftNow[s] && !shiftPrev[s];
		bool release = !shiftNow[s] && shiftPrev[s];
		bool otherHeld = shiftPrev[1 - s];
		if (press) {
			shiftHold[s] = 0.f;
			shiftModifier[s] = false;
			shiftLongFired[s] = false;
			shiftCombo[s] = false;
			if (otherHeld) {
				// Hold one Shift, press the other: select the array for the
				// side whose Shift is held.
				shiftModifier[s] = true;
				shiftModifier[1 - s] = true;
				shiftCombo[s] = true;
				cycleSlot(1 - s);
			}
			else {
				firstShiftSide = s;
				bothShiftHold = 0.f;
				deleteFired = false;
			}
		}
		if (shiftNow[s])
			shiftHold[s] += dt;
		if (release) {
			if (!shiftModifier[s] && !shiftLongFired[s] && shiftHold[s] < 0.5f) {
				bool cvRate = engine.subMode[s] >= SPECTRAL_SUB_STEPPED;
				bool clockPatched = inputs[s == 0 ? CLOCK_A_INPUT : CLOCK_B_INPUT].isConnected();
				if (cvRate && !clockPatched) {
					double now = tapClock;
					double period = now - lastTapTime[s];
					if (period > 0.08 && period < 8.5) {
						engine.tapTempo(s, (float) period);
						lastTapTime[s] = now;
					}
					else {
						lastTapTime[s] = now;
					}
				}
				else {
					engine.manualClock(s);
				}
			}
			shiftHold[s] = 0.f;
			shiftModifier[s] = false;
			shiftLongFired[s] = false;
			shiftCombo[s] = false;
		}
		shiftPrev[s] = shiftNow[s];
	}

	// Both Shift buttons held for two seconds deletes the currently selected
	// user array on the side whose Shift was pressed first.
	if (shiftNow[0] && shiftNow[1]) {
		if (!bothShiftActive) {
			bothShiftActive = true;
			bothShiftHold = 0.f;
			deleteFired = false;
			shiftModifier[0] = true;
			shiftModifier[1] = true;
		}
		bothShiftHold += dt;
		if (bothShiftHold > 2.f && !deleteFired) {
			int side = firstShiftSide;
			int slot = engine.arraySlot[side];
			engine.deleteArray(side, slot);
			deleted[side][slot] = true;
			deleteFired = true;
			shiftLongFired[0] = true;
			shiftLongFired[1] = true;
			showSlot(side);
		}
	}
	else {
		bothShiftActive = false;
	}

	// Hold Shift for two seconds in SAO to toggle Planar modulation.
	for (int s = 0; s < 2; ++s) {
		if (shiftNow[s] && !shiftNow[1 - s] && shiftHold[s] > 2.f && !shiftModifier[s] && !shiftLongFired[s] && engine.mode[s] == SPECTRAL_SAO && !bothShiftActive) {
			togglePlanar(s);
			shiftLongFired[s] = true;
		}
	}

	// Mode buttons.
	for (int s = 0; s < 2; ++s) {
		int modeId = s == 0 ? MODE_A_PARAM : MODE_B_PARAM;
		bool now = params[modeId].getValue() > 0.5f;
		bool press = now && !modePrev[s];
		if (press) {
			if (shiftNow[s] && !shiftNow[1 - s]) {
				shiftModifier[s] = true;
				shiftLongFired[s] = true;
				if (engine.mode[s] == SPECTRAL_SAM)
					startStopRecording(s);
				else
					toggleLowFreq(s);
			}
			else if (!shiftNow[0] && !shiftNow[1]) {
				cycleMode(s);
			}
		}
		modePrev[s] = now;
	}

	// Follow / Sync / CV mode button.
	{
		bool now = params[FOLLOW_PARAM].getValue() > 0.5f;
		bool press = now && !followPrev;
		if (press) {
			if (shiftNow[0] && !shiftNow[1]) {
				shiftModifier[0] = true;
				shiftLongFired[0] = true;
				cycleSubMode(0);
			}
			else if (shiftNow[1] && !shiftNow[0]) {
				shiftModifier[1] = true;
				shiftLongFired[1] = true;
				cycleSubMode(1);
			}
			else if (!shiftNow[0] && !shiftNow[1]) {
				cycleFollow();
			}
		}
		followPrev = now;
	}

	// Clock inputs.
	for (int s = 0; s < 2; ++s) {
		int inputId = s == 0 ? CLOCK_A_INPUT : CLOCK_B_INPUT;
		clockEdge[s] = clockTrigger[s].process(inputs[inputId].getVoltage());
		if (clockEdge[s])
			engine.clockEdge(s, true);
	}

	// Parameter and CV combination.
	SpectralControls c;
	for (int s = 0; s < 2; ++s) {
		int freqId = s == 0 ? FREQ_A_PARAM : FREQ_B_PARAM;
		int fineId = s == 0 ? FINE_A_PARAM : FINE_B_PARAM;
		int slideId = s == 0 ? SLIDE_A_PARAM : SLIDE_B_PARAM;
		int slideAttId = s == 0 ? SLIDE_ATT_A_PARAM : SLIDE_ATT_B_PARAM;
		int partialsId = s == 0 ? PARTIALS_A_PARAM : PARTIALS_B_PARAM;
		int partialsAttId = s == 0 ? PARTIALS_ATT_A_PARAM : PARTIALS_ATT_B_PARAM;
		int focusId = s == 0 ? FOCUS_A_PARAM : FOCUS_B_PARAM;
		int focusAttId = s == 0 ? FOCUS_ATT_A_PARAM : FOCUS_ATT_B_PARAM;
		int inId = s == 0 ? IN_A_PARAM : IN_B_PARAM;
		int voctId = s == 0 ? VOCT_A_INPUT : VOCT_B_INPUT;
		int slideCvId = s == 0 ? SLIDE_CV_A_INPUT : SLIDE_CV_B_INPUT;
		int partialsCvId = s == 0 ? PARTIALS_CV_A_INPUT : PARTIALS_CV_B_INPUT;
		int focusCvId = s == 0 ? FOCUS_CV_A_INPUT : FOCUS_CV_B_INPUT;
		int inInputId = s == 0 ? IN_A_INPUT : IN_B_INPUT;
		int clockId = s == 0 ? CLOCK_A_INPUT : CLOCK_B_INPUT;

		c.freq[s] = params[freqId].getValue();
		c.fine[s] = params[fineId].getValue() / 12.f;
		c.voct[s] = inputs[voctId].getVoltageSum();
		c.slide[s] = clampf(params[slideId].getValue() + params[slideAttId].getValue() * inputs[slideCvId].getVoltageSum() / 10.f, 0.f, 1.f);
		c.partials[s] = clampf(params[partialsId].getValue() + params[partialsAttId].getValue() * inputs[partialsCvId].getVoltageSum() / 10.f, 0.f, 1.f);
		c.focus[s] = clampf(params[focusId].getValue() + params[focusAttId].getValue() * inputs[focusCvId].getVoltageSum() / 10.f, 0.f, 1.f);
		c.inLevel[s] = params[inId].getValue();
		c.inCv[s] = inputs[inInputId].getVoltageSum();
		c.inCvConnected[s] = inputs[inInputId].isConnected();
		c.audioIn[s] = inputs[inInputId].getVoltageSum() / 5.f;
		c.clock[s] = inputs[clockId].getVoltage();
		c.clockConnected[s] = inputs[clockId].isConnected();
		c.evenConnected[s] = outputs[s == 0 ? EVEN_A_OUTPUT : EVEN_B_OUTPUT].isConnected();
	}
	c.fmA = clampf(params[FM_A_PARAM].getValue() + params[FM_A_ATT_PARAM].getValue() * inputs[FM_A_CV_INPUT].getVoltageSum() / 10.f, 0.f, 1.f);
	if (inputs[FM_B_CV_INPUT].isConnected())
		c.fmB = clampf(params[FM_B_PARAM].getValue() * inputs[FM_B_CV_INPUT].getVoltageSum() / 10.f, 0.f, 1.f);
	else
		c.fmB = params[FM_B_PARAM].getValue();

	SpectralOutputs out;
	engine.process(c, out);

	for (int s = 0; s < 2; ++s) {
		int sineId = s == 0 ? SINE_A_OUTPUT : SINE_B_OUTPUT;
		int subId = s == 0 ? SUB_A_OUTPUT : SUB_B_OUTPUT;
		int oddId = s == 0 ? ODD_A_OUTPUT : ODD_B_OUTPUT;
		int evenId = s == 0 ? EVEN_A_OUTPUT : EVEN_B_OUTPUT;
		outputs[sineId].setVoltage(clampf(out.sine[s] * 5.f, -8.f, 8.f));
		outputs[subId].setVoltage(clampf(out.sub[s] * out.subScale[s], -10.f, 10.f));
		float odd = clampf(out.odd[s] * 5.f, -8.f, 8.f);
		float even = clampf(out.even[s] * 5.f, -8.f, 8.f);
		if (!c.evenConnected[s])
			odd = clampf(odd + even, -10.f, 10.f);
		outputs[oddId].setVoltage(odd);
		outputs[evenId].setVoltage(even);
	}

	// Panel lights.
	float modeA = engine.mode[0] != SPECTRAL_SAM ? 1.f : 0.f;
	float modeB = engine.mode[1] != SPECTRAL_SAM ? 1.f : 0.f;
	if (engine.isRecording(0))
		modeA = (std::fmod(followBlink, 0.5f) < 0.25f) ? 1.f : 0.05f;
	if (engine.isRecording(1))
		modeB = (std::fmod(followBlink, 0.5f) < 0.25f) ? 1.f : 0.05f;
	lights[MODE_A_LIGHT].setBrightness(modeA);
	lights[MODE_B_LIGHT].setBrightness(modeB);
	lights[SHIFT_A_LIGHT].setBrightness(shiftNow[0] || engine.lowFreq[0] ? 0.9f : 0.f);
	lights[SHIFT_B_LIGHT].setBrightness(shiftNow[1] || engine.lowFreq[1] ? 0.9f : 0.f);
	float followBright = 0.f;
	if (engine.followMode == SPECTRAL_FOLLOW_ON)
		followBright = 1.f;
	else if (engine.followMode == SPECTRAL_FOLLOW_SYNC)
		followBright = (std::fmod(followBlink, 0.5f) < 0.25f) ? 1.f : 0.05f;
	lights[FOLLOW_LIGHT].setBrightness(followBright);

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Spectraweave::publishSnapshot() {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	SpectraweaveSnapshot& s = snapshots[next];
	s.status = engine.status;
	s.shift[0] = params[SHIFT_A_PARAM].getValue() > 0.5f;
	s.shift[1] = params[SHIFT_B_PARAM].getValue() > 0.5f;
	s.slotDisplay = slotDisplayTimer > 0.f;
	s.slotDisplayValue = slotDisplayValue;
	s.slotDisplayTimer = slotDisplayTimer;
	s.followBlink = (std::fmod(followBlink, 0.5f) < 0.25f) ? 1.f : 0.05f;
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Spectraweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.setSampleRate(e.sampleRate);
}

void Spectraweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	for (int s = 0; s < 2; ++s) {
		engine.mode[s] = SPECTRAL_SAO;
		engine.subMode[s] = SPECTRAL_SUB_AUTO;
		engine.arraySlot[s] = 0;
		engine.lowFreq[s] = false;
		engine.planar[s] = false;
		engine.samSub[s] = false;
		modePrev[s] = false;
		shiftPrev[s] = false;
		shiftHold[s] = 0.f;
		shiftModifier[s] = false;
		shiftLongFired[s] = false;
	}
	engine.followMode = SPECTRAL_FOLLOW_OFF;
	slotDisplayTimer = 0.f;
	tapClock = 0.0;
	followPrev = false;
	bothShiftActive = false;
	bothShiftHold = 0.f;
	deleteFired = false;
	for (int s = 0; s < 2; ++s) {
		lastTapTime[s] = -10.f;
		shiftCombo[s] = false;
	}
}

json_t* Spectraweave::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(1));
	json_object_set_new(root, "modeA", json_integer(engine.mode[0]));
	json_object_set_new(root, "modeB", json_integer(engine.mode[1]));
	json_object_set_new(root, "subA", json_integer(engine.subMode[0]));
	json_object_set_new(root, "subB", json_integer(engine.subMode[1]));
	json_object_set_new(root, "slotA", json_integer(engine.arraySlot[0]));
	json_object_set_new(root, "slotB", json_integer(engine.arraySlot[1]));
	json_object_set_new(root, "lowA", json_boolean(engine.lowFreq[0]));
	json_object_set_new(root, "lowB", json_boolean(engine.lowFreq[1]));
	json_object_set_new(root, "planarA", json_boolean(engine.planar[0]));
	json_object_set_new(root, "planarB", json_boolean(engine.planar[1]));
	json_object_set_new(root, "samSubA", json_boolean(engine.samSub[0]));
	json_object_set_new(root, "samSubB", json_boolean(engine.samSub[1]));
	json_object_set_new(root, "follow", json_integer(engine.followMode));

	json_t* arr = json_array();
	for (int s = 0; s < 2; ++s) {
		if (engine.isRecording(s))
			continue;
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
			SpectralArray& a = engine.array(s, slot);
			if (!a.user || a.count <= 0)
				continue;
			json_t* j = json_object();
			json_object_set_new(j, "side", json_integer(s));
			json_object_set_new(j, "slot", json_integer(slot));
			json_object_set_new(j, "count", json_integer(a.count));
			json_array_append_new(arr, j);
		}
	}
	json_object_set_new(root, "arrays", arr);
	saveArrays();
	return root;
}

void Spectraweave::dataFromJson(json_t* root) {
	auto getInt = [&](const char* key, int def) {
		json_t* j = json_object_get(root, key);
		return j ? (int) json_integer_value(j) : def;
	};
	auto getBool = [&](const char* key, bool def) {
		json_t* j = json_object_get(root, key);
		return j ? json_boolean_value(j) : def;
	};
	engine.mode[0] = clamp(getInt("modeA", SPECTRAL_SAO), 0, 3);
	engine.mode[1] = clamp(getInt("modeB", SPECTRAL_SAO), 0, 3);
	engine.subMode[0] = clamp(getInt("subA", SPECTRAL_SUB_AUTO), 0, 5);
	engine.subMode[1] = clamp(getInt("subB", SPECTRAL_SUB_AUTO), 0, 5);
	engine.arraySlot[0] = clamp(getInt("slotA", 0), 0, SPECTRAL_SLOTS - 1);
	engine.arraySlot[1] = clamp(getInt("slotB", 0), 0, SPECTRAL_SLOTS - 1);
	engine.lowFreq[0] = getBool("lowA", false);
	engine.lowFreq[1] = getBool("lowB", false);
	engine.planar[0] = getBool("planarA", false);
	engine.planar[1] = getBool("planarB", false);
	engine.samSub[0] = getBool("samSubA", false);
	engine.samSub[1] = getBool("samSubB", false);
	engine.followMode = clamp(getInt("follow", SPECTRAL_FOLLOW_OFF), 0, 2);
	loadArrays();
}

Model* modelSpectraweave = createModel<Spectraweave, SpectraweaveWidget>("Spectraweave");

} // namespace tapefield
