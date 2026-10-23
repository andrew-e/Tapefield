#include "Mimeoweave.hpp"

#include <algorithm>
#include <cmath>

#include "ui/MimeoweaveWidget.hpp"

namespace tapefield {

Mimeoweave::Mimeoweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
	configParam(MIX_PARAM, 0.f, 1.f, 0.5f, "Mix");
	configParam(REPEATS_PARAM, 0.f, 1.f, 0.4f, "Repeats");
	configParam(HALO_PARAM, 0.f, 1.f, 0.2f, "Halo");
	configParam(ZONE_PARAM, 0.f, 1.f, 0.43f, "Zone");
	configParam(COLOR_PARAM, 0.f, 1.f, 0.75f, "Color");
	configParam(RATE_PARAM, 0.f, 1.f, 0.5f, "Rate");
	configButton(HOLD_PARAM, "Hold");
	configButton(FLIP_PARAM, "Flip");
	configButton(SKEW_PARAM, "Skew / Ping Pong / Swap");
	configParam(ATT_ZONE_PARAM, -1.f, 1.f, 0.f, "Zone CV amount");
	configParam(ATT_COLOR_PARAM, -1.f, 1.f, 0.f, "Color CV amount");
	configParam(ATT_RATE_PARAM, -1.f, 1.f, 0.f, "Rate CV amount");

	configInput(AUDIO_L_INPUT, "Audio left / mono");
	configInput(AUDIO_R_INPUT, "Audio right");
	configInput(MIX_CV_INPUT, "Mix CV");
	configInput(REPEATS_CV_INPUT, "Repeats CV");
	configInput(HALO_CV_INPUT, "Halo CV");
	configInput(ZONE_CV_INPUT, "Zone CV");
	configInput(COLOR_CV_INPUT, "Color CV");
	configInput(RATE_CV_INPUT, "Rate CV");
	configInput(MICRO_RATE_INPUT, "microRate");
	configInput(HOLD_INPUT, "Hold gate");
	configInput(FLIP_INPUT, "Flip gate");
	configInput(TEMPO_INPUT, "Tempo clock");

	configOutput(AUDIO_L_OUTPUT, "Audio left");
	configOutput(AUDIO_R_OUTPUT, "Audio right");
	configOutput(RATE_OUTPUT, "Rate pulse");

	configLight(HOLD_LIGHT, "Hold");
	configLight(FLIP_LIGHT, "Flip");
	configLight(SKEW_LIGHT, "Skew / Ping Pong / Swap");

	configBypass(AUDIO_L_INPUT, AUDIO_L_OUTPUT);
	configBypass(AUDIO_R_INPUT, AUDIO_R_OUTPUT);

	getParamQuantity(MIX_PARAM)->description = "Dry/wet mix. When Mix CV is patched, this becomes a CV attenuator.";
	getParamQuantity(REPEATS_PARAM)->description = "Feedback / number of repeats. At maximum the delay can self-oscillate.";
	getParamQuantity(HALO_PARAM)->description = "Diffusion and stereo smear in the feedback path.";
	getParamQuantity(ZONE_PARAM)->description = "Selects one of eight nested delay-time zones.";
	getParamQuantity(COLOR_PARAM)->description = "Morphing feedback filter network; neutral around 3:00.";
	getParamQuantity(RATE_PARAM)->description = "Repeat time within the current zone.";

	engine.prepare(48000.f);
}

float Mimeoweave::inputGainDb() const {
	static const float db[] = {-3.f, 0.f, 3.f, 6.f};
	return db[std::max(0, std::min(3, inputGainStep))];
}

void Mimeoweave::process(const ProcessArgs& args) {
	// Hold/Flip gate and button state.
	bool holdButton = params[HOLD_PARAM].getValue() > 0.5f;
	bool flipButton = params[FLIP_PARAM].getValue() > 0.5f;
	if (holdButton && !holdPrev)
		hold = !hold;
	holdPrev = holdButton;
	if (flipButton && !flipPrev)
		flip = !flip;
	flipPrev = flipButton;
	if (holdGateTrigger.process(inputs[HOLD_INPUT].getVoltage()) && inputs[HOLD_INPUT].isConnected())
		hold = !hold;
	if (flipGateTrigger.process(inputs[FLIP_INPUT].getVoltage()) && inputs[FLIP_INPUT].isConnected())
		flip = !flip;

	bool skewButton = params[SKEW_PARAM].getValue() > 0.5f;
	if (skewButton && !skewButtonPrev) {
		skewHoldTime = 0.f;
	}
	if (skewButton) {
		skewHoldTime += args.sampleTime;
	}
	else if (skewButtonPrev) {
		if (skewHoldTime < 0.35f) {
			skewOn = !skewOn;
			if (skewOn)
				pingPong = swap = false;
		}
		else {
			if (!skewOn)
				pingPong = !pingPong;
			else
				swap = !swap;
		}
	}
	skewButtonPrev = skewButton;

	lights[HOLD_LIGHT].setBrightness(hold ? 1.f : 0.f);
	lights[FLIP_LIGHT].setBrightness(flip ? 1.f : 0.f);
	lights[SKEW_LIGHT].setBrightness((skewOn || pingPong || swap) ? 1.f : 0.f);

	MimeoControls c;
	c.mix = params[MIX_PARAM].getValue();
	c.repeats = params[REPEATS_PARAM].getValue();
	c.halo = params[HALO_PARAM].getValue();
	c.zone = params[ZONE_PARAM].getValue();
	c.color = params[COLOR_PARAM].getValue();
	c.rate = params[RATE_PARAM].getValue();

	c.mixCv = inputs[MIX_CV_INPUT].getVoltage();
	c.repeatsCv = inputs[REPEATS_CV_INPUT].getVoltage();
	c.haloCv = inputs[HALO_CV_INPUT].getVoltage();
	c.zoneCv = inputs[ZONE_CV_INPUT].getVoltage();
	c.colorCv = inputs[COLOR_CV_INPUT].getVoltage();
	c.rateCv = inputs[RATE_CV_INPUT].getVoltage();

	c.mixAtten = params[MIX_PARAM].getValue();
	c.zoneAtten = params[ATT_ZONE_PARAM].getValue();
	c.colorAtten = params[ATT_COLOR_PARAM].getValue();
	c.rateAtten = params[ATT_RATE_PARAM].getValue();

	c.mixCvConnected = inputs[MIX_CV_INPUT].isConnected();
	c.repeatsCvConnected = inputs[REPEATS_CV_INPUT].isConnected();
	c.haloCvConnected = inputs[HALO_CV_INPUT].isConnected();
	c.zoneCvConnected = inputs[ZONE_CV_INPUT].isConnected();
	c.colorCvConnected = inputs[COLOR_CV_INPUT].isConnected();
	c.rateCvConnected = inputs[RATE_CV_INPUT].isConnected();
	c.tempoConnected = inputs[TEMPO_INPUT].isConnected();
	c.tempo = inputs[TEMPO_INPUT].getVoltage();
	c.microRate = inputs[MICRO_RATE_INPUT].getVoltage();
	c.inputGainDb = inputGainDb();
	c.hold = hold;
	c.flip = flip;
	c.skewOn = skewOn;
	c.pingPong = pingPong;
	c.swap = swap;
	c.leftConnected = inputs[AUDIO_L_INPUT].isConnected();
	c.rightConnected = inputs[AUDIO_R_INPUT].isConnected();
	c.audioL = inputs[AUDIO_L_INPUT].getVoltage() / 5.f;
	c.audioR = inputs[AUDIO_R_INPUT].getVoltage() / 5.f;

	MimeoOutputs out;
	engine.process(c, MimeoOutputs(), out);

	outputs[AUDIO_L_OUTPUT].setVoltage(out.l * 5.f);
	outputs[AUDIO_R_OUTPUT].setVoltage(out.r * 5.f);
	outputs[RATE_OUTPUT].setVoltage(out.rate);

	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Mimeoweave::publishSnapshot() {
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	MimeoSnapshot& s = snapshots[next];
	const MimeoStatus& st = engine.status;
	s.zone = st.zone;
	s.rate = st.rate;
	s.delayMs = st.delayMs;
	s.repeats = st.repeats;
	s.halo = st.halo;
	s.color = st.color;
	s.mix = st.mix;
	s.rateHz = st.rateHz;
	s.inputGainDb = st.inputGainDb;
	s.hold = st.hold;
	s.flip = st.flip;
	s.skew = st.skew;
	s.pingPong = st.pingPong;
	s.swap = st.swap;
	s.tempo = st.tempo;
	s.rateHigh = st.rateHigh;
	snapshotIndex.store(next, std::memory_order_release);
}

void Mimeoweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.prepare(e.sampleRate);
}

void Mimeoweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	hold = flip = skewOn = pingPong = swap = false;
	holdPrev = flipPrev = skewButtonPrev = false;
	skewHoldTime = 0.f;
}

json_t* Mimeoweave::dataToJson() {
	json_t* rootJ = json_object();
	json_object_set_new(rootJ, "inputGainStep", json_integer(inputGainStep));
	json_object_set_new(rootJ, "hold", json_boolean(hold));
	json_object_set_new(rootJ, "flip", json_boolean(flip));
	json_object_set_new(rootJ, "skew", json_boolean(skewOn));
	json_object_set_new(rootJ, "pingPong", json_boolean(pingPong));
	json_object_set_new(rootJ, "swap", json_boolean(swap));
	return rootJ;
}

void Mimeoweave::dataFromJson(json_t* rootJ) {
	json_t* gainJ = json_object_get(rootJ, "inputGainStep");
	if (gainJ)
		inputGainStep = std::max(0, std::min(3, (int) json_integer_value(gainJ)));
	json_t* holdJ = json_object_get(rootJ, "hold");
	if (holdJ)
		hold = json_boolean_value(holdJ);
	json_t* flipJ = json_object_get(rootJ, "flip");
	if (flipJ)
		flip = json_boolean_value(flipJ);
	json_t* skewJ = json_object_get(rootJ, "skew");
	if (skewJ)
		skewOn = json_boolean_value(skewJ);
	json_t* pingJ = json_object_get(rootJ, "pingPong");
	if (pingJ)
		pingPong = json_boolean_value(pingJ);
	json_t* swapJ = json_object_get(rootJ, "swap");
	if (swapJ)
		swap = json_boolean_value(swapJ);
}

Model* modelMimeoweave = createModel<Mimeoweave, MimeoweaveWidget>("Mimeoweave");

} // namespace tapefield
