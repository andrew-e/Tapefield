#include "MimeoEngine.hpp"

#include <algorithm>

namespace tapefield {

namespace {
constexpr float PI = 3.14159265358979323846f;

const float ZONE_LO[8] = {0.0013f, 0.0204f, 0.0816f, 0.1633f, 0.3265f, 0.6531f, 1.306f, 2.612f};
const float ZONE_HI[8] = {0.0204f, 0.0816f, 0.3265f, 0.6531f, 1.306f, 2.612f, 5.225f, 41.796f};
const float TEMPO_DIV[13] = {
	2.f, 1.75f, 1.6666667f, 1.5f, 1.3333333f, 1.25f, 1.f,
	0.8f, 0.75f, 0.6666667f, 0.6f, 0.5714286f, 0.5f
};

inline float smoothCoeff(float seconds, float sr) {
	if (seconds <= 0.f)
		return 1.f;
	return 1.f - std::exp(-1.f / (seconds * sr));
}

inline int wrapIndex(int i, int n) {
	i %= n;
	return i < 0 ? i + n : i;
}
} // namespace

void MimeoEngine::DelayBuffer::prepare(int n) {
	size = std::max(8, n);
	data.assign((size_t) size, 0.f);
	write = 0;
}

void MimeoEngine::DelayBuffer::reset() {
	std::fill(data.begin(), data.end(), 0.f);
	write = 0;
}

void MimeoEngine::DelayBuffer::push(float x) {
	if (size <= 0)
		return;
	data[(size_t) write] = x;
	write = wrapIndex(write + 1, size);
}

float MimeoEngine::DelayBuffer::readLinear(float pos) const {
	if (size <= 2)
		return 0.f;
	float p = std::fmod(pos, (float) size);
	if (p < 0.f)
		p += size;
	int i = (int) std::floor(p);
	float f = p - i;
	float a = data[(size_t) wrapIndex(i, size)];
	float b = data[(size_t) wrapIndex(i + 1, size)];
	return a + (b - a) * f;
}

float MimeoEngine::DelayBuffer::read(float pos) const {
	if (size <= 4)
		return 0.f;
	float p = std::fmod(pos, (float) size);
	if (p < 0.f)
		p += size;
	float fl = std::floor(p);
	int i = (int) fl;
	float f = p - fl;
	auto at = [&](int idx) -> float { return data[(size_t) wrapIndex(idx, size)]; };
	float xm1 = at(i - 1);
	float x0 = at(i);
	float x1 = at(i + 1);
	float x2 = at(i + 2);
	float c0 = x0;
	float c1 = 0.5f * (x1 - xm1);
	float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
	float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
	return ((c3 * f + c2) * f + c1) * f + c0;
}

void MimeoEngine::SVF::reset() {
	low = 0.f;
	band = 0.f;
}

void MimeoEngine::SVF::process(float x, float cutoff, float q, float sr, float& lp, float& bp, float& hp) {
	float f = 2.f * std::sin(PI * std::max(20.f, std::min(sr * 0.45f, cutoff)) / sr);
	f = std::max(0.0001f, std::min(1.4f, f));
	float damp = std::max(0.05f, std::min(2.f, 1.f / std::max(0.1f, q)));
	low += f * band;
	float high = x - low - damp * band;
	band += f * high;
	lp = low;
	bp = band;
	hp = high;
}

void MimeoEngine::ColorFilter::prepare(float sr) {
	svf.reset();
	hp = 0.f;
	hpCoeff = 1.f - std::exp(-2.f * PI * 700.f / sr);
}

void MimeoEngine::ColorFilter::reset() {
	svf.reset();
	hp = 0.f;
}

float MimeoEngine::ColorFilter::process(float x, float color) {
	color = clamp01(color);
	float dark = std::max(0.f, (0.75f - color) / 0.75f);
	float bright = std::max(0.f, (color - 0.75f) / 0.25f);
	float cutoff = 18000.f * std::pow(0.007f, dark);
	float q = 0.6f + 3.0f * std::sin(PI * color) * std::sin(PI * color);
	float lp, bp, hpOut;
	svf.process(x, cutoff, q, sampleRate, lp, bp, hpOut);
	hp += (x - hp) * hpCoeff;
	float out = lp * (1.f - bright * 0.35f);
	out += hpOut * bright * 0.55f;
	out += (x - hp) * bright * 0.35f;
	float neutral = 1.f - std::min(1.f, std::fabs(color - 0.75f) / 0.25f);
	return out * (1.f - neutral) + x * neutral;
}

void MimeoEngine::Allpass::prepare(int n) {
	size = std::max(4, n);
	data.assign((size_t) size, 0.f);
	write = 0;
}

void MimeoEngine::Allpass::reset() {
	std::fill(data.begin(), data.end(), 0.f);
	write = 0;
}

float MimeoEngine::Allpass::process(float x, float g) {
	if (size <= 0)
		return x;
	float delayed = data[(size_t) write];
	float y = -g * x + delayed;
	data[(size_t) write] = x + g * y;
	write = wrapIndex(write + 1, size);
	return y;
}

void MimeoEngine::Compressor::reset() {
	env = 0.f;
}

float MimeoEngine::Compressor::process(float x, float sr) {
	float a = std::fabs(x);
	float coeff = a > env ? smoothCoeff(0.0015f, sr) : smoothCoeff(0.08f, sr);
	env += (a - env) * coeff;
	const float threshold = 0.65f;
	const float ratio = 4.f;
	if (env > threshold)
		x *= (threshold + (env - threshold) / ratio) / std::max(1e-6f, env);
	return std::max(-1.2f, std::min(1.2f, x));
}

void MimeoEngine::prepare(float rate) {
	sampleRate = std::max(1000.f, rate);
	capacity = (int) std::ceil(MAX_SECONDS * sampleRate) + 8;
	for (int ch = 0; ch < 2; ++ch) {
		buf[ch].prepare(capacity);
		colorFilter[ch].sampleRate = sampleRate;
		colorFilter[ch].prepare(sampleRate);
		for (int i = 0; i < 4; ++i) {
			int d = (int) std::round((0.011f + i * 0.009f) * sampleRate);
			haloAp[ch][i].prepare(d);
		}
		feedbackComp[ch].reset();
	}
	prepared = true;
	reset();
}

void MimeoEngine::reset() {
	for (int ch = 0; ch < 2; ++ch) {
		buf[ch].reset();
		colorFilter[ch].reset();
		for (int i = 0; i < 4; ++i)
			haloAp[ch][i].reset();
		feedbackComp[ch].reset();
	}
	writePos = 0;
	delayA[0] = delayA[1] = 1.f;
	delayB[0] = delayB[1] = 1.f;
	fade = 1.f;
	lastZone = -1;
	lastTempoIndex = -1;
	reversePhase[0] = reversePhase[1] = 0.f;
	revPos[0] = revPos[1] = 0.f;
	flipPrev = holdPrev = skewPrev = false;
	skewOffset = 0.f;
	skewBase = 0.5f;
	flippedChunk[0] = flippedChunk[1] = 0;
	chunkDir[0] = chunkDir[1] = -1;
	holdStart[0] = holdStart[1] = 0.f;
	holdLen[0] = holdLen[1] = 1.f;
	holdPhase[0] = holdPhase[1] = 0.f;
	tempoActive = false;
	tempoPeriod = 0.f;
	tempoClockPrev = false;
	tempoTimer = 0.f;
	tempoIndex = 0;
	ratePhase[0] = ratePhase[1] = 0.f;
	ratePulse[0] = ratePulse[1] = 0.f;
	rng = 0x51ed270bu ^ (uint32_t) (sampleRate * 17.f);
	status = MimeoStatus();
}

void MimeoEngine::process(const MimeoControls& c, const MimeoOutputs&, MimeoOutputs& out) {
	if (!prepared)
		prepare(sampleRate);

	const float dt = 1.f / sampleRate;
	const float cvScale = 1.f / 8.f;

	float mix = c.mixCvConnected ? clamp01(c.mixCv * cvScale * c.mixAtten) : clamp01(c.mix);
	float repeats = clamp01(c.repeats + (c.repeatsCvConnected ? c.repeatsCv * cvScale : 0.f));
	float halo = clamp01(c.halo + (c.haloCvConnected ? c.haloCv * cvScale : 0.f));
	float zoneCtl = clamp01(c.zone + (c.zoneCvConnected ? c.zoneCv * cvScale * c.zoneAtten : 0.f));
	float color = clamp01(c.color + (c.colorCvConnected ? c.colorCv * cvScale * c.colorAtten : 0.f));
	float rateCtl = clamp01(c.rate + (c.rateCvConnected ? c.rateCv * cvScale * c.rateAtten : 0.f));

	zoneSmooth += (zoneCtl - zoneSmooth) * smoothCoeff(0.02f, sampleRate);
	rateSmooth += (rateCtl - rateSmooth) * smoothCoeff(0.02f, sampleRate);
	repeatsSmooth += (repeats - repeatsSmooth) * smoothCoeff(0.03f, sampleRate);
	haloSmooth += (halo - haloSmooth) * smoothCoeff(0.03f, sampleRate);
	colorSmooth += (color - colorSmooth) * smoothCoeff(0.03f, sampleRate);
	mixSmooth += (mix - mixSmooth) * smoothCoeff(0.02f, sampleRate);
	microSmooth += (c.microRate - microSmooth) * smoothCoeff(0.005f, sampleRate);

	int zone = std::max(0, std::min(7, (int) std::lround(zoneSmooth * 7.f)));

	bool tempoEdge = c.tempoConnected && c.tempo > 2.5f && !tempoClockPrev;
	tempoClockPrev = c.tempoConnected && c.tempo > 2.5f;
	if (tempoEdge) {
		if (tempoTimer > 0.f && tempoTimer < 3.f)
			tempoPeriod = tempoTimer;
		tempoTimer = 0.f;
		tempoActive = tempoPeriod > 0.f;
	}
	else {
		tempoTimer += dt;
		if (tempoTimer > 4.f && !c.tempoConnected)
			tempoActive = false;
	}

	int rateIndex = std::max(0, std::min(12, (int) std::lround(rateSmooth * 12.f)));

	bool zoneChanged = zone != lastZone;
	bool tempoChanged = tempoActive && rateIndex != lastTempoIndex;
	lastZone = zone;
	lastTempoIndex = rateIndex;

	if (c.skewOn && !skewPrev) {
		skewBase = rateSmooth;
		skewOffset = 0.f;
	}
	skewPrev = c.skewOn;
	if (c.skewOn)
		skewOffset = (rateSmooth - 0.5f) * 0.40f;
	float rL = c.skewOn ? skewBase + skewOffset : rateSmooth + skewOffset;
	float rR = c.skewOn ? skewBase - skewOffset : rateSmooth - skewOffset;
	rL = clamp01(rL);
	rR = clamp01(rR);

	auto zoneDelay = [&](float r) {
		float lo = ZONE_LO[zone];
		float hi = ZONE_HI[zone];
		return lo * std::pow(hi / lo, clamp01(r));
	};

	float tempoFactor = TEMPO_DIV[rateIndex];
	float tempoTarget = 0.f;
	if (tempoActive && tempoPeriod > 0.f)
		tempoTarget = tempoPeriod * tempoFactor * std::pow(2.f, (float) (zone - 4));

	auto targetDelay = [&](float r) {
		float d = zoneDelay(r);
		if (tempoActive && tempoTarget > 0.f)
			d = std::max(ZONE_LO[zone] * 0.25f, std::min(ZONE_HI[zone] * 1.25f, tempoTarget));
		// microRate: 1V/oct in zone 0, small linear Doppler elsewhere.
		if (zone == 0)
			d *= std::pow(2.f, microSmooth);
		else
			d *= (1.f + microSmooth * 0.035f);
		return std::max(2.f, std::min((float) capacity - 6.f, d * sampleRate));
	};

	float t0 = targetDelay(rL);
	float t1 = targetDelay(rR);

	if (zoneChanged || tempoChanged) {
		delayB[0] = t0;
		delayB[1] = t1;
		fade = 0.f;
	}
	else {
		delayA[0] += (t0 - delayA[0]) * smoothCoeff(0.025f, sampleRate);
		delayA[1] += (t1 - delayA[1]) * smoothCoeff(0.025f, sampleRate);
		delayB[0] = delayA[0];
		delayB[1] = delayA[1];
	}
	if (fade < 1.f) {
		fade += dt / 0.018f;
		if (fade >= 1.f) {
			fade = 1.f;
			delayA[0] = delayB[0];
			delayA[1] = delayB[1];
		}
	}

	float inputGain = std::pow(10.f, c.inputGainDb / 20.f);
	float dryL = c.audioL;
	float dryR = c.audioR;
	if (!c.leftConnected && !c.rightConnected) {
		dryL = 0.f;
		dryR = 0.f;
	}
	else if (!c.rightConnected) {
		dryR = dryL;
	}
	else if (!c.leftConnected) {
		dryL = dryR;
	}
	dryL *= inputGain;
	dryR *= inputGain;

	bool holdEdge = c.hold && !holdPrev;
	bool flipEdge = c.flip && !flipPrev;
	bool holdNow = c.hold;
	if (holdEdge) {
		for (int ch = 0; ch < 2; ++ch) {
			holdLen[ch] = std::max(2.f, delayA[ch]);
			holdStart[ch] = writePos - holdLen[ch] * (0.05f + 0.95f * repeatsSmooth);
			holdPhase[ch] = 0.f;
		}
	}
	if (flipEdge) {
		for (int ch = 0; ch < 2; ++ch) {
			revPos[ch] = (float) writePos - 1.f;
			flippedChunk[ch] = 0;
			chunkDir[ch] = -1;
		}
	}
	holdPrev = c.hold;
	flipPrev = c.flip;

	float readAL = 0.f, readAR = 0.f;
	float readBL = 0.f, readBR = 0.f;
	auto readNormal = [&](int ch, float delay) {
		return buf[ch].read((float) writePos - delay);
	};
	auto readReverse = [&](int ch, float delay) {
		if (revPos[ch] <= (float) writePos - delay || revPos[ch] > (float) writePos)
			revPos[ch] = (float) writePos - 1.f;
		float v = buf[ch].read(revPos[ch]);
		revPos[ch] -= 1.f;
		return v;
	};
	auto readHold = [&](int ch) {
		float len = std::max(2.f, holdLen[ch]);
		float p = holdPhase[ch];
		p = std::fmod(p, len);
		if (p < 0.f)
			p += len;
		float v = buf[ch].read(holdStart[ch] + p);
		if (c.flip)
			holdPhase[ch] -= 1.f;
		else
			holdPhase[ch] += 1.f;
		return v;
	};

	if (holdNow) {
		for (int ch = 0; ch < 2; ++ch) {
			holdLen[ch] = std::max(2.f, delayA[ch]);
			holdStart[ch] = (float) writePos - holdLen[ch] * (0.05f + 0.95f * repeatsSmooth);
		}
		readAL = readHold(0);
		readAR = readHold(1);
		readBL = readAL;
		readBR = readAR;
	}
	else if (c.flip) {
		if (zone <= 1) {
			for (int ch = 0; ch < 2; ++ch) {
				if (++flippedChunk[ch] >= 70) {
					flippedChunk[ch] = 0;
					chunkDir[ch] = -chunkDir[ch];
					revPos[ch] = (float) writePos - 1.f;
				}
			}
			if (chunkDir[0] < 0)
				readAL = readReverse(0, delayA[0]);
			else
				readAL = readNormal(0, delayA[0]);
			if (chunkDir[1] < 0)
				readAR = readReverse(1, delayA[1]);
			else
				readAR = readNormal(1, delayA[1]);
		}
		else {
			readAL = readReverse(0, delayA[0]);
			readAR = readReverse(1, delayA[1]);
		}
		readBL = readAL;
		readBR = readAR;
	}
	else {
		readAL = readNormal(0, delayA[0]);
		readAR = readNormal(1, delayA[1]);
		readBL = readNormal(0, delayB[0]);
		readBR = readNormal(1, delayB[1]);
	}
	float wetL = readAL + (readBL - readAL) * fade;
	float wetR = readAR + (readBR - readAR) * fade;

	float fbL = colorFilter[0].process(wetL, colorSmooth);
	float fbR = colorFilter[1].process(wetR, colorSmooth);

	// Halo: stereo allpass diffusion matrix around the delay.
	float hL = fbL;
	float hR = fbR;
	float apG = 0.15f + 0.65f * haloSmooth;
	for (int i = 0; i < 4; ++i) {
		float aL = haloAp[0][i].process(hL, apG);
		float aR = haloAp[1][i].process(hR, apG);
		float cross = haloSmooth * 0.30f;
		hL = aL + (aR - aL) * cross;
		hR = aR + (aL - aR) * cross;
	}
	fbL = fbL * (1.f - haloSmooth) + hL * haloSmooth;
	fbR = fbR * (1.f - haloSmooth) + hR * haloSmooth;

	float gain = repeatsSmooth * 1.05f;
	if (gain > 0.999f)
		gain = 1.f + (gain - 0.999f) * 0.5f;
	fbL = feedbackComp[0].process(fbL * gain, sampleRate);
	fbR = feedbackComp[1].process(fbR * gain, sampleRate);

	if (repeatsSmooth < 0.0001f) {
		fbL = 0.f;
		fbR = 0.f;
	}

	if (c.pingPong) {
		float mono = 0.5f * (inputGain * (dryL + dryR));
		float swapL = fbR;
		float swapR = fbL;
		fbL = swapL;
		fbR = swapR;
		dryL = dryR = mono;
	}
	if (c.swap) {
		float swapL = fbR;
		fbR = fbL;
		fbL = swapL;
	}

	if (!holdNow) {
		buf[0].push(dryL + fbL);
		buf[1].push(dryR + fbR);
		writePos++;
	}

	float dryGain = std::cos(mixSmooth * PI * 0.5f);
	float wetGain = std::sin(mixSmooth * PI * 0.5f);
	float outL = dryL * dryGain + wetL * wetGain;
	float outR = dryR * dryGain + wetR * wetGain;

	out.l = std::max(-1.f, std::min(1.f, outL));
	out.r = std::max(-1.f, std::min(1.f, outR));

	// Rate pulses: OR of both channels. At shortest Zones this stays high.
	float rateHigh = 0.f;
	for (int ch = 0; ch < 2; ++ch) {
		float d = std::max(2.f, delayA[ch]);
		ratePhase[ch] += sampleRate / d;
		if (ratePhase[ch] >= 1.f) {
			ratePhase[ch] -= std::floor(ratePhase[ch]);
			ratePulse[ch] = 0.012f;
		}
		ratePulse[ch] = std::max(0.f, ratePulse[ch] - dt);
		if (ratePulse[ch] > 0.f || sampleRate / d > 30.f)
			rateHigh = 1.f;
	}
	out.rate = rateHigh * 8.f;
	(void) rateHigh;

	status.zone = zone;
	status.rate = rateSmooth;
	status.delayMs = delayA[0] / sampleRate * 1000.f;
	status.repeats = repeatsSmooth;
	status.halo = haloSmooth;
	status.color = colorSmooth;
	status.mix = mixSmooth;
	status.rateHz = sampleRate / std::max(2.f, delayA[0]);
	status.inputGainDb = c.inputGainDb;
	status.hold = holdNow;
	status.flip = c.flip;
	status.skew = c.skewOn;
	status.pingPong = c.pingPong;
	status.swap = c.swap;
	status.tempo = tempoActive;
	status.rateHigh = rateHigh > 0.f;
}

} // namespace tapefield
