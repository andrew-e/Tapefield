#include "Quadfilterweave.hpp"

#include <algorithm>
#include <cmath>

#include "ReadoutQuantity.hpp"
#include "plugin.hpp"
#include "ui/QuadfilterweaveWidget.hpp"

namespace tapefield {

namespace {
// The tapers turned round: knob positions for a damping and for a gain.
float qForDamping(float k) {
	const float qz = QuadPeakEngine::Q_ZERO;
	if (k >= QuadPeakEngine::K_ZERO)
		return qz - qz * std::log(k / QuadPeakEngine::K_ZERO) / std::log(QuadPeakEngine::K_MAX / QuadPeakEngine::K_ZERO);
	return qz + (1.f - qz) * std::log(k / QuadPeakEngine::K_ZERO) / std::log(QuadPeakEngine::K_MIN / QuadPeakEngine::K_ZERO);
}

float levelForGain(float g) {
	const float c = QuadPeakEngine::LEVEL_CURVE;
	float full = std::pow(2.f, c * QuadPeakEngine::LEVEL_UNITY) - 1.f;
	return std::log2(1.f + std::max(0.f, g) * full) / c;
}

struct LevelQuantity : ReadoutQuantity {
	bool scalesCv() {
		Quadfilterweave* m = dynamic_cast<Quadfilterweave*>(module);
		return m && m->inputs[Quadfilterweave::LEVEL_CV_INPUT].isConnected();
	}
	float shown(float knob) override {
		if (scalesCv())
			return knob * 100.f;
		const float g = QuadPeakEngine::levelGainFor(knob, 0.f, false);
		return g <= 1e-4f ? -INFINITY : 20.f * std::log10(g);
	}
	float knobFor(float number) override {
		return scalesCv() ? number / 100.f : levelForGain(std::pow(10.f, number / 20.f));
	}
	std::string format(float number) override {
		return string::f(scalesCv() ? "%.0f" : "%+.1f", number);
	}
	std::string words() override {
		return scalesCv() ? "% of the CV" : " dB";
	}
};

struct QQuantity : ReadoutQuantity {
	float shown(float knob) override {
		return 1.f / QuadPeakEngine::dampingForQ(knob);
	}
	float knobFor(float q) override {
		if (std::fabs(q * QuadPeakEngine::K_ZERO - 1.f) < 0.01f)
			return QuadPeakEngine::Q_ZERO;
		return q > 0.f ? qForDamping(1.f / q) : 0.f;
	}
	std::string words() override {
		const float v = getValue();
		if (std::fabs(v - QuadPeakEngine::Q_ZERO) < 0.005f)
			return " Q (zero)";
		return v < QuadPeakEngine::Q_ZERO ? " Q (negative)" : " Q";
	}
	float knobForWord(const std::string& text) override {
		return has(text, "zero") ? QuadPeakEngine::Q_ZERO : NAN;
	}
};

struct SpreadQuantity : ReadoutQuantity {
	float shown(float knob) override {
		return knob * QuadPeakEngine::MAX_SPREAD_OCT;
	}
	float knobFor(float octaves) override {
		return std::fabs(octaves) / QuadPeakEngine::MAX_SPREAD_OCT;
	}
	std::string words() override {
		return " oct either way";
	}
};

// Version 1 Q and Level tapers, kept to migrate older patches.
float legacyDamping(float q) {
	float k = 1.41421356f * std::pow(2.f, -(q - 0.25f) * 11.f);
	return std::max(0.02f, std::min(12.f, k));
}
} // namespace

Quadfilterweave::Quadfilterweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);

	configParam<LevelQuantity>(LEVEL_PARAM, 0.f, 1.f, QuadPeakEngine::LEVEL_UNITY, "Level");
	configParam(FREQ_PARAM, 0.f, 1.f, 0.5f, "Frequency", " Hz", 1024.f, 20.f);
	configParam<QQuantity>(Q_PARAM, 0.f, 1.f, QuadPeakEngine::Q_ZERO, "Resonance");
	configParam<SpreadQuantity>(SPREAD_L_PARAM, 0.f, 1.f, 0.3f, "Spread L");
	configParam<SpreadQuantity>(SPREAD_R_PARAM, 0.f, 1.f, 0.6f, "Spread R");
	configParam(FREQ1_ATT_PARAM, -1.f, 1.f, 0.f, "Freq 1 CV amount", "%", 0.f, 100.f);
	configParam(Q_ATT_PARAM, -1.f, 1.f, 0.f, "Resonance CV amount", "%", 0.f, 100.f);
	configParam(SPREAD_L_ATT_PARAM, -1.f, 1.f, 0.f, "Spread L CV amount", "%", 0.f, 100.f);
	configParam(SPREAD_R_ATT_PARAM, -1.f, 1.f, 0.f, "Spread R CV amount", "%", 0.f, 100.f);

	configInput(IN_L_INPUT, "Left / mono audio");
	configInput(IN_R_INPUT, "Right audio (normalled to Left)");
	configInput(LEVEL_CV_INPUT, "Level CV (0-8 V, exponential)");
	configInput(FREQ1_CV_INPUT, "Frequency 1 CV (1 V/oct at full amount)");
	configInput(FREQ2_CV_INPUT, "Frequency 2 CV (1 V/oct)");
	configInput(Q_CV_INPUT, "Resonance CV");
	configInput(SPREAD_L_CV_INPUT, "Spread L CV");
	configInput(SPREAD_R_CV_INPUT, "Spread R CV (normalled to Spread L CV)");
	configInput(ACCENT_A_INPUT, "Accent A (lower peaks)");
	configInput(ACCENT_B_INPUT, "Accent B (upper peaks)");

	configOutput(LP_L_OUTPUT, "Low pass left (all four peaks if Right is unpatched)");
	configOutput(LP_R_OUTPUT, "Low pass right");
	configOutput(BP_L_OUTPUT, "Band pass left (all four peaks if Right is unpatched)");
	configOutput(BP_R_OUTPUT, "Band pass right");
	configOutput(HP_L_OUTPUT, "High pass left (all four peaks if Right is unpatched)");
	configOutput(HP_R_OUTPUT, "High pass right");
	configOutput(PK_L_OUTPUT, "Peak pass left");
	configOutput(PK_R_OUTPUT, "Peak pass right");

	configBypass(IN_L_INPUT, LP_L_OUTPUT);
	configBypass(IN_R_INPUT, LP_R_OUTPUT);

	getParamQuantity(LEVEL_PARAM)->description =
		"Pre-filter exponential VCA. Unity is around 3:00; above that it drives the filter. "
		"With Level CV patched, this knob scales the CV.";
	getParamQuantity(FREQ_PARAM)->description = "Centre frequency for all four filter cores.";
	getParamQuantity(Q_PARAM)->description =
		"Resonance for all four cores. Zero resonance is at 9:00; counterclockwise from there the peaks are pushed down. "
		"The filter rings but does not self-oscillate, and quiet inputs ring relatively more than loud ones.";
	getParamQuantity(SPREAD_L_PARAM)->description =
		"Moves the two left peaks apart around Frequency. At zero both peaks are together.";
	getParamQuantity(SPREAD_R_PARAM)->description =
		"Moves the two right peaks apart around Frequency. At zero both peaks are together.";
	getParamQuantity(FREQ1_ATT_PARAM)->description = "Bipolar depth for Frequency 1 CV.";
	getParamQuantity(Q_ATT_PARAM)->description = "Bipolar depth for Resonance CV.";
	getParamQuantity(SPREAD_L_ATT_PARAM)->description = "Bipolar depth for Spread L CV.";
	getParamQuantity(SPREAD_R_ATT_PARAM)->description = "Bipolar depth for Spread R CV.";
	getParamQuantity(LEVEL_PARAM)->randomizeEnabled = false;
	getParamQuantity(Q_PARAM)->randomizeEnabled = false;

	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"How far each accent throws its peaks, which then hunt for the sound's energy and drift back to the knobs. "
		"With no accents patched, strong hits in the audio do the throwing. Zero is the plain module.");
	engine.prepare(48000.f);
	engine.seedWild(random::uniform());
}

void Quadfilterweave::process(const ProcessArgs& args) {
	if (engine.sampleRate != args.sampleRate)
		engine.setSampleRate(args.sampleRate);
	engine.accentModel = accentModel.load(std::memory_order_relaxed);
	engine.oversample = oversample.load(std::memory_order_relaxed);

	// Audio inputs sum polyphonic cables; CV and accent inputs read channel 1.
	QuadfilterControls c;
	float inL = inputs[IN_L_INPUT].getVoltageSum() / 5.f;
	float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltageSum() / 5.f : inL;
	c.inL = inL;
	c.inR = inR;

	c.level = params[LEVEL_PARAM].getValue();
	c.levelCv = inputs[LEVEL_CV_INPUT].getVoltage();
	c.levelCvConnected = inputs[LEVEL_CV_INPUT].isConnected();

	c.freq = params[FREQ_PARAM].getValue();
	c.freq1Att = params[FREQ1_ATT_PARAM].getValue();
	c.freq1Cv = inputs[FREQ1_CV_INPUT].getVoltage();
	c.freq2Cv = inputs[FREQ2_CV_INPUT].getVoltage();

	c.q = params[Q_PARAM].getValue();
	c.qAtt = params[Q_ATT_PARAM].getValue();
	c.qCv = inputs[Q_CV_INPUT].getVoltage();

	c.spreadL = params[SPREAD_L_PARAM].getValue();
	c.spreadLAtt = params[SPREAD_L_ATT_PARAM].getValue();
	c.spreadLCv = inputs[SPREAD_L_CV_INPUT].getVoltage();
	c.spreadLCvConnected = inputs[SPREAD_L_CV_INPUT].isConnected();

	c.spreadR = params[SPREAD_R_PARAM].getValue();
	c.spreadRAtt = params[SPREAD_R_ATT_PARAM].getValue();
	c.spreadRCv = inputs[SPREAD_R_CV_INPUT].getVoltage();
	c.spreadRCvConnected = inputs[SPREAD_R_CV_INPUT].isConnected();

	c.accentA = inputs[ACCENT_A_INPUT].getVoltage();
	c.accentB = inputs[ACCENT_B_INPUT].getVoltage();
	c.accentConnected = inputs[ACCENT_A_INPUT].isConnected() || inputs[ACCENT_B_INPUT].isConnected();
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);

	c.lpRightConnected = outputs[LP_R_OUTPUT].isConnected();
	c.bpRightConnected = outputs[BP_R_OUTPUT].isConnected();
	c.hpRightConnected = outputs[HP_R_OUTPUT].isConnected();

	QuadfilterOutputs out;
	engine.process(c, out);

	// The engine soft-limits every output to about +-10 V.
	outputs[LP_L_OUTPUT].setVoltage(out.lpL * 5.f);
	outputs[LP_R_OUTPUT].setVoltage(out.lpR * 5.f);
	outputs[BP_L_OUTPUT].setVoltage(out.bpL * 5.f);
	outputs[BP_R_OUTPUT].setVoltage(out.bpR * 5.f);
	outputs[HP_L_OUTPUT].setVoltage(out.hpL * 5.f);
	outputs[HP_R_OUTPUT].setVoltage(out.hpR * 5.f);
	outputs[PK_L_OUTPUT].setVoltage(out.pkL * 5.f);
	outputs[PK_R_OUTPUT].setVoltage(out.pkR * 5.f);

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Quadfilterweave::publishSnapshot() {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	snapshots[next].status = engine.status;
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Quadfilterweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.setSampleRate(e.sampleRate);
}

void Quadfilterweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	accentModel = QuadPeakEngine::ACCENT_FULL;
	oversample = 2;
}

json_t* Quadfilterweave::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(2));
	json_object_set_new(root, "accentModel", json_integer(accentModel.load()));
	json_object_set_new(root, "oversample", json_integer(oversample.load()));
	return root;
}

void Quadfilterweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateWild(this, WILD_PARAM, rootJ);
}

void Quadfilterweave::dataFromJson(json_t* root) {
	json_t* versionJ = json_object_get(root, "version");
	int version = versionJ ? (int) json_integer_value(versionJ) : 1;
	if (version < 2) {
		// Version 1 had zero resonance at 9:30 and a quadratic Level law.
		// Keep the same damping and gain.
		float q = params[Q_PARAM].getValue();
		params[Q_PARAM].setValue(clamp(qForDamping(legacyDamping(q)), 0.f, 1.f));
		float l = params[LEVEL_PARAM].getValue();
		params[LEVEL_PARAM].setValue(clamp(levelForGain(2.f * l * l), 0.f, 1.f));
		if (json_t* j = json_object_get(root, "wildcardMode")) {
			int old = (int) json_integer_value(j);
			accentModel = old == 3 ? QuadPeakEngine::ACCENT_OFF : (old == 0 ? QuadPeakEngine::ACCENT_FULL : QuadPeakEngine::ACCENT_SWEEP);
		}
		if (json_t* j = json_object_get(root, "oversample"))
			oversample = json_boolean_value(j) ? 2 : 1;
		return;
	}
	if (json_t* j = json_object_get(root, "accentModel"))
		accentModel = clamp((int) json_integer_value(j), 0, QuadPeakEngine::NUM_ACCENT_MODELS - 1);
	if (json_t* j = json_object_get(root, "oversample")) {
		int os = (int) json_integer_value(j);
		oversample = os >= 4 ? 4 : (os >= 2 ? 2 : 1);
	}
}

Model* modelQuadfilterweave = createModel<Quadfilterweave, QuadfilterweaveWidget>("Quadfilterweave");

} // namespace tapefield
