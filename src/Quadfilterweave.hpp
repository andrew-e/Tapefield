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
		RAD_L_PARAM,
		RAD_R_PARAM,
		FREQ1_ATT_PARAM,
		Q_ATT_PARAM,
		RAD_L_ATT_PARAM,
		RAD_R_ATT_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		IN_L_INPUT,
		IN_R_INPUT,
		LEVEL_CV_INPUT,
		FREQ1_CV_INPUT,
		FREQ2_CV_INPUT,
		Q_CV_INPUT,
		RAD_L_CV_INPUT,
		RAD_R_CV_INPUT,
		WILD_L_INPUT,
		WILD_R_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		LP_L_OUTPUT,
		LP_R_OUTPUT,
		BP_L_OUTPUT,
		BP_R_OUTPUT,
		HP_L_OUTPUT,
		HP_R_OUTPUT,
		SP_L_OUTPUT,
		SP_R_OUTPUT,
		NUM_OUTPUTS
	};

	QuadPeakEngine engine;
	QuadfilterweaveSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;

	Quadfilterweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();
};

extern Model* modelQuadfilterweave;

} // namespace tapefield
