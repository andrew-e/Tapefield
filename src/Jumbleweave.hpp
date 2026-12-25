#pragma once

#include <atomic>

#include <rack.hpp>

#include "dsp/RouterEngine.hpp"

using namespace rack;

namespace tapefield {

struct JumbleweaveSnapshot {
	RouterStatus status;
};

struct Jumbleweave : Module {
	enum ParamIds {
		ROTATE_PARAM,
		BLEND_PARAM,
		ROTATE_ATT_PARAM,
		BLEND_ATT_PARAM,
		WILD_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		IN_1_INPUT,
		IN_2_INPUT,
		IN_3_INPUT,
		IN_4_INPUT,
		IN_5_INPUT,
		IN_6_INPUT,
		ROTATE_CV_INPUT,
		BLEND_CV_INPUT,
		WILD_CV_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		OUT_1_OUTPUT,
		OUT_2_OUTPUT,
		OUT_3_OUTPUT,
		OUT_4_OUTPUT,
		OUT_5_OUTPUT,
		OUT_6_OUTPUT,
		NUM_OUTPUTS
	};

	RouterEngine engine;
	JumbleweaveSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;

	Jumbleweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();
};

extern Model* modelJumbleweave;

} // namespace tapefield
