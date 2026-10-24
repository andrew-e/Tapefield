#pragma once

#include <cmath>

namespace tapefield {

// Polyphase IIR half-band filter for 2x up/down-sampling: two parallel chains
// of first-order allpass sections, H(z) = 0.5 * (A0(z^2) + z^-1 A1(z^2)).
// Elliptic design (8 coefficients, transition 0.04 of the 2x rate): flat to
// 0.21 x the 2x rate (20.2 kHz at a 48 kHz base rate), more than 95 dB of
// rejection above 0.29 x, and only a few samples of delay.
struct HalfbandCoefficients {
	static const int N = 8;
	float c[N];

	HalfbandCoefficients() {
		design(0.04);
	}

	void design(double transition) {
		const double pi = 3.14159265358979323846;
		double k = std::tan((1.0 - transition * 2.0) * pi / 4.0);
		k *= k;
		double kksqrt = std::pow(1.0 - k * k, 0.25);
		double e = 0.5 * (1.0 - kksqrt) / (1.0 + kksqrt);
		double e2 = e * e;
		double e4 = e2 * e2;
		double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
		const int order = N * 2 + 1;
		for (int index = 0; index < N; ++index) {
			int cc = index + 1;
			double num = 0.0;
			{
				int i = 0;
				double j = 1.0;
				double t;
				do {
					t = std::pow(q, (double) (i * (i + 1))) * std::sin((i * 2 + 1) * cc * pi / order) * j;
					num += t;
					j = -j;
					++i;
				} while (std::fabs(t) > 1e-30 && i < 64);
			}
			num *= std::pow(q, 0.25);
			double den = 0.5;
			{
				int i = 1;
				double j = -1.0;
				double t;
				do {
					t = std::pow(q, (double) (i * i)) * std::cos(i * 2 * cc * pi / order) * j;
					den += t;
					j = -j;
					++i;
				} while (std::fabs(t) > 1e-30 && i < 64);
			}
			double ww = num / den;
			double wwsq = ww * ww;
			double x = std::sqrt((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq);
			c[index] = (float) ((1.0 - x) / (1.0 + x));
		}
	}

	static const HalfbandCoefficients& get() {
		static const HalfbandCoefficients coefficients;
		return coefficients;
	}
};

// One chain of first-order allpass sections running at the base rate.
struct AllpassChain {
	static const int M = HalfbandCoefficients::N / 2;
	float x1[M];
	float y1[M];

	AllpassChain() {
		reset();
	}
	void reset() {
		for (int i = 0; i < M; ++i)
			x1[i] = y1[i] = 0.f;
	}
	float process(float x, const float* c, int stride) {
		for (int i = 0; i < M; ++i) {
			float a = c[i * stride];
			float y = a * (x - y1[i]) + x1[i];
			x1[i] = x;
			y1[i] = y;
			x = y;
		}
		return x;
	}
	// Steady state for a constant input v (allpass DC gain is 1).
	void prime(float v) {
		for (int i = 0; i < M; ++i)
			x1[i] = y1[i] = v;
	}
	void sanitize() {
		for (int i = 0; i < M; ++i) {
			if (!std::isfinite(x1[i]) || !std::isfinite(y1[i]))
				x1[i] = y1[i] = 0.f;
		}
	}
};

// 1 sample in -> 2 samples out.
struct Upsampler2x {
	AllpassChain even;
	AllpassChain odd;

	void reset() {
		even.reset();
		odd.reset();
	}
	void prime(float v) {
		even.prime(v);
		odd.prime(v);
	}
	void process(float x, float& out0, float& out1) {
		const float* c = HalfbandCoefficients::get().c;
		out0 = even.process(x, c, 2);
		out1 = odd.process(x, c + 1, 2);
	}
};

// 2 samples in -> 1 sample out.
struct Decimator2x {
	AllpassChain even;
	AllpassChain odd;
	float oddPrev = 0.f;

	void reset() {
		even.reset();
		odd.reset();
		oddPrev = 0.f;
	}
	void prime(float v) {
		even.prime(v);
		odd.prime(v);
		oddPrev = v;
	}
	float process(float in0, float in1) {
		const float* c = HalfbandCoefficients::get().c;
		float y = 0.5f * (even.process(in0, c, 2) + odd.process(oddPrev, c + 1, 2));
		oddPrev = in1;
		if (!std::isfinite(y)) {
			reset();
			return 0.f;
		}
		return y;
	}
};

} // namespace tapefield
