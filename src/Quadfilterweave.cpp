#include "Quadfilterweave.hpp"

#include <algorithm>
#include <cmath>

#include "ui/QuadfilterweaveWidget.hpp"

namespace tapefield {

static float clampf(float x, float lo, float hi) {
	return x < lo ? lo : (x > hi ? hi : x);
}

Quadfilterweave::Quadfilterweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);

	configParam(LEVEL_PARAM, 0.f, 1.f, 0.7f, "Level", "%", 0.f, 100.f);
	configParam(FREQ_PARAM, 0.f, 1.f, 0.5f, "Frequency", " Hz", 1024.f, 20.f);
	configParam(Q_PARAM, 0.f, 1.f, 0.25f, "Q / resonance", "%", 0.f, 100.f);
	configParam(RAD_L_PARAM, 0.f, 1.f, 0.3f, "Radiate L", "%", 0.f, 100.f);
	configParam(RAD_R_PARAM, 0.f, 1.f, 0.6f, "Radiate R", "%", 0.f, 100.f);
	configParam(FREQ1_ATT_PARAM, -1.f, 1.f, 0.f, "Freq 1 CV amount", "%", 0.f, 100.f);
	configParam(Q_ATT_PARAM, -1.f, 1.f, 0.f, "Q CV amount", "%", 0.f, 100.f);
	configParam(RAD_L_ATT_PARAM, -1.f, 1.f, 0.f, "Radiate L CV amount", "%", 0.f, 100.f);
	configParam(RAD_R_ATT_PARAM, -1.f, 1.f, 0.f, "Radiate R CV amount", "%", 0.f, 100.f);

	configInput(IN_L_INPUT, "Left / mono audio");
	configInput(IN_R_INPUT, "Right audio (normalled to Left)");
	configInput(LEVEL_CV_INPUT, "Level CV");
	configInput(FREQ1_CV_INPUT, "Frequency 1 CV");
	configInput(FREQ2_CV_INPUT, "Frequency 2 CV (unattenuated)");
	configInput(Q_CV_INPUT, "Q CV");
	configInput(RAD_L_CV_INPUT, "Radiate L CV");
	configInput(RAD_R_CV_INPUT, "Radiate R CV (normalled to Radiate L CV)");
	configInput(WILD_L_INPUT, "Wildcard left");
	configInput(WILD_R_INPUT, "Wildcard right");

	configOutput(LP_L_OUTPUT, "Low pass left");
	configOutput(LP_R_OUTPUT, "Low pass right");
	configOutput(BP_L_OUTPUT, "Band pass left");
	configOutput(BP_R_OUTPUT, "Band pass right");
	configOutput(HP_L_OUTPUT, "High pass left");
	configOutput(HP_R_OUTPUT, "High pass right");
	configOutput(SP_L_OUTPUT, "Smile pass left");
	configOutput(SP_R_OUTPUT, "Smile pass right");

	getParamQuantity(LEVEL_PARAM)->description =
		"Pre-filter exponential VCA. Above noon it drives the filter. With Level CV patched, this becomes the CV attenuator.";
	getParamQuantity(FREQ_PARAM)->description = "Center cutoff for all four filter cores.";
	getParamQuantity(Q_PARAM)->description =
		"Resonance for all four cores. Zero resonance is around 9:00; below that the peaks are attenuated. The filter rings but does not self-oscillate.";
	getParamQuantity(RAD_L_PARAM)->description =
		"Spreads the two left peaks apart around Frequency. At zero both peaks are together.";
	getParamQuantity(RAD_R_PARAM)->description =
		"Spreads the two right peaks apart around Frequency. At zero both peaks are together.";
	getParamQuantity(FREQ1_ATT_PARAM)->description = "Bipolar depth for Frequency 1 CV.";
	getParamQuantity(Q_ATT_PARAM)->description = "Bipolar depth for Q CV.";
	getParamQuantity(RAD_L_ATT_PARAM)->description = "Bipolar depth for Radiate L CV.";
	getParamQuantity(RAD_R_ATT_PARAM)->description = "Bipolar depth for Radiate R CV.";

	engine.prepare(48000.f);
}

void Quadfilterweave::process(const ProcessArgs& args) {
	if (engine.sampleRate != args.sampleRate)
		engine.setSampleRate(args.sampleRate);

	QuadfilterControls c;
	float inL = inputs[IN_L_INPUT].getVoltageSum() / 5.f;
	float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltageSum() / 5.f : inL;
	c.inL = inL;
	c.inR = inR;

	c.level = params[LEVEL_PARAM].getValue();
	c.levelCv = inputs[LEVEL_CV_INPUT].getVoltageSum();
	c.levelCvConnected = inputs[LEVEL_CV_INPUT].isConnected();

	c.freq = params[FREQ_PARAM].getValue();
	c.freq1Att = params[FREQ1_ATT_PARAM].getValue();
	c.freq1Cv = inputs[FREQ1_CV_INPUT].getVoltageSum();
	c.freq2Cv = inputs[FREQ2_CV_INPUT].getVoltageSum();

	c.q = params[Q_PARAM].getValue();
	c.qAtt = params[Q_ATT_PARAM].getValue();
	c.qCv = inputs[Q_CV_INPUT].getVoltageSum();

	c.radL = params[RAD_L_PARAM].getValue();
	c.radLAtt = params[RAD_L_ATT_PARAM].getValue();
	c.radLCv = inputs[RAD_L_CV_INPUT].getVoltageSum();
	c.radLCvConnected = inputs[RAD_L_CV_INPUT].isConnected();

	c.radR = params[RAD_R_PARAM].getValue();
	c.radRAtt = params[RAD_R_ATT_PARAM].getValue();
	c.radRCv = inputs[RAD_R_CV_INPUT].getVoltageSum();
	c.radRCvConnected = inputs[RAD_R_CV_INPUT].isConnected();

	c.wildL = inputs[WILD_L_INPUT].getVoltageSum();
	c.wildR = inputs[WILD_R_INPUT].getVoltageSum();

	c.lpRightConnected = outputs[LP_R_OUTPUT].isConnected();
	c.bpRightConnected = outputs[BP_R_OUTPUT].isConnected();
	c.hpRightConnected = outputs[HP_R_OUTPUT].isConnected();

	QuadfilterOutputs out;
	engine.process(c, out);

	outputs[LP_L_OUTPUT].setVoltage(clampf(out.lpL * 5.f, -10.f, 10.f));
	outputs[LP_R_OUTPUT].setVoltage(clampf(out.lpR * 5.f, -10.f, 10.f));
	outputs[BP_L_OUTPUT].setVoltage(clampf(out.bpL * 5.f, -10.f, 10.f));
	outputs[BP_R_OUTPUT].setVoltage(clampf(out.bpR * 5.f, -10.f, 10.f));
	outputs[HP_L_OUTPUT].setVoltage(clampf(out.hpL * 5.f, -10.f, 10.f));
	outputs[HP_R_OUTPUT].setVoltage(clampf(out.hpR * 5.f, -10.f, 10.f));
	outputs[SP_L_OUTPUT].setVoltage(clampf(out.spL * 5.f, -10.f, 10.f));
	outputs[SP_R_OUTPUT].setVoltage(clampf(out.spR * 5.f, -10.f, 10.f));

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
	engine.wildcardMode = 0;
	engine.oversample = true;
}

json_t* Quadfilterweave::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(1));
	json_object_set_new(root, "wildcardMode", json_integer(engine.wildcardMode));
	json_object_set_new(root, "oversample", json_boolean(engine.oversample));
	return root;
}

void Quadfilterweave::dataFromJson(json_t* root) {
	if (json_t* j = json_object_get(root, "wildcardMode"))
		engine.wildcardMode = clamp((int) json_integer_value(j), 0, 3);
	if (json_t* j = json_object_get(root, "oversample"))
		engine.oversample = json_boolean_value(j);
}

Model* modelQuadfilterweave = createModel<Quadfilterweave, QuadfilterweaveWidget>("Quadfilterweave");

} // namespace tapefield
