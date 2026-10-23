#include "Wobbleweave.hpp"

#include <algorithm>
#include <cmath>

#include "ui/WobbleweaveWidget.hpp"

namespace tapefield {

Wobbleweave::Wobbleweave() {
	config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

	configParam(EGO_ID_PARAM, 0.f, 1.f, 0.5f, "Ego/Id balance");
	configParam(WOGGLE_PARAM, 0.f, 1.f, 0.2f, "Woggle");
	configParam(SPEED_PARAM, 0.f, 1.f, 0.5f, "Speed / chaos");
	configParam(SPEED_ATT_PARAM, 0.f, 1.f, 0.f, "Speed CV amount");
	configButton(DISTURB_PARAM, "Disturb");

	configInput(EGO_INPUT, "Ego / external sample input");
	configInput(INFLUENCE_INPUT, "Influence CV / audio");
	configInput(SPEED_CV_INPUT, "Speed CV");
	configInput(EXT_CLOCK_INPUT, "External clock");

	configOutput(SMOOTH_VCO_OUTPUT, "Smooth VCO");
	configOutput(RING_MOD_OUTPUT, "Ring mod");
	configOutput(WOGGLE_VCO_OUTPUT, "Woggle VCO");
	configOutput(STEPPED_OUTPUT, "Stepped CV");
	configOutput(SMOOTH_CV_OUTPUT, "Smooth CV");
	configOutput(WOGGLE_CV_OUTPUT, "Woggle CV");
	configOutput(BURST_OUTPUT, "Burst gate");
	configOutput(CLOCK_OUTPUT, "Internal clock");

	configLight(SYSTEM_CLOCK_LIGHT, "System / sample clock");
	configLight(INTERNAL_CLOCK_LIGHT, "Internal clock");
	configLight(BURST_LIGHT, "Burst");

	getParamQuantity(EGO_ID_PARAM)->description = "Counterclockwise: external / narrow random range. Clockwise: internal noise / full range.";
	getParamQuantity(WOGGLE_PARAM)->description = "Damping and lock time of the Woggle loop. Counterclockwise is fast and chirpy; clockwise is slow and damped.";
	getParamQuantity(SPEED_PARAM)->description = "Internal clock rate and Smooth CV lag time.";
	getParamQuantity(SPEED_ATT_PARAM)->description = "Unipolar amount for the Speed CV input, normalled to +8 V.";

	engine.prepare(48000.f);
	engine.rng = random::u32() | 1u;
}

void Wobbleweave::process(const ProcessArgs& args) {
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

	lights[SYSTEM_CLOCK_LIGHT].setBrightness(engine.status.samplePulse > 0.08f ? 1.f : 0.f);
	lights[INTERNAL_CLOCK_LIGHT].setBrightness(engine.status.clockHigh ? 0.85f : 0.f);
	lights[BURST_LIGHT].setBrightness(engine.status.burstGate > 0.5f ? 1.f : 0.f);

	if (++traceCounter >= 48) {
		traceCounter = 0;
		traceStepped[traceWrite] = engine.status.stepped;
		traceSmooth[traceWrite] = engine.status.smooth;
		traceWoggle[traceWrite] = engine.status.woggleCv;
		traceWrite = (traceWrite + 1) % 64;
	}
	if (++publishCounter >= 32) {
		publishCounter = 0;
		publishSnapshot();
	}
}

void Wobbleweave::publishSnapshot() {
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
}

void Wobbleweave::onSampleRateChange(const SampleRateChangeEvent& e) {
	engine.prepare(e.sampleRate);
}

void Wobbleweave::onReset(const ResetEvent& e) {
	Module::onReset(e);
	engine.reset();
	engine.rng = random::u32() | 1u;
	for (int i = 0; i < 64; ++i) {
		traceStepped[i] = 0.f;
		traceSmooth[i] = 0.f;
		traceWoggle[i] = 0.f;
	}
	traceWrite = 0;
}

Model* modelWobbleweave = createModel<Wobbleweave, WobbleweaveWidget>("Wobbleweave");

} // namespace tapefield
