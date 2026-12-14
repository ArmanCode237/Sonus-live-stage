#pragma once
// v38 synth voice DSP: filter models, waveshaper and digital envelope curves.
// Designed after the study of Surge XT (improveRef/surge, GPL-3, see
// docs/ANALISIS-SURGE.md); written from scratch for this engine (no Surge code copied).
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace SonusDSP {
namespace v38 {

constexpr float kPi = 3.14159265358979f;

inline float tanhA(float x) {          // rational tanh, |err| < 2e-3 on +-3
    x = std::clamp(x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

// ------------------------------------------------------------------ filters
// One filter slot per voice. 0-5 behave exactly like the historical filter
// (TPT SVF / 4-pole TPT ladder); 6-14 are the v38 additions.
constexpr int COMB_SIZE = 4096;

struct FilterCoefs {
    float a1 = 1.f, a2 = 0.f, a3 = 0.f, k = 1.f;       // SVF (cutoff, damping k)
    float b1 = 1.f, b2 = 0.f, b3 = 0.f, kb = 1.41421f;  // second SVF stage (24 dB, Butterworth)
    float G = .5f;                                      // ladder one-pole gain
    float ladderK = 0.f, ladderDrive = 1.f, ladderComp = 1.f;
    float combDelay = 100.f, combFb = 0.f;
    std::array<float,3> vA1{}, vA2{}, vA3{}, vGain{};   // VOWEL: three band-passes
    float vk = .2f;
};

struct FilterState {
    float ic1 = 0.f, ic2 = 0.f, ic3 = 0.f, ic4 = 0.f, fbY = 0.f;
    std::array<float,4> lad{};
    std::array<float,6> vow{};
    std::vector<float> comb;            // allocated once in init() (never on the audio thread)
    int combW = 0;
    float combLp = 0.f;
    void reset() {
        ic1 = ic2 = ic3 = ic4 = fbY = 0.f;
        lad.fill(0.f); vow.fill(0.f);
        std::fill(comb.begin(), comb.end(), 0.f);
        combW = 0; combLp = 0.f;
    }
};

inline void svfCoefs(float g, float k, float& a1, float& a2, float& a3) {
    a1 = 1.f / (1.f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

// Formant table (Hz) for A E I O U, male voice, first three formants.
inline const float* vowelFormants(int v) {
    static const float t[5][3] = {{800.f, 1150.f, 2900.f}, {400.f, 1600.f, 2700.f}, {350.f, 1700.f, 2700.f},
                                  {450.f, 800.f, 2830.f}, {325.f, 700.f, 2530.f}};
    return t[std::clamp(v, 0, 4)];
}

inline void filterCoefs(FilterCoefs& c, int type, float cutoff, float resQ, float sr) {
    const float q = std::clamp(resQ, .5f, 12.f);
    const float resAmount = std::clamp((q - .5f) / 9.5f, 0.f, 1.05f);
    const float g = std::tan(kPi * std::clamp(cutoff, 20.f, sr * .45f) / sr);
    c.k = 1.f / q;
    svfCoefs(g, c.k, c.a1, c.a2, c.a3);
    c.G = g / (1.f + g);
    switch (type) {
        case 4: c.ladderK = 4.f * resAmount; c.ladderDrive = 1.6f; c.ladderComp = 1.f + c.ladderK * .5f; break;
        case 5: c.ladderK = 3.8f * std::min(1.f, resAmount); c.ladderDrive = .8f; c.ladderComp = 1.f + c.ladderK * .65f; break;
        case 11: c.ladderK = 3.4f * std::min(1.f, resAmount); c.ladderDrive = 1.8f; c.ladderComp = 1.f + c.ladderK * .6f; break;
        case 6: case 7: case 8:
            c.kb = 1.41421f;
            svfCoefs(g, c.kb, c.b1, c.b2, c.b3);
            break;
        case 9: case 10:   // K35: Butterworth core, resonance through a saturating loop
            svfCoefs(g, 1.41421f, c.a1, c.a2, c.a3);
            c.ladderK = 1.9f * std::min(1.f, resAmount);
            break;
        case 12: case 13:
            c.combDelay = std::clamp(sr / std::max(cutoff, 20.f), 2.f, float(COMB_SIZE - 4));
            c.combFb = (type == 12 ? 1.f : -1.f) * std::min(.97f, .35f + .62f * std::min(1.f, resAmount));
            break;
        case 14: {
            // Cutoff 40 Hz..20 kHz sweeps the vowels A-E-I-O-U; resonance narrows the bands.
            const float pos = std::clamp(std::log2(std::max(cutoff, 40.f) / 40.f) / 8.966f, 0.f, 1.f) * 4.f;
            const int va = std::min(int(pos), 3);
            const float w = pos - float(va);
            const float* fa = vowelFormants(va);
            const float* fb = vowelFormants(va + 1);
            c.vk = std::clamp(.5f / (1.f + q), .03f, .4f);
            static const float gains[3] = {1.f, .7f, .45f};
            for (size_t i = 0; i < 3; ++i) {
                const float f = fa[i] + (fb[i] - fa[i]) * w;
                const float gv = std::tan(kPi * std::min(f, sr * .45f) / sr);
                svfCoefs(gv, c.vk, c.vA1[i], c.vA2[i], c.vA3[i]);
                c.vGain[i] = gains[i];
            }
            break;
        }
        default: break;
    }
}

// One TPT SVF step: returns lp, writes bp.
inline float svfStep(float in, float a1, float a2, float a3, float& ic1, float& ic2, float& bp) {
    const float v3 = in - ic2;
    bp = a1 * ic1 + a2 * v3;
    const float lp = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.f * bp - ic1;
    ic2 = 2.f * lp - ic2;
    return lp;
}

inline float ladderStep(FilterState& s, const FilterCoefs& c, float input, bool diode) {
    const float G = c.G, b = 1.f - G;
    auto& st = s.lad;
    const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
    const float sigma = b * (G3 * st[0] + G2 * st[1] + G * st[2] + st[3]);
    const float y4 = (G4 * input + sigma) / (1.f + c.ladderK * G4);
    float x = tanhA((input - c.ladderK * y4) * c.ladderDrive) / c.ladderDrive;
    float y3 = 0.f;
    for (size_t i = 0; i < 4; ++i) {
        const float vv = (x - st[i]) * G;
        float y = vv + st[i];
        st[i] = y + vv;
        if (diode) y = tanhA(y * 1.2f) / 1.2f;   // stage saturation: rubbery, 303-like
        if (i == 2) y3 = y;
        x = y;
    }
    return diode ? (y3 * .55f + x * .45f) * c.ladderComp : x * c.ladderComp;
}

inline float filterProcess(FilterState& s, const FilterCoefs& c, int type, float in) {
    float bp = 0.f;
    switch (type) {
        case 0: return svfStep(in, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp);
        case 1: { const float lp = svfStep(in, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp); return in - c.k * bp - lp; }
        case 2: svfStep(in, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp); return bp;
        case 3: svfStep(in, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp); return in - c.k * bp;
        case 4: case 5: return ladderStep(s, c, in, false);
        case 11: return ladderStep(s, c, in, true);
        case 6: {
            const float l1 = svfStep(in, c.b1, c.b2, c.b3, s.ic3, s.ic4, bp);
            return svfStep(l1, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp);
        }
        case 7: {
            float bp1 = 0.f;
            const float l1 = svfStep(in, c.b1, c.b2, c.b3, s.ic3, s.ic4, bp1);
            const float h1 = in - c.kb * bp1 - l1;
            const float l2 = svfStep(h1, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp);
            return h1 - c.k * bp - l2;
        }
        case 8: {
            float bp1 = 0.f;
            svfStep(in, c.b1, c.b2, c.b3, s.ic3, s.ic4, bp1);
            svfStep(bp1 * c.kb, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp);
            return bp * std::sqrt(c.k) * 1.6f;
        }
        case 9: case 10: {
            const float x = tanhA(in - c.ladderK * tanhA(s.fbY * 1.3f));
            const float lp = svfStep(x, c.a1, c.a2, c.a3, s.ic1, s.ic2, bp);
            if (type == 9) { s.fbY = bp; return lp * (1.f + c.ladderK * .35f); }
            const float hp = x - 1.41421f * bp - lp;
            s.fbY = bp;
            return hp * (1.f + c.ladderK * .35f);
        }
        case 12: case 13: {
            if (s.comb.empty()) return in;
            const float d = c.combDelay;
            float rp = float(s.combW) - d;
            while (rp < 0.f) rp += float(COMB_SIZE);
            const int i0 = int(rp) & (COMB_SIZE - 1), i1 = (i0 + 1) & (COMB_SIZE - 1);
            const float fr = rp - std::floor(rp);
            const float delayed = s.comb[size_t(i0)] + (s.comb[size_t(i1)] - s.comb[size_t(i0)]) * fr;
            s.combLp += .55f * (delayed - s.combLp);           // loop damping
            const float y = in + c.combFb * s.combLp;
            s.comb[size_t(s.combW)] = tanhA(y);
            s.combW = (s.combW + 1) & (COMB_SIZE - 1);
            return y * .55f;
        }
        case 14: {
            float out = 0.f;
            for (size_t i = 0; i < 3; ++i) {
                float b = 0.f;
                svfStep(in, c.vA1[i], c.vA2[i], c.vA3[i], s.vow[i * 2], s.vow[i * 2 + 1], b);
                out += b * c.vGain[i];
            }
            return out * (1.f + 4.f * c.vk);
        }
        default: return in;
    }
}

// ------------------------------------------------------------------ waveshaper
// 0 OFF, 1 SOFT, 2 HARD, 3 ASYM, 4 SINE, 5 FOLD, 6 DIGITAL, 7 FUZZ, 8 RECT
inline float shaperRaw(int type, float x, float drive) {
    switch (type) {
        case 1: return tanhA(x);
        case 2: return std::clamp(x, -1.f, 1.f);
        case 3: return x >= 0.f ? tanhA(x) : .65f * tanhA(1.7f * x);
        case 4: return std::sin(std::clamp(x, -8.f, 8.f) * kPi * .5f);
        case 5: { float t = (x + 1.f) * .25f; t -= std::floor(t); return 1.f - 4.f * std::abs(t - .5f); }
        case 6: { const float levels = std::exp2(10.f - 8.f * drive); return std::round(std::clamp(x, -1.f, 1.f) * levels) / levels; }
        case 7: { const float a = std::abs(x); return (x < 0.f ? -1.f : 1.f) * (1.f - std::exp(-2.5f * a)) * (a > .8f ? 1.f : .9f + .125f * a); }
        case 8: return 2.f * std::abs(tanhA(x)) - .64f;
        default: return x;
    }
}
inline float shaperGain(float drive) { return 1.f + 11.f * drive * drive; }
inline float shaperNorm(int type, float gain, float drive) {
    if (type == 1 || type == 2 || type == 3 || type == 7) {
        const float peak = std::abs(shaperRaw(type, gain, drive));
        return peak > 1e-4f ? 1.f / std::max(peak, .3f) : 1.f;
    }
    return 1.f;
}

// ------------------------------------------------------------------ digital envelope
// Surge-style digital ADSR: linear time per stage, the level follows a shape.
// shape 0 = rápida (convexa), 1 = lineal, 2 = lenta (cóncava).
inline float envShape(float t, int shape) {
    t = std::clamp(t, 0.f, 1.f);
    if (shape == 0) { const float u = 1.f - t; return 1.f - u * u * u; }
    if (shape == 2) return t * t * t;
    return t;
}

struct DigitalEnv {
    int seenStage = -1;
    float t = 0.f, from = 0.f;
};

// Advances one sample. stage: 1 attack, 2 decay, 3 sustain, 4 release (0 idle).
// Returns false when the release has finished.
inline bool digitalEnvStep(DigitalEnv& d, int& stage, float& env, float atkInc, float decInc, float relInc,
                           float sus, int atkShape, int decShape, int relShape, bool hasSustainStage) {
    if (stage != d.seenStage) { d.seenStage = stage; d.t = 0.f; d.from = env; }
    switch (stage) {
        case 1:
            d.t += atkInc;
            env = d.from + (1.f - d.from) * envShape(d.t, atkShape);
            if (d.t >= 1.f) { env = 1.f; stage = 2; }
            break;
        case 2:
            d.t += decInc;
            env = sus + (d.from - sus) * (1.f - envShape(d.t, decShape));
            if (d.t >= 1.f) { env = sus; if (hasSustainStage) stage = 3; else d.t = 1.f; }
            break;
        case 3: env = sus; break;
        case 4:
            d.t += relInc;
            env = d.from * (1.f - envShape(d.t, relShape));
            if (d.t >= 1.f) { env = 0.f; return false; }
            break;
        default: break;
    }
    return true;
}

} // namespace v38
} // namespace SonusDSP
