#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Rack-free random-voltage engines for SGS 305 (design §§7-8).
// The module owns the std::mt19937 stream and supplies uniform
// draws in a fixed per-sample order; these classes own only state
// and the documented transformations, so they are unit-testable.

struct PinkNoise {
	float b[7] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
	void reset() {
		for (float& v : b)
			v = 0.f;
	}
	// Paul Kellett pink-noise filter bank. Input white sample in
	// [-1, 1]; output roughly [-1, 1] before module scaling.
	float process(float white) {
		b[0] = 0.99886f * b[0] + white * 0.0555179f;
		b[1] = 0.99332f * b[1] + white * 0.0750759f;
		b[2] = 0.96900f * b[2] + white * 0.1538520f;
		b[3] = 0.86650f * b[3] + white * 0.3104856f;
		b[4] = 0.55000f * b[4] + white * 0.5329522f;
		b[5] = 0.76160f * b[5] - white * 0.0168980f;
		float pink = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + white * 0.5362f;
		return pink * 0.11f;
	}
};

struct NoiseBank {
	float lpState = 0.f;
	PinkNoise pink;
	void reset() {
		lpState = 0.f;
		pink.reset();
	}
	// white11 in [-1,1]. integratedOut uses the design's leaky
	// integrator with output clamp(state x3, -1, 1) x 5 volts.
	void process(float white11, float dt, float& whiteOut, float& integratedOut, float& pinkOut) {
		whiteOut = white11 * 5.f;
		float coeff = 1.f - std::exp(-2.f * (float)M_PI * 200.f * dt);
		lpState += coeff * (white11 - lpState);
		float s = lpState * 3.f;
		s = s < -1.f ? -1.f : (s > 1.f ? 1.f : s);
		integratedOut = s * 5.f;
		float p = pink.process(white11) * 1.8f;
		pinkOut = p < -10.f ? -10.f : (p > 10.f ? 10.f : p);
	}
};

struct FluctuatingChannel {
	float phase = 0.f;
	float target = 5.f;
	float state = 5.f;
	void reset() {
		phase = 0.f;
		target = 5.f;
		state = 5.f;
	}
	// Returns true on the sample where a new sampled target is due.
	bool tick(float dt, float rateHz) {
		phase += rateHz * dt;
		if (phase >= 1.f) {
			phase -= std::floor(phase);
			return true;
		}
		return false;
	}
	float smooth(float dt, float rateHz) {
		float coeff = 1.f - std::exp(-2.f * (float)M_PI * rateHz * dt);
		state += coeff * (target - state);
		return state < 0.f ? 0.f : (state > 10.f ? 10.f : state);
	}
};

struct QuantizedRandom {
	float evenOut = 0.f;
	float skewedOut = 0.f;
	void reset() {
		evenOut = 0.f;
		skewedOut = 0.f;
	}
	static float stateVolts(int idx, int states) {
		if (states < 2)
			states = 2;
		idx = idx < 0 ? 0 : (idx > states - 1 ? states - 1 : idx);
		return (float)idx / (float)(states - 1) * 10.f;
	}
	void onPulse(int states, float skew, float uEven, float uSkew) {
		int eIdx = (int)std::floor(uEven * (float)states);
		evenOut = stateVolts(eIdx, states);
		float biased = std::pow(std::max(uSkew, 0.f), std::pow(4.f, -skew));
		int sIdx = (int)std::floor(biased * (float)states);
		skewedOut = stateVolts(sIdx, states);
	}
};

struct StoredRandom {
	float stored = 5.f;
	void reset() { stored = 5.f; }
	void onPulse(float degree, float chaos, float skew, float uDegree, float uCandidate) {
		if (uDegree >= degree)
			return;
		float biased = std::pow(std::max(uCandidate, 0.f), std::pow(4.f, -skew));
		float offset = (biased - 0.5f) * 2.f * (0.1f + 0.9f * chaos) * 10.f;
		float cand = stored + offset;
		stored = cand < 0.f ? 0.f : (cand > 10.f ? 10.f : cand);
	}
};

struct Integrator {
	float state = 0.f;
	void reset() { state = 0.f; }
	float process(float dt, float input, float rateHz) {
		float coeff = 1.f - std::exp(-2.f * (float)M_PI * rateHz * dt);
		state += coeff * (input - state);
		return state < -10.f ? -10.f : (state > 10.f ? 10.f : state);
	}
};

struct AlternatingSH {
	float out1 = 0.f, out2 = 0.f, out3 = 0.f;
	uint32_t counter = 0;
	void reset() {
		out1 = out2 = out3 = 0.f;
		counter = 0;
	}
	void onPulse(float input) {
		counter++;
		out3 = input;
		if (counter % 2u == 1u)
			out1 = input;
		else
			out2 = input;
	}
};
