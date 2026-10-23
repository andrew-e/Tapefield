#pragma once

#include <string>
#include <vector>

#include "../dsp/ReelBuffer.hpp"
#include "../dsp/SpliceMap.hpp"

namespace tapefield {

struct WavReelData {
	int sampleRate = 48000; // always 48000 after loading
	int sourceRate = 48000;
	int frames = 0;
	std::vector<float> stereo;
	std::vector<int> cueFrames;
};

/**
 * Load a WAV as 48 kHz stereo float. Other rates are converted with a
 * windowed-sinc resampler. Cue points become splice markers (exact positions).
 * maxSeconds limits how much is read (0 = the full reel length).
 */
bool loadWavReel(const std::string& path, WavReelData& out, std::string& error, float maxSeconds = 0.f);

/** Legacy signature: targetRate is ignored, reels are always 48 kHz. */
bool loadWavReel(const std::string& path, int targetRate, WavReelData& out, std::string& error);

/**
 * Write 48 kHz, 32-bit float, stereo WAV with standard cue markers
 * (fmt with cbSize, fact, data, cue; dwPosition = dwSampleOffset = frame).
 */
bool saveWavReel(const std::string& path, const float* stereo, int frames, const std::vector<int>& markers, std::string& error);
bool saveWavReel(const std::string& path, const ReelBuffer& reel, const SpliceMap& splices, std::string& error);

} // namespace tapefield
