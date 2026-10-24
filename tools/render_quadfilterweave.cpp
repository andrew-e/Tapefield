#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dsp/QuadPeakEngine.hpp"

using namespace tapefield;

static float knobForHz(float hz) {
	return std::log(hz / 20.f) / std::log(2.f) / 10.f;
}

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
	std::string path = argc > 1 ? argv[1] : "quadfilterweave.wav";
	float hz = argc > 2 ? (float) std::atof(argv[2]) : 1000.f;
	float q = argc > 3 ? (float) std::atof(argv[3]) : QuadPeakEngine::Q_ZERO;
	float spreadL = argc > 4 ? (float) std::atof(argv[4]) : 0.3f;
	float spreadR = argc > 5 ? (float) std::atof(argv[5]) : 0.6f;
	float level = argc > 6 ? (float) std::atof(argv[6]) : QuadPeakEngine::LEVEL_UNITY;
	float seconds = argc > 7 ? (float) std::atof(argv[7]) : 4.f;
	int inputType = argc > 8 ? std::atoi(argv[8]) : 0; // 0 sine, 1 noise, 2 impulse
	int tap = argc > 9 ? std::atoi(argv[9]) : 0; // 0 LP, 1 BP, 2 HP, 3 peak pass
	int os = argc > 10 ? std::atoi(argv[10]) : 2; // oversampling 1, 2 or 4

	const int rate = 48000;
	QuadPeakEngine e;
	e.oversample = os;
	e.prepare((float) rate);
	QuadfilterControls c;
	c.freq = knobForHz(hz);
	c.q = q;
	c.spreadL = spreadL;
	c.spreadR = spreadR;
	c.level = level;
	c.inL = 0.f;
	c.inR = 0.f;
	c.lpRightConnected = c.bpRightConnected = c.hpRightConnected = true;
	QuadfilterOutputs o;
	int n = (int) (seconds * rate);
	std::vector<float> l(n), r(n);
	uint32_t rng = 0x12345678u;
	for (int i = 0; i < n; ++i) {
		float x = 0.f;
		if (inputType == 0) {
			x = 0.4f * std::sin(6.2831853f * 220.f * (float) i / (float) rate);
		}
		else if (inputType == 1) {
			rng = rng * 1664525u + 1013904223u;
			x = 0.3f * (((float) (rng & 0xffff) / 32768.f) - 1.f);
		}
		else if (i == 0) {
			x = 0.9f;
		}
		c.inL = x;
		c.inR = x;
		e.process(c, o);
		l[i] = tap == 1 ? o.bpL : tap == 2 ? o.hpL : tap == 3 ? o.pkL : o.lpL;
		r[i] = tap == 1 ? o.bpR : tap == 2 ? o.hpR : tap == 3 ? o.pkR : o.lpR;
	}
	writeWav(path, l, r, rate);
	std::printf("wrote %s  f0=%.2f res=%.2f spread=%.2f/%.2f peaks %.1f %.1f %.1f %.1f\n",
		path.c_str(), e.status.freqHz, q, spreadL, spreadR,
		e.status.peakHz[0], e.status.peakHz[1], e.status.peakHz[2], e.status.peakHz[3]);
	return 0;
}
