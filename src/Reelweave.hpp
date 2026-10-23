#pragma once

#include <atomic>
#include <string>
#include <vector>

#include <rack.hpp>

#include "dsp/TapeEngine.hpp"

using namespace rack;

namespace tapefield {

struct UiSnapshot {
	int splice = 0;
	int spliceCount = 1;
	float playhead = 0.f;
	float geneStart = 0.f;
	float geneLength = 1.f;
	float speed = 0.f;
	float cvOut = 0.f;
	bool recording = false;
	bool playing = true;
	bool armed = false;
	bool clockConnected = false;
	bool inputOnly = false;
	int activeVoices = 0;
	int inputGainStep = 1;
	int seamMs = 4;
	bool reelMode = false;
	int reelSelect = 0;
	int reelBankCount = 0;
	int activeReelSlot = 0;
	bool timeStretch = false;
	float stretchFactor = 1.f;
	uint32_t inputGainCycleRequest = 0;
	uint32_t reelDeleteRequest = 0;
	float audioL = 0.f;
	float audioR = 0.f;
};

struct ReelweaveWidget;

extern Model* modelReelweave;

struct Reelweave : Module {
	enum ParamIds {
		SOS_PARAM,
		GENE_PARAM,
		VARI_PARAM,
		MORPH_PARAM,
		SLIDE_PARAM,
		ORGANIZE_PARAM,
		GENE_ATT_PARAM,
		VARI_ATT_PARAM,
		SLIDE_ATT_PARAM,
		REC_BUTTON_PARAM,
		SPLICE_BUTTON_PARAM,
		SHIFT_BUTTON_PARAM,
		NUM_PARAMS
	};
	enum InputIds {
		AUDIO_L_INPUT,
		AUDIO_R_INPUT,
		SOS_CV_INPUT,
		GENE_CV_INPUT,
		VARI_CV_INPUT,
		MORPH_CV_INPUT,
		SLIDE_CV_INPUT,
		ORGANIZE_CV_INPUT,
		CLOCK_INPUT,
		PLAY_INPUT,
		REC_INPUT,
		SPLICE_INPUT,
		SHIFT_INPUT,
		NUM_INPUTS
	};
	enum OutputIds {
		AUDIO_L_OUTPUT,
		AUDIO_R_OUTPUT,
		CV_OUTPUT,
		EOSG_OUTPUT,
		NUM_OUTPUTS
	};
	enum LightIds {
		REC_LIGHT,
		SPLICE_LIGHT,
		SHIFT_LIGHT,
		NUM_LIGHTS
	};

	TapeEngine engine;

	std::atomic<ReelState*> currentState{nullptr};
	std::atomic<ReelState*> pendingState{nullptr};
	std::atomic<ReelState*> retiredState{nullptr};

	UiSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};

	std::vector<int> savedMarkers;
	bool hasSavedMarkers = false;
	std::string reelPath;
	std::vector<std::string> reelPaths;
	int activeReelSlot = 0;
	std::atomic<int> bankCount{0};
	std::atomic<int> activeSlotAtomic{0};
	uint32_t lastGainCycleRequest = 0;
	bool embedAudio = true;
	bool inputOnly = false;
	int inputGainStep = 1;
	int seamMs = 4;

	dsp::SchmittTrigger clockTrigger;
	dsp::SchmittTrigger playTrigger;
	dsp::SchmittTrigger recTrigger;
	dsp::SchmittTrigger spliceTrigger;
	dsp::SchmittTrigger shiftTrigger;

	float displayL = 0.f;
	float displayR = 0.f;

	Reelweave();
	~Reelweave() override;

	void process(const ProcessArgs& args) override;
	json_t* dataToJson() override;
	void dataFromJson(json_t* rootJ) override;
	void onAdd(const AddEvent& e) override;
	void onSave(const SaveEvent& e) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	void onRandomize(const RandomizeEvent& e) override;

	ReelState* makeEmptyState(int sampleRate);
	bool loadReelFromPath(const std::string& path, std::string& error, bool addToBank = true);
	bool saveReelToPath(const std::string& path, std::string& error);
	void clearReel();
	void addReelToBank(const std::string& path);
	void updateBankAtomics();
	void previewReelSlot(int index);
	void commitReelSlot(int index);
	void deleteReelSlot(int index);
	void cycleInputGain();
	void unloadRetired();
	void publishSnapshot(const TapeIO& in, const TapeIO& out);
	void applySavedMarkers();

	float inputGainDb() const;
};

} // namespace tapefield
