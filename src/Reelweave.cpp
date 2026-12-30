#include "Reelweave.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "dsp/MorphMap.hpp"
#include "dsp/VariSpeedMap.hpp"
#include "io/WavReel.hpp"
#include "ReadoutQuantity.hpp"
#include "plugin.hpp"
#include "ui/ReelweaveWidget.hpp"

namespace tapefield {

static const float GAIN_STEPS_DB[] = {-3.f, 0.f, 6.f, 12.f};
static const char* FOLDER_NAMES = "123456789abcdefghijklmnopqrstuvw";

namespace {
struct VariQuantity : ReadoutQuantity {
	int mode() {
		Reelweave* m = dynamic_cast<Reelweave*>(module);
		return m ? m->options.vsop : 0;
	}
	float shown(float knob) override {
		return VariSpeedMap::knobToSpeed(knob, mode());
	}
	float knobFor(float speed) override {
		return VariSpeedMap::speedToKnob(speed, mode());
	}
	std::string format(float speed) override {
		return string::f("%.3f", speed);
	}
	std::string words() override {
		const float speed = shown(getValue());
		if (std::fabs(speed) < 1e-4f)
			return "x (stopped)";
		return string::f("x (%s, %+.1f st)", speed < 0.f ? "reverse" : "forward", 12.f * std::log2(std::fabs(speed)));
	}
	float convert(float number, const std::string& unit, const std::string& text) override {
		if (unit.compare(0, 2, "st") == 0 || unit.compare(0, 4, "semi") == 0)
			number = std::exp2(number / 12.f);
		return has(text, "rev") || has(text, "back") ? -std::fabs(number) : number;
	}
	float knobForWord(const std::string& text) override {
		if (has(text, "stop"))
			return knobFor(0.f);
		if (text.find_first_of("0123456789") != std::string::npos)
			return NAN;
		if (has(text, "rev") || has(text, "back"))
			return knobFor(-1.f);
		return has(text, "for") || has(text, "fwd") ? knobFor(1.f) : NAN;
	}
};

struct MorphQuantity : ReadoutQuantity {
	float shown(float knob) override {
		return MorphMap::density(knob);
	}
	float knobFor(float genes) override {
		return MorphMap::knobForDensity(genes);
	}
	std::string words() override {
		const float x = getValue();
		const float n = MorphMap::density(x);
		std::string s = " genes";
		if (n < 0.99f)
			s += string::f(" (%.0f%% gap)", (1.f / n - 1.f) * 100.f);
		else if (n < 1.01f)
			s += " (seamless)";
		MorphState ms = MorphMap::evaluate(x);
		if (ms.timeStretch)
			s += ", stretch with clock";
		if (ms.panWidth > 0.01f)
			s += ", panning";
		if (ms.pitchProb > 0.01f)
			s += ", pitch";
		return s;
	}
	float knobForWord(const std::string& text) override {
		return has(text, "seam") ? MorphMap::seamless() : NAN;
	}
};

struct OrganizeQuantity : ReadoutQuantity {
	int count() {
		Reelweave* m = dynamic_cast<Reelweave*>(module);
		return m ? std::max(1, m->engine.status.spliceCount) : 1;
	}
	float shown(float knob) override {
		const int n = count();
		return (float) (std::min(n - 1, (int) std::floor(knob * n)) + 1);
	}
	float knobFor(float splice) override {
		const int n = count();
		return n > 1 ? (std::max(1.f, std::min((float) n, std::round(splice))) - 0.5f) / n : 0.f;
	}
	std::string format(float splice) override {
		return string::f("%.0f", splice);
	}
	std::string words() override {
		return string::f(" of %d splice%s", count(), count() == 1 ? "" : "s");
	}
};

double nowSeconds() {
	using namespace std::chrono;
	return duration<double>(steady_clock::now().time_since_epoch()).count();
}
} // namespace

// ---------------------------------------------------------------- lifecycle

Reelweave::Reelweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(SOS_PARAM, 0.f, 1.f, 1.f, "Sound on sound (live -> reel)", "%", 0.f, 100.f);
	configParam(GENE_PARAM, 0.f, 1.f, 0.f, "Gene size");
	configParam<VariQuantity>(VARI_PARAM, 0.f, 1.f, VariSpeedMap::unityForward(), "Vari-speed");
	configParam<MorphQuantity>(MORPH_PARAM, 0.f, 1.f, MorphMap::seamless(), "Morph");
	configParam(SLIDE_PARAM, 0.f, 1.f, 0.f, "Slide", "%", 0.f, 100.f);
	configParam<OrganizeQuantity>(ORGANIZE_PARAM, 0.f, 1.f, 0.f, "Organize");
	configParam(GENE_ATT_PARAM, -1.f, 1.f, 0.f, "Gene CV amount", "%", 0.f, 100.f);
	configParam(VARI_ATT_PARAM, -1.f, 1.f, 0.f, "Vari-speed CV amount", "%", 0.f, 100.f);
	configParam(SLIDE_ATT_PARAM, -1.f, 1.f, 0.f, "Slide CV amount", "%", 0.f, 100.f);
	configParam(ORGANIZE_ATT_PARAM, -1.f, 1.f, 1.f, "Organize CV amount", "%", 0.f, 100.f);
	configButton(REC_BUTTON_PARAM, "Record");
	configButton(SPLICE_BUTTON_PARAM, "Splice");
	configButton(SHIFT_BUTTON_PARAM, "Shift");

	configInput(AUDIO_L_INPUT, "Audio left / mono");
	configInput(AUDIO_R_INPUT, "Audio right");
	configInput(SOS_CV_INPUT, "Sound on sound CV (0-8 V)");
	configInput(GENE_CV_INPUT, "Gene size CV (0-8 V)");
	configInput(VARI_CV_INPUT, "Vari-speed CV (+-4 V)");
	configInput(MORPH_CV_INPUT, "Morph CV (0-5 V)");
	configInput(SLIDE_CV_INPUT, "Slide CV (0-8 V)");
	configInput(ORGANIZE_CV_INPUT, "Organize CV (0-5 V)");
	configInput(CLOCK_INPUT, "Clock");
	configInput(PLAY_INPUT, "Play gate (normalled high)");
	configInput(REC_INPUT, "Record gate");
	configInput(SPLICE_INPUT, "Splice gate");
	configInput(SHIFT_INPUT, "Shift gate");

	configOutput(AUDIO_L_OUTPUT, "Audio left");
	configOutput(AUDIO_R_OUTPUT, "Audio right");
	configOutput(CV_OUTPUT, "Envelope / gene ramp CV (0-8 V)");
	configOutput(EOSG_OUTPUT, "End of splice / gene gate");

	configLight(REC_LIGHT, "Recording");
	configLight(SPLICE_LIGHT, "End of splice / gene");
	configLight(SHIFT_LIGHT, "Busy (saving/loading)");

	configBypass(AUDIO_L_INPUT, AUDIO_L_OUTPUT);
	configBypass(AUDIO_R_INPUT, AUDIO_R_OUTPUT);

	getParamQuantity(VARI_PARAM)->description =
		"Centre stops the tape. Unity forward at about 2:30, unity reverse at about 9:30; "
		"it speeds up towards both ends (+1 octave clockwise, fast reverse counterclockwise).";
	getParamQuantity(MORPH_PARAM)->description =
		"Counterclockwise: a gap between genes. About 8:30: seamless. Clockwise: up to four overlapping "
		"genes, then random panning and pitch. With a clock, the upper half time-stretches.";
	getParamQuantity(ORGANIZE_PARAM)->description = "Selects the splice, adopted at the end of the current gene.";
	getParamQuantity(SOS_PARAM)->description =
		"Mix of live input and reel playback, for listening and for recording. Fully clockwise the reel is frozen.";
	getParamQuantity(GENE_PARAM)->description = "Fully counterclockwise plays the whole splice; clockwise makes genes shorter.";
	getParamQuantity(SLIDE_PARAM)->description = "Where in the splice genes (and Play) start.";

	for (int i = 0; i < RETIRE_SLOTS; ++i)
		retired[i].store(nullptr);
	currentState.store(makeEmptyState());
	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"How far the tape strays. What was just played picks where the next gene starts, up to the whole splice away from Slide. "
		"When the whole splice loops, some passes start late. Zero is the plain module.");
	engine.setHostRate(48000.f);
	engine.fold.seed(random::uniform());
	worker = std::thread([this]() { workerLoop(); });
}

Reelweave::~Reelweave() {
	quit.store(true);
	jobCv.notify_all();
	if (worker.joinable())
		worker.join();
	ReelState* a = currentState.exchange(nullptr);
	ReelState* b = pendingState.exchange(nullptr);
	delete a;
	if (b != a)
		delete b;
	if (heldPending && heldPending != a && heldPending != b)
		delete heldPending;
	for (int i = 0; i < RETIRE_SLOTS; ++i)
		delete retired[i].exchange(nullptr);
}

ReelState* Reelweave::makeEmptyState() {
	ReelState* s = new ReelState;
	s->reel.allocate();
	s->name = "Empty reel";
	return s;
}

ReelState* Reelweave::copyState(ReelState* src) {
	ReelState* ns = makeEmptyState();
	if (!src)
		return ns;
	int len = std::min(src->reel.lengthFrames, ns->reel.capacityFrames);
	std::copy(src->reel.samples.begin(), src->reel.samples.begin() + (size_t) len * 2, ns->reel.samples.begin());
	ns->reel.lengthFrames = len;
	std::vector<int> markers;
	int l = 0, sel = 0;
	snapshotMarkers(src, markers, l, sel);
	ns->splices.setMarkers(markers.data(), (int) markers.size(), len);
	ns->splices.selected = ns->splices.clampIndex(sel);
	ns->name = src->name;
	ns->path = src->path;
	ns->slot = src->slot;
	ns->generation.store(src->generation.load() + 1);
	ns->savedGeneration = src->savedGeneration;
	return ns;
}

void Reelweave::onAdd(const AddEvent& e) {
	added = true;
	std::string dir;
	try {
		dir = getPatchStorageDirectory();
	}
	catch (Exception& ex) {
		WARN("Reelweave: patch storage unavailable: %s", ex.what());
	}
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		storageDir = dir;
	}
	std::string embedded = dir.empty() ? "" : system::join(dir, "reel.wav");
	Job job;
	job.applyJson = hasSavedJson;
	if (!embedded.empty() && system::isFile(embedded)) {
		job.type = Job::LOAD_FILE;
		job.path = embedded;
		job.patchReel = true;
		postJob(job);
		return;
	}
	std::string folder, path;
	int slot;
	{
		std::lock_guard<std::mutex> lock(configMutex);
		folder = folderPath;
		slot = activeReelSlot;
		path = reelPath;
		if (path.empty() && slot >= 0 && slot < (int) reelPaths.size())
			path = reelPaths[slot];
	}
	if (!folder.empty() && slot >= 0) {
		job.type = Job::LOAD_SLOT;
		job.slot = slot;
		postJob(job);
	}
	else if (!embedAudio && !path.empty()) {
		job.type = Job::LOAD_FILE;
		job.path = path;
		postJob(job);
	}
}

void Reelweave::onRemove(const RemoveEvent& e) {
	// Flush a dirty folder reel when the module is deleted.
	bool folderMode;
	{
		std::lock_guard<std::mutex> clock(configMutex);
		folderMode = !folderPath.empty();
	}
	std::lock_guard<std::mutex> lock(stateMutex);
	ReelState* s = currentState.load();
	if (s && folderMode)
		saveIfDirtyLocked(s);
}

void Reelweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	// The reel always runs at 48 kHz; only the read/write increments change.
	engine.setHostRate(e.sampleRate);
}

void Reelweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	options = TapeOptions();
	{
		std::lock_guard<std::mutex> lock(configMutex);
		reelPath.clear();
		reelPaths.clear();
		folderPath.clear();
		activeReelSlot = 0;
	}
	updateBankAtomics();
	embedAudio = true;
	inputOnly = false;
	inputGainStep = 1;
	seamMs = 4;
	hasSavedJson = false;
	requestClear();
}

void Reelweave::onRandomize(const RandomizeEvent& e) {
	for (int id : {GENE_PARAM, MORPH_PARAM, SLIDE_PARAM, ORGANIZE_PARAM})
		params[id].setValue(random::uniform());
	// Keep the tape moving forward-ish and the reel audible.
	params[VARI_PARAM].setValue(0.6f + 0.4f * random::uniform());
	for (int id : {GENE_ATT_PARAM, VARI_ATT_PARAM, SLIDE_ATT_PARAM})
		params[id].setValue(random::uniform() * 2.f - 1.f);
}

float Reelweave::inputGainDb() const {
	int i = std::max(0, std::min(3, inputGainStep));
	return GAIN_STEPS_DB[i];
}

bool Reelweave::isBusy() const {
	return busyCount.load() > 0 || heavyReqSeq.load() != heavyDoneSeq.load() || pendingState.load() != nullptr || heldPending;
}

void Reelweave::updateBankAtomics() {
	bankCount.store((int) reelPaths.size());
	activeSlotAtomic.store(activeReelSlot);
}

// ---------------------------------------------------------------- jobs (UI side)

void Reelweave::postJob(const Job& job) {
	{
		std::lock_guard<std::mutex> lock(jobMutex);
		jobs.push_back(job);
	}
	jobCv.notify_one();
}

void Reelweave::requestLoad(const std::string& path) {
	Job j;
	j.type = Job::LOAD_FILE;
	j.path = path;
	j.addToBank = true;
	postJob(j);
}

void Reelweave::requestExport(const std::string& path) {
	Job j;
	j.type = Job::EXPORT_FILE;
	j.path = path;
	postJob(j);
}

void Reelweave::requestClear() {
	Job j;
	j.type = Job::CLEAR_REEL;
	postJob(j);
}

void Reelweave::requestFolder(const std::string& path) {
	Job j;
	j.type = Job::SET_FOLDER;
	j.path = path;
	postJob(j);
}

void Reelweave::requestSlot(int slot) {
	Job j;
	j.type = Job::LOAD_SLOT;
	j.slot = slot;
	postJob(j);
}

// ---------------------------------------------------------------- worker

void Reelweave::workerLoop() {
	while (!quit.load()) {
		Job job;
		bool have = false;
		{
			std::unique_lock<std::mutex> lock(jobMutex);
			jobCv.wait_for(lock, std::chrono::milliseconds(20), [&]() { return quit.load() || !jobs.empty(); });
			if (quit.load())
				break;
			if (!jobs.empty()) {
				job = jobs.front();
				jobs.pop_front();
				have = true;
			}
		}
		if (have) {
			busyCount++;
			runJob(job);
			busyCount--;
		}
		pollAudioRequests();
		drainRetired();
	}
}

void Reelweave::publish(ReelState* s, bool clean) {
	if (clean)
		s->savedGeneration = s->generation.load();
	ReelState* old = pendingState.exchange(s);
	// A pending state the audio thread never adopted is still ours to free.
	delete old;
}

void Reelweave::drainRetired() {
	std::lock_guard<std::mutex> lock(stateMutex);
	for (int i = 0; i < RETIRE_SLOTS; ++i) {
		ReelState* r = retired[i].exchange(nullptr);
		delete r;
	}
}

bool Reelweave::snapshotMarkers(ReelState* s, std::vector<int>& markers, int& length, int& selected) {
	for (int attempt = 0; attempt < 50; ++attempt) {
		uint32_t a = s->seq.load(std::memory_order_acquire);
		if (a & 1u) {
			std::this_thread::yield();
			continue;
		}
		int count = std::max(0, std::min((int) SpliceMap::MAX_MARKERS, s->splices.markerCount));
		markers.assign(s->splices.markers.begin(), s->splices.markers.begin() + count);
		length = s->reel.lengthFrames;
		selected = s->splices.selected;
		uint32_t b = s->seq.load(std::memory_order_acquire);
		if (a == b)
			return true;
	}
	return false;
}

bool Reelweave::saveStateToFile(ReelState* s, const std::string& path, std::string& error) {
	std::vector<int> markers;
	int length = 0, selected = 0;
	snapshotMarkers(s, markers, length, selected);
	if (length <= 0) {
		error = "Reel is empty";
		return false;
	}
	std::string tmp = path + ".tmp";
	if (!saveWavReel(tmp, s->reel.samples.data(), length, markers, error))
		return false;
	if (!system::rename(tmp, path)) {
		system::remove(path);
		if (!system::rename(tmp, path)) {
			error = "Could not replace " + path;
			return false;
		}
	}
	return true;
}

bool Reelweave::saveIfDirtyLocked(ReelState* s) {
	if (!s || s->reel.lengthFrames <= 0)
		return false;
	uint32_t gen = s->generation.load();
	if (gen == s->savedGeneration)
		return false;
	std::string path = s->path;
	bool folderMode;
	{
		std::lock_guard<std::mutex> lock(configMutex);
		folderMode = !folderPath.empty();
	}
	if (path.empty() && s->slot >= 0 && !folderMode && !storageDir.empty()) {
		// Bank mode: keep unsaved bank reels in the patch folder instead of losing them.
		system::createDirectories(storageDir);
		path = system::join(storageDir, string::f("bank_%02d.wav", s->slot + 1));
		s->path = path;
		std::lock_guard<std::mutex> lock(configMutex);
		if (s->slot < (int) reelPaths.size())
			reelPaths[s->slot] = path;
	}
	if (path.empty())
		return false;
	std::string error;
	if (!saveStateToFile(s, path, error)) {
		WARN("Reelweave: could not save reel %s: %s", path.c_str(), error.c_str());
		return false;
	}
	s->savedGeneration = gen;
	return true;
}

ReelState* Reelweave::loadFileState(const std::string& path, std::string& error) {
	WavReelData data;
	if (!loadWavReel(path, data, error))
		return nullptr;
	ReelState* ns = makeEmptyState();
	ns->name = system::getFilename(path);
	ns->reel.lengthFrames = std::min(ns->reel.capacityFrames, data.frames);
	size_t samples = std::min((size_t) ns->reel.lengthFrames * 2, data.stereo.size());
	std::copy(data.stereo.begin(), data.stereo.begin() + samples, ns->reel.samples.begin());
	ns->splices.setMarkers(data.cueFrames.data(), (int) data.cueFrames.size(), ns->reel.lengthFrames);
	ns->splices.selected = 0;
	return ns;
}

void Reelweave::applyJsonMarkers(ReelState* s) {
	if (!hasSavedJson)
		return;
	// The patch JSON is autosaved more often than the WAV, so it wins when the
	// lengths agree.
	if (savedLength >= 0 && std::abs(savedLength - s->reel.lengthFrames) <= 1) {
		s->splices.setMarkers(savedMarkers.data(), (int) savedMarkers.size(), s->reel.lengthFrames);
	}
	s->splices.selected = s->splices.clampIndex(savedSelected);
}

void Reelweave::runJob(const Job& job) {
	switch (job.type) {
		case Job::LOAD_FILE: {
			std::string error;
			ReelState* ns = loadFileState(job.path, error);
			if (!ns) {
				WARN("Reelweave: could not load %s: %s", job.path.c_str(), error.c_str());
				return;
			}
			if (job.applyJson)
				applyJsonMarkers(ns);
			if (!job.patchReel) {
				std::lock_guard<std::mutex> lock(configMutex);
				reelPath = job.path;
				if (job.addToBank) {
					auto it = std::find(reelPaths.begin(), reelPaths.end(), job.path);
					if (it != reelPaths.end())
						activeReelSlot = (int) (it - reelPaths.begin());
					else if (reelPaths.size() < 32) {
						reelPaths.push_back(job.path);
						activeReelSlot = (int) reelPaths.size() - 1;
					}
					else {
						activeReelSlot = std::max(0, std::min(31, activeReelSlot));
						reelPaths[activeReelSlot] = job.path;
					}
				}
				ns->path = folderPath.empty() ? "" : job.path;
				ns->slot = activeReelSlot;
				updateBankAtomics();
			}
			else {
				std::lock_guard<std::mutex> lock(configMutex);
				ns->slot = activeReelSlot;
				if (!folderPath.empty() && activeReelSlot >= 0 && activeReelSlot < (int) reelPaths.size())
					ns->path = reelPaths[activeReelSlot];
			}
			publish(ns);
			break;
		}
		case Job::EXPORT_FILE: {
			std::string error;
			bool ok;
			{
				std::lock_guard<std::mutex> lock(stateMutex);
				ReelState* s = currentState.load();
				ok = s && saveStateToFile(s, job.path, error);
			}
			if (!ok) {
				WARN("Reelweave: could not export %s: %s", job.path.c_str(), error.c_str());
				return;
			}
			std::lock_guard<std::mutex> lock(configMutex);
			reelPath = job.path;
			if (std::find(reelPaths.begin(), reelPaths.end(), job.path) == reelPaths.end() && reelPaths.size() < 32) {
				reelPaths.push_back(job.path);
				activeReelSlot = (int) reelPaths.size() - 1;
			}
			updateBankAtomics();
			break;
		}
		case Job::CLEAR_REEL: {
			ReelState* ns = makeEmptyState();
			{
				std::lock_guard<std::mutex> lock(stateMutex);
				ReelState* s = currentState.load();
				if (s) {
					ns->path = s->path;
					ns->slot = s->slot;
				}
			}
			publish(ns);
			break;
		}
		case Job::APPLY_MARKERS: {
			ReelState* ns;
			{
				std::lock_guard<std::mutex> lock(stateMutex);
				ns = copyState(currentState.load());
			}
			applyJsonMarkers(ns);
			publish(ns);
			break;
		}
		case Job::SET_FOLDER: {
			{
				std::lock_guard<std::mutex> lock(stateMutex);
				saveIfDirtyLocked(currentState.load());
			}
			std::vector<std::string> files = scanFolder(job.path);
			{
				std::lock_guard<std::mutex> lock(configMutex);
				folderPath = job.path;
				reelPaths = files;
				activeReelSlot = 0;
				updateBankAtomics();
			}
			readOptionsFile(job.path);
			switchToSlot(0, false, true);
			break;
		}
		case Job::LOAD_SLOT:
			switchToSlot(job.slot, true, true);
			break;
		case Job::DELETE_SLOT:
			deleteSlot(job.slot);
			break;
	}
}

void Reelweave::switchToSlot(int slot, bool saveOutgoing, bool commitNew) {
	if (saveOutgoing) {
		std::lock_guard<std::mutex> lock(stateMutex);
		saveIfDirtyLocked(currentState.load());
	}
	std::string path;
	bool isNew;
	{
		std::lock_guard<std::mutex> lock(configMutex);
		slot = std::max(0, std::min((int) reelPaths.size(), slot));
		isNew = slot >= (int) reelPaths.size();
		if (!isNew)
			path = reelPaths[slot];
		if (isNew && commitNew && reelPaths.size() < 32) {
			std::string np = folderPath.empty() ? "" : newFolderReelPath();
			reelPaths.push_back(np);
			path = np;
		}
		activeReelSlot = slot;
		updateBankAtomics();
	}
	ReelState* ns = nullptr;
	if (!path.empty() && system::isFile(path)) {
		std::string error;
		ns = loadFileState(path, error);
		if (!ns)
			WARN("Reelweave: could not load %s: %s", path.c_str(), error.c_str());
	}
	if (!ns) {
		ns = makeEmptyState();
		ns->name = "New reel";
	}
	ns->path = folderPath.empty() ? (path.empty() ? "" : path) : (path.empty() ? newFolderReelPath() : path);
	ns->slot = slot;
	{
		std::lock_guard<std::mutex> lock(configMutex);
		if (!path.empty())
			reelPath = path;
	}
	publish(ns);
}

void Reelweave::deleteSlot(int slot) {
	bool empty;
	{
		std::lock_guard<std::mutex> lock(configMutex);
		if (slot < 0 || slot >= (int) reelPaths.size())
			return;
		std::string path = reelPaths[slot];
		if (!folderPath.empty() && !path.empty() && system::isFile(path)) {
			// Keep a backup instead of destroying the file outright.
			std::string backup = path + ".deleted";
			system::remove(backup);
			system::rename(path, backup);
		}
		reelPaths.erase(reelPaths.begin() + slot);
		empty = reelPaths.empty();
		updateBankAtomics();
	}
	{
		// The deleted reel must not be autosaved back.
		std::lock_guard<std::mutex> lock(stateMutex);
		ReelState* s = currentState.load();
		if (s)
			s->savedGeneration = s->generation.load();
	}
	if (empty) {
		forceExitReelMode.store(true);
		switchToSlot(0, false, true);
	}
	else {
		switchToSlot(std::min(slot, (int) reelPaths.size() - 1), false, false);
	}
	workerLoadedSel = activeReelSlot;
}

void Reelweave::pollAudioRequests() {
	// Heavy edits requested by the panel gestures run here, on a copy.
	uint32_t seq = heavyReqSeq.load();
	if (seq != workerHeavySeen) {
		workerHeavySeen = seq;
		int type = heavyReqType.load();
		int splice = heavyReqSplice.load();
		busyCount++;
		ReelState* ns;
		{
			std::lock_guard<std::mutex> lock(stateMutex);
			ns = copyState(currentState.load());
		}
		if (type == TapeEngine::HEAVY_DELETE_SPLICE_AUDIO) {
			ns->splices.selected = ns->splices.clampIndex(splice);
			ns->splices.deleteSpliceAudio(ns->reel);
		}
		else if (type == TapeEngine::HEAVY_CLEAR_REEL) {
			ns->reel.clear();
			ns->splices.clear();
		}
		ns->generation.fetch_add(1);
		publish(ns, false); // still needs saving to its file
		heavyDoneSeq.store(seq);
		busyCount--;
	}

	// Reel Mode browsing: debounced previews, commit on exit, deletes.
	bool rm = reelModeAtomic.load();
	int sel = reelSelectAtomic.load();
	double now = nowSeconds();
	if (rm && !workerReelMode) {
		workerReelMode = true;
		workerLastSel = sel;
		workerLoadedSel = activeSlotAtomic.load();
		workerSelTime = now;
	}
	if (rm) {
		if (sel != workerLastSel) {
			workerLastSel = sel;
			workerSelTime = now;
		}
		if (sel != workerLoadedSel && now - workerSelTime > 0.15) {
			switchToSlot(sel, true, false);
			workerLoadedSel = sel;
		}
		uint32_t del = reelDeleteSeq.load();
		if (del != workerDeleteSeen) {
			workerDeleteSeen = del;
			deleteSlot(workerLoadedSel);
		}
	}
	else if (workerReelMode) {
		workerReelMode = false;
		bool created = false;
		std::string np;
		int slot = 0;
		{
			std::lock_guard<std::mutex> lock(configMutex);
			if (workerLoadedSel >= (int) reelPaths.size() && reelPaths.size() < 32) {
				// Leaving Reel Mode on the NEW slot creates the reel.
				np = folderPath.empty() ? "" : newFolderReelPath();
				reelPaths.push_back(np);
				activeReelSlot = (int) reelPaths.size() - 1;
				slot = activeReelSlot;
				created = true;
			}
			updateBankAtomics();
		}
		if (created) {
			std::lock_guard<std::mutex> slock(stateMutex);
			ReelState* s = currentState.load();
			if (s) {
				s->path = np;
				s->slot = slot;
			}
		}
		workerDeleteSeen = reelDeleteSeq.load();
	}
	else {
		workerDeleteSeen = reelDeleteSeq.load();
	}
}

// ---------------------------------------------------------------- folders

std::vector<std::string> Reelweave::scanFolder(const std::string& dir) {
	std::vector<std::string> files;
	for (const char* c = FOLDER_NAMES; *c; ++c) {
		std::string p = system::join(dir, string::f("mg%c.wav", *c));
		if (system::isFile(p))
			files.push_back(p);
	}
	return files;
}

std::string Reelweave::newFolderReelPath() {
	// configMutex must be held. NEW takes the first unused name.
	if (folderPath.empty())
		return "";
	for (const char* c = FOLDER_NAMES; *c; ++c) {
		std::string p = system::join(folderPath, string::f("mg%c.wav", *c));
		if (system::isFile(p))
			continue;
		if (std::find(reelPaths.begin(), reelPaths.end(), p) != reelPaths.end())
			continue;
		return p;
	}
	return "";
}

void Reelweave::readOptionsFile(const std::string& dir) {
	std::string path = system::join(dir, "options.txt");
	FILE* f = std::fopen(path.c_str(), "r");
	if (!f)
		return;
	char line[256];
	TapeOptions o = options;
	while (std::fgets(line, sizeof(line), f)) {
		char code[8] = {};
		float v = 0.f;
		if (std::sscanf(line, "%7s %f", code, &v) != 2)
			continue;
		std::string k = code;
		int iv = (int) std::lround(v);
		if (k == "vsop") o.vsop = clamp(iv, 0, 2);
		else if (k == "inop") o.inop = clamp(iv, 0, 1);
		else if (k == "pmin") o.pmin = clamp(iv, 0, 1);
		else if (k == "omod") o.omod = clamp(iv, 0, 1);
		else if (k == "gnsm") o.gnsm = clamp(iv, 0, 1);
		else if (k == "rsop") o.rsop = clamp(iv, 0, 1);
		else if (k == "pmod") o.pmod = clamp(iv, 0, 2);
		else if (k == "ckop") o.ckop = clamp(iv, 0, 2);
		else if (k == "cvop") o.cvop = clamp(iv, 0, 1);
		else if (k == "mcr1") o.mcr[0] = clamp(v, -16.f, 16.f);
		else if (k == "mcr2") o.mcr[1] = clamp(v, -16.f, 16.f);
		else if (k == "mcr3") o.mcr[2] = clamp(v, -16.f, 16.f);
	}
	std::fclose(f);
	options = o;
}

void Reelweave::writeOptionsFile() {
	std::string dir;
	{
		std::lock_guard<std::mutex> lock(configMutex);
		dir = folderPath;
	}
	if (dir.empty())
		return;
	std::string path = system::join(dir, "options.txt");
	// Preserve unknown and header lines, rewrite the option lines.
	std::vector<std::string> lines;
	if (FILE* f = std::fopen(path.c_str(), "r")) {
		char line[256];
		while (std::fgets(line, sizeof(line), f))
			lines.push_back(line);
		std::fclose(f);
	}
	const TapeOptions& o = options;
	struct Entry {
		const char* code;
		std::string value;
	};
	Entry entries[] = {
		{"vsop", string::f("%d", o.vsop)}, {"inop", string::f("%d", o.inop)}, {"pmin", string::f("%d", o.pmin)},
		{"omod", string::f("%d", o.omod)}, {"gnsm", string::f("%d", o.gnsm)}, {"rsop", string::f("%d", o.rsop)},
		{"pmod", string::f("%d", o.pmod)}, {"ckop", string::f("%d", o.ckop)}, {"cvop", string::f("%d", o.cvop)},
		{"mcr1", string::f("%.5f", o.mcr[0])}, {"mcr2", string::f("%.5f", o.mcr[1])}, {"mcr3", string::f("%.5f", o.mcr[2])},
	};
	bool written[12] = {};
	for (std::string& l : lines) {
		char code[8] = {};
		float v;
		if (std::sscanf(l.c_str(), "%7s %f", code, &v) != 2)
			continue;
		for (int i = 0; i < 12; ++i) {
			if (std::string(code) == entries[i].code) {
				l = std::string(entries[i].code) + " " + entries[i].value + "\n";
				written[i] = true;
			}
		}
	}
	for (int i = 0; i < 12; ++i)
		if (!written[i])
			lines.push_back(std::string(entries[i].code) + " " + entries[i].value + "\n");
	if (FILE* f = std::fopen(path.c_str(), "w")) {
		for (const std::string& l : lines)
			std::fputs(l.c_str(), f);
		std::fclose(f);
	}
}

// ---------------------------------------------------------------- persistence

void Reelweave::onSave(const SaveEvent& e) {
	std::lock_guard<std::mutex> lock(stateMutex);
	ReelState* s = currentState.load();
	if (!s)
		return;
	try {
		std::string dir = createPatchStorageDirectory();
		storageDir = dir;
		std::string path = system::join(dir, "reel.wav");
		if (!embedAudio || s->reel.lengthFrames <= 0) {
			system::remove(path);
		}
		else {
			// Skip the rewrite when nothing changed since the last save.
			uint32_t gen = s->generation.load();
			if (gen != lastSavedGeneration || !system::isFile(path)) {
				std::string error;
				if (saveStateToFile(s, path, error))
					lastSavedGeneration = gen;
				else
					WARN("Reelweave: could not save patch audio: %s", error.c_str());
			}
		}
	}
	catch (Exception& ex) {
		WARN("Reelweave: patch storage unavailable: %s", ex.what());
	}
	// Folder reels behave like a card: always saved.
	bool folderMode;
	{
		std::lock_guard<std::mutex> clock(configMutex);
		folderMode = !folderPath.empty();
	}
	if (folderMode)
		saveIfDirtyLocked(s);
}

json_t* Reelweave::dataToJson() {
	json_t* rootJ = json_object();
	json_object_set_new(rootJ, "schema", json_integer(2));
	{
		std::lock_guard<std::mutex> lock(stateMutex);
		ReelState* s = currentState.load();
		if (s) {
			std::vector<int> markers;
			int length = 0, selected = 0;
			snapshotMarkers(s, markers, length, selected);
			json_object_set_new(rootJ, "length", json_integer(length));
			json_object_set_new(rootJ, "sampleRate", json_integer(ReelBuffer::RATE));
			json_object_set_new(rootJ, "selected", json_integer(engine.currentSplice));
			json_t* markersJ = json_array();
			for (int m : markers)
				json_array_append_new(markersJ, json_integer(m));
			json_object_set_new(rootJ, "markers", markersJ);
		}
	}
	json_object_set_new(rootJ, "embedAudio", json_boolean(embedAudio));
	json_object_set_new(rootJ, "inputOnly", json_boolean(inputOnly));
	json_object_set_new(rootJ, "inputGainStep", json_integer(inputGainStep));
	json_object_set_new(rootJ, "seamMs", json_integer(seamMs));
	{
		std::lock_guard<std::mutex> lock(configMutex);
		json_object_set_new(rootJ, "reelPath", json_string(reelPath.c_str()));
		json_object_set_new(rootJ, "folderPath", json_string(folderPath.c_str()));
		json_object_set_new(rootJ, "activeReelSlot", json_integer(activeReelSlot));
		json_t* bankJ = json_array();
		for (const std::string& p : reelPaths)
			json_array_append_new(bankJ, json_string(p.c_str()));
		json_object_set_new(rootJ, "reelBank", bankJ);
	}
	json_t* optJ = json_object();
	json_object_set_new(optJ, "vsop", json_integer(options.vsop));
	json_object_set_new(optJ, "inop", json_integer(options.inop));
	json_object_set_new(optJ, "pmin", json_integer(options.pmin));
	json_object_set_new(optJ, "omod", json_integer(options.omod));
	json_object_set_new(optJ, "gnsm", json_integer(options.gnsm));
	json_object_set_new(optJ, "rsop", json_integer(options.rsop));
	json_object_set_new(optJ, "pmod", json_integer(options.pmod));
	json_object_set_new(optJ, "ckop", json_integer(options.ckop));
	json_object_set_new(optJ, "cvop", json_integer(options.cvop));
	json_object_set_new(optJ, "mcr1", json_real(options.mcr[0]));
	json_object_set_new(optJ, "mcr2", json_real(options.mcr[1]));
	json_object_set_new(optJ, "mcr3", json_real(options.mcr[2]));
	json_object_set_new(optJ, "splitStaysLeft", json_boolean(options.splitStaysLeft));
	json_object_set_new(rootJ, "options", optJ);
	return rootJ;
}

void Reelweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateParam(this, WILD_PARAM, rootJ, 0.f);
	migrateParam(this, ORGANIZE_ATT_PARAM, rootJ, 1.f); // the CV used to be fixed at 100 %
}

void Reelweave::dataFromJson(json_t* rootJ) {
	auto str = [](json_t* j) -> std::string {
		const char* s = j ? json_string_value(j) : nullptr;
		return s ? std::string(s) : std::string();
	};

	// Patches and presets from before schema 2 used a different Vari-Speed and
	// Morph taper. Move their knobs so the landmarks (stop, unity, seamless,
	// time-stretch threshold) land where they were.
	if (!json_object_get(rootJ, "schema")) {
		auto remap = [](float x, const float* from, const float* to, int n) {
			x = clamp(x, 0.f, 1.f);
			for (int i = 1; i < n; ++i) {
				if (x <= from[i]) {
					float t = (x - from[i - 1]) / std::max(1e-6f, from[i] - from[i - 1]);
					return to[i - 1] + (to[i] - to[i - 1]) * t;
				}
			}
			return to[n - 1];
		};
		const float variFrom[5] = {0.f, 0.5f - 75.f / 270.f, 0.5f, 0.5f + 75.f / 270.f, 1.f};
		const float variTo[5] = {0.f, VariSpeedMap::unityReverse(), 0.5f, VariSpeedMap::unityForward(), 1.f};
		const float morphFrom[4] = {0.f, 0.25f, 0.5f, 1.f};
		const float morphTo[4] = {0.f, MorphMap::seamless(), MorphMap::X(-30.f), 1.f};
		params[VARI_PARAM].setValue(remap(params[VARI_PARAM].getValue(), variFrom, variTo, 5));
		params[MORPH_PARAM].setValue(remap(params[MORPH_PARAM].getValue(), morphFrom, morphTo, 4));
	}
	if (json_t* j = json_object_get(rootJ, "embedAudio"))
		embedAudio = json_boolean_value(j);
	if (json_t* j = json_object_get(rootJ, "inputOnly"))
		inputOnly = json_boolean_value(j);
	if (json_t* j = json_object_get(rootJ, "inputGainStep"))
		inputGainStep = clamp((int) json_integer_value(j), 0, 3);
	if (json_t* j = json_object_get(rootJ, "seamMs"))
		seamMs = clamp((int) json_integer_value(j), 1, 50);

	{
		// Only keys that are present change the configuration (presets carry none).
		std::lock_guard<std::mutex> lock(configMutex);
		if (json_t* j = json_object_get(rootJ, "reelPath"))
			reelPath = str(j);
		if (json_t* j = json_object_get(rootJ, "folderPath"))
			folderPath = str(j);
		if (json_t* bankJ = json_object_get(rootJ, "reelBank")) {
			reelPaths.clear();
			size_t i;
			json_t* v;
			json_array_foreach(bankJ, i, v) {
				if (reelPaths.size() < 32)
					reelPaths.push_back(str(v));
			}
		}
		if (json_t* activeJ = json_object_get(rootJ, "activeReelSlot"))
			activeReelSlot = (int) json_integer_value(activeJ);
		activeReelSlot = clamp(activeReelSlot, -1, std::max(0, (int) reelPaths.size()));
		updateBankAtomics();
	}

	if (json_t* optJ = json_object_get(rootJ, "options")) {
		auto geti = [&](const char* k, int lo, int hi, int& dst) {
			if (json_t* j = json_object_get(optJ, k))
				dst = clamp((int) json_integer_value(j), lo, hi);
		};
		geti("vsop", 0, 2, options.vsop);
		geti("inop", 0, 1, options.inop);
		geti("pmin", 0, 1, options.pmin);
		geti("omod", 0, 1, options.omod);
		geti("gnsm", 0, 1, options.gnsm);
		geti("rsop", 0, 1, options.rsop);
		geti("pmod", 0, 2, options.pmod);
		geti("ckop", 0, 2, options.ckop);
		geti("cvop", 0, 1, options.cvop);
		const char* mk[3] = {"mcr1", "mcr2", "mcr3"};
		for (int i = 0; i < 3; ++i)
			if (json_t* j = json_object_get(optJ, mk[i]))
				options.mcr[i] = clamp((float) json_number_value(j), -16.f, 16.f);
		if (json_t* j = json_object_get(optJ, "splitStaysLeft"))
			options.splitStaysLeft = json_boolean_value(j);
	}

	// Splice markers: applied once the reel has loaded (on the worker).
	if (!json_object_get(rootJ, "markers") && !json_object_get(rootJ, "length"))
		return; // nothing about the reel itself (e.g. a preset)
	savedMarkers.clear();
	double scale = 1.0;
	if (json_t* rateJ = json_object_get(rootJ, "sampleRate")) {
		int rate = (int) json_integer_value(rateJ);
		if (rate > 0)
			scale = (double) ReelBuffer::RATE / rate; // older patches stored engine-rate frames
	}
	if (json_t* markersJ = json_object_get(rootJ, "markers")) {
		size_t i;
		json_t* v;
		json_array_foreach(markersJ, i, v)
			savedMarkers.push_back((int) std::llround(json_integer_value(v) * scale));
	}
	json_t* selectedJ = json_object_get(rootJ, "selected");
	savedSelected = selectedJ ? (int) json_integer_value(selectedJ) : 0;
	json_t* lengthJ = json_object_get(rootJ, "length");
	savedLength = lengthJ ? (int) std::llround(json_integer_value(lengthJ) * scale) : -1;
	hasSavedJson = true;

	if (added) {
		// Preset load / undo on a live module.
		Job job;
		job.applyJson = true;
		std::string path;
		{
			std::lock_guard<std::mutex> lock(configMutex);
			path = reelPath;
		}
		if (!embedAudio && !path.empty()) {
			job.type = Job::LOAD_FILE;
			job.path = path;
		}
		else {
			job.type = Job::APPLY_MARKERS;
		}
		postJob(job);
	}
}

// ---------------------------------------------------------------- audio

void Reelweave::publishSnapshot(const TapeIO& out) {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	UiSnapshot& s = snapshots[next];
	const TapeStatus& st = engine.status;
	s.splice = st.splice;
	s.spliceCount = st.spliceCount;
	s.playhead = st.playhead;
	s.geneStart = st.geneStart;
	s.geneLength = st.geneLength;
	s.speed = st.speed;
	s.morphDensity = st.morphDensity;
	s.cvOut = engine.cvOut;
	s.recording = st.recording;
	s.playing = st.playing;
	s.armed = st.recordArmed;
	s.clockConnected = st.clockConnected;
	s.inputOnly = st.inputOnly;
	s.activeVoices = st.activeVoices;
	s.inputGainStep = inputGainStep;
	s.seamMs = seamMs;
	s.reelMode = st.reelMode;
	s.reelSelect = st.reelSelect;
	s.reelBankCount = st.reelBankCount;
	s.activeReelSlot = activeSlotAtomic.load();
	s.timeStretch = st.timeStretch;
	s.stretchFactor = st.stretchFactor;
	s.busy = isBusy();
	s.reelFull = st.reelFull;
	s.deleteLocked = st.deleteLocked;
	s.folderMode = !folderPath.empty();
	s.audioL = out.audioL;
	s.audioR = out.audioR;
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Reelweave::process(const ProcessArgs& args) {
	// Adopt a freshly loaded/edited reel. The outgoing one goes to a retire slot
	// for the worker to free; it is never dropped or freed here.
	if (!heldPending)
		heldPending = pendingState.exchange(nullptr);
	if (heldPending) {
		ReelState* old = currentState.load();
		bool placed = old == nullptr;
		for (int i = 0; i < RETIRE_SLOTS && !placed; ++i) {
			ReelState* expected = nullptr;
			if (retired[i].compare_exchange_strong(expected, old))
				placed = true;
		}
		if (placed) {
			currentState.store(heldPending);
			heldPending = nullptr;
		}
	}
	if (forceExitReelMode.exchange(false))
		engine.reelMode = false;

	ReelState* s = currentState.load();
	if (s != engine.state)
		engine.setState(s);

	TapeControls c;
	c.sos = params[SOS_PARAM].getValue();
	c.gene = params[GENE_PARAM].getValue();
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);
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
	c.organizeCv = inputs[ORGANIZE_CV_INPUT].getVoltage() * params[ORGANIZE_ATT_PARAM].getValue();

	c.recButton = params[REC_BUTTON_PARAM].getValue() > 0.5f;
	c.spliceButton = params[SPLICE_BUTTON_PARAM].getValue() > 0.5f;
	c.shiftButton = params[SHIFT_BUTTON_PARAM].getValue() > 0.5f;

	// Gate inputs: levels with 1.0 / 2.5 V hysteresis; the engine finds edges.
	clockTrigger.process(inputs[CLOCK_INPUT].getVoltage(), 1.f, 2.5f);
	recTrigger.process(inputs[REC_INPUT].getVoltage(), 1.f, 2.5f);
	spliceTrigger.process(inputs[SPLICE_INPUT].getVoltage(), 1.f, 2.5f);
	shiftTrigger.process(inputs[SHIFT_INPUT].getVoltage(), 1.f, 2.5f);
	playTrigger.process(inputs[PLAY_INPUT].getVoltage(), 1.f, 2.5f);
	c.clockGate = clockTrigger.isHigh();
	c.recGate = inputs[REC_INPUT].isConnected() && recTrigger.isHigh();
	c.spliceGate = inputs[SPLICE_INPUT].isConnected() && spliceTrigger.isHigh();
	c.shiftGate = inputs[SHIFT_INPUT].isConnected() && shiftTrigger.isHigh();
	c.playGate = !c.playConnected || playTrigger.isHigh();

	c.inputGainDb = inputGainDb();
	c.inputOnly = inputOnly;
	c.busy = isBusy();
	engine.fadeSeconds = seamMs * 0.001f;
	engine.opt = options;
	c.reelBankCount = bankCount.load();
	c.activeReelSlot = activeSlotAtomic.load();

	TapeIO in;
	bool lConn = inputs[AUDIO_L_INPUT].isConnected();
	bool rConn = inputs[AUDIO_R_INPUT].isConnected();
	if (options.pmin == 1 && !lConn && rConn) {
		// pmin: the right input modulates the play position instead of being audio.
		c.positionCv = inputs[AUDIO_R_INPUT].getVoltage();
	}
	else {
		in.audioL = inputs[AUDIO_L_INPUT].getVoltageSum() / 5.f;
		in.audioR = rConn ? inputs[AUDIO_R_INPUT].getVoltageSum() / 5.f : in.audioL;
		if (!lConn && rConn)
			in.audioL = in.audioR;
	}

	TapeIO out;
	engine.process(c, in, out, args.sampleTime);

	// Requests for the worker.
	const TapeStatus& st = engine.status;
	if (st.heavyRequest != lastHeavySeen) {
		lastHeavySeen = st.heavyRequest;
		heavyReqType.store(st.heavyType);
		heavyReqSplice.store(st.heavySplice);
		heavyReqSeq.fetch_add(1);
	}
	reelModeAtomic.store(st.reelMode);
	reelSelectAtomic.store(st.reelSelect);
	if (st.reelDeleteRequest != lastReelDeleteSeen) {
		lastReelDeleteSeen = st.reelDeleteRequest;
		reelDeleteSeq.fetch_add(1);
	}
	if (st.inputGainCycleRequest != lastGainCycleRequest) {
		lastGainCycleRequest = st.inputGainCycleRequest;
		inputGainStep = (inputGainStep + 1) % 4;
	}

	outputs[AUDIO_L_OUTPUT].setVoltage(out.audioL * 5.f);
	outputs[AUDIO_R_OUTPUT].setVoltage(out.audioR * 5.f);
	outputs[CV_OUTPUT].setVoltage(clamp(engine.cvOut, 0.f, 8.f));
	bool eosg = engine.eosgTimer > 0.f && engine.eosgGap <= 0.f;
	outputs[EOSG_OUTPUT].setVoltage(eosg ? 10.f : 0.f);
	if (eosg)
		splicePulse = 0.05f;

	if (++lightCounter >= 32) {
		float lt = args.sampleTime * 32.f;
		lightCounter = 0;
		flashTime += lt;
		if (flashTime > 1000.f)
			flashTime -= 1000.f;
		auto flash = [&](float hz) { return std::fmod(flashTime * hz, 1.f) < 0.5f ? 1.f : 0.f; };
		float rec = 0.f;
		if (st.reelFull)
			rec = flash(8.f);
		else if (st.recording)
			rec = 1.f;
		else if (st.recordArmed)
			rec = flash(3.5f);
		lights[REC_LIGHT].setBrightness(rec);
		splicePulse = std::max(0.f, splicePulse - lt);
		lights[SPLICE_LIGHT].setBrightness(splicePulse > 0.f ? 1.f : 0.f);
		lights[SHIFT_LIGHT].setBrightness(c.busy ? flash(4.f) : (st.deleteLocked ? 0.25f : 0.f));
	}

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot(out);
	}
}

Model* modelReelweave = createModel<Reelweave, ReelweaveWidget>("Reelweave");

} // namespace tapefield
