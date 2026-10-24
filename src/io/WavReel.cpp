#include "WavReel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

#if defined ARCH_WIN
// Rack's UTF-8 fopen wrapper (see Rack's common.hpp).
extern "C" FILE* fopen_u8(const char* filename, const char* mode);
#define TAPEFIELD_FOPEN fopen_u8
#else
#define TAPEFIELD_FOPEN std::fopen
#endif

namespace tapefield {
namespace {

uint16_t readU16(const uint8_t* p) {
	return (uint16_t) p[0] | ((uint16_t) p[1] << 8);
}

uint32_t readU32(const uint8_t* p) {
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

struct Writer {
	FILE* f = nullptr;
	bool ok = true;
	void bytes(const void* p, size_t n) {
		if (ok && std::fwrite(p, 1, n, f) != n)
			ok = false;
	}
	void u16(uint16_t x) {
		uint8_t b[2] = {(uint8_t) (x & 0xff), (uint8_t) (x >> 8)};
		bytes(b, 2);
	}
	void u32(uint32_t x) {
		uint8_t b[4] = {(uint8_t) (x & 0xff), (uint8_t) ((x >> 8) & 0xff), (uint8_t) ((x >> 16) & 0xff), (uint8_t) ((x >> 24) & 0xff)};
		bytes(b, 4);
	}
	void tag(const char* t) {
		bytes(t, 4);
	}
};

bool tagIs(const uint8_t* p, const char* tag) {
	return std::memcmp(p, tag, 4) == 0;
}

float decodeSample(const uint8_t* p, int format, int bits) {
	if (format == 3) {
		if (bits == 32) {
			float v;
			std::memcpy(&v, p, 4);
			return v;
		}
		if (bits == 64) {
			double v;
			std::memcpy(&v, p, 8);
			return (float) v;
		}
		return 0.f;
	}
	if (bits == 8)
		return ((int) p[0] - 128) / 128.f;
	if (bits == 16)
		return (float) (int16_t) readU16(p) / 32768.f;
	if (bits == 24) {
		int32_t v = (int32_t) ((uint32_t) p[0] << 8 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 24);
		return (float) (v >> 8) / 8388608.f;
	}
	if (bits == 32)
		return (float) ((double) (int32_t) readU32(p) / 2147483648.0);
	return 0.f;
}

struct WavLayout {
	int format = 0;
	int channels = 0;
	int sampleRate = 0;
	int bits = 0;
	int bytesPerSample = 0;
	size_t dataOffset = 0;
	size_t dataSize = 0;
	std::vector<int> cues;
};

bool readWavLayout(const std::vector<uint8_t>& bytes, WavLayout& w, std::string& error) {
	if (bytes.size() < 12 || !tagIs(&bytes[0], "RIFF") || !tagIs(&bytes[8], "WAVE")) {
		error = "Not a RIFF/WAVE file";
		return false;
	}
	size_t p = 12;
	while (p + 8 <= bytes.size()) {
		const uint8_t* h = &bytes[p];
		uint32_t size = readU32(h + 4);
		size_t body = p + 8;
		size_t end = std::min(bytes.size(), body + (size_t) size);

		if (tagIs(h, "fmt ") && size >= 16 && body + 16 <= bytes.size()) {
			w.format = readU16(&bytes[body]);
			w.channels = readU16(&bytes[body + 2]);
			w.sampleRate = (int) readU32(&bytes[body + 4]);
			w.bits = readU16(&bytes[body + 14]);
			if (w.format == 0xfffe && size >= 40 && body + 26 <= bytes.size())
				w.format = readU16(&bytes[body + 24]);
			w.bytesPerSample = (w.bits + 7) / 8;
		}
		else if (tagIs(h, "data")) {
			w.dataOffset = body;
			w.dataSize = std::min((size_t) size, bytes.size() - body);
		}
		else if (tagIs(h, "cue ") && size >= 4 && body + 4 <= bytes.size()) {
			uint32_t count = readU32(&bytes[body]);
			size_t q = body + 4;
			for (uint32_t i = 0; i < count && q + 24 <= end; i++, q += 24) {
				// Cue point: dwName, dwPosition, fccChunk, dwChunkStart, dwBlockStart, dwSampleOffset.
				uint32_t position = readU32(&bytes[q + 4]);
				const uint8_t* fcc = &bytes[q + 8];
				uint32_t sampleOffset = readU32(&bytes[q + 20]);
				if (!tagIs(fcc, "data") && !(fcc[0] == 0 && fcc[1] == 0 && fcc[2] == 0 && fcc[3] == 0))
					continue;
				uint32_t frame = sampleOffset ? sampleOffset : position;
				if (frame > 0)
					w.cues.push_back((int) frame);
			}
		}

		p = body + size;
		if (p & 1)
			p++;
	}

	if (w.format != 1 && w.format != 3) {
		error = "Unsupported WAV encoding (only PCM and IEEE float are supported)";
		return false;
	}
	if (w.channels < 1) {
		error = "WAV has no channels";
		return false;
	}
	if (w.sampleRate < 1000) {
		error = "Invalid WAV sample rate";
		return false;
	}
	if (!(w.bits == 8 || w.bits == 16 || w.bits == 24 || w.bits == 32 || w.bits == 64) || (w.format == 3 && w.bits == 8)) {
		error = "Unsupported WAV bit depth";
		return false;
	}
	if (w.dataOffset == 0 || w.dataSize == 0) {
		error = "WAV has no audio data";
		return false;
	}
	return true;
}

// Windowed-sinc (Kaiser) resampling of one channel, using a polyphase table.
void resampleSinc(const std::vector<float>& in, std::vector<float>& out, double ratio, int outFrames) {
	const int HALF = 16;
	const int TAPS = 2 * HALF;
	const int PHASES = 256;
	const double beta = 8.0;
	double cutoff = std::min(1.0, ratio) * 0.95;
	auto bessel0 = [](double x) {
		double sum = 1.0, term = 1.0;
		for (int k = 1; k < 25; ++k) {
			term *= (x / (2.0 * k)) * (x / (2.0 * k));
			sum += term;
		}
		return sum;
	};
	double i0b = bessel0(beta);
	std::vector<float> table((size_t) (PHASES + 1) * TAPS);
	for (int p = 0; p <= PHASES; ++p) {
		double frac = (double) p / PHASES;
		double sum = 0.0;
		for (int j = 0; j < TAPS; ++j) {
			double x = frac + (HALF - 1 - j);
			double t = x / HALF;
			double win = std::fabs(t) < 1.0 ? bessel0(beta * std::sqrt(1.0 - t * t)) / i0b : 0.0;
			double arg = 3.14159265358979323846 * x * cutoff;
			double sinc = std::fabs(arg) < 1e-9 ? 1.0 : std::sin(arg) / arg;
			double w = win * sinc * cutoff;
			table[(size_t) p * TAPS + j] = (float) w;
			sum += w;
		}
		// Normalise each phase for exact unity DC gain.
		for (int j = 0; j < TAPS; ++j)
			table[(size_t) p * TAPS + j] = (float) (table[(size_t) p * TAPS + j] / sum);
	}
	int n = (int) in.size();
	out.assign((size_t) outFrames, 0.f);
	for (int i = 0; i < outFrames; ++i) {
		double center = i / ratio;
		int c = (int) std::floor(center);
		double frac = center - c;
		double pf = frac * PHASES;
		int p0 = (int) pf;
		float pt = (float) (pf - p0);
		const float* t0 = &table[(size_t) p0 * TAPS];
		const float* t1 = &table[(size_t) std::min(PHASES, p0 + 1) * TAPS];
		float acc = 0.f;
		int k0 = c - HALF + 1;
		for (int j = 0; j < TAPS; ++j) {
			int k = k0 + j;
			if (k < 0 || k >= n)
				continue;
			float w = t0[j] + (t1[j] - t0[j]) * pt;
			acc += in[(size_t) k] * w;
		}
		out[(size_t) i] = acc;
	}
}

} // namespace

bool loadWavReel(const std::string& path, WavReelData& out, std::string& error, float maxSeconds) {
	error.clear();
	FILE* file = TAPEFIELD_FOPEN(path.c_str(), "rb");
	if (!file) {
		error = "Could not open " + path;
		return false;
	}
	std::fseek(file, 0, SEEK_END);
	long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	if (size <= 0 || size > 1024l * 1024l * 1024l) {
		std::fclose(file);
		error = "WAV file is empty or larger than 1 GB";
		return false;
	}
	std::vector<uint8_t> bytes((size_t) size);
	size_t got = std::fread(bytes.data(), 1, (size_t) size, file);
	std::fclose(file);
	if (got != (size_t) size) {
		error = "Could not read WAV file";
		return false;
	}

	WavLayout w;
	if (!readWavLayout(bytes, w, error))
		return false;

	int sourceFrames = (int) (w.dataSize / ((size_t) w.channels * w.bytesPerSample));
	if (sourceFrames <= 0) {
		error = "WAV contains no frames";
		return false;
	}

	const int targetRate = ReelBuffer::RATE;
	float limitSeconds = maxSeconds > 0.f ? std::min(maxSeconds, ReelBuffer::MAX_SECONDS) : ReelBuffer::MAX_SECONDS;
	int maxFrames = (int) std::ceil(limitSeconds * targetRate);
	double ratio = (double) targetRate / (double) w.sampleRate;
	int targetFrames = std::min(maxFrames, std::max(1, (int) std::llround(sourceFrames * ratio)));
	int needSource = std::min(sourceFrames, (int) std::ceil(targetFrames / ratio) + 32);

	out.sampleRate = targetRate;
	out.sourceRate = w.sampleRate;
	out.frames = targetFrames;
	out.stereo.assign((size_t) targetFrames * 2, 0.f);

	int bps = w.bytesPerSample;
	auto sampleAt = [&](int frame, int ch) {
		int c = std::min(ch, w.channels - 1);
		size_t offset = w.dataOffset + ((size_t) frame * w.channels + c) * bps;
		if (offset + bps > w.dataOffset + w.dataSize)
			return 0.f;
		return decodeSample(&bytes[offset], w.format, w.bits);
	};

	if (w.sampleRate == targetRate) {
		for (int i = 0; i < targetFrames; ++i) {
			out.stereo[(size_t) i * 2] = sampleAt(i, 0);
			out.stereo[(size_t) i * 2 + 1] = sampleAt(i, 1);
		}
	}
	else {
		for (int ch = 0; ch < 2; ++ch) {
			std::vector<float> src((size_t) needSource), dst;
			for (int i = 0; i < needSource; ++i)
				src[(size_t) i] = sampleAt(i, ch);
			resampleSinc(src, dst, ratio, targetFrames);
			for (int i = 0; i < targetFrames; ++i)
				out.stereo[(size_t) i * 2 + ch] = dst[(size_t) i];
		}
	}

	out.cueFrames.clear();
	for (int cue : w.cues) {
		int converted = (int) std::llround((double) cue * ratio);
		if (converted > 0 && converted < targetFrames)
			out.cueFrames.push_back(converted);
	}
	std::sort(out.cueFrames.begin(), out.cueFrames.end());
	out.cueFrames.erase(std::unique(out.cueFrames.begin(), out.cueFrames.end()), out.cueFrames.end());
	return true;
}

bool loadWavReel(const std::string& path, int targetRate, WavReelData& out, std::string& error) {
	(void) targetRate;
	return loadWavReel(path, out, error, 0.f);
}

bool saveWavReel(const std::string& path, const float* stereo, int frames, const std::vector<int>& markers, std::string& error) {
	error.clear();
	if (frames <= 0) {
		error = "Reel is empty";
		return false;
	}
	const uint32_t rate = (uint32_t) ReelBuffer::RATE;

	std::vector<uint32_t> cues;
	for (int m : markers) {
		if (m > 0 && m < frames)
			cues.push_back((uint32_t) m);
	}
	std::sort(cues.begin(), cues.end());
	cues.erase(std::unique(cues.begin(), cues.end()), cues.end());
	if (cues.size() > (size_t) SpliceMap::MAX_MARKERS)
		cues.resize(SpliceMap::MAX_MARKERS);

	uint32_t dataBytes = (uint32_t) frames * 8u;
	uint32_t cueBytes = 4u + (uint32_t) cues.size() * 24u;
	uint32_t riffSize = 4u + (8u + 18u) + (8u + 4u) + (8u + dataBytes) + (8u + cueBytes);

	Writer wr;
	wr.f = TAPEFIELD_FOPEN(path.c_str(), "wb");
	if (!wr.f) {
		error = "Could not create " + path;
		return false;
	}
	wr.tag("RIFF");
	wr.u32(riffSize);
	wr.tag("WAVE");

	wr.tag("fmt ");
	wr.u32(18);
	wr.u16(3);          // IEEE float
	wr.u16(2);          // stereo
	wr.u32(rate);
	wr.u32(rate * 8u);  // byte rate
	wr.u16(8);          // block align
	wr.u16(32);         // bits
	wr.u16(0);          // cbSize

	wr.tag("fact");
	wr.u32(4);
	wr.u32((uint32_t) frames);

	wr.tag("data");
	wr.u32(dataBytes);
	wr.bytes(stereo, (size_t) frames * 2 * sizeof(float));

	wr.tag("cue ");
	wr.u32(cueBytes);
	wr.u32((uint32_t) cues.size());
	for (size_t i = 0; i < cues.size(); i++) {
		wr.u32((uint32_t) (i + 1)); // dwName
		wr.u32(cues[i]);            // dwPosition
		wr.tag("data");             // fccChunk
		wr.u32(0);                  // dwChunkStart
		wr.u32(0);                  // dwBlockStart
		wr.u32(cues[i]);            // dwSampleOffset
	}
	bool ok = wr.ok;
	if (std::fclose(wr.f) != 0)
		ok = false;
	if (!ok) {
		error = "Failed while writing WAV";
		return false;
	}
	return true;
}

bool saveWavReel(const std::string& path, const ReelBuffer& reel, const SpliceMap& splices, std::string& error) {
	std::vector<int> markers(splices.markers.begin(), splices.markers.begin() + splices.markerCount);
	return saveWavReel(path, reel.samples.data(), reel.lengthFrames, markers, error);
}

} // namespace tapefield
