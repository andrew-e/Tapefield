#pragma once

#include <array>
#include <cmath>
#include <vector>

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
	int skewMode = 0;
	bool send = true;
	bool leftConnected = false;
	bool rightConnected = false;
};

struct PlexusIO {
	float l = 0.f;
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
	float envelope = 0.f;
	float wetL = 0.f;
	float wetR = 0.f;
	int activePaths = 1;
	bool send = true;
};

struct PlexusEngine {
	static constexpr int LINES = 8;
	static constexpr int CHANNELS = 2;

	struct DelayLine {
		std::vector<float> buffer;
		int size = 0;
		int write = 0;

		void prepare(int maxSamples);
		void reset();
		void push(float x);
		float read(float delaySamples) const;
	};

	struct Allpass {
		std::vector<float> buffer;
		int size = 0;
		int write = 0;
		void prepare(int maxSamples, int delaySamples);
		void reset();
		float process(float x, float g);
	};

	struct EarlyLine {
		std::vector<float> buffer;
		int size = 0;
		int write = 0;
		void prepare(int maxSamples);
		void reset();
		void push(float x);
		float read(float delaySamples) const;
	};

	struct Tilt {
		float low = 0.f;
		float alpha = 0.f;
		void prepare(float sampleRate, float cutoff);
		void reset();
		float process(float x, float tilt);
	};

	struct DcBlocker {
		float x1 = 0.f;
		float y1 = 0.f;
		float process(float x);
	};

	struct Compressor {
		float env = 0.f;
		float process(float x, float sampleRate);
		void reset();
	};

	float sampleRate = 48000.f;
	DelayLine lines[CHANNELS][LINES];
	Allpass diffusers[CHANNELS][4];
	EarlyLine early[CHANNELS];
	Tilt feedbackTilt[CHANNELS];
	Tilt outputTilt[CHANNELS];
	DcBlocker dc[CHANNELS][LINES];
	Compressor compressor[CHANNELS];
	PlexusStatus status;

	float sizeSmooth = 0.5f;
	float plexusSmooth = 0.f;
	float decaySmooth = 0.45f;
	float diffuseSmooth = 0.25f;
	float colorSmooth = 0.55f;
	float coupleSmooth = 0.f;
	float mixSmooth = 0.5f;
	float levelSmooth = 0.75f;

	std::array<float, LINES> delaysL{};
	std::array<float, LINES> delaysR{};
	std::array<float, LINES> lowL{};
	std::array<float, LINES> lowR{};

	bool prepared = false;
	bool delayInitialized = false;
	float phase = 0.f;

	void prepare(float newSampleRate);
	void reset();
	void process(const PlexusControls& c, const PlexusIO& in, PlexusIO& out);

	static float clamp01(float x) {
		return x < 0.f ? 0.f : (x > 1.f ? 1.f : x);
	}

	static float softLimit(float x);
};

} // namespace tapefield
