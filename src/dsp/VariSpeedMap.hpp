#pragma once

#include <algorithm>
#include <cmath>

namespace tapefield {

/**
 * Vari-Speed knob taper, defined in true panel degrees (Rack knobs sweep
 * +-0.83 pi = +-149.4 degrees). Centre stops, unity sits 75 degrees either side
 * (about 2:30 forward and 9:30 reverse), speed rises monotonically towards both
 * ends: about 26 semitones below unity next to the stop and an octave above
 * unity at full travel, so full counterclockwise is a fast (2x) reverse.
 */
struct VariSpeedMap {
	static constexpr float HALF_DEG = 149.4f;
	static constexpr float UNITY_DEG = 75.f;
	static constexpr float DEAD_DEG = 2.f;
	static constexpr float RAMP_DEG = 4.f;

	// Knob position of forward unity speed.
	static float unityForward() {
		return 0.5f + UNITY_DEG / (2.f * HALF_DEG);
	}
	static float unityReverse() {
		return 0.5f - UNITY_DEG / (2.f * HALF_DEG);
	}

	/** mode 0/1: bidirectional (1 = CV is 1 V/oct); mode 2: forward only. */
	static float knobToSpeed(float x, int mode = 0) {
		x = std::max(0.f, std::min(1.f, x));
		if (mode == 2) {
			// Forward only: stop at full counterclockwise, finer low speeds.
			if (x < 0.005f)
				return 0.f;
			float st = -26.f + 38.f * (x - 0.005f) / 0.995f;
			float s = std::exp2(st / 12.f);
			return s * std::min(1.f, (x - 0.005f) / 0.01f);
		}
		float th = (x - 0.5f) * 2.f * HALF_DEG;
		float a = std::fabs(th);
		if (a < DEAD_DEG)
			return 0.f;
		float st = (a <= UNITY_DEG) ? -26.f * (UNITY_DEG - a) / (UNITY_DEG - DEAD_DEG)
		                            : 12.f * (a - UNITY_DEG) / (HALF_DEG - UNITY_DEG);
		float s = std::exp2(st / 12.f) * std::min(1.f, (a - DEAD_DEG) / RAMP_DEG);
		return th < 0.f ? -s : s;
	}

	/** The knob position for a speed; the nearest one if the knob cannot reach it. */
	static float speedToKnob(float speed, int mode = 0) {
		if (mode == 2 && speed <= 0.f)
			return 0.f;
		if (speed == 0.f)
			return 0.5f;
		if (mode != 2 && std::fabs(std::fabs(speed) - 1.f) < 1e-5f)
			return speed > 0.f ? unityForward() : unityReverse();
		// Speed only ever rises away from the stop.
		float still = mode == 2 ? 0.f : 0.5f;
		float fast = speed > 0.f ? 1.f : 0.f;
		for (int i = 0; i < 40; ++i) {
			const float x = 0.5f * (still + fast);
			if (std::fabs(knobToSpeed(x, mode)) < std::fabs(speed))
				still = x;
			else
				fast = x;
		}
		return fast;
	}

	static float speedToSemitones(float speed) {
		if (speed == 0.f)
			return 0.f;
		return 12.f * std::log2(std::fabs(speed)) * (speed < 0.f ? -1.f : 1.f);
	}
};

} // namespace tapefield
