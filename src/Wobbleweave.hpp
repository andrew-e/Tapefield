#pragma once

#include <atomic>

#include <rack.hpp>

#include "dsp/WobbleEngine.hpp"

using namespace rack;

namespace tapefield {

struct WobbleSnapshot {
	float egoId = 0.5f;
	float woggle = 0.2f;
	float speed = 0.5f;
	float clockHz = 1.f;
	float stepped = 0.f;
	float smooth = 0.f;
	float woggleCv = 0.f;
	float burstGate = 0.f;
	bool clockHigh = false;
	bool frozen = false;
	bool sampleTick = false;
	int traceWrite = 0;
	float traceStepped[64] = {};
	float traceSmooth[64] = {};
	float traceWoggle[64] = {};
};

struct Wobbleweave : Module {
	enum ParamIds {
		EGO_ID_PARAM,
		WOGGLE_PARAM,
		SPEED_PARAM,
		SPEED_ATT_PARAM,
		DISTURB_PARAM,
		WILD_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		EGO_INPUT,
		INFLUENCE_INPUT,
		SPEED_CV_INPUT,
		EXT_CLOCK_INPUT,
		WILD_CV_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		SMOOTH_VCO_OUTPUT,
		RING_MOD_OUTPUT,
		WOGGLE_VCO_OUTPUT,
		STEPPED_OUTPUT,
		SMOOTH_CV_OUTPUT,
		WOGGLE_CV_OUTPUT,
		BURST_OUTPUT,
		CLOCK_OUTPUT,
		NUM_OUTPUTS
	};
	enum LightIds {
		SYSTEM_CLOCK_LIGHT,
		INTERNAL_CLOCK_LIGHT,
		BURST_LIGHT,
		STEPPED_LIGHT,
		NUM_LIGHTS
	};

	WobbleEngine engine;
	WobbleSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};

	float traceStepped[64] = {};
	float traceSmooth[64] = {};
	float traceWoggle[64] = {};
	int traceWrite = 0;
	int traceCounter = 0;
	int publishCounter = 0;
	int lightCounter = 0;
	std::atomic<bool> reseedRequest{false};

	Wobbleweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* root) override;
	void publishSnapshot();
};

extern Model* modelWobbleweave;

} // namespace tapefield
