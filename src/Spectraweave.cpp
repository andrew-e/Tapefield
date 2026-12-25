#include "Spectraweave.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "io/SpectralArrayWav.hpp"
#include "plugin.hpp"
#include "ui/SpectraweaveWidget.hpp"

namespace tapefield {

namespace {
int sideOf(ParamQuantity* pq, int bId) {
	return pq->paramId >= bId ? 1 : 0;
}

Spectraweave* moduleOf(ParamQuantity* pq) {
	return dynamic_cast<Spectraweave*>(pq->module);
}

struct FreqQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Spectraweave* m = moduleOf(this);
		if (m && paramId == Spectraweave::FREQ_B_PARAM && m->engine.followMode != SPECTRAL_FOLLOW_OFF)
			return string::f("%+.2f oct from A", (getValue() - 0.5f) * 8.f);
		return string::f("%.2f Hz", SpectralEngine::noteToHz(getValue(), 0.f, 0.f));
	}
};

struct SlideQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Spectraweave* m = moduleOf(this);
		int side = sideOf(this, Spectraweave::FREQ_B_PARAM);
		int mode = m ? m->engine.mode[side] : SPECTRAL_ARRAY;
		float v = getValue();
		switch (mode) {
			case SPECTRAL_LIVE: return string::f("analysis %.1f Hz", SpectralEngine::noteToHz(v, 0.f, 0.f));
			case SPECTRAL_ARRAY: {
				int count = m ? m->engine.status.arrayCount[side] : 0;
				if (count > 1)
					return string::f("position %.0f of %d", 1.f + v * (float) (count - 1), count);
				return string::f("position %.0f%%", v * 100.f);
			}
			case SPECTRAL_NOISE: return string::f("noise low-pass %.0f Hz", 20.f * std::exp2(10.f * v));
			default: return string::f("feedback %.0f%%", v * 100.f);
		}
	}
};

struct FocusQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Spectraweave* m = moduleOf(this);
		int side = sideOf(this, Spectraweave::FREQ_B_PARAM);
		int mode = m ? m->engine.mode[side] : SPECTRAL_ARRAY;
		float v = getValue();
		switch (mode) {
			case SPECTRAL_LIVE: return string::f("band width %.2f x", SpectralEngine::ANALYSIS_BW_MIN * std::exp2(SpectralEngine::ANALYSIS_BW_OCT * v));
			case SPECTRAL_ARRAY:
				if (m && m->engine.fineScan[side]) {
					int count = std::max(1, m->engine.status.arrayCount[side]);
					return string::f("fine position %+.1f spectra", (v - 0.5f) * std::sqrt((float) count));
				}
				return string::f("contrast %.2f (1.00 at noon)", std::exp2((0.5f - v) * 2.f));
			case SPECTRAL_NOISE: return string::f("noise high-pass %.0f Hz", 20.f * std::exp2(10.f * v));
			default: return string::f("modulator ratio %.2f", 1.f + 15.f * v * v);
		}
	}
};

struct InQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		Spectraweave* m = moduleOf(this);
		int side = sideOf(this, Spectraweave::FREQ_B_PARAM);
		int mode = m ? m->engine.mode[side] : SPECTRAL_ARRAY;
		float v = getValue();
		bool patched = m && m->inputs[side == 0 ? Spectraweave::IN_A_INPUT : Spectraweave::IN_B_INPUT].isConnected();
		if (mode == SPECTRAL_LIVE) {
			float g = SpectralEngine::liveGain(v);
			return g <= 1e-4f ? "input -inf dB" : string::f("input %+.1f dB", 20.f * std::log10(g));
		}
		if (patched)
			return string::f("Even CV x %.0f%% (1 V/oct at full)", v * 100.f);
		return string::f("Even %+.2f oct", SpectralEngine::evenDetune(mode, v, 0.f, false));
	}
};

inline float softLimit(float v) {
	// Transparent to 8 V, then a gentle shoulder towards 11 V.
	float a = std::fabs(v);
	if (a <= 8.f)
		return v;
	float y = 8.f + 3.f * std::tanh((a - 8.f) / 3.f);
	return v < 0.f ? -y : y;
}
} // namespace

Spectraweave::Spectraweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam<FreqQuantity>(FREQ_A_PARAM, 0.f, 1.f, 0.5f, "Frequency A");
	configParam(FINE_A_PARAM, -1.f, 1.f, 0.f, "Fine tune A", " cents", 0.f, 100.f);
	configParam<SlideQuantity>(SLIDE_A_PARAM, 0.f, 1.f, 0.5f, "Slide A");
	configParam(SLIDE_ATT_A_PARAM, -1.f, 1.f, 1.f, "Slide A CV amount", "%", 0.f, 100.f);
	configParam(PARTIALS_A_PARAM, 0.f, 1.f, 1.f, "Partials A", "%", 0.f, 100.f);
	configParam(PARTIALS_ATT_A_PARAM, -1.f, 1.f, 1.f, "Partials A CV amount", "%", 0.f, 100.f);
	configParam<FocusQuantity>(FOCUS_A_PARAM, 0.f, 1.f, 0.5f, "Focus A");
	configParam(FOCUS_ATT_A_PARAM, -1.f, 1.f, 1.f, "Focus A CV amount", "%", 0.f, 100.f);
	configParam<InQuantity>(IN_A_PARAM, 0.f, 1.f, 0.f, "In A");

	configParam<FreqQuantity>(FREQ_B_PARAM, 0.f, 1.f, 0.5f, "Frequency B");
	configParam(FINE_B_PARAM, -1.f, 1.f, 0.f, "Fine tune B", " cents", 0.f, 100.f);
	configParam<SlideQuantity>(SLIDE_B_PARAM, 0.f, 1.f, 0.5f, "Slide B");
	configParam(SLIDE_ATT_B_PARAM, -1.f, 1.f, 1.f, "Slide B CV amount", "%", 0.f, 100.f);
	configParam(PARTIALS_B_PARAM, 0.f, 1.f, 1.f, "Partials B", "%", 0.f, 100.f);
	configParam(PARTIALS_ATT_B_PARAM, -1.f, 1.f, 1.f, "Partials B CV amount", "%", 0.f, 100.f);
	configParam<FocusQuantity>(FOCUS_B_PARAM, 0.f, 1.f, 0.5f, "Focus B");
	configParam(FOCUS_ATT_B_PARAM, -1.f, 1.f, 1.f, "Focus B CV amount", "%", 0.f, 100.f);
	configParam<InQuantity>(IN_B_PARAM, 0.f, 1.f, 0.f, "In B");

	configParam(FM_A_PARAM, 0.f, 1.f, 0.f, "FM index A (B core to A)", "%", 0.f, 100.f);
	configParam(FM_A_ATT_PARAM, -1.f, 1.f, 1.f, "FM index A CV amount", "%", 0.f, 100.f);
	configParam(FM_B_PARAM, 0.f, 1.f, 0.f, "FM index B (A core to B)", "%", 0.f, 100.f);

	configButton(MODE_A_PARAM, "Side A mode (Live / Array / Noise / Chaos)");
	configButton(SHIFT_A_PARAM, "Side A shift / clock");
	configButton(MODE_B_PARAM, "Side B mode (Live / Array / Noise / Chaos)");
	configButton(SHIFT_B_PARAM, "Side B shift / clock");
	configButton(FOLLOW_PARAM, "Follow / Sync");

	configInput(VOCT_A_INPUT, "Side A 1V/oct");
	configInput(SLIDE_CV_A_INPUT, "Side A Slide CV");
	configInput(PARTIALS_CV_A_INPUT, "Side A Partials CV");
	configInput(FOCUS_CV_A_INPUT, "Side A Focus CV");
	configInput(IN_A_INPUT, "Side A In (audio in Live; Even pitch CV otherwise)");
	configInput(CLOCK_A_INPUT, "Side A clock");
	configInput(VOCT_B_INPUT, "Side B 1V/oct (offset from A under Follow)");
	configInput(SLIDE_CV_B_INPUT, "Side B Slide CV");
	configInput(PARTIALS_CV_B_INPUT, "Side B Partials CV");
	configInput(FOCUS_CV_B_INPUT, "Side B Focus CV");
	configInput(IN_B_INPUT, "Side B In (audio in Live; Even pitch CV otherwise)");
	configInput(CLOCK_B_INPUT, "Side B clock");
	configInput(FM_A_CV_INPUT, "FM index A CV");
	configInput(FM_B_CV_INPUT, "FM index B CV (scaled by the FM B knob)");

	configOutput(SINE_A_OUTPUT, "Side A sine");
	configOutput(SUB_A_OUTPUT, "Side A Sub/CV");
	configOutput(ODD_A_OUTPUT, "Side A odd harmonics (plus Even if Even is unpatched)");
	configOutput(EVEN_A_OUTPUT, "Side A even harmonics");
	configOutput(SINE_B_OUTPUT, "Side B sine");
	configOutput(SUB_B_OUTPUT, "Side B Sub/CV");
	configOutput(ODD_B_OUTPUT, "Side B odd harmonics (plus Even if Even is unpatched)");
	configOutput(EVEN_B_OUTPUT, "Side B even harmonics");

	configLight(MODE_A_LIGHT, "Side A mode (off in Live; flashes while capturing)");
	configLight(SHIFT_A_LIGHT, "Side A shift / low frequency");
	configLight(MODE_B_LIGHT, "Side B mode (off in Live; flashes while capturing)");
	configLight(SHIFT_B_LIGHT, "Side B shift / low frequency");
	configLight(FOLLOW_LIGHT, "Follow (on) / Sync (flashing)");

	for (int s = 0; s < 2; ++s) {
		const int o = s == 0 ? 0 : FREQ_B_PARAM - FREQ_A_PARAM;
		getParamQuantity(SLIDE_A_PARAM + o)->description =
			"Live: analysis fundamental. Array: position in the array. Noise: noise low-pass. Chaos: feedback.";
		getParamQuantity(FOCUS_A_PARAM + o)->description =
			"Live: capture width and response time. Array: spectral contrast (or fine position). Noise: noise high-pass. Chaos: modulator ratio.";
		getParamQuantity(PARTIALS_A_PARAM + o)->description =
			"Opens the harmonics one at a time, low to high, odd and even alternating. Fully counterclockwise is silent.";
		getParamQuantity(IN_A_PARAM + o)->description =
			"Live: input gain (unity at noon). Array: Even harmonics down to an octave lower. Noise/Chaos: Even sine up to an octave higher. "
			"With the In jack patched, scales the CV at 1 V/oct.";
		getParamQuantity(FREQ_A_PARAM + o)->description = "Core frequency, summed with Fine and 1V/oct.";
		getParamQuantity(s == 0 ? MODE_A_PARAM : MODE_B_PARAM)->randomizeEnabled = false;
	}
	getParamQuantity(FREQ_B_PARAM)->description = "Core frequency. Under Follow: an offset from A, zero at noon.";
	getParamQuantity(FM_A_PARAM)->description = "Phase modulation of Side A's harmonics by Side B's core. Sine and Sub are unaffected.";
	getParamQuantity(FM_B_PARAM)->description =
		"Phase modulation of Side B's harmonics by Side A's core. With CV patched, this knob scales the CV.";
	getParamQuantity(FOLLOW_PARAM)->description = "Off, Follow (B's pitch is an offset from A) or Sync (Follow plus hard sync of B's harmonics).";
	getParamQuantity(SHIFT_A_PARAM)->randomizeEnabled = false;
	getParamQuantity(SHIFT_B_PARAM)->randomizeEnabled = false;
	getParamQuantity(FOLLOW_PARAM)->randomizeEnabled = false;
	getParamQuantity(IN_A_PARAM)->randomizeEnabled = false;
	getParamQuantity(IN_B_PARAM)->randomizeEnabled = false;

	for (int s = 0; s < 2; ++s)
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot)
			savedVersion[s][slot].store(0);

	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"Array, Live and Noise: how often a new note or clock moves the Even harmonics to another interval, and how far Slide is thrown. "
		"Chaos: how far the two pairs jump from each other. Sine and Sub stay in tune. Zero is the plain module.");
	engine.prepare(48000.f);
	engine.seed(random::u32() | 1u);
	worker = std::thread([this]() { workerLoop(); });
}

Spectraweave::~Spectraweave() {
	{
		std::lock_guard<std::mutex> lock(jobMutex);
		quit = true;
	}
	jobCv.notify_all();
	if (worker.joinable())
		worker.join();
}

// ---------------------------------------------------------------- persistence

std::string Spectraweave::libraryDir() {
	return asset::user("Spectraweave");
}

std::string Spectraweave::arrayFileName(int side, int slot) {
	return string::f("spec%c%02d.wav", side == 0 ? 'A' : 'B', slot);
}

std::string Spectraweave::patchDir() {
	try {
		return createPatchStorageDirectory();
	}
	catch (Exception& e) {
		WARN("Spectraweave: patch storage unavailable: %s", e.what());
		return "";
	}
}

void Spectraweave::postJob(const Job& job) {
	{
		std::lock_guard<std::mutex> lock(jobMutex);
		jobs.push_back(job);
		busy++;
	}
	jobCv.notify_one();
}

void Spectraweave::workerLoop() {
	while (true) {
		Job job;
		{
			std::unique_lock<std::mutex> lock(jobMutex);
			jobCv.wait(lock, [this]() { return quit.load() || !jobs.empty(); });
			if (quit && jobs.empty())
				return;
			job = jobs.front();
			jobs.pop_front();
		}
		try {
			if (job.type == Job::LOAD_DIR) {
				if (!job.dir.empty() && system::isDirectory(job.dir))
					loadDir(job.dir, job.markSaved);
				else if (!job.fallbackDir.empty())
					loadDir(job.fallbackDir, false);
			}
			else {
				saveDir(job.dir, job.markSaved);
				if (job.inPatch)
					arraysInPatch = true;
			}
		}
		catch (std::exception& e) {
			WARN("Spectraweave: array job failed: %s", e.what());
		}
		busy--;
	}
}

void Spectraweave::loadDir(const std::string& dir, bool markSaved) {
	if (dir.empty() || !system::isDirectory(dir))
		return;
	std::vector<float> data, adapted;
	for (int s = 0; s < 2; ++s) {
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
			std::string path = system::join(dir, arrayFileName(s, slot));
			if (!system::isFile(path))
				continue;
			int frames = 0, channels = 0;
			if (!SpectralArrayWav::read(path, data, frames, channels) || frames <= 0 || channels <= 0) {
				WARN("Spectraweave: could not read %s", path.c_str());
				continue;
			}
			adapted.assign((size_t) frames * SPECTRAL_PARTIALS, 0.f);
			const int nc = std::min(channels, SPECTRAL_PARTIALS);
			for (int i = 0; i < frames; ++i)
				for (int n = 0; n < nc; ++n)
					adapted[(size_t) i * SPECTRAL_PARTIALS + n] = data[(size_t) i * channels + n];
			// Retry briefly if every spare buffer is still being retired.
			bool ok = false;
			for (int attempt = 0; attempt < 50 && !ok; ++attempt) {
				ok = engine.bank.load(s, slot, adapted.data(), frames, 1.f, engine.bank.epoch.load());
				if (!ok)
					std::this_thread::sleep_for(std::chrono::milliseconds(2));
			}
			if (!ok)
				WARN("Spectraweave: no free buffer for %s", path.c_str());
			else if (markSaved)
				savedVersion[s][slot] = engine.bank.version(s, slot);
		}
	}
}

void Spectraweave::saveDir(const std::string& dir, bool markSaved) {
	if (dir.empty())
		return;
	std::lock_guard<std::mutex> lock(saveMutex);
	system::createDirectories(dir);
	std::vector<float> data;
	for (int s = 0; s < 2; ++s) {
		for (int slot = 0; slot < SPECTRAL_SLOTS; ++slot) {
			uint32_t v = engine.bank.version(s, slot);
			if (markSaved && v == savedVersion[s][slot].load())
				continue;
			std::string path = system::join(dir, arrayFileName(s, slot));
			float gain = 1.f;
			int frames = engine.bank.copy(s, slot, data, gain);
			if (frames > 0) {
				for (float& x : data)
					x *= gain;
				if (!SpectralArrayWav::write(path, data.data(), frames, SPECTRAL_PARTIALS)) {
					WARN("Spectraweave: could not write %s", path.c_str());
					continue;
				}
			}
			else if (markSaved && system::isFile(path)) {
				// The slot was cleared: drop the patch's copy.
				system::remove(path);
			}
			if (markSaved)
				savedVersion[s][slot] = v;
		}
	}
}

void Spectraweave::checkDirty() {
	if (!added || busy.load() > 0)
		return;
	bool dirty = false;
	for (int s = 0; s < 2 && !dirty; ++s)
		for (int slot = 0; slot < SPECTRAL_SLOTS && !dirty; ++slot)
			dirty = engine.bank.version(s, slot) != savedVersion[s][slot].load();
	if (!dirty)
		return;
	std::string dir = patchDir();
	if (dir.empty())
		return;
	Job job;
	job.type = Job::SAVE_DIR;
	job.dir = dir;
	job.markSaved = true;
	job.inPatch = true;
	postJob(job);
}

void Spectraweave::onAdd(const AddEvent& e) {
	added = true;
	// No file access here: Rack holds the engine lock during onAdd.
	Job job;
	job.type = Job::LOAD_DIR;
	job.markSaved = true;
	job.fallbackDir = libraryDir();
	if (arraysInPatch) {
		try {
			job.dir = getPatchStorageDirectory();
		}
		catch (Exception& ex) {
			WARN("Spectraweave: patch storage unavailable: %s", ex.what());
		}
	}
	// A new module, or a patch from before arrays were kept with the patch,
	// starts from the shared library; the arrays are then copied into the
	// patch folder.
	postJob(job);
}

void Spectraweave::onSave(const SaveEvent& e) {
	// Let a pending load finish first, so a fresh module saves its arrays.
	for (int i = 0; i < 200 && busy.load() > 0; ++i)
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	std::string dir = patchDir();
	if (dir.empty())
		return;
	// Synchronous: Rack archives the patch folder right after onSave.
	saveDir(dir, true);
	arraysInPatch = true;
}

// ---------------------------------------------------------------- commands

void Spectraweave::sendCommand(SpectraCommand::Type type, int side, int value, uint32_t seed) {
	std::lock_guard<std::mutex> lock(commandMutex);
	if (commands.full())
		return;
	SpectraCommand c;
	c.type = type;
	c.side = side;
	c.value = value;
	c.seed = seed;
	commands.push(c);
}

void Spectraweave::applyCommands() {
	while (haveDeferred || !commands.empty()) {
		SpectraCommand c = haveDeferred ? deferred : commands.shift();
		haveDeferred = false;
		int s = clamp(c.side, 0, 1);
		if (c.type == SpectraCommand::DELETE_SLOT && engine.deletePending(s)) {
			// The engine retries one clear per side; keep this one for later.
			deferred = c;
			haveDeferred = true;
			return;
		}
		switch (c.type) {
			case SpectraCommand::SET_MODE:
				if (engine.isRecording(s))
					engine.stopRecording(s);
				engine.mode[s] = clamp(c.value, 0, SPECTRAL_NUM_MODES - 1);
				break;
			case SpectraCommand::SET_SLOT:
				if (engine.isRecording(s))
					engine.stopRecording(s);
				engine.arraySlot[s] = clamp(c.value, 0, SPECTRAL_SLOTS - 1);
				showSlot(s);
				break;
			case SpectraCommand::SET_SUB: engine.subMode[s] = clamp(c.value, 0, SPECTRAL_NUM_SUB_MODES - 1); break;
			case SpectraCommand::SET_FOLLOW: engine.followMode = clamp(c.value, 0, 2); break;
			case SpectraCommand::SET_LOW_FREQ: engine.lowFreq[s] = c.value != 0; break;
			case SpectraCommand::SET_FINE_SCAN: engine.fineScan[s] = c.value != 0; break;
			case SpectraCommand::SET_LIVE_SUB: engine.liveSub[s] = c.value != 0; break;
			case SpectraCommand::RECORD_TOGGLE: toggleRecording(s); break;
			case SpectraCommand::DELETE_SLOT: engine.deleteArray(s, clamp(c.value, 0, SPECTRAL_SLOTS - 1)); break;
			case SpectraCommand::RESEED: engine.seed(c.seed); break;
		}
	}
}

void Spectraweave::cycleSlot(int side) {
	if (engine.isRecording(side))
		engine.stopRecording(side);
	engine.arraySlot[side] = (engine.arraySlot[side] + 1) % SPECTRAL_SLOTS;
	showSlot(side);
}

void Spectraweave::showSlot(int side) {
	slotDisplayValue = engine.arraySlot[side];
	slotDisplayTimer = 2.f;
}

void Spectraweave::toggleRecording(int side) {
	if (engine.mode[side] != SPECTRAL_LIVE)
		return;
	if (engine.isRecording(side))
		engine.stopRecording(side);
	else
		engine.startRecording(side);
	showSlot(side);
}

// ---------------------------------------------------------------- audio

void Spectraweave::process(const ProcessArgs& args) {
	const float dt = args.sampleTime;
	if (engine.sampleRate != args.sampleRate)
		engine.setSampleRate(args.sampleRate);
	applyCommands();
	slotDisplayTimer = std::max(0.f, slotDisplayTimer - dt);
	blink += dt;
	if (blink > 1.f)
		blink -= 1.f;

	bool shiftNow[2] = {params[SHIFT_A_PARAM].getValue() > 0.5f, params[SHIFT_B_PARAM].getValue() > 0.5f};
	tapClock += dt;

	// ---- Shift buttons.
	for (int s = 0; s < 2; ++s) {
		bool press = shiftNow[s] && !shiftPrev[s];
		bool release = !shiftNow[s] && shiftPrev[s];
		bool otherHeld = shiftPrev[1 - s];
		if (press) {
			shiftHold[s] = 0.f;
			shiftLongFired[s] = false;
			shiftCombo[s] = false;
			if (otherHeld) {
				// Hold one Shift and press the other: selects the next array for
				// the held side when this Shift is released (unless the two are
				// held long enough to delete).
				shiftModifier[s] = true;
				shiftModifier[1 - s] = true;
				shiftCombo[s] = true;
			}
			else {
				shiftModifier[s] = false;
				firstShiftSide = s;
				bothShiftHold = 0.f;
				deleteFired = false;
				bool cvRate = engine.subMode[s] >= SPECTRAL_SUB_STEPPED;
				bool clockPatched = inputs[s == 0 ? CLOCK_A_INPUT : CLOCK_B_INPUT].isConnected();
				if (cvRate && !clockPatched) {
					// Tap tempo for the CV modes.
					double period = tapClock - lastTapTime[s];
					if (period > 0.05 && period < 8.5)
						engine.tapTempo(s, (float) period);
					lastTapTime[s] = tapClock;
				}
				else {
					// Manual clock, on the press.
					engine.clockEdge(s, true);
				}
			}
		}
		if (shiftNow[s])
			shiftHold[s] += dt;
		if (release) {
			if (shiftCombo[s] && !deleteFired)
				cycleSlot(1 - s);
			shiftHold[s] = 0.f;
			shiftModifier[s] = false;
			shiftLongFired[s] = false;
			shiftCombo[s] = false;
		}
		shiftPrev[s] = shiftNow[s];
	}

	// Both Shifts held for two seconds: delete the selected array on the side
	// whose Shift was pressed first.
	if (shiftNow[0] && shiftNow[1]) {
		if (!bothShiftActive) {
			bothShiftActive = true;
			bothShiftHold = 0.f;
		}
		bothShiftHold += dt;
		if (bothShiftHold > 2.f && !deleteFired) {
			int side = firstShiftSide;
			engine.deleteArray(side, engine.arraySlot[side]);
			deleteFired = true;
			shiftLongFired[0] = shiftLongFired[1] = true;
			showSlot(side);
		}
	}
	else {
		bothShiftActive = false;
	}

	// One Shift held alone for two seconds in Array mode: toggle fine scan.
	for (int s = 0; s < 2; ++s) {
		if (shiftNow[s] && !shiftNow[1 - s] && shiftHold[s] > 2.f && !shiftModifier[s] && !shiftLongFired[s] &&
			engine.mode[s] == SPECTRAL_ARRAY && !bothShiftActive) {
			engine.fineScan[s] = !engine.fineScan[s];
			shiftLongFired[s] = true;
		}
	}

	// ---- Mode buttons: alone cycles the mode; with Shift, capture (Live) or
	// low frequency (other modes).
	for (int s = 0; s < 2; ++s) {
		bool now = params[s == 0 ? MODE_A_PARAM : MODE_B_PARAM].getValue() > 0.5f;
		if (now && !modePrev[s]) {
			if (shiftNow[s] && !shiftNow[1 - s]) {
				shiftModifier[s] = true;
				shiftLongFired[s] = true;
				if (engine.mode[s] == SPECTRAL_LIVE)
					toggleRecording(s);
				else
					engine.lowFreq[s] = !engine.lowFreq[s];
			}
			else if (!shiftNow[0] && !shiftNow[1]) {
				if (engine.isRecording(s))
					engine.stopRecording(s);
				engine.mode[s] = (engine.mode[s] + 1) % SPECTRAL_NUM_MODES;
			}
		}
		modePrev[s] = now;
	}

	// ---- Follow button: alone cycles Off/Follow/Sync; with a Shift, cycles
	// that side's Sub/CV output.
	{
		bool now = params[FOLLOW_PARAM].getValue() > 0.5f;
		if (now && !followPrev) {
			int held = shiftNow[0] && !shiftNow[1] ? 0 : (shiftNow[1] && !shiftNow[0] ? 1 : -1);
			if (held >= 0) {
				shiftModifier[held] = true;
				shiftLongFired[held] = true;
				engine.subMode[held] = (engine.subMode[held] + 1) % SPECTRAL_NUM_SUB_MODES;
			}
			else if (!shiftNow[0] && !shiftNow[1]) {
				engine.followMode = (engine.followMode + 1) % 3;
			}
		}
		followPrev = now;
	}

	// ---- Clock inputs (1.0 V low / 2.5 V high, like the other modules).
	for (int s = 0; s < 2; ++s) {
		int id = s == 0 ? CLOCK_A_INPUT : CLOCK_B_INPUT;
		if (clockTrigger[s].process(inputs[id].getVoltage(), 1.f, 2.5f))
			engine.clockEdge(s);
	}

	// ---- Controls. CV inputs read channel 1; In sums its channels only as
	// an audio input in Live mode.
	SpectralControls c;
	for (int s = 0; s < 2; ++s) {
		const int po = s == 0 ? 0 : FREQ_B_PARAM - FREQ_A_PARAM;
		const int io = s == 0 ? 0 : VOCT_B_INPUT - VOCT_A_INPUT;
		c.freq[s] = params[FREQ_A_PARAM + po].getValue();
		c.fine[s] = params[FINE_A_PARAM + po].getValue() / 12.f;
		c.voct[s] = inputs[VOCT_A_INPUT + io].getVoltage();
		c.slide[s] = params[SLIDE_A_PARAM + po].getValue() + params[SLIDE_ATT_A_PARAM + po].getValue() * inputs[SLIDE_CV_A_INPUT + io].getVoltage() / 10.f;
		c.partials[s] = params[PARTIALS_A_PARAM + po].getValue() + params[PARTIALS_ATT_A_PARAM + po].getValue() * inputs[PARTIALS_CV_A_INPUT + io].getVoltage() / 10.f;
		c.focus[s] = params[FOCUS_A_PARAM + po].getValue() + params[FOCUS_ATT_A_PARAM + po].getValue() * inputs[FOCUS_CV_A_INPUT + io].getVoltage() / 10.f;
		c.inLevel[s] = params[IN_A_PARAM + po].getValue();
		Input& in = inputs[IN_A_INPUT + io];
		c.inCvConnected[s] = in.isConnected();
		c.inCv[s] = in.getVoltage();
		c.audioIn[s] = (engine.mode[s] == SPECTRAL_LIVE ? in.getVoltageSum() : in.getVoltage()) / 5.f;
		c.clockConnected[s] = inputs[CLOCK_A_INPUT + io].isConnected();
		c.evenConnected[s] = outputs[s == 0 ? EVEN_A_OUTPUT : EVEN_B_OUTPUT].isConnected();
	}
	c.fmA = params[FM_A_PARAM].getValue() + params[FM_A_ATT_PARAM].getValue() * inputs[FM_A_CV_INPUT].getVoltage() / 10.f;
	if (inputs[FM_B_CV_INPUT].isConnected())
		c.fmB = params[FM_B_PARAM].getValue() * inputs[FM_B_CV_INPUT].getVoltage() / 10.f;
	else
		c.fmB = params[FM_B_PARAM].getValue();
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);

	SpectralOutputs out;
	engine.process(c, out);

	for (int s = 0; s < 2; ++s) {
		const int oo = s == 0 ? 0 : SINE_B_OUTPUT - SINE_A_OUTPUT;
		outputs[SINE_A_OUTPUT + oo].setVoltage(out.sine[s] * 5.f);
		outputs[SUB_A_OUTPUT + oo].setVoltage(out.sub[s] * out.subScale[s]);
		float odd = out.odd[s] * 5.f;
		float even = out.even[s] * 5.f;
		if (!c.evenConnected[s])
			odd = softLimit(odd + even);
		outputs[ODD_A_OUTPUT + oo].setVoltage(odd);
		outputs[EVEN_A_OUTPUT + oo].setVoltage(even);
	}

	// ---- Lights.
	bool flash = std::fmod(blink, 0.5f) < 0.25f;
	for (int s = 0; s < 2; ++s) {
		float modeL = engine.mode[s] != SPECTRAL_LIVE ? 1.f : 0.f;
		if (engine.isRecording(s))
			modeL = flash ? 1.f : 0.05f;
		lights[s == 0 ? MODE_A_LIGHT : MODE_B_LIGHT].setBrightness(modeL);
		lights[s == 0 ? SHIFT_A_LIGHT : SHIFT_B_LIGHT].setBrightness(shiftNow[s] || engine.lowFreq[s] ? 0.9f : 0.f);
	}
	float followL = engine.followMode == SPECTRAL_FOLLOW_ON ? 1.f : (engine.followMode == SPECTRAL_FOLLOW_SYNC ? (flash ? 1.f : 0.05f) : 0.f);
	lights[FOLLOW_LIGHT].setBrightness(followL);

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Spectraweave::publishSnapshot() {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
	int next = 1 - snapshotIndex.load(std::memory_order_relaxed);
	SpectraweaveSnapshot& s = snapshots[next];
	s.status = engine.status;
	s.shift[0] = params[SHIFT_A_PARAM].getValue() > 0.5f;
	s.shift[1] = params[SHIFT_B_PARAM].getValue() > 0.5f;
	s.slotDisplay = slotDisplayTimer > 0.f;
	s.slotDisplayValue = slotDisplayValue;
	s.busy = busy.load(std::memory_order_relaxed) > 0;
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Spectraweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.setSampleRate(e.sampleRate);
}

void Spectraweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	// Voices and any capture in progress are reset; stored arrays are kept.
	engine.reset();
	engine.seed(random::u32() | 1u);
	for (int s = 0; s < 2; ++s) {
		engine.mode[s] = SPECTRAL_ARRAY;
		engine.subMode[s] = SPECTRAL_SUB_AUTO;
		engine.arraySlot[s] = 0;
		engine.lowFreq[s] = false;
		engine.fineScan[s] = false;
		engine.liveSub[s] = false;
		engine.setCvRate(s, 1.f);
		shiftModifier[s] = shiftLongFired[s] = shiftCombo[s] = false;
		shiftHold[s] = 0.f;
		lastTapTime[s] = -10.0;
	}
	engine.followMode = SPECTRAL_FOLLOW_OFF;
	slotDisplayTimer = 0.f;
	bothShiftActive = false;
	bothShiftHold = 0.f;
	deleteFired = false;
}

json_t* Spectraweave::dataToJson() {
	// Parameters and options only: arrays are written in onSave.
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(2));
	json_object_set_new(root, "modeA", json_integer(engine.mode[0]));
	json_object_set_new(root, "modeB", json_integer(engine.mode[1]));
	json_object_set_new(root, "subA", json_integer(engine.subMode[0]));
	json_object_set_new(root, "subB", json_integer(engine.subMode[1]));
	json_object_set_new(root, "slotA", json_integer(engine.arraySlot[0]));
	json_object_set_new(root, "slotB", json_integer(engine.arraySlot[1]));
	json_object_set_new(root, "lowA", json_boolean(engine.lowFreq[0]));
	json_object_set_new(root, "lowB", json_boolean(engine.lowFreq[1]));
	json_object_set_new(root, "fineScanA", json_boolean(engine.fineScan[0]));
	json_object_set_new(root, "fineScanB", json_boolean(engine.fineScan[1]));
	json_object_set_new(root, "liveSubA", json_boolean(engine.liveSub[0]));
	json_object_set_new(root, "liveSubB", json_boolean(engine.liveSub[1]));
	json_object_set_new(root, "follow", json_integer(engine.followMode));
	json_object_set_new(root, "cvRateA", json_real(engine.cvRate(0)));
	json_object_set_new(root, "cvRateB", json_real(engine.cvRate(1)));
	json_object_set_new(root, "arraysInPatch", json_boolean(arraysInPatch.load()));
	return root;
}

void Spectraweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateWild(this, WILD_PARAM, rootJ);
}

void Spectraweave::dataFromJson(json_t* root) {
	auto getInt = [&](const char* key, int def, int lo, int hi) {
		json_t* j = json_object_get(root, key);
		return (j && json_is_integer(j)) ? clamp((int) json_integer_value(j), lo, hi) : def;
	};
	auto getBool = [&](const char* key, const char* oldKey, bool def) {
		json_t* j = json_object_get(root, key);
		if (!j && oldKey)
			j = json_object_get(root, oldKey);
		return (j && json_is_boolean(j)) ? json_boolean_value(j) : def;
	};
	auto getReal = [&](const char* key, float def) {
		json_t* j = json_object_get(root, key);
		return (j && json_is_number(j)) ? (float) json_number_value(j) : def;
	};
	int version = getInt("version", 1, 0, 1000);
	engine.mode[0] = getInt("modeA", SPECTRAL_ARRAY, 0, SPECTRAL_NUM_MODES - 1);
	engine.mode[1] = getInt("modeB", SPECTRAL_ARRAY, 0, SPECTRAL_NUM_MODES - 1);
	engine.subMode[0] = getInt("subA", SPECTRAL_SUB_AUTO, 0, SPECTRAL_NUM_SUB_MODES - 1);
	engine.subMode[1] = getInt("subB", SPECTRAL_SUB_AUTO, 0, SPECTRAL_NUM_SUB_MODES - 1);
	engine.arraySlot[0] = getInt("slotA", 0, 0, SPECTRAL_SLOTS - 1);
	engine.arraySlot[1] = getInt("slotB", 0, 0, SPECTRAL_SLOTS - 1);
	engine.lowFreq[0] = getBool("lowA", nullptr, false);
	engine.lowFreq[1] = getBool("lowB", nullptr, false);
	engine.fineScan[0] = getBool("fineScanA", "planarA", false);
	engine.fineScan[1] = getBool("fineScanB", "planarB", false);
	engine.liveSub[0] = getBool("liveSubA", "samSubA", false);
	engine.liveSub[1] = getBool("liveSubB", "samSubB", false);
	engine.followMode = getInt("follow", SPECTRAL_FOLLOW_OFF, 0, 2);
	engine.setCvRate(0, getReal("cvRateA", 1.f));
	engine.setCvRate(1, getReal("cvRateB", 1.f));
	// A preset or undo on a running module does not move its arrays.
	if (!added)
		arraysInPatch = getBool("arraysInPatch", nullptr, false);
	if (version < 2) {
		// Version 1: In detuned the Even series upwards in every mode (default
		// 0.5, a half octave), and its Live gain was 2 x knob.
		for (int s = 0; s < 2; ++s) {
			Param& p = params[s == 0 ? IN_A_PARAM : IN_B_PARAM];
			float v = p.getValue();
			if (engine.mode[s] == SPECTRAL_LIVE)
				p.setValue(clamp(std::sqrt(std::max(0.f, v) * 0.5f), 0.f, 1.f));
			else if (std::fabs(v - 0.5f) < 1e-4f)
				p.setValue(0.f);
		}
	}
}

Model* modelSpectraweave = createModel<Spectraweave, SpectraweaveWidget>("Spectraweave");

} // namespace tapefield
