#pragma once

#include <atomic>

#include <rack.hpp>

#include "dsp/PlexusEngine.hpp"

using namespace rack;

namespace tapefield {

struct PlexweaveSnapshot {
	float size = 0.5f;
	float plexus = 0.f;
	float decay = 0.45f;
	float diffuse = 0.3f;
	float color = 0.55f;
	float couple = 0.f;
	float skew = 0.25f;
	int skewMode = 0;
	float sizeMs = 34.f;
	float echoMs = 275.f;
	float rt60 = 0.f;
	float envelope = 0.f;
	float wetL = 0.f;
	float wetR = 0.f;
	int activePaths = 8;
	float density = 1.f;
	bool send = true;
};

extern Model* modelPlexweave;

struct Plexweave : Module {
	enum ParamIds {
		LEVEL_PARAM,
		MIX_PARAM,
		COUPLE_PARAM,
		PLEXUS_PARAM,
		SIZE_PARAM,
		DIFFUSE_PARAM,
		DECAY_PARAM,
		COLOR_PARAM,
		SKEW_PARAM,
		SKEW_MODE_PARAM,
		ATT_MIX_PARAM,
		ATT_COUPLE_PARAM,
		ATT_PLEXUS_PARAM,
		ATT_SIZE_PARAM,
		ATT_DIFFUSE_PARAM,
		ATT_DECAY_PARAM,
		ATT_COLOR_PARAM,
		WILD_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		AUDIO_L_INPUT,
		AUDIO_R_INPUT,
		MIX_CV_INPUT,
		COUPLE_CV_INPUT,
		PLEXUS_CV_INPUT,
		SIZE_CV_INPUT,
		DIFFUSE_CV_INPUT,
		DECAY_CV_INPUT,
		COLOR_CV_INPUT,
		SEND_INPUT,
		WILD_CV_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		AUDIO_L_OUTPUT,
		AUDIO_R_OUTPUT,
		CV_OUTPUT,
		NUM_OUTPUTS
	};
	enum LightIds {
		SKEW_INVERSE_LIGHT,
		SKEW_TANDEM_LIGHT,
		NUM_LIGHTS
	};

	PlexusEngine engine;
	PlexweaveSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;

	int skewMode = 0;
	int cvOutSource = 0; // 0 = wet signal, 1 = input
	dsp::SchmittTrigger skewTrigger;
	dsp::SchmittTrigger sendTrigger;
	bool sendState = true;

	Plexweave();
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();
};

} // namespace tapefield
