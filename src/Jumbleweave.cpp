#include "Jumbleweave.hpp"

#include <algorithm>

#include "ReadoutQuantity.hpp"
#include "plugin.hpp"
#include "ui/JumbleweaveWidget.hpp"

namespace tapefield {

namespace {
struct RotateQuantity : ReadoutQuantity {
	float shown(float knob) override {
		return knob * (float) (RouterEngine::MAX_SHIFT + 1);
	}
	float knobFor(float steps) override {
		return steps / (float) (RouterEngine::MAX_SHIFT + 1);
	}
	std::string format(float steps) override {
		return string::f("%+.2f", steps);
	}
	std::string words() override {
		const float k = std::fabs(shown(getValue()));
		if (k >= (float) RouterEngine::MAX_SHIFT + 0.75f)
			return " steps (off)";
		return k < 0.005f ? " steps (1 to 1)" : " steps";
	}
	float knobForWord(const std::string& text) override {
		if (text == "1 to 1")
			return 0.f;
		return text == "off" ? 1.f : NAN;
	}
};
} // namespace

Jumbleweave::Jumbleweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);

	configParam<RotateQuantity>(ROTATE_PARAM, -1.f, 1.f, 0.f, "Rotate");
	configParam(BLEND_PARAM, 0.f, 1.f, 0.f, "Blend", "%", 0.f, 100.f);
	configParam(ROTATE_ATT_PARAM, -1.f, 1.f, 0.f, "Rotate CV amount", "%", 0.f, 100.f);
	configParam(BLEND_ATT_PARAM, -1.f, 1.f, 0.f, "Blend CV amount", "%", 0.f, 100.f);

	for (int i = 0; i < ROUTER_CHANNELS; ++i)
		configInput(IN_1_INPUT + i, string::f("Input %d", i + 1));
	configInput(ROTATE_CV_INPUT, "Rotate CV (10/6 V per step at full amount)");
	configInput(BLEND_CV_INPUT, "Blend CV (10 V = full range at full amount)");

	for (int i = 0; i < ROUTER_CHANNELS; ++i)
		configOutput(OUT_1_OUTPUT + i, string::f("Output %d", i + 1));

	for (int i = 0; i < ROUTER_CHANNELS; ++i)
		configBypass(IN_1_INPUT + i, OUT_1_OUTPUT + i);

	getParamQuantity(ROTATE_PARAM)->description =
		"Noon routes each input to its own output. Clockwise, input 1 moves up through outputs 2 to 6; "
		"past output 6 everything turns off. Counterclockwise rotates the other way.";
	getParamQuantity(BLEND_PARAM)->description =
		"Spreads each routed signal into its neighbouring outputs. At full, every input is in every output at equal level.";
	getParamQuantity(ROTATE_ATT_PARAM)->description = "Bipolar depth for Rotate CV.";
	getParamQuantity(BLEND_ATT_PARAM)->description = "Bipolar depth for Blend CV.";

	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"How often the router swaps two outputs, or puts one back, after a strong hit. Zero is the plain module.");
	engine.prepare(48000.f);
	engine.seedWild(random::uniform());
}

void Jumbleweave::process(const ProcessArgs& args) {
	if (engine.sampleRate != args.sampleRate)
		engine.setSampleRate(args.sampleRate);

	// Polyphonic router: one routing for every channel; CV reads channel 1.
	int channels = 1;
	for (int i = 0; i < ROUTER_CHANNELS; ++i)
		channels = std::max(channels, inputs[IN_1_INPUT + i].getChannels());

	RouterControls c;
	for (int i = 0; i < ROUTER_CHANNELS; ++i)
		c.in[i] = inputs[IN_1_INPUT + i].getPolyVoltage(0) / 5.f;
	c.rotateKnob = params[ROTATE_PARAM].getValue();
	c.rotateCv = inputs[ROTATE_CV_INPUT].getVoltage();
	c.rotateAtt = params[ROTATE_ATT_PARAM].getValue();
	c.blendKnob = params[BLEND_PARAM].getValue();
	c.blendCv = inputs[BLEND_CV_INPUT].getVoltage();
	c.blendAtt = params[BLEND_ATT_PARAM].getValue();
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);

	RouterOutputs out;
	engine.process(c, out);

	for (int o = 0; o < ROUTER_CHANNELS; ++o) {
		outputs[OUT_1_OUTPUT + o].setChannels(channels);
		outputs[OUT_1_OUTPUT + o].setVoltage(out.out[o] * 5.f, 0);
	}
	if (channels > 1) {
		float in[ROUTER_CHANNELS];
		float mixed[ROUTER_CHANNELS];
		for (int ch = 1; ch < channels; ++ch) {
			for (int i = 0; i < ROUTER_CHANNELS; ++i)
				in[i] = inputs[IN_1_INPUT + i].getPolyVoltage(ch);
			engine.mix(in, mixed);
			for (int o = 0; o < ROUTER_CHANNELS; ++o)
				outputs[OUT_1_OUTPUT + o].setVoltage(mixed[o], ch);
		}
	}

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Jumbleweave::publishSnapshot() {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	snapshots[next].status = engine.status;
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Jumbleweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.setSampleRate(e.sampleRate);
}

void Jumbleweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	// Meters only: the knob smoother glides to the new values without a click.
	engine.reset();
	engine.cleanSteps = true;
	publishCounter = 0;
}

json_t* Jumbleweave::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(2));
	json_object_set_new(root, "cleanSteps", json_boolean(engine.cleanSteps));
	return root;
}

void Jumbleweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateWild(this, WILD_PARAM, rootJ);
}

void Jumbleweave::dataFromJson(json_t* root) {
	json_t* versionJ = json_object_get(root, "version");
	int version = versionJ ? (int) json_integer_value(versionJ) : 1;
	if (version < 2) {
		// Version 1 rotated the other way (clockwise sent input 1 to output 6).
		// Mirror the knob and CV amount so saved routings stay the same.
		params[ROTATE_PARAM].setValue(-params[ROTATE_PARAM].getValue());
		params[ROTATE_ATT_PARAM].setValue(-params[ROTATE_ATT_PARAM].getValue());
	}
	if (json_t* j = json_object_get(root, "cleanSteps"))
		engine.cleanSteps = json_boolean_value(j);
}

Model* modelJumbleweave = createModel<Jumbleweave, JumbleweaveWidget>("Jumbleweave");

} // namespace tapefield
