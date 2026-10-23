#pragma once

#include <string>
#include <vector>

#include "../dsp/ReelBuffer.hpp"
#include "../dsp/SpliceMap.hpp"

namespace tapefield {

struct WavReelData {
	int sampleRate = 48000;
	int frames = 0;
	std::vector<float> stereo;
	std::vector<int> cueFrames;
};

/** Load a WAV and convert it to stereo float at the requested engine rate. */
bool loadWavReel(const std::string& path, int targetRate, WavReelData& out, std::string& error);

/** Write the reel as 48 kHz, 32-bit float, stereo WAV with standard cue markers. */
bool saveWavReel(const std::string& path, const ReelBuffer& reel, const SpliceMap& splices, std::string& error);

} // namespace tapefield
