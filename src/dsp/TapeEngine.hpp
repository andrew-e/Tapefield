#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>

#include "EnvelopeFollower.hpp"
#include "ReelBuffer.hpp"
#include "SpliceMap.hpp"
#include "Wild.hpp"

namespace tapefield {

struct ReelState {
	ReelBuffer reel;
	SpliceMap splices;
	std::string name;
	std::string path;   // file this reel belongs to (bank/folder), empty for patch-only reels
	int slot = -1;      // bank/folder slot, -1 = none
	uint32_t savedGeneration = 0; // generation last written to `path` (worker only)
	// Bumped by the audio thread on every edit (audio or markers); savers skip
	// unchanged reels.
	std::atomic<uint32_t> generation{0};
	// Seqlock around marker edits so savers can take a consistent snapshot.
	std::atomic<uint32_t> seq{0};
};

/** Alternate behaviours (options file codes), all 0 = classic. */
struct TapeOptions {
	int vsop = 0; // 0 classic, 1 bidirectional with 1 V/oct CV, 2 forward-only 1 V/oct
	int inop = 0; // 1 = record input only (no sound-on-sound mix into the reel)
	int pmin = 0; // 1 = right input becomes a play-position CV when left is the only audio input
	int omod = 0; // 0 = Organize at end of gene/splice, 1 = immediate
	int gnsm = 0; // 1 = smooth (Hann) gene windows
	int rsop = 0; // 1 = swap REC (new splice) and REC+SPLICE (current splice)
	int pmod = 0; // 0 classic, 1 momentary, 2 trigger loop
	int ckop = 0; // 0 auto (Morph decides), 1 always gene-shift, 2 always time-stretch
	int cvop = 0; // 0 envelope, 1 gene ramp
	float mcr[3] = {2.f, 3.f, 4.f}; // chord ratios for instances 2..4 (negative = reversed)
	bool splitStaysLeft = false;    // after a split keep playing the left part (off = continue right)
};

struct TapeControls {
	float sos = 1.f;
	float gene = 0.f;
	float variSpeed = 0.751004f;
	float morph = 0.149f;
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
	float positionCv = 0.f; // pmin

	bool sosCvConnected = false;
	bool playConnected = false;
	bool clockConnected = false;

	bool recButton = false;
	bool spliceButton = false;
	bool shiftButton = false;

	// Gate inputs are levels (Schmitt-triggered by the module); the engine finds edges.
	bool recGate = false;
	bool spliceGate = false;
	bool shiftGate = false;
	bool playGate = true;
	bool clockGate = false;

	float inputGainDb = 0.f;
	float wild = 0.f; // 0..1, knob plus CV
	bool inputOnly = false;
	bool busy = false; // a heavy reel operation is running on the worker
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
	float morphDensity = 1.f;
	bool reelMode = false;
	int reelSelect = 0;
	int reelBankCount = 0;
	int activeReelSlot = 0;
	bool timeStretch = false;
	float stretchFactor = 1.f;
	bool reelFull = false;
	bool deleteLocked = false;
	float geneRamp = 0.f;
	uint32_t inputGainCycleRequest = 0;
	uint32_t reelDeleteRequest = 0;
	uint32_t heavyRequest = 0;
	int heavyType = 0;
	int heavySplice = 0;
};

/** Owns the tape transport and gene scheduler. No allocations in process(). */
struct TapeEngine {
	static constexpr int MAX_VOICES = 6;  // genes sounding at once
	static constexpr int VOICE_SLOTS = 16; // those, and the ones fading out
	static constexpr int MAX_AUDIBLE = 4;
	enum HeavyType { HEAVY_NONE = 0, HEAVY_DELETE_SPLICE_AUDIO = 1, HEAVY_CLEAR_REEL = 2 };

	ReelState* state = nullptr;
	float sampleRate = 48000.f;   // host rate
	double reelRatio = 1.0;       // reel frames per host sample at 1x
	TapeOptions opt;

	TapeStatus status;

	// Smoothed panel values.
	float sos = 1.f;
	float gene = 0.f;
	float vari = 0.751004f;
	float morph = 0.149f;
	float slide = 0.f;
	float organize = 0.f;

	// Transport.
	int currentSplice = 0;
	int pendingSplice = 0;
	int shiftOffset = 0;
	int organizeBase = -1;
	double sourcePos = 0.0;   // continuous-mode playhead (reel frames)
	double launchTimer = 0.0; // seconds until the next gene
	int geneShift = 0;
	uint32_t instanceCounter = 0;
	double leadPos = 0.0;     // audible position of the newest gene
	double leadAge = 0.0, leadDur = 1.0;
	bool playing = true;
	bool playPrev = true;
	bool stopPending = false;  // stop at the end of the current gene/splice
	float outFade = 1.f;       // global output fade (stop/momentary)
	float outFadeTarget = 1.f;
	double contFadeAge = 1e9;  // fade-in of the continuous playhead after a jump (s)
	bool continuousPrev = false;

	// Clock.
	bool clockPrev = false;
	bool clockSeen = false;
	float clockTimer = 0.f;
	float clockPeriod = 0.5f;
	bool clockPeriodValid = false;
	// Stretch.
	bool stretchActive = false;
	double stretchElapsed = 0.0;
	double stretchAnchor = 0.0;
	double stretchHop = 0.0;
	float stretchFactor = 1.f;
	// Deletes are locked when Play is being clocked.
	float playEdgeTimes[2] = {-100.f, -100.f};
	float engineTime = 0.f;

	uint32_t rngState = 0x9e3779b9u;

	// Wild: what was just played picks where the tape plays from next.
	WildAmount wild;
	WildFold fold;
	float heard = 0.f;     // short memory of the playback
	double passLeft = 0.0; // reel frames left in a displaced pass of the whole splice
	int passSplice = 0;
	bool passWrapped = false; // the playhead went through the join on the last sample

	// Gates/buttons.
	bool recGatePrev = false, spliceGatePrev = false, shiftGatePrev = false;
	bool recButtonPrev = false, spliceButtonPrev = false, shiftButtonPrev = false;
	bool recHeld = false, spliceHeld = false;
	bool recButtonUsed = false, spliceButtonUsed = false, shiftButtonUsed = false;
	bool shiftSpliceHeld = false, shiftRecHeld = false;
	bool shiftSpliceAllDone = false, shiftRecAllDone = false;
	float shiftSpliceTimer = 0.f, shiftRecTimer = 0.f;

	// Recording.
	bool recording = false;
	bool recordNew = false;
	bool recordArmedStart = false, recordArmedStop = false, recordArmedNew = false;
	bool forceLiveRecord = false;
	int recordSplice = 0;
	int recStart = 0, recEnd = 0;
	int recordPos = 0;
	int pendingNewSpliceMarker = -1;
	double recPhase = 0.0;
	double lockedPrevPos = -1.0;
	double wrapLanding = 0.0;
	int seamSplice = -1;       // the splice the running join crossfades into
	int seamDirection = 0;
	bool tapeStill = false;
	float slideDone = 0.f;     // the Slide the playhead has already followed
	// Whatever is left of a step the crossfades could not foresee (an edit).
	bool stepPending = false;
	float stepL = 0.f, stepR = 0.f, stepAge = 1e9f;
	float loopPrevL = 0.f, loopPrevR = 0.f;
	double pmFrames = 0.0;
	bool inputOnlyNow = false;
	float reelFullTimer = 0.f;
	// Input/loop history for resampling into the 48 kHz reel.
	float histInL[4] = {}, histInR[4] = {};
	float histLoopL[4] = {}, histLoopR[4] = {};
	struct Biquad {
		float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
		float process(float x) {
			float y = b0 * x + z1;
			z1 = b1 * x - a1 * y + z2;
			z2 = b2 * x - a2 * y;
			return y;
		}
	};
	Biquad aaL[2], aaR[2];
	bool aaActive = false;

	// Reel mode.
	bool reelMode = false;
	bool reelModeToggle = false;
	int reelSelect = 0;
	float lastReelOrganize = -1.f;
	int reelBankCount = 0;
	int activeReelSlot = 0;
	uint32_t inputGainCycleRequest = 0;
	uint32_t reelDeleteRequest = 0;
	uint32_t heavyRequest = 0;
	int heavyType = HEAVY_NONE;
	int heavySplice = 0;

	// Seam crossfade.
	float fadeSeconds = 0.004f;

	// Output stages.
	float dcInL = 0, dcInR = 0, dcInXL = 0, dcInXR = 0;
	float dcOutL = 0, dcOutR = 0, dcOutXL = 0, dcOutXR = 0;
	float dcR = 0.9997f;
	float eosgTimer = 0.f;
	float eosgGap = 0.f;
	float energy = 0.f;
	float cvOut = 0.f;

	struct Voice {
		bool active = false;
		double pos = 0.0;   // reel frames
		double inc = 0.0;   // reel frames per host sample
		double age = 0.0;   // seconds
		double duration = 0.0;
		double fade = 0.002;
		float gl = 1.f, gr = 1.f;
		float gain = 1.f;
		float ratio = 1.f;
		float release = 0.f; // forced fade-out remaining (s), 0 = none
		int spliceIndex = 0;
		bool hann = false;
		bool tail = false;   // fade-out-only continuation voice (seamless jumps)
		bool loose = false;  // a tail that may run across its splice's edges
		bool wait = false;   // starts on the next sample: this one has already been played
		bool joined = false; // has reached the join of its splice
	};
	std::array<Voice, VOICE_SLOTS> voices;

	EnvelopeFollower follower;

	void setState(ReelState* s);
	void setHostRate(float rate);
	void reset();
	void process(TapeControls& controls, const TapeIO& in, TapeIO& out, float sampleTime);

	int spliceStart() const;
	int spliceEnd() const;
	int spliceLength() const;
	float geneSeconds() const;
	double geneAnchorStart(double geneSpan) const;
	// Wild: geneAnchorStart(), moved to a newly picked place in the splice.
	double wildAnchor(double geneSpan);
	void adoptPending(bool fade = true);
	void bumpGeneration();
	void markerEditBegin();
	void markerEditEnd();

private:
	float rand01();
	Voice* allocVoice(bool tail);
	float voiceLevel(const Voice& v) const;
	void releaseVoice(Voice& v);
	void readVoice(Voice& v, float& l, float& r);
	void softenEdit();
	void followSlide(float target, float speed);
	void adoptSeam();
	Voice* spawnTail(double pos, double inc, int splice);
	void launchGene(double geneSpan, float speed, const struct MorphState& ms);
	void launchStretchGrain(float speed, const struct MorphState& ms, double subSeconds);
	void retrigger();
	void beginRecord(bool newSplice);
	void stopRecord();
	void toggleRecord();
	void requestRecord(bool newSplice);
	void addMarker();
	void incrementSplice();
	void deleteNextMarkerNow();
	bool deletesLocked() const;
	void handleButtons(const TapeControls& c);
	void handleGates(const TapeControls& c);
	void writeReelFrame(int pos, float l, float r);
	void recordHostSample(float liveL, float liveR, float loopL, float loopR, bool locked, double prevPos, double newPos);
	void renderContinuous(float speed, float& l, float& r);
	bool advanceContinuous(float speed, bool playHigh); // true when a new pass begins
	void fadeOutPlayhead(float speed);
	void moveContinuous(double pos, float speed);
	void wildPass(bool wrapped, float speed);
	void fireEosg();
	void enterReelMode();
	void exitReelMode();
	void requestHeavy(int type);
};

} // namespace tapefield
