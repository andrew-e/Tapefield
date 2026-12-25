#pragma once

#include <algorithm>
#include <cmath>

namespace tapefield {

// Shared by every module's Wild control.
//
// Wild lets an engine take small decisions at musical moments (the next gene,
// the next repeat, a new note, a strong hit) and then live with them. Each
// decision is picked by folding a short memory of what the engine has just
// played into a number between 0 and 1, so the outcome depends on the sound
// and two almost identical performances drift apart.
//
// At zero every engine is exactly the plain module.

static const float WILD_DEFAULT = 0.25f;        // knob default
static const float WILD_SMOOTH_SECONDS = 0.01f; // glide of continuous depths
static const float WILD_FOLD = 7.7f;           // how fast two nearly equal histories come apart
static const float WILD_HOME_SECONDS = 0.5f;    // time at zero before standing decisions are undone

struct WildAmount {
	float now = 0.f;    // this sample's amount: chances, and depths fixed at a decision
	float smooth = 0.f; // glided amount: depths that apply all the time
	float idle = 1.f;   // seconds spent at zero (stops counting at 1)

	void process(float target, float dt) {
		if (!(target > 0.f)) // also catches NaN
			target = 0.f;
		now = std::min(1.f, target);
		idle = now > 0.f ? 0.f : std::min(1.f, idle + dt);
		smooth += (now - smooth) * std::min(1.f, dt / WILD_SMOOTH_SECONDS);
		if (now <= 0.f && smooth < 1e-4f)
			smooth = 0.f;
	}
	// Zero for long enough that this is a setting and not a gap between CV pulses.
	bool home() const {
		return idle >= WILD_HOME_SECONDS;
	}
};

struct WildFold {
	float x = 0.37f;

	static float frac(float v) {
		return v - std::floor(v);
	}
	void seed(float v) {
		x = frac(std::isfinite(v) ? v : 0.37f);
	}
	// The next decision, 0..1. `heard` is the engine's scaled memory of its own output.
	float next(float heard) {
		x = frac((std::isfinite(heard) ? heard : 0.f) + WILD_FOLD * x + 0.29f);
		return x;
	}
};

// Finds strong hits: a fast envelope standing well clear of a slow one.
struct WildOnset {
	float fast = 0.f;
	float slow = 0.f;
	float since = 1.f; // seconds since the last hit

	bool process(float level, float dt, float threshold, float gap) {
		if (!std::isfinite(level))
			level = 0.f;
		fast += (level - fast) * std::min(1.f, dt / 0.002f);
		slow += (level - slow) * std::min(1.f, dt / 0.08f);
		since = std::min(1.f, since + dt);
		if (since < gap || fast < threshold || fast < 1.8f * slow)
			return false;
		since = 0.f;
		return true;
	}
};

} // namespace tapefield
