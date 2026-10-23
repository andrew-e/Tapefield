#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dsp/PlexusEngine.hpp"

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
	u32(rate * 2);
	u16(2);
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
	std::string path = argc > 1 ? argv[1] : "plexweave.wav";
	float plexus = argc > 2 ? (float) std::atof(argv[2]) : 1.f;
	float size = argc > 3 ? (float) std::atof(argv[3]) : 0.6f;
	float decay = argc > 4 ? (float) std::atof(argv[4]) : 0.55f;

	const int rate = 48000;
	const int seconds = 6;
	PlexusEngine e;
	e.prepare((float) rate);
	PlexusControls c;
	c.level = 0.75f;
	c.mix = 1.f;
	c.size = size;
	c.plexus = plexus;
	c.decay = decay;
	c.diffuse = 0.3f;
	c.color = 0.55f;
	c.couple = 0.f;
	c.send = true;
	c.leftConnected = true;
	c.rightConnected = true;

	std::vector<float> l(rate * seconds), r(rate * seconds);
	PlexusIO in, out;
	for (int i = 0; i < rate * seconds; ++i) {
		in.l = 0.f;
		in.r = 0.f;
		if (i == rate / 2) {
			in.l = 0.9f;
			in.r = 0.9f;
		}
		e.process(c, in, out);
		l[i] = out.l;
		r[i] = out.r;
	}
	writeWav(path, l, r, rate);
	std::printf("wrote %s sizeMs=%.1f echoMs=%.1f rt60=%.2f peak=%.3f\n",
		path.c_str(), e.status.sizeMs, e.status.echoMs, e.status.rt60,
		std::max(std::fabs(*std::max_element(l.begin(), l.end())), std::fabs(*std::min_element(l.begin(), l.end()))));
	return 0;
}
