#include "TapeEngine.hpp"

#include <algorithm>
#include <cmath>

#include "GeneSizeMap.hpp"
#include "MorphMap.hpp"
#include "VariSpeedMap.hpp"

namespace tapefield {
namespace {

constexpr double PI_D = 3.14159265358979323846;
constexpr float PI_F = 3.14159265358979323846f;
constexpr double REEL_RATE = 48000.0;
constexpr float EOSG_SECONDS = 0.008f;
constexpr float WILD_MEMORY_SECONDS = 0.05f; // how much of the playback Wild remembers
constexpr float WILD_MEMORY_GAIN = 37.f;     // ...and how finely it listens (1.0 = 5 V)

float clamp01(float x) {
	return std::max(0.f, std::min(1.f, x));
}

float lerp(float a, float b, float t) {
	return a + (b - a) * t;
}

// Hermite interpolation between h[1] and h[2] (one sample of latency).
float hermite4(const float* h, float t) {
	float c1 = 0.5f * (h[2] - h[0]);
	float c2 = h[0] - 2.5f * h[1] + 2.f * h[2] - 0.5f * h[3];
	float c3 = 0.5f * (h[3] - h[0]) + 1.5f * (h[1] - h[2]);
	return ((c3 * t + c2) * t + c1) * t + h[1];
}

void push4(float* h, float x) {
	h[0] = h[1];
	h[1] = h[2];
	h[2] = h[3];
	h[3] = x;
}

void butterLp(TapeEngine::Biquad& b, float fc, float q, float fs) {
	float w = 2.f * PI_F * fc / fs;
	float cw = std::cos(w), sw = std::sin(w);
	float alpha = sw / (2.f * q);
	float a0 = 1.f + alpha;
	b.b0 = (1.f - cw) * 0.5f / a0;
	b.b1 = (1.f - cw) / a0;
	b.b2 = b.b0;
	b.a1 = -2.f * cw / a0;
	b.a2 = (1.f - alpha) / a0;
	b.z1 = b.z2 = 0.f;
}

} // namespace

// ---------------------------------------------------------------- setup

void TapeEngine::setHostRate(float rate) {
	sampleRate = std::max(1000.f, rate);
	reelRatio = REEL_RATE / sampleRate;
	dcR = std::exp(-2.f * PI_F * 2.f / sampleRate);
	aaActive = sampleRate > 48500.f;
	if (aaActive) {
		// 4th-order Butterworth at 20 kHz before decimating into the 48 kHz reel.
		butterLp(aaL[0], 20000.f, 0.5411961f, sampleRate);
		butterLp(aaL[1], 20000.f, 1.3065630f, sampleRate);
		aaR[0] = aaL[0];
		aaR[1] = aaL[1];
	}
}

void TapeEngine::setState(ReelState* s) {
	state = s;
	for (auto& v : voices)
		v.active = false;
	shiftOffset = 0;
	organizeBase = -1;
	geneShift = 0;
	launchTimer = 0.0;
	recording = false;
	recordArmedStart = recordArmedStop = recordArmedNew = false;
	recordNew = false;
	stretchActive = false;
	stretchFactor = 1.f;
	stopPending = false;
	lockedPrevPos = -1.0;
	contFadeAge = 0.0;
	lastSlideStart = -1.0;
	passLeft = 0.0;
	currentSplice = 0;
	if (state) {
		// Keep the reel's own selected splice (restored from the patch).
		currentSplice = state->splices.clampIndex(state->splices.selected);
		state->splices.selected = currentSplice;
		int st = spliceStart();
		sourcePos = st + slide * spliceLength();
	}
	else {
		sourcePos = 0.0;
	}
	pendingSplice = currentSplice;
}

void TapeEngine::reset() {
	for (auto& v : voices)
		v.active = false;
	currentSplice = 0;
	pendingSplice = 0;
	shiftOffset = 0;
	organizeBase = -1;
	sourcePos = 0.0;
	launchTimer = 0.0;
	geneShift = 0;
	playing = true;
	stopPending = false;
	outFade = outFadeTarget = 1.f;
	recording = false;
	recordArmedStart = recordArmedStop = recordArmedNew = false;
	recordNew = false;
	eosgTimer = eosgGap = 0.f;
	stretchActive = false;
	stretchFactor = 1.f;
	clockTimer = 0.f;
	clockSeen = false;
	clockPeriodValid = false;
	reelMode = false;
	reelSelect = 0;
	reelModeToggle = false;
	shiftSpliceHeld = shiftRecHeld = false;
	shiftSpliceAllDone = shiftRecAllDone = false;
	shiftSpliceTimer = shiftRecTimer = 0.f;
	recHeld = spliceHeld = false;
	recButtonUsed = spliceButtonUsed = shiftButtonUsed = false;
	reelFullTimer = 0.f;
	lockedPrevPos = -1.0;
	contFadeAge = 1e9;
	lastSlideStart = -1.0;
	passLeft = 0.0;
}

// ---------------------------------------------------------------- helpers

int TapeEngine::spliceStart() const {
	if (!state)
		return 0;
	return state->splices.spliceStart(currentSplice, state->reel.lengthFrames);
}

int TapeEngine::spliceEnd() const {
	if (!state)
		return 0;
	return state->splices.spliceEnd(currentSplice, state->reel.lengthFrames);
}

int TapeEngine::spliceLength() const {
	return std::max(0, spliceEnd() - spliceStart());
}

float TapeEngine::geneSeconds() const {
	if (!state)
		return 0.f;
	float len = (float) (spliceLength() / REEL_RATE);
	if (len <= 0.f)
		return 0.f;
	return GeneSizeMap::knobToSeconds(gene, len);
}

double TapeEngine::geneAnchorStart(double geneSpan) const {
	double len = (double) spliceLength();
	if (len <= 1.0)
		return 0.0;
	double base = clamp01(slide) * std::max(0.0, len - geneSpan);
	return std::fmod(base + (double) geneShift * geneSpan, len);
}

double TapeEngine::wildAnchor(double geneSpan) {
	double anchor = geneAnchorStart(geneSpan);
	double len = (double) spliceLength();
	if (wild.now <= 0.f || len <= 1.0)
		return anchor;
	return std::fmod(anchor + (double) (wild.now * fold.next(WILD_MEMORY_GAIN * heard)) * len, len);
}

float TapeEngine::rand01() {
	rngState = rngState * 1664525u + 1013904223u;
	return (float) (rngState >> 8) / 16777216.f;
}

void TapeEngine::bumpGeneration() {
	if (state)
		state->generation.fetch_add(1, std::memory_order_relaxed);
}

void TapeEngine::markerEditBegin() {
	if (state)
		state->seq.fetch_add(1, std::memory_order_acq_rel);
}

void TapeEngine::markerEditEnd() {
	if (state) {
		state->seq.fetch_add(1, std::memory_order_acq_rel);
		bumpGeneration();
	}
}

void TapeEngine::fireEosg() {
	if (eosgTimer > 0.f && eosgGap <= 0.f)
		eosgGap = 0.001f; // force a short low so every gene end gives an edge
	eosgTimer = EOSG_SECONDS;
}

TapeEngine::Voice* TapeEngine::allocVoice() {
	for (auto& v : voices)
		if (!v.active)
			return &v;
	// Steal the voice closest to finishing.
	Voice* best = nullptr;
	double bestRemain = 1e30;
	for (auto& v : voices) {
		double remain = v.duration - v.age;
		if (remain < bestRemain) {
			bestRemain = remain;
			best = &v;
		}
	}
	return best;
}

TapeEngine::Voice* TapeEngine::spawnTail(double pos, double inc, int splice) {
	if (!state || state->reel.lengthFrames <= 0)
		return nullptr;
	Voice* v = allocVoice();
	if (!v)
		return nullptr;
	*v = Voice();
	v->active = true;
	v->tail = true;
	v->pos = pos;
	v->inc = inc;
	v->fade = std::max(0.001, (double) fadeSeconds);
	v->duration = v->fade;
	v->spliceIndex = splice;
	return v;
}

void TapeEngine::adoptPending(bool fade) {
	if (!state)
		return;
	pendingSplice = state->splices.clampIndex(pendingSplice);
	if (pendingSplice == currentSplice)
		return;
	if (fade && playing && continuousPrev)
		fadeOutPlayhead(VariSpeedMap::knobToSpeed(vari, opt.vsop));
	currentSplice = pendingSplice;
	state->splices.selected = currentSplice;
	geneShift = 0;
	sourcePos = spliceStart() + clamp01(slide) * spliceLength();
	lastSlideStart = sourcePos;
	contFadeAge = 0.0;
	launchTimer = 0.0;
	fireEosg();
}

void TapeEngine::retrigger() {
	if (continuousPrev && playing) // a stopped playhead is silent already
		fadeOutPlayhead(VariSpeedMap::knobToSpeed(vari, opt.vsop));
	playing = true;
	stopPending = false;
	outFadeTarget = 1.f;
	geneShift = 0;
	sourcePos = spliceStart() + clamp01(slide) * spliceLength();
	lastSlideStart = sourcePos;
	passLeft = 0.0;
	if (wild.now > 0.f && !recording) {
		double len = std::max(1.0, (double) spliceLength());
		double offset = (double) (wild.now * fold.next(WILD_MEMORY_GAIN * heard)) * len;
		sourcePos = spliceStart() + std::fmod(sourcePos - spliceStart() + offset, len);
		passLeft = len;
		passSplice = currentSplice;
	}
	contFadeAge = 0.0;
	launchTimer = 0.0;
	stretchElapsed = 0.0;
}

// ---------------------------------------------------------------- genes

void TapeEngine::launchGene(double geneSpan, float speed, const MorphState& ms) {
	int s = spliceStart();
	double len = (double) spliceLength();
	if (len <= 0.0)
		return;
	Voice* v = allocVoice();
	if (!v)
		return;
	double duration = std::max(0.002, (double) geneSeconds());
	double F = std::min((double) fadeSeconds, 0.5 * duration);
	int k = (int) (instanceCounter++ & 3u);
	float ratio = 1.f;
	if (k > 0 && rand01() < ms.pitchProb)
		ratio = opt.mcr[k - 1];
	if (ratio == 0.f)
		ratio = 1.f;
	double span = geneSpan * std::fabs(ratio);
	double anchor = wildAnchor(geneSpan);
	bool reverse = speed * ratio < 0.f;
	double pos = s + anchor + (reverse ? span : 0.0);
	while (pos >= s + len)
		pos -= len;
	float pan = (rand01() * 2.f - 1.f) * ms.panWidth;

	*v = Voice();
	v->active = true;
	v->pos = pos;
	v->inc = speed * ratio * reelRatio;
	v->duration = duration;
	v->fade = std::max(0.0005, F);
	v->gl = pan <= 0.f ? 1.f : 1.f - pan;
	v->gr = pan >= 0.f ? 1.f : 1.f + pan;
	v->gain = 1.f / std::sqrt(std::max(1.f, ms.density));
	v->ratio = ratio;
	v->spliceIndex = currentSplice;
	v->hann = opt.gnsm == 1;

	leadPos = pos;
	leadAge = 0.0;
	leadDur = duration;

	float N = ms.density;
	double spacing;
	if (opt.gnsm == 1)
		spacing = N >= 1.f ? duration / (2.0 * N) : duration / N;
	else
		spacing = N >= 1.f ? (duration - v->fade) / N : duration / N;
	launchTimer += std::max(0.0005, spacing);
	fireEosg();
}

void TapeEngine::launchStretchGrain(float speed, const MorphState& ms, double subSeconds) {
	int s = spliceStart();
	double len = (double) spliceLength();
	if (len <= 0.0)
		return;
	Voice* v = allocVoice();
	if (!v)
		return;
	double span = geneSeconds() * REEL_RATE;
	double progress = clockPeriod > 0.f ? std::min(1.0, stretchElapsed / clockPeriod) : 0.0;
	double pos = s + std::fmod(stretchAnchor + progress * span, len);
	int k = (int) (instanceCounter++ & 3u);
	float ratio = 1.f;
	if (k > 0 && rand01() < ms.pitchProb)
		ratio = opt.mcr[k - 1];
	if (ratio == 0.f)
		ratio = 1.f;
	float pan = (rand01() * 2.f - 1.f) * ms.panWidth;
	float N = std::max(2.f, ms.density);

	*v = Voice();
	v->active = true;
	v->pos = pos;
	v->inc = speed * ratio * reelRatio;
	v->duration = subSeconds;
	v->hann = true;
	v->gl = pan <= 0.f ? 1.f : 1.f - pan;
	v->gr = pan >= 0.f ? 1.f : 1.f + pan;
	v->gain = 2.f / N;
	v->ratio = ratio;
	v->spliceIndex = currentSplice;
	leadPos = pos;
}

// ---------------------------------------------------------------- recording

void TapeEngine::beginRecord(bool newSplice) {
	if (!state)
		return;
	if (state->reel.lengthFrames <= 0)
		newSplice = true;
	bool wasEmpty = state->reel.lengthFrames <= 0;
	recordNew = newSplice;
	recordSplice = currentSplice;
	forceLiveRecord = wasEmpty;
	recStart = spliceStart();
	recEnd = spliceEnd();
	if (newSplice) {
		pendingNewSpliceMarker = state->reel.lengthFrames;
		recordSplice = state->splices.spliceCount();
		recordPos = state->reel.lengthFrames;
	}
	else {
		pendingNewSpliceMarker = -1;
		double p = continuousPrev ? sourcePos : leadPos;
		recordPos = (int) std::max((double) recStart, std::min(p, (double) std::max(recStart, recEnd - 1)));
	}
	recording = true;
	recPhase = 0.0;
	lockedPrevPos = -1.0;
	recordArmedStart = recordArmedStop = recordArmedNew = false;
	state->reel.dirty = true;
}

void TapeEngine::stopRecord() {
	if (!state)
		return;
	recording = false;
	recordArmedStart = recordArmedStop = recordArmedNew = false;
	forceLiveRecord = false;
	pendingNewSpliceMarker = -1;
	state->reel.dirty = true;
	bumpGeneration();
	if (recordNew) {
		currentSplice = state->splices.clampIndex(recordSplice);
		pendingSplice = currentSplice;
		state->splices.selected = currentSplice;
		// Keep Organize from pulling straight back to another splice.
		int count = state->splices.spliceCount();
		if (organizeBase >= 0 && count > 0)
			shiftOffset = ((currentSplice - organizeBase) % count + count) % count;
		geneShift = 0;
		sourcePos = spliceStart() + clamp01(slide) * spliceLength();
		lastSlideStart = sourcePos;
		contFadeAge = 0.0;
		launchTimer = 0.0;
	}
	recordNew = false;
}

void TapeEngine::requestRecord(bool newSplice) {
	if (status.clockConnected) {
		recordArmedStart = true;
		recordArmedNew = newSplice;
	}
	else {
		beginRecord(newSplice);
	}
}

void TapeEngine::toggleRecord() {
	if (recording) {
		if (status.clockConnected) {
			recordArmedStop = true;
			recordArmedStart = false;
		}
		else {
			stopRecord();
		}
	}
	else {
		// rsop = 1 swaps REC (new splice) and REC+SPLICE (current splice).
		requestRecord(opt.rsop == 1);
	}
}

void TapeEngine::writeReelFrame(int pos, float l, float r) {
	float* f = state->reel.frame(pos);
	f[0] = l;
	f[1] = r;
}

void TapeEngine::recordHostSample(float liveL, float liveR, float loopL, float loopR, bool locked, double prevPos, double newPos) {
	// Anti-alias the live input before it is decimated into the 48 kHz reel.
	if (aaActive) {
		liveL = aaL[1].process(aaL[0].process(liveL));
		liveR = aaR[1].process(aaR[0].process(liveR));
	}
	push4(histInL, liveL);
	push4(histInR, liveR);
	push4(histLoopL, loopL);
	push4(histLoopR, loopR);
	if (!recording || !state)
		return;

	bool liveOnly = inputOnlyNow || forceLiveRecord;
	float sosW = liveOnly ? 0.f : sos;

	if (locked && !recordNew) {
		// Phase-locked sound-on-sound: write exactly the frames the playhead
		// crossed, mixing with the reel frame itself, so SOS fully clockwise is
		// a perfectly frozen loop.
		if (prevPos < 0.0)
			return;
		auto writeRange = [&](double a, double b) {
			long k0 = (long) std::floor(a) + 1;
			long k1 = (long) std::floor(b);
			double span = std::max(1e-9, newPos > prevPos ? newPos - prevPos : reelRatio);
			for (long k = k0; k <= k1; ++k) {
				if (k < recStart || k >= recEnd)
					continue;
				float t = (float) std::min(1.0, std::max(0.0, (k - a) / span));
				float li = hermite4(histInL, t), ri = hermite4(histInR, t);
				float* f = state->reel.frame((int) k);
				f[0] = lerp(li, f[0], sosW);
				f[1] = lerp(ri, f[1], sosW);
			}
		};
		if (newPos >= prevPos) {
			writeRange(prevPos, newPos);
		}
		else {
			writeRange(prevPos, (double) recEnd - 1e-9);
			writeRange(wrapLanding - 1e-9, newPos);
		}
		state->reel.dirty = true;
		bumpGeneration();
		return;
	}

	// Sound-on-sound fully clockwise with nothing live mixed in: the splice is
	// fed back at unity and stays frozen.
	if (!recordNew && sosW >= 0.9999f)
		return;

	// Free-running record head at 1x (reel rate), independent of Vari-Speed.
	double prevPhase = recPhase;
	recPhase += reelRatio;
	int n = (int) std::floor(recPhase);
	for (int j = 0; j < n; ++j) {
		float t = (float) std::min(1.0, std::max(0.0, ((double) j + 1.0 - prevPhase) / reelRatio));
		float li = hermite4(histInL, t), ri = hermite4(histInR, t);
		float lo = hermite4(histLoopL, t), ro = hermite4(histLoopR, t);
		float wl = lerp(li, lo, sosW);
		float wr = lerp(ri, ro, sosW);
		if (recordNew) {
			if (state->reel.lengthFrames >= state->reel.capacityFrames) {
				stopRecord();
				reelFullTimer = 2.f;
				return;
			}
			writeReelFrame(state->reel.lengthFrames, wl, wr);
			state->reel.lengthFrames++;
			if (pendingNewSpliceMarker >= 0 && state->reel.lengthFrames > pendingNewSpliceMarker) {
				markerEditBegin();
				if (pendingNewSpliceMarker > 0)
					state->splices.addMarker(pendingNewSpliceMarker, state->reel.lengthFrames, 1);
				markerEditEnd();
				recordSplice = state->splices.spliceCount() - 1;
				pendingNewSpliceMarker = -1;
			}
		}
		else {
			// Time-lag accumulation stays in the splice where recording began.
			if (recEnd <= recStart)
				break;
			if (recordPos < recStart || recordPos >= recEnd)
				recordPos = recStart;
			writeReelFrame(recordPos, wl, wr);
			recordPos++;
			if (recordPos >= recEnd)
				recordPos = recStart;
		}
	}
	recPhase -= n;
	state->reel.dirty = true;
	bumpGeneration();
}

// ---------------------------------------------------------------- markers

void TapeEngine::addMarker() {
	if (!state || state->reel.lengthFrames <= 0)
		return;
	// The marker goes where the listener hears the tape.
	double p = continuousPrev ? sourcePos : (stretchActive ? leadPos : leadPos);
	int pos = (int) std::llround(p);
	int s = spliceStart(), e = spliceEnd();
	markerEditBegin();
	bool added = state->splices.addMarker(pos, state->reel.lengthFrames);
	markerEditEnd();
	if (!added)
		return;
	state->reel.dirty = true;
	int count = state->splices.spliceCount();
	// Playback carries on into the right-hand part of the split (option to keep left).
	if (pos > s && pos < e && !opt.splitStaysLeft && continuousPrev) {
		currentSplice = std::min(count - 1, currentSplice + 1);
		state->splices.selected = currentSplice;
	}
	pendingSplice = currentSplice;
	if (organizeBase >= 0 && count > 0) {
		int base = std::min(count - 1, (int) std::floor(organize * count));
		organizeBase = base;
		shiftOffset = ((currentSplice - base) % count + count) % count;
	}
}

void TapeEngine::deleteNextMarkerNow() {
	if (!state)
		return;
	markerEditBegin();
	state->splices.selected = currentSplice;
	state->splices.deleteNextMarker();
	markerEditEnd();
	state->reel.dirty = true;
	currentSplice = state->splices.clampIndex(currentSplice);
	pendingSplice = currentSplice;
}

void TapeEngine::incrementSplice() {
	if (!state)
		return;
	int count = state->splices.spliceCount();
	if (count <= 1)
		return;
	shiftOffset = (shiftOffset + 1) % count;
	int base = std::max(0, organizeBase);
	pendingSplice = (base + shiftOffset) % count;
}

bool TapeEngine::deletesLocked() const {
	// A clock on Play (two rising edges within 4 s) locks every delete.
	return engineTime - playEdgeTimes[0] < 4.f && engineTime - playEdgeTimes[1] < 4.f;
}

void TapeEngine::requestHeavy(int type) {
	heavyType = type;
	heavySplice = currentSplice;
	heavyRequest++;
}

void TapeEngine::handleButtons(const TapeControls& c) {
	bool shiftHeld = c.shiftButton;
	bool recEdgeDown = c.recButton && !recButtonPrev;
	bool recEdgeUp = !c.recButton && recButtonPrev;
	bool spliceEdgeDown = c.spliceButton && !spliceButtonPrev;
	bool spliceEdgeUp = !c.spliceButton && spliceButtonPrev;
	bool shiftEdgeDown = c.shiftButton && !shiftButtonPrev;
	bool shiftEdgeUp = !c.shiftButton && shiftButtonPrev;
	bool editsBlocked = recording || c.busy || deletesLocked();

	if (recEdgeDown) {
		recHeld = true;
		recButtonUsed = false;
		if (reelMode) {
			if (shiftHeld) {
				reelDeleteRequest++;
				recButtonUsed = true;
				shiftButtonUsed = true;
			}
			else if (spliceHeld) {
				reelModeToggle = true;
				recButtonUsed = true;
				spliceButtonUsed = true;
			}
			else {
				recButtonUsed = true;
			}
		}
		else if (spliceHeld) {
			reelModeToggle = true;
			recButtonUsed = true;
			spliceButtonUsed = true;
		}
		else if (shiftHeld) {
			shiftRecHeld = true;
			shiftRecTimer = 0.f;
			shiftRecAllDone = false;
			recButtonUsed = true;
			shiftButtonUsed = true;
		}
		else if (recording) {
			// Record stop is the one action that happens on press rather than release.
			toggleRecord();
			recButtonUsed = true;
		}
	}
	if (shiftEdgeDown) {
		if (recHeld) {
			// Hold REC, press SHIFT: step the input gain.
			inputGainCycleRequest++;
			recButtonUsed = true;
			shiftButtonUsed = true;
		}
	}
	if (spliceEdgeDown) {
		spliceHeld = true;
		spliceButtonUsed = false;
		if (reelMode) {
			if (recHeld) {
				reelModeToggle = true;
				recButtonUsed = true;
			}
			spliceButtonUsed = true;
		}
		else if (recHeld) {
			recButtonUsed = true;
			spliceButtonUsed = true;
			if (!c.busy)
				requestRecord(opt.rsop != 1);
		}
		else if (shiftHeld) {
			shiftSpliceHeld = true;
			shiftSpliceTimer = 0.f;
			shiftSpliceAllDone = false;
			spliceButtonUsed = true;
			shiftButtonUsed = true;
		}
	}
	if (recEdgeUp) {
		recHeld = false;
		if (shiftRecHeld) {
			if (!shiftRecAllDone && state && !editsBlocked)
				requestHeavy(HEAVY_DELETE_SPLICE_AUDIO);
			shiftRecHeld = false;
			shiftRecTimer = 0.f;
		}
		else if (!recButtonUsed && !reelMode && !c.busy) {
			toggleRecord();
		}
		recButtonUsed = false;
	}
	if (spliceEdgeUp) {
		spliceHeld = false;
		if (shiftSpliceHeld) {
			if (!shiftSpliceAllDone && state && !editsBlocked)
				deleteNextMarkerNow();
			shiftSpliceHeld = false;
			shiftSpliceTimer = 0.f;
		}
		else if (!spliceButtonUsed && !reelMode && !c.busy) {
			addMarker();
		}
		spliceButtonUsed = false;
	}
	if (shiftEdgeUp) {
		if (!shiftButtonUsed && !recButtonUsed && !spliceButtonUsed && !reelMode)
			incrementSplice();
		shiftButtonUsed = false;
	}

	recButtonPrev = c.recButton;
	spliceButtonPrev = c.spliceButton;
	shiftButtonPrev = c.shiftButton;
}

void TapeEngine::handleGates(const TapeControls& c) {
	// Gate inputs behave like remote button presses.
	bool recRise = c.recGate && !recGatePrev;
	bool spliceRise = c.spliceGate && !spliceGatePrev;
	bool shiftRise = c.shiftGate && !shiftGatePrev;
	bool editsBlocked = recording || c.busy || deletesLocked();

	if (recRise && !reelMode && !c.busy)
		toggleRecord();
	if (spliceRise && !reelMode && !c.busy) {
		if (c.shiftButton) {
			if (!editsBlocked)
				deleteNextMarkerNow();
		}
		else {
			addMarker();
		}
	}
	if (shiftRise && !reelMode)
		incrementSplice();

	recGatePrev = c.recGate;
	spliceGatePrev = c.spliceGate;
	shiftGatePrev = c.shiftGate;
}

void TapeEngine::enterReelMode() {
	if (recording)
		stopRecord();
	stretchActive = false;
	reelMode = true;
	int slots = std::max(1, reelBankCount + 1);
	reelSelect = std::max(0, std::min(slots - 1, activeReelSlot));
}

void TapeEngine::exitReelMode() {
	reelMode = false;
}

// ---------------------------------------------------------------- continuous

void TapeEngine::renderContinuous(float speed, float& l, float& r) {
	l = r = 0.f;
	int s = spliceStart();
	int e = spliceEnd();
	if (e <= s || std::fabs(speed) < 1e-6f)
		return;
	int length = state->reel.lengthFrames;
	double F = std::max(2.0, std::min((double) fadeSeconds * REEL_RATE, 0.5 * (e - s)));
	double pos = sourcePos;

	bool changing = opt.omod == 0 && pendingSplice != currentSplice;
	int ns = changing ? state->splices.spliceStart(pendingSplice, length) : s;
	int ne = changing ? state->splices.spliceEnd(pendingSplice, length) : e;

	float al, ar;
	pos += pmFrames;
	state->reel.readFrameCubic(pos, al, ar);
	if (speed > 0.f && pos > e - F) {
		double rem = e - pos;
		double pre = (ns >= F) ? ns - rem : ns + F - rem; // pre-roll into the next loop start
		float w = (float) clamp01(1.f - (float) (rem / F));
		float bl, br;
		state->reel.readFrameCubic(pre, bl, br);
		float ga = std::cos(0.5f * PI_F * w), gb = std::sin(0.5f * PI_F * w);
		l = al * ga + bl * gb;
		r = ar * ga + br * gb;
	}
	else if (speed < 0.f && pos < s + F) {
		double rem = pos - s;
		double pre = (ne + F <= length) ? ne + rem : ne - F + rem;
		float w = (float) clamp01(1.f - (float) (rem / F));
		float bl, br;
		state->reel.readFrameCubic(pre, bl, br);
		float ga = std::cos(0.5f * PI_F * w), gb = std::sin(0.5f * PI_F * w);
		l = al * ga + bl * gb;
		r = ar * ga + br * gb;
	}
	else {
		l = al;
		r = ar;
	}
}

void TapeEngine::fadeOutPlayhead(float speed) {
	// Fade out exactly what is sounding. Close to the join that is two things:
	// the end of this pass and the pre-roll of the next (see renderContinuous).
	const double inc = speed * reelRatio;
	const double s = spliceStart(), e = spliceEnd();
	const double F = std::max(2.0, std::min((double) fadeSeconds * REEL_RATE, 0.5 * (e - s)));
	const double rem = std::max(0.0, speed >= 0.f ? e - sourcePos : sourcePos - s);
	// The playhead may itself still be fading in.
	const float level = contFadeAge < fadeSeconds ? std::sin(0.5f * PI_F * (float) (contFadeAge / std::max(1e-4f, fadeSeconds))) : 1.f;
	Voice* end = spawnTail(sourcePos, inc, currentSplice);
	if (end)
		end->gain = level;
	if (end && rem < F && std::fabs(inc) > 1e-9) {
		const float w = (float) (1.0 - rem / F);
		end->gain = level * std::cos(0.5f * PI_F * w);
		// It must be gone before it reaches the edge.
		end->fade = end->duration = std::max(1e-4, std::min(end->fade, rem / (std::fabs(inc) * sampleRate)));
		const double pre = speed >= 0.f ? (s >= F ? s - rem : s + F - rem)
		                                : (e + F <= state->reel.lengthFrames ? e + rem : e - F + rem);
		Voice* next = spawnTail(pre, inc, currentSplice);
		if (next) {
			next->gain = level * std::sin(0.5f * PI_F * w);
			next->loose = true;
		}
	}
}

void TapeEngine::moveContinuous(double pos, float speed) {
	fadeOutPlayhead(speed);
	sourcePos = pos;
	contFadeAge = 0.0;
}

void TapeEngine::wildPass(bool wrapped, float speed) {
	// The whole splice is looping (genes make their own jumps). A pass may start
	// late; it then runs on through the join and still lasts exactly as long as
	// a plain one, so a loop never loses its place against the rest of the patch.
	const bool forward = speed >= 0.f;
	const double s = spliceStart(), e = spliceEnd();
	const double len = e - s;
	if (len <= 1.0)
		return;
	// Where a plain pass starts (see advanceContinuous) and how long it lasts.
	const double F = std::max(2.0, std::min((double) fadeSeconds * REEL_RATE, 0.5 * len));
	const double start = forward ? (s >= F ? s : s + F) : (e + F <= state->reel.lengthFrames ? e : e - F);
	const double passLength = forward ? e - start : start - s;
	double pos = sourcePos;
	bool move = false;
	if (passLeft > 0.0) {
		if (recording || passSplice != currentSplice) {
			passLeft = 0.0; // an overdub needs its loop to stay put
			return;
		}
		passLeft -= std::fabs(speed) * reelRatio;
		if (passLeft > 0.0)
			return;
		pos = forward ? start - passLeft : start + passLeft;
		passLeft = 0.0;
		move = wrapped = true;
		fireEosg();
	}
	if (wrapped && playing && !recording && wild.now > 0.f) {
		float x = fold.next(WILD_MEMORY_GAIN * heard);
		if (x < wild.now) {
			double offset = (double) (wild.now * WildFold::frac(11.3f * x)) * len;
			passLeft = passLength - std::fabs(pos - start);
			passSplice = currentSplice;
			pos = s + std::fmod(pos - s + (forward ? offset : len - offset), len);
			move = true;
		}
	}
	if (move)
		moveContinuous(pos, speed);
}

bool TapeEngine::advanceContinuous(float speed, bool playHigh) {
	(void) playHigh;
	int s = spliceStart();
	int e = spliceEnd();
	if (e <= s)
		return false;
	bool newPass = false;
	double F = std::max(2.0, std::min((double) fadeSeconds * REEL_RATE, 0.5 * (e - s)));
	int length = state->reel.lengthFrames;
	double next = sourcePos + speed * reelRatio;
	if (next >= e) {
		double over = next - e;
		bool stop = stopPending;
		if (opt.omod == 0 && pendingSplice != currentSplice) {
			pendingSplice = state->splices.clampIndex(pendingSplice);
			currentSplice = pendingSplice;
			state->splices.selected = currentSplice;
		}
		int s2 = spliceStart();
		int e2 = spliceEnd();
		double len2 = std::max(1, e2 - s2);
		double F2 = std::max(2.0, std::min((double) fadeSeconds * REEL_RATE, 0.5 * len2));
		(void) F;
		wrapLanding = (s2 >= F2 ? s2 : s2 + F2);
		next = wrapLanding + std::fmod(over, len2);
		newPass = true;
		if (passLeft <= 0.0 || stop)
			fireEosg();
		if (stop) {
			Voice* tail = spawnTail(next, speed * reelRatio, currentSplice);
			if (tail)
				tail->wait = true; // the playhead has already sounded on this sample
			playing = false;
			stopPending = false;
		}
	}
	else if (next < s) {
		double under = s - next;
		bool stop = stopPending;
		if (opt.omod == 0 && pendingSplice != currentSplice) {
			pendingSplice = state->splices.clampIndex(pendingSplice);
			currentSplice = pendingSplice;
			state->splices.selected = currentSplice;
		}
		int s2 = spliceStart();
		int e2 = spliceEnd();
		double len2 = std::max(1, e2 - s2);
		double F2 = std::max(2.0, std::min((double) fadeSeconds * REEL_RATE, 0.5 * len2));
		wrapLanding = ((e2 + F2 <= length) ? e2 : e2 - F2);
		next = wrapLanding - std::fmod(under, len2);
		if (next < s2)
			next = s2;
		newPass = true;
		if (passLeft <= 0.0 || stop)
			fireEosg();
		if (stop) {
			Voice* tail = spawnTail(next, speed * reelRatio, currentSplice);
			if (tail)
				tail->wait = true; // the playhead has already sounded on this sample
			playing = false;
			stopPending = false;
		}
	}
	sourcePos = next;
	return newPass;
}

// ---------------------------------------------------------------- process

void TapeEngine::process(TapeControls& c, const TapeIO& in, TapeIO& out, float sampleTime) {
	out.audioL = 0.f;
	out.audioR = 0.f;
	status.clockConnected = c.clockConnected;
	status.inputOnly = c.inputOnly || opt.inop == 1;
	reelBankCount = c.reelBankCount;
	activeReelSlot = c.activeReelSlot;
	inputOnlyNow = c.inputOnly || opt.inop == 1;

	float hostRate = sampleTime > 0.f ? 1.f / sampleTime : 48000.f;
	if (std::fabs(hostRate - sampleRate) > 0.5f)
		setHostRate(hostRate);
	engineTime += sampleTime;

	if (!state) {
		out.audioL = in.audioL;
		out.audioR = in.audioR;
		return;
	}

	float smooth = std::min(1.f, sampleTime / 0.012f);
	wild.process(c.wild, sampleTime);

	// CV ranges: SOS 0-8 V, Gene/Slide 0-8 V, Morph/Organize 0-5 V, Vari +-4 V full span.
	float sosTarget = c.sosCvConnected ? clamp01(c.sos * clamp01(c.sosCv / 8.f)) : clamp01(c.sos);
	float geneTarget = clamp01(c.gene + (c.geneCv / 8.f) * c.geneAtten);
	float variCvTerm = c.variCv * c.variAtten;
	float variTarget = opt.vsop == 0 ? clamp01(c.variSpeed + variCvTerm / 8.f) : clamp01(c.variSpeed);
	float morphTarget = clamp01(c.morph + c.morphCv / 5.f);
	float slideTarget = clamp01(c.slide + (c.slideCv / 8.f) * c.slideAtten);
	// pmin: the right input phase-modulates every read position (+-10 ms per 5 V).
	pmFrames = opt.pmin == 1 ? (double) std::max(-10.f, std::min(10.f, c.positionCv)) / 5.0 * 0.01 * REEL_RATE : 0.0;
	float orgTarget = clamp01(c.organize + c.organizeCv / 5.f);

	sos += (sosTarget - sos) * smooth;
	gene += (geneTarget - gene) * smooth;
	vari += (variTarget - vari) * smooth;
	morph += (morphTarget - morph) * smooth;
	slide += (slideTarget - slide) * smooth;
	organize += (orgTarget - organize) * smooth;

	handleButtons(c);
	handleGates(c);

	if (reelModeToggle) {
		if (reelMode)
			exitReelMode();
		else {
			enterReelMode();
			lastReelOrganize = orgTarget;
		}
		reelModeToggle = false;
	}

	int count = state->splices.spliceCount();
	if (reelMode) {
		int slots = std::max(1, reelBankCount + 1);
		reelSelect = std::max(0, std::min(slots - 1, reelSelect));
		if (std::fabs(orgTarget - lastReelOrganize) > 0.0005f) {
			lastReelOrganize = orgTarget;
			reelSelect = std::max(0, std::min(slots - 1, (int) std::floor(organize * slots)));
		}
	}
	else {
		// Organize: splices spread evenly over the knob; Shift adds an offset
		// that is cleared only when Organize lands on a different splice.
		int base = count > 1 ? std::min(count - 1, (int) std::floor(organize * count)) : 0;
		if (base != organizeBase) {
			organizeBase = base;
			shiftOffset = 0;
		}
		pendingSplice = (base + shiftOffset) % std::max(1, count);
		if (opt.omod == 1 && pendingSplice != currentSplice && !recording)
			adoptPending(true);
	}

	// Three-second holds.
	bool editsBlocked = recording || c.busy || deletesLocked();
	if (shiftSpliceHeld && c.spliceButton && c.shiftButton) {
		shiftSpliceTimer += sampleTime;
		if (shiftSpliceTimer >= 3.f && !shiftSpliceAllDone && !editsBlocked) {
			shiftSpliceAllDone = true;
			markerEditBegin();
			state->splices.deleteAllMarkers();
			markerEditEnd();
			state->reel.dirty = true;
			currentSplice = pendingSplice = 0;
			organizeBase = -1;
			sourcePos = spliceStart() + clamp01(slide) * spliceLength();
			launchTimer = 0.0;
		}
	}
	if (shiftRecHeld && c.recButton && c.shiftButton) {
		shiftRecTimer += sampleTime;
		if (shiftRecTimer >= 3.f && !shiftRecAllDone && !editsBlocked) {
			shiftRecAllDone = true;
			requestHeavy(HEAVY_CLEAR_REEL);
		}
	}

	// Clock.
	clockTimer += sampleTime;
	if (!c.clockConnected) {
		clockSeen = false;
		clockTimer = 0.f;
		clockPeriodValid = false;
	}
	bool clockRise = c.clockConnected && c.clockGate && !clockPrev;
	clockPrev = c.clockGate;
	if (clockRise) {
		if (clockSeen) {
			clockPeriod = clockTimer;
			clockPeriodValid = clockPeriod >= 1.f / 18.f && clockPeriod <= 3.5f;
		}
		clockSeen = true;
		clockTimer = 0.f;
		if (recordArmedStop) {
			recordArmedStop = false;
			stopRecord();
		}
		else if (recordArmedStart) {
			bool newSplice = recordArmedNew;
			recordArmedStart = recordArmedNew = false;
			if (!c.busy)
				beginRecord(newSplice);
		}
	}

	// Play: a level. Rising edge restarts at the Slide point.
	bool playHigh = !c.playConnected || c.playGate;
	bool playRise = c.playConnected && playHigh && !playPrev;
	playPrev = playHigh;
	if (playRise) {
		playEdgeTimes[1] = playEdgeTimes[0];
		playEdgeTimes[0] = engineTime;
	}
	if (!c.playConnected) {
		playing = true;
		stopPending = false;
		outFadeTarget = 1.f;
	}
	else {
		switch (opt.pmod) {
			default:
			case 0:
				if (playRise)
					retrigger();
				if (playHigh) {
					stopPending = false;
					if (!playing)
						playing = true;
				}
				else if (playing) {
					stopPending = true; // stop at the end of the gene or splice
				}
				outFadeTarget = 1.f;
				break;
			case 1:
				if (playRise)
					retrigger();
				outFadeTarget = playHigh ? 1.f : 0.f;
				if (playHigh)
					playing = true;
				break;
			case 2:
				if (playRise) {
					adoptPending(true);
					retrigger();
				}
				playing = true;
				outFadeTarget = 1.f;
				break;
		}
	}
	{
		float step = sampleTime / 0.003f;
		outFade += std::max(-step, std::min(step, outFadeTarget - outFade));
		if (opt.pmod == 1 && outFade <= 0.f && outFadeTarget <= 0.f)
			playing = false;
	}

	int s = spliceStart();
	int e = spliceEnd();
	int len = std::max(0, e - s);
	float spliceFrames = (float) len;
	float gs = geneSeconds();
	float speed = VariSpeedMap::knobToSpeed(vari, opt.vsop);
	if (opt.vsop != 0)
		speed *= std::exp2(variCvTerm);
	double geneFramesSrc = std::min((double) spliceFrames, (double) gs * REEL_RATE);
	bool fullGene = geneFramesSrc >= spliceFrames * 0.995;
	MorphState ms = MorphMap::evaluate(morph, gs);
	bool continuous = fullGene && std::fabs(ms.density - 1.f) < 0.01f && opt.gnsm == 0;
	bool clockMode = c.clockConnected && !fullGene;
	bool stretchWanted = opt.ckop == 2 || (opt.ckop == 0 && ms.timeStretch);
	bool stretchMode = clockMode && stretchWanted && clockSeen && clockPeriodValid && !reelMode;

	float loopL = 0.f, loopR = 0.f;
	status.activeVoices = 0;
	status.timeStretch = false;
	status.stretchFactor = 1.f;
	double prevContPos = sourcePos;
	bool locked = false;

	if (state->reel.lengthFrames <= 0 || len <= 0) {
		// Empty reel: the live signal passes through.
		for (auto& v : voices)
			v.active = false;
		stretchActive = false;
	}
	else {
		// Continuous (whole splice, seamless): one playhead with a seam pre-roll.
		if (continuous) {
			if (!continuousPrev) {
				sourcePos = s + clamp01(slide) * len;
				lastSlideStart = sourcePos;
				contFadeAge = 0.0;
				passLeft = 0.0;
				passWrapped = false;
			}
			double slideStart = s + clamp01(slide) * len;
			if (lastSlideStart >= 0.0 && std::fabs(slideStart - lastSlideStart) > 0.5) {
				sourcePos += slideStart - lastSlideStart;
				while (sourcePos >= e)
					sourcePos -= len;
				while (sourcePos < s)
					sourcePos += len;
			}
			lastSlideStart = slideStart;
			if (playing) {
				wildPass(passWrapped, speed);
				float cl, cr;
				renderContinuous(speed, cl, cr);
				float g = 1.f;
				if (contFadeAge < fadeSeconds)
					g = std::sin(0.5f * PI_F * (float) (contFadeAge / std::max(1e-4f, fadeSeconds)));
				contFadeAge += sampleTime;
				loopL += cl * g;
				loopR += cr * g;
				prevContPos = sourcePos;
				passWrapped = advanceContinuous(speed, playHigh) && playing;
				locked = recording && !recordNew && currentSplice == recordSplice && std::fabs(speed - 1.f) < 1e-4f &&
				         c.busy == false;
			}
			stretchActive = false;
		}
		else if (continuousPrev && playing) {
			// Leaving continuous mode: fade the playhead out.
			fadeOutPlayhead(speed);
		}

		if (!continuous) {
			if (stretchMode) {
				if (!stretchActive) {
					stretchActive = true;
					stretchAnchor = geneAnchorStart((double) gs * REEL_RATE);
					stretchElapsed = 0.0;
					stretchHop = 0.0;
				}
				if (clockRise) {
					geneShift++;
					double span = (double) gs * REEL_RATE;
					double base = clamp01(slide) * std::max(0.0, (double) len - span);
					if (base + geneShift * span >= len) {
						geneShift = 0;
						if (opt.omod == 0)
							adoptPending(false);
					}
					stretchAnchor = wildAnchor((double) spliceLength() > 0 ? gs * REEL_RATE : 0.0);
					stretchElapsed = 0.0;
					fireEosg();
				}
				stretchElapsed += sampleTime;
				double subSeconds = std::max(0.01, std::min(0.08, 0.25 * (double) gs));
				stretchHop -= sampleTime;
				if (playing && !stopPending && stretchHop <= 0.0 && std::fabs(speed) > 1e-4f) {
					launchStretchGrain(speed, ms, subSeconds);
					stretchHop += subSeconds / std::max(2.f, ms.density);
				}
				stretchFactor = clockPeriod / std::max(0.001f, gs);
				status.timeStretch = true;
				status.stretchFactor = stretchFactor;
			}
			else {
				stretchActive = false;
				double geneSpan = (double) gs * std::fabs(speed) * REEL_RATE;
				if (clockMode && clockRise && playing) {
					// Clocked gene-shift: step the anchor by one gene, launch now,
					// and keep free-running repeats between clocks.
					geneShift++;
					double base = clamp01(slide) * std::max(0.0, (double) len - geneSpan);
					if (geneSpan <= 0.0 || base + geneShift * geneSpan >= len) {
						geneShift = 0;
						if (opt.omod == 0 && pendingSplice != currentSplice)
							adoptPending(false);
						else
							fireEosg();
					}
					launchTimer = 0.0;
				}
				// Gene-Size made shorter: don't wait for a long gene to finish.
				{
					double durNow = std::max(0.002, (double) gs);
					double spacingNow = ms.density >= 1.f ? durNow / ms.density : durNow / ms.density;
					if (launchTimer > spacingNow)
						launchTimer = spacingNow;
					for (auto& v : voices) {
						if (v.active && !v.tail && v.duration - v.age > durNow + v.fade) {
							v.duration = v.age + v.fade;
							launchTimer = 0.0; // the next gene crossfades with the cut one
						}
					}
				}
				if (playing && !stopPending) {
					launchTimer -= sampleTime;
					if (launchTimer <= 0.0 && std::fabs(speed) > 1e-4f) {
						if (opt.omod == 0 && pendingSplice != currentSplice && !recording) {
							adoptPending(false);
							geneSpan = (double) geneSeconds() * std::fabs(speed) * REEL_RATE;
						}
						if (launchTimer < -1.0)
							launchTimer = 0.0;
						launchGene(geneSpan, speed, ms);
					}
				}
			}
		}

		// Voices.
		int active = 0;
		for (auto& v : voices) {
			if (!v.active)
				continue;
			if (v.wait) {
				v.wait = false;
				continue;
			}
			v.inc = v.tail ? v.inc : speed * v.ratio * reelRatio;
			double w;
			if (v.tail) {
				w = std::cos(0.5 * PI_D * std::min(1.0, v.age / v.fade));
			}
			else if (v.hann) {
				w = 0.5 - 0.5 * std::cos(2.0 * PI_D * std::min(1.0, v.age / std::max(1e-4, v.duration)));
			}
			else {
				w = 1.0;
				if (v.age < v.fade)
					w = std::sin(0.5 * PI_D * v.age / v.fade);
				double remain = v.duration - v.age;
				if (remain < v.fade)
					w = std::min(w, std::sin(0.5 * PI_D * std::max(0.0, remain) / v.fade));
			}
			float pl = 0.f, pr = 0.f;
			state->reel.readFrameCubic(v.pos + pmFrames, pl, pr);
			float g = (float) w * v.gain;
			loopL += pl * g * v.gl;
			loopR += pr * g * v.gr;
			if (!v.tail)
				active++;

			v.age += sampleTime;
			if (v.age >= v.duration) {
				v.active = false;
				continue;
			}
			v.pos += v.inc;
			int vs = state->splices.spliceStart(v.spliceIndex, state->reel.lengthFrames);
			int ve = state->splices.spliceEnd(v.spliceIndex, state->reel.lengthFrames);
			double vlen = (double) std::max(0, ve - vs);
			if (vlen > 0.0 && !v.loose) {
				while (v.pos < (double) vs)
					v.pos += vlen;
				while (v.pos >= (double) ve)
					v.pos -= vlen;
			}
		}
		status.activeVoices = active;
		if (!continuous) {
			leadAge += sampleTime;
			if (stopPending && active == 0) {
				playing = false;
				stopPending = false;
			}
		}
	}
	continuousPrev = continuous && state->reel.lengthFrames > 0;
	heard += (loopL - heard) * std::min(1.f, sampleTime / WILD_MEMORY_SECONDS);

	loopL *= outFade;
	loopR *= outFade;
	loopL = std::max(-2.f, std::min(2.f, loopL));
	loopR = std::max(-2.f, std::min(2.f, loopR));

	// Input: gain, AC coupling.
	float gain = std::pow(10.f, c.inputGainDb / 20.f);
	float rawL = in.audioL * gain, rawR = in.audioR * gain;
	float liveL = rawL - dcInXL + dcR * dcInL;
	dcInXL = rawL;
	dcInL = liveL;
	float liveR = rawR - dcInXR + dcR * dcInR;
	dcInXR = rawR;
	dcInR = liveR;

	float mixL, mixR;
	if (state->reel.lengthFrames <= 0) {
		mixL = liveL;
		mixR = liveR;
	}
	else {
		mixL = lerp(liveL, loopL, sos);
		mixR = lerp(liveR, loopR, sos);
	}

	recordHostSample(liveL, liveR, loopL, loopR, locked, prevContPos, sourcePos);
	if (reelFullTimer > 0.f)
		reelFullTimer = std::max(0.f, reelFullTimer - sampleTime);

	// Output AC coupling.
	float oL = mixL - dcOutXL + dcR * dcOutL;
	dcOutXL = mixL;
	dcOutL = oL;
	float oR = mixR - dcOutXR + dcR * dcOutR;
	dcOutXR = mixR;
	dcOutR = oR;
	out.audioL = std::max(-2.f, std::min(2.f, oL));
	out.audioR = std::max(-2.f, std::min(2.f, oR));

	// CV out: average energy of the outputs (0..8 V, ~7.5 V for a 10 Vpp sine).
	float e2 = 0.5f * (out.audioL * out.audioL + out.audioR * out.audioR);
	energy += (e2 - energy) * std::min(1.f, sampleTime / 0.02f);
	float rms = std::sqrt(std::max(0.f, energy));
	float ramp = 0.f;
	if (continuousPrev && len > 0)
		ramp = (float) clamp01((float) ((sourcePos - s) / len));
	else if (leadDur > 0.0)
		ramp = (float) clamp01((float) (leadAge / leadDur));
	cvOut = opt.cvop == 1 ? 8.f * ramp : std::min(8.f, 10.6f * rms);
	follower.value = cvOut / 8.f;

	// EOSG with a forced low gap on retrigger.
	if (eosgGap > 0.f)
		eosgGap = std::max(0.f, eosgGap - sampleTime);
	else if (eosgTimer > 0.f)
		eosgTimer = std::max(0.f, eosgTimer - sampleTime);

	double displayPos = continuousPrev ? sourcePos : leadPos;
	status.playhead = spliceFrames > 0.f ? clamp01((float) ((displayPos - (double) s) / spliceFrames)) : 0.f;
	double anchor = geneAnchorStart(std::min((double) spliceFrames, (double) gs * std::max(1e-3f, std::fabs(speed)) * REEL_RATE));
	status.geneStart = spliceFrames > 0.f ? clamp01((float) (anchor / spliceFrames)) : 0.f;
	status.geneLength = spliceFrames > 0.f ? clamp01((float) (geneFramesSrc / spliceFrames)) : 1.f;
	status.spliceStart = 0.f;
	status.spliceLength = spliceFrames;
	status.splice = currentSplice;
	status.spliceCount = state->splices.spliceCount();
	status.recording = recording;
	status.playing = playing;
	status.recordArmed = recordArmedStart || recordArmedStop;
	status.speed = speed;
	status.morphDensity = ms.density;
	status.reelMode = reelMode;
	status.reelSelect = reelSelect;
	status.reelBankCount = reelBankCount;
	status.activeReelSlot = activeReelSlot;
	status.reelFull = reelFullTimer > 0.f;
	status.deleteLocked = deletesLocked();
	status.geneRamp = ramp;
	status.inputGainCycleRequest = inputGainCycleRequest;
	status.reelDeleteRequest = reelDeleteRequest;
	status.heavyRequest = heavyRequest;
	status.heavyType = heavyType;
	status.heavySplice = heavySplice;
}

} // namespace tapefield
