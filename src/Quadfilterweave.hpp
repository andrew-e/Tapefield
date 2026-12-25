#pragma once

#include <atomic>

#include <rack.hpp>

#include "dsp/QuadPeakEngine.hpp"

using namespace rack;

namespace tapefield {

struct QuadfilterweaveSnapshot {
	QuadfilterStatus status;
};

struct Quadfilterweave : Module {
	enum ParamIds {
		LEVEL_PARAM,
		FREQ_PARAM,
		Q_PARAM,
		SPREAD_L_PARAM,
		SPREAD_R_PARAM,
		FREQ1_ATT_PARAM,
		Q_ATT_PARAM,
		SPREAD_L_ATT_PARAM,
		SPREAD_R_ATT_PARAM,
		WILD_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		IN_L_INPUT,
		IN_R_INPUT,
		LEVEL_CV_INPUT,
		FREQ1_CV_INPUT,
		FREQ2_CV_INPUT,
		Q_CV_INPUT,
		SPREAD_L_CV_INPUT,
		SPREAD_R_CV_INPUT,
		ACCENT_A_INPUT,
		ACCENT_B_INPUT,
		WILD_CV_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		LP_L_OUTPUT,
		LP_R_OUTPUT,
		BP_L_OUTPUT,
		BP_R_OUTPUT,
		HP_L_OUTPUT,
		HP_R_OUTPUT,
		PK_L_OUTPUT,
		PK_R_OUTPUT,
		NUM_OUTPUTS
	};

	QuadPeakEngine engine;
	// Options, written by the UI thread and copied into the engine per sample.
	std::atomic<int> accentModel{QuadPeakEngine::ACCENT_FULL};
	std::atomic<int> oversample{2};
	QuadfilterweaveSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;

	Quadfilterweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();
};

extern Model* modelQuadfilterweave;

} // namespace tapefield
