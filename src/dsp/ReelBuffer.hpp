#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tapefield {

/**
 * Fixed-capacity stereo tape buffer. The reel always runs at 48 kHz
 * (like the hardware it is modelled on), whatever Rack's engine rate is, so
 * saving and loading are bit-exact and a sample-rate change never resamples
 * the reel. All storage is allocated off the audio thread.
 */
struct ReelBuffer {
	static constexpr float MAX_SECONDS = 2.9f * 60.f;
	static constexpr int RATE = 48000;

	int sampleRate = RATE;
	int capacityFrames = 0;
	int lengthFrames = 0;
	std::vector<float> samples;
	bool dirty = false;

	void allocate() {
		sampleRate = RATE;
		capacityFrames = (int) std::ceil(MAX_SECONDS * RATE);
		samples.assign((size_t) capacityFrames * 2, 0.f);
		lengthFrames = 0;
		dirty = false;
	}

	// Kept for existing callers; the rate argument is ignored (always 48 kHz).
	void resize(int rate) {
		(void) rate;
		allocate();
	}

	void clear() {
		std::fill(samples.begin(), samples.end(), 0.f);
		lengthFrames = 0;
		dirty = false;
	}

	bool empty() const {
		return lengthFrames <= 0;
	}

	float* frame(int i) {
		return &samples[(size_t) i * 2];
	}

	const float* frame(int i) const {
		return &samples[(size_t) i * 2];
	}

	void readFrameClamped(double pos, float& l, float& r) const {
		if (lengthFrames <= 0) {
			l = r = 0.f;
			return;
		}
		pos = clampFrame(pos);
		int i0 = (int) std::floor(pos);
		int i1 = std::min(i0 + 1, lengthFrames - 1);
		float t = (float) (pos - i0);
		const float* a = frame(i0);
		const float* b = frame(i1);
		l = a[0] + (b[0] - a[0]) * t;
		r = a[1] + (b[1] - a[1]) * t;
	}

	void readFrameCubic(double pos, float& l, float& r) const {
		if (lengthFrames <= 0) {
			l = r = 0.f;
			return;
		}
		pos = clampFrame(pos);
		int i1 = (int) std::floor(pos);
		float t = (float) (pos - i1);
		int i0 = std::max(0, i1 - 1);
		int i2 = std::min(i1 + 1, lengthFrames - 1);
		int i3 = std::min(i1 + 2, lengthFrames - 1);
		const float* f0 = frame(i0);
		const float* f1 = frame(i1);
		const float* f2 = frame(i2);
		const float* f3 = frame(i3);
		l = cubic(f0[0], f1[0], f2[0], f3[0], t);
		r = cubic(f0[1], f1[1], f2[1], f3[1], t);
	}

	double clampFrame(double pos) const {
		double last = (double) std::max(0, lengthFrames - 1);
		if (pos < 0.0)
			return 0.0;
		if (pos > last)
			return last;
		return pos;
	}

	static float cubic(float y0, float y1, float y2, float y3, float t) {
		float c0 = y1;
		float c1 = 0.5f * (y2 - y0);
		float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
		float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
		return ((c3 * t + c2) * t + c1) * t + c0;
	}
};

} // namespace tapefield
