#pragma once

#include <cmath>

namespace tapefield {

static const int JUMBLER_CHANNELS = 6;

struct JumblerControls {
	float in[JUMBLER_CHANNELS];
	float rotateKnob;   // -1..1
	float rotateCv;     // volts
	float rotateAtt;    // -1..1
	float radiateKnob;  // 0..1
	float radiateCv;    // volts
	float radiateAtt;   // -1..1

	JumblerControls() {
		for (int i = 0; i < JUMBLER_CHANNELS; ++i)
			in[i] = 0.f;
		rotateKnob = 0.f;
		rotateCv = 0.f;
		rotateAtt = 0.f;
		radiateKnob = 0.f;
		radiateCv = 0.f;
		radiateAtt = 0.f;
	}
};

struct JumblerOutputs {
	float out[JUMBLER_CHANNELS];

	JumblerOutputs() {
		for (int i = 0; i < JUMBLER_CHANNELS; ++i)
			out[i] = 0.f;
	}
};

struct JumblerStatus {
	float rotate;
	float radiate;
	int primary; // output receiving input 1, or -1 when fully faded off
	float outputLevel[JUMBLER_CHANNELS];
	int outputSign[JUMBLER_CHANNELS];

	JumblerStatus() {
		rotate = 0.f;
		radiate = 0.f;
		primary = 0;
		for (int i = 0; i < JUMBLER_CHANNELS; ++i) {
			outputLevel[i] = 0.f;
			outputSign[i] = 0;
		}
	}
};

class JumblerEngine {
public:
	float sampleRate;
	bool prepared;
	JumblerStatus status;

	JumblerEngine();
	void prepare(float rate);
	void setSampleRate(float rate);
	void reset();
	void process(const JumblerControls& c, JumblerOutputs& out);

	float gain(int out, int in) const { return gains[out][in]; }

private:
	float gains[JUMBLER_CHANNELS][JUMBLER_CHANNELS];
	float smoothRotate;
	float smoothRadiate;
	float smoothCoeff;
	float levelDecay;

	static int wrap(int i);
	void updateMatrix(float rotate, float radiate);
};

} // namespace tapefield
