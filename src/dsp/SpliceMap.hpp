#pragma once

#include <algorithm>
#include <array>
#include <cstring>

#include "ReelBuffer.hpp"

namespace tapefield {

/** Splice boundaries are WAV cue points. A reel with N markers has N+1 splices. */
struct SpliceMap {
	static constexpr int MAX_MARKERS = 299;
	static constexpr int MAX_SPLICES = MAX_MARKERS + 1;

	std::array<int, MAX_MARKERS> markers{};
	int markerCount = 0;
	int selected = 0;

	void clear() {
		markerCount = 0;
		selected = 0;
	}

	/** Replace all markers (imported cues): exact positions, no minimum gap. */
	void setMarkers(const int* values, int count, int lengthFrames) {
		markerCount = 0;
		for (int i = 0; i < count && markerCount < MAX_MARKERS; i++) {
			int v = values[i];
			if (v > 0 && v < lengthFrames)
				addMarker(v, lengthFrames, 1);
		}
	}

	int spliceCount() const {
		return markerCount + 1;
	}

	bool empty() const {
		return false;
	}

	int spliceStart(int index, int lengthFrames) const {
		(void) lengthFrames;
		index = clampIndex(index);
		return index == 0 ? 0 : markers[index - 1];
	}

	int spliceEnd(int index, int lengthFrames) const {
		index = clampIndex(index);
		return index >= markerCount ? lengthFrames : markers[index];
	}

	int clampIndex(int index) const {
		if (spliceCount() <= 0)
			return 0;
		if (index < 0)
			return 0;
		if (index >= spliceCount())
			return spliceCount() - 1;
		return index;
	}

	/** Insert a marker. minGap 0 = default (ignore markers on top of an existing one). */
	bool addMarker(int pos, int lengthFrames, int minGap = 0) {
		if (markerCount >= MAX_MARKERS)
			return false;
		if (lengthFrames <= 0)
			return false;
		if (pos <= 0 || pos >= lengthFrames)
			return false;
		if (minGap <= 0)
			minGap = std::max(1, lengthFrames / 10000);
		for (int i = 0; i < markerCount; i++) {
			if (std::abs(markers[i] - pos) < minGap)
				return false;
		}
		int at = 0;
		while (at < markerCount && markers[at] < pos)
			at++;
		for (int i = markerCount; i > at; i--)
			markers[i] = markers[i - 1];
		markers[at] = pos;
		markerCount++;
		return true;
	}

	/** Delete the marker after the selected splice, merging it with the next splice. */
	bool deleteNextMarker() {
		if (markerCount <= 0)
			return false;
		int index = std::min(selected, markerCount - 1);
		for (int i = index; i < markerCount - 1; i++)
			markers[i] = markers[i + 1];
		markerCount--;
		selected = clampIndex(selected);
		return true;
	}

	void deleteAllMarkers() {
		markerCount = 0;
		selected = 0;
	}

	/** Remove the selected splice's audio and any markers inside it, then close the gap. */
	void deleteSpliceAudio(ReelBuffer& reel) {
		if (reel.lengthFrames <= 0)
			return;
		int index = clampIndex(selected);
		int start = spliceStart(index, reel.lengthFrames);
		int end = spliceEnd(index, reel.lengthFrames);
		int len = end - start;
		if (len <= 0)
			return;

		// Remove the closing boundary and markers inside the splice. The opening
		// boundary stays unless this is the last splice, where it would land at
		// the new end of the reel.
		int newCount = 0;
		for (int i = 0; i < markerCount; i++) {
			int m = markers[i];
			if (m == end)
				continue;
			if (m > start && m < end)
				continue;
			if (m == start && end >= reel.lengthFrames)
				continue;
			if (m > end)
				m -= len;
			markers[newCount++] = m;
		}
		markerCount = newCount;

		float* dst = reel.frame(start);
		float* src = reel.frame(end);
		size_t samples = (size_t) (reel.lengthFrames - end) * 2;
		if (samples > 0)
			std::memmove(dst, src, samples * sizeof(float));
		std::fill(reel.frame(reel.lengthFrames - len), reel.frame(reel.lengthFrames), 0.f);
		reel.lengthFrames -= len;
		if (reel.lengthFrames <= 0)
			reel.lengthFrames = 0;
		selected = clampIndex(selected);
		reel.dirty = true;
	}

	void clearReel(ReelBuffer& reel) {
		reel.clear();
		clear();
	}
};

} // namespace tapefield
