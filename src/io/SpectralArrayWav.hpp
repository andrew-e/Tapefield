#pragma once

#include <string>
#include <vector>

namespace tapefield {

// Minimal float-WAV reader/writer for spectral arrays. Arrays are stored as
// 128-channel, 1024-frame 32-bit float WAVs: one frame per spectrum, one
// channel per harmonic. No Rack dependency.
namespace SpectralArrayWav {

bool write(const std::string& path, const float* data, int frames, int channels);
bool read(const std::string& path, std::vector<float>& data, int& frames, int& channels);

} // namespace SpectralArrayWav

} // namespace tapefield
