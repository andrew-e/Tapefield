#pragma once

#include <atomic>

#include <rack.hpp>

#include "dsp/MimeoEngine.hpp"

using namespace rack;

namespace tapefield {

struct MimeoSnapshot {
	float zone = 3.f;
	float rate = 0.5f;
	float delayMs = 100.f;
	float repeats = 0.4f;
	float halo = 0.2f;
	float color = 0.8f;
	float mix = 0.5f;
	float rateHz = 10.f;
	float inputGainDb = 0.f;
	bool hold = false;
	bool flip = false;
	bool skew = false;
	bool pingPong = false;
	bool swap = false;
	bool tempo = false;
	bool rateHigh = false;
};

struct Mimeoweave : Module {
	enum ParamIds {
		MIX_PARAM,
		REPEATS_PARAM,
		HALO_PARAM,
		ZONE_PARAM,
		COLOR_PARAM,
		RATE_PARAM,
		HOLD_PARAM,
		FLIP_PARAM,
		SKEW_PARAM,
		ATT_ZONE_PARAM,
		ATT_COLOR_PARAM,
		ATT_RATE_PARAM,
		WILD_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		AUDIO_L_INPUT,
		AUDIO_R_INPUT,
		MIX_CV_INPUT,
		REPEATS_CV_INPUT,
		HALO_CV_INPUT,
		ZONE_CV_INPUT,
		COLOR_CV_INPUT,
		RATE_CV_INPUT,
		MICRO_RATE_INPUT,
		HOLD_INPUT,
		FLIP_INPUT,
		TEMPO_INPUT,
		WILD_CV_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		AUDIO_L_OUTPUT,
		AUDIO_R_OUTPUT,
		RATE_OUTPUT,
		NUM_OUTPUTS
	};
	enum LightIds {
		HOLD_LIGHT,
		FLIP_LIGHT,
		SKEW_LIGHT,
		NUM_LIGHTS
	};

	MimeoEngine engine;
	MimeoSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;

	bool hold = false;
	bool flip = false;
	bool skewOn = false;
	bool pingPong = false;
	bool swap = false;
	int inputGainStep = 1;

	bool holdPrev = false;
	bool flipPrev = false;
	bool skewButtonPrev = false;
	float skewHoldTime = 0.f;
	bool skewLongFired = false;
	int lightCounter = 0;
	float flashPhase = 0.f;

	dsp::SchmittTrigger holdGateTrigger;
	dsp::SchmittTrigger flipGateTrigger;
	dsp::SchmittTrigger skewTrigger;

	Mimeoweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();
	float inputGainDb() const;
};

extern Model* modelMimeoweave;

} // namespace tapefield
