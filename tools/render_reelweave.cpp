#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "dsp/MorphMap.hpp"
#include "dsp/TapeEngine.hpp"
#include "dsp/VariSpeedMap.hpp"
#include "io/WavReel.hpp"

using namespace tapefield;

static float parseFloat(const char* s, float fallback) {
	char* end = nullptr;
	float v = std::strtof(s, &end);
	return end && *end == '\0' ? v : fallback;
}

int main(int argc, char** argv) {
	if (argc < 3) {
		std::cerr << "Usage: render_reelweave <input.wav> <output.wav> [options]\n"
		          << "  --seconds N --sos N --gene N --vari N --morph N --slide N --organize N\n"
		          << "  --clock-hz N --splices 1.0,2.0 --input-gain-db N\n";
		return 2;
	}
	std::string input = argv[1];
	std::string output = argv[2];
	float seconds = 0.f;
	float sos = 1.f;
	float gene = 0.f;
	float vari = VariSpeedMap::unityForward();
	float morph = MorphMap::seamless();
	float slide = 0.f;
	float organize = 0.f;
	float organizeEnd = 0.f;
	bool organizeSweep = false;
	float clockHz = 0.f;
	float liveHz = 0.f;
	float liveLevel = 0.f;
	float inputGainDb = 0.f;
	float seamMs = 4.f;
	std::vector<float> spliceSeconds;

	for (int i = 3; i < argc; i++) {
		std::string a = argv[i];
		auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
		if (a == "--seconds") seconds = parseFloat(next(), 0.f);
		else if (a == "--sos") sos = parseFloat(next(), 1.f);
		else if (a == "--gene") gene = parseFloat(next(), 0.f);
		else if (a == "--vari") vari = parseFloat(next(), VariSpeedMap::unityForward());
		else if (a == "--morph") morph = parseFloat(next(), MorphMap::seamless());
		else if (a == "--slide") slide = parseFloat(next(), 0.f);
		else if (a == "--organize") organize = parseFloat(next(), 0.f);
		else if (a == "--organize-end") { organizeEnd = parseFloat(next(), 0.f); organizeSweep = true; }
		else if (a == "--clock-hz") clockHz = parseFloat(next(), 0.f);
		else if (a == "--live-hz") liveHz = parseFloat(next(), 0.f);
		else if (a == "--live-level") liveLevel = parseFloat(next(), 0.f);
		else if (a == "--input-gain-db") inputGainDb = parseFloat(next(), 0.f);
		else if (a == "--seam-ms") seamMs = parseFloat(next(), 4.f);
		else if (a == "--splices") {
			std::string s = next();
			size_t start = 0;
			while (start <= s.size()) {
				size_t comma = s.find(',', start);
				std::string part = s.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
				if (!part.empty()) spliceSeconds.push_back(parseFloat(part.c_str(), 0.f));
				if (comma == std::string::npos) break;
				start = comma + 1;
			}
		}
	}

	std::string err;
	WavReelData data;
	if (!loadWavReel(input, data, err)) {
		std::cerr << "Input error: " << err << "\n";
		return 1;
	}

	ReelState state;
	state.reel.resize(48000);
	state.reel.lengthFrames = std::min(state.reel.capacityFrames, data.frames);
	if (!data.stereo.empty())
		std::copy(data.stereo.begin(), data.stereo.begin() + std::min((size_t) state.reel.lengthFrames * 2, data.stereo.size()), state.reel.samples.begin());
	state.name = "render";
	std::sort(spliceSeconds.begin(), spliceSeconds.end());
	for (float s : spliceSeconds) {
		int frame = (int) std::llround(s * 48000.0);
		state.splices.addMarker(frame, state.reel.lengthFrames);
	}

	TapeEngine engine;
	engine.fadeSeconds = std::max(0.0001f, seamMs / 1000.f);
	engine.vari = vari;
	engine.gene = gene;
	engine.morph = morph;
	engine.slide = slide;
	engine.sos = sos;
	engine.organize = organize;
	engine.setHostRate(48000.f);
	engine.setState(&state);

	float duration = seconds > 0.f ? seconds : (float) state.reel.lengthFrames / 48000.f;
	int frames = std::max(1, (int) std::llround(duration * 48000.f));
	int clockSamples = clockHz > 0.f ? std::max(1, (int) std::llround(48000.f / clockHz)) : 0;

	TapeControls c;
	c.sos = sos;
	c.gene = gene;
	c.variSpeed = vari;
	c.morph = morph;
	c.slide = slide;
	c.organize = organize;
	c.inputGainDb = inputGainDb;
	c.clockConnected = clockSamples > 0;
	c.playConnected = false;
	c.playGate = true;

	TapeIO in;
	in.audioL = in.audioR = 0.f;
	TapeIO out;

	ReelBuffer rendered;
	rendered.resize(48000);
	rendered.lengthFrames = frames;
	for (int n = 0; n < frames; n++) {
		if (organizeSweep)
			c.organize = organize + (organizeEnd - organize) * ((float) n / std::max(1, frames - 1));
		c.clockGate = clockSamples > 0 && (n % clockSamples) == 0;
		in.audioL = in.audioR = liveLevel * std::sin(2.f * (float) M_PI * liveHz * n / 48000.f);
		engine.process(c, in, out, 1.f / 48000.f);
		if (std::getenv("RENDER_DEBUG") && n % 48000 == 0)
			std::cerr << "t=" << (n / 48000) << " speed=" << engine.status.speed << " pos=" << engine.sourcePos << " sr=" << engine.sampleRate << "\n";
		float* f = rendered.frame(n);
		f[0] = out.audioL;
		f[1] = out.audioR;
	}

	SpliceMap none;
	if (!saveWavReel(output, rendered, none, err)) {
		std::cerr << "Output error: " << err << "\n";
		return 1;
	}
	std::cout << "Rendered " << frames << " frames to " << output << "\n";
	return 0;
}
