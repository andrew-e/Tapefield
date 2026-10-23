#include "Plexweave.hpp"

#include <algorithm>
#include <cmath>

#include "ui/PlexweaveWidget.hpp"

namespace tapefield {

Plexweave::Plexweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(LEVEL_PARAM, 0.f, 1.f, 0.75f, "Input level");
	configParam(MIX_PARAM, 0.f, 1.f, 0.5f, "Dry/wet mix");
	configParam(COUPLE_PARAM, 0.f, 1.f, 0.f, "Stereo coupling");
	configParam(PLEXUS_PARAM, 0.f, 1.f, 0.f, "Plexus topology");
	configParam(SIZE_PARAM, 0.f, 1.f, 0.5f, "Size");
	configParam(DIFFUSE_PARAM, 0.f, 1.f, 0.3f, "Diffuse");
	configParam(DECAY_PARAM, 0.f, 1.f, 0.45f, "Decay");
	configParam(COLOR_PARAM, 0.f, 1.f, 0.55f, "Color");
	configParam(SKEW_PARAM, 0.f, 0.5f, 0.25f, "Skew amount");
	configButton(SKEW_MODE_PARAM, "Skew mode");

	for (int id = ATT_MIX_PARAM; id <= ATT_COLOR_PARAM; ++id)
		configParam(id, -1.f, 1.f, 0.f, "CV amount");

	configInput(AUDIO_L_INPUT, "Audio left / mono");
	configInput(AUDIO_R_INPUT, "Audio right");
	configInput(MIX_CV_INPUT, "Mix CV");
	configInput(COUPLE_CV_INPUT, "Couple CV");
	configInput(PLEXUS_CV_INPUT, "Plexus CV");
	configInput(SIZE_CV_INPUT, "Size CV");
	configInput(DIFFUSE_CV_INPUT, "Diffuse CV");
	configInput(DECAY_CV_INPUT, "Decay CV");
	configInput(COLOR_CV_INPUT, "Color CV");
	configInput(SEND_INPUT, "Send gate");

	configOutput(AUDIO_L_OUTPUT, "Audio left");
	configOutput(AUDIO_R_OUTPUT, "Audio right");
	configOutput(CV_OUTPUT, "Envelope follower CV");

	configLight(SKEW_INVERSE_LIGHT, "Skew inverse");
	configLight(SKEW_TANDEM_LIGHT, "Skew tandem");

	configBypass(AUDIO_L_INPUT, AUDIO_L_OUTPUT);
	configBypass(AUDIO_R_INPUT, AUDIO_R_OUTPUT);

	engine.prepare(48000.f);

	getParamQuantity(SIZE_PARAM)->description = "Room size at low Plexus; repeat time at high Plexus.";
	getParamQuantity(PLEXUS_PARAM)->description = "Morphs from a dense feedback network to discrete echoes and a single repeat.";
	getParamQuantity(COUPLE_PARAM)->description = "Dual-mono through fully intertwined stereo.";
	getParamQuantity(DIFFUSE_PARAM)->description = "Diffusion, early reflections, high-frequency absorption, and low body.";
	getParamQuantity(COLOR_PARAM)->description = "Feedback and output tilt: dark counterclockwise, bright clockwise.";
	getParamQuantity(SKEW_PARAM)->description = "Spreads Plexus, Size, and Color between channels.";
}

void Plexweave::process(const ProcessArgs& args) {
	if (params[SKEW_MODE_PARAM].getValue() > 0.5f && skewTrigger.process(1.f)) {
		skewMode = (skewMode + 1) % 3;
	}
	else if (params[SKEW_MODE_PARAM].getValue() <= 0.5f) {
		skewTrigger.process(0.f);
	}

	lights[SKEW_INVERSE_LIGHT].setBrightness(skewMode == 1 ? 1.f : 0.f);
	lights[SKEW_TANDEM_LIGHT].setBrightness(skewMode == 2 ? 1.f : 0.f);

	PlexusControls c;
	c.level = params[LEVEL_PARAM].getValue();
	c.mix = params[MIX_PARAM].getValue();
	c.couple = params[COUPLE_PARAM].getValue();
	c.plexus = params[PLEXUS_PARAM].getValue();
	c.size = params[SIZE_PARAM].getValue();
	c.diffuse = params[DIFFUSE_PARAM].getValue();
	c.decay = params[DECAY_PARAM].getValue();
	c.color = params[COLOR_PARAM].getValue();
	c.skew = params[SKEW_PARAM].getValue();
	c.skewMode = skewMode;
	c.send = !inputs[SEND_INPUT].isConnected() || inputs[SEND_INPUT].getVoltage() > 1.f;

	c.mixCv = inputs[MIX_CV_INPUT].getVoltage();
	c.coupleCv = inputs[COUPLE_CV_INPUT].getVoltage();
	c.plexusCv = inputs[PLEXUS_CV_INPUT].getVoltage();
	c.sizeCv = inputs[SIZE_CV_INPUT].getVoltage();
	c.diffuseCv = inputs[DIFFUSE_CV_INPUT].getVoltage();
	c.decayCv = inputs[DECAY_CV_INPUT].getVoltage();
	c.colorCv = inputs[COLOR_CV_INPUT].getVoltage();

	c.mixAtten = params[ATT_MIX_PARAM].getValue();
	c.coupleAtten = params[ATT_COUPLE_PARAM].getValue();
	c.plexusAtten = params[ATT_PLEXUS_PARAM].getValue();
	c.sizeAtten = params[ATT_SIZE_PARAM].getValue();
	c.diffuseAtten = params[ATT_DIFFUSE_PARAM].getValue();
	c.decayAtten = params[ATT_DECAY_PARAM].getValue();
	c.colorAtten = params[ATT_COLOR_PARAM].getValue();

	c.leftConnected = inputs[AUDIO_L_INPUT].isConnected();
	c.rightConnected = inputs[AUDIO_R_INPUT].isConnected();

	PlexusIO in;
	in.l = inputs[AUDIO_L_INPUT].getVoltage() / 5.f;
	in.r = inputs[AUDIO_R_INPUT].getVoltage() / 5.f;
	PlexusIO out;
	engine.process(c, in, out);

	outputs[AUDIO_L_OUTPUT].setVoltage(out.l * 5.f);
	outputs[AUDIO_R_OUTPUT].setVoltage(out.r * 5.f);
	outputs[CV_OUTPUT].setVoltage(std::max(0.f, std::min(10.f, engine.status.envelope * 10.f)));

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Plexweave::publishSnapshot() {
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	PlexweaveSnapshot& s = snapshots[next];
	const PlexusStatus& st = engine.status;
	s.size = st.size;
	s.plexus = st.plexus;
	s.decay = st.decay;
	s.diffuse = st.diffuse;
	s.color = st.color;
	s.couple = st.couple;
	s.skew = st.skew;
	s.skewMode = st.skewMode;
	s.sizeMs = st.sizeMs;
	s.echoMs = st.echoMs;
	s.rt60 = st.rt60;
	s.envelope = st.envelope;
	s.wetL = st.wetL;
	s.wetR = st.wetR;
	s.activePaths = st.activePaths;
	s.send = st.send;
	snapshotIndex.store(next, std::memory_order_release);
}

void Plexweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.prepare(e.sampleRate);
}

void Plexweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	skewMode = 0;
}

json_t* Plexweave::dataToJson() {
	json_t* rootJ = json_object();
	json_object_set_new(rootJ, "skewMode", json_integer(skewMode));
	return rootJ;
}

void Plexweave::dataFromJson(json_t* rootJ) {
	json_t* modeJ = json_object_get(rootJ, "skewMode");
	if (modeJ)
		skewMode = std::max(0, std::min(2, (int) json_integer_value(modeJ)));
}

Model* modelPlexweave = createModel<Plexweave, PlexweaveWidget>("Plexweave");

} // namespace tapefield
