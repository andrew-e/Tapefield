#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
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
	float morphDensity = 1.f;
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
	bool busy = false;
	bool reelFull = false;
	bool deleteLocked = false;
	bool folderMode = false;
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
		WILD_PARAM,
		ORGANIZE_ATT_PARAM,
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
		WILD_CV_INPUT,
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

	// ---- Worker jobs (UI/main thread -> worker).
	struct Job {
		enum Type {
			LOAD_FILE,       // load path; optionally apply saved JSON markers
			EXPORT_FILE,     // write the current reel to path
			CLEAR_REEL,      // replace with an empty reel
			APPLY_MARKERS,   // copy the current reel with JSON markers applied
			SET_FOLDER,      // scan a reel folder and load its first reel
			LOAD_SLOT,       // switch to a bank/folder slot (saving the outgoing reel)
			DELETE_SLOT,     // remove a bank/folder slot
		};
		Type type = LOAD_FILE;
		std::string path;
		bool applyJson = false;
		bool addToBank = false;
		bool patchReel = false; // the loaded reel belongs to the patch, not a file
		int slot = -1;
	};

	static constexpr int RETIRE_SLOTS = 8;

	TapeEngine engine;
	TapeOptions options;

	std::atomic<ReelState*> currentState{nullptr};
	std::atomic<ReelState*> pendingState{nullptr};
	std::atomic<ReelState*> retired[RETIRE_SLOTS];
	ReelState* heldPending = nullptr; // audio thread: a pending state waiting for a free retire slot

	// Worker.
	std::thread worker;
	std::mutex jobMutex;
	std::condition_variable jobCv;
	std::deque<Job> jobs;
	std::atomic<bool> quit{false};
	std::atomic<int> busyCount{0};
	// Guards state lifetime for readers outside the audio thread (save, JSON, export).
	std::mutex stateMutex;
	// Guards the bank/folder configuration shared by UI and worker.
	std::mutex configMutex;

	// Audio thread -> worker requests.
	std::atomic<uint32_t> heavyReqSeq{0};
	std::atomic<uint32_t> heavyDoneSeq{0};
	std::atomic<int> heavyReqType{0};
	std::atomic<int> heavyReqSplice{0};
	std::atomic<bool> reelModeAtomic{false};
	std::atomic<int> reelSelectAtomic{0};
	std::atomic<uint32_t> reelDeleteSeq{0};
	std::atomic<bool> forceExitReelMode{false};
	uint32_t lastHeavySeen = 0;
	uint32_t lastReelDeleteSeen = 0;

	// Worker-side reel-mode bookkeeping.
	bool workerReelMode = false;
	int workerLastSel = -1;
	int workerLoadedSel = -1;
	double workerSelTime = 0.0;
	uint32_t workerDeleteSeen = 0;
	uint32_t workerHeavySeen = 0;

	UiSnapshot snapshots[2];
	std::atomic<int> snapshotIndex{0};
	std::atomic<uint32_t> snapshotSeq{0};
	int publishCounter = 0;
	int lightCounter = 0;
	float splicePulse = 0.f;
	float flashTime = 0.f;

	// Persisted configuration.
	std::vector<int> savedMarkers;
	int savedSelected = 0;
	int savedLength = -1;
	bool hasSavedJson = false;
	std::string reelPath;
	std::vector<std::string> reelPaths;
	std::string folderPath;
	int activeReelSlot = 0;
	std::atomic<int> bankCount{0};
	std::atomic<int> activeSlotAtomic{0};
	uint32_t lastGainCycleRequest = 0;
	bool embedAudio = true;
	bool inputOnly = false;
	int inputGainStep = 1;
	int seamMs = 4;
	bool added = false;
	std::string storageDir;
	uint32_t lastSavedGeneration = 0xffffffffu;

	dsp::SchmittTrigger clockTrigger;
	dsp::SchmittTrigger playTrigger;
	dsp::SchmittTrigger recTrigger;
	dsp::SchmittTrigger spliceTrigger;
	dsp::SchmittTrigger shiftTrigger;

	Reelweave();
	~Reelweave() override;

	void process(const ProcessArgs& args) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* rootJ) override;
	void onAdd(const AddEvent& e) override;
	void onRemove(const RemoveEvent& e) override;
	void onSave(const SaveEvent& e) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	void onRandomize(const RandomizeEvent& e) override;

	// Called from the UI thread.
	void postJob(const Job& job);
	void requestLoad(const std::string& path);
	void requestExport(const std::string& path);
	void requestClear();
	void requestFolder(const std::string& path);
	void requestSlot(int slot);
	void writeOptionsFile();
	bool isBusy() const;
	float inputGainDb() const;

private:
	static ReelState* makeEmptyState();
	void workerLoop();
	void runJob(const Job& job);
	void pollAudioRequests();
	void publish(ReelState* s, bool clean = true);
	void drainRetired();
	bool snapshotMarkers(ReelState* s, std::vector<int>& markers, int& length, int& selected);
	bool saveStateToFile(ReelState* s, const std::string& path, std::string& error);
	bool saveIfDirtyLocked(ReelState* s);
	ReelState* copyState(ReelState* s);
	ReelState* loadFileState(const std::string& path, std::string& error);
	void applyJsonMarkers(ReelState* s);
	std::vector<std::string> scanFolder(const std::string& dir);
	std::string newFolderReelPath();
	void readOptionsFile(const std::string& dir);
	void switchToSlot(int slot, bool saveOutgoing, bool commitNew);
	void deleteSlot(int slot);
	void publishSnapshot(const TapeIO& out);
	void updateBankAtomics();
};

} // namespace tapefield
