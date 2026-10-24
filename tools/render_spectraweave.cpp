#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dsp/SpectralEngine.hpp"

using namespace tapefield;

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int rate) {
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f)
		return;
	int frames = (int) std::min(l.size(), r.size());
	int dataBytes = frames * 4;
	auto u32 = [&](unsigned v) { std::fwrite(&v, 4, 1, f); };
	auto u16 = [&](unsigned v) { std::fwrite(&v, 2, 1, f); };
	std::fwrite("RIFF", 1, 4, f);
	u32(36 + dataBytes);
	std::fwrite("WAVEfmt ", 1, 8, f);
	u32(16);
	u16(1);
	u16(2);
	u32(rate);
	u32(rate * 4);
	u16(4);
	u16(16);
	std::fwrite("data", 1, 4, f);
	u32(dataBytes);
	for (int i = 0; i < frames; ++i) {
		float a = std::max(-1.f, std::min(1.f, l[i]));
		float b = std::max(-1.f, std::min(1.f, r[i]));
		int16_t ia = (int16_t) std::lrint(a * 32767.f);
		int16_t ib = (int16_t) std::lrint(b * 32767.f);
		std::fwrite(&ia, 2, 1, f);
		std::fwrite(&ib, 2, 1, f);
	}
	std::fclose(f);
}

int main(int argc, char** argv) {
	std::string path = argc > 1 ? argv[1] : "spectraweave.wav";
	int mode = argc > 2 ? std::atoi(argv[2]) : SPECTRAL_ARRAY; // 0 Live, 1 Array, 2 Noise, 3 Chaos
	float freq = argc > 3 ? (float) std::atof(argv[3]) : 220.f;
	float slide = argc > 4 ? (float) std::atof(argv[4]) : 0.5f;
	float focus = argc > 5 ? (float) std::atof(argv[5]) : 0.5f;
	float partials = argc > 6 ? (float) std::atof(argv[6]) : 1.f;
	float fm = argc > 7 ? (float) std::atof(argv[7]) : 0.f;
	float seconds = argc > 8 ? (float) std::atof(argv[8]) : 4.f;
	float inputHz = argc > 9 ? (float) std::atof(argv[9]) : 440.f;

	const int rate = 48000;
	SpectralEngine e;
	e.prepare((float) rate);
	e.mode[0] = mode;
	e.mode[1] = SPECTRAL_ARRAY;
	e.followMode = SPECTRAL_FOLLOW_OFF;
	SpectralControls c;
	c.freq[0] = std::log(freq / 16.351597f) / std::log(2.f) / 9.f;
	c.slide[0] = slide;
	c.focus[0] = focus;
	c.partials[0] = partials;
	// In knob: unity input gain in Live, no Even detune otherwise.
	c.inLevel[0] = mode == SPECTRAL_LIVE ? 0.5f : 0.f;
	c.fmA = fm;
	c.fmB = 0.f;
	c.evenConnected[0] = true;
	SpectralOutputs o;
	int n = (int) (seconds * rate);
	std::vector<float> l(n), r(n);
	float phase = 0.f;
	float inc = inputHz / rate;
	for (int i = 0; i < n; ++i) {
		phase += inc;
		if (phase >= 1.f)
			phase -= 1.f;
		c.audioIn[0] = 0.7f * std::sin(6.2831853f * phase);
		e.process(c, o);
		l[i] = o.odd[0];
		r[i] = o.even[0];
	}
	writeWav(path, l, r, rate);
	std::printf("wrote %s  mode=%d  f0=%.2f Hz  slide=%.3f focus=%.3f partials=%.2f fm=%.2f  array=%d\n",
		path.c_str(), mode, e.status.freqHz[0], slide, focus, partials, fm, e.status.arrayCount[0]);
	return 0;
}
