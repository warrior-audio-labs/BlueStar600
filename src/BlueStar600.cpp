#include "plugin.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

// BlueStar600 (Warrior Audio Labs): dual-oscillator analog-style
// synthesizer voice modelled on the Studio Electronics Boomstar 5089
// architecture (published specifications). Original implementation;
// no Studio Electronics code, text or artwork is used.
// Param/input/output enum order = panel creation (tab) order.
//
// Builder constants (documented, tunable by ear):
//  - Playing pitch reference: 0 V/oct = C4 (MIDI note 60), 1 V/oct.
//    Range offsets from the playing pitch: LO -36, 32' -24, 16' -12,
//    8' 0, 4' +12, 2' +24 semitones (one octave per switch position).
//  - Osc 1 Wave Mix A: Triangle / Off / Saw; Wave Mix B: Sine / Off /
//    Square (centre-off toggles, engines summed and normalised).
//  - Sub-oscillator: square, one octave down, Half = 0.5x, Full = 1.0x
//    into the Osc 1 path (spec/owner decision, 2026-12-13).
//  - Envelope/glide segments are one-pole exponentials reaching
//    ~98% of target in the spoken segment time (coeff exp(-4/(T*sr))).
//  - Single trigger retriggers both envelopes on every new note
//    (incl. legato pitch changes); Multiple continues legato.
//  - Drone latches Env 2 gate once triggered, indefinitely sustaining
//    the last note until Drone is switched off (then normal release).
//  - Master (Env 2): Env 2 drives amplifier (always) and, in Master
//    mode, also filter frequency via the Filter Envelope Amount pot;
//    Env 1 then reaches Osc 2 frequency via the Osc 2 Mod Source
//    selector and Osc 1 pulse width via the Env1>PW1 pot.
//  - LFO Offset Square 1 = 10% duty, Offset Square 2 = 90% duty.
//  - PW CV: 0.1 of full PW range per volt. Resonance CV: +0.4 k
//    units per volt, clamped at the self-oscillation ceiling (k=4.2).
//  - Filter CV: 1 octave per volt. Amp CV: +0.1 VCA gain per volt,
//    summed with the routed envelope, clamped 0..2.
//  - Ladder: four trapezoidal (Zavalishin/ZDF) one-pole sections,
//    global resonance feedback taken from the previous sample output
//    (one-sample delay approximation), per-stage tanh saturation
//    with unity small-signal gain, diode-clipped feedback input.

static float utSan(float v) { return std::isfinite(v) ? v : 0.f; }
static double utSanD(double v) { return std::isfinite(v) ? v : 0.0; }
static int utClampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float utClampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float utClamp01(float v) { return utClampf(utSan(v), 0.f, 1.f); }
static float parseFirstFloat(const std::string& s, bool* ok) {
	const char* c = s.c_str();
	while (*c && !((*c >= '0' && *c <= '9') || *c == '-' || *c == '+')) c++;
	if (!*c) { if (ok) *ok = false; return 0.f; }
	char* end = nullptr;
	float v = std::strtof(c, &end);
	if (ok) *ok = end != c && std::isfinite(v);
	return v;
}

// Bandlimited saw/square/pulse helpers (polyBLEP, standard formulation).
static float polyBlep(float t, float dt) {
	if (dt <= 0.f) return 0.f;
	if (t < dt) {
		float x = t / dt;
		return x + x - x * x - 1.f;
	}
	if (t > 1.f - dt) {
		float x = (t - 1.f) / dt;
		return x * x + x + x + 1.f;
	}
	return 0.f;
}
static float sawBlepped(double phase, double dt) {
	float t = (float) (phase - std::floor(phase));
	float d = utClampf((float) dt, 0.f, 0.49f);
	return utSan(2.f * t - 1.f - polyBlep(t, d));
}
static float squareBlepped(double phase, double dt, float pw) {
	float t = (float) (phase - std::floor(phase));
	float d = utClampf((float) dt, 0.f, 0.49f);
	float p = utClampf(utSan(pw), 0.02f, 0.98f);
	float x = (t < p) ? 1.f : -1.f;
	x += polyBlep(t, d);
	float t2 = std::fmod(t + 1.f - p, 1.f);
	x -= polyBlep(t2, d);
	return utSan(x);
}
// Triangle as the integral of a 50% square (analytic integrated form).
static float triWave(double phase) {
	double p = phase - std::floor(phase);
	return (float) (p < 0.5 ? (4.0 * p - 1.0) : (3.0 - 4.0 * p));
}

struct BlueStar600 : Module {
	enum ParamId {
		OSC1_RANGE_PARAM, OSC1_WAVE_A_PARAM, OSC1_WAVE_B_PARAM, OSC1_PW_PARAM, OSC1_SUB_PARAM, OSC1_SYNC_PARAM,
		OSC2_RANGE_PARAM, OSC2_WAVE_PARAM, OSC2_FINE_PARAM, OSC2_MOD_DEPTH_PARAM, OSC2_MOD_SOURCE_PARAM, OSC2_TRACKING_PARAM,
		OSC1_LEVEL_PARAM, OSC2_LEVEL_PARAM, RING_LEVEL_PARAM, NOISE_LEVEL_PARAM, FEEDBACK_LEVEL_PARAM,
		FILTER_CUTOFF_PARAM, FILTER_RES_PARAM, FILTER_TRACKING_PARAM, FILTER_ENV1_AMOUNT_PARAM, FILTER_MOD2_DEPTH_PARAM, FILTER_MOD2_SOURCE_PARAM,
		ENV1_A_PARAM, ENV1_D_PARAM, ENV1_S_PARAM, ENV1_R_PARAM, ENV1_MODE_PARAM,
		ENV2_A_PARAM, ENV2_D_PARAM, ENV2_S_PARAM, ENV2_R_PARAM, ENV2_INVERT_LFO_PARAM, ENV2_TRIGGER_PARAM, ENV2_DRONE_MASTER_PARAM,
		XMOD_DEST_PARAM,
		LFO_RATE_PARAM, LFO_SYNC_PARAM, LFO_WAVE_PARAM, LFO1_DEPTH_PARAM, LFO1_DEST_PARAM, LFO2_DEPTH_PARAM,
		LFO2_DEST_PARAM, AMP_OVERDRIVE_PARAM, AMP_VOLUME_PARAM, MASTER_TUNE_PARAM, BEND_RANGE_PARAM, GLIDE_PARAM, DYNAMICS_PARAM,
		ENV1_PW1_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		IN_VOCT, IN_GATE, IN_FILTER_CV, IN_AMP_CV, IN_PW_CV, IN_RES_CV, IN_EXT,
		INPUTS_LEN
	};
	enum OutputId { OUT_MAIN, OUT_OSC, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	struct LogQuantity : ParamQuantity {
		float minV = 0.001f;
		float maxV = 5.f;
		int formatMode = 0; // 0 = Hz/kHz, 1 = ms/s, 2 = Hz plain
		float fracToVal(float f) const { return minV * std::pow(maxV / minV, utClamp01(f)); }
		float valToFrac(float v) const {
			v = utClampf(v, minV, maxV);
			return utClamp01(std::log(v / minV) / std::log(maxV / minV));
		}
		std::string getDisplayValueString() override {
			float v = fracToVal(getValue());
			if (formatMode == 1) {
				if (v < 1.f) return string::f("%.0f ms", (double) std::round(v * 1000.f));
				return string::f("%.2f s", (double) v);
			}
			if (formatMode == 2) return string::f("%.2f Hz", (double) v);
			if (v >= 1000.f) return string::f("%.2f kHz", (double) (v / 1000.f));
			return string::f("%.0f Hz", (double) std::round(v));
		}
		float getDisplayValue() override { return fracToVal(getValue()); }
		void setDisplayValue(float v) override { setValue(valToFrac(v)); }
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (!ok) return;
			if (formatMode == 1 && s.find("ms") != std::string::npos) v /= 1000.f;
			if (formatMode == 0 && s.find("kHz") != std::string::npos) v *= 1000.f;
			setValue(valToFrac(v));
		}
	};
	struct CentsQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			return string::f("%+d cents", (int) std::round(getValue()));
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue(utClampf(v, getMinValue(), getMaxValue()));
		}
	};
	// LFO Rate: speaks Hz when Sync is off; speaks the beat division
	// (the same knob position selects the division) when Sync is on.
	struct LfoRateQuantity : ParamQuantity {
		float fracToHz(float f) const { return 0.01f * std::pow(5000.f, utClamp01(f)); }
		float hzToFrac(float v) const {
			v = utClampf(v, 0.01f, 50.f);
			return utClamp01(std::log(v / 0.01f) / std::log(5000.f));
		}
		bool syncOn() const {
			auto* m = dynamic_cast<BlueStar600*>(module);
			return m && m->params[BlueStar600::LFO_SYNC_PARAM].getValue() > 0.5f;
		}
		int divIndex() { return utClampi((int) std::round(utClamp01(getValue()) * 6.f), 0, 6); }
		std::string getDisplayValueString() override {
			if (syncOn()) {
				static const char* names[7] = {
					"Whole note (96 clocks)", "Half note (48 clocks)",
					"Quarter note (24 clocks)", "Eighth note (12 clocks)",
					"Sixteenth note (6 clocks)", "32nd note (3 clocks)",
					"64th note (1.5 clocks)"};
				return names[divIndex()];
			}
			float v = fracToHz(getValue());
			return string::f("%.2f Hz", (double) v);
		}
		float getDisplayValue() override {
			return syncOn() ? (float) divIndex() : fracToHz(getValue());
		}
		void setDisplayValue(float v) override {
			if (syncOn()) {
				int idx = utClampi((int) std::round(v), 0, 6);
				setValue((float) idx / 6.f);
			} else {
				setValue(hzToFrac(v));
			}
		}
		void setDisplayValueString(std::string s) override {
			if (syncOn()) {
				struct Div { const char* key; int idx; };
				static const Div divs[] = {{"whole", 0}, {"half", 1}, {"quarter", 2},
					{"eighth", 3}, {"sixteenth", 4}, {"32nd", 5}, {"64th", 6},
					{"96", 0}, {"48", 1}, {"24", 2}, {"12", 3}, {"6", 4}, {"3", 5}};
				for (auto& d : divs) {
					if (s.find(d.key) != std::string::npos) {
						setValue((float) d.idx / 6.f);
						return;
					}
				}
			}
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (!ok) return;
			if (s.find("kHz") != std::string::npos) v *= 1000.f;
			setValue(hzToFrac(v));
		}
	};

	BlueStar600() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(OSC1_RANGE_PARAM, 0.f, 5.f, 3.f, "Oscillator 1 Range", {"LO", "32'", "16'", "8'", "4'", "2'"});
		configSwitch(OSC1_WAVE_A_PARAM, 0.f, 2.f, 2.f, "Oscillator 1 Waveform A", {"Triangle", "Off", "Saw"});
		configSwitch(OSC1_WAVE_B_PARAM, 0.f, 2.f, 1.f, "Oscillator 1 Waveform B", {"Sine", "Off", "Square"});
		configParam(OSC1_PW_PARAM, 0.02f, 0.98f, 0.5f, "Oscillator 1 Pulse Width", " %", 0.f, 100.f);
		configSwitch(OSC1_SUB_PARAM, 0.f, 2.f, 1.f, "Sub Oscillator", {"Half", "Off", "Full"});
		configSwitch(OSC1_SYNC_PARAM, 0.f, 1.f, 0.f, "Oscillator Sync", {"Off", "On"});
		configSwitch(OSC2_RANGE_PARAM, 0.f, 5.f, 3.f, "Oscillator 2 Range", {"LO", "32'", "16'", "8'", "4'", "2'"});
		configSwitch(OSC2_WAVE_PARAM, 0.f, 2.f, 0.f, "Oscillator 2 Waveform", {"Triangle", "Saw", "Square"});
		configParam<CentsQuantity>(OSC2_FINE_PARAM, -100.f, 100.f, 0.f, "Oscillator 2 Fine Tune", " cents");
		configParam(OSC2_MOD_DEPTH_PARAM, 0.f, 1.f, 0.f, "Oscillator 2 Modulation Depth", " %", 0.f, 100.f);
		configSwitch(OSC2_MOD_SOURCE_PARAM, 0.f, 2.f, 1.f, "Oscillator 2 Modulation Source", {"Envelope 1", "Off", "Envelope 2"});
		configSwitch(OSC2_TRACKING_PARAM, 0.f, 1.f, 1.f, "Oscillator 2 Keyboard Tracking", {"Off", "On"});
		configParam(OSC1_LEVEL_PARAM, 0.f, 1.f, 0.75f, "Oscillator 1 Level", " %", 0.f, 100.f);
		configParam(OSC2_LEVEL_PARAM, 0.f, 1.f, 0.f, "Oscillator 2 Level", " %", 0.f, 100.f);
		configParam(RING_LEVEL_PARAM, 0.f, 1.f, 0.f, "Ring Modulator Level", " %", 0.f, 100.f);
		configParam(NOISE_LEVEL_PARAM, 0.f, 1.f, 0.f, "Noise Level", " %", 0.f, 100.f);
		configParam(FEEDBACK_LEVEL_PARAM, 0.f, 1.f, 0.f, "Feedback Level", " %", 0.f, 100.f);
		configParam<LogQuantity>(FILTER_CUTOFF_PARAM, 0.f, 1.f, 0.72f, "Filter Cutoff Frequency", " Hz");
		configParam(FILTER_RES_PARAM, 0.f, 1.f, 0.1f, "Filter Resonance", " %", 0.f, 100.f);
		configSwitch(FILTER_TRACKING_PARAM, 0.f, 2.f, 1.f, "Filter Keyboard Tracking", {"Half", "Off", "Full"});
		configParam(FILTER_ENV1_AMOUNT_PARAM, 0.f, 1.f, 0.5f, "Filter Envelope Amount", " %", 0.f, 100.f);
		configParam(FILTER_MOD2_DEPTH_PARAM, 0.f, 1.f, 0.f, "Filter Modulation Depth", " %", 0.f, 100.f);
		configSwitch(FILTER_MOD2_SOURCE_PARAM, 0.f, 2.f, 1.f, "Filter Modulation Source", {"Oscillator 2", "Off", "LFO"});
		configParam<LogQuantity>(ENV1_A_PARAM, 0.f, 1.f, 0.15f, "Filter Envelope 1 Attack", " s");
		configParam<LogQuantity>(ENV1_D_PARAM, 0.f, 1.f, 0.45f, "Filter Envelope 1 Decay", " s");
		configParam(ENV1_S_PARAM, 0.f, 1.f, 0.7f, "Filter Envelope 1 Sustain", " %", 0.f, 100.f);
		configParam<LogQuantity>(ENV1_R_PARAM, 0.f, 1.f, 0.5f, "Filter Envelope 1 Release", " s");
		configSwitch(ENV1_MODE_PARAM, 0.f, 2.f, 1.f, "Filter Envelope 1 Mode", {"Invert", "Normal", "Loop"});
		configParam<LogQuantity>(ENV2_A_PARAM, 0.f, 1.f, 0.15f, "Amplifier Envelope 2 Attack", " s");
		configParam<LogQuantity>(ENV2_D_PARAM, 0.f, 1.f, 0.45f, "Amplifier Envelope 2 Decay", " s");
		configParam(ENV2_S_PARAM, 0.f, 1.f, 0.7f, "Amplifier Envelope 2 Sustain", " %", 0.f, 100.f);
		configParam<LogQuantity>(ENV2_R_PARAM, 0.f, 1.f, 0.5f, "Amplifier Envelope 2 Release", " s");
		configSwitch(ENV2_INVERT_LFO_PARAM, 0.f, 2.f, 1.f, "Amplifier Envelope 2 Invert/LFO Trigger", {"Invert", "Normal", "LFO Trigger"});
		configSwitch(ENV2_TRIGGER_PARAM, 0.f, 1.f, 1.f, "Envelope Trigger Mode", {"Single", "Multiple"});
		configSwitch(ENV2_DRONE_MASTER_PARAM, 0.f, 2.f, 1.f, "Amplifier Envelope 2 Drone/Master", {"Drone", "Normal", "Master"});
		configSwitch(XMOD_DEST_PARAM, 0.f, 2.f, 1.f, "Cross Modulation Destination", {"Oscillator 1 Pulse Width", "Off", "Oscillator 1 Frequency"});
		configParam<LfoRateQuantity>(LFO_RATE_PARAM, 0.f, 1.f, 0.5f, "LFO Rate", " Hz");
		configSwitch(LFO_SYNC_PARAM, 0.f, 1.f, 0.f, "LFO Sync", {"Off", "On"});
		configSwitch(LFO_WAVE_PARAM, 0.f, 8.f, 0.f, "LFO Waveform",
			{"Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Offset Square 1 (10%)", "Offset Square 2 (90%)", "Random", "Slew Random"});
		configParam(LFO1_DEPTH_PARAM, 0.f, 1.f, 0.f, "LFO 1 Modulation Depth", " %", 0.f, 100.f);
		configSwitch(LFO1_DEST_PARAM, 0.f, 2.f, 1.f, "LFO 1 Destination", {"Oscillator 1 Frequency", "Off", "Oscillator 1 Pulse Width"});
		configParam(LFO2_DEPTH_PARAM, 0.f, 1.f, 0.f, "LFO 2 Modulation Depth", " %", 0.f, 100.f);
		configSwitch(LFO2_DEST_PARAM, 0.f, 2.f, 1.f, "LFO 2 Destination", {"Oscillator 2 Frequency", "Off", "Oscillator 2 Pulse Width"});
		configSwitch(AMP_OVERDRIVE_PARAM, 0.f, 2.f, 1.f, "Amplifier Overdrive", {"I", "Off", "II"});
		configParam(AMP_VOLUME_PARAM, 0.f, 1.f, 0.8f, "Amplifier Volume", " %", 0.f, 100.f);
		configParam(MASTER_TUNE_PARAM, -5.f, 5.f, 0.f, "Master Tune", " semitones");
		getParamQuantity(MASTER_TUNE_PARAM)->snapEnabled = true;
		configParam(BEND_RANGE_PARAM, 0.f, 12.f, 2.f, "Bend Range", " semitones");
		configParam<LogQuantity>(GLIDE_PARAM, 0.f, 1.f, 0.1f, "Glide", " s");
		configParam(DYNAMICS_PARAM, 0.f, 1.f, 0.f, "Dynamics to Filter", " %", 0.f, 100.f);
		configParam(ENV1_PW1_PARAM, 0.f, 1.f, 0.f, "Envelope 1 to Oscillator 1 Pulse Width", " %", 0.f, 100.f);

		auto setLog = [this](int pid, float lo, float hi, int mode) {
			if (auto* q = dynamic_cast<LogQuantity*>(getParamQuantity(pid))) {
				q->minV = lo;
				q->maxV = hi;
				q->formatMode = mode;
			}
		};
		setLog(FILTER_CUTOFF_PARAM, 20.f, 20000.f, 0);
		setLog(ENV1_A_PARAM, 0.001f, 5.f, 1);
		setLog(ENV1_D_PARAM, 0.001f, 5.f, 1);
		setLog(ENV1_R_PARAM, 0.001f, 5.f, 1);
		setLog(ENV2_A_PARAM, 0.001f, 5.f, 1);
		setLog(ENV2_D_PARAM, 0.001f, 5.f, 1);
		setLog(ENV2_R_PARAM, 0.001f, 5.f, 1);
		setLog(GLIDE_PARAM, 0.001f, 5.f, 1);

		configInput(IN_VOCT, "Pitch CV Input");
		configInput(IN_GATE, "Gate Input");
		configInput(IN_FILTER_CV, "Filter CV Input");
		configInput(IN_AMP_CV, "Amplifier CV Input");
		configInput(IN_PW_CV, "Oscillator 1 Pulse Width CV Input");
		configInput(IN_RES_CV, "Resonance CV Input");
		configInput(IN_EXT, "External Audio Input");
		configOutput(OUT_MAIN, "Main Output");
		configOutput(OUT_OSC, "Oscillator Output");

		rng.seed((unsigned) rack::random::u32() ^ (unsigned) (uintptr_t) this);
	}

	float paramVal(int pid) { return utSan(params[pid].getValue()); }
	int paramInt(int pid, int lo, int hi) { return utClampi((int) std::round(paramVal(pid)), lo, hi); }
	bool connected(int iid) { return inputs[iid].isConnected(); }
	float inVolts(int iid) { return connected(iid) ? utSan(inputs[iid].getVoltage()) : 0.f; }
	float logVal(int pid, float lo, float hi) {
		return lo * std::pow(hi / lo, utClamp01(paramVal(pid)));
	}
	float rnd01() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng); }
	float rndBipolar() { return rnd01() * 2.f - 1.f; }

	// Semitone offsets for range indices 0..5 (LO, 32', 16', 8', 4', 2').
	static float rangeSemis(int idx) {
		static const float offs[6] = {-36.f, -24.f, -12.f, 0.f, 12.f, 24.f};
		return offs[utClampi(idx, 0, 5)];
	}
	// 0 V = C4 (261.626 Hz); total V/Oct clamped for alias safety.
	static float freqFromVoct(float voctTotal) {
		float v = utClampf(utSan(voctTotal), -6.f, 6.f);
		return utClampf(261.625565f * std::pow(2.f, v), 1.f, 20000.f);
	}

	// Exponential ADSR: one-pole segments toward targets, segment
	// transitions after the spoken segment time (see header note).
	struct Adsr {
		float level = 0.f;
		int stage = 0; // 0 idle, 1 attack, 2 decay, 3 sustain, 4 release
		int seg = 0;
		void trigger() { stage = 1; seg = 0; }
		void reset() { level = 0.f; stage = 0; seg = 0; }
		static float coeff(float sec, float sr) {
			float t = std::max(sec, 1e-4f);
			return std::exp(-4.f / (t * std::max(sr, 1.f)));
		}
		static int segSamples(float sec, float sr) {
			return std::max(1, (int) std::round(std::max(sec, 1e-4f) * sr));
		}
		float process(bool gate, float aSec, float dSec, float sus, float rSec, float sr) {
			sus = utClamp01(sus);
			if (!gate && stage >= 1 && stage <= 3) { stage = 4; seg = 0; }
			switch (stage) {
				case 1: {
					float c = coeff(aSec, sr);
					level += (1.f - c) * (1.f - level);
					if (++seg >= segSamples(aSec, sr) || level >= 0.999f) { level = 1.f; stage = 2; seg = 0; }
					break;
				}
				case 2: {
					float c = coeff(dSec, sr);
					level += (1.f - c) * (sus - level);
					if (++seg >= segSamples(dSec, sr) || std::fabs(level - sus) < 0.001f) { level = sus; stage = 3; seg = 0; }
					break;
				}
				case 3: {
					float c = coeff(0.03f, sr);
					level += (1.f - c) * (sus - level);
					break;
				}
				case 4: {
					float c = coeff(rSec, sr);
					level += (1.f - c) * (0.f - level);
					if (++seg >= segSamples(rSec, sr) || level <= 0.001f) { level = 0.f; stage = 0; seg = 0; }
					break;
				}
				default: level = 0.f; break;
			}
			level = utClamp01(level);
			return level;
		}
	};

	Adsr env1, env2;
	double osc1Phase = 0.0;
	double osc2Phase = 0.0;
	double subPhase = 0.0;
	double lfoPhase = 0.0;
	double lfoPrevPhase = -1.0;
	float lfoRandTarget = 0.f;
	float lfoSlewState = 0.f;
	float glideVolts = 0.f;
	float prevFilterOut = 0.f;
	struct LadderStage { double s = 0.0; double uPrev = 0.0; };
	LadderStage lad[4];
	float lastOsc2Sig = 0.f;
	std::mt19937 rng;
	// MIDI mono last-note state (held-note stack, most recent on top).
	std::vector<int> midiStack;
	float midiVelByNote[128] = {};
	int midiLastNote = 60;
	float midiLastVel = 1.f;
	float midiBend = 0.f; // -1..1
	long midiClockCount = 0;
	bool midiClockSeen = false;
	midi::InputQueue midiInput;
	bool prevGateHigh = false;
	bool prevEnv2GateEff = false;
	float lastNoteRefVoct = 0.f;
	bool env2DroneLatch = false;

	// Trapezoidal (ZDF/Zavalishin) one-pole lowpass stage:
	// y = ((1-G) * sPrev + G * (u + uPrev)) / (1+G), G = tan(pi*fc/sr).
	static double ladderStage(LadderStage& st, double u, double g) {
		double y = ((1.0 - g) * st.s + g * (u + st.uPrev)) / (1.0 + g);
		st.uPrev = u;
		st.s = y;
		return y;
	}

	void processMidi(int64_t frame) {
		midi::Message msg;
		while (midiInput.tryPop(&msg, frame)) {
			uint8_t st = msg.getStatus();
			if (st == 0x9 && msg.getValue() > 0) {
				int note = utClampi((int) msg.getNote(), 0, 127);
				midiStack.erase(std::remove(midiStack.begin(), midiStack.end(), note), midiStack.end());
				midiStack.push_back(note);
				midiVelByNote[note] = utClampf((float) msg.getValue() / 127.f, 0.f, 1.f);
				midiLastNote = note;
				midiLastVel = midiVelByNote[note];
			} else if (st == 0x8 || (st == 0x9 && msg.getValue() == 0)) {
				int note = (int) msg.getNote();
				midiStack.erase(std::remove(midiStack.begin(), midiStack.end(), note), midiStack.end());
				if (!midiStack.empty()) {
					midiLastNote = midiStack.back();
					midiLastVel = midiVelByNote[utClampi(midiLastNote, 0, 127)];
				}
			} else if (st == 0xe) {
				int v = ((int) msg.getValue() << 7 | (int) msg.getNote()) - 8192;
				midiBend = utClampf((float) v / 8192.f, -1.f, 1.f);
			} else if (st == 0xb && (int) msg.getNote() == 123) {
				midiStack.clear(); // All Notes Off; sustain pedal (CC 64) ignored by design
			}
			if (st == 0xf && msg.bytes.size() > 0 && (msg.bytes[0] & 0xff) == 0xf8) {
				midiClockCount++;
				midiClockSeen = true;
			}
		}
	}

	void onReset() override {
		Module::onReset();
		env1.reset();
		env2.reset();
		osc1Phase = osc2Phase = subPhase = lfoPhase = 0.0;
		lfoPrevPhase = -1.0;
		lfoRandTarget = 0.f;
		lfoSlewState = 0.f;
		glideVolts = 0.f;
		prevFilterOut = 0.f;
		for (auto& s : lad) s = LadderStage();
		lastOsc2Sig = 0.f;
		midiStack.clear();
		for (float& v : midiVelByNote) v = 0.f;
		midiLastNote = 60;
		midiLastVel = 1.f;
		midiBend = 0.f;
		midiClockCount = 0;
		midiClockSeen = false;
		prevGateHigh = false;
		prevEnv2GateEff = false;
		lastNoteRefVoct = 0.f;
		env2DroneLatch = false;
	}

	void process(const ProcessArgs& args) override {
		processMidi(args.frame);
		float sr = std::max(args.sampleRate, 1.f);

		// --- Pitch / gate sources (CV takes priority when patched) ---
		bool voctPatched = connected(IN_VOCT);
		bool midiGateActive = !midiStack.empty();
		float rawVoct = voctPatched ? inVolts(IN_VOCT) : ((float) midiLastNote - 60.f) / 12.f;
		bool gateHigh = false;
		if (connected(IN_GATE)) gateHigh = inVolts(IN_GATE) >= 1.f;
		else gateHigh = midiGateActive;
		float bendSemi = midiBend * paramVal(BEND_RANGE_PARAM);
		float masterTuneSemi = paramVal(MASTER_TUNE_PARAM);

		// --- Glide: exponential one-pole at pitch level (volts) ---
		{
			float glideSec = logVal(GLIDE_PARAM, 0.001f, 5.f);
			float c = std::exp(-4.f / (std::max(glideSec, 1e-4f) * sr));
			glideVolts += (1.f - c) * (utSan(rawVoct) - glideVolts);
			glideVolts = utSan(glideVolts);
		}

		// --- LFO ---
		float lfoOut = 0.f;
		{
			float rateHz = logVal(LFO_RATE_PARAM, 0.01f, 50.f);
			if (paramVal(LFO_SYNC_PARAM) > 0.5f && midiClockSeen) {
				static const double divs[7] = {96.0, 48.0, 24.0, 12.0, 6.0, 3.0, 1.5};
				int di = utClampi((int) std::round(utClamp01(paramVal(LFO_RATE_PARAM)) * 6.f), 0, 6);
				double cyc = divs[di];
				lfoPhase = std::fmod((double) midiClockCount, cyc) / cyc;
			} else {
				lfoPhase += (double) (rateHz / sr);
				if (lfoPhase >= 1.0) lfoPhase -= std::floor(lfoPhase);
			}
			double p = lfoPhase - std::floor(lfoPhase);
			// New random target at each cycle wrap (member state per instance).
			if (lfoPrevPhase < 0.0 || p < lfoPrevPhase - 1e-12)
				lfoRandTarget = rndBipolar();
			lfoPrevPhase = p;
			{
				float c = std::exp(-1.f / (0.05f * sr)); // 50 ms slew toward target
				lfoSlewState += (1.f - c) * (lfoRandTarget - lfoSlewState);
				lfoSlewState = utSan(lfoSlewState);
			}
			int wave = paramInt(LFO_WAVE_PARAM, 0, 8);
			switch (wave) {
				case 0: lfoOut = (float) std::sin(p * 2.0 * 3.14159265358979); break;
				case 1: lfoOut = triWave(p); break;
				case 2: lfoOut = (float) (2.0 * p - 1.0); break;
				case 3: lfoOut = (float) (1.0 - 2.0 * p); break;
				case 4: lfoOut = p < 0.5 ? 1.f : -1.f; break;
				case 5: lfoOut = p < 0.10 ? 1.f : -1.f; break; // Offset Square 1: 10% duty
				case 6: lfoOut = p < 0.90 ? 1.f : -1.f; break; // Offset Square 2: 90% duty
				case 7: lfoOut = lfoRandTarget; break;
				default: lfoOut = lfoSlewState; break;
			}
			lfoOut = utSan(lfoOut);
		}

		// --- Envelopes and trigger logic ---
		float a1s = logVal(ENV1_A_PARAM, 0.001f, 5.f);
		float d1s = logVal(ENV1_D_PARAM, 0.001f, 5.f);
		float r1s = logVal(ENV1_R_PARAM, 0.001f, 5.f);
		float a2s = logVal(ENV2_A_PARAM, 0.001f, 5.f);
		float d2s = logVal(ENV2_D_PARAM, 0.001f, 5.f);
		float r2s = logVal(ENV2_R_PARAM, 0.001f, 5.f);
		int env1Mode = paramInt(ENV1_MODE_PARAM, 0, 2); // 0 invert, 1 normal, 2 loop
		int env2Mode = paramInt(ENV2_INVERT_LFO_PARAM, 0, 2); // 0 invert, 1 normal, 2 LFO trigger
		bool singleTrig = paramInt(ENV2_TRIGGER_PARAM, 0, 1) == 0; // Single retriggers; Multiple legato-continues
		int env2DroneMaster = paramInt(ENV2_DRONE_MASTER_PARAM, 0, 2); // 0 drone, 1 normal, 2 master
		bool masterMode = env2DroneMaster == 2;
		bool droneMode = env2DroneMaster == 0;

		bool env2GateEff = (env2Mode == 2) ? (lfoOut > 0.f) : gateHigh;
		bool gateRising = gateHigh && !prevGateHigh;
		bool env2GateRising = env2GateEff && !prevEnv2GateEff;
		bool legatoChange = gateHigh && prevGateHigh &&
			std::fabs(utSan(rawVoct) - lastNoteRefVoct) >= (1.f / 12.f);
		if (gateRising || legatoChange) lastNoteRefVoct = utSan(rawVoct);
		if (!gateHigh) lastNoteRefVoct = utSan(rawVoct);

		bool env1Trigger = gateRising || (legatoChange && singleTrig);
		bool env2Trigger = env2GateRising || (legatoChange && singleTrig && env2GateEff);
		if (env1Trigger) env1.trigger();
		if (env2Trigger) env2.trigger();
		prevGateHigh = gateHigh;
		prevEnv2GateEff = env2GateEff;

		if (env2Trigger && droneMode) env2DroneLatch = true;
		if (!droneMode) env2DroneLatch = false;
		bool env2GateLevel = droneMode ? (env2DroneLatch || env2GateEff) : env2GateEff;

		float env1Raw = env1.process(gateHigh, a1s, d1s, paramVal(ENV1_S_PARAM), r1s, sr);
		if (env1Mode == 2 && gateHigh && env1.stage == 3) env1.trigger(); // loop while gate held
		float env1Out = env1Mode == 0 ? 1.f - env1Raw : env1Raw;
		float env2Raw = env2.process(env2GateLevel, a2s, d2s, paramVal(ENV2_S_PARAM), r2s, sr);
		float env2Out = env2Mode == 0 ? 1.f - env2Raw : env2Raw;
		env1Out = utSan(env1Out);
		env2Out = utSan(env2Out);
		float filterEnvSrc = masterMode ? env2Out : env1Out;

		// --- Oscillator frequencies ---
		float tuneVoct = (masterTuneSemi + bendSemi) / 12.f;
		// Osc 2 envelope modulation (source selector honoured in all modes).
		float osc2ModSemi = 0.f;
		{
			int src = paramInt(OSC2_MOD_SOURCE_PARAM, 0, 2); // 0 Env1, 1 Off, 2 Env2
			float envSrc = src == 0 ? env1Out : (src == 2 ? env2Out : 0.f);
			osc2ModSemi += envSrc * paramVal(OSC2_MOD_DEPTH_PARAM) * 12.f;
		}
		int lfo1Dest = paramInt(LFO1_DEST_PARAM, 0, 2); // 0 Osc1 Freq, 1 Off, 2 Osc1 PW
		int lfo2Dest = paramInt(LFO2_DEST_PARAM, 0, 2); // 0 Osc2 Freq, 1 Off, 2 Osc2 PW
		if (lfo2Dest == 0) osc2ModSemi += lfoOut * paramVal(LFO2_DEPTH_PARAM) * 12.f;
		float osc2BaseVoct = (paramVal(OSC2_TRACKING_PARAM) > 0.5f ? glideVolts : 0.f)
			+ rangeSemis(paramInt(OSC2_RANGE_PARAM, 0, 5)) / 12.f
			+ paramVal(OSC2_FINE_PARAM) / 1200.f
			+ ((paramVal(OSC2_TRACKING_PARAM) > 0.5f) ? tuneVoct : masterTuneSemi / 12.f)
			+ osc2ModSemi / 12.f;
		float osc2Freq = freqFromVoct(osc2BaseVoct);

		// Osc 1 frequency modulation: XMod-to-freq and LFO1-to-freq.
		float osc1ModSemi = 0.f;
		int xmodDest = paramInt(XMOD_DEST_PARAM, 0, 2); // 0 Osc1 PW, 1 Off, 2 Osc1 Freq
		if (xmodDest == 2) osc1ModSemi += utSan(lastOsc2Sig) * paramVal(OSC2_MOD_DEPTH_PARAM) * 12.f;
		if (lfo1Dest == 0) osc1ModSemi += lfoOut * paramVal(LFO1_DEPTH_PARAM) * 12.f;
		float osc1Freq = freqFromVoct(glideVolts
			+ rangeSemis(paramInt(OSC1_RANGE_PARAM, 0, 5)) / 12.f
			+ tuneVoct + osc1ModSemi / 12.f);

		double prevOsc1Phase = osc1Phase;
		osc1Phase += (double) (osc1Freq / sr);
		bool osc1Wrapped = std::floor(osc1Phase) > std::floor(prevOsc1Phase);
		if (osc1Phase >= 1.0) osc1Phase -= std::floor(osc1Phase);
		osc2Phase += (double) (osc2Freq / sr);
		if (paramVal(OSC1_SYNC_PARAM) > 0.5f && osc1Wrapped) osc2Phase = 0.0;
		if (osc2Phase >= 1.0) osc2Phase -= std::floor(osc2Phase);
		double subFreq = osc1Freq * 0.5;
		subPhase += subFreq / (double) sr;
		if (subPhase >= 1.0) subPhase -= std::floor(subPhase);
		osc1Phase = utSanD(osc1Phase);
		osc2Phase = utSanD(osc2Phase);
		subPhase = utSanD(subPhase);

		// Pulse widths: knob + Env1>PW1 + XMod-PW + LFO-PW + PW CV, clamped.
		float pwOsc1 = paramVal(OSC1_PW_PARAM);
		pwOsc1 += env1Out * paramVal(ENV1_PW1_PARAM) * 0.5f;
		if (xmodDest == 0) pwOsc1 += utSan(lastOsc2Sig) * paramVal(OSC2_MOD_DEPTH_PARAM) * 0.5f;
		if (lfo1Dest == 2) pwOsc1 += lfoOut * paramVal(LFO1_DEPTH_PARAM) * 0.5f;
		if (connected(IN_PW_CV)) pwOsc1 += inVolts(IN_PW_CV) * 0.1f;
		pwOsc1 = utClampf(utSan(pwOsc1), 0.02f, 0.98f);
		float pwOsc2 = 0.5f;
		if (lfo2Dest == 2) pwOsc2 += lfoOut * paramVal(LFO2_DEPTH_PARAM) * 0.5f;
		pwOsc2 = utClampf(utSan(pwOsc2), 0.02f, 0.98f);

		double dt1 = (double) (osc1Freq / sr);
		double dt2 = (double) (osc2Freq / sr);
		// Osc 1 additive waveform mix (normalised by active engine count).
		float osc1Sig = 0.f;
		{
			int wa = paramInt(OSC1_WAVE_A_PARAM, 0, 2); // 0 Triangle, 1 Off, 2 Saw
			int wb = paramInt(OSC1_WAVE_B_PARAM, 0, 2); // 0 Sine, 1 Off, 2 Square
			int active = 0;
			if (wa == 0) { osc1Sig += triWave(osc1Phase); active++; }
			else if (wa == 2) { osc1Sig += sawBlepped(osc1Phase, dt1); active++; }
			if (wb == 0) { osc1Sig += (float) std::sin(osc1Phase * 2.0 * 3.14159265358979); active++; }
			else if (wb == 2) { osc1Sig += squareBlepped(osc1Phase, dt1, pwOsc1); active++; }
			if (active > 0) osc1Sig /= (float) active;
		}
		float osc2Sig = 0.f;
		{
			int w2 = paramInt(OSC2_WAVE_PARAM, 0, 2); // 0 Triangle, 1 Saw, 2 Square
			if (w2 == 0) osc2Sig = triWave(osc2Phase);
			else if (w2 == 1) osc2Sig = sawBlepped(osc2Phase, dt2);
			else osc2Sig = squareBlepped(osc2Phase, dt2, pwOsc2);
		}
		osc1Sig = utSan(osc1Sig);
		osc2Sig = utSan(osc2Sig);
		lastOsc2Sig = osc2Sig;

		float subSig = 0.f;
		{
			int subMode = paramInt(OSC1_SUB_PARAM, 0, 2); // 0 Half, 1 Off, 2 Full
			float subLev = subMode == 0 ? 0.5f : (subMode == 2 ? 1.f : 0.f);
			if (subLev > 0.f) subSig = squareBlepped(subPhase, subFreq / (double) sr, 0.5f) * subLev;
		}
		float ringSig = (float) std::tanh((double) osc1Sig * (double) osc2Sig * 2.0);

		float mixSum = (osc1Sig + subSig) * paramVal(OSC1_LEVEL_PARAM)
			+ osc2Sig * paramVal(OSC2_LEVEL_PARAM)
			+ ringSig * paramVal(RING_LEVEL_PARAM)
			+ rndBipolar() * paramVal(NOISE_LEVEL_PARAM)
			+ (connected(IN_EXT) ? inVolts(IN_EXT) * 0.8f : 0.f);
		mixSum = utSan(mixSum);

		// --- Filter: ZDF Moog ladder with saturation + diode feedback ---
		float dynVel = 0.f;
		if (midiGateActive) dynVel = midiLastVel;
		else if (connected(IN_GATE)) dynVel = utClampf(inVolts(IN_GATE) / 10.f, 0.f, 1.f);
		int trackSel = paramInt(FILTER_TRACKING_PARAM, 0, 2); // 0 Half, 1 Off, 2 Full
		float trackFactor = trackSel == 0 ? 0.5f : (trackSel == 2 ? 1.f : 0.f);
		float mod2Src = 0.f;
		{
			int ms = paramInt(FILTER_MOD2_SOURCE_PARAM, 0, 2); // 0 Osc2, 1 Off, 2 LFO
			if (ms == 0) mod2Src = osc2Sig;
			else if (ms == 2) mod2Src = lfoOut;
		}
		float fcHz = logVal(FILTER_CUTOFF_PARAM, 20.f, 20000.f);
		float fcModOct = trackFactor * glideVolts
			+ filterEnvSrc * paramVal(FILTER_ENV1_AMOUNT_PARAM) * 4.f
			+ mod2Src * paramVal(FILTER_MOD2_DEPTH_PARAM) * 2.f
			+ (connected(IN_FILTER_CV) ? inVolts(IN_FILTER_CV) * 1.0f : 0.f)
			+ dynVel * paramVal(DYNAMICS_PARAM) * 2.f;
		float fcMax = std::min(20000.f, sr * 0.45f);
		float fc = utClampf(fcHz * std::pow(2.f, utClampf(utSan(fcModOct), -8.f, 8.f)), 20.f, fcMax);
		float resK = paramVal(FILTER_RES_PARAM) * 4.2f
			+ (connected(IN_RES_CV) ? inVolts(IN_RES_CV) * 0.4f : 0.f)
			+ dynVel * paramVal(DYNAMICS_PARAM) * 1.0f;
		resK = utClampf(utSan(resK), 0.f, 4.2f);

		double g = std::tan(3.14159265358979 * (double) fc / (double) sr);
		if (!std::isfinite(g) || g < 0.0) g = 0.0;
		double diodeFb = std::tanh((double) utSan(prevFilterOut) * (double) paramVal(FEEDBACK_LEVEL_PARAM) * 2.0) * 0.5;
		double u = (double) mixSum + diodeFb - (double) resK * (double) utSan(prevFilterOut);
		double y = u;
		for (int s = 0; s < 4; s++) {
			y = ladderStage(lad[s], u, g);
			y = std::tanh(y * 1.15) * 0.8695652174; // per-stage saturation, unity small-signal gain
			y = utSanD(y);
			u = y;
		}
		float filtOut = utSan((float) y);
		prevFilterOut = filtOut;

		// --- Amplifier: routed Env 2 (+ MIDI velocity when MIDI-gated), Amp CV summed ---
		float ampVelFactor = 1.f;
		if (midiGateActive && !connected(IN_GATE))
			ampVelFactor = 0.15f + 0.85f * utClamp01(midiLastVel);
		float ampGain = env2Out * ampVelFactor
			+ (connected(IN_AMP_CV) ? inVolts(IN_AMP_CV) * 0.1f : 0.f);
		ampGain = utClampf(utSan(ampGain), 0.f, 2.f);
		int odMode = paramInt(AMP_OVERDRIVE_PARAM, 0, 2); // 0 I, 1 Off, 2 II
		float ampIn = filtOut * ampGain;
		float ampOut = ampIn;
		if (odMode != 1) {
			float og = odMode == 0 ? 2.f : 4.f;
			ampOut = (float) std::tanh((double) ampIn * (double) og) * 0.8f;
		}
		float mainOut = utClampf(utSan(ampOut * paramVal(AMP_VOLUME_PARAM) * 5.f), -10.f, 10.f);
		float oscTap = utClampf(utSan(((osc1Sig + subSig) * paramVal(OSC1_LEVEL_PARAM)
			+ osc2Sig * paramVal(OSC2_LEVEL_PARAM)) * 5.f), -10.f, 10.f);

		outputs[OUT_MAIN].setVoltage(mainOut);
		outputs[OUT_OSC].setVoltage(oscTap);
	}
};

struct BlueStar600Widget : ModuleWidget {
	BlueStar600Widget(BlueStar600* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/BlueStar600.svg")));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Oscillator 1 row
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(45.f, 40.f), module, BlueStar600::OSC1_RANGE_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(120.f, 40.f), module, BlueStar600::OSC1_WAVE_A_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(195.f, 40.f), module, BlueStar600::OSC1_WAVE_B_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(270.f, 40.f), module, BlueStar600::OSC1_PW_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(345.f, 40.f), module, BlueStar600::OSC1_SUB_PARAM));
		addParam(createParamCentered<CKSS>(Vec(420.f, 40.f), module, BlueStar600::OSC1_SYNC_PARAM));

		// Oscillator 2 row
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(45.f, 75.f), module, BlueStar600::OSC2_RANGE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(120.f, 75.f), module, BlueStar600::OSC2_WAVE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(195.f, 75.f), module, BlueStar600::OSC2_FINE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(270.f, 75.f), module, BlueStar600::OSC2_MOD_DEPTH_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(345.f, 75.f), module, BlueStar600::OSC2_MOD_SOURCE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(420.f, 75.f), module, BlueStar600::OSC2_TRACKING_PARAM));

		// Mixer row
		addParam(createParamCentered<RoundBlackKnob>(Vec(45.f, 110.f), module, BlueStar600::OSC1_LEVEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(120.f, 110.f), module, BlueStar600::OSC2_LEVEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(195.f, 110.f), module, BlueStar600::RING_LEVEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(270.f, 110.f), module, BlueStar600::NOISE_LEVEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(345.f, 110.f), module, BlueStar600::FEEDBACK_LEVEL_PARAM));

		// Filter row
		addParam(createParamCentered<RoundBlackKnob>(Vec(45.f, 145.f), module, BlueStar600::FILTER_CUTOFF_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(120.f, 145.f), module, BlueStar600::FILTER_RES_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(195.f, 145.f), module, BlueStar600::FILTER_TRACKING_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(270.f, 145.f), module, BlueStar600::FILTER_ENV1_AMOUNT_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(345.f, 145.f), module, BlueStar600::FILTER_MOD2_DEPTH_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(420.f, 145.f), module, BlueStar600::FILTER_MOD2_SOURCE_PARAM));

		// Envelope 1 row
		addParam(createParamCentered<RoundBlackKnob>(Vec(45.f, 180.f), module, BlueStar600::ENV1_A_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(120.f, 180.f), module, BlueStar600::ENV1_D_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(195.f, 180.f), module, BlueStar600::ENV1_S_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(270.f, 180.f), module, BlueStar600::ENV1_R_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(345.f, 180.f), module, BlueStar600::ENV1_MODE_PARAM));

		// Envelope 2 row
		addParam(createParamCentered<RoundBlackKnob>(Vec(45.f, 215.f), module, BlueStar600::ENV2_A_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(120.f, 215.f), module, BlueStar600::ENV2_D_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(195.f, 215.f), module, BlueStar600::ENV2_S_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(270.f, 215.f), module, BlueStar600::ENV2_R_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(345.f, 215.f), module, BlueStar600::ENV2_INVERT_LFO_PARAM));
		addParam(createParamCentered<CKSS>(Vec(420.f, 215.f), module, BlueStar600::ENV2_TRIGGER_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(495.f, 215.f), module, BlueStar600::ENV2_DRONE_MASTER_PARAM));

		// XMod and LFO row
		addParam(createParamCentered<CKSSThree>(Vec(45.f, 250.f), module, BlueStar600::XMOD_DEST_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(120.f, 250.f), module, BlueStar600::LFO_RATE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(195.f, 250.f), module, BlueStar600::LFO_SYNC_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(270.f, 250.f), module, BlueStar600::LFO_WAVE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(345.f, 250.f), module, BlueStar600::LFO1_DEPTH_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(420.f, 250.f), module, BlueStar600::LFO1_DEST_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(495.f, 250.f), module, BlueStar600::LFO2_DEPTH_PARAM));

		// LFO destination 2, amplifier and tuning row
		addParam(createParamCentered<CKSSThree>(Vec(45.f, 285.f), module, BlueStar600::LFO2_DEST_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(120.f, 285.f), module, BlueStar600::AMP_OVERDRIVE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(195.f, 285.f), module, BlueStar600::AMP_VOLUME_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(270.f, 285.f), module, BlueStar600::MASTER_TUNE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(345.f, 285.f), module, BlueStar600::BEND_RANGE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(420.f, 285.f), module, BlueStar600::GLIDE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(495.f, 285.f), module, BlueStar600::DYNAMICS_PARAM));

		// Env1>PW1 and modulation input jacks row
		addParam(createParamCentered<RoundBlackKnob>(Vec(45.f, 320.f), module, BlueStar600::ENV1_PW1_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(120.f, 320.f), module, BlueStar600::IN_VOCT));
		addInput(createInputCentered<PJ301MPort>(Vec(195.f, 320.f), module, BlueStar600::IN_GATE));
		addInput(createInputCentered<PJ301MPort>(Vec(270.f, 320.f), module, BlueStar600::IN_FILTER_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(345.f, 320.f), module, BlueStar600::IN_AMP_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(420.f, 320.f), module, BlueStar600::IN_PW_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(495.f, 320.f), module, BlueStar600::IN_RES_CV));

		// External in and outputs row
		addInput(createInputCentered<PJ301MPort>(Vec(45.f, 355.f), module, BlueStar600::IN_EXT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(120.f, 355.f), module, BlueStar600::OUT_MAIN));
		addOutput(createOutputCentered<PJ301MPort>(Vec(195.f, 355.f), module, BlueStar600::OUT_OSC));
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = dynamic_cast<BlueStar600*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createSubmenuItem("MIDI input device", m->midiInput.getDeviceName(m->midiInput.deviceId), [=](Menu* sub) {
			appendMidiMenu(sub, &m->midiInput);
		}));
	}
};

Model* modelBlueStar600 = createModel<BlueStar600, BlueStar600Widget>("BlueStar600");
