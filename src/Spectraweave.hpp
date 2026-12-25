#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#include <rack.hpp>

#include "dsp/SpectralEngine.hpp"

using namespace rack;

namespace tapefield {

struct SpectraweaveSnapshot {
	SpectralStatus status;
	bool shift[2];
	bool slotDisplay;
	int slotDisplayValue;
	bool busy;

	SpectraweaveSnapshot() {
		shift[0] = shift[1] = false;
		slotDisplay = false;
		slotDisplayValue = 0;
		busy = false;
	}
};

// UI thread -> audio thread.
struct SpectraCommand {
	enum Type {
		SET_MODE,
		SET_SLOT,
		SET_SUB,
		SET_FOLLOW,
		SET_LOW_FREQ,
		SET_FINE_SCAN,
		SET_LIVE_SUB,
		RECORD_TOGGLE,
		DELETE_SLOT,
		RESEED
	};
	Type type = SET_MODE;
	int side = 0;
	int value = 0;
	uint32_t seed = 0;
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
		WILD_PARAM,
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
		WILD_CV_INPUT,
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

	// Panel gesture state (audio thread).
	bool modePrev[2] = {false, false};
	bool shiftPrev[2] = {false, false};
	bool followPrev = false;
	float shiftHold[2] = {0.f, 0.f};
	bool shiftModifier[2] = {false, false};
	bool shiftLongFired[2] = {false, false};
	bool shiftCombo[2] = {false, false};
	float bothShiftHold = 0.f;
	bool bothShiftActive = false;
	bool deleteFired = false;
	int firstShiftSide = 0;
	double tapClock = 0.0;
	double lastTapTime[2] = {-10.0, -10.0};
	int slotDisplayValue = 0;
	float slotDisplayTimer = 0.f;
	float blink = 0.f;
	dsp::SchmittTrigger clockTrigger[2];

	// UI -> audio commands.
	dsp::RingBuffer<SpectraCommand, 64> commands;
	std::mutex commandMutex; // serialises UI-side producers
	SpectraCommand deferred; // a clear waiting for an earlier one to finish
	bool haveDeferred = false;

	// Persistence. Arrays live in the patch's storage folder; the shared
	// library folder is used to seed new instances and for explicit
	// import/export.
	std::atomic<bool> arraysInPatch{false};
	std::atomic<uint32_t> savedVersion[2][SPECTRAL_SLOTS];
	std::atomic<bool> added{false};
	std::mutex saveMutex; // one writer of the array folder at a time

	// Worker for loading arrays off the audio and UI threads.
	struct Job {
		enum Type { LOAD_DIR, SAVE_DIR };
		Type type = LOAD_DIR;
		std::string dir;
		// LOAD_DIR: used instead when dir does not exist.
		std::string fallbackDir;
		// Slots loaded from dir (or written to it) count as saved.
		bool markSaved = false;
		// SAVE_DIR: the arrays now live in the patch.
		bool inPatch = false;
	};
	std::thread worker;
	std::mutex jobMutex;
	std::condition_variable jobCv;
	std::deque<Job> jobs;
	std::atomic<bool> quit{false};
	std::atomic<int> busy{0};

	Spectraweave();
	~Spectraweave() override;
	void process(const ProcessArgs& args) override;
	void onSampleRateChange(const SampleRateChangeEvent& e) override;
	void onReset(const ResetEvent& e) override;
	void onAdd(const AddEvent& e) override;
	void onSave(const SaveEvent& e) override;
	json_t* dataToJson() override;
	void paramsFromJson(json_t* rootJ) override;
	void dataFromJson(json_t* rootJ) override;
	void publishSnapshot();

	// UI thread.
	void sendCommand(SpectraCommand::Type type, int side, int value = 0, uint32_t seed = 0);
	void postJob(const Job& job);
	static std::string libraryDir();
	static std::string arrayFileName(int side, int slot);
	std::string patchDir();
	// Writes arrays changed since the last save to the patch folder, so an
	// autosave or a crash keeps them. Called about once a second.
	void checkDirty();

	// Audio thread.
	void applyCommands();
	void cycleSlot(int side);
	void showSlot(int side);
	void toggleRecording(int side);

private:
	void workerLoop();
	void loadDir(const std::string& dir, bool markSaved);
	void saveDir(const std::string& dir, bool markSaved);
};

extern Model* modelSpectraweave;

} // namespace tapefield
