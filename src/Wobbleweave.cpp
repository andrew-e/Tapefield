#include "Wobbleweave.hpp"

#include <algorithm>
#include <cmath>

#include "plugin.hpp"
#include "ui/WobbleweaveWidget.hpp"

namespace tapefield {

Wobbleweave::Wobbleweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(EGO_ID_PARAM, 0.f, 1.f, 0.5f, "Spread", "%", 0.f, 100.f);
	configParam(WOGGLE_PARAM, 0.f, 1.f, 0.2f, "Wobble loop time", " ms", 50.f, 20.f);
	configParam(SPEED_PARAM, 0.f, 1.f, 0.5f, "Speed", " Hz", 2400.f, 1.f / 60.f);
	configParam(SPEED_ATT_PARAM, 0.f, 1.f, 0.f, "Speed CV amount", "%", 0.f, 100.f);
	configButton(DISTURB_PARAM, "Sample (press) / hold (keep pressed)");

	configInput(EGO_INPUT, "Sample (S&H) input");
	configInput(INFLUENCE_INPUT, "Steer CV / audio");
	configInput(SPEED_CV_INPUT, "Speed CV (normalled to +8 V)");
	configInput(EXT_CLOCK_INPUT, "External S&H clock");

	configOutput(SMOOTH_VCO_OUTPUT, "Smooth oscillator");
	configOutput(RING_MOD_OUTPUT, "Ring modulator");
	configOutput(WOGGLE_VCO_OUTPUT, "Wobble oscillator");
	configOutput(STEPPED_OUTPUT, "Stepped CV");
	configOutput(SMOOTH_CV_OUTPUT, "Smooth CV");
	configOutput(WOGGLE_CV_OUTPUT, "Wobble CV");
	configOutput(BURST_OUTPUT, "Burst gates");
	configOutput(CLOCK_OUTPUT, "Internal clock");

	configLight(SYSTEM_CLOCK_LIGHT, "S&H clock");
	configLight(INTERNAL_CLOCK_LIGHT, "Internal clock");
	configLight(BURST_LIGHT, "Burst");
	configLight(STEPPED_LIGHT, "Stepped level");

	getParamQuantity(EGO_ID_PARAM)->description =
		"Counterclockwise: values cluster around the last one (or follow the Sample input when patched). "
		"Clockwise: full-range random values.";
	getParamQuantity(WOGGLE_PARAM)->description =
		"Response time of the phase-locked Wobble loop. Counterclockwise is fast and ringing; clockwise is slow and damped.";
	getParamQuantity(SPEED_PARAM)->description = "Internal clock rate; also sets the Smooth lag.";
	getParamQuantity(SPEED_ATT_PARAM)->description =
		"Amount of the Speed CV input. Unpatched, the input is +8 V, so this pushes the clock up to about 200 Hz.";

	configWild(this, WILD_PARAM, WILD_CV_INPUT,
		"How hard Wobble CV pulls on the internal clock that drives it, so time bunches up and hesitates. Zero is a steady clock.");
	engine.prepare(48000.f);
	engine.seed(random::u32() | 1u);
}

void Wobbleweave::process(const ProcessArgs& args) {
	if (reseedRequest.exchange(false))
		engine.seed(random::u32() | 1u);

	WobbleControls c;
	c.egoId = params[EGO_ID_PARAM].getValue();
	c.woggle = params[WOGGLE_PARAM].getValue();
	c.speed = params[SPEED_PARAM].getValue();
	c.speedAtten = params[SPEED_ATT_PARAM].getValue();
	c.speedCvConnected = inputs[SPEED_CV_INPUT].isConnected();
	c.speedCv = inputs[SPEED_CV_INPUT].getVoltage();
	c.egoConnected = inputs[EGO_INPUT].isConnected();
	c.influenceConnected = inputs[INFLUENCE_INPUT].isConnected();
	c.externalClockConnected = inputs[EXT_CLOCK_INPUT].isConnected();
	c.ego = inputs[EGO_INPUT].getVoltage();
	c.influence = inputs[INFLUENCE_INPUT].getVoltage();
	c.externalClock = inputs[EXT_CLOCK_INPUT].getVoltage();
	c.disturb = params[DISTURB_PARAM].getValue() > 0.5f;
	c.wild = wildAmount(this, WILD_PARAM, WILD_CV_INPUT);

	WobbleOutputs out;
	engine.process(c, out);

	outputs[SMOOTH_VCO_OUTPUT].setVoltage(out.smoothVco);
	outputs[RING_MOD_OUTPUT].setVoltage(out.ringMod);
	outputs[WOGGLE_VCO_OUTPUT].setVoltage(out.woggleVco);
	outputs[STEPPED_OUTPUT].setVoltage(out.steppedCv);
	outputs[SMOOTH_CV_OUTPUT].setVoltage(out.smoothCv);
	outputs[WOGGLE_CV_OUTPUT].setVoltage(out.woggleCv);
	outputs[BURST_OUTPUT].setVoltage(out.burst);
	outputs[CLOCK_OUTPUT].setVoltage(out.clock);

	const WobbleStatus& st = engine.status;
	if (++lightCounter >= 32) {
		lightCounter = 0;
		float lt = args.sampleTime * 32.f;
		// S&H clock light: follows the clock that drives the S&H, plus a
		// short flash on each sample so fast triggers stay visible.
		bool level = c.externalClockConnected ? st.extClockHigh : st.clockHigh;
		float sys = std::max(level ? 0.6f : 0.f, st.samplePulse);
		lights[SYSTEM_CLOCK_LIGHT].setBrightnessSmooth(sys, lt);
		lights[INTERNAL_CLOCK_LIGHT].setBrightness(st.clockHigh ? 0.85f : 0.f);
		lights[BURST_LIGHT].setBrightness(st.burstGate > 0.5f ? 1.f : 0.f);
		lights[STEPPED_LIGHT].setBrightnessSmooth(clamp(st.stepped, 0.f, 1.f), lt);
	}

	// Display trace: time-based decimation so a screen shows about two clock cycles.
	float traceSeconds = clamp(2.f / std::max(0.01f, st.clockHz) / 64.f, 0.001f, 1.f);
	int traceInterval = std::max(1, (int) (traceSeconds * args.sampleRate));
	if (++traceCounter >= traceInterval) {
		traceCounter = 0;
		traceStepped[traceWrite] = st.stepped;
		traceSmooth[traceWrite] = st.smooth;
		traceWoggle[traceWrite] = st.woggleCv;
		traceWrite = (traceWrite + 1) % 64;
	}
	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Wobbleweave::publishSnapshot() {
	snapshotSeq.fetch_add(1, std::memory_order_acq_rel);
	int old = snapshotIndex.load(std::memory_order_relaxed);
	int next = 1 - old;
	WobbleSnapshot& s = snapshots[next];
	const WobbleStatus& st = engine.status;
	s.egoId = st.egoId;
	s.woggle = st.woggle;
	s.speed = st.speed;
	s.clockHz = st.clockHz;
	s.stepped = st.stepped;
	s.smooth = st.smooth;
	s.woggleCv = st.woggleCv;
	s.burstGate = st.burstGate;
	s.clockHigh = st.clockHigh;
	s.frozen = st.frozen;
	s.sampleTick = st.samplePulse > 0.08f;
	s.traceWrite = traceWrite;
	std::copy(traceStepped, traceStepped + 64, s.traceStepped);
	std::copy(traceSmooth, traceSmooth + 64, s.traceSmooth);
	std::copy(traceWoggle, traceWoggle + 64, s.traceWoggle);
	snapshotIndex.store(next, std::memory_order_release);
	snapshotSeq.fetch_add(1, std::memory_order_release);
}

void Wobbleweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	// Coefficients only: Rack also sends this when the module is added, and
	// state (including the random seed) must survive it.
	engine.setSampleRate(e.sampleRate);
}

void Wobbleweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	engine.seed(random::u32() | 1u);
	for (int i = 0; i < 64; ++i) {
		traceStepped[i] = 0.f;
		traceSmooth[i] = 0.f;
		traceWoggle[i] = 0.f;
	}
	traceWrite = 0;
}

json_t* Wobbleweave::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(2));
	json_object_set_new(root, "detector", json_integer(engine.detector));
	json_object_set_new(root, "sampleSource", json_integer(engine.sampleSource));
	json_object_set_new(root, "burstRule", json_integer(engine.burstRule));
	// The analog state, so a held value survives a reload.
	json_object_set_new(root, "stepped", json_real(engine.stepped));
	json_object_set_new(root, "smooth", json_real(engine.s2));
	json_object_set_new(root, "loop", json_real(engine.vc));
	return root;
}

void Wobbleweave::paramsFromJson(json_t* rootJ) {
	Module::paramsFromJson(rootJ);
	migrateWild(this, WILD_PARAM, rootJ);
}

void Wobbleweave::dataFromJson(json_t* root) {
	if (json_t* j = json_object_get(root, "detector"))
		engine.detector = clamp((int) json_integer_value(j), 0, 1);
	if (json_t* j = json_object_get(root, "sampleSource"))
		engine.sampleSource = clamp((int) json_integer_value(j), 0, 1);
	if (json_t* j = json_object_get(root, "burstRule"))
		engine.burstRule = clamp((int) json_integer_value(j), 0, 1);
	if (json_t* j = json_object_get(root, "stepped"))
		engine.stepped = clamp((float) json_number_value(j), -10.f, 10.f);
	if (json_t* j = json_object_get(root, "smooth")) {
		engine.s2 = clamp((float) json_number_value(j), -10.f, 10.f);
		engine.s1 = 0.f;
		engine.smooth = engine.s2;
	}
	if (json_t* j = json_object_get(root, "loop"))
		engine.vc = engine.vloop = clamp((float) json_number_value(j), 0.f, 10.f);
}

Model* modelWobbleweave = createModel<Wobbleweave, WobbleweaveWidget>("Wobbleweave");

} // namespace tapefield
