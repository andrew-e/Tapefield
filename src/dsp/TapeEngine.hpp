#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "EnvelopeFollower.hpp"
#include "ReelBuffer.hpp"
#include "SpliceMap.hpp"

namespace tapefield {

struct ReelState {
	ReelBuffer reel;
	SpliceMap splices;
	std::string name;
};

struct TapeControls {
	float sos = 1.f;
	float gene = 0.f;
	float variSpeed = 0.625f;
	float morph = 0.25f;
	float slide = 0.f;
	float organize = 0.f;

	float geneAtten = 0.f;
	float variAtten = 0.f;
	float slideAtten = 0.f;

	float sosCv = 0.f;
	float geneCv = 0.f;
	float variCv = 0.f;
	float morphCv = 0.f;
	float slideCv = 0.f;
	float organizeCv = 0.f;

	bool sosCvConnected = false;
	bool playConnected = false;
	bool clockConnected = false;

	bool recButton = false;
	bool spliceButton = false;
	bool shiftButton = false;

	bool recGate = false;
	bool spliceGate = false;
	bool shiftGate = false;
	bool playGate = false;
	bool clockGate = false;

	float inputGainDb = 0.f;
	bool inputOnly = false;
	int reelBankCount = 0;
	int activeReelSlot = 0;
};

struct TapeIO {
	float audioL = 0.f;
	float audioR = 0.f;
};

struct TapeStatus {
	int splice = 0;
	int spliceCount = 1;
	float playhead = 0.f;
	float geneStart = 0.f;
	float geneLength = 0.f;
	float spliceStart = 0.f;
	float spliceLength = 0.f;
	bool recording = false;
	bool playing = true;
	bool recordArmed = false;
	bool clockConnected = false;
	bool inputOnly = false;
	int activeVoices = 0;
	float speed = 0.f;
	bool reelMode = false;
	int reelSelect = 0;
	int reelBankCount = 0;
	int activeReelSlot = 0;
	bool timeStretch = false;
	float stretchFactor = 1.f;
	uint32_t inputGainCycleRequest = 0;
	uint32_t reelDeleteRequest = 0;
};

/** Owns the tape transport and granular scheduler. No allocations in process(). */
struct TapeEngine {
	static constexpr int MAX_VOICES = 4;

	ReelState* state = nullptr;
	float sampleRate = 48000.f;

	TapeStatus status;

	// Smoothed panel values.
	float sos = 1.f;
	float gene = 0.f;
	float vari = 0.625f;
	float morph = 0.25f;
	float slide = 0.f;
	float organize = 0.f;

	// Detail state.
	int currentSplice = 0;
	int pendingSplice = 0;
	int shiftOffset = 0;
	float lastOrganize = 0.f;
	double lastGeneStart = 0.0;
	double sourcePos = 0.0;
	double launchTimer = 0.0;
	float eosgTimer = 0.f;
	float clockPeriod = 0.5f;
	float clockTimer = 0.f;
	bool clockSeen = false;
	bool stretchActive = false;
	double stretchPos = 0.0;
	float stretchFactor = 1.f;
	uint32_t rngState = 0x9e3779b9u;
	bool playing = true;
	bool playPrev = true;
	bool clockPrev = false;
	bool recGatePrev = false;
	bool spliceGatePrev = false;
	bool shiftGatePrev = false;
	bool recButtonPrev = false;
	bool spliceButtonPrev = false;
	bool shiftButtonPrev = false;
	bool recHeld = false;
	bool spliceHeld = false;
	bool recButtonUsed = false;
	bool spliceButtonUsed = false;
	bool deleteSpliceOnRelease = false;
	bool shiftButtonUsed = false;
	bool shiftSpliceHeld = false;
	bool shiftRecHeld = false;
	bool shiftSpliceAllDone = false;
	bool shiftRecAllDone = false;
	float shiftSpliceTimer = 0.f;
	float shiftRecTimer = 0.f;
	bool recording = false;
	bool recordNew = false;
	bool recordArmedStart = false;
	bool recordArmedStop = false;
	bool recordArmedNew = false;
	bool forceLiveRecord = false;
	bool reelMode = false;
	bool reelModeToggle = false;
	int reelSelect = 0;
	float lastReelOrganize = -1.f;
	int reelBankCount = 0;
	int activeReelSlot = 0;
	uint32_t inputGainCycleRequest = 0;
	uint32_t reelDeleteRequest = 0;
	int recordSplice = 0;
	int recordPos = 0;
	int pendingNewSpliceMarker = -1;

	// Loop crossfade state.
	float fadeSeconds = 0.004f;

	struct Voice {
		bool active = false;
		double pos = 0.0;
		double inc = 0.0;
		double age = 0.0;
		double duration = 0.0;
		float pan = 0.f;
		float gl = 0.707f;
		float gr = 0.707f;
		float gain = 1.f;
		float fade = 0.002f;
		float ratio = 1.f;
		int spliceIndex = 0;
		bool lead = false;
		bool hann = false;
	};

	std::array<Voice, MAX_VOICES> voices;

	EnvelopeFollower follower;

	void setState(ReelState* s);
	void reset();
	void process(TapeControls& controls, const TapeIO& in, TapeIO& out, float sampleTime);

	int spliceStart() const;
	int spliceEnd() const;
	int spliceLength() const;
	float geneSeconds() const;
	float geneStartFrame(float start, float len, float geneFrames) const;
	void adoptPending();
	void launchGrain(float geneFrames, float speed, int voiceHint, bool clockLaunch, bool force);
	void launchStretchGrain(float geneFrames, float speed);
	void advanceStretchSource(float frames);
	void wrapSource();
	void wrapPosition(double& pos);
	void enterReelMode();
	void exitReelMode();
	void advanceSource(float frames);
	void stopPlayback();
	void retrigger();
	void beginRecord(bool newSplice);
	void stopRecord();
	void toggleRecord();
	void addMarker();
	void incrementSplice();
	void handleButtons(const TapeControls& c, bool shiftHeld);
	void handleGates(const TapeControls& c, bool shiftHeld);
	void recordSample(float liveL, float liveR, float loopL, float loopR, float sosValue);
	float readVoice(const Voice& v) const;
	void renderContinuous(float speed, float& l, float& r);
};

} // namespace tapefield
