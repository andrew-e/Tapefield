#pragma once

#include <cmath>

namespace tapefield {

static const int ROUTER_CHANNELS = 6;

// Rotate/Blend 6x6 router. The routing matrix is circulant: every input sees
// the same pattern, shifted by its own index, so only six coefficients are
// computed (gain from input i to output o = coeff[(o - i) mod 6]).
//
// Rotate: noon is 1 to 1. Clockwise, input 1 moves up through outputs 2..6
// and then "beyond" output 6, where every output is off; counterclockwise
// mirrors this. Each position has a clean region with short crossfades
// between neighbours (the clean region shrinks as Blend is raised, so
// transitions get smoother with Blend).
//
// Blend: spreads each routed signal into its circular neighbours; at full
// every input is present in every output at equal level. Gains are
// normalised so a single input's total level never changes.
struct RouterControls {
	float in[ROUTER_CHANNELS];
	float rotateKnob;  // -1..1
	float rotateCv;    // volts
	float rotateAtt;   // -1..1
	float blendKnob;   // 0..1
	float blendCv;     // volts
	float blendAtt;    // -1..1

	RouterControls() {
		for (int i = 0; i < ROUTER_CHANNELS; ++i)
			in[i] = 0.f;
		rotateKnob = 0.f;
		rotateCv = 0.f;
		rotateAtt = 0.f;
		blendKnob = 0.f;
		blendCv = 0.f;
		blendAtt = 0.f;
	}
};

struct RouterOutputs {
	float out[ROUTER_CHANNELS];

	RouterOutputs() {
		for (int i = 0; i < ROUTER_CHANNELS; ++i)
			out[i] = 0.f;
	}
};

struct RouterStatus {
	float rotate;
	float blend;
	int primary; // output receiving input 1 (strongest), or -1 when everything is off
	float outputPos[ROUTER_CHANNELS]; // decaying positive peak (1.0 = 5 V)
	float outputNeg[ROUTER_CHANNELS]; // decaying negative peak (1.0 = 5 V)

	RouterStatus() {
		rotate = 0.f;
		blend = 0.f;
		primary = 0;
		for (int i = 0; i < ROUTER_CHANNELS; ++i) {
			outputPos[i] = 0.f;
			outputNeg[i] = 0.f;
		}
	}
};

class RouterEngine {
public:
	// Rotate steps from noon to either end (the sixth step is "off").
	static constexpr int MAX_SHIFT = 5;
	// Knob smoothing (CV is not smoothed, so audio-rate CV works).
	static constexpr float KNOB_SMOOTH_SECONDS = 0.005f;
	static constexpr float LED_DECAY_SECONDS = 0.08f;
	// Width of the clean region of each Rotate position at Blend 0, as a
	// fraction of a step. It shrinks to 0 as Blend reaches PLATEAU_BLEND.
	static constexpr float PLATEAU = 0.5f;
	static constexpr float PLATEAU_BLEND = 1.f / 3.f;

	float sampleRate;
	bool prepared;
	bool cleanSteps; // option: clean Rotate positions at Blend 0 (default on)
	RouterStatus status;

	RouterEngine();
	void prepare(float rate);
	void setSampleRate(float rate);
	// Clears meters only; the knob smoother keeps gliding (no click on Initialize).
	void reset();
	// Smooths the knobs, applies CV and refreshes the matrix if it changed.
	void updateControls(const RouterControls& c);
	// updateControls(), then mixes c.in into out and updates the meters.
	void process(const RouterControls& c, RouterOutputs& out);
	void mix(const float* in, float* out) const;

	float gain(int out, int in) const {
		return coeff[wrap(out - in)];
	}
	const float* coefficients() const {
		return coeff;
	}

	static int wrap(int i) {
		i %= ROUTER_CHANNELS;
		return i < 0 ? i + ROUTER_CHANNELS : i;
	}
	// Pure function of the (already combined) controls; used by tests.
	static void computeCoefficients(float rotate, float blend, bool cleanSteps, float coeffOut[ROUTER_CHANNELS], int* primaryOut);

private:
	float coeff[ROUTER_CHANNELS];
	float smoothRotate;
	float smoothBlend;
	float smoothCoeff;
	float levelDecay;
	float lastRotate;
	float lastBlend;
	bool lastClean;
	bool matrixValid;
};

} // namespace tapefield
