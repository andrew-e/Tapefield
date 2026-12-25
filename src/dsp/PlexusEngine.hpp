#pragma once

#include <array>
#include <cmath>
#include <vector>

#include "EnvelopeFollower.hpp"
#include "Wild.hpp"

namespace tapefield {

struct PlexusControls {
	float level = 0.75f;
	float mix = 0.5f;
	float couple = 0.f;
	float plexus = 0.f;
	float size = 0.5f;
	float diffuse = 0.25f;
	float decay = 0.45f;
	float color = 0.55f;

	float levelCv = 0.f;
	float mixCv = 0.f;
	float coupleCv = 0.f;
	float plexusCv = 0.f;
	float sizeCv = 0.f;
	float diffuseCv = 0.f;
	float decayCv = 0.f;
	float colorCv = 0.f;

	float levelAtten = 0.f;
	float mixAtten = 0.f;
	float coupleAtten = 0.f;
	float plexusAtten = 0.f;
	float sizeAtten = 0.f;
	float diffuseAtten = 0.f;
	float decayAtten = 0.f;
	float colorAtten = 0.f;

	float skew = 0.f;
	int skewMode = 0; // 0 off, 1 inverse, 2 tandem
	float wild = 0.f; // 0..1, knob plus CV
	bool send = true;
	bool leftConnected = false;
	bool rightConnected = false;
};

struct PlexusIO {
	float l = 0.f; // 1.0 = 5 V
	float r = 0.f;
};

struct PlexusStatus {
	float size = 0.5f;
	float plexus = 0.f;
	float decay = 0.45f;
	float diffuse = 0.25f;
	float color = 0.55f;
	float couple = 0.f;
	float skew = 0.f;
	int skewMode = 0;
	float sizeMs = 0.f;
	float echoMs = 0.f;
	float rt60 = 0.f;
	float envelope = 0.f;      // wet envelope, 1.0 = 5 V
	float inputEnvelope = 0.f; // input envelope, 1.0 = 5 V
	float wetL = 0.f;
	float wetR = 0.f;
	int activePaths = 1;
	float density = 1.f; // 0 = echoes, 1 = dense
	bool send = true;
};

struct PlexusEngine {
	static constexpr int LINES = 8;
	static constexpr int CHANNELS = 2;

	// Options (persisted by the module).
	bool echoAtClockwise = true; // Plexus knob: counterclockwise dense, clockwise echoes
	int decayLaw = 0;            // 0 = per-cycle feedback, 1 = fixed decay time

	struct DelayLine {
		std::vector<float> buffer;
		int mask = 0;
		int write = 0;
		void prepare(int maxSamples);
		void reset();
		void push(float x) {
			buffer[(size_t) write] = x;
			write = (write + 1) & mask;
		}
		float read(float delaySamples) const;
	};

	// Schroeder allpass with a fractional, modulatable length.
	struct Allpass {
		std::vector<float> buffer;
		int mask = 0;
		int write = 0;
		void prepare(int maxSamples);
		void reset();
		float process(float x, float delaySamples, float g);
	};

	struct OnePole {
		float s = 0.f;
		float process(float x, float a) {
			s += (x - s) * a;
			return s;
		}
	};

	struct DcBlocker {
		float x1 = 0.f;
		float y1 = 0.f;
		float process(float x, float r) {
			float y = x - x1 + r * y1;
			x1 = x;
			y1 = y;
			return y;
		}
	};

	struct Phasor {
		float c = 1.f, s = 0.f;
		float dc = 1.f, ds = 0.f;
		void setFrequency(float hz, float sampleRate) {
			float w = 2.f * 3.14159265f * hz / sampleRate;
			dc = std::cos(w);
			ds = std::sin(w);
		}
		void step() {
			float nc = c * dc - s * ds;
			float ns = c * ds + s * dc;
			c = nc;
			s = ns;
		}
		void normalize() {
			float m = 1.f / std::sqrt(c * c + s * s);
			c *= m;
			s *= m;
		}
	};

	float sampleRate = 48000.f;
	float dt = 1.f / 48000.f;
	DelayLine lines[CHANNELS][LINES];
	Allpass loopAp[CHANNELS][LINES];
	Allpass inputAp[CHANNELS][4];
	DelayLine early[CHANNELS];
	OnePole colorLp[CHANNELS][LINES];
	OnePole damp[CHANNELS][LINES];
	DcBlocker dc[CHANNELS][LINES];
	OnePole outTiltLp[CHANNELS];
	Phasor mod[CHANNELS][LINES];
	EnvelopeFollower wetEnv, inEnv;
	PlexusStatus status;

	// Smoothed controls.
	float sizeKnob = 0.5f, sizeCvS = 0.f;
	float plexusS[CHANNELS] = {0.f, 0.f};
	float sizeOffS[CHANNELS] = {0.f, 0.f};
	float colorS[CHANNELS] = {0.55f, 0.55f};
	float decaySmooth = 0.45f;
	float diffuseSmooth = 0.25f;
	float coupleSmooth = 0.f;
	float mixSmooth = 0.5f;
	float levelSmooth = 0.75f;
	float sendGain = 1.f;

	// Control-rate derived values.
	float th1c[CHANNELS] = {1.f, 1.f}, th1s[CHANNELS] = {0.f, 0.f};
	float th2c[CHANNELS] = {1.f, 1.f}, th2s[CHANNELS] = {0.f, 0.f};
	float th3c[CHANNELS] = {1.f, 1.f}, th3s[CHANNELS] = {0.f, 0.f};
	float inj[CHANNELS][LINES] = {};
	float outW[CHANNELS][LINES] = {};
	float gainExp[CHANNELS][LINES] = {}; // per-line exponent d_i / S
	float lineGain[CHANNELS][LINES] = {};
	float gLow[CHANNELS][LINES] = {}, gHigh[CHANNELS][LINES] = {};
	float erAmount[CHANNELS] = {0.f, 0.f};
	float modDepth[CHANNELS] = {0.f, 0.f};
	float outTilt[CHANNELS] = {0.f, 0.f};
	float coupleC = 1.f, coupleS = 0.f;
	float dampA = 1.f, colorA = 0.1f, dcR = 0.999f, outTiltA = 0.08f;
	float apG = 0.f, inApG = 0.f;
	float fbAmount = 0.5f;
	float agc[CHANNELS] = {1.f, 1.f};
	float agcEnergy[CHANNELS] = {0.f, 0.f};
	float kAgcDetect = 0.f, kAgcAttack = 0.f, kAgcRelease = 0.f;
	float kEnvAttack = 0.f, kEnvRelease = 0.f;
	float levelGainLin = 1.f;
	float kKnob20 = 0.f, kCv1 = 0.f, kPlexus = 0.f, kParam = 0.f, kMix = 0.f, kSend = 0.f;
	float scaleCh[CHANNELS] = {1.f, 1.f};
	float delays[CHANNELS][LINES] = {};
	float apLen[CHANNELS][LINES] = {};
	float inApLen[CHANNELS][4] = {};
	// Wild: each strong hit deals the eight path lengths out in a new order and
	// stretches or shrinks the whole network, chosen by what is still ringing.
	WildAmount wild;
	WildFold fold;
	WildOnset onset;
	float heard[CHANNELS] = {0.f, 0.f};
	int dealStart[CHANNELS] = {0, 0};
	int dealStride[CHANNELS] = {1, 1};
	float stretchOct[CHANNELS] = {0.f, 0.f};
	float shape[CHANNELS][LINES] = {}; // change of each path length, as a fraction, gliding
	bool shaping = false;

	int controlCounter = 0;
	int normCounter = 0;
	bool prepared = false;

	void prepare(float newSampleRate);
	void reset();
	void process(const PlexusControls& c, const PlexusIO& in, PlexusIO& out);

	static float clamp01(float x) {
		return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
	}
	static float softLimit(float x);
	static float feedbackForDecay(float decay);

private:
	void dealPaths();
	void updateControl(const PlexusControls& c, float plexusT[CHANNELS], float colorT[CHANNELS]);
};

} // namespace tapefield
