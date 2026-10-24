#include "SpectralArrayWav.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace tapefield {
namespace SpectralArrayWav {
namespace {

uint16_t le16(const unsigned char* p) {
	return (uint16_t) (p[0] | (p[1] << 8));
}

uint32_t le32(const unsigned char* p) {
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

void put16(std::FILE* f, uint16_t v) {
	unsigned char b[2] = {(unsigned char) (v & 0xff), (unsigned char) (v >> 8)};
	std::fwrite(b, 1, 2, f);
}

void put32(std::FILE* f, uint32_t v) {
	unsigned char b[4] = {(unsigned char) (v & 0xff), (unsigned char) ((v >> 8) & 0xff),
		(unsigned char) ((v >> 16) & 0xff), (unsigned char) ((v >> 24) & 0xff)};
	std::fwrite(b, 1, 4, f);
}

} // namespace

bool write(const std::string& path, const float* data, int frames, int channels) {
	if (!data || frames <= 0 || channels <= 0)
		return false;
	std::FILE* f = std::fopen(path.c_str(), "wb");
	if (!f)
		return false;
	uint32_t dataBytes = (uint32_t) frames * (uint32_t) channels * 4u;
	uint32_t riffSize = 4u + (8u + 16u) + (8u + 4u) + (8u + dataBytes);
	std::fwrite("RIFF", 1, 4, f);
	put32(f, riffSize);
	std::fwrite("WAVE", 1, 4, f);
	std::fwrite("fmt ", 1, 4, f);
	put32(f, 16);
	put16(f, 3); // IEEE float
	put16(f, (uint16_t) channels);
	put32(f, 48000);
	put32(f, 48000u * (uint32_t) channels * 4u);
	put16(f, (uint16_t) (channels * 4));
	put16(f, 32);
	std::fwrite("fact", 1, 4, f);
	put32(f, 4);
	put32(f, (uint32_t) frames);
	std::fwrite("data", 1, 4, f);
	put32(f, dataBytes);
	std::fwrite(data, sizeof(float), (size_t) frames * channels, f);
	std::fclose(f);
	return true;
}

bool read(const std::string& path, std::vector<float>& data, int& frames, int& channels) {
	std::FILE* f = std::fopen(path.c_str(), "rb");
	if (!f)
		return false;
	unsigned char hdr[12];
	if (std::fread(hdr, 1, 12, f) != 12 || std::memcmp(hdr, "RIFF", 4) != 0 || std::memcmp(hdr + 8, "WAVE", 4) != 0) {
		std::fclose(f);
		return false;
	}
	int format = 0;
	int bits = 0;
	int ch = 0;
	uint32_t dataBytes = 0;
	long dataPos = 0;
	while (true) {
		unsigned char chdr[8];
		if (std::fread(chdr, 1, 8, f) != 8)
			break;
		uint32_t size = le32(chdr + 4);
		if (std::memcmp(chdr, "fmt ", 4) == 0) {
			std::vector<unsigned char> buf(size);
			if (size < 16 || std::fread(buf.data(), 1, size, f) != size)
				break;
			format = le16(buf.data());
			ch = le16(buf.data() + 2);
			bits = le16(buf.data() + 14);
		}
		else if (std::memcmp(chdr, "data", 4) == 0) {
			dataBytes = size;
			dataPos = std::ftell(f);
			if (std::fseek(f, (long) size, SEEK_CUR) != 0)
				break;
		}
		else {
			if (std::fseek(f, (long) size, SEEK_CUR) != 0)
				break;
		}
		if (size & 1u) {
			if (std::fseek(f, 1, SEEK_CUR) != 0)
				break;
		}
	}
	if (ch <= 0 || dataBytes == 0 || dataPos <= 0) {
		std::fclose(f);
		return false;
	}
	int bytesPerSample = bits / 8;
	if (bytesPerSample <= 0 || (format != 3 && format != 1)) {
		std::fclose(f);
		return false;
	}
	int totalSamples = (int) (dataBytes / (uint32_t) bytesPerSample);
	frames = totalSamples / ch;
	channels = ch;
	data.resize((size_t) frames * ch);
	if (std::fseek(f, dataPos, SEEK_SET) != 0) {
		std::fclose(f);
		return false;
	}
	if (format == 3 && bits == 32) {
		std::fread(data.data(), sizeof(float), data.size(), f);
	}
	else if (format == 1 && bits == 16) {
		std::vector<int16_t> tmp(data.size());
		std::fread(tmp.data(), sizeof(int16_t), tmp.size(), f);
		for (size_t i = 0; i < tmp.size(); ++i)
			data[i] = (float) tmp[i] / 32768.f;
	}
	else if (format == 1 && bits == 24) {
		for (size_t i = 0; i < data.size(); ++i) {
			unsigned char b[3];
			if (std::fread(b, 1, 3, f) != 3) {
				data[i] = 0.f;
				continue;
			}
			int32_t v = (int32_t) (b[0] | (b[1] << 8) | (b[2] << 16));
			if (v & 0x800000)
				v |= ~0xffffff;
			data[i] = (float) v / 8388608.f;
		}
	}
	else {
		std::fclose(f);
		return false;
	}
	std::fclose(f);
	return true;
}

} // namespace SpectralArrayWav
} // namespace tapefield
