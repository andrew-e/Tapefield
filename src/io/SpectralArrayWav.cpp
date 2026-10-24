#include "SpectralArrayWav.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cstring>

namespace tapefield {
namespace SpectralArrayWav {
namespace {

const int kMaxFrames = 1024;
const int kMaxChannels = 1024;

uint16_t le16(const unsigned char* p) {
	return (uint16_t) (p[0] | (p[1] << 8));
}

uint32_t le32(const unsigned char* p) {
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

bool put16(std::FILE* f, uint16_t v) {
	unsigned char b[2] = {(unsigned char) (v & 0xff), (unsigned char) (v >> 8)};
	return std::fwrite(b, 1, 2, f) == 2;
}

bool put32(std::FILE* f, uint32_t v) {
	unsigned char b[4] = {(unsigned char) (v & 0xff), (unsigned char) ((v >> 8) & 0xff),
		(unsigned char) ((v >> 16) & 0xff), (unsigned char) ((v >> 24) & 0xff)};
	return std::fwrite(b, 1, 4, f) == 4;
}

// KSDATAFORMAT_SUBTYPE_IEEE_FLOAT
const unsigned char kFloatGuid[16] = {0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
	0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71};

} // namespace

bool write(const std::string& path, const float* data, int frames, int channels) {
	if (!data || frames <= 0 || channels <= 0 || channels > 65535)
		return false;
	// Write to a temporary file and rename, so a crash never leaves a
	// truncated array behind.
	std::string tmp = path + ".tmp";
	std::FILE* f = std::fopen(tmp.c_str(), "wb");
	if (!f)
		return false;
	uint32_t dataBytes = (uint32_t) frames * (uint32_t) channels * 4u;
	uint32_t fmtBytes = 40;
	uint32_t riffSize = 4u + (8u + fmtBytes) + (8u + 4u) + (8u + dataBytes);
	bool ok = true;
	ok = ok && std::fwrite("RIFF", 1, 4, f) == 4 && put32(f, riffSize) && std::fwrite("WAVE", 1, 4, f) == 4;
	// WAVE_FORMAT_EXTENSIBLE, as required for more than two channels.
	ok = ok && std::fwrite("fmt ", 1, 4, f) == 4 && put32(f, fmtBytes);
	ok = ok && put16(f, 0xfffe) && put16(f, (uint16_t) channels) && put32(f, 48000) &&
		put32(f, 48000u * (uint32_t) channels * 4u) && put16(f, (uint16_t) (channels * 4)) && put16(f, 32);
	ok = ok && put16(f, 22) && put16(f, 32) && put32(f, 0) && std::fwrite(kFloatGuid, 1, 16, f) == 16;
	ok = ok && std::fwrite("fact", 1, 4, f) == 4 && put32(f, 4) && put32(f, (uint32_t) frames);
	ok = ok && std::fwrite("data", 1, 4, f) == 4 && put32(f, dataBytes);
	if (ok) {
		// Never store non-finite values.
		const size_t total = (size_t) frames * (size_t) channels;
		float buf[512];
		size_t done = 0;
		while (ok && done < total) {
			size_t n = std::min<size_t>(512, total - done);
			for (size_t i = 0; i < n; ++i)
				buf[i] = std::isfinite(data[done + i]) ? data[done + i] : 0.f;
			ok = std::fwrite(buf, sizeof(float), n, f) == n;
			done += n;
		}
	}
	ok = (std::fclose(f) == 0) && ok;
	if (!ok) {
		std::remove(tmp.c_str());
		return false;
	}
	if (std::rename(tmp.c_str(), path.c_str()) != 0) {
		// Some platforms refuse to rename over an existing file.
		std::remove(path.c_str());
		if (std::rename(tmp.c_str(), path.c_str()) != 0) {
			std::remove(tmp.c_str());
			return false;
		}
	}
	return true;
}

bool read(const std::string& path, std::vector<float>& data, int& frames, int& channels) {
	data.clear();
	frames = 0;
	channels = 0;
	std::FILE* f = std::fopen(path.c_str(), "rb");
	if (!f)
		return false;
	if (std::fseek(f, 0, SEEK_END) != 0) {
		std::fclose(f);
		return false;
	}
	long fileSize = std::ftell(f);
	std::rewind(f);
	unsigned char hdr[12];
	if (fileSize < 44 || std::fread(hdr, 1, 12, f) != 12 || std::memcmp(hdr, "RIFF", 4) != 0 ||
		std::memcmp(hdr + 8, "WAVE", 4) != 0) {
		std::fclose(f);
		return false;
	}
	int format = 0;
	int bits = 0;
	int ch = 0;
	uint32_t dataBytes = 0;
	long dataPos = 0;
	bool haveFmt = false;
	for (int guard = 0; guard < 64; ++guard) {
		unsigned char chdr[8];
		if (std::fread(chdr, 1, 8, f) != 8)
			break;
		uint32_t size = le32(chdr + 4);
		long here = std::ftell(f);
		if (here < 0 || (uint64_t) here + size > (uint64_t) fileSize + 1)
			size = (uint32_t) std::max<long>(0, fileSize - here); // truncated or bogus size
		if (std::memcmp(chdr, "fmt ", 4) == 0) {
			unsigned char buf[40] = {};
			uint32_t want = size < 40 ? size : 40;
			if (size < 16 || std::fread(buf, 1, want, f) != want)
				break;
			format = le16(buf);
			ch = le16(buf + 2);
			bits = le16(buf + 14);
			if (format == 0xfffe && want >= 26)
				format = le16(buf + 24);
			haveFmt = true;
			if (std::fseek(f, here + (long) size, SEEK_SET) != 0)
				break;
		}
		else if (std::memcmp(chdr, "data", 4) == 0) {
			dataBytes = size;
			dataPos = here;
			break;
		}
		else if (std::fseek(f, here + (long) size, SEEK_SET) != 0) {
			break;
		}
		if (size & 1u) {
			if (std::fseek(f, 1, SEEK_CUR) != 0)
				break;
		}
	}
	int bytesPerSample = bits / 8;
	if (!haveFmt || ch <= 0 || ch > kMaxChannels || dataPos <= 0 || bytesPerSample <= 0 ||
		!((format == 3 && bits == 32) || (format == 1 && (bits == 16 || bits == 24)))) {
		std::fclose(f);
		return false;
	}
	uint64_t available = (uint64_t) std::max<long>(0, fileSize - dataPos);
	uint64_t usable = std::min<uint64_t>(dataBytes, available);
	uint64_t frameBytes = (uint64_t) bytesPerSample * (uint64_t) ch;
	uint64_t nFrames = usable / frameBytes;
	if (nFrames > (uint64_t) kMaxFrames)
		nFrames = kMaxFrames;
	if (nFrames == 0 || std::fseek(f, dataPos, SEEK_SET) != 0) {
		std::fclose(f);
		return false;
	}
	frames = (int) nFrames;
	channels = ch;
	const size_t total = (size_t) nFrames * (size_t) ch;
	data.assign(total, 0.f);
	bool ok = true;
	if (format == 3) {
		ok = std::fread(data.data(), sizeof(float), total, f) == total;
	}
	else if (bits == 16) {
		std::vector<int16_t> tmp(total);
		ok = std::fread(tmp.data(), sizeof(int16_t), total, f) == total;
		for (size_t i = 0; ok && i < total; ++i)
			data[i] = (float) tmp[i] / 32768.f;
	}
	else {
		std::vector<unsigned char> tmp(total * 3);
		ok = std::fread(tmp.data(), 1, tmp.size(), f) == tmp.size();
		for (size_t i = 0; ok && i < total; ++i) {
			int32_t v = (int32_t) (tmp[i * 3] | (tmp[i * 3 + 1] << 8) | (tmp[i * 3 + 2] << 16));
			if (v & 0x800000)
				v |= ~0xffffff;
			data[i] = (float) v / 8388608.f;
		}
	}
	std::fclose(f);
	if (!ok) {
		data.clear();
		frames = channels = 0;
		return false;
	}
	for (size_t i = 0; i < total; ++i) {
		if (!std::isfinite(data[i]) || data[i] < 0.f)
			data[i] = 0.f;
	}
	return true;
}

} // namespace SpectralArrayWav
} // namespace tapefield
