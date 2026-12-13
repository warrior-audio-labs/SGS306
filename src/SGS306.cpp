#include "plugin.hpp"
#include "BandpassFilter.hpp"
#include "RandomEngines.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <random>

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float sanitizef(float v) { return std::isfinite(v) ? v : 0.f; }
static inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

struct SGS306 : Module {
	enum ParamId {
		R1_BW, R1_BW_ATTEN, R2_BW, R2_BW_ATTEN,
		F1_CENTRE, F1_CENTRE_ATTEN, F1_BWQ, F1_BW_ATTEN, F1_MODIDX,
		F2_CENTRE, F2_CENTRE_ATTEN, F2_BWQ, F2_BW_ATTEN, F2_MODIDX,
		PARAMS_LEN
	};
	enum InputId {
		R1_BW_CV, R1_PULSE, R1_EXT,
		R2_BW_CV, R2_PULSE, R2_EXT,
		F1_CENTRE_CV, F1_BW_CV, F1_MOD_IN, F1_MOD_DEPTH_CV, F1_AUDIO,
		F2_CENTRE_CV, F2_BW_CV, F2_MOD_IN, F2_MOD_DEPTH_CV, F2_AUDIO,
		INPUTS_LEN
	};
	enum OutputId {
		NOISE_FLAT, NOISE_HP, NOISE_LP, NOISE_PINK,
		R1_FLUCT, R1_STORED, R1_RAND,
		R2_FLUCT, R2_STORED, R2_RAND,
		F1_OUT, F2_OUT,
		OUTPUTS_LEN
	};
	enum LightId { LIGHTS_LEN };

	std::mt19937 rng;
	bool generatorSync = false;
	float lpState = 0.f;
	PinkNoise pink;
	FluctuatingChannel fluct[2];
	float storedOut[2] = {5.f, 5.f};
	bool prevPulse[2] = {false, false};
	BandpassFilter filters[2];

	float effBwHz[2] = {1.f, 1.f};
	float effCentreHz[2] = {500.f, 2500.f};
	float effQVal[2] = {2.f, 2.f};

	float drawU01() { return (float)(rng() >> 8) * (1.f / 16777216.f); }
	void seedPerInstance() { rng.seed((uint32_t)(random::uniform() * 4294967295.f) + 1u); }
	void seedFixed() { rng.seed(306306u); }
	void resetStates() {
		lpState = 0.f;
		pink.reset();
		for (auto& f : fluct)
			f.reset();
		storedOut[0] = storedOut[1] = 5.f;
		prevPulse[0] = prevPulse[1] = false;
		for (auto& f : filters)
			f.reset();
	}

	float bipolarParam(int id) { return clampf(sanitizef(params[id].getValue()), -1.f, 1.f); }

	struct FluctRateQuantity : ParamQuantity {
		float baseHz() {
			float v = clampf(sanitizef(getValue()), 0.f, 1.f);
			return 0.05f * std::pow(1000.f, v);
		}
		float effHz() {
			auto* m = dynamic_cast<SGS306*>(module);
			if (!m)
				return baseHz();
			int ch = (paramId == R2_BW) ? 1 : 0;
			int cvId = (ch == 0) ? R1_BW_CV : R2_BW_CV;
			return m->inputs[cvId].isConnected() ? m->effBwHz[ch] : baseHz();
		}
		std::string getDisplayValueString() override { return string::f("%.3g Hz", (double)effHz()); }
		float getDisplayValue() override { return effHz(); }
		void setDisplayValue(float hz) override {
			float h = clampf(sanitizef(hz), 0.05f, 50.f);
			setValue(clampf(std::log(h / 0.05f) / std::log(1000.f), 0.f, 1.f));
		}
	};

	struct CentreQuantity : ParamQuantity {
		float baseHz() {
			float v = clampf(sanitizef(getValue()), 0.f, 1.f);
			return 25.f * std::pow(800.f, v);
		}
		float effHz() {
			auto* m = dynamic_cast<SGS306*>(module);
			if (!m)
				return baseHz();
			int f = (paramId == F2_CENTRE) ? 1 : 0;
			int cvId = (f == 0) ? F1_CENTRE_CV : F2_CENTRE_CV;
			return m->inputs[cvId].isConnected() ? m->effCentreHz[f] : baseHz();
		}
		std::string getDisplayValueString() override { return string::f("%.3g Hz", (double)effHz()); }
		float getDisplayValue() override { return effHz(); }
		void setDisplayValue(float hz) override {
			float h = clampf(sanitizef(hz), 25.f, 20000.f);
			setValue(clampf(std::log(h / 25.f) / std::log(800.f), 0.f, 1.f));
		}
	};

	struct BandwidthQuantity : ParamQuantity {
		float baseQ() {
			float v = clampf(sanitizef(getValue()), 0.f, 1.f);
			return 0.5f * std::pow(40.f, v);
		}
		float effQ() {
			auto* m = dynamic_cast<SGS306*>(module);
			if (!m)
				return baseQ();
			int f = (paramId == F2_BWQ) ? 1 : 0;
			int cvId = (f == 0) ? F1_BW_CV : F2_BW_CV;
			return m->inputs[cvId].isConnected() ? m->effQVal[f] : baseQ();
		}
		std::string getDisplayValueString() override { return string::f("Q %.3g", (double)effQ()); }
		float getDisplayValue() override { return effQ(); }
		void setDisplayValue(float q) override {
			float qq = clampf(sanitizef(q), 0.5f, 20.f);
			setValue(clampf(std::log(qq / 0.5f) / std::log(40.f), 0.f, 1.f));
		}
	};

	SGS306() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		seedPerInstance();
		configParam<FluctRateQuantity>(R1_BW, 0.f, 1.f, 0.4343f, "Random 1 bandwidth");
		configParam(R1_BW_ATTEN, -1.f, 1.f, 1.f, "Random 1 bandwidth CV attenuverter", "%", -100.f, 100.f);
		configParam<FluctRateQuantity>(R2_BW, 0.f, 1.f, 0.4343f, "Random 2 bandwidth");
		configParam(R2_BW_ATTEN, -1.f, 1.f, 1.f, "Random 2 bandwidth CV attenuverter", "%", -100.f, 100.f);

		const float centreDefaults[2] = {0.449f, 0.689f};
		const char* fLetters[2] = {"1", "2"};
		for (int f = 0; f < 2; f++) {
			std::string p = string::f("Filter %s", fLetters[f]);
			int centreId = (f == 0) ? F1_CENTRE : F2_CENTRE;
			int centreAttId = (f == 0) ? F1_CENTRE_ATTEN : F2_CENTRE_ATTEN;
			int bwId = (f == 0) ? F1_BWQ : F2_BWQ;
			int bwAttId = (f == 0) ? F1_BW_ATTEN : F2_BW_ATTEN;
			int modIdxId = (f == 0) ? F1_MODIDX : F2_MODIDX;
			configParam<CentreQuantity>(centreId, 0.f, 1.f, centreDefaults[f], p + " centre frequency");
			configParam(centreAttId, -1.f, 1.f, 1.f, p + " centre CV attenuverter", "%", -100.f, 100.f);
			configParam<BandwidthQuantity>(bwId, 0.f, 1.f, 0.3757f, p + " bandwidth");
			configParam(bwAttId, -1.f, 1.f, 1.f, p + " bandwidth CV attenuverter", "%", -100.f, 100.f);
			configParam(modIdxId, 0.f, 1.f, 0.f, p + " modulation index", "%", 0.f, 100.f);
		}

		configInput(R1_BW_CV, "Random 1 bandwidth CV input");
		configInput(R1_PULSE, "Random 1 sample pulse input");
		configInput(R1_EXT, "Random 1 external CV input");
		configInput(R2_BW_CV, "Random 2 bandwidth CV input");
		configInput(R2_PULSE, "Random 2 sample pulse input");
		configInput(R2_EXT, "Random 2 external CV input");
		configInput(F1_CENTRE_CV, "Filter 1 centre CV input");
		configInput(F1_BW_CV, "Filter 1 bandwidth CV input");
		configInput(F1_MOD_IN, "Filter 1 mod input");
		configInput(F1_MOD_DEPTH_CV, "Filter 1 mod depth CV input");
		configInput(F1_AUDIO, "Filter 1 audio input, normalled to Flat Noise");
		configInput(F2_CENTRE_CV, "Filter 2 centre CV input");
		configInput(F2_BW_CV, "Filter 2 bandwidth CV input");
		configInput(F2_MOD_IN, "Filter 2 mod input");
		configInput(F2_MOD_DEPTH_CV, "Filter 2 mod depth CV input");
		configInput(F2_AUDIO, "Filter 2 audio input, normalled to Flat Noise");

		configOutput(NOISE_FLAT, "Flat noise output");
		configOutput(NOISE_HP, "High pass noise output");
		configOutput(NOISE_LP, "Low pass noise output");
		configOutput(NOISE_PINK, "Musically flat pink noise output");
		configOutput(R1_FLUCT, "Random 1 fluctuating CV output");
		configOutput(R1_STORED, "Random 1 stored CV output");
		configOutput(R1_RAND, "Random 1 randomised external CV output");
		configOutput(R2_FLUCT, "Random 2 fluctuating CV output");
		configOutput(R2_STORED, "Random 2 stored CV output");
		configOutput(R2_RAND, "Random 2 randomised external CV output");
		configOutput(F1_OUT, "Filter 1 audio output");
		configOutput(F2_OUT, "Filter 2 audio output");
	}

	void onReset(const Module::ResetEvent& e) override {
		Module::onReset(e);
		resetStates();
		effBwHz[0] = effBwHz[1] = 1.f;
		effCentreHz[0] = 500.f;
		effCentreHz[1] = 2500.f;
		effQVal[0] = effQVal[1] = 2.f;
		if (generatorSync)
			seedFixed();
	}

	void process(const ProcessArgs& args) override {
		float dt = sanitizef(args.sampleTime);
		if (dt < 0.f)
			dt = 0.f;
		float sr = (dt > 0.f) ? 1.f / dt : 48000.f;

		// Noise bank: one white draw per sample feeds all colours.
		float white11 = drawU01() * 2.f - 1.f;
		float whiteVolt = white11 * 5.f;
		float lpCoeff = 1.f - std::exp(-2.f * (float)M_PI * 1000.f * dt);
		lpState += lpCoeff * (whiteVolt - lpState);
		float lpScale = (lpCoeff > 1e-6f) ? std::sqrt((2.f - lpCoeff) / lpCoeff) : 1.f;
		float lpOut = clampf(lpState * lpScale, -10.f, 10.f);
		float hpScaleDenom = 1.f - lpCoeff / (2.f - lpCoeff);
		float hpScale = (hpScaleDenom > 1e-6f) ? 1.f / std::sqrt(hpScaleDenom) : 1.f;
		float hpOut = clampf((whiteVolt - lpState) * hpScale, -10.f, 10.f);
		float pinkOut = clampf(pink.process(white11) * 1.8f, -10.f, 10.f);
		outputs[NOISE_FLAT].setVoltage(whiteVolt);
		outputs[NOISE_HP].setVoltage(hpOut);
		outputs[NOISE_LP].setVoltage(lpOut);
		outputs[NOISE_PINK].setVoltage(pinkOut);

		// Random channels (SGS 305 fluctuating engine, pulse-sampled stored).
		const int bwParam[2] = {R1_BW, R2_BW};
		const int bwAtten[2] = {R1_BW_ATTEN, R2_BW_ATTEN};
		const int bwCv[2] = {R1_BW_CV, R2_BW_CV};
		const int pulseIn[2] = {R1_PULSE, R2_PULSE};
		const int extIn[2] = {R1_EXT, R2_EXT};
		const int fluctOut[2] = {R1_FLUCT, R2_FLUCT};
		const int storedOutId[2] = {R1_STORED, R2_STORED};
		const int randOut[2] = {R1_RAND, R2_RAND};
		for (int ch = 0; ch < 2; ch++) {
			float v = clampf(sanitizef(params[bwParam[ch]].getValue()), 0.f, 1.f);
			float pos = v;
			if (inputs[bwCv[ch]].isConnected())
				pos = clamp01(pos + clampf(sanitizef(params[bwAtten[ch]].getValue()), -1.f, 1.f) * clampf(sanitizef(inputs[bwCv[ch]].getVoltage()), -10.f, 10.f) / 10.f);
			float rate = 0.05f * std::pow(1000.f, pos);
			effBwHz[ch] = rate;
			if (fluct[ch].tick(dt, rate))
				fluct[ch].target = drawU01() * 10.f;
			float fluctOutV = fluct[ch].smooth(dt, rate);
			outputs[fluctOut[ch]].setVoltage(fluctOutV);

			bool gate = sanitizef(inputs[pulseIn[ch]].getVoltage()) >= 1.f;
			bool edge = gate && !prevPulse[ch];
			prevPulse[ch] = gate;
			if (edge)
				storedOut[ch] = fluctOutV;
			outputs[storedOutId[ch]].setVoltage(storedOut[ch]);
			float ext = clampf(sanitizef(inputs[extIn[ch]].getVoltage()), -10.f, 10.f);
			outputs[randOut[ch]].setVoltage(clampf(ext + (fluctOutV - 5.f), -10.f, 10.f));
		}

		// Bandpass filters.
		const int centreP[2] = {F1_CENTRE, F2_CENTRE};
		const int centreAtt[2] = {F1_CENTRE_ATTEN, F2_CENTRE_ATTEN};
		const int bwQP[2] = {F1_BWQ, F2_BWQ};
		const int bwAtt[2] = {F1_BW_ATTEN, F2_BW_ATTEN};
		const int modIdxP[2] = {F1_MODIDX, F2_MODIDX};
		const int centreCvIn[2] = {F1_CENTRE_CV, F2_CENTRE_CV};
		const int bwCvIn[2] = {F1_BW_CV, F2_BW_CV};
		const int modInIn[2] = {F1_MOD_IN, F2_MOD_IN};
		const int modDepthIn[2] = {F1_MOD_DEPTH_CV, F2_MOD_DEPTH_CV};
		const int audioIn[2] = {F1_AUDIO, F2_AUDIO};
		const int filtOut[2] = {F1_OUT, F2_OUT};
		const float log2_800 = 9.9658f;
		for (int f = 0; f < 2; f++) {
			float centrePos = clampf(sanitizef(params[centreP[f]].getValue()), 0.f, 1.f);
			if (inputs[centreCvIn[f]].isConnected())
				centrePos = clamp01(centrePos + clampf(sanitizef(params[centreAtt[f]].getValue()), -1.f, 1.f) * clampf(sanitizef(inputs[centreCvIn[f]].getVoltage()), -10.f, 10.f) / 10.f);
			float bwPos = clampf(sanitizef(params[bwQP[f]].getValue()), 0.f, 1.f);
			if (inputs[bwCvIn[f]].isConnected())
				bwPos = clamp01(bwPos + clampf(sanitizef(params[bwAtt[f]].getValue()), -1.f, 1.f) * clampf(sanitizef(inputs[bwCvIn[f]].getVoltage()), -10.f, 10.f) / 10.f);
			effCentreHz[f] = 25.f * std::pow(800.f, centrePos);
			effQVal[f] = 0.5f * std::pow(40.f, bwPos);

			float depth = clamp01(clampf(sanitizef(params[modIdxP[f]].getValue()), 0.f, 1.f) +
				(inputs[modDepthIn[f]].isConnected() ? clampf(sanitizef(inputs[modDepthIn[f]].getVoltage()), -10.f, 10.f) / 10.f : 0.f));
			float m = clampf(sanitizef(inputs[modInIn[f]].getVoltage()) / 10.f, -1.f, 1.f);
			float centrePosEff = clamp01(centrePos + depth * m * (2.f / log2_800));
			float centreHz = 25.f * std::pow(800.f, centrePosEff);
			float qEff = clampf(effQVal[f] * std::pow(2.f, depth * m * 2.f), 0.5f, 20.f);
			float amGain = (1.f - depth) + depth * (0.5f + 0.5f * m);

			float in = inputs[audioIn[f]].isConnected() ? clampf(sanitizef(inputs[audioIn[f]].getVoltage()), -10.f, 10.f) : whiteVolt;
			float y = filters[f].process(in, centreHz, qEff, sr) * amGain;
			outputs[filtOut[f]].setVoltage(clampf(y, -10.f, 10.f));
		}
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "generatorSync", json_boolean(generatorSync));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ)
			return;
		json_t* g = json_object_get(rootJ, "generatorSync");
		if (g && json_is_boolean(g)) {
			generatorSync = json_boolean_value(g);
			if (generatorSync) {
				seedFixed();
				resetStates();
			}
		}
	}
};

struct SGS306Widget : ModuleWidget {
	SGS306Widget(SGS306* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SGS306.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Noise outputs.
		addOutput(createOutputCentered<PJ301MPort>(Vec(70.f, 52.f), module, SGS306::NOISE_FLAT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(160.f, 52.f), module, SGS306::NOISE_HP));
		addOutput(createOutputCentered<PJ301MPort>(Vec(250.f, 52.f), module, SGS306::NOISE_LP));
		addOutput(createOutputCentered<PJ301MPort>(Vec(340.f, 52.f), module, SGS306::NOISE_PINK));

		// Random channels (creation order per design §4).
		const float randY[2][2] = {{104.f, 132.f}, {172.f, 200.f}};
		const int bwP[2] = {SGS306::R1_BW, SGS306::R2_BW};
		const int bwA[2] = {SGS306::R1_BW_ATTEN, SGS306::R2_BW_ATTEN};
		const int bwCvIn[2] = {SGS306::R1_BW_CV, SGS306::R2_BW_CV};
		const int pulseIn[2] = {SGS306::R1_PULSE, SGS306::R2_PULSE};
		const int extIn[2] = {SGS306::R1_EXT, SGS306::R2_EXT};
		const int fluctO[2] = {SGS306::R1_FLUCT, SGS306::R2_FLUCT};
		const int storedO[2] = {SGS306::R1_STORED, SGS306::R2_STORED};
		const int randO[2] = {SGS306::R1_RAND, SGS306::R2_RAND};
		for (int i = 0; i < 2; i++) {
			addParam(createParamCentered<RoundBlackKnob>(Vec(45.f, randY[i][0]), module, bwP[i]));
			addInput(createInputCentered<PJ301MPort>(Vec(120.f, randY[i][0]), module, bwCvIn[i]));
			addParam(createParamCentered<RoundBlackKnob>(Vec(195.f, randY[i][0]), module, bwA[i]));
			addOutput(createOutputCentered<PJ301MPort>(Vec(270.f, randY[i][0]), module, fluctO[i]));
			addOutput(createOutputCentered<PJ301MPort>(Vec(345.f, randY[i][0]), module, storedO[i]));
			addInput(createInputCentered<PJ301MPort>(Vec(45.f, randY[i][1]), module, pulseIn[i]));
			addInput(createInputCentered<PJ301MPort>(Vec(120.f, randY[i][1]), module, extIn[i]));
			addOutput(createOutputCentered<PJ301MPort>(Vec(195.f, randY[i][1]), module, randO[i]));
		}

		// Filters (Chunk 8 redesign: full-width rows per filter, creation =
		// panel order. Row 1: centre trio + BW trio; row 2: ModIdx, Mod Depth
		// CV, Mod In, Audio, Out.)
		const int centreP[2] = {SGS306::F1_CENTRE, SGS306::F2_CENTRE};
		const int centreA[2] = {SGS306::F1_CENTRE_ATTEN, SGS306::F2_CENTRE_ATTEN};
		const int bwQP[2] = {SGS306::F1_BWQ, SGS306::F2_BWQ};
		const int filtBwA[2] = {SGS306::F1_BW_ATTEN, SGS306::F2_BW_ATTEN};
		const int modIdxP[2] = {SGS306::F1_MODIDX, SGS306::F2_MODIDX};
		const int centreCv[2] = {SGS306::F1_CENTRE_CV, SGS306::F2_CENTRE_CV};
		const int bwCv[2] = {SGS306::F1_BW_CV, SGS306::F2_BW_CV};
		const int modIn[2] = {SGS306::F1_MOD_IN, SGS306::F2_MOD_IN};
		const int modDep[2] = {SGS306::F1_MOD_DEPTH_CV, SGS306::F2_MOD_DEPTH_CV};
		const int audioIn[2] = {SGS306::F1_AUDIO, SGS306::F2_AUDIO};
		const int filtOut[2] = {SGS306::F1_OUT, SGS306::F2_OUT};
		for (int f = 0; f < 2; f++) {
			float y1 = 240.f + f * 56.f;
			float y2 = 268.f + f * 56.f;
			addParam(createParamCentered<RoundBlackKnob>(Vec(35.f, y1), module, centreP[f]));
			addInput(createInputCentered<PJ301MPort>(Vec(105.f, y1), module, centreCv[f]));
			addParam(createParamCentered<RoundBlackKnob>(Vec(175.f, y1), module, centreA[f]));
			addParam(createParamCentered<RoundBlackKnob>(Vec(245.f, y1), module, bwQP[f]));
			addInput(createInputCentered<PJ301MPort>(Vec(315.f, y1), module, bwCv[f]));
			addParam(createParamCentered<RoundBlackKnob>(Vec(385.f, y1), module, filtBwA[f]));
			addParam(createParamCentered<RoundBlackKnob>(Vec(35.f, y2), module, modIdxP[f]));
			addInput(createInputCentered<PJ301MPort>(Vec(105.f, y2), module, modDep[f]));
			addInput(createInputCentered<PJ301MPort>(Vec(175.f, y2), module, modIn[f]));
			addInput(createInputCentered<PJ301MPort>(Vec(245.f, y2), module, audioIn[f]));
			addOutput(createOutputCentered<PJ301MPort>(Vec(315.f, y2), module, filtOut[f]));
		}
	}

	void appendContextMenu(Menu* menu) override {
		SGS306* m = dynamic_cast<SGS306*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Random generators"));
		menu->addChild(createCheckMenuItem("Generator sync", "", [=]() { return m->generatorSync; }, [=]() {
			json_t* oldJ = m->toJson();
			m->generatorSync = !m->generatorSync;
			if (m->generatorSync) {
				m->seedFixed();
				m->resetStates();
			} else {
				m->seedPerInstance();
			}
			history::ModuleChange* h = new history::ModuleChange;
			h->name = "change generator sync";
			h->moduleId = m->id;
			h->oldModuleJ = oldJ;
			h->newModuleJ = m->toJson();
			APP->history->push(h);
		}));
	}
};

Model* modelSGS306 = createModel<SGS306, SGS306Widget>("SGS306");
