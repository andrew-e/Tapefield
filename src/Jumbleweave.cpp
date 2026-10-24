#include "Jumbleweave.hpp"

#include <algorithm>

#include "ui/JumbleweaveWidget.hpp"

namespace tapefield {

static float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

Jumbleweave::Jumbleweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);

	configParam(ROTATE_PARAM, -1.f, 1.f, 0.f, "Rotate", "%", 0.f, 100.f);
	configParam(RADIATE_PARAM, 0.f, 1.f, 0.f, "Radiate", "%", 0.f, 100.f);
	configParam(ROTATE_ATT_PARAM, -1.f, 1.f, 0.f, "Rotate CV amount", "%", 0.f, 100.f);
	configParam(RADIATE_ATT_PARAM, -1.f, 1.f, 0.f, "Radiate CV amount", "%", 0.f, 100.f);

	for (int i = 0; i < JUMBLER_CHANNELS; ++i)
		configInput(IN_1_INPUT + i, string::f("Input %d", i + 1));
	configInput(ROTATE_CV_INPUT, "Rotate CV");
	configInput(RADIATE_CV_INPUT, "Radiate CV");

	for (int i = 0; i < JUMBLER_CHANNELS; ++i)
		configOutput(OUT_1_OUTPUT + i, string::f("Output %d", i + 1));

	getParamQuantity(ROTATE_PARAM)->description =
		"Selects the basic input-to-output routing. Noon is 1 to 1. Clockwise rotates the outputs; fully clockwise all outputs turn off.";
	getParamQuantity(RADIATE_PARAM)->description =
		"Blends each rotated signal into its neighbouring outputs. At full clockwise every input appears in every output.";
	getParamQuantity(ROTATE_ATT_PARAM)->description = "Bipolar depth for Rotate CV.";
	getParamQuantity(RADIATE_ATT_PARAM)->description = "Bipolar depth for Radiate CV.";

	engine.prepare(48000.f);
}

void Jumbleweave::process(const ProcessArgs& args) {
	if (engine.sampleRate != args.sampleRate)
		engine.setSampleRate(args.sampleRate);

	JumblerControls c;
	for (int i = 0; i < JUMBLER_CHANNELS; ++i)
		c.in[i] = inputs[IN_1_INPUT + i].getVoltageSum() / 5.f;
	c.rotateKnob = params[ROTATE_PARAM].getValue();
	c.rotateCv = inputs[ROTATE_CV_INPUT].getVoltageSum();
	c.rotateAtt = params[ROTATE_ATT_PARAM].getValue();
	c.radiateKnob = params[RADIATE_PARAM].getValue();
	c.radiateCv = inputs[RADIATE_CV_INPUT].getVoltageSum();
	c.radiateAtt = params[RADIATE_ATT_PARAM].getValue();

	JumblerOutputs out;
	engine.process(c, out);

	for (int i = 0; i < JUMBLER_CHANNELS; ++i)
		outputs[OUT_1_OUTPUT + i].setVoltage(clampf(out.out[i] * 5.f, -10.f, 10.f));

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
	engine.reset();
	publishCounter = 0;
}

json_t* Jumbleweave::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(1));
	return root;
}

void Jumbleweave::dataFromJson(json_t* root) {
	(void) root;
}

Model* modelJumbleweave = createModel<Jumbleweave, JumbleweaveWidget>("Jumbleweave");

} // namespace tapefield
