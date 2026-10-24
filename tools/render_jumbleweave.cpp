#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dsp/JumblerEngine.hpp"

using namespace tapefield;

static void writeWav6(const std::string& path, const std::vector<std::vector<float> >& ch, int rate) {
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f)
		return;
	int frames = (int) ch[0].size();
	int channels = (int) ch.size();
	int dataBytes = frames * channels * 2;
	auto u32 = [&](unsigned v) { std::fwrite(&v, 4, 1, f); };
	auto u16 = [&](unsigned v) { std::fwrite(&v, 2, 1, f); };
	std::fwrite("RIFF", 1, 4, f);
	u32(36 + dataBytes);
	std::fwrite("WAVEfmt ", 1, 8, f);
	u32(16);
	u16(1);
	u16((unsigned) channels);
	u32(rate);
	u32(rate * channels * 2);
	u16((unsigned) (channels * 2));
	u16(16);
	std::fwrite("data", 1, 4, f);
	u32(dataBytes);
	for (int i = 0; i < frames; ++i) {
		for (int c = 0; c < channels; ++c) {
			float v = std::max(-1.f, std::min(1.f, ch[c][i]));
			int16_t s = (int16_t) std::lrint(v * 32767.f);
			std::fwrite(&s, 2, 1, f);
		}
	}
	std::fclose(f);
}

int main(int argc, char** argv) {
	std::string path = argc > 1 ? argv[1] : "jumbleweave.wav";
	float rotate = argc > 2 ? (float) std::atof(argv[2]) : 0.f;
	float radiate = argc > 3 ? (float) std::atof(argv[3]) : 0.f;
	float seconds = argc > 4 ? (float) std::atof(argv[4]) : 3.f;

	const int rate = 48000;
	JumblerEngine e;
	e.prepare((float) rate);
	JumblerControls c;
	c.rotateKnob = rotate;
	c.radiateKnob = radiate;
	JumblerOutputs o;
	std::vector<std::vector<float> > ch(6, std::vector<float>((size_t) (seconds * rate)));
	const float freqs[6] = {110.f, 220.f, 330.f, 440.f, 550.f, 660.f};
	for (int i = 0; i < (int) ch[0].size(); ++i) {
		for (int j = 0; j < 6; ++j) {
			c.in[j] = 0.3f * std::sin(6.2831853f * freqs[j] * (float) i / (float) rate);
		}
		e.process(c, o);
		for (int j = 0; j < 6; ++j)
			ch[j][i] = o.out[j];
	}
	writeWav6(path, ch, rate);
	std::printf("wrote %s (6 channels) rotate=%.3f radiate=%.3f\n", path.c_str(), rotate, radiate);
	std::printf("gain matrix rows=outputs, columns=inputs:\n");
	for (int out = 0; out < 6; ++out) {
		for (int in = 0; in < 6; ++in)
			std::printf("%6.3f ", e.gain(out, in));
		std::printf("\n");
	}
	return 0;
}
