#include "WavReel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <vector>

namespace tapefield {
namespace {

uint16_t readU16(const uint8_t* p) {
	return (uint16_t) p[0] | ((uint16_t) p[1] << 8);
}

uint32_t readU32(const uint8_t* p) {
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

void writeU16(std::ofstream& f, uint16_t x) {
	uint8_t b[2] = {(uint8_t) (x & 0xff), (uint8_t) (x >> 8)};
	f.write((const char*) b, 2);
}

void writeU32(std::ofstream& f, uint32_t x) {
	uint8_t b[4] = {(uint8_t) (x & 0xff), (uint8_t) ((x >> 8) & 0xff), (uint8_t) ((x >> 16) & 0xff), (uint8_t) ((x >> 24) & 0xff)};
	f.write((const char*) b, 4);
}

void writeTag(std::ofstream& f, const char* tag) {
	f.write(tag, 4);
}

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

	if (bits == 8) {
		return ((int) p[0] - 128) / 128.f;
	}
	if (bits == 16) {
		int16_t v = (int16_t) readU16(p);
		return (float) v / 32768.f;
	}
	if (bits == 24) {
		int32_t v = (int32_t) ((uint32_t) p[0] << 8 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 24);
		return (float) (v >> 8) / 8388608.f;
	}
	if (bits == 32) {
		int32_t v = (int32_t) readU32(p);
		return (float) ((double) v / 2147483648.0);
	}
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
		size_t end = body + size;
		if (end > bytes.size())
			end = bytes.size();

		if (tagIs(h, "fmt ") && size >= 16 && body + 16 <= bytes.size()) {
			w.format = readU16(&bytes[body]);
			w.channels = readU16(&bytes[body + 2]);
			w.sampleRate = (int) readU32(&bytes[body + 4]);
			w.bits = readU16(&bytes[body + 14]);
			if (w.format == 0xfffe && size >= 40 && body + 26 <= bytes.size()) {
				w.format = readU16(&bytes[body + 24]);
			}
			w.bytesPerSample = (w.bits + 7) / 8;
		}
		else if (tagIs(h, "data")) {
			w.dataOffset = body;
			w.dataSize = size;
			if (w.dataOffset + w.dataSize > bytes.size())
				w.dataSize = bytes.size() - w.dataOffset;
		}
		else if (tagIs(h, "cue ") && size >= 4 && body + 4 <= bytes.size()) {
			uint32_t count = readU32(&bytes[body]);
			size_t q = body + 4;
			for (uint32_t i = 0; i < count && q + 24 <= bytes.size() && q + 24 <= end; i++, q += 24) {
				uint32_t sampleOffset = readU32(&bytes[q + 20]);
				w.cues.push_back((int) sampleOffset);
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

void readFrame(const std::vector<uint8_t>& bytes, const WavLayout& w, int frame, float& l, float& r) {
	int bps = w.bytesPerSample;
	size_t offset = w.dataOffset + (size_t) frame * w.channels * bps;
	if (offset + (size_t) w.channels * bps > w.dataOffset + w.dataSize) {
		l = r = 0.f;
		return;
	}
	l = decodeSample(&bytes[offset], w.format, w.bits);
	if (w.channels == 1)
		r = l;
	else
		r = decodeSample(&bytes[offset + bps], w.format, w.bits);
}

} // namespace

bool loadWavReel(const std::string& path, int targetRate, WavReelData& out, std::string& error) {
	error.clear();
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	if (!file) {
		error = "Could not open " + path;
		return false;
	}
	std::streamoff size = file.tellg();
	if (size <= 0 || size > (std::streamoff) (1024ll * 1024ll * 1024ll)) {
		error = "WAV file is empty or larger than 1 GB";
		return false;
	}
	file.seekg(0, std::ios::beg);
	std::vector<uint8_t> bytes((size_t) size);
	if (!file.read((char*) bytes.data(), size)) {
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

	int maxFrames = (int) std::ceil(ReelBuffer::MAX_SECONDS * targetRate);
	double ratio = (double) targetRate / (double) w.sampleRate;
	int targetFrames = std::min(maxFrames, std::max(1, (int) std::llround(sourceFrames * ratio)));

	out.sampleRate = targetRate;
	out.frames = targetFrames;
	out.stereo.assign((size_t) targetFrames * 2, 0.f);

	for (int i = 0; i < targetFrames; i++) {
		double srcPos = (double) i / ratio;
		int i0 = (int) std::floor(srcPos);
		int i1 = std::min(i0 + 1, sourceFrames - 1);
		if (i0 >= sourceFrames)
			i0 = sourceFrames - 1;
		float t = (float) (srcPos - i0);
		float l0, r0, l1, r1;
		readFrame(bytes, w, i0, l0, r0);
		readFrame(bytes, w, i1, l1, r1);
		out.stereo[(size_t) i * 2 + 0] = l0 + (l1 - l0) * t;
		out.stereo[(size_t) i * 2 + 1] = r0 + (r1 - r0) * t;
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

bool saveWavReel(const std::string& path, const ReelBuffer& reel, const SpliceMap& splices, std::string& error) {
	error.clear();
	if (reel.lengthFrames <= 0) {
		error = "Reel is empty";
		return false;
	}

	const int outRate = 48000;
	double ratio = (double) outRate / (double) reel.sampleRate;
	int outFrames = std::max(1, (int) std::llround(reel.lengthFrames * ratio));
	int maxFrames = (int) std::ceil(ReelBuffer::MAX_SECONDS * outRate);
	outFrames = std::min(outFrames, maxFrames);

	std::vector<float> out((size_t) outFrames * 2, 0.f);
	for (int i = 0; i < outFrames; i++) {
		float pos = (float) ((double) i / ratio);
		float l, r;
		reel.readFrameClamped(pos, l, r);
		out[(size_t) i * 2 + 0] = l;
		out[(size_t) i * 2 + 1] = r;
	}

	std::vector<uint32_t> cues;
	for (int i = 0; i < splices.markerCount; i++) {
		int pos = (int) std::llround((double) splices.markers[i] * ratio);
		if (pos > 0 && pos < outFrames)
			cues.push_back((uint32_t) pos);
	}
	std::sort(cues.begin(), cues.end());
	cues.erase(std::unique(cues.begin(), cues.end()), cues.end());
	if (cues.size() > (size_t) SpliceMap::MAX_MARKERS)
		cues.resize(SpliceMap::MAX_MARKERS);

	uint32_t dataBytes = (uint32_t) outFrames * 8u;
	uint32_t cueBytes = 4u + (uint32_t) cues.size() * 24u;
	uint32_t riffSize = 4u + (8u + 16u) + (8u + 4u) + (8u + dataBytes) + (8u + cueBytes);

	std::ofstream f(path, std::ios::binary);
	if (!f) {
		error = "Could not create " + path;
		return false;
	}
	writeTag(f, "RIFF");
	writeU32(f, riffSize);
	writeTag(f, "WAVE");

	writeTag(f, "fmt ");
	writeU32(f, 16);
	writeU16(f, 3);
	writeU16(f, 2);
	writeU32(f, outRate);
	writeU32(f, outRate * 8);
	writeU16(f, 8);
	writeU16(f, 32);

	writeTag(f, "fact");
	writeU32(f, 4);
	writeU32(f, (uint32_t) outFrames);

	writeTag(f, "data");
	writeU32(f, dataBytes);
	f.write((const char*) out.data(), (std::streamsize) out.size() * 4);

	writeTag(f, "cue ");
	writeU32(f, cueBytes);
	writeU32(f, (uint32_t) cues.size());
	for (size_t i = 0; i < cues.size(); i++) {
		writeU32(f, (uint32_t) (i + 1));
		writeU32(f, 0);
		writeTag(f, "data");
		writeU32(f, 0);
		writeU32(f, 0);
		writeU32(f, cues[i]);
	}

	if (!f.good()) {
		error = "Failed while writing WAV";
		return false;
	}
	return true;
}

} // namespace tapefield
