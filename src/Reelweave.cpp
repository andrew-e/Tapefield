#include "Reelweave.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "io/WavReel.hpp"
#include "ui/ReelweaveWidget.hpp"

namespace tapefield {

static const float GAIN_STEPS_DB[] = {-3.f, 0.f, 6.f, 12.f};

Reelweave::Reelweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(SOS_PARAM, 0.f, 1.f, 1.f, "Sound on sound");
	configParam(GENE_PARAM, 0.f, 1.f, 0.f, "Gene size");
	configParam(VARI_PARAM, 0.f, 1.f, 0.5f + 75.f / 270.f, "Vari-speed");
	configParam(MORPH_PARAM, 0.f, 1.f, 0.25f, "Morph");
	configParam(SLIDE_PARAM, 0.f, 1.f, 0.f, "Slide");
	configParam(ORGANIZE_PARAM, 0.f, 1.f, 0.f, "Organize");
	configParam(GENE_ATT_PARAM, -1.f, 1.f, 0.f, "Gene CV amount");
	configParam(VARI_ATT_PARAM, -1.f, 1.f, 0.f, "Vari-speed CV amount");
	configParam(SLIDE_ATT_PARAM, -1.f, 1.f, 0.f, "Slide CV amount");
	configButton(REC_BUTTON_PARAM, "Record");
	configButton(SPLICE_BUTTON_PARAM, "Splice");
	configButton(SHIFT_BUTTON_PARAM, "Shift");

	configInput(AUDIO_L_INPUT, "Audio left / mono");
	configInput(AUDIO_R_INPUT, "Audio right");
	configInput(SOS_CV_INPUT, "Sound on sound CV");
	configInput(GENE_CV_INPUT, "Gene size CV");
	configInput(VARI_CV_INPUT, "Vari-speed CV");
	configInput(MORPH_CV_INPUT, "Morph CV");
	configInput(SLIDE_CV_INPUT, "Slide CV");
	configInput(ORGANIZE_CV_INPUT, "Organize CV");
	configInput(CLOCK_INPUT, "Clock");
	configInput(PLAY_INPUT, "Play gate");
	configInput(REC_INPUT, "Record gate");
	configInput(SPLICE_INPUT, "Splice gate");
	configInput(SHIFT_INPUT, "Shift gate");

	configOutput(AUDIO_L_OUTPUT, "Audio left");
	configOutput(AUDIO_R_OUTPUT, "Audio right");
	configOutput(CV_OUTPUT, "Envelope follower CV");
	configOutput(EOSG_OUTPUT, "End of splice / gene gate");

	configLight(REC_LIGHT, "Recording");
	configLight(SPLICE_LIGHT, "End of splice / gene");
	configLight(SHIFT_LIGHT, "Clock / shift activity");

	configBypass(AUDIO_L_INPUT, AUDIO_L_OUTPUT);
	configBypass(AUDIO_R_INPUT, AUDIO_R_OUTPUT);

	getParamQuantity(VARI_PARAM)->description = "Center stops playback. Forward and reverse are asymmetric.";
	getParamQuantity(MORPH_PARAM)->description = "Gene spacing, overlap, and multi-voice texture.";
	getParamQuantity(ORGANIZE_PARAM)->description = "Selects a splice at the next gene boundary.";
	getParamQuantity(SOS_PARAM)->description = "Crossfades live input and the recorded loop.";
}

Reelweave::~Reelweave() {
	ReelState* a = currentState.exchange(nullptr);
	ReelState* b = pendingState.exchange(nullptr);
	ReelState* c = retiredState.exchange(nullptr);
	delete a;
	if (b != a)
		delete b;
	if (c != a && c != b)
		delete c;
}

ReelState* Reelweave::makeEmptyState(int sampleRate) {
	ReelState* s = new ReelState;
	s->reel.resize(std::max(1, sampleRate));
	s->name = "Empty reel";
	return s;
}

void Reelweave::onAdd(const AddEvent& e) {
	if (!currentState.load()) {
		int rate = (int) std::round(APP->engine->getSampleRate());
		if (rate <= 0)
			rate = 48000;
		currentState.store(makeEmptyState(rate));
	}

	// Embedded reel audio is loaded here; splice metadata is restored in dataFromJson().
	try {
		std::string path = system::join(getPatchStorageDirectory(), "reel.wav");
		if (system::isFile(path)) {
			std::string error;
			if (!loadReelFromPath(path, error, false))
				WARN("Reelweave: could not load patch audio: %s", error.c_str());
		}
		else if (!embedAudio) {
			std::string path = reelPath;
			if (path.empty() && activeReelSlot >= 0 && activeReelSlot < (int) reelPaths.size())
				path = reelPaths[activeReelSlot];
			if (!path.empty()) {
				std::string error;
				if (!loadReelFromPath(path, error, false))
					WARN("Reelweave: could not load referenced reel: %s", error.c_str());
			}
		}
	}
	catch (Exception& e) {
		WARN("Reelweave: patch storage unavailable: %s", e.what());
	}
}

void Reelweave::onSave(const SaveEvent& e) {
	ReelState* s = currentState.load();
	if (!s)
		return;
	try {
		std::string dir = createPatchStorageDirectory();
		std::string path = system::join(dir, "reel.wav");
		if (!embedAudio) {
			std::remove(path.c_str());
			return;
		}
		if (s->reel.lengthFrames <= 0) {
			std::remove(path.c_str());
			return;
		}
		std::string error;
		if (!saveWavReel(path, s->reel, s->splices, error))
			WARN("Reelweave: could not save patch audio: %s", error.c_str());
	}
	catch (Exception& e) {
		WARN("Reelweave: patch storage unavailable: %s", e.what());
	}
}

void Reelweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	int rate = (int) std::round(e.sampleRate);
	if (rate <= 0)
		rate = 48000;
	ReelState* old = currentState.load();
	if (!old) {
		currentState.store(makeEmptyState(rate));
		return;
	}
	if (old->reel.sampleRate == rate)
		return;

	ReelState* ns = makeEmptyState(rate);
	ns->name = old->name;
	if (old->reel.lengthFrames > 0) {
		double ratio = (double) rate / old->reel.sampleRate;
		int newLen = std::min(ns->reel.capacityFrames, std::max(1, (int) std::llround(old->reel.lengthFrames * ratio)));
		ns->reel.lengthFrames = newLen;
		for (int i = 0; i < newLen; i++) {
			float pos = (float) ((double) i / ratio);
			float l, r;
			old->reel.readFrameCubic(pos, l, r);
			float* f = ns->reel.frame(i);
			f[0] = l;
			f[1] = r;
		}
		for (int i = 0; i < old->splices.markerCount; i++) {
			int m = (int) std::llround(old->splices.markers[i] * ratio);
			ns->splices.addMarker(m, newLen);
		}
		ns->splices.selected = old->splices.clampIndex(old->splices.selected);
	}
	ReelState* p = pendingState.exchange(ns);
	delete p;
}

void Reelweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	ReelState* s = currentState.load();
	if (s) {
		s->reel.clear();
		s->splices.clear();
	}
	engine.reset();
	reelPath.clear();
	reelPaths.clear();
	activeReelSlot = 0;
	updateBankAtomics();
	embedAudio = true;
	inputOnly = false;
	inputGainStep = 1;
	seamMs = 4;
}

void Reelweave::onRandomize(const RandomizeEvent& e) {
	for (int id : {SOS_PARAM, GENE_PARAM, VARI_PARAM, MORPH_PARAM, SLIDE_PARAM, ORGANIZE_PARAM})
		params[id].setValue(random::uniform());
	for (int id : {GENE_ATT_PARAM, VARI_ATT_PARAM, SLIDE_ATT_PARAM})
		params[id].setValue(random::uniform() * 2.f - 1.f);
}

float Reelweave::inputGainDb() const {
	int i = std::max(0, std::min(3, inputGainStep));
	return GAIN_STEPS_DB[i];
}

bool Reelweave::loadReelFromPath(const std::string& path, std::string& error, bool addToBank) {
	ReelState* old = currentState.load();
	int rate = old ? old->reel.sampleRate : (int) std::round(APP->engine->getSampleRate());
	if (rate <= 0)
		rate = 48000;

	WavReelData data;
	if (!loadWavReel(path, rate, data, error))
		return false;

	ReelState* ns = makeEmptyState(rate);
	ns->name = system::getFilename(path);
	ns->reel.lengthFrames = std::min(ns->reel.capacityFrames, data.frames);
	if (!data.stereo.empty()) {
		size_t samples = (size_t) ns->reel.lengthFrames * 2;
		std::copy(data.stereo.begin(), data.stereo.begin() + std::min(samples, data.stereo.size()), ns->reel.samples.begin());
	}
	for (int cue : data.cueFrames) {
		if (cue > 0 && cue < ns->reel.lengthFrames)
			ns->splices.addMarker(cue, ns->reel.lengthFrames);
	}
	ns->splices.selected = 0;

	ReelState* p = pendingState.exchange(ns);
	delete p;
	reelPath = path;
	if (addToBank)
		addReelToBank(path);
	return true;
}

void Reelweave::updateBankAtomics() {
	bankCount.store((int) reelPaths.size());
	activeSlotAtomic.store(activeReelSlot);
}

void Reelweave::addReelToBank(const std::string& path) {
	if (path.empty())
		return;
	auto it = std::find(reelPaths.begin(), reelPaths.end(), path);
	if (it != reelPaths.end()) {
		activeReelSlot = (int) (it - reelPaths.begin());
	}
	else if (activeReelSlot >= 0 && activeReelSlot < (int) reelPaths.size() && reelPaths[activeReelSlot].empty()) {
		reelPaths[activeReelSlot] = path;
	}
	else if (reelPaths.size() < 32) {
		reelPaths.push_back(path);
		activeReelSlot = (int) reelPaths.size() - 1;
	}
	else {
		activeReelSlot = std::max(0, std::min(31, activeReelSlot));
		reelPaths[activeReelSlot] = path;
	}
	updateBankAtomics();
}

void Reelweave::previewReelSlot(int index) {
	if (index < 0)
		return;
	int bank = (int) reelPaths.size();
	if (index >= bank) {
		if (index == bank) {
			ReelState* old = currentState.load();
			int rate = old ? old->reel.sampleRate : (int) std::round(APP->engine->getSampleRate());
			if (rate <= 0)
				rate = 48000;
			ReelState* ns = makeEmptyState(rate);
			ns->name = "New reel";
			ReelState* p = pendingState.exchange(ns);
			delete p;
			reelPath.clear();
			activeReelSlot = -1;
			updateBankAtomics();
		}
		return;
	}
	std::string path = reelPaths[index];
	if (path.empty()) {
		ReelState* old = currentState.load();
		int rate = old ? old->reel.sampleRate : (int) std::round(APP->engine->getSampleRate());
		if (rate <= 0)
			rate = 48000;
		ReelState* ns = makeEmptyState(rate);
		ns->name = "New reel";
		ReelState* p = pendingState.exchange(ns);
		delete p;
		reelPath.clear();
	}
	else {
		std::string error;
		if (!loadReelFromPath(path, error, false)) {
			WARN("Reelweave: could not preview reel: %s", error.c_str());
			return;
		}
	}
	activeReelSlot = index;
	updateBankAtomics();
}

void Reelweave::commitReelSlot(int index) {
	int bank = (int) reelPaths.size();
	if (index >= bank) {
		if (bank < 32) {
			reelPaths.push_back("");
			activeReelSlot = (int) reelPaths.size() - 1;
		}
		else {
			activeReelSlot = -1;
		}
	}
	else {
		activeReelSlot = index;
	}
	updateBankAtomics();
}

void Reelweave::deleteReelSlot(int index) {
	if (index < 0 || index >= (int) reelPaths.size())
		return;
	reelPaths.erase(reelPaths.begin() + index);
	if (activeReelSlot > index)
		activeReelSlot--;
	else if (activeReelSlot == index)
		activeReelSlot = std::min(index, (int) reelPaths.size() - 1);
	if (reelPaths.empty())
		activeReelSlot = -1;
	updateBankAtomics();

	if (activeReelSlot >= 0 && activeReelSlot < (int) reelPaths.size() && !reelPaths[activeReelSlot].empty()) {
		std::string error;
		if (!loadReelFromPath(reelPaths[activeReelSlot], error, false))
			WARN("Reelweave: could not load reel after delete: %s", error.c_str());
	}
	else {
		ReelState* old = currentState.load();
		int rate = old ? old->reel.sampleRate : (int) std::round(APP->engine->getSampleRate());
		if (rate <= 0)
			rate = 48000;
		ReelState* ns = makeEmptyState(rate);
		ns->name = "New reel";
		ReelState* p = pendingState.exchange(ns);
		delete p;
		reelPath.clear();
	}
}

void Reelweave::cycleInputGain() {
	inputGainStep = (inputGainStep + 1) % 4;
}

bool Reelweave::saveReelToPath(const std::string& path, std::string& error) {
	ReelState* s = currentState.load();
	if (!s || s->reel.lengthFrames <= 0) {
		error = "Reel is empty";
		return false;
	}
	if (engine.recording) {
		error = "Stop recording before exporting";
		return false;
	}
	if (!saveWavReel(path, s->reel, s->splices, error))
		return false;
	addReelToBank(path);
	return true;
}

void Reelweave::clearReel() {
	ReelState* old = currentState.load();
	int rate = old ? old->reel.sampleRate : (int) std::round(APP->engine->getSampleRate());
	if (rate <= 0)
		rate = 48000;
	ReelState* ns = makeEmptyState(rate);
	ReelState* p = pendingState.exchange(ns);
	delete p;
	reelPath.clear();
}

void Reelweave::unloadRetired() {
	ReelState* r = retiredState.exchange(nullptr);
	delete r;
}

void Reelweave::applySavedMarkers() {
	if (!hasSavedMarkers)
		return;
	ReelState* s = currentState.load();
	if (!s)
		return;
	s->splices.setMarkers(savedMarkers.data(), (int) savedMarkers.size(), s->reel.lengthFrames);
	s->splices.selected = std::max(0, std::min(s->splices.selected, s->splices.spliceCount() - 1));
}

json_t* Reelweave::dataToJson() {
	json_t* rootJ = json_object();
	ReelState* s = currentState.load();
	if (s) {
		json_object_set_new(rootJ, "length", json_integer(s->reel.lengthFrames));
		json_object_set_new(rootJ, "sampleRate", json_integer(s->reel.sampleRate));
		json_object_set_new(rootJ, "selected", json_integer(s->splices.selected));
		json_t* markersJ = json_array();
		for (int i = 0; i < s->splices.markerCount; i++)
			json_array_append_new(markersJ, json_integer(s->splices.markers[i]));
		json_object_set_new(rootJ, "markers", markersJ);
	}
	json_object_set_new(rootJ, "embedAudio", json_boolean(embedAudio));
	json_object_set_new(rootJ, "reelPath", json_string(reelPath.c_str()));
	json_object_set_new(rootJ, "inputOnly", json_boolean(inputOnly));
	json_object_set_new(rootJ, "inputGainStep", json_integer(inputGainStep));
	json_object_set_new(rootJ, "seamMs", json_integer(seamMs));
	json_object_set_new(rootJ, "activeReelSlot", json_integer(activeReelSlot));
	json_t* bankJ = json_array();
	for (const std::string& p : reelPaths)
		json_array_append_new(bankJ, json_string(p.c_str()));
	json_object_set_new(rootJ, "reelBank", bankJ);
	return rootJ;
}

void Reelweave::dataFromJson(json_t* rootJ) {
	json_t* embedJ = json_object_get(rootJ, "embedAudio");
	if (embedJ)
		embedAudio = json_boolean_value(embedJ);
	json_t* pathJ = json_object_get(rootJ, "reelPath");
	if (pathJ)
		reelPath = json_string_value(pathJ);
	json_t* onlyJ = json_object_get(rootJ, "inputOnly");
	if (onlyJ)
		inputOnly = json_boolean_value(onlyJ);
	json_t* gainJ = json_object_get(rootJ, "inputGainStep");
	if (gainJ)
		inputGainStep = std::max(0, std::min(3, (int) json_integer_value(gainJ)));
	json_t* seamJ = json_object_get(rootJ, "seamMs");
	if (seamJ)
		seamMs = std::max(1, std::min(50, (int) json_integer_value(seamJ)));

	reelPaths.clear();
	json_t* bankJ = json_object_get(rootJ, "reelBank");
	if (bankJ) {
		size_t i;
		json_t* v;
		json_array_foreach(bankJ, i, v) {
			if (reelPaths.size() < 32)
				reelPaths.push_back(json_string_value(v) ? json_string_value(v) : "");
		}
	}
	json_t* activeJ = json_object_get(rootJ, "activeReelSlot");
	activeReelSlot = activeJ ? (int) json_integer_value(activeJ) : 0;
	if (activeReelSlot < -1)
		activeReelSlot = -1;
	if (activeReelSlot >= (int) reelPaths.size())
		activeReelSlot = reelPaths.empty() ? -1 : 0;
	updateBankAtomics();

	savedMarkers.clear();
	json_t* markersJ = json_object_get(rootJ, "markers");
	if (markersJ) {
		size_t i;
		json_t* v;
		json_array_foreach(markersJ, i, v)
			savedMarkers.push_back((int) json_integer_value(v));
	}
	hasSavedMarkers = !savedMarkers.empty();

	ReelState* s = currentState.load();
	if (s) {
		json_t* selectedJ = json_object_get(rootJ, "selected");
		if (selectedJ)
			s->splices.selected = (int) json_integer_value(selectedJ);
		applySavedMarkers();
		engine.currentSplice = s->splices.clampIndex(s->splices.selected);
		engine.pendingSplice = engine.currentSplice;
		engine.sourcePos = (float) s->splices.spliceStart(engine.currentSplice, s->reel.lengthFrames);
		engine.lastGeneStart = engine.sourcePos;
		engine.launchTimer = 0.0;
	}

	if (!embedAudio && s && s->reel.lengthFrames <= 0) {
		std::string path = reelPath;
		if (path.empty() && activeReelSlot >= 0 && activeReelSlot < (int) reelPaths.size())
			path = reelPaths[activeReelSlot];
		if (!path.empty()) {
			std::string error;
			if (!loadReelFromPath(path, error, false))
				WARN("Reelweave: could not load referenced reel: %s", error.c_str());
		}
	}
}

void Reelweave::publishSnapshot(const TapeIO& in, const TapeIO& out) {
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	UiSnapshot& s = snapshots[next];
	s.splice = engine.status.splice;
	s.spliceCount = engine.status.spliceCount;
	s.playhead = engine.status.playhead;
	s.geneStart = engine.status.geneStart;
	s.geneLength = engine.status.geneLength;
	s.speed = engine.status.speed;
	s.cvOut = engine.follower.value;
	s.recording = engine.status.recording;
	s.playing = engine.status.playing;
	s.armed = engine.status.recordArmed;
	s.clockConnected = engine.status.clockConnected;
	s.inputOnly = inputOnly;
	s.activeVoices = engine.status.activeVoices;
	s.inputGainStep = inputGainStep;
	s.reelMode = engine.status.reelMode;
	s.reelSelect = engine.status.reelSelect;
	s.reelBankCount = engine.status.reelBankCount;
	s.activeReelSlot = engine.status.activeReelSlot;
	s.timeStretch = engine.status.timeStretch;
	s.stretchFactor = engine.status.stretchFactor;
	s.inputGainCycleRequest = engine.status.inputGainCycleRequest;
	s.reelDeleteRequest = engine.status.reelDeleteRequest;
	s.audioL = out.audioL;
	s.audioR = out.audioR;
	(void) in;
	snapshotIndex.store(next, std::memory_order_release);
}

void Reelweave::process(const ProcessArgs& args) {
	ReelState* p = pendingState.exchange(nullptr);
	if (p) {
		ReelState* old = currentState.exchange(p);
		if (old && old != p) {
			ReelState* expected = nullptr;
			if (!retiredState.compare_exchange_strong(expected, old))
				; // Extremely rapid loads can leave one old state for the destructor.
		}
	}

	ReelState* s = currentState.load();
	if (s != engine.state)
		engine.setState(s);

	TapeControls c;
	c.sos = params[SOS_PARAM].getValue();
	c.gene = params[GENE_PARAM].getValue();
	c.variSpeed = params[VARI_PARAM].getValue();
	c.morph = params[MORPH_PARAM].getValue();
	c.slide = params[SLIDE_PARAM].getValue();
	c.organize = params[ORGANIZE_PARAM].getValue();
	c.geneAtten = params[GENE_ATT_PARAM].getValue();
	c.variAtten = params[VARI_ATT_PARAM].getValue();
	c.slideAtten = params[SLIDE_ATT_PARAM].getValue();

	c.sosCvConnected = inputs[SOS_CV_INPUT].isConnected();
	c.playConnected = inputs[PLAY_INPUT].isConnected();
	c.clockConnected = inputs[CLOCK_INPUT].isConnected();

	c.sosCv = inputs[SOS_CV_INPUT].getVoltage();
	c.geneCv = inputs[GENE_CV_INPUT].getVoltage();
	c.variCv = inputs[VARI_CV_INPUT].getVoltage();
	c.morphCv = inputs[MORPH_CV_INPUT].getVoltage();
	c.slideCv = inputs[SLIDE_CV_INPUT].getVoltage();
	c.organizeCv = inputs[ORGANIZE_CV_INPUT].getVoltage();

	c.recButton = params[REC_BUTTON_PARAM].getValue() > 0.5f;
	c.spliceButton = params[SPLICE_BUTTON_PARAM].getValue() > 0.5f;
	c.shiftButton = params[SHIFT_BUTTON_PARAM].getValue() > 0.5f;

	c.clockGate = clockTrigger.process(inputs[CLOCK_INPUT].getVoltage(), 0.1f, 1.f);
	c.recGate = recTrigger.process(inputs[REC_INPUT].getVoltage(), 0.1f, 1.f);
	c.spliceGate = spliceTrigger.process(inputs[SPLICE_INPUT].getVoltage(), 0.1f, 1.f);
	c.shiftGate = shiftTrigger.process(inputs[SHIFT_INPUT].getVoltage(), 0.1f, 1.f);

	if (inputs[PLAY_INPUT].isConnected())
		c.playGate = playTrigger.process(inputs[PLAY_INPUT].getVoltage(), 0.1f, 1.f);
	else
		c.playGate = true;

	c.inputGainDb = inputGainDb();
	c.inputOnly = inputOnly;
	engine.fadeSeconds = seamMs * 0.001f;
	c.reelBankCount = bankCount.load();
	c.activeReelSlot = activeSlotAtomic.load();

	TapeIO in;
	in.audioL = inputs[AUDIO_L_INPUT].getVoltageSum() / 5.f;
	if (inputs[AUDIO_R_INPUT].isConnected())
		in.audioR = inputs[AUDIO_R_INPUT].getVoltageSum() / 5.f;
	else
		in.audioR = in.audioL;

	TapeIO out;
	engine.process(c, in, out, args.sampleTime);

	uint32_t gainRequest = engine.status.inputGainCycleRequest;
	if (gainRequest != lastGainCycleRequest) {
		lastGainCycleRequest = gainRequest;
		cycleInputGain();
	}

	outputs[AUDIO_L_OUTPUT].setVoltage(std::max(-11.5f, std::min(11.5f, out.audioL * 5.f)));
	outputs[AUDIO_R_OUTPUT].setVoltage(std::max(-11.5f, std::min(11.5f, out.audioR * 5.f)));
	outputs[CV_OUTPUT].setVoltage(std::max(0.f, std::min(8.f, engine.follower.value * 8.f)));
	outputs[EOSG_OUTPUT].setVoltage(engine.eosgTimer > 0.f ? 10.f : 0.f);

	float recLight = engine.status.recording ? 1.f : (engine.status.recordArmed ? 0.5f + 0.5f * std::sin(args.frame * 0.08f) : 0.f);
	lights[REC_LIGHT].setBrightness(recLight);
	lights[SPLICE_LIGHT].setBrightness(engine.eosgTimer > 0.f ? 1.f : 0.f);
	lights[SHIFT_LIGHT].setBrightness(inputs[CLOCK_INPUT].isConnected() ? 0.35f : 0.f);
	displayL = out.audioL;
	displayR = out.audioR;

	publishSnapshot(in, out);
}

Model* modelReelweave = createModel<Reelweave, ReelweaveWidget>("Reelweave");

} // namespace tapefield
