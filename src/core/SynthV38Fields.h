#pragma once
// v38 synth layer fields (Surge-inspired voice: OSC B/C, mixer, FILTER 2, waveshaper,
// envelope shapes). One table drives the parameter registry (L1_<key>), the JSON of
// presets / programs (same key) and the param value reader. Keep it in step with
// webui/src/params/synthV38.ts.
#include "StageTypes.h"
#include <algorithm>
#include <vector>

namespace SonusDSP {

struct SynthV38Field {
    const char* key;
    float SynthLayerConfig::* f;   // float field, or null
    int SynthLayerConfig::* i;     // int field, or null
    float min, max;
};

inline const std::vector<SynthV38Field>& synthV38Fields() {
    using C = SynthLayerConfig;
    static const std::vector<SynthV38Field> table = {
        {"oscALevel", &C::oscALevel, nullptr, 0.f, 1.f},
        {"oscBModel", nullptr, &C::oscBModel, 0.f, float(SYNTH_OSC_MODEL_COUNT - 1)},
        {"oscBOct", nullptr, &C::oscBOct, -3.f, 3.f},
        {"oscBSemi", nullptr, &C::oscBSemi, -12.f, 12.f},
        {"oscBFine", &C::oscBFine, nullptr, -100.f, 100.f},
        {"oscBLevel", &C::oscBLevel, nullptr, 0.f, 1.f},
        {"oscBP1", &C::oscBP1, nullptr, 0.f, 1.f},
        {"oscBP2", &C::oscBP2, nullptr, 0.f, 1.f},
        {"oscBP3", &C::oscBP3, nullptr, 0.f, 1.f},
        {"oscBTable", nullptr, &C::oscBTable, 0.f, 191.f},
        {"oscBSync", nullptr, &C::oscBSync, 0.f, 1.f},
        {"oscCModel", nullptr, &C::oscCModel, 0.f, float(SYNTH_OSC_MODEL_COUNT - 1)},
        {"oscCOct", nullptr, &C::oscCOct, -3.f, 3.f},
        {"oscCSemi", nullptr, &C::oscCSemi, -12.f, 12.f},
        {"oscCFine", &C::oscCFine, nullptr, -100.f, 100.f},
        {"oscCLevel", &C::oscCLevel, nullptr, 0.f, 1.f},
        {"oscCP1", &C::oscCP1, nullptr, 0.f, 1.f},
        {"oscCP2", &C::oscCP2, nullptr, 0.f, 1.f},
        {"oscCP3", &C::oscCP3, nullptr, 0.f, 1.f},
        {"oscCTable", nullptr, &C::oscCTable, 0.f, 191.f},
        {"oscCSync", nullptr, &C::oscCSync, 0.f, 1.f},
        {"ringAB", &C::ringAB, nullptr, 0.f, 1.f},
        {"fmCB", &C::fmCB, nullptr, 0.f, 1.f},
        {"filter2On", nullptr, &C::filter2On, 0.f, 1.f},
        {"filter2Type", nullptr, &C::filter2Type, 0.f, float(SYNTH_FILTER_TYPE_COUNT - 1)},
        {"filterRouting", nullptr, &C::filterRouting, 0.f, 1.f},
        {"cutoff2Hz", &C::cutoff2Hz, nullptr, 40.f, 20000.f},
        {"resonance2Q", &C::resonance2Q, nullptr, .5f, 12.f},
        {"filter2EnvAmt", &C::filter2EnvAmt, nullptr, -1.f, 1.f},
        {"filter2KeyTrack", &C::filter2KeyTrack, nullptr, 0.f, 1.f},
        {"shaperType", nullptr, &C::shaperType, 0.f, float(SYNTH_SHAPER_COUNT - 1)},
        {"shaperDrive", &C::shaperDrive, nullptr, 0.f, 1.f},
        {"uniPower", &C::uniPower, nullptr, -5.f, 5.f},
        {"uniBlend", &C::uniBlend, nullptr, 0.f, 1.f},
        {"uniStack", nullptr, &C::uniStack, 0.f, float(SYNTH_UNISON_STACK_COUNT - 1)},
        {"uniFrameSpread", &C::uniFrameSpread, nullptr, 0.f, 1.f},
        {"wtSpecType", nullptr, &C::wtSpecType, 0.f, float(SYNTH_WT_SPECTRAL_COUNT - 1)},
        {"wtSpecAmt", &C::wtSpecAmt, nullptr, 0.f, 1.f},
        {"wtDistType", nullptr, &C::wtDistType, 0.f, float(SYNTH_WT_DISTORT_COUNT - 1)},
        {"wtDistAmt", &C::wtDistAmt, nullptr, 0.f, 1.f},
        {"wtDistPhase", &C::wtDistPhase, nullptr, 0.f, 1.f},
        {"ampEnvMode", nullptr, &C::ampEnvMode, 0.f, 1.f},
        {"ampAtkShape", nullptr, &C::ampAtkShape, 0.f, 2.f},
        {"ampDecShape", nullptr, &C::ampDecShape, 0.f, 2.f},
        {"ampRelShape", nullptr, &C::ampRelShape, 0.f, 2.f},
        {"filtEnvMode", nullptr, &C::filtEnvMode, 0.f, 1.f},
        {"filtAtkShape", nullptr, &C::filtAtkShape, 0.f, 2.f},
        {"filtDecShape", nullptr, &C::filtDecShape, 0.f, 2.f},
        {"filtRelShape", nullptr, &C::filtRelShape, 0.f, 2.f},
    };
    return table;
}

inline void synthV38Set(SynthLayerConfig& c, const SynthV38Field& d, float v) {
    v = v < d.min ? d.min : v > d.max ? d.max : v;
    if (d.f) c.*(d.f) = v;
    else c.*(d.i) = int(v < 0.f ? v - .5f : v + .5f);
}
inline float synthV38Get(const SynthLayerConfig& c, const SynthV38Field& d) {
    return d.f ? c.*(d.f) : float(c.*(d.i));
}

// Patches saved before v38 may use the removed engines. They load on the four kept
// engines with the closest voice: FM 2-OP / FM4 -> SUSTRACTIVA with an FM oscillator,
// LA HYBRID -> WAVETABLE + CLASSIC oscillator with ring, LA32 -> SUSTRACTIVA (saw/pulse
// DCO with the 24 dB ladder). Idempotent: types 0/2/5/6 are untouched.
inline void synthMigrateLegacyEngine(SynthLayerConfig& c) {
    switch (c.synthesisType) {
        case 1: {   // FM 2-OP: sine carrier, sine modulator at fmRatio, index fmIndex
            c.synthesisType = 0;
            c.oscALevel = 0.f;
            c.oscBModel = 4; c.oscBLevel = .85f; c.oscBOct = 0; c.oscBSemi = 0; c.oscBFine = 0.f;
            c.oscBP1 = std::clamp((c.fmRatio - .25f) / 11.75f, 0.f, 1.f);
            c.oscBP2 = std::clamp(c.fmIndex / 8.f, 0.f, 1.f);
            c.oscBP3 = 0.f;
            break;
        }
        case 3: {   // FM4: the strongest modulator pair becomes the FM oscillator
            c.synthesisType = 0;
            c.oscALevel = 0.f;
            float ratio = c.opRatio[1], depth = c.opLevel[1];
            for (int k = 1; k < 4; ++k) if (c.opLevel[size_t(k)] > depth) { depth = c.opLevel[size_t(k)]; ratio = c.opRatio[size_t(k)]; }
            c.oscBModel = 4; c.oscBLevel = .85f;
            c.oscBP1 = std::clamp((ratio - .25f) / 11.75f, 0.f, 1.f);
            c.oscBP2 = std::clamp(depth * .8f, 0.f, 1.f);
            c.oscBP3 = std::clamp(c.fm4Feedback, 0.f, 1.f);
            // Operator 1 contour shapes the amplitude when it was the main carrier.
            c.attackSec = std::max(c.attackSec, c.opAttack[0]);
            break;
        }
        case 4: {   // LA HYBRID: wavetable partial + DCO partial (+ ring)
            c.synthesisType = 2;
            const float mix = std::clamp(c.laMix, 0.f, 1.f);
            c.oscALevel = std::clamp(1.f - mix * .6f, .2f, 1.f);
            c.oscBModel = 1; c.oscBLevel = std::clamp(mix, 0.f, 1.f);
            c.oscBP1 = c.pulseLevel > c.sawLevel ? 0.f : .5f;
            c.oscBP2 = std::clamp(c.pulseWidth, .05f, .95f);
            c.ringAB = std::clamp(c.laRing, 0.f, 1.f);
            break;
        }
        case 7: {   // LA32 partials: saw or pulse DCO, optional second partial, 24 dB ladder
            c.synthesisType = 0;
            c.waveType = c.pulseLevel > c.sawLevel ? 1 : 0;
            c.oscALevel = 1.f;
            if (c.osc2Level > .0001f) {
                c.oscBModel = 1; c.oscBLevel = std::clamp(c.osc2Level, 0.f, 1.f);
                c.oscBSemi = std::clamp(c.osc2Semitones, -12, 12); c.oscBFine = c.osc2Detune;
                c.oscBP1 = c.osc2Wave == 1 ? 0.f : .5f;
                c.osc2Level = 0.f;
                c.ringAB = std::clamp(c.laRing, 0.f, 1.f);
            }
            c.filterType = 4;
            break;
        }
        default: break;
    }
}

} // namespace SonusDSP
