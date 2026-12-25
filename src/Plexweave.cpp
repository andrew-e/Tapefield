#include "Plexweave.hpp"

#include <algorithm>
#include <cmath>

#include "plugin.hpp"
#include "ui/PlexweaveWidget.hpp"

namespace tapefield {

Plexweave::Plexweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(LEVEL_PARAM, 0.f, 1.f, 0.75f, "Input level", " dB", 0.f, 48.f, -36.f);
	configParam(MIX_PARAM, 0.f, 1.f, 0.5f, "Dry/wet mix", "%", 0.f, 100.f);
	configParam(COUPLE_PARAM, 0.f, 1.f, 0.f, "Link (stereo coupling)", "%", 0.f, 100.f);
	configParam(PLEXUS_PARAM, 0.f, 1.f, 0.f, "Weave (network topology)", "%", 0.f, 100.f);
	configParam(SIZE_PARAM, 0.f, 1.f, 0.5f, "Size (shortest path)", " ms", 32.f, 2.5f);
	configParam(DIFFUSE_PARAM, 0.f, 1.f, 0.3f, "Diffuse", "%", 0.f, 100.f);
	configParam(DECAY_PARAM, 0.f, 1.f, 0.45f, "Decay", "%", 0.f, 100.f);
	configParam(COLOR_PARAM, 0.f, 1.f, 0.55f, "Color", "%", 0.f, 100.f);
	configParam(SKEW_PARAM, 0.f, 0.5f, 0.25f, "Skew amount", "%", 0.f, 200.f);
	configButton(SKEW_MODE_PARAM, "Skew mode (off / inverse / tandem)");

	const char* attNames[] = {"Mix", "Link", "Weave", "Size", "Diffuse", "Decay", "Color"};
	for (int id = ATT_MIX_PARAM; id <= ATT_COLOR_PARAM; ++id)
		configParam(id, -1.f, 1.f, 0.f, std::string(attNames[id - ATT_MIX_PARAM]) + " CV amount", "%", 0.f, 100.f);

	configInput(AUDIO_L_INPUT, "Audio left / mono");
	configInput(AUDIO_R_INPUT, "Audio right");
	configInput(MIX_CV_INPUT, "Mix CV");
	configInput(COUPLE_CV_INPUT, "Link CV");
	configInput(PLEXUS_CV_INPUT, "Weave CV");
	configInput(SIZE_CV_INPUT, "Size CV");
	configInput(DIFFUSE_CV_INPUT, "Diffuse CV");
	configInput(DECAY_CV_INPUT, "Decay CV");
	configInput(COLOR_CV_INPUT, "Color CV");
	configInput(SEND_INPUT, "Send gate (normalled open)");

	configOutput(AUDIO_L_OUTPUT, "Audio left");
	configOutput(AUDIO_R_OUTPUT, "Audio right");
	configOutput(CV_OUTPUT, "Envelope follower CV (0-8 V)");

	configLight(SKEW_INVERSE_LIGHT, "Skew inverse");
	configLight(SKEW_TANDEM_LIGHT, "Skew tandem");

	configBypass(AUDIO_L_INPUT, AUDIO_L_OUTPUT);
	configBypass(AUDIO_R_INPUT, AUDIO_R_OUTPUT);

	getParamQuantity(DECAY_PARAM)->randomizeEnabled = false;
	getParamQuantity(LEVEL_PARAM)->randomizeEnabled = false;
	getParamQuantity(MIX_PARAM)->randomizeEnabled = false;
	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"How far each strong hit rearranges the network: the path lengths are dealt out again and the space stretches or shrinks, "
		"depending on what is still ringing. Zero is the plain module.");
	engine.prepare(48000.f);
	engine.fold.seed(random::uniform());

	getParamQuantity(SIZE_PARAM)->description = "Room size on the dense side; repeat time on the echo side.";
	getParamQuantity(PLEXUS_PARAM)->description = "Changes how many feedback paths there are and how entangled they are: from one long chain (echoes) to a fully mixed network (dense, reverb-like). Decay time stays constant across the sweep.";
	getParamQuantity(COUPLE_PARAM)->description = "Dual-mono through fully interlaced stereo.";
	getParamQuantity(DIFFUSE_PARAM)->description = "Smears each pass through the network, adds early reflections on the dense side, and absorbs high frequencies over time.";
	getParamQuantity(COLOR_PARAM)->description = "Darker counterclockwise, brighter clockwise, both immediately and over time. Neutral around 1:00.";
	getParamQuantity(SKEW_PARAM)->description = "Offsets Weave, Size and Color between the left and right networks (inverse or tandem).";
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
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);
	if (inputs[SEND_INPUT].isConnected()) {
		sendTrigger.process(inputs[SEND_INPUT].getVoltage(), 0.5f, 1.f);
		sendState = sendTrigger.isHigh();
	}
	else {
		sendState = true;
	}
	c.send = sendState;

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
	in.l = inputs[AUDIO_L_INPUT].getVoltageSum() / 5.f;
	in.r = inputs[AUDIO_R_INPUT].getVoltageSum() / 5.f;
	PlexusIO out;
	engine.process(c, in, out);

	// Mono sum when only one output is patched.
	bool lOut = outputs[AUDIO_L_OUTPUT].isConnected();
	bool rOut = outputs[AUDIO_R_OUTPUT].isConnected();
	float oL = out.l, oR = out.r;
	if (lOut != rOut) {
		float m = 0.5f * (out.l + out.r);
		oL = oR = m;
	}
	outputs[AUDIO_L_OUTPUT].setVoltage(oL * 5.f);
	outputs[AUDIO_R_OUTPUT].setVoltage(oR * 5.f);
	float env = cvOutSource == 1 ? engine.status.inputEnvelope : engine.status.envelope;
	outputs[CV_OUTPUT].setVoltage(clamp(env * 8.f, 0.f, 8.f));

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Plexweave::publishSnapshot() {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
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
	s.density = st.density;
	s.send = st.send;
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Plexweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	if (engine.prepared && engine.sampleRate == e.sampleRate)
		return;
	engine.prepare(e.sampleRate);
}

void Plexweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	skewMode = 0;
}

json_t* Plexweave::dataToJson() {
	json_t* rootJ = json_object();
	json_object_set_new(rootJ, "version", json_integer(2));
	json_object_set_new(rootJ, "skewMode", json_integer(skewMode));
	json_object_set_new(rootJ, "echoAtClockwise", json_boolean(engine.echoAtClockwise));
	json_object_set_new(rootJ, "decayLaw", json_integer(engine.decayLaw));
	json_object_set_new(rootJ, "cvOutSource", json_integer(cvOutSource));
	return rootJ;
}

void Plexweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateWild(this, WILD_PARAM, rootJ);
}

void Plexweave::dataFromJson(json_t* rootJ) {
	json_t* modeJ = json_object_get(rootJ, "skewMode");
	if (modeJ)
		skewMode = std::max(0, std::min(2, (int) json_integer_value(modeJ)));
	if (json_t* j = json_object_get(rootJ, "echoAtClockwise"))
		engine.echoAtClockwise = json_boolean_value(j);
	if (json_t* j = json_object_get(rootJ, "decayLaw"))
		engine.decayLaw = clamp((int) json_integer_value(j), 0, 1);
	if (json_t* j = json_object_get(rootJ, "cvOutSource"))
		cvOutSource = clamp((int) json_integer_value(j), 0, 1);
}

Model* modelPlexweave = createModel<Plexweave, PlexweaveWidget>("Plexweave");

} // namespace tapefield
