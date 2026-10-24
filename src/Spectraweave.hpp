#pragma once

#include <atomic>

#include <rack.hpp>

#include "dsp/SpectralEngine.hpp"

using namespace rack;

namespace tapefield {

struct SpectraweaveSnapshot {
	SpectralStatus status;
	bool shift[2];
	bool slotDisplay;
	int slotDisplayValue;
	float slotDisplayTimer;
	float followBlink;

	SpectraweaveSnapshot() {
		shift[0] = shift[1] = false;
		slotDisplay = false;
		slotDisplayValue = 0;
		slotDisplayTimer = 0.f;
		followBlink = 1.f;
	}
};

struct Spectraweave : Module {
	enum ParamIds {
		FREQ_A_PARAM,
		FINE_A_PARAM,
		SLIDE_A_PARAM,
		SLIDE_ATT_A_PARAM,
		PARTIALS_A_PARAM,
		PARTIALS_ATT_A_PARAM,
		FOCUS_A_PARAM,
		FOCUS_ATT_A_PARAM,
		IN_A_PARAM,
		FREQ_B_PARAM,
		FINE_B_PARAM,
		SLIDE_B_PARAM,
		SLIDE_ATT_B_PARAM,
		PARTIALS_B_PARAM,
		PARTIALS_ATT_B_PARAM,
		FOCUS_B_PARAM,
		FOCUS_ATT_B_PARAM,
		IN_B_PARAM,
		FM_A_PARAM,
		FM_A_ATT_PARAM,
		FM_B_PARAM,
		MODE_A_PARAM,
		SHIFT_A_PARAM,
		MODE_B_PARAM,
		SHIFT_B_PARAM,
		FOLLOW_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		VOCT_A_INPUT,
		SLIDE_CV_A_INPUT,
		PARTIALS_CV_A_INPUT,
		FOCUS_CV_A_INPUT,
		IN_A_INPUT,
		CLOCK_A_INPUT,
		VOCT_B_INPUT,
		SLIDE_CV_B_INPUT,
		PARTIALS_CV_B_INPUT,
		FOCUS_CV_B_INPUT,
		IN_B_INPUT,
		CLOCK_B_INPUT,
		FM_A_CV_INPUT,
		FM_B_CV_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		SINE_A_OUTPUT,
		SUB_A_OUTPUT,
		ODD_A_OUTPUT,
		EVEN_A_OUTPUT,
		SINE_B_OUTPUT,
		SUB_B_OUTPUT,
		ODD_B_OUTPUT,
		EVEN_B_OUTPUT,
		NUM_OUTPUTS
	};
	enum LightIds {
		MODE_A_LIGHT,
		SHIFT_A_LIGHT,
		MODE_B_LIGHT,
		SHIFT_B_LIGHT,
		FOLLOW_LIGHT,
		NUM_LIGHTS
	};

	SpectralEngine engine;
	SpectraweaveSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;

	bool modePrev[2];
	bool shiftPrev[2];
	bool followPrev;
	float shiftHold[2];
	float lastTapTime[2];
	bool shiftModifier[2];
	bool shiftLongFired[2];
	bool shiftCombo[2];
	float bothShiftHold;
	bool bothShiftActive;
	bool deleteFired;
	int firstShiftSide;
	double tapClock;

	int slotDisplayValue;
	float slotDisplayTimer;
	float followBlink;
	bool deleted[2][SPECTRAL_SLOTS];

	dsp::SchmittTrigger clockTrigger[2];
	bool clockEdge[2];

	Spectraweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();

	void cycleMode(int side);
	void cycleSubMode(int side);
	void cycleFollow();
	void cycleSlot(int side);
	void startStopRecording(int side);
	void togglePlanar(int side);
	void toggleLowFreq(int side);
	void showSlot(int side);
	void deleteArrayFile(int side, int slot);
	void loadArrays();
	void saveArrays();
	std::string arrayPath(int side, int slot) const;
};

extern Model* modelSpectraweave;

} // namespace tapefield
