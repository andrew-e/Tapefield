#include "Mimeoweave.hpp"

#include <algorithm>
#include <cmath>

#include "ReadoutQuantity.hpp"
#include "plugin.hpp"
#include "ui/MimeoweaveWidget.hpp"

namespace tapefield {

namespace {
int zoneAt(float knob) {
	return clamp((int) std::floor(knob * 8.f * 0.99999f), 0, 7);
}

struct ZoneQuantity : ReadoutQuantity {
	float shown(float knob) override {
		return (float) zoneAt(knob);
	}
	float knobFor(float zone) override {
		return (clamp(std::round(zone), 0.f, 7.f) + 0.5f) / 8.f;
	}
	std::string format(float zone) override {
		return string::f("%.0f", zone);
	}
	std::string words() override {
		const int z = zoneAt(getValue());
		float lo = MimeoEngine::zoneLo(z) * 1000.f, hi = MimeoEngine::zoneHi(z) * 1000.f;
		auto fmt = [](float ms) { return ms >= 1000.f ? string::f("%.2f s", ms / 1000.f) : string::f("%.1f ms", ms); };
		return string::f(" (%s - %s)", fmt(lo).c_str(), fmt(hi).c_str());
	}
};

// Always in milliseconds, so that a typed number has one meaning in every Zone.
struct RateQuantity : ReadoutQuantity {
	void range(float& lo, float& hi) {
		const int z = zoneAt(module ? module->params[Mimeoweave::ZONE_PARAM].getValue() : 0.43f);
		lo = MimeoEngine::zoneLo(z) * 1000.f;
		hi = MimeoEngine::zoneHi(z) * 1000.f;
	}
	float shown(float knob) override {
		float lo, hi;
		range(lo, hi);
		return lo * std::pow(hi / lo, 1.f - clamp(knob, 0.f, 1.f));
	}
	float knobFor(float ms) override {
		float lo, hi;
		range(lo, hi);
		return 1.f - std::log(ms / lo) / std::log(hi / lo);
	}
	std::string format(float ms) override {
		return string::f("%.1f", ms);
	}
	std::string words() override {
		return " ms";
	}
	float convert(float number, const std::string& unit, const std::string&) override {
		return !unit.empty() && unit[0] == 's' ? number * 1000.f : number;
	}
};
} // namespace

Mimeoweave::Mimeoweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
	configParam(MIX_PARAM, 0.f, 1.f, 0.5f, "Mix", "%", 0.f, 100.f);
	configParam(REPEATS_PARAM, 0.f, 1.f, 0.4f, "Repeats", "%", 0.f, 100.f);
	configParam(HALO_PARAM, 0.f, 1.f, 0.2f, "Smear", "%", 0.f, 100.f);
	configParam<ZoneQuantity>(ZONE_PARAM, 0.f, 1.f, 0.43f, "Zone");
	configParam(COLOR_PARAM, 0.f, 1.f, 0.8f, "Color", "%", 0.f, 100.f);
	configParam<RateQuantity>(RATE_PARAM, 0.f, 1.f, 0.5f, "Rate (repeat time, unclocked)");
	configButton(HOLD_PARAM, "Hold");
	configButton(FLIP_PARAM, "Flip");
	configButton(SKEW_PARAM, "Skew (press) / Ping Pong (hold)");
	configParam(ATT_ZONE_PARAM, -1.f, 1.f, 0.f, "Zone CV amount");
	configParam(ATT_COLOR_PARAM, -1.f, 1.f, 0.f, "Color CV amount");
	configParam(ATT_RATE_PARAM, -1.f, 1.f, 0.f, "Rate CV amount");

	configInput(AUDIO_L_INPUT, "Audio left / mono");
	configInput(AUDIO_R_INPUT, "Audio right");
	configInput(MIX_CV_INPUT, "Mix CV (0-8 V)");
	configInput(REPEATS_CV_INPUT, "Repeats CV (0-5 V)");
	configInput(HALO_CV_INPUT, "Smear CV (0-5 V)");
	configInput(ZONE_CV_INPUT, "Zone CV (0-5 V)");
	configInput(COLOR_CV_INPUT, "Color CV (0-5 V)");
	configInput(RATE_CV_INPUT, "Rate CV (0-5 V)");
	configInput(MICRO_RATE_INPUT, "Doppler CV (+-3 V, unattenuated)");
	configInput(HOLD_INPUT, "Hold gate");
	configInput(FLIP_INPUT, "Flip gate");
	configInput(TEMPO_INPUT, "Tempo clock");

	configOutput(AUDIO_L_OUTPUT, "Audio left");
	configOutput(AUDIO_R_OUTPUT, "Audio right");
	configOutput(RATE_OUTPUT, "Repeat-rate trigger");

	configLight(HOLD_LIGHT, "Hold");
	configLight(FLIP_LIGHT, "Flip");
	configLight(SKEW_LIGHT, "Skew / Ping Pong");

	configBypass(AUDIO_L_INPUT, AUDIO_L_OUTPUT);
	configBypass(AUDIO_R_INPUT, AUDIO_R_OUTPUT);

	getParamQuantity(MIX_PARAM)->description = "Dry/wet mix. When Mix CV is patched, this becomes a CV attenuator.";
	getParamQuantity(REPEATS_PARAM)->description = "Feedback / number of repeats. At maximum the delay can self-oscillate.";
	getParamQuantity(HALO_PARAM)->description = "Stereo diffusion of the repeats. Mostly on the output; it enters the feedback path near maximum.";
	getParamQuantity(ZONE_PARAM)->description = "Selects one of eight nested delay-time zones.";
	getParamQuantity(COLOR_PARAM)->description = "Morphing filter and saturation applied to every repeat: dark and lossy counterclockwise, transparent around 3:00, thin and gritty fully clockwise.";
	getParamQuantity(RATE_PARAM)->description = "Repeat rate within the current zone (clockwise = faster). With a Tempo clock it selects 13 clock divisions.";

	getParamQuantity(REPEATS_PARAM)->randomizeEnabled = false;
	getParamQuantity(MIX_PARAM)->randomizeEnabled = false;

	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"How often a repeat is misheard and comes back at another multiple of the repeat time. Zero is the plain module.");
	engine.prepare(48000.f);
	engine.fold.seed(random::uniform());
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
	if (holdGateTrigger.process(inputs[HOLD_INPUT].getVoltage(), 1.f, 2.5f) && inputs[HOLD_INPUT].isConnected())
		hold = !hold;
	if (flipGateTrigger.process(inputs[FLIP_INPUT].getVoltage(), 1.f, 2.5f) && inputs[FLIP_INPUT].isConnected())
		flip = !flip;

	// Skew button: a short press toggles Skew (or leaves Ping Pong); holding
	// for half a second engages Ping Pong at the threshold.
	bool skewButton = params[SKEW_PARAM].getValue() > 0.5f;
	if (skewButton && !skewButtonPrev) {
		skewHoldTime = 0.f;
		skewLongFired = false;
	}
	if (skewButton) {
		skewHoldTime += args.sampleTime;
		if (!skewLongFired && skewHoldTime >= 0.5f) {
			skewLongFired = true;
			pingPong = !pingPong;
		}
	}
	else if (skewButtonPrev && !skewLongFired) {
		if (pingPong)
			pingPong = false;
		else
			skewOn = !skewOn;
	}
	skewButtonPrev = skewButton;

	lights[HOLD_LIGHT].setBrightness(hold ? 1.f : 0.f);
	lights[FLIP_LIGHT].setBrightness(flip ? 1.f : 0.f);
	if (++lightCounter >= 64) {
		lightCounter = 0;
		flashPhase += args.sampleTime * 64.f * 2.f;
		if (flashPhase >= 1.f)
			flashPhase -= 1.f;
		float skewLight = skewOn ? 1.f : 0.f;
		if (pingPong)
			skewLight = flashPhase < 0.5f ? 1.f : 0.15f;
		lights[SKEW_LIGHT].setBrightness(skewLight);
	}

	MimeoControls c;
	c.mix = params[MIX_PARAM].getValue();
	c.repeats = params[REPEATS_PARAM].getValue();
	c.halo = params[HALO_PARAM].getValue();
	c.zone = params[ZONE_PARAM].getValue();
	c.color = params[COLOR_PARAM].getValue();
	c.rate = params[RATE_PARAM].getValue();
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);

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
	c.audioL = inputs[AUDIO_L_INPUT].getVoltageSum() / 5.f;
	c.audioR = inputs[AUDIO_R_INPUT].getVoltageSum() / 5.f;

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
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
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
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Mimeoweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	// Rack also sends this when the module is added; only reallocate when the
	// rate really changes, and keep the persisted Skew state either way.
	if (engine.prepared && engine.sampleRate == e.sampleRate)
		return;
	float base = engine.skewBase, off = engine.skewOffset, offL = engine.skewOffL, offR = engine.skewOffR;
	engine.prepare(e.sampleRate);
	engine.skewBase = base;
	engine.skewOffset = off;
	engine.skewOffL = offL;
	engine.skewOffR = offR;
	engine.skewPrev = skewOn;
}

void Mimeoweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	hold = flip = skewOn = pingPong = swap = false;
	holdPrev = flipPrev = skewButtonPrev = false;
	skewHoldTime = 0.f;
	inputGainStep = 1;
}

json_t* Mimeoweave::dataToJson() {
	json_t* rootJ = json_object();
	json_object_set_new(rootJ, "inputGainStep", json_integer(inputGainStep));
	json_object_set_new(rootJ, "hold", json_boolean(hold));
	json_object_set_new(rootJ, "flip", json_boolean(flip));
	json_object_set_new(rootJ, "skew", json_boolean(skewOn));
	json_object_set_new(rootJ, "pingPong", json_boolean(pingPong));
	json_object_set_new(rootJ, "swap", json_boolean(swap));
	json_object_set_new(rootJ, "version", json_integer(2));
	json_object_set_new(rootJ, "skewBase", json_real(engine.skewBase));
	json_object_set_new(rootJ, "skewOffset", json_real(engine.skewOffset));
	json_object_set_new(rootJ, "skewOffL", json_real(engine.skewOffL));
	json_object_set_new(rootJ, "skewOffR", json_real(engine.skewOffR));
	json_object_set_new(rootJ, "zone1Exponential", json_boolean(engine.zone1Exponential));
	json_object_set_new(rootJ, "noiseFloor", json_integer(engine.noiseFloor));
	json_object_set_new(rootJ, "crossfadeMs", json_real(engine.crossfadeSeconds * 1000.f));
	return rootJ;
}

void Mimeoweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateWild(this, WILD_PARAM, rootJ);
}

void Mimeoweave::dataFromJson(json_t* rootJ) {
	// Before data version 2, Rate ran the other way (clockwise = longer).
	if (!json_object_get(rootJ, "version"))
		params[RATE_PARAM].setValue(1.f - clamp(params[RATE_PARAM].getValue(), 0.f, 1.f));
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
	if (json_t* j = json_object_get(rootJ, "skewBase"))
		engine.skewBase = json_number_value(j);
	if (json_t* j = json_object_get(rootJ, "skewOffset"))
		engine.skewOffset = json_number_value(j);
	if (json_t* j = json_object_get(rootJ, "skewOffL"))
		engine.skewOffL = json_number_value(j);
	if (json_t* j = json_object_get(rootJ, "skewOffR"))
		engine.skewOffR = json_number_value(j);
	// Restore the Skew edge state so loading doesn't re-engage and reset it.
	engine.skewPrev = skewOn;
	if (json_t* j = json_object_get(rootJ, "zone1Exponential"))
		engine.zone1Exponential = json_boolean_value(j);
	if (json_t* j = json_object_get(rootJ, "noiseFloor"))
		engine.noiseFloor = clamp((int) json_integer_value(j), 0, 2);
	if (json_t* j = json_object_get(rootJ, "crossfadeMs"))
		engine.crossfadeSeconds = clamp((float) json_number_value(j), 2.f, 200.f) / 1000.f;
}

Model* modelMimeoweave = createModel<Mimeoweave, MimeoweaveWidget>("Mimeoweave");

} // namespace tapefield
