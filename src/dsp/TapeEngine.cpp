#include "TapeEngine.hpp"

#include <algorithm>
#include <cmath>

#include "GeneSizeMap.hpp"
#include "MorphMap.hpp"
#include "VariSpeedMap.hpp"

namespace tapefield {
namespace {

float clamp01(float x) {
	return std::max(0.f, std::min(1.f, x));
}

float lerp(float a, float b, float t) {
	return a + (b - a) * t;
}

float equalPowerL(float pan) {
	return std::cos((pan + 1.f) * 0.25f * (float) M_PI);
}

float equalPowerR(float pan) {
	return std::sin((pan + 1.f) * 0.25f * (float) M_PI);
}

} // namespace

void TapeEngine::setState(ReelState* s) {
	state = s;
	currentSplice = 0;
	pendingSplice = 0;
	shiftOffset = 0;
	sourcePos = 0.f;
	lastGeneStart = 0.f;
	lastOrganize = 0.f;
	launchTimer = 0.0;
	playing = true;
	recording = false;
	recordArmedStart = false;
	recordArmedStop = false;
	recordArmedNew = false;
	recordNew = false;
	eosgTimer = 0.f;
	stretchActive = false;
	stretchPos = 0.f;
	stretchFactor = 1.f;
	clockTimer = 0.f;
	clockSeen = false;
	for (auto& v : voices)
		v.active = false;
	if (state) {
		state->splices.selected = 0;
		sourcePos = (float) state->splices.spliceStart(0, state->reel.lengthFrames);
	}
}

void TapeEngine::reset() {
	for (auto& v : voices)
		v.active = false;
	currentSplice = 0;
	pendingSplice = 0;
	shiftOffset = 0;
	sourcePos = 0.f;
	launchTimer = 0.0;
	playing = true;
	recording = false;
	recordArmedStart = false;
	recordArmedStop = false;
	recordArmedNew = false;
	recordNew = false;
	eosgTimer = 0.f;
	stretchActive = false;
	stretchPos = 0.f;
	stretchFactor = 1.f;
	clockTimer = 0.f;
	clockSeen = false;
	reelMode = false;
	reelSelect = 0;
	reelModeToggle = false;
	shiftSpliceHeld = false;
	shiftRecHeld = false;
	shiftSpliceAllDone = false;
	shiftRecAllDone = false;
	shiftSpliceTimer = 0.f;
	shiftRecTimer = 0.f;
	if (state) {
		state->splices.clear();
		state->reel.clear();
	}
}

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
	float len = (float) spliceLength() / sampleRate;
	if (len <= 0.f)
		return 0.f;
	return GeneSizeMap::knobToSeconds(gene, len);
}

float TapeEngine::geneStartFrame(float start, float len, float geneFrames) const {
	if (len <= 1.f)
		return start;
	if (geneFrames >= len - 1.f)
		return start + slide * len;
	float maxStart = std::max(0.f, len - geneFrames);
	return start + slide * maxStart;
}

void TapeEngine::wrapPosition(double& pos) {
	int s = spliceStart();
	int e = spliceEnd();
	if (e <= s) {
		pos = (double) s;
		return;
	}
	double len = (double) (e - s);
	if (pos >= (double) e)
		pos = (double) s + std::fmod(pos - (double) s, len);
	else if (pos < (double) s)
		pos = (double) e - std::fmod((double) s - pos, len);
}

void TapeEngine::wrapSource() {
	wrapPosition(sourcePos);
}

void TapeEngine::adoptPending() {
	if (!state)
		return;
	pendingSplice = state->splices.clampIndex(pendingSplice);
	if (pendingSplice != currentSplice) {
		currentSplice = pendingSplice;
		state->splices.selected = currentSplice;
		int s = spliceStart();
		int e = spliceEnd();
		float len = (float) std::max(0, e - s);
		float gs = geneSeconds();
		float gf = std::min(len, gs * sampleRate);
		sourcePos = geneStartFrame((float) s, len, gf);
		lastGeneStart = sourcePos;
		if (stretchActive)
			stretchPos = sourcePos;
		launchTimer = 0.0;
		eosgTimer = 0.001f;
	}
}

void TapeEngine::advanceSource(float frames) {
	if (!state)
		return;
	int s = spliceStart();
	int e = spliceEnd();
	if (e <= s)
		return;
	sourcePos += frames;
	if (sourcePos >= (float) e) {
		sourcePos = (float) s + std::fmod(sourcePos - (float) s, (float) (e - s));
		eosgTimer = 0.001f;
		adoptPending();
		if (!playPrev)
			playing = false;
	}
	else if (sourcePos < (float) s) {
		float len = (float) (e - s);
		sourcePos = (float) e - std::fmod((float) s - sourcePos, len);
		if (sourcePos >= (float) e)
			sourcePos = (float) s;
		eosgTimer = 0.001f;
		adoptPending();
		if (!playPrev)
			playing = false;
	}
}

void TapeEngine::stopPlayback() {
	playing = false;
	for (auto& v : voices)
		v.active = false;
}

void TapeEngine::retrigger() {
	playing = true;
	int s = spliceStart();
	int e = spliceEnd();
	float len = (float) std::max(0, e - s);
	float gs = geneSeconds();
	float gf = std::min(len, gs * sampleRate);
	sourcePos = geneStartFrame((float) s, len, gf);
	lastGeneStart = sourcePos;
	stretchPos = sourcePos;
	launchTimer = 0.0;
}

void TapeEngine::beginRecord(bool newSplice) {
	if (!state)
		return;
	if (state->reel.lengthFrames <= 0)
		newSplice = true;

	bool wasEmpty = state->reel.lengthFrames <= 0;
	recordNew = newSplice;
	recordSplice = currentSplice;
	forceLiveRecord = wasEmpty;
	if (newSplice) {
		pendingNewSpliceMarker = state->reel.lengthFrames;
		recordSplice = state->splices.spliceCount();
		recordPos = state->reel.lengthFrames;
	}
	else {
		int s = spliceStart();
		int e = spliceEnd();
		recordPos = (int) std::max((double) s, std::min(sourcePos, (double) std::max(s, e - 1)));
	}

	recording = true;
	pendingNewSpliceMarker = newSplice ? pendingNewSpliceMarker : -1;
	recordArmedStart = false;
	recordArmedStop = false;
	recordArmedNew = false;
	state->reel.dirty = true;
}

void TapeEngine::stopRecord() {
	if (!state)
		return;
	recording = false;
	recordArmedStart = false;
	recordArmedStop = false;
	recordArmedNew = false;
	forceLiveRecord = false;
	pendingNewSpliceMarker = -1;
	state->reel.dirty = true;

	if (recordNew) {
		currentSplice = state->splices.clampIndex(recordSplice);
		state->splices.selected = currentSplice;
		int s = spliceStart();
		int e = spliceEnd();
		float len = (float) std::max(0, e - s);
		float gs = geneSeconds();
		float gf = std::min(len, gs * sampleRate);
		sourcePos = geneStartFrame((float) s, len, gf);
		lastGeneStart = sourcePos;
		launchTimer = 0.0;
	}
	for (auto& v : voices)
		v.active = false;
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
		if (status.clockConnected) {
			recordArmedStart = true;
			recordArmedNew = false;
		}
		else {
			beginRecord(false);
		}
	}
}

void TapeEngine::addMarker() {
	if (!state)
		return;
	if (state->reel.lengthFrames <= 0)
		return;
	int pos = (int) std::round(sourcePos);
	state->splices.addMarker(pos, state->reel.lengthFrames);
	state->reel.dirty = true;
}

void TapeEngine::incrementSplice() {
	if (!state)
		return;
	int count = state->splices.spliceCount();
	if (count <= 1)
		return;
	shiftOffset = (shiftOffset + 1) % count;
	pendingSplice = (state->splices.selected + shiftOffset) % count;
}

void TapeEngine::handleButtons(const TapeControls& c, bool shiftHeld) {
	bool recEdgeDown = c.recButton && !recButtonPrev;
	bool recEdgeUp = !c.recButton && recButtonPrev;
	bool spliceEdgeDown = c.spliceButton && !spliceButtonPrev;
	bool spliceEdgeUp = !c.spliceButton && spliceButtonPrev;
	bool shiftEdgeDown = c.shiftButton && !shiftButtonPrev;
	bool shiftEdgeUp = !c.shiftButton && shiftButtonPrev;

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
			// Hold REC, press SHIFT: mg204-style input gain step.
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
				spliceButtonUsed = true;
			}
			else {
				spliceButtonUsed = true;
			}
		}
		else if (recHeld) {
			recButtonUsed = true;
			spliceButtonUsed = true;
			if (status.clockConnected) {
				recordArmedStart = true;
				recordArmedNew = true;
			}
			else {
				beginRecord(true);
			}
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
			if (!shiftRecAllDone && state) {
				state->splices.selected = currentSplice;
				state->splices.deleteSpliceAudio(state->reel);
				currentSplice = state->splices.clampIndex(currentSplice);
				pendingSplice = currentSplice;
				sourcePos = (float) spliceStart();
				lastGeneStart = sourcePos;
				stretchPos = sourcePos;
				launchTimer = 0.0;
			}
			shiftRecHeld = false;
			shiftRecTimer = 0.f;
		}
		else if (!recButtonUsed) {
			toggleRecord();
		}
		recButtonUsed = false;
	}
	if (spliceEdgeUp) {
		spliceHeld = false;
		if (shiftSpliceHeld) {
			if (!shiftSpliceAllDone && state) {
				state->splices.selected = currentSplice;
				state->splices.deleteNextMarker();
				state->reel.dirty = true;
				currentSplice = state->splices.clampIndex(currentSplice);
				pendingSplice = currentSplice;
				sourcePos = (float) spliceStart();
				lastGeneStart = sourcePos;
				stretchPos = sourcePos;
				launchTimer = 0.0;
			}
			shiftSpliceHeld = false;
			shiftSpliceTimer = 0.f;
		}
		else if (!spliceButtonUsed) {
			addMarker();
		}
		spliceButtonUsed = false;
	}
	if (shiftEdgeUp) {
		if (!shiftButtonUsed && !recButtonUsed && !spliceButtonUsed)
			incrementSplice();
		shiftButtonUsed = false;
	}

	recButtonPrev = c.recButton;
	spliceButtonPrev = c.spliceButton;
	shiftButtonPrev = c.shiftButton;
}

void TapeEngine::handleGates(const TapeControls& c, bool shiftHeld) {
	bool recRise = c.recGate && !recGatePrev;
	bool spliceRise = c.spliceGate && !spliceGatePrev;
	bool shiftRise = c.shiftGate && !shiftGatePrev;

	if (recRise && !reelMode)
		toggleRecord();
	if (spliceRise && !reelMode) {
		if (shiftHeld) {
			if (state) {
				state->splices.selected = currentSplice;
				state->splices.deleteNextMarker();
				state->reel.dirty = true;
			}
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

void TapeEngine::launchGrain(float geneFrames, float speed, int voiceHint, bool clockLaunch, bool force) {
	(void) voiceHint;
	if (!state)
		return;
	float spliceFrames = (float) spliceLength();
	if (spliceFrames <= 0.f)
		return;
	float len = geneFrames;
	if (len <= 0.f)
		len = spliceFrames;

	MorphState ms = MorphMap::evaluate(morph, geneSeconds());
	float density = std::max(1.f, ms.density);

	Voice* v = nullptr;
	for (auto& vv : voices) {
		if (!vv.active) {
			v = &vv;
			break;
		}
	}
	if (!v) {
		// Steal the oldest voice.
		double oldest = -1.0;
		for (auto& vv : voices) {
			if (vv.age > oldest) {
				oldest = vv.age;
				v = &vv;
			}
		}
	}
	if (!v)
		return;

	int vi = (int) (v - &voices[0]);
	float ratio = MorphMap::ratioForVoice(vi);
	float pan = MorphMap::panForVoice(vi);
	if (morph > 0.78f && vi > 0) {
		// Small deterministic variation; the hardware's top end is intentionally unstable.
		float r = (float) (rngState = rngState * 1664525u + 1013904223u) / 4294967296.f;
		pan = (r * 2.f - 1.f) * (0.2f + 0.8f * (morph - 0.78f) / 0.22f);
		ratio *= 1.f + (r - 0.5f) * 0.03f;
	}

	v->active = true;
	v->pos = sourcePos;
	v->inc = speed * ratio;
	v->age = 0.0;
	v->duration = std::max(0.002f, geneSeconds());
	v->pan = pan;
	v->gl = equalPowerL(pan);
	v->gr = equalPowerR(pan);
	v->gain = 1.f / std::sqrt(density);
	v->fade = std::min(0.02f, std::max(0.001f, (float) v->duration * 0.08f));
	v->ratio = ratio;
	v->spliceIndex = currentSplice;
	v->hann = false;
	v->lead = (vi == 0);

	// Advance the source scanner by one gene window at the current tape speed.
	advanceSource(speed * len);
	if (!force && !clockLaunch) {
		float spacing = (float) v->duration / density + ms.gapSeconds;
		launchTimer += std::max(0.001f, spacing);
	}
}

void TapeEngine::launchStretchGrain(float geneFrames, float speed) {
	(void) geneFrames;
	if (!state)
		return;
	float spliceFrames = (float) spliceLength();
	if (spliceFrames <= 0.f)
		return;

	float period = std::max(1.f / 18.f, std::min(3.5f, clockPeriod));
	float duration = std::max(0.01f, std::min(7.f, 2.f * period));

	Voice* v = nullptr;
	for (auto& vv : voices) {
		if (!vv.active) {
			v = &vv;
			break;
		}
	}
	if (!v) {
		double oldest = -1.0;
		for (auto& vv : voices) {
			if (vv.age > oldest) {
				oldest = vv.age;
				v = &vv;
			}
		}
	}
	if (!v)
		return;

	float pan = 0.f;
	if (morph > 0.6f) {
		float r = (float) (rngState = rngState * 1664525u + 1013904223u) / 4294967296.f;
		pan = (r * 2.f - 1.f) * 0.45f * ((morph - 0.6f) / 0.4f);
	}

	v->active = true;
	v->pos = stretchPos;
	v->inc = speed;
	v->age = 0.0;
	v->duration = duration;
	v->pan = pan;
	v->gl = equalPowerL(pan);
	v->gr = equalPowerR(pan);
	v->gain = 1.f;
	v->fade = 0.f;
	v->ratio = 1.f;
	v->spliceIndex = currentSplice;
	v->hann = true;
	v->lead = false;
}

void TapeEngine::advanceStretchSource(float frames) {
	if (!state)
		return;
	stretchPos += frames;
	int s = spliceStart();
	int e = spliceEnd();
	if (e <= s)
		return;
	if (stretchPos >= (float) e) {
		stretchPos = (float) s + std::fmod(stretchPos - (float) s, (float) (e - s));
		eosgTimer = 0.001f;
		int oldSplice = currentSplice;
		adoptPending();
		if (currentSplice != oldSplice)
			stretchPos = sourcePos;
		if (!playPrev)
			playing = false;
	}
	else if (stretchPos < (float) s) {
		float len = (float) (e - s);
		stretchPos = (float) e - std::fmod((float) s - stretchPos, len);
		if (stretchPos >= (float) e)
			stretchPos = (float) s;
		eosgTimer = 0.001f;
		int oldSplice = currentSplice;
		adoptPending();
		if (currentSplice != oldSplice)
			stretchPos = sourcePos;
		if (!playPrev)
			playing = false;
	}
}

void TapeEngine::enterReelMode() {
	if (recording)
		stopRecord();
	if (stretchActive)
		sourcePos = stretchPos;
	stretchActive = false;
	reelMode = true;
	playing = true;
	launchTimer = 0.0;
	int slots = std::max(1, reelBankCount + 1);
	reelSelect = std::max(0, std::min(slots - 1, activeReelSlot));
}

void TapeEngine::exitReelMode() {
	reelMode = false;
	launchTimer = 0.0;
}

void TapeEngine::renderContinuous(float speed, float& l, float& r) {
	l = r = 0.f;
	if (!state)
		return;
	int s = spliceStart();
	int e = spliceEnd();
	if (e <= s)
		return;
	if (fabs(speed) < 1e-5f)
		return;

	double pos = sourcePos;
	float fadeFrames = fadeSeconds * sampleRate;
	if (fadeFrames > (float) (e - s) * 0.5f)
		fadeFrames = (float) (e - s) * 0.5f;
	if (fadeFrames < 2.f)
		fadeFrames = 2.f;

	bool changing = pendingSplice != currentSplice && pendingSplice >= 0;
	int ns = changing ? state->splices.spliceStart(pendingSplice, state->reel.lengthFrames) : s;
	int ne = changing ? state->splices.spliceEnd(pendingSplice, state->reel.lengthFrames) : e;
	float nlen = (float) std::max(1, ne - ns);

	float inL, inR;
	if (speed > 0.f && pos > (double) e - fadeFrames) {
		double rem = (double) e - pos;
		double head = (double) ns + std::fmod((double) fadeFrames - rem, (double) nlen);
		float w = clamp01(1.f - (float) rem / fadeFrames);
		float tl, tr, hl, hr;
		state->reel.readFrameCubic(pos, tl, tr);
		state->reel.readFrameCubic(head, hl, hr);
		inL = tl + (hl - tl) * w;
		inR = tr + (hr - tr) * w;
	}
	else if (speed < 0.f && pos < (double) s + fadeFrames) {
		double rem = pos - (double) s;
		double head = (double) ne - std::fmod((double) fadeFrames - rem, (double) nlen);
		if (head < (double) ns)
			head += nlen;
		float w = clamp01(1.f - (float) rem / fadeFrames);
		float tl, tr, hl, hr;
		state->reel.readFrameCubic(pos, tl, tr);
		state->reel.readFrameCubic(head, hl, hr);
		inL = tl + (hl - tl) * w;
		inR = tr + (hr - tr) * w;
	}
	else {
		state->reel.readFrameCubic(pos, inL, inR);
	}
	l = inL;
	r = inR;
}

void TapeEngine::recordSample(float liveL, float liveR, float loopL, float loopR, float sosValue) {
	if (!recording || !state)
		return;
	bool liveOnly = status.inputOnly || forceLiveRecord;
	float srcL = liveOnly ? liveL : lerp(liveL, loopL, sosValue);
	float srcR = liveOnly ? liveR : lerp(liveR, loopR, sosValue);

	if (recordNew) {
		if (state->reel.lengthFrames >= state->reel.capacityFrames) {
			stopRecord();
			return;
		}
		float* f = state->reel.frame(state->reel.lengthFrames);
		f[0] = srcL;
		f[1] = srcR;
		state->reel.lengthFrames++;
		if (pendingNewSpliceMarker >= 0 && state->reel.lengthFrames > pendingNewSpliceMarker) {
			state->splices.addMarker(pendingNewSpliceMarker, state->reel.lengthFrames);
			recordSplice = state->splices.spliceCount() - 1;
			pendingNewSpliceMarker = -1;
		}
	}
	else {
		int s = spliceStart();
		int e = spliceEnd();
		if (e <= s)
			return;
		if (recordPos < s || recordPos >= e)
			recordPos = s;
		float* f = state->reel.frame(recordPos);
		f[0] = srcL;
		f[1] = srcR;
		recordPos++;
		if (recordPos >= e)
			recordPos = s;
	}
	state->reel.dirty = true;
}

void TapeEngine::process(TapeControls& c, const TapeIO& in, TapeIO& out, float sampleTime) {
	out.audioL = 0.f;
	out.audioR = 0.f;
	status.clockConnected = c.clockConnected;
	status.inputOnly = c.inputOnly;
	reelBankCount = c.reelBankCount;
	activeReelSlot = c.activeReelSlot;

	if (!state) {
		out.audioL = in.audioL;
		out.audioR = in.audioR;
		return;
	}

	sampleRate = sampleTime > 0.f ? 1.f / sampleTime : 48000.f;
	float smooth = std::min(1.f, sampleTime / 0.012f);

	float sosTarget = c.sosCvConnected ? clamp01(c.sos * clamp01(c.sosCv / 8.f)) : clamp01(c.sos);
	float geneTarget = clamp01(c.gene + (c.geneCv / 8.f) * c.geneAtten);
	float variTarget = clamp01(c.variSpeed + (c.variCv / 4.f) * c.variAtten);
	float morphTarget = clamp01(c.morph + c.morphCv / 5.f);
	float slideTarget = clamp01(c.slide + (c.slideCv / 8.f) * c.slideAtten);
	float orgTarget = clamp01(c.organize + c.organizeCv / 5.f);

	sos += (sosTarget - sos) * smooth;
	gene += (geneTarget - gene) * smooth;
	vari += (variTarget - vari) * smooth;
	morph += (morphTarget - morph) * smooth;
	slide += (slideTarget - slide) * smooth;

	// Organize is stepped but smoothed enough to avoid index chatter.
	organize += (orgTarget - organize) * smooth;

	bool shiftHeld = c.shiftButton || c.shiftGate;
	handleButtons(c, shiftHeld);
	handleGates(c, shiftHeld);

	if (reelModeToggle) {
		if (reelMode) {
			exitReelMode();
		}
		else {
			enterReelMode();
			lastReelOrganize = orgTarget;
		}
		reelModeToggle = false;
	}

	int count = state->splices.spliceCount();
	if (reelMode) {
		int slotsNow = std::max(1, reelBankCount + 1);
		reelSelect = std::max(0, std::min(slotsNow - 1, reelSelect));
		if (std::fabs(orgTarget - lastReelOrganize) > 0.0005f) {
			lastReelOrganize = orgTarget;
			int slots = std::max(1, reelBankCount + 1);
			reelSelect = std::max(0, std::min(slots - 1, (int) std::floor(organize * slots)));
		}
	}
	else {
		int base = 0;
		if (count > 1)
			base = std::min(count - 1, (int) std::floor(organize * count));
		if (std::fabs(orgTarget - lastOrganize) > 0.0005f) {
			shiftOffset = 0;
			lastOrganize = orgTarget;
		}
		pendingSplice = (base + shiftOffset) % std::max(1, count);
		if (recording || state->reel.lengthFrames <= 0)
			pendingSplice = state->splices.clampIndex(pendingSplice);
	}

	if (shiftSpliceHeld && c.spliceButton && shiftHeld) {
		shiftSpliceTimer += sampleTime;
		if (shiftSpliceTimer >= 3.f && !shiftSpliceAllDone && state) {
			shiftSpliceAllDone = true;
			state->splices.deleteAllMarkers();
			state->reel.dirty = true;
			currentSplice = 0;
			pendingSplice = 0;
			sourcePos = (float) spliceStart();
			lastGeneStart = sourcePos;
			stretchPos = sourcePos;
			launchTimer = 0.0;
		}
	}
	if (shiftRecHeld && c.recButton && shiftHeld) {
		shiftRecTimer += sampleTime;
		if (shiftRecTimer >= 3.f && !shiftRecAllDone && state) {
			shiftRecAllDone = true;
			stopRecord();
			state->splices.clearReel(state->reel);
			currentSplice = 0;
			pendingSplice = 0;
			sourcePos = 0.f;
			lastGeneStart = 0.f;
			stretchPos = 0.f;
			launchTimer = 0.0;
			for (auto& v : voices)
				v.active = false;
		}
	}

	clockTimer += sampleTime;
	if (!c.clockConnected) {
		clockSeen = false;
		clockTimer = 0.f;
	}
	bool clockRise = c.clockGate && !clockPrev;
	if (clockRise && c.clockConnected) {
		if (clockSeen)
			clockPeriod = std::max(1.f / 18.f, std::min(3.5f, clockTimer));
		else
			clockSeen = true;
		clockTimer = 0.f;
		if (recordArmedStop) {
			recordArmedStop = false;
			stopRecord();
		}
		else if (recordArmedStart) {
			bool newSplice = recordArmedNew;
			recordArmedStart = false;
			recordArmedNew = false;
			beginRecord(newSplice);
		}
	}
	clockPrev = c.clockGate;

	bool playHigh = !c.playConnected || c.playGate;
	if (c.playConnected && playHigh && !playPrev)
		retrigger();
	playPrev = playHigh;

	if (!playHigh && !playing) {
		// Stay stopped until the next rising edge.
	}
	else if (playHigh) {
		playing = true;
	}

	int s = spliceStart();
	int e = spliceEnd();
	int len = std::max(0, e - s);
	float spliceFrames = (float) len;
	float gs = geneSeconds();
	float geneFrames = std::min(spliceFrames, gs * sampleRate);
	if (geneFrames < 2.f && spliceFrames >= 2.f)
		geneFrames = 2.f;
	float start = geneStartFrame((float) s, spliceFrames, geneFrames);

	if (std::fabs(start - lastGeneStart) > 0.5f && spliceFrames > 0.f) {
		float delta = start - lastGeneStart;
		sourcePos += delta;
		stretchPos += delta;
		if (spliceFrames > 0.f) {
			if (sourcePos >= (float) e)
				sourcePos = (float) s + std::fmod(sourcePos - (float) s, spliceFrames);
			else if (sourcePos < (float) s)
				sourcePos = (float) e - std::fmod((float) s - sourcePos, spliceFrames);
			if (stretchPos >= (float) e)
				stretchPos = (float) s + std::fmod(stretchPos - (float) s, spliceFrames);
			else if (stretchPos < (float) s)
				stretchPos = (float) e - std::fmod((float) s - stretchPos, spliceFrames);
		}
		for (auto& v : voices) {
			if (v.active)
				v.pos += delta;
		}
		lastGeneStart = start;
	}

	float speed = VariSpeedMap::knobToSpeed(vari);
	float fadeFrames = std::min(fadeSeconds * sampleRate, spliceFrames * 0.5f);
	if (fadeFrames < 2.f)
		fadeFrames = 2.f;
	bool fullGene = geneFrames >= spliceFrames * 0.995f;
	bool continuous = fullGene && morph < 0.26f;

	float loopL = 0.f, loopR = 0.f;
	status.activeVoices = 0;
	status.timeStretch = false;
	status.stretchFactor = 1.f;

	if (state->reel.lengthFrames <= 0) {
		// Empty reel: live signal passes through the SOS mixer.
	}
	else if (continuous) {
		renderContinuous(speed, loopL, loopR);
		if (playing) {
			sourcePos += speed * sampleRate * sampleTime;
			float startF = (float) s;
			float endF = (float) e;
			if (sourcePos >= endF) {
				float over = sourcePos - endF;
				float span = endF - startF;
				bool changing = pendingSplice != currentSplice;
				if (changing) {
					adoptPending();
					sourcePos = (double) spliceStart() + fadeFrames + over;
					wrapPosition(sourcePos);
					lastGeneStart = sourcePos;
				}
				else {
					sourcePos = startF + fadeFrames + over;
					if (sourcePos >= endF)
						sourcePos = startF + fadeFrames + std::fmod(sourcePos - startF, std::max(1.f, span - fadeFrames));
				}
				eosgTimer = 0.001f;
				if (!playHigh)
					stopPlayback();
			}
			else if (sourcePos < startF) {
				float span = endF - startF;
				float under = startF - sourcePos;
				bool changing = pendingSplice != currentSplice;
				if (changing) {
					adoptPending();
					sourcePos = (double) spliceEnd() - fadeFrames - under;
					wrapPosition(sourcePos);
					lastGeneStart = sourcePos;
				}
				else {
					sourcePos = endF - fadeFrames - under;
					if (sourcePos < startF)
						sourcePos = endF - fadeFrames - std::fmod(endF - fadeFrames - sourcePos, std::max(1.f, span - fadeFrames));
				}
				eosgTimer = 0.001f;
				if (!playHigh)
					stopPlayback();
			}
		}
	}
	else if (spliceFrames > 0.f) {
		bool clockMode = c.clockConnected && !fullGene;
		MorphState ms = MorphMap::evaluate(morph, gs);
		bool stretchMode = clockMode && ms.timeStretch && playing;

		if (!clockMode) {
			if (stretchActive)
				sourcePos = stretchPos;
			stretchActive = false;
		}

		if (stretchMode) {
			if (!stretchActive) {
				stretchActive = true;
				stretchPos = sourcePos;
				for (auto& v : voices)
					v.active = false;
			}
			if (clockRise) {
				launchStretchGrain(geneFrames, speed);
				advanceStretchSource(geneFrames);
				eosgTimer = 0.001f;
				launchTimer = 0.0;
			}
			stretchFactor = clockPeriod / std::max(0.001f, gs);
		}
		else {
			if (stretchActive) {
				sourcePos = stretchPos;
				stretchActive = false;
				launchTimer = 0.0;
			}
			if (clockRise && clockMode) {
				// Clocked gene shift: each pulse jumps one gene window.
				launchGrain(geneFrames, speed, 0, true, true);
				launchTimer = gs;
			}
			if (playing && !clockMode) {
				launchTimer -= sampleTime;
				if (launchTimer <= 0.0 && fabs(speed) > 1e-5f)
					launchGrain(geneFrames, speed, 0, false, false);
			}
		}

		float mixL = 0.f, mixR = 0.f;
		int active = 0;
		for (auto& v : voices) {
			if (!v.active)
				continue;
			v.inc = speed * v.ratio;
			v.age += sampleTime;

			double window = 1.0;
			if (v.hann) {
				window = 0.5 - 0.5 * std::cos(2.0 * (double) M_PI * v.age / std::max(0.001, v.duration));
			}
			else {
				if (v.age < v.fade)
					window = v.age / v.fade;
				double remain = v.duration - v.age;
				if (remain < v.fade)
					window = std::min(window, std::max(0.0, remain / v.fade));
				if (window < 1.0)
					window = window * window * (3.0 - 2.0 * window);
			}

			float pl = 0.f, pr = 0.f;
			state->reel.readFrameCubic((float) v.pos, pl, pr);
			float g = (float) window * v.gain;
			mixL += pl * g * v.gl;
			mixR += pr * g * v.gr;
			active++;

			if (v.age >= v.duration) {
				v.active = false;
				if (!v.hann)
					eosgTimer = 0.001f;
			}
			else {
				v.pos += v.inc;
				int vs = state->splices.spliceStart(v.spliceIndex, state->reel.lengthFrames);
				int ve = state->splices.spliceEnd(v.spliceIndex, state->reel.lengthFrames);
				float vlen = (float) std::max(0, ve - vs);
				if (vlen > 0.f) {
					if (v.pos < (double) vs)
						v.pos += vlen;
					else if (v.pos >= (double) ve)
						v.pos -= vlen;
				}
			}
		}
		loopL = mixL * 0.5f;
		loopR = mixR * 0.5f;
		status.activeVoices = active;
		status.timeStretch = stretchMode;
		status.stretchFactor = stretchFactor;
	}

	// Simple output saturation to stay inside the Eurorack range.
	loopL = std::max(-2.f, std::min(2.f, loopL));
	loopR = std::max(-2.f, std::min(2.f, loopR));

	float liveL = in.audioL * std::pow(10.f, c.inputGainDb / 20.f);
	float liveR = in.audioR * std::pow(10.f, c.inputGainDb / 20.f);
	if (state->reel.lengthFrames <= 0) {
		out.audioL = liveL;
		out.audioR = liveR;
	}
	else {
		out.audioL = lerp(liveL, loopL, sos);
		out.audioR = lerp(liveR, loopR, sos);
	}

	recordSample(liveL, liveR, loopL, loopR, sos);

	// Envelope follower and EOSG.
	follower.process(std::max(std::fabs(out.audioL), std::fabs(out.audioR)), sampleTime);
	// CV output is produced by the module so it can map to volts.
	double displayPos = stretchActive ? stretchPos : sourcePos;
	status.playhead = spliceFrames > 0.f ? clamp01((float) ((displayPos - (double) s) / spliceFrames)) : 0.f;
	status.geneStart = spliceFrames > 0.f ? clamp01((start - (float) s) / spliceFrames) : 0.f;
	status.geneLength = spliceFrames > 0.f ? clamp01(geneFrames / spliceFrames) : 1.f;
	status.spliceStart = 0.f;
	status.spliceLength = spliceFrames;
	status.splice = currentSplice;
	status.spliceCount = state->splices.spliceCount();
	status.recording = recording;
	status.playing = playing;
	status.recordArmed = recordArmedStart || recordArmedStop;
	status.speed = speed;
	status.reelMode = reelMode;
	status.reelSelect = reelSelect;
	status.reelBankCount = reelBankCount;
	status.activeReelSlot = activeReelSlot;
	status.inputGainCycleRequest = inputGainCycleRequest;
	status.reelDeleteRequest = reelDeleteRequest;
	status.playhead = clamp01(status.playhead);
	status.geneStart = clamp01(status.geneStart);
	status.geneLength = clamp01(status.geneLength);

	if (eosgTimer > 0.f)
		eosgTimer = std::max(0.f, eosgTimer - sampleTime);

	// Store the follower result for the module without adding a second output.
	// The module reads it via status in the next UI snapshot through a dedicated field.
	out.audioL = std::max(-2.f, std::min(2.f, out.audioL));
	out.audioR = std::max(-2.f, std::min(2.f, out.audioR));
}

} // namespace tapefield
