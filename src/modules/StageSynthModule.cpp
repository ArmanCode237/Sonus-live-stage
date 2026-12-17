#include "StageSynthModule.h"
#include <complex>
#include "../dsp/FastMath.h"
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace SonusDSP {

namespace {
inline uint32_t lcgNext(uint32_t s) { return s * 1664525u + 1013904223u; }
inline float lcgFloat(uint32_t& s) {
    s = lcgNext(s);
    return ((s >> 8) & 0xFFFFFF) / 8388608.0f - 1.0f;
}
}

inline float SingleSynthLayer::polyBLEP(double t, double dt) {
    if (dt <= 0.0 || dt >= 0.5) return 0.0f;
    if (t < dt) {
        t /= dt;
        return static_cast<float>(t + t - t * t - 1.0);
    } else if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return static_cast<float>(t + t + t * t + 1.0);
    }
    return 0.0f;
}

inline float SingleSynthLayer::naiveSaw(double phase) {
    return static_cast<float>(2.0 * phase - 1.0);
}

inline float SingleSynthLayer::naiveSquare(double phase) {
    return (phase < 0.5) ? 0.75f : -0.75f;
}

float SingleSynthLayer::readWavetable(int idx, double phase, double step, float position) const {
    if (!wtBank_ || wtBank_->empty()) return 0.f;
    const auto& wt = (*wtBank_)[std::clamp(idx,0,int(wtBank_->size())-1)];
    if (!wt.mips || wt.mips->empty()) return 0.f;
    const double p = (phase - std::floor(phase)) * SYNTH_WAVETABLE_SIZE;
    const int index = int(p) & (SYNTH_WAVETABLE_SIZE-1);
    const int next = (index+1)&(SYNTH_WAVETABLE_SIZE-1);
    const float fraction = float(p - std::floor(p));
    // Prevent harmonics above Nyquist at high pitches, smoothly crossfade mips.
    // v37: +1 level, so neither crossfaded mip carries harmonics above the limit (the lower
    // level used to hold up to twice as many and folded back). With the 2x oscillators the
    // limit is ~43 kHz, so the audible band keeps every harmonic up to ~21 kHz.
    constexpr float topHarmonic = float(SYNTH_WAVETABLE_SIZE / 2);
    const float maxHarmonics = 0.45f / std::max(0.00001f,float(step));
    const float lod = std::clamp(std::log2(topHarmonic/std::max(1.f,maxHarmonics)) + 1.f,0.f,float(SYNTH_WT_MIPS-1));
    const int a=int(lod), b=std::min(SYNTH_WT_MIPS-1,a+1);
    const float amount=lod-a;
    const auto& frames = *wt.mips;
    auto readFrame=[&](const WavetableMips& m){
        const auto linear=[&](int mip){return m[mip][index]*(1.f-fraction)+m[mip][next]*fraction;};
        return linear(a)*(1.f-amount)+linear(b)*amount;
    };
    if (frames.size() == 1) return readFrame(frames[0]);
    // Multi-frame table (v37): position 0..1 scans the frames, adjacent frames crossfaded.
    const float f = std::clamp(position, 0.f, 1.f) * float(frames.size() - 1);
    const int fa = std::min(int(f), int(frames.size()) - 1), fb = std::min(fa + 1, int(frames.size()) - 1);
    const float w = f - float(fa);
    const float va = readFrame(frames[size_t(fa)]);
    return w > 1e-4f ? va + (readFrame(frames[size_t(fb)]) - va) * w : va;
}

// v39: one band-limited cycle of a table at `position` (frames of a multi-frame table, or
// this table towards the next one for a single-frame table), mixed from the mip levels for
// lastHarm harmonics: what readWavetable gives at that step, prepared once.
void SingleSynthLayer::mixWtCycle(const std::vector<Wavetable>& bank, int index, float position, int lastHarm, float* out) {
    index = std::clamp(index, 0, int(bank.size()) - 1);
    const auto& wt = bank[size_t(index)];
    const float pos = std::clamp(position, 0.f, 1.f);
    if (!wt.mips || wt.mips->empty()) { std::fill(out, out + SYNTH_WAVETABLE_SIZE + 1, 0.f); return; }
    const auto& frames = *wt.mips;
    constexpr float topHarmonic = float(SYNTH_WAVETABLE_SIZE / 2);
    const float lod = std::clamp(std::log2(topHarmonic / std::max(1.f, float(lastHarm))) + 1.f, 0.f, float(SYNTH_WT_MIPS - 1));
    const int la = int(lod), lb = std::min(SYNTH_WT_MIPS - 1, la + 1);
    const float am = lod - float(la);
    const float* src[4] = {};
    float wgt[4] = {};
    int count = 0;
    auto add = [&](const WavetableMips& m, float w) {
        if (w <= 0.f) return;
        src[count] = m[size_t(la)].data(); wgt[count++] = w * (1.f - am);
        if (am > 0.f) { src[count] = m[size_t(lb)].data(); wgt[count++] = w * am; }
    };
    if (frames.size() > 1) {
        const float f = pos * float(frames.size() - 1);
        const int fa = std::min(int(f), int(frames.size()) - 1), fb = std::min(fa + 1, int(frames.size()) - 1);
        const float w = f - float(fa);
        if (w > 1e-4f) { add(frames[size_t(fa)], 1.f - w); add(frames[size_t(fb)], w); }
        else add(frames[size_t(fa)], 1.f);
    } else {
        const auto& nx = bank[size_t((index + 1) % int(bank.size()))];
        add(frames[0], 1.f - pos);
        if (pos > 0.f && nx.mips && !nx.mips->empty()) add((*nx.mips)[0], pos);
    }
    if (count == 0) { std::fill(out, out + SYNTH_WAVETABLE_SIZE + 1, 0.f); return; }
    const float* s0 = src[0]; const float w0 = wgt[0];
    for (int n = 0; n < SYNTH_WAVETABLE_SIZE; ++n) out[n] = s0[n] * w0;
    for (int c = 1; c < count; ++c) {
        const float* sc = src[c]; const float wc = wgt[c];
        for (int n = 0; n < SYNTH_WAVETABLE_SIZE; ++n) out[n] += sc[n] * wc;
    }
    out[SYNTH_WAVETABLE_SIZE] = out[0];
}

// v39 FRAMES spread: one cycle per unison copy (each at its own frame), in the pool the
// module allocates while the layer needs it (maintainEngines). All copies are rebuilt
// together and share the voice's crossfade state.
bool SingleSynthLayer::wtCopyBuild(SynthPolyVoice& v, int voice, const std::vector<Wavetable>& bank, int index,
                                   float position, int lastHarm, int copies, const float* frameOff, float spread) {
    if (bank.empty() || !wtCopyPool) return false;
    const int idx = std::clamp(index, 0, int(bank.size()) - 1);
    if (!bank[size_t(idx)].mips) return false;
    const int target = v.wtsValid ? 1 - v.wtsCur : v.wtsCur;
    for (int k = 0; k < copies; ++k) {
        float* out = wtCopyBuffer(voice, k, target);
        mixWtCycle(bank, idx, position + frameOff[k], lastHarm, out);
        if (!v.wtsValid) std::copy(out, out + SYNTH_WAVETABLE_SIZE + 1, wtCopyBuffer(voice, k, 1 - target));
    }
    if (!v.wtsValid) { v.wtsT = 1.f; v.wtsValid = true; }
    else { v.wtsCur = target; v.wtsT = 0.f; }
    v.wtsAmt = 0.f; v.wtsPos = std::clamp(position, 0.f, 1.f); v.wtsHarm = lastHarm; v.wtsType = 0;
    v.wtsSrc = bank[size_t(idx)].mips.get();
    v.wtsN = copies; v.wtsFs = spread; v.wtsMode = 1;
    return true;
}

// v39 per-voice cycle of the WAVETABLE engine (Vital's method): the voice reads one
// prepared, band-limited cycle; every unison copy only interpolates it.
//  - type 0: the frames at `position` (or this table towards the next one for a
//    single-frame table) mixed from the mip levels for lastHarm (no FFT, ~1 us);
//  - type > 0: the spectral morph, rebuilt from the frame spectra (inverse FFT).
// The first build of a note fills both cycles; later builds go to the other cycle and the
// render crossfades to it in 5 ms.
bool SingleSynthLayer::wtSpecBuild(SynthPolyVoice& v, int voice, const std::vector<Wavetable>& bank, int index,
                                   float position, int type, float amount, int lastHarm) {
    if (bank.empty() || wtsPool_.empty()) return false;
    index = std::clamp(index, 0, int(bank.size()) - 1);
    const auto& wt = bank[size_t(index)];
    const float pos = std::clamp(position, 0.f, 1.f);
    if (type == 0) {
        if (!wt.mips || wt.mips->empty()) return false;
        const int target = v.wtsValid ? 1 - v.wtsCur : v.wtsCur;
        float* out = wtsBuffer(voice, target);
        mixWtCycle(bank, index, pos, lastHarm, out);
        if (!v.wtsValid) {
            std::copy(out, out + SYNTH_WAVETABLE_SIZE + 1, wtsBuffer(voice, 1 - target));
            v.wtsT = 1.f;
            v.wtsValid = true;
        } else {
            v.wtsCur = target;
            v.wtsT = 0.f;
        }
        v.wtsAmt = amount; v.wtsPos = pos; v.wtsHarm = lastHarm; v.wtsType = 0;
        v.wtsSrc = wt.mips.get(); v.wtsMode = 0;
        return true;
    }
    if (!wt.spectra || wt.spectra->empty()) return false;
    const auto& fr = *wt.spectra;
    const wtspec::Spectrum* a = &fr[0];
    const wtspec::Spectrum* b = nullptr;
    float w = 0.f;
    if (fr.size() > 1) {
        const float f = pos * float(fr.size() - 1);
        const int fa = std::min(int(f), int(fr.size()) - 1), fb = std::min(fa + 1, int(fr.size()) - 1);
        a = &fr[size_t(fa)]; b = &fr[size_t(fb)]; w = f - float(fa);
    } else {
        const auto& nx = bank[size_t((index + 1) % int(bank.size()))];
        if (nx.spectra && !nx.spectra->empty()) { b = &(*nx.spectra)[0]; w = pos; }
    }
    wtspec::blend(*a, b, w, wtsBlend_);
    const int target = v.wtsValid ? 1 - v.wtsCur : v.wtsCur;
    float* out = wtsBuffer(voice, target);
    wtspec::build(type, amount, wtsBlend_, fr.size() > 1 ? &fr : nullptr, pos, lastHarm, wtsWork_, out);
    if (!v.wtsValid) {
        std::copy(out, out + SYNTH_WAVETABLE_SIZE + 1, wtsBuffer(voice, 1 - target));
        v.wtsT = 1.f;
        v.wtsValid = true;
    } else {
        v.wtsCur = target;
        v.wtsT = 0.f;
    }
    v.wtsAmt = amount; v.wtsPos = pos; v.wtsHarm = lastHarm; v.wtsType = type;
    v.wtsSrc = wt.spectra.get(); v.wtsMode = 0;
    return true;
}

// v39 unison layout (after Vital's SynthOscillator: setPhaseIncMults / setAmplitude).
// Copy k of n sits at t = 2k/(n-1) - 1 (-1..1). Its detune is sign(t) * curve(|t|) * DETUNE
// cents, where curve is Vital's powerScale with DETUNE POWER. Copies pair up from the centre
// (pair 0 = the centre copy, or the two innermost ones); STACK multiplies each pair's pitch
// and BLEND sets the level of every pair but the first. Copies are panned over
// +/-0.8 x SPREAD (the old per-voice unison range). Level: 1/sqrt(sum g^2) once the copies
// drift apart, 1/sum g while they are still in phase (DETUNE < 3 cents, no stack), as the
// v37 per-voice unison did.
const SingleSynthLayer::UniLayout& SingleSynthLayer::uniLayout(int n, const SynthLayerConfig& c) {
    n = std::clamp(n, 1, SYNTH_MAX_UNISON_COPIES);
    UniLayout& L = uniLayouts_[size_t(n)];
    if (uniLayoutValid_[size_t(n)]) return L;
    uniLayoutValid_[size_t(n)] = true;
    static constexpr double kFifth = 1.49830707688, kMaj3 = 1.25992104989, kMin3 = 1.189207115;
    static constexpr double kStack[SYNTH_UNISON_STACK_COUNT][8] = {
        {1, 1, 1, 1, 1, 1, 1, 1},
        {.5, 1, 1, 1, 1, 1, 1, 1},
        {.25, 1, 1, 1, 1, 1, 1, 1},
        {1, 2, 1, 2, 1, 2, 1, 2},
        {1, 2, 4, 1, 2, 4, 1, 2},
        {1, kFifth, 2, 1, kFifth, 2, 1, kFifth},
        {1, kFifth, 2, 2 * kFifth, 4, 1, kFifth, 2},
        {1, kMaj3, kFifth, 2, 1, kMaj3, kFifth, 2},
        {1, kMin3, kFifth, 2, 1, kMin3, kFifth, 2},
        {1, 2, 3, 4, 5, 6, 7, 8},
        {1, 3, 5, 7, 9, 11, 13, 15}};
    const double detune = std::clamp(double(c.unisonDetune), 0.0, 100.0);
    const double power = std::clamp(double(c.uniPower), -5.0, 5.0);
    const float blend = std::clamp(c.uniBlend, 0.f, 1.f);
    const float spread = std::clamp(c.unisonSpread, 0.f, 1.f);
    const int stack = std::clamp(c.uniStack, 0, SYNTH_UNISON_STACK_COUNT - 1);
    const float frameSpread = std::clamp(c.uniFrameSpread, 0.f, 1.f);
    L.n = n;
    L.center = n / 2;
    float s1 = 0.f, s2 = 0.f;
    for (int k = 0; k < n; ++k) {
        const double t = n > 1 ? 2.0 * k / (n - 1) - 1.0 : 0.0;
        const double a = std::abs(t);
        const double curved = std::abs(power) < 1e-3 ? a : (std::exp(power * a) - 1.0) / (std::exp(power) - 1.0);
        const double cents = (t < 0 ? -1.0 : 1.0) * curved * detune;
        const int d = std::abs(2 * k - (n - 1));
        const int pair = std::min(7, (n % 2) ? d / 2 : (d - 1) / 2);
        L.ratio[size_t(k)] = std::exp2(cents / 1200.0) * kStack[stack][pair];
        const float g = pair == 0 ? 1.f : blend;
        const float p = float(t) * spread * .8f;
        const float angle = (p + 1.f) * (PI_F * .25f);
        L.gainL[size_t(k)] = g * std::cos(angle) * 1.41421356f;
        L.gainR[size_t(k)] = g * std::sin(angle) * 1.41421356f;
        L.frame[size_t(k)] = float(t) * frameSpread * .5f;
        s1 += g; s2 += g * g;
    }
    const float coherence = stack == 0 ? 1.f - std::clamp(float(detune) / 3.f, 0.f, 1.f) : 0.f;
    const float norm = n == 1 ? 1.f : 1.f / std::sqrt(std::max(1e-6f, s2)) *
        std::pow(std::max(1.f, s1 / std::sqrt(std::max(1e-6f, s2))), -coherence);
    for (int k = 0; k < n; ++k) { L.gainL[size_t(k)] *= norm; L.gainR[size_t(k)] *= norm; }
    if (n == 1) { L.ratio[0] = 1.0; L.gainL[0] = L.gainR[0] = 1.f; L.frame[0] = 0.f; }   // exactly one oscillator
    return L;
}

void SingleSynthLayer::init(float sr) {
    runCfg = cfg;
    if (!dx7) dx7 = std::make_shared<Dx7LayerEngine>();
    dx7Buffer.assign(8192, 0.0f);
    // v39: the MT-32 emulator is created by StageSynthModule::maintainEngines (control
    // thread) only while this layer is LA · MT-32 and on; rebuilt there per rate.
    mt32AppliedRevision = ~0u;
    mt32BufferR.assign(8192, 0.0f);
    heldKeys.reserve(128);                 // the audio thread never grows it
    engineKeys.reserve(256);
    // v38: STRING delay lines and COMB filter lines, allocated once per voice.
    for (auto& v : voices) {
        for (auto& o : v.slot) o.str.assign(4096, 0.f);
        v.f1.comb.assign(v38::COMB_SIZE, 0.f);
        v.f2.comb.assign(v38::COMB_SIZE, 0.f);
        v.f1R.comb.assign(v38::COMB_SIZE, 0.f);
        v.f2R.comb.assign(v38::COMB_SIZE, 0.f);
    }
    // v39: spectral morph cycles (2 per voice) and the FFT / random tables (built here,
    // not on the audio thread).
    wtsPool_.assign(size_t(SYNTH_MAX_VOICES_PER_LAYER) * 2 * (SYNTH_WAVETABLE_SIZE + 1), 0.f);
    (void)wtspec::fftTables();
    (void)wtspec::randomStages();
    (void)wtspec::binOctaves();
    sr_ = (sr > 8000.0f) ? sr : 48000.0f;
    filter.reset();
    reset();
}

// DX7 path (synthesisType 5): msfa renders the voices; the slots of `voices` only
// keep the allocation state (key, held / released) shared with the other engines.
static int dx7MidiNote(const SynthLayerConfig& cfg, int playedKey) {
    return std::clamp(playedKey + cfg.octave * 12 + cfg.semitones, 0, 127);
}

void SingleSynthLayer::reset() {
    filter.reset();
    pwmPhase_ = 0.0;
    wheelVibratoPhase_ = 0.0;
    lastNoteFrequency_ = 0.0;
    for (auto& v : voices) {
        v.active = false;
        v.env = 0.0f;
        v.lastOutputL=v.lastOutputR=0.f;
        v.stealCarryL=v.stealCarryR=0.f;
        v.stealFrames=v.stealTotal=0;
        v.filtEnv = 0.0f;
        v.stage = 0;
        v.noiseFilterState = 0.0f;
        v.filterIc1 = v.filterIc2 = v.highpassState = 0.0f;
        v.filterA1 = 1.0f; v.filterA2 = v.filterA3 = 0.0f;
        v.cutoffSmooth = std::clamp(cfg.cutoffHz, 40.0f, 18000.0f);
    }
    for (auto& v : voices) {
        v.fStage = 0;
        v.ladder.fill(0.0f);
        v.syncCarry = 0.0f;
        v.pink.fill(0.0f);
        v.opEnv.fill(0.0f);
        v.opStage.fill(0);
        v.transEnv = 0.0f;
        v.driftRatio = 1.0f;
    }
    lfoRetrigger_ = false;
    lfoElapsed_ = 0.0;
    lfoHeld_ = lfoPrevRandom_ = lfoNextRandom_ = 0.0f;
    smoothedCutoff_ = std::clamp(cfg.cutoffHz, 40.0f, 20000.0f);
    smoothedQ_ = std::clamp(cfg.resonanceQ, 0.5f, 12.0f);
}

namespace {
// Rational tanh approximation (|error| < 2e-3 on ±3), used inside the 4-pole filters.
inline float fastTanh(float x) {
    x = std::clamp(x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}
// Attack segments aim at 1.2 and stop at 1.0, like an analog contour generator.
// The coefficient makes the segment reach 1.0 in exactly `sec` (ln 6 time constants).
inline float attackCoef(float sec, float sr) {
    return 1.f - std::exp(-1.7917595f / (std::max(.0005f, sec) * sr));
}
}

void SingleSynthLayer::releaseAll() {
    if (cfg.synthesisType == 6 && cfg.d50Native) { if (d50) d50->allNotesOff(); }
    else if (cfg.synthesisType == 6 && mt32) mt32->allNotesOff();
    heldKeys.clear();
    engineKeys.clear();
    for (auto& v : voices) {
        if (!v.active) continue;
        v.keyHeld = false;
        v.sustained = false;
        releaseVoice(v);
        v.fastRelease = true;
    }
}

void SingleSynthLayer::silenceEngines() {
    if (dx7) dx7->killAll();
    if (d50) d50->allNotesOff();
    if (mt32) mt32->allNotesOff();
    engineKeys.clear();
}

void SingleSynthLayer::releaseVoice(SynthPolyVoice& v) {
    v.stage = 4;
    v.fStage = 4;
    for (auto& s : v.opStage) s = 4;
}

void SingleSynthLayer::noteOn(int rawKey, int playedKey, int velocity) {
    if (cfg.synthesisType == 6 && cfg.d50Native) {  // v45 D-50: the engine owns its voices
        if (d50) {
            // A patch loaded since the last render is applied first: otherwise the engine is
            // still unconfigured (the note is dropped) or plays the previous patch.
            d50->setPatch(cfg.d50Patch, cfg.d50Serial, cfg.d50Revision);
            d50->setPolyphony(d50Polyphony);
            const int note = std::clamp(playedKey + cfg.octave * 12 + cfg.semitones, 0, 127);
            d50->noteOn(note, velocity);
            voices[0].active = true; voices[0].keyHeld = true; voices[0].rawKey = rawKey; voices[0].playedKey = playedKey;
            if (engineKeys.size() < engineKeys.capacity()) engineKeys.push_back({rawKey, note});
        }
        return;
    }
    if (cfg.synthesisType == 6) {                    // MT-32: the emulation owns its voices
        if (mt32) {
            const int note = std::clamp(playedKey + cfg.octave * 12 + cfg.semitones, 0, 127);
            mt32->noteOn(note, velocity);
            voices[0].active = true; voices[0].keyHeld = true; voices[0].rawKey = rawKey; voices[0].playedKey = playedKey;
            if (engineKeys.size() < engineKeys.capacity()) engineKeys.push_back({rawKey, note});
        }
        return;
    }
    if (!cfg.enabled) return;

    const bool noteOverlap = std::any_of(voices.begin(),voices.end(),[](const SynthPolyVoice& v){return v.active&&v.keyHeld;});
    // A new phrase (no keys held) restarts the LFO delay/fade and, if enabled, its cycle.
    if (!noteOverlap) lfoRetrigger_ = true;
    // Si la misma tecla ya estaba activa en esta capa, pasar sus voces previas a liberación rápida
    for (auto& v : voices) {
        if (v.active && v.rawKey == rawKey) {
            v.keyHeld = false;
            v.sustained = false;
            releaseVoice(v);
        }
    }

    float vNorm = std::clamp(velocity, 1, 127) / 127.0f;
    float velSens = std::clamp(cfg.velToAmp, 0.0f, 2.0f);
    float velAmp = (1.0f - 0.65f * velSens * 0.5f) + (vNorm * vNorm) * (0.65f * velSens);
    velAmp = std::clamp(velAmp, 0.15f, 1.5f);

    const int allowed=std::clamp(voiceLimit,1,SYNTH_MAX_VOICES_PER_LAYER);
    // v39: SUSTRACTIVA / WAVETABLE run their unison inside the oscillator (one voice, up to
    // 16 copies of OSC A); DX7 keeps one voice per copy. Noise has nothing to detune.
    const bool inOsc = cfg.synthesisType == 0 || cfg.synthesisType == 2;
    int copies = std::clamp(cfg.unisonVoices, 1, SYNTH_MAX_UNISON_COPIES);
    if (cfg.synthesisType == 0 && (cfg.waveType == 5 || cfg.waveType == 34)) copies = 1;
    // v39: DX7 has no unison (one voice per note, as the instrument); engines 0 / 2 run it
    // inside the oscillator. The per-voice copy path below only ever runs once now.
    const int unison = 1;
    // v37: unison voices only start out of phase as far as their detune can move them apart.
    // A fixed random phase per voice (up to 35 % of a cycle) on near-identical copies is a
    // static comb filter: with 4 voices at 0-3 cents, harmonics 2-12 dropped 6-36 dB and the
    // colour changed from note to note. Now the spread grows with DETUNE (full above 25 ct),
    // and the level normalisation follows the coherence: 1/N in phase, 1/sqrt(N) once the
    // voices drift apart (3 ct and above: unchanged levels for the usual unison presets).
    const float unisonCoherence = 1.0f - std::clamp(cfg.unisonDetune / 3.0f, 0.0f, 1.0f);
    float unisonNorm = std::pow(static_cast<float>(unison), -(0.5f + 0.5f * unisonCoherence));
    const double unisonPhaseSpread = 0.35 * std::clamp(double(cfg.unisonDetune) / 25.0, 0.0, 1.0);

    double keyOffset = (static_cast<double>(playedKey) - 60.0) * static_cast<double>(cfg.keyTrack);
    double pitchNote = 60.0 + keyOffset + cfg.octave * 12.0 + cfg.semitones + (cfg.detuneCents / 100.0);
    double baseFreq = 440.0 * std::pow(2.0, (pitchNote - 69.0) / 12.0);
    const bool transient = cfg.transientLevel > 0.0001f;
    if (voiceMode != 0) {
        bool reused = false;
        for (auto& v : voices) {
            if (!v.active || !v.keyHeld) continue;
            v.rawKey=rawKey;v.playedKey=playedKey;v.targetFreq=baseFreq;
            if (!glideEnabled || (glideMode==1 && !noteOverlap))v.freq=baseFreq;
            v.slidePitch=slideSemis;
            v.velNorm=vNorm;v.velGain=velAmp;
            if (voiceMode == 1) {
                // MONO retriggers every contour from its current level (no discontinuity).
                v.stage=1; v.fStage=1;
                for (auto& s : v.opStage) s = 1;
                if (transient) { v.transEnv = 1.f; v.transPhase = 0.0; }
            }
            // v59 DX7: msfa plays the note, so it must hear the new key too (it kept the old pitch).
            // MONO restarts the note; LEGATO moves it without restarting its envelopes.
            if (cfg.synthesisType == 5 && dx7) {
                const int slot = int(&v - voices.data());
                if (voiceMode == 1) dx7->noteOn(slot, dx7MidiNote(cfg, playedKey), velocity);
                else dx7->legato(slot, dx7MidiNote(cfg, playedKey), velocity);
            }
            reused=true;
        }
        if (reused) {lastNoteFrequency_=baseFreq;return;}
    }
    const double startFreq = (glideEnabled && glideSeconds>0.001f && (glideMode==0 || noteOverlap) && lastNoteFrequency_>0.0)
                                ? lastNoteFrequency_ : baseFreq;
    lastNoteFrequency_=baseFreq;

    for (int u = 0; u < unison; ++u) {
        SynthPolyVoice* target = nullptr;
        for(int i=0;i<allowed;++i){
            auto& v=voices[size_t(i)];
            if (!v.active) { target = &v; break; }
        }
        if (!target) {
            // Robar primero voces en Release dentro del presupuesto permitido.
            float minScore = 1e9f;
            for(int i=0;i<allowed;++i){
                auto& v=voices[size_t(i)];
                float score = v.env + (v.stage == 4 ? 0.0f : 1.0f);
                if (score < minScore) {
                    minScore = score;
                    target = &v;
                }
            }
            if (!target) target = &voices[0];
        }

        // Preserve the last 10 ms of a stolen oscillator's output. Resetting
        // its phases/envelopes without this carry creates an instantaneous
        // waveform step on dense polyphonic passages. No allocation/locks.
        if (target->active) {
            target->stealCarryL = target->lastOutputL;
            target->stealCarryR = target->lastOutputR;
            target->stealTotal = std::max(1,int(sr_ * 0.010f));
            target->stealFrames = target->stealTotal;
        } else {
            target->stealCarryL=target->stealCarryR=0.f;
            target->stealFrames=target->stealTotal=0;
        }
        target->lastOutputL=target->lastOutputR=0.f;
        if (cfg.synthesisType == 5 && dx7)
            dx7->noteOn(int(target - voices.data()), dx7MidiNote(cfg, playedKey), velocity);
        target->modCutMul = target->modAmpMul = target->modPitchMul = 1.f; target->modPanAdd = 0.f;
        target->vmActive = false;
        // v39 per-voice sources: the voice LFO restarts (set up at its first control tick)
        // and the note draws its own random value.
        target->vlfoElapsed = -1.0; target->vlfoValue = 0.f;
        target->vlfoSeed = lcgNext(voiceRandSeed_ ^ 0x68E31DA4u);
        voiceRandSeed_ = lcgNext(voiceRandSeed_);
        target->noteRandom = lcgFloat(voiceRandSeed_);
        target->active = true;
        target->fastRelease = false;
        target->killFade = 1.0f;
        target->rawKey = rawKey;
        target->playedKey = playedKey;
        target->keyHeld = true;
        target->sustained = false;
        target->stage = 1;
        target->fStage = 1;
        target->env = 0.0f;
        target->filtEnv = 0.0f;
        target->velGain = velAmp;
        target->velNorm = vNorm;
        target->unisonScale = inOsc ? 1.0f : unisonNorm;
        target->uniCount = inOsc ? copies : 0;
        target->noiseFilterState = 0.0f;
        target->noiseSeed = (static_cast<uint32_t>(rawKey + 1) * 1664525u) ^
                            (static_cast<uint32_t>(velocity + 1) * 1013904223u) ^ (u + 17u);
        target->filterIc1 = target->filterIc2 = target->highpassState = 0.0f;
        target->filterA1 = 1.0f; target->filterA2 = target->filterA3 = 0.0f;
        target->ladder.fill(0.0f);
        target->syncCarry = 0.0f;
        target->pink.fill(0.0f);
        target->cutoffSmooth = std::clamp(cfg.cutoffHz, 40.0f, 18000.0f);
        target->freq = startFreq;
        target->targetFreq = baseFreq;
        target->slidePitch = slideSemis;

        if (unison > 1) {
            float t = static_cast<float>(u) / static_cast<float>(unison - 1) - 0.5f;
            float detCents = cfg.unisonDetune * t * 2.0f;
            target->detuneMult = static_cast<float>(std::pow(2.0, detCents / 1200.0));
            target->panOffset = t * cfg.unisonSpread * 1.6f;
        } else {
            target->detuneMult = 1.0f;
            target->panOffset = 0.0f;
        }

        uint32_t seed = static_cast<uint32_t>(rawKey) * 2654435761u
                      + static_cast<uint32_t>(velocity) * 2246822519u
                      + static_cast<uint32_t>(u) * 1013904223u + 0x9E3779B9u;
        double jitter = (unison > 1) ? (((lcgNext(seed) & 0xFFFF) / 65536.0) * unisonPhaseSpread) : 0.0;
        double basePhase = cfg.phaseOffset + jitter;
        target->phase1 = basePhase - std::floor(basePhase);
        target->phase2 = (lcgNext(seed) & 0xFFFF) / 65536.0;
        target->phase3 = (lcgNext(seed) & 0xFFFF) / 65536.0;
        target->phaseSub = target->phase1;
        target->osDecimator.reset();   // v37: no oscillator history from the previous note
        for (auto& h : target->hyperPhase) { seed = lcgNext(seed); h = (seed & 0xFFFF) / 65536.0; }
        if (inOsc) {
            // Copy 0 starts exactly as the single oscillator did; the others get their own
            // phase jitter (as far as DETUNE moves them apart), phases, noise and ANALOG offset.
            for (int k = 0; k < copies; ++k) {
                auto& c = target->uni[size_t(k)];
                uint32_t cs = static_cast<uint32_t>(rawKey) * 2654435761u
                            + static_cast<uint32_t>(velocity) * 2246822519u
                            + static_cast<uint32_t>(k) * 1013904223u + 0x9E3779B9u;
                const double cj = copies > 1 ? (((lcgNext(cs) & 0xFFFF) / 65536.0) * unisonPhaseSpread) : 0.0;
                const double bp = cfg.phaseOffset + cj;
                c.phase1 = bp - std::floor(bp);
                c.phase2 = (lcgNext(cs) & 0xFFFF) / 65536.0;
                c.phase3 = (lcgNext(cs) & 0xFFFF) / 65536.0;
                c.phaseSub = c.phase1;
                c.syncCarry = 0.f;
                for (auto& h : c.hyperPhase) { cs = lcgNext(cs); h = (cs & 0xFFFF) / 65536.0; }
                c.seed = cs ^ 0x5bd1e995u;
                c.analogRatio = k == 0 ? 1.0 : std::exp2(double(std::clamp(cfg.analog, 0.f, 1.f)) * 4.0 * lcgFloat(cs) / 1200.0);
            }
            if (copies == 1) {
                auto& c = target->uni[0];
                c.phase1 = target->phase1; c.phase2 = target->phase2; c.phase3 = target->phase3;
                c.phaseSub = target->phaseSub; c.hyperPhase = target->hyperPhase;
            }
        }

        // Analog character: a fixed per-note offset plus a slow random walk (see renderLayer).
        const float analog = std::clamp(cfg.analog, 0.f, 1.f);
        target->staticCents = analog * 4.f * lcgFloat(seed);
        target->cutoffSpread = 1.f + analog * .08f * lcgFloat(seed);
        target->driftCents = 0.f;
        target->driftTarget = lcgFloat(seed);
        target->driftTimer = 0;
        target->driftRatio = std::exp2(target->staticCents / 1200.f);

        // FM4: operators restart in phase (key sync) with their own contours.
        target->opPhase.fill(0.0);
        target->opEnv.fill(0.f);
        target->opStage.fill(1);
        target->opScale.fill(1.f);
        target->fbPrev1 = target->fbPrev2 = 0.f;

        target->transEnv = transient ? 1.f : 0.f;
        target->transPhase = 0.0;
        target->transBp1 = target->transBp2 = target->transLp = 0.f;
        target->v38Start = true;
    }
}

void SingleSynthLayer::noteOff(int rawKey, bool pedalDown) {
    if (cfg.synthesisType == 6 && cfg.d50Native) {
        if (d50) {
            for (auto it = engineKeys.begin(); it != engineKeys.end();) {
                if ((*it)[0] == rawKey) { d50->noteOff((*it)[1]); it = engineKeys.erase(it); }
                else ++it;
            }
        }
        (void)pedalDown;                             // the engine holds the notes itself (setSustain)
        return;
    }
    if (cfg.synthesisType == 6) {
        if (mt32) {
            for (auto it = engineKeys.begin(); it != engineKeys.end();) {
                if ((*it)[0] == rawKey) { mt32->noteOff((*it)[1]); it = engineKeys.erase(it); }
                else ++it;
            }
        }
        (void)pedalDown;                             // the MT-32 receives CC 64 itself
        return;
    }
    for (auto& v : voices) {
        if (v.active && v.rawKey == rawKey && v.keyHeld) {
            v.keyHeld = false;
            if (pedalDown) v.sustained = true;
            else releaseVoice(v);
        }
    }
}

void SingleSynthLayer::setSustain(bool down) {
    if (cfg.synthesisType == 6 && cfg.d50Native) { if (d50) d50->sustain(down); return; }
    if (cfg.synthesisType == 6) { if (mt32) mt32->sustain(down); return; }
    if (!down) {
        for (auto& v : voices) {
            if (v.active && !v.keyHeld && v.sustained) {
                v.sustained = false;
                releaseVoice(v);
            }
        }
    }
}

// ---------------------------------------------------------------- v38 OSC B / OSC C
// Models (Surge-inspired, own implementation): 1 CLASSIC (pulse -> saw -> double saw,
// width, sub), 2 SINE (8 shapes, feedback, fold), 3 WAVETABLE (table, position, formant,
// saturation), 4 FM (2-op: ratio, index, feedback), 5 STRING (Karplus-Strong: decay, tone,
// exciter), 6 NOISE (S&H pitched noise: correlation, tone), 7 SUPER (7 detuned saws).
// `inc` is the per-step phase increment at the oversampled rate.
float SingleSynthLayer::renderSlot(int s, SynthPolyVoice& v, double inc, float pm, bool syncReset, float noiseNow) {
    const auto& c = runCfg;
    const int model = s == 0 ? c.oscBModel : c.oscCModel;
    const bool vmOn = v.vmActive;   // v39: per-voice P1-P3
    const float p1 = std::clamp(vmOn ? v.vm.slotP[size_t(s)][0] : (s == 0 ? c.oscBP1 : c.oscCP1), 0.f, 1.f);
    const float p2 = std::clamp(vmOn ? v.vm.slotP[size_t(s)][1] : (s == 0 ? c.oscBP2 : c.oscCP2), 0.f, 1.f);
    const float p3 = std::clamp(vmOn ? v.vm.slotP[size_t(s)][2] : (s == 0 ? c.oscBP3 : c.oscCP3), 0.f, 1.f);
    const bool sync = (s == 0 ? c.oscBSync : c.oscCSync) != 0;
    auto& o = v.slot[size_t(s)];
    inc = std::clamp(inc * slotRatio_[size_t(s)], 1e-7, .45);
    auto wrap = [](double p) { return p - std::floor(p); };
    auto adv = [](double& ph, double d) { ph += d; if (ph >= 1.0) ph -= std::floor(ph); };
    auto blSaw = [this](double ph, double dt) { return naiveSaw(ph) - polyBLEP(ph, dt); };
    auto blPulse = [this](double ph, double dt, float w) {
        const double shifted = std::fmod(ph + 1.0 - w, 1.0);
        return (ph < w ? 1.f : -1.f) + polyBLEP(ph, dt) - polyBLEP(shifted, dt) - (2.f * w - 1.f);
    };
    if (sync && syncReset && model != 5 && model != 6) { o.phase = 0.0; o.phase2 = 0.0; }
    float out = 0.f;
    switch (model) {
        case 1: {   // CLASSIC
            const double ph = wrap(o.phase + pm);
            const float width = std::clamp(p2, .05f, .95f);
            const float saw = blSaw(ph, inc);
            if (p1 < .5f) {
                const float t = p1 * 2.f;
                out = (1.f - t) * blPulse(ph, inc, width) * .85f + t * saw;
            } else {
                const float t = (p1 - .5f) * 2.f;
                const double ph2 = wrap(ph + width);
                out = (1.f - t) * saw + t * .5f * (saw + blSaw(ph2, inc)) * 1.3f;
            }
            if (p3 > .001f) out += p3 * blPulse(o.sub, inc * .5, .5f) * .8f;
            adv(o.phase, inc);
            adv(o.sub, inc * .5);
            break;
        }
        case 2: {   // SINE
            const float fb = p2 * .22f * (o.fb1 + o.fb2);
            const double ph = wrap(o.phase + pm + fb);
            const float x = fastSin(2.f * PI_F * float(ph));
            switch (std::min(7, int(p1 * 8.f))) {
                case 1: out = std::max(0.f, x) * 2.f - .637f; break;                           // half
                case 2: out = 2.f * std::abs(x) - 1.273f; break;                                // full rect
                case 3: out = ph < .5 ? fastSin(4.f * PI_F * float(ph)) : 0.f; break;           // pulse sine
                case 4: out = fastTanh(3.f * x) / .995f; break;                                 // square-ish
                case 5: out = std::asin(std::clamp(x, -1.f, 1.f)) * .63662f; break;             // triangle
                case 6: out = .7f * x + .45f * fastSin(4.f * PI_F * float(ph)); break;          // + octave
                case 7: out = x * x * x * 1.3f; break;                                          // bell
                default: out = x; break;
            }
            o.fb2 = o.fb1; o.fb1 = x;
            if (p3 > .001f) out = std::sin(std::clamp(out * (1.f + p3 * 5.f), -8.f, 8.f) * PI_F * .5f);
            adv(o.phase, inc);
            break;
        }
        case 3: {   // WAVETABLE
            if (!wtBank_ || wtBank_->empty()) break;
            const int n = int(wtBank_->size());
            const int idx = std::clamp(s == 0 ? c.oscBTable : c.oscCTable, 0, n - 1);
            const double ph = wrap(o.phase + pm);
            const float k = 1.f + 6.f * std::max(0.f, p2 - .5f);   // FORMANT (right of centre): squeeze the cycle
            const double fph = ph * k;
            float val = 0.f;
            if (fph < 1.0) {
                if ((*wtBank_)[size_t(idx)].frameCount() > 1) val = readWavetable(idx, fph, inc * k, p1);
                else {
                    const int next = (idx + 1) % n;
                    val = readWavetable(idx, fph, inc * k) * (1.f - p1) + readWavetable(next, fph, inc * k) * p1;
                }
                if (k > 1.01f) val *= fastSin(PI_F * float(fph));  // window: zero at both ends, no edge at the cut
            }
            if (p3 > .001f) { const float g = 1.f + 4.f * p3; val = fastTanh(val * g) / fastTanh(g); }
            out = val;
            adv(o.phase, inc);
            break;
        }
        case 4: {   // FM 2-op
            const double ratio = .25 + 11.75 * double(p1);
            const float budget = std::max(0.f, (.45f / std::max(float(inc), 1e-5f) - 1.f) / float(ratio) - 1.5f);
            const float index = std::min(p2 * 8.f, budget);
            const float mod = fastSin(2.f * PI_F * float(o.phase2) + p3 * 1.6f * o.fb1);
            o.fb1 = mod;
            out = fastSin(2.f * PI_F * float(wrap(o.phase + pm)) + index * mod) * .85f;
            adv(o.phase, inc);
            adv(o.phase2, std::min(.45, inc * ratio));
            break;
        }
        case 5: {   // STRING (Karplus-Strong)
            if (o.str.empty()) break;
            const int size = int(o.str.size());
            const float a = .08f + .9f * p2;                     // TONE: loop low-pass
            const float lpDelay = (1.f - a) / a;
            const float d = std::clamp(float(1.0 / inc) - lpDelay, 2.f, float(size - 4));
            float rp = float(o.strW) - d;
            if (rp < 0.f) rp += float(size);
            const int i0 = int(rp) % size, i1 = (i0 + 1) % size;
            const float fr = rp - std::floor(rp);
            const float y = o.str[size_t(i0)] + (o.str[size_t(i1)] - o.str[size_t(i0)]) * fr;
            o.strLp += a * (y - o.strLp);
            const float decay = .96f + .0398f * std::sqrt(p1);   // DECAY per period
            float w = o.strLp * decay;
            if (p3 > .001f) w += noiseNow * p3 * .012f;          // EXCITER: bowed / breathy
            o.str[size_t(o.strW)] = w;
            o.strW = (o.strW + 1) % size;
            out = o.strLp * 3.f;
            break;
        }
        case 6: {   // NOISE (S&H, pitched)
            o.shPhase += inc * 2.0;
            if (o.shPhase >= 1.0) {
                o.shPhase -= std::floor(o.shPhase);
                const float corr = p1 * 2.f - 1.f;
                o.held = std::clamp(corr * o.held + (1.f - std::abs(corr)) * lcgFloat(v.noiseSeed), -1.f, 1.f);
            }
            o.lp += (.03f + .97f * p2 * p2) * (o.held - o.lp);
            out = o.lp * 1.2f;
            break;
        }
        case 7: {   // SUPER: seven detuned band-limited saws
            const auto& r = vmOn ? v.vm.superR[size_t(s)] : superRatio_[size_t(s)];
            float side = 0.f;
            for (size_t k = 0; k < 7; ++k) {
                const double d = std::min(.45, inc * r[k]);
                const float sv = blSaw(o.sup[k], d);
                if (k == 3) out = sv; else side += sv;
                adv(o.sup[k], d);
            }
            out = (out + p2 * side) / (1.f + p2 * 2.2f) * 1.3f;
            break;
        }
        default: break;
    }
    o.last = out;
    return out;
}

void SingleSynthLayer::renderLayer(float* mixL, float* mixR, unsigned int numFrames, float sr,
                                   float macroCutoff, const std::vector<Wavetable>& wtBank,
                                   SynthLFO* lfos, const SynthEnvelope* /*envs*/) {
    const SynthLayerConfig& cfg = runCfg;   // v32.3: knob values + global modulation
    d50Sounding = 0;
    // v59: a layer that leaves DX7 drops the notes msfa still holds (they would sound again,
    // with no key to release them, when the layer comes back to DX7).
    if (cfg.synthesisType != dx7EngineType) {
        if (dx7EngineType == 5 && dx7) dx7->killAll();
        dx7EngineType = cfg.synthesisType;
    }
    if ((!cfg.enabled && !renderWhileDisabled) || cfg.volume <= 0.001f) return;
    if (cfg.synthesisType == 6 && cfg.d50Native) {
        // ---- v45 D-50 (PicoFaceD5): the whole patch, Upper + Lower, chorus and reverb.
        auto* d = d50;
        if (!d || dx7Buffer.size() < numFrames || mt32BufferR.size() < numFrames) {
            for (auto& v : voices) v.active = false;
            return;
        }
        d->setPatch(cfg.d50Patch, cfg.d50Serial, cfg.d50Revision);
        d->setPolyphony(d50Polyphony);                 // v54: as many notes as the configured voices allow
        d->setBend(performancePitchBend, performanceTuneSemis + cfg.detuneCents * .01f);   // v47: the patch's bender range
        d->setModWheel(std::clamp(performanceModWheel, 0.f, 1.f));
        d->setAftertouch(performanceAftertouch);
        std::fill(dx7Buffer.begin(), dx7Buffer.begin() + numFrames, 0.f);
        std::fill(mt32BufferR.begin(), mt32BufferR.begin() + numFrames, 0.f);
        d->render(dx7Buffer.data(), mt32BufferR.data(), numFrames);
        const float pan = std::clamp(cfg.pan, -1.f, 1.f);
        const float gain = cfg.volume * 0.9f;
        const float gl = gain * std::min(1.f, 1.f - pan), gr = gain * std::min(1.f, 1.f + pan);
        for (unsigned int n = 0; n < numFrames; ++n) { mixL[n] += dx7Buffer[n] * gl; mixR[n] += mt32BufferR[n] * gr; }
        voices[0].active = d->active();               // one slot stands for the whole patch
        d50Sounding = d->voicesSounding();
        return;
    }
    if (cfg.synthesisType == 6) {
        // ---- MT-32 (libmt32emu): Part 1 of this layer's own emulated MT-32.
        auto* m = mt32;
        if (!m || dx7Buffer.size() < numFrames) {   // no ROMs: silent, notes released
            for (auto& v : voices) v.active = false;
            return;
        }
        if (cfg.mt32Custom) {
            if (mt32AppliedRevision != cfg.mt32Revision) { m->setTimbre(cfg.mt32Program, cfg.mt32Timbre); mt32AppliedRevision = cfg.mt32Revision; }
        } else {
            m->setProgram(cfg.mt32Program);
            mt32AppliedRevision = ~0u;
        }
        m->setBend(performancePitchBendSemis + cfg.detuneCents * .01f);
        m->setModWheel(std::clamp(performanceModWheel, 0.f, 1.f));
        std::fill(dx7Buffer.begin(), dx7Buffer.begin() + numFrames, 0.f);
        std::fill(mt32BufferR.begin(), mt32BufferR.begin() + numFrames, 0.f);
        m->render(dx7Buffer.data(), mt32BufferR.data(), numFrames);
        const float pan = std::clamp(cfg.pan, -1.f, 1.f);
        const float gain = cfg.volume * 0.9f;
        const float gl = gain * std::min(1.f, 1.f - pan), gr = gain * std::min(1.f, 1.f + pan);
        for (unsigned int n = 0; n < numFrames; ++n) { mixL[n] += dx7Buffer[n] * gl; mixR[n] += mt32BufferR[n] * gr; }
        // One slot stands for the whole MT-32 part while it still sounds.
        voices[0].active = m->active();
        return;
    }
    if (cfg.synthesisType == 5 && dx7) {
        // ---- DX7 (msfa): mono FM output, then layer level, CC1 amp route and pan.
        if (dx7AppliedRevision != cfg.dx7Revision) { dx7->setVoice(cfg.dx7Voice); dx7AppliedRevision = cfg.dx7Revision; }
        const float wheelNow = std::clamp(performanceModWheel, 0.f, 1.f);
        dx7->setControllers(performancePitchBendSemis, wheelNow, cfg.detuneCents);
        for (size_t i = 0; i < voices.size(); ++i) {
            auto& v = voices[i];
            // v59: a slot the layer no longer owns may not keep a key down inside msfa (it would
            // drone with nothing left to release it): its note goes to its release.
            if (!v.active) { dx7->noteOff(int(i)); continue; }
            if (v.stage == 4 || (!v.keyHeld && !v.sustained)) dx7->noteOff(int(i));
            if (!dx7->playing(int(i))) { v.active = false; v.stage = 0; }
        }
        if (dx7Buffer.size() < numFrames) return;          // init() reserves 8192 frames
        std::fill(dx7Buffer.begin(), dx7Buffer.begin() + numFrames, 0.f);
        dx7->render(dx7Buffer.data(), numFrames);
        const bool wheelCustom = cfg.wheelMode == 1 || cfg.wheelMode == 2;
        const float gain = cfg.volume * 0.55f * std::pow(10.f,
            wheelNow * std::clamp((wheelCustom ? cfg.wheelAmpDb : 0.f) + performanceWheelGlobalAmpDb, -36.f, 18.f) / 20.f);
        const float angle = (std::clamp(cfg.pan, -1.f, 1.f) + 1.f) * (PI_F * .25f);
        const float gl = fastCos(angle) * 1.41421356f * gain, gr = fastSin(angle) * 1.41421356f * gain;
        for (unsigned int n = 0; n < numFrames; ++n) { mixL[n] += dx7Buffer[n] * gl; mixR[n] += dx7Buffer[n] * gr; }
        return;
    }
    wtBank_ = &wtBank;
    const float killStep = 1.0f / (0.012f * sr);
    const float smooth = std::exp(-16.0f / (0.008f * sr));
    const float atkCoefK = attackCoef(cfg.attackSec, sr);
    const float decCoefK = std::exp(-5.0f / (std::max(0.005f, cfg.decaySec) * sr));
    const float relCoefK = std::exp(-6.0f / (std::max(0.005f, cfg.releaseSec) * sr));
    const float susK = std::clamp(cfg.sustainLevel, 0.0f, 1.0f);
    const float fAtkK = attackCoef(cfg.filtAttackSec, sr);
    const float fDecK = std::exp(-5.0f / (std::max(0.005f, cfg.filtDecaySec) * sr));
    const float fRelK = std::exp(-6.0f / (std::max(0.005f, cfg.filtReleaseSec) * sr));
    const float fSusK = std::clamp(cfg.filtSustainLvl, 0.0f, 1.0f);
    const float wheel = std::clamp(performanceModWheel,0.f,1.f);
    // CC1 routing is isolated for each layer. Global cutoff/gain remains an
    // additive performance macro, while the per-layer destinations are optional.
    const bool wheelCustom = cfg.wheelMode == 1 || cfg.wheelMode == 2;
    const bool wheelVibrato = cfg.wheelMode == 0 || cfg.wheelMode == 2;
    const float cutoffShift = std::clamp((wheelCustom?cfg.wheelCutoffOctaves:0.f)+performanceWheelGlobalCutoff,-8.f,8.f);
    const float mainCutoff = std::clamp(cfg.cutoffHz * macroCutoff *
        std::exp2(wheel*cutoffShift), 40.0f, 20000.0f);
    // v38 filter block: FILTER 1 (types 0-14) and the optional FILTER 2.
    const int filterType = std::clamp(cfg.filterType, 0, SYNTH_FILTER_TYPE_COUNT - 1);
    const bool f2On = cfg.filter2On != 0;
    const int filter2Type = std::clamp(cfg.filter2Type, 0, SYNTH_FILTER_TYPE_COUNT - 1);
    const bool parallel = f2On && cfg.filterRouting == 1;
    const float mainCutoff2 = std::clamp(cfg.cutoff2Hz * macroCutoff * std::exp2(wheel * cutoffShift), 40.f, 20000.f);
    const int shaperType = std::clamp(cfg.shaperType, 0, SYNTH_SHAPER_COUNT - 1);
    const float shaperDriveK = std::clamp(cfg.shaperDrive, 0.f, 1.f);
    const float shGainK = v38::shaperGain(shaperDriveK);
    const float shNormK = v38::shaperNorm(shaperType, shGainK, shaperDriveK);
    const float dcCoef = 1.f - std::exp(-2.f * PI_F * 12.f / sr);
    const float hpCut = std::clamp(cfg.highpassHz, 20.0f, sr * 0.40f);
    const float hpAlphaK = std::exp(-2.0f * PI_F * hpCut / sr);
    const float osc2Ratio = std::pow(2.0f, (cfg.osc2Semitones + cfg.osc2Detune / 100.0f) / 12.0f);
    const float layerGain = cfg.volume * 0.20f * std::pow(10.f,
        wheel*std::clamp((wheelCustom?cfg.wheelAmpDb:0.f)+performanceWheelGlobalAmpDb,-36.f,18.f)/20.f);
    const float basePW = std::clamp(cfg.pulseWidth, 0.05f, 0.95f);
    const float pwmDepth = std::clamp(cfg.pwmDepth, 0.0f, 0.45f);
    const float sawLevel = std::clamp(cfg.sawLevel, 0.0f, 1.0f);
    const float pulseLevel = std::clamp(cfg.pulseLevel, 0.0f, 1.0f);
    const float subLevel = std::clamp(cfg.subLevel, 0.0f, 1.0f);
    const float noiseLevel = std::clamp(cfg.noiseLevel, 0.0f, 1.0f);
    const float osc2LevelK = std::clamp(cfg.osc2Level, 0.0f, 1.0f);
    const float analogNorm = 1.0f / std::max(1.0f, sawLevel + pulseLevel + subLevel + noiseLevel + osc2LevelK);
    const float driveAmountK = std::clamp(cfg.drive, 0.0f, 1.0f);
    // v32.4: drive normalisation once per block (was two std::tanh per sample).
    const float driveGainK = 1.0f + driveAmountK * 3.0f, driveNormK = 1.0f / fastTanh(driveGainK);
    const float analog = std::clamp(cfg.analog, 0.f, 1.f);
    // Removed engines (FM 2-OP, FM4, LA HYBRID, LA32) are migrated on load; a stray id plays as SUSTRACTIVA.
    const int synthesisType = synthTypeAvailable(cfg.synthesisType) ? cfg.synthesisType : 0;
    // Hypersaw: six side saws spread symmetrically (5..50 cents) around the centre saw.
    std::array<double,6> hyperRatio{};
    {
        static constexpr float offsets[6] = {-1.f, -.62f, -.27f, .27f, .62f, 1.f};
        const float spread = 5.f + 45.f * osc2LevelK;
        for (int k = 0; k < 6; ++k) hyperRatio[size_t(k)] = std::exp2(double(offsets[k] * spread) / 1200.0);
    }
    // v38 OSC B / OSC C: pitch ratios, SUPER detune, mixer levels.
    const int modelB = std::clamp(cfg.oscBModel, 0, SYNTH_OSC_MODEL_COUNT - 1);
    const int modelC = std::clamp(cfg.oscCModel, 0, SYNTH_OSC_MODEL_COUNT - 1);
    slotRatio_[0] = std::exp2((cfg.oscBOct * 12.0 + cfg.oscBSemi + cfg.oscBFine / 100.0) / 12.0);
    slotRatio_[1] = std::exp2((cfg.oscCOct * 12.0 + cfg.oscCSemi + cfg.oscCFine / 100.0) / 12.0);
    for (int sIdx = 0; sIdx < 2; ++sIdx) {
        static constexpr double offsets[7] = {-1.0, -.62, -.27, 0.0, .27, .62, 1.0};
        const double spread = 60.0 * double(std::clamp(sIdx == 0 ? cfg.oscBP1 : cfg.oscCP1, 0.f, 1.f));
        for (int k = 0; k < 7; ++k) superRatio_[size_t(sIdx)][size_t(k)] = std::exp2(offsets[k] * spread / 1200.0);
    }
    const float levelAK = std::clamp(cfg.oscALevel, 0.f, 1.f);
    const float levelBK = modelB ? std::clamp(cfg.oscBLevel, 0.f, 1.f) : 0.f;
    const float levelCK = modelC ? std::clamp(cfg.oscCLevel, 0.f, 1.f) : 0.f;
    const float ringABK = modelB ? std::clamp(cfg.ringAB, 0.f, 1.f) : 0.f;
    const float fmCBK = (modelB && modelC) ? std::clamp(cfg.fmCB, 0.f, 1.f) * .6f : 0.f;
    const bool slotsOn = modelB != 0 || modelC != 0;
    const float mixNormK = 1.f / std::sqrt(std::max(1.f, levelAK * levelAK + levelBK * levelBK + levelCK * levelCK + ringABK * ringABK));
    uniLayoutValid_.fill(false);   // v39: unison layouts follow this block's knob values
    // v38 digital envelopes (per-sample increments).
    const bool ampDigital = cfg.ampEnvMode == 1, filtDigital = cfg.filtEnvMode == 1;
    const float dAtkK = 1.f / (std::max(.0005f, cfg.attackSec) * sr), dDecK = 1.f / (std::max(.005f, cfg.decaySec) * sr);
    const float dRelK = 1.f / (std::max(.005f, cfg.releaseSec) * sr);
    const float dfAtkK = 1.f / (std::max(.0005f, cfg.filtAttackSec) * sr), dfDecK = 1.f / (std::max(.005f, cfg.filtDecaySec) * sr);
    const float dfRelK = 1.f / (std::max(.005f, cfg.filtReleaseSec) * sr);
    // Attack transient.
    // LA hybrid and attack transient.
    const int transientType = std::clamp(cfg.transientType, 0, SYNTH_TRANSIENT_COUNT - 1);
    const float transientLevel = std::clamp(cfg.transientLevel, 0.f, 1.f);
    const float transientTone = std::clamp(cfg.transientTone, 0.f, 1.f);
    // Fixed-length attacks: CLICK is always short, BOW swells and fades.
    const float transientSec = transientType == 4 ? std::min(.012f, std::max(.002f, cfg.transientDecay))
                                                  : std::clamp(cfg.transientDecay, .005f, 4.f);
    const float transDecayCoef = std::exp(-5.f / (transientSec * sr));
    const float noiseBandCoef = std::min(.95f, 2.f * PI_F * (500.f + 5500.f * transientTone) / sr);
    const float noiseLowCoef = 1.f - std::exp(-2.f * PI_F * (800.f + 9000.f * transientTone) / sr);

    // Each layer owns a free-running LFO. Advance it at audio rate rather than
    // once per callback; a 1024+ frame ASIO buffer must not alias a 20-30 Hz LFO.
    SynthLFO* lfo=lfos;
    const bool lfoOn=lfo && lfo->enabled;
    double lfoPhase=lfo?lfo->phaseAccum:0.0;
    if (lfoRetrigger_) {
        lfoRetrigger_ = false;
        lfoElapsed_ = 0.0;
        if (lfo && lfo->keySync)
            lfoPhase = lfo->randomStart ? double(lcgFloat(lfoSeed_) * .5f + .5f) : double(std::clamp(lfo->startPhase, 0.f, 1.f));
    }
    const double lfoStep=lfoOn ? std::clamp(double(lfo->rateHz),.05,30.0)/sr : 0.0;
    const float lfoDepth=lfoOn?std::clamp(lfo->depth,0.f,1.f):0.f;
    const int lfoWave = lfoOn ? std::clamp(lfo->waveType, 0, SYNTH_LFO_WAVE_COUNT - 1) : 0;
    const double lfoDelay = lfoOn ? std::clamp(double(lfo->delaySec), 0.0, 10.0) * sr : 0.0;
    const double lfoFade = lfoOn ? std::clamp(double(lfo->fadeSec), 0.0, 10.0) * sr : 0.0;
    float lastLfoValue=0.f;
    // v38 (Surge-style) DEFORM: phase warp for the continuous shapes, pulse width for SQUARE.
    const float lfoDeform = lfoOn ? std::clamp(lfo->deform, -1.f, 1.f) : 0.f;
    const float lfoWarp = std::exp2(-lfoDeform * 1.5f);
    const bool lfoUnipolar = lfoOn && lfo->unipolar;
    const double lfoRateNow = lfoOn ? std::clamp(double(lfo->rateHz), .05, 30.0) : 1.0;

    const float maxCutoff = std::min(20000.0f, sr * 0.44f);
    const float bendRatio = std::pow(2.f, performancePitchBendSemis / 12.f);
    // A sequencer SLIDE step glides even when the layer's portamento is off.
    const float effGlide = seqGlideSeconds > 0.f ? seqGlideSeconds : (glideEnabled ? glideSeconds : 0.f);
    const float glideAlpha = effGlide < 0.001f ? 1.0f : 1.0f-std::exp(-1.0f/(std::max(.001f,effGlide)*sr));
    const float slideDecay = std::exp(-1.0f/(.15f*sr));
    // v39 WAVETABLE read-out: spectral morph (per-voice cycle) and phase distortion.
    const int wtSpecType = synthesisType == 2 ? std::clamp(cfg.wtSpecType, 0, SYNTH_WT_SPECTRAL_COUNT - 1) : 0;
    const int wtDistType = synthesisType == 2 ? std::clamp(cfg.wtDistType, 0, SYNTH_WT_DISTORT_COUNT - 1) : 0;
    const bool wtEngine = synthesisType == 2 && !wtBank.empty();
    const bool wtFxOn = (wtSpecType > 0 || wtDistType > 0) && wtEngine;
    const float wtXfStep = 1.f / (.005f * sr);   // 5 ms crossfade between rebuilt cycles
    const float wtOrigin = std::clamp(cfg.wtDistPhase, 0.f, 1.f);
    // v39 per-voice modulation: does this layer route a per-voice source to a voice field
    // target, and does any connection read the per-voice LFO?
    bool vfOn = false, vlfoUsed = false;
    if (modSnap) for (int k = 0; k < modSnap->count; ++k) {
        const auto& c = modSnap->list[size_t(k)];
        if (c.layer != index || c.voice == MVT_NONE) continue;
        if (c.voice == MVT_FIELD) vfOn = true;
        if (c.source == MOD_VOICE_LFO) vlfoUsed = true;
    }
    // The layer LFO, one instance per voice: restarted by the note, advanced 16 samples per call.
    auto voiceLfo = [&](SynthPolyVoice& v) {
        if (!lfoOn) { v.vlfoValue = 0.f; return; }
        if (v.vlfoElapsed < 0.0) {
            v.vlfoPhase = lfo->randomStart ? double(lcgFloat(v.vlfoSeed) * .5f + .5f) : double(std::clamp(lfo->startPhase, 0.f, 1.f));
            v.vlfoElapsed = 0.0;
            v.vlfoHeld = lcgFloat(v.vlfoSeed); v.vlfoPrev = v.vlfoHeld; v.vlfoNext = lcgFloat(v.vlfoSeed);
        }
        const float p0 = float(v.vlfoPhase);
        const float p = (lfoDeform != 0.f && (lfoWave <= 2 || lfoWave == 6)) ? std::pow(p0, lfoWarp) : p0;
        float val;
        switch (lfoWave) {
            case 1: val = 1.f - 4.f * std::abs(p - .5f); break;
            case 2: val = 2.f * p - 1.f; break;
            case 3: val = p0 < .5f + .45f * lfoDeform ? 1.f : -1.f; break;
            case 6: val = 1.f - 2.f * p; break;
            case 7: {
                const double t = v.vlfoElapsed * lfoRateNow / sr;
                const float atk = .05f + .45f * (lfoDeform + 1.f) * .5f * 2.f * .5f;
                val = t >= 1.0 ? 0.f : t < atk ? float(t) / atk : 1.f - (float(t) - atk) / (1.f - atk);
                break;
            }
            case 4: val = v.vlfoHeld; break;
            case 5: val = v.vlfoPrev + (v.vlfoNext - v.vlfoPrev) * (.5f - .5f * fastCos(PI_F * p)); break;
            default: val = fastSin(2.f * PI_F * p); break;
        }
        float gain = 1.f;
        if (lfoDelay > 0.0 || lfoFade > 0.0) {
            if (v.vlfoElapsed < lfoDelay) gain = 0.f;
            else if (lfoFade > 0.0) gain = float(std::min(1.0, (v.vlfoElapsed - lfoDelay) / lfoFade));
        }
        if (lfoUnipolar && lfoWave != 7) val = .5f * (val + 1.f);
        v.vlfoValue = val * lfoDepth * gain;
        v.vlfoPhase += lfoStep * 16.0;
        if (v.vlfoPhase >= 1.0) {
            v.vlfoPhase -= std::floor(v.vlfoPhase);
            v.vlfoHeld = lcgFloat(v.vlfoSeed);
            v.vlfoPrev = v.vlfoNext; v.vlfoNext = lcgFloat(v.vlfoSeed);
        }
        v.vlfoElapsed += 16.0;
    };
    // Per-voice values of the voice field targets: the layer value (knob + global
    // modulation) plus this voice's offsets, in the knob's normalized space.
    auto fillVoiceMod = [&](SynthPolyVoice& v, const std::array<float, VF_COUNT>& off) {
        auto fv = [&](int f, float base) {
            const float o = off[size_t(f)];
            if (o == 0.f) return base;
            const auto& d = modVoiceFieldDef(f);
            return modDenormalize(d, modNormalize(d, base) + o);
        };
        auto& m = v.vm;
        m.res = fv(VF_RES, cfg.resonanceQ);
        m.filtEnv = fv(VF_FILT_ENV, cfg.filterEnvAmt);
        m.cut2Mul = off[VF_CUT2] == 0.f ? 1.f : fv(VF_CUT2, cfg.cutoff2Hz) / std::max(1.f, cfg.cutoff2Hz);
        m.res2 = fv(VF_RES2, cfg.resonance2Q);
        m.filt2Env = fv(VF_FILT2_ENV, cfg.filter2EnvAmt);
        m.driveAmount = std::clamp(fv(VF_DRIVE, cfg.drive), 0.f, 1.f);
        m.driveGain = 1.0f + m.driveAmount * 3.0f;
        m.driveNorm = 1.0f / fastTanh(m.driveGain);
        m.shaperDrive = std::clamp(fv(VF_SHAPER, cfg.shaperDrive), 0.f, 1.f);
        m.shGain = v38::shaperGain(m.shaperDrive);
        m.shNorm = v38::shaperNorm(shaperType, m.shGain, m.shaperDrive);
        m.hpAlpha = off[VF_HPF] == 0.f ? hpAlphaK
                  : std::exp(-2.0f * PI_F * std::clamp(fv(VF_HPF, cfg.highpassHz), 20.0f, sr * 0.40f) / sr);
        m.morphAdd = off[VF_MORPH] == 0.f ? 0.f : fv(VF_MORPH, cfg.wavetableMorph) - cfg.wavetableMorph;
        m.pwAdd = off[VF_PW] == 0.f ? 0.f : fv(VF_PW, cfg.pulseWidth) - cfg.pulseWidth;
        m.specAdd = off[VF_SPEC] == 0.f ? 0.f : fv(VF_SPEC, cfg.wtSpecAmt) - cfg.wtSpecAmt;
        m.distAdd = off[VF_DIST] == 0.f ? 0.f : fv(VF_DIST, cfg.wtDistAmt) - cfg.wtDistAmt;
        m.osc2 = std::clamp(fv(VF_OSC2, cfg.osc2Level), 0.f, 1.f);
        m.levelA = std::clamp(fv(VF_LVL_A, cfg.oscALevel), 0.f, 1.f);
        m.levelB = modelB ? std::clamp(fv(VF_LVL_B, cfg.oscBLevel), 0.f, 1.f) : 0.f;
        m.levelC = modelC ? std::clamp(fv(VF_LVL_C, cfg.oscCLevel), 0.f, 1.f) : 0.f;
        m.ringAB = modelB ? std::clamp(fv(VF_RING, cfg.ringAB), 0.f, 1.f) : 0.f;
        m.fmCB = (modelB && modelC) ? std::clamp(fv(VF_FMCB, cfg.fmCB), 0.f, 1.f) * .6f : 0.f;
        m.mixNorm = 1.f / std::sqrt(std::max(1.f, m.levelA * m.levelA + m.levelB * m.levelB + m.levelC * m.levelC + m.ringAB * m.ringAB));
        const float slotBase[2][3] = {{cfg.oscBP1, cfg.oscBP2, cfg.oscBP3}, {cfg.oscCP1, cfg.oscCP2, cfg.oscCP3}};
        for (int sIdx = 0; sIdx < 2; ++sIdx) {
            for (int i = 0; i < 3; ++i)
                m.slotP[size_t(sIdx)][size_t(i)] = fv(VF_BP1 + sIdx * 3 + i, slotBase[sIdx][i]);
            if (off[size_t(VF_BP1 + sIdx * 3)] == 0.f) { m.superR[size_t(sIdx)] = superRatio_[size_t(sIdx)]; continue; }
            static constexpr double offsets[7] = {-1.0, -.62, -.27, 0.0, .27, .62, 1.0};
            const double spread = 60.0 * double(std::clamp(m.slotP[size_t(sIdx)][0], 0.f, 1.f));
            for (int k = 0; k < 7; ++k) m.superR[size_t(sIdx)][size_t(k)] = std::exp2(offsets[k] * spread / 1200.0);
        }
        const float atk = fv(VF_ATK, cfg.attackSec), dec = fv(VF_DEC, cfg.decaySec), rel = fv(VF_REL, cfg.releaseSec);
        m.atkCoef = attackCoef(atk, sr);
        m.decCoef = std::exp(-5.0f / (std::max(0.005f, dec) * sr));
        m.relCoef = std::exp(-6.0f / (std::max(0.005f, rel) * sr));
        m.sus = std::clamp(fv(VF_SUS, cfg.sustainLevel), 0.0f, 1.0f);
        m.dAtk = 1.f / (std::max(.0005f, atk) * sr); m.dDec = 1.f / (std::max(.005f, dec) * sr); m.dRel = 1.f / (std::max(.005f, rel) * sr);
        const float fatk = fv(VF_FATK, cfg.filtAttackSec), fdec = fv(VF_FDEC, cfg.filtDecaySec), frel = fv(VF_FREL, cfg.filtReleaseSec);
        m.fAtk = attackCoef(fatk, sr);
        m.fDec = std::exp(-5.0f / (std::max(0.005f, fdec) * sr));
        m.fRel = std::exp(-6.0f / (std::max(0.005f, frel) * sr));
        m.fSus = std::clamp(fv(VF_FSUS, cfg.filtSustainLvl), 0.0f, 1.0f);
        m.dfAtk = 1.f / (std::max(.0005f, fatk) * sr); m.dfDec = 1.f / (std::max(.005f, fdec) * sr); m.dfRel = 1.f / (std::max(.005f, frel) * sr);
        return off[VF_DET] == 0.f ? 0.f : (fv(VF_DET, cfg.detuneCents) - cfg.detuneCents) / 100.f;   // FINE, in semitones
    };
    for (unsigned int n = 0; n < numFrames; ++n) {
        float lfoValue=0.f;
        if(lfoOn){
            lfoPhase+=lfoStep;
            bool wrapped=false;
            if(lfoPhase>=1.0){lfoPhase -= std::floor(lfoPhase);wrapped=true;}
            const float p0=static_cast<float>(lfoPhase);
            const float p=(lfoDeform!=0.f && (lfoWave<=2 || lfoWave==6)) ? std::pow(p0,lfoWarp) : p0;
            switch(lfoWave){
                case 1: lfoValue=1.f-4.f*std::abs(p-.5f); break;
                case 2: lfoValue=2.f*p-1.f; break;
                case 3: lfoValue=p0<.5f+.45f*lfoDeform?1.f:-1.f; break;
                case 6: lfoValue=1.f-2.f*p; break;                           // ramp down
                case 7: {                                                      // one-shot envelope (0..1)
                    const double t=lfoElapsed_*lfoRateNow/sr;
                    const float atk=.05f+.45f*(lfoDeform+1.f)*.5f*2.f*.5f;
                    lfoValue=t>=1.0?0.f:t<atk?float(t)/atk:1.f-(float(t)-atk)/(1.f-atk);
                    break;
                }
                case 4: // sample & hold: a new random value every cycle
                    if(wrapped)lfoHeld_=lcgFloat(lfoSeed_);
                    lfoValue=lfoHeld_; break;
                case 5: // smooth random: cosine glide between random targets
                    if(wrapped){lfoPrevRandom_=lfoNextRandom_;lfoNextRandom_=lcgFloat(lfoSeed_);}
                    lfoValue=lfoPrevRandom_+(lfoNextRandom_-lfoPrevRandom_)*(.5f-.5f*fastCos(PI_F*p)); break;
                default: lfoValue=fastSin(2.f*PI_F*p); break;
            }
            float lfoGain=1.f;
            if(lfoDelay>0.0||lfoFade>0.0){
                if(lfoElapsed_<lfoDelay)lfoGain=0.f;
                else if(lfoFade>0.0)lfoGain=float(std::min(1.0,(lfoElapsed_-lfoDelay)/lfoFade));
            }
            if(lfoUnipolar && lfoWave!=7)lfoValue=.5f*(lfoValue+1.f);
            lfoValue*=lfoDepth*lfoGain;
        }
        lfoElapsed_+=1.0;
        lastLfoValue=lfoValue;
        const float pitchLfo=lfoOn?std::exp2(lfoValue*float(lfo->destPitch)/1200.f):1.f;
        const float filterLfo=lfoOn?lfoValue*float(lfo->destCutoff):0.f;
        const float ampLfo=lfoOn?std::clamp(1.f+lfoValue*lfo->destVolume,0.f,2.f):1.f;
        const float panLfo=lfoOn?lfoValue*lfo->destPan:0.f;
        // Wheel vibrato runs on its own phase per synth layer, independently
        // of both the PWM oscillator and the layer's assignable LFO.
        wheelVibratoPhase_ += std::clamp(double(cfg.wheelVibratoRateHz),0.1,12.0)/sr;
        if(wheelVibratoPhase_>=1.0)wheelVibratoPhase_ -= std::floor(wheelVibratoPhase_);
        const float vibCents=(wheelVibrato?wheel:0.f)*std::clamp(cfg.wheelVibratoCents,0.f,200.f)*
            fastSin(2.f*PI_F*static_cast<float>(wheelVibratoPhase_));
        const bool controlTick=(n&15u)==0u;
        if(controlTick){
            for(auto& v:voices)if(v.active){
                if(vlfoUsed)voiceLfo(v);
                if(modSnap && modSnap->count>0){
                    // Voice targets: cutoff (octaves), level, pan, pitch (semitones).
                    float cutOct=0.f, level=0.f, panAdd=0.f, semis=0.f;
                    std::array<float, VF_COUNT> fieldOff{};
                    for(int k=0;k<modSnap->count;++k){
                        const auto& c=modSnap->list[size_t(k)];
                        if(c.layer!=index || c.voice==MVT_NONE)continue;
                        float s;
                        switch(c.source){
                            case MOD_VELOCITY: s=v.velNorm; break;
                            case MOD_KEY: s=std::clamp((v.playedKey-60)/60.f,-1.f,1.f); break;
                            case MOD_AMP_ENV: s=std::min(v.env,1.f); break;
                            case MOD_FILTER_ENV: s=v.filtEnv; break;
                            case MOD_VOICE_LFO: s=v.vlfoValue; break;
                            case MOD_VOICE_RANDOM: s=v.noteRandom; break;
                            default: s=modGlobal[size_t(c.source)]; break;
                        }
                        const float m=c.amount*modShape(s,modSourceIsBipolar(c.source),c.bipolar,c.curve);
                        if(c.voice==MVT_CUTOFF)cutOct+=m*8.966f;            // log2(20000/40)
                        else if(c.voice==MVT_LEVEL)level+=m;
                        else if(c.voice==MVT_PAN)panAdd+=m*2.f;
                        else if(c.voice==MVT_PITCH)semis+=m*24.f;
                        else if(c.voice==MVT_FIELD){
                            const int f=modTargets()[size_t(c.target)].vfield;
                            if(f>=0)fieldOff[size_t(f)]+=m;
                        }
                    }
                    v.vmActive=vfOn;
                    if(vfOn)semis+=fillVoiceMod(v,fieldOff);
                    v.modCutMul=std::exp2(std::clamp(cutOct,-10.f,10.f));
                    v.modPanAdd=panAdd;
                    v.modPitchMul=std::exp2(std::clamp(semis,-48.f,48.f)/12.f);
                    const float base=cfg.volume/1.5f, mod=std::clamp(base+level,0.f,1.f);
                    v.modAmpMul=cfg.volume>1e-3f?std::min(8.f,mod*1.5f/cfg.volume):0.f;
                }else{ v.modCutMul=1.f; v.modAmpMul=1.f; v.modPanAdd=0.f; v.modPitchMul=1.f; v.vmActive=false; }
                const float pan=std::clamp(cfg.pan+v.panOffset+panLfo+v.modPanAdd,-1.f,1.f);
                const float angle=(pan+1.f)*(PI_F*.25f);
                v.panGainL=fastCos(angle);v.panGainR=fastSin(angle);
            }
        }
        pwmPhase_ += std::clamp(cfg.pwmRateHz, 0.05f, 12.0f) / sr;
        if (pwmPhase_ >= 1.0) pwmPhase_ -= 1.0;
        const float pwBase = std::clamp(basePW + pwmDepth *
            fastSin(2.0f * PI_F * static_cast<float>(pwmPhase_)), 0.05f, 0.95f);
        float sumL = 0.0f, sumR = 0.0f;

        for (auto& v : voices) {
            if (!v.active) continue;
            // v39: this voice's values of the voice field targets (the layer's otherwise).
            const SynthPolyVoice::VoiceModValues* vmv = v.vmActive ? &v.vm : nullptr;
            const float atkCoef = vmv ? vmv->atkCoef : atkCoefK, decCoef = vmv ? vmv->decCoef : decCoefK;
            const float relCoef = vmv ? vmv->relCoef : relCoefK, sus = vmv ? vmv->sus : susK;
            const float fAtk = vmv ? vmv->fAtk : fAtkK, fDec = vmv ? vmv->fDec : fDecK;
            const float fRel = vmv ? vmv->fRel : fRelK, fSus = vmv ? vmv->fSus : fSusK;
            const float dAtk = vmv ? vmv->dAtk : dAtkK, dDec = vmv ? vmv->dDec : dDecK, dRel = vmv ? vmv->dRel : dRelK;
            const float dfAtk = vmv ? vmv->dfAtk : dfAtkK, dfDec = vmv ? vmv->dfDec : dfDecK, dfRel = vmv ? vmv->dfRel : dfRelK;
            const float shaperDrive = vmv ? vmv->shaperDrive : shaperDriveK;
            const float shGain = vmv ? vmv->shGain : shGainK, shNorm = vmv ? vmv->shNorm : shNormK;
            const float hpAlpha = vmv ? vmv->hpAlpha : hpAlphaK;
            const float osc2Level = vmv ? vmv->osc2 : osc2LevelK;
            const float driveAmount = vmv ? vmv->driveAmount : driveAmountK;
            const float driveGain = vmv ? vmv->driveGain : driveGainK, driveNorm = vmv ? vmv->driveNorm : driveNormK;
            const float levelA = vmv ? vmv->levelA : levelAK, levelB = vmv ? vmv->levelB : levelBK;
            const float levelC = vmv ? vmv->levelC : levelCK, ringAB = vmv ? vmv->ringAB : ringABK;
            const float fmCB = vmv ? vmv->fmCB : fmCBK, mixNorm = vmv ? vmv->mixNorm : mixNormK;
            const float pw = vmv ? std::clamp(pwBase + vmv->pwAdd, 0.05f, 0.95f) : pwBase;
            const float morphAdd = vmv ? vmv->morphAdd : 0.f;
            if (v.v38Start) {
                // v38: a new note restarts OSC B/C, the filter block and the digital contours.
                v.v38Start = false;
                for (size_t sIdx = 0; sIdx < 2; ++sIdx) {
                    auto& o = v.slot[sIdx];
                    o.phase = v.phase1; o.phase2 = 0.0; o.sub = v.phase1; o.shPhase = 0.0;
                    o.fb1 = o.fb2 = o.held = o.lp = o.last = 0.f;
                    for (auto& p : o.sup) p = (lcgNext(v.noiseSeed + uint32_t(&p - o.sup.data()) * 977u) & 0xFFFF) / 65536.0;
                    const int model = sIdx == 0 ? modelB : modelC;
                    if (model == 5 && !o.str.empty()) {
                        // STRING excitation: a noise burst coloured by TONE.
                        const float tone = std::clamp(sIdx == 0 ? cfg.oscBP2 : cfg.oscCP2, 0.f, 1.f);
                        const float a = .15f + .85f * tone;
                        float lp = 0.f;
                        for (auto& x : o.str) { lp += a * (lcgFloat(v.noiseSeed) - lp); x = lp * .9f; }
                        o.strW = 0; o.strLp = 0.f;
                    }
                }
                v.f1.reset(); v.f2.reset();
                v.cutoff2Smooth = mainCutoff2;
                v.shDc = 0.f;
                v.f1R.reset(); v.f2R.reset();
                v.highpassStateR = 0.f; v.shDcR = 0.f;
                v.osDecimatorR.reset();
                v.uniStereo = false;
                v.ampDig.seenStage = -1; v.filtDig.seenStage = -1;
                v.wtsValid = false; v.wtsT = 1.f; v.wtdAmt = -1.f;
            }
            if (ampDigital) {
                if (!v38::digitalEnvStep(v.ampDig, v.stage, v.env, dAtk, dDec, dRel, sus,
                                         cfg.ampAtkShape, cfg.ampDecShape, cfg.ampRelShape, true)) {
                    v.env = 0.f; v.active = false;
                }
            } else switch (v.stage) {
                case 1:
                    v.env += (1.2f - v.env) * atkCoef;
                    if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 2; }
                    break;
                case 2:
                    v.env = sus + (v.env - sus) * decCoef;
                    if (std::abs(v.env - sus) < 1e-4f) { v.env = sus; v.stage = 3; }
                    break;
                case 3:
                    v.env = sus;
                    break;
                case 4:
                    v.env *= relCoef;
                    if (v.env < 1e-4f) { v.env = 0.0f; v.active = false; }
                    break;
                default: break;
            }
            if (!v.active) continue;
            // The filter contour runs its own stages: a long filter attack is never
            // cut short by a fast amplitude attack (and vice versa).
            if (filtDigital) {
                v38::digitalEnvStep(v.filtDig, v.fStage, v.filtEnv, dfAtk, dfDec, dfRel, fSus,
                                    cfg.filtAtkShape, cfg.filtDecShape, cfg.filtRelShape, false);
            } else switch (v.fStage) {
                case 1:
                    v.filtEnv += (1.2f - v.filtEnv) * fAtk;
                    if (v.filtEnv >= 1.0f) { v.filtEnv = 1.0f; v.fStage = 2; }
                    break;
                case 2: v.filtEnv = fSus + (v.filtEnv - fSus) * fDec; break;
                case 4: v.filtEnv *= fRel; break;
                default: break;
            }

            if (controlTick && analog > 0.f) {
                // Slow random walk: a new target every ~0.3-0.6 s, followed smoothly.
                if (--v.driftTimer <= 0) {
                    v.driftTarget = lcgFloat(v.noiseSeed);
                    v.driftTimer = int(sr / 16.f * (.3f + .3f * std::abs(v.driftTarget)));
                }
                v.driftCents += (v.driftTarget - v.driftCents) * .02f;
                v.driftRatio = std::exp2((v.staticCents + analog * 5.f * v.driftCents) / 1200.f);
            }

            v.freq += (v.targetFreq - v.freq) * glideAlpha;
            v.slidePitch *= slideDecay;
            // v32.4: exp2 only while vibrato / slide move the pitch (it ran per sample, per voice).
            const float perfSemis = vibCents / 100.f + v.slidePitch;
            const double performanceRatio = bendRatio * (std::abs(perfSemis) > 1e-6f ? std::exp2(perfSemis / 12.f) : 1.f) * v.driftRatio;
            const double incFull = std::clamp(v.freq * v.detuneMult * pitchLfo * performanceRatio * v.modPitchMul / sr,
                                          0.0000001, 0.45);
            const double inc2Full = std::clamp(incFull * osc2Ratio, 0.0000001, 0.45);
            // v37: the oscillators run at twice the sample rate (two sub-samples, half the phase
            // step) and a per-voice half-band decimator (63 taps, -92 dB above 30 kHz) brings
            // them back. Band-limited edges, sync, saturation, FM sidebands, additive partials,
            // wavetables and LA32 no longer fold back into the audible band (see
            // tests/v37_synth_alias.cpp). Noise is drawn once per output sample, so its colour
            // and the pink filter keep their 1x tuning.
            const float voiceNoise = lcgFloat(v.noiseSeed);
            float pinkNow = 0.f;
            if (synthesisType == 0 && cfg.waveType == 34) {
                v.pink[0] = .99765f * v.pink[0] + voiceNoise * .0990460f;
                v.pink[1] = .96300f * v.pink[1] + voiceNoise * .2965164f;
                v.pink[2] = .57000f * v.pink[2] + voiceNoise * 1.0526913f;
                pinkNow = (v.pink[0] + v.pink[1] + v.pink[2] + voiceNoise * .1848f) * .16f;
            }
            // v39 unison inside the oscillator: OSC A runs once per copy (own phases, pitch
            // ratio, L/R gain and frame offset); OSC B / C, the ring and the filter run once.
            const bool uniOn = v.uniCount > 0;
            const int nCopies = uniOn ? std::clamp(v.uniCount, 1, SYNTH_MAX_UNISON_COPIES) : 1;
            const UniLayout* lay = uniOn ? &uniLayout(nCopies, cfg) : nullptr;
            const int uniCentre = lay ? lay->center : 0;
            const bool stereoNow = nCopies > 1 && cfg.unisonSpread > 1e-3f;
            if (stereoNow && !v.uniStereo) {
                // Mono -> stereo: the right channel starts from the left channel's state.
                v.f1R.ic1 = v.f1.ic1; v.f1R.ic2 = v.f1.ic2; v.f1R.ic3 = v.f1.ic3; v.f1R.ic4 = v.f1.ic4;
                v.f1R.fbY = v.f1.fbY; v.f1R.lad = v.f1.lad; v.f1R.vow = v.f1.vow;
                v.f2R.ic1 = v.f2.ic1; v.f2R.ic2 = v.f2.ic2; v.f2R.ic3 = v.f2.ic3; v.f2R.ic4 = v.f2.ic4;
                v.f2R.fbY = v.f2.fbY; v.f2R.lad = v.f2.lad; v.f2R.vow = v.f2.vow;
                std::copy(v.f1.comb.begin(), v.f1.comb.end(), v.f1R.comb.begin()); v.f1R.combW = v.f1.combW; v.f1R.combLp = v.f1.combLp;
                std::copy(v.f2.comb.begin(), v.f2.comb.end(), v.f2R.comb.begin()); v.f2R.combW = v.f2.combW; v.f2R.combLp = v.f2.combLp;
                v.highpassStateR = v.highpassState; v.shDcR = v.shDc;
                v.osDecimatorR = v.osDecimator;
            }
            v.uniStereo = stereoNow;
            std::array<float, SYNTH_MAX_UNISON_COPIES> copyNoise{};
            if (nCopies > 1 && synthesisType == 0) for (int k = 0; k < nCopies; ++k) copyNoise[size_t(k)] = lcgFloat(v.uni[size_t(k)].seed);
            // v39 WAVETABLE read-out for this voice: distortion parameter and, every control
            // tick, a rebuilt cycle when its inputs changed (Vital's method: one prepared cycle
            // per voice, the unison copies only interpolate it). FRAMES spread without a
            // spectral morph keeps the per-copy read-out (each copy reads its own frame).
            float wtPos = 0.f, wtdP = 1.f, wtSpeed = 1.f;
            bool wtSpecNow = false;
            const int vIdx = int(&v - voices.data());
            // FRAMES spread on a multi-frame table (no spectral morph): one cycle per copy, in
            // the layer's pool (maintainEngines); per-copy read-out until it exists.
            const int wtIdxV = wtEngine ? std::clamp(cfg.wavetableIdx, 0, int(wtBank.size()) - 1) : 0;
            const bool wtFrames = wtEngine && lay && nCopies > 1 && cfg.uniFrameSpread > 1e-4f && wtSpecType == 0
                               && wtBank[size_t(wtIdxV)].frameCount() > 1;
            const int wtMode = wtFrames ? 1 : 0;
            const bool wtCycle = wtEngine && (!wtFrames || wtCopyPool != nullptr);
            if (wtEngine) {
                wtPos = std::clamp(cfg.wavetableMorph+(wheelCustom?wheel:0.f)*cfg.wheelWtMorph+morphAdd,0.f,1.f);
                if (wtDistType > 0) {
                    const float amt = std::clamp(cfg.wtDistAmt + (vmv ? vmv->distAdd : 0.f), 0.f, 1.f);
                    if (amt != v.wtdAmt || v.wtdType != wtDistType) {
                        v.wtdAmt = amt; v.wtdType = wtDistType; v.wtdPar = wtspec::distortParam(wtDistType, amt);
                    }
                    wtdP = v.wtdPar;
                    wtSpeed = wtspec::distortSpeed(wtDistType, wtdP);
                }
                if (wtCycle) {
                    if (v.wtsT < 1.f) v.wtsT = std::min(1.f, v.wtsT + wtXfStep);
                    if (!v.wtsValid || (controlTick && v.wtsT >= 1.f)) {
                        const int wtIdx = std::clamp(cfg.wavetableIdx, 0, int(wtBank.size()) - 1);
                        double maxR = 1.0;
                        if (lay) for (int k = 0; k < nCopies; ++k) maxR = std::max(maxR, lay->ratio[size_t(k)]);
                        const double maxInc = incFull * .5 * maxR * double(wtSpeed) * 1.02;
                        const int harm = std::clamp(int(.45 / std::max(1e-7, maxInc)), 1, wtspec::H - 1);
                        const float amt = wtSpecType > 0 ? std::clamp(cfg.wtSpecAmt + (vmv ? vmv->specAdd : 0.f), 0.f, 1.f) : 0.f;
                        const auto& wtSel = wtBank[size_t(wtIdx)];
                        const void* srcId = wtSpecType > 0 ? static_cast<const void*>(wtSel.spectra.get()) : static_cast<const void*>(wtSel.mips.get());
                        const bool need = !v.wtsValid || v.wtsType != wtSpecType || v.wtsSrc != srcId || v.wtsMode != wtMode
                            || std::abs(amt - v.wtsAmt) > 1e-4f || std::abs(wtPos - v.wtsPos) > 1e-4f
                            || harm < v.wtsHarm || (v.wtsHarm < wtspec::H - 1 && harm > v.wtsHarm + v.wtsHarm / 8 + 1)
                            || (wtMode == 1 && (v.wtsN != nCopies || std::abs(v.wtsFs - cfg.uniFrameSpread) > 1e-4f));
                        if (need) {
                            if (v.wtsMode != wtMode) v.wtsValid = false;   // other buffers: start afresh
                            if (wtMode == 1) wtCopyBuild(v, vIdx, wtBank, wtIdx, wtPos, harm, nCopies, lay->frame.data(), cfg.uniFrameSpread);
                            else wtSpecBuild(v, vIdx, wtBank, wtIdx, wtPos, wtSpecType, amt, harm);
                        }
                    }
                    wtSpecNow = v.wtsValid && v.wtsMode == wtMode;
                }
            }
            float oscOs[2], oscOsR[2];
            for (int os = 0; os < 2; ++os) {
            double inc = incFull * .5, inc2 = inc2Full * .5;
            const double incBase = inc, inc2Base = inc2;
            auto saw = [this](double phase, double step) -> float {
                return naiveSaw(phase) - polyBLEP(phase, step);
            };
            auto pulse = [this](double phase, double step, float width) -> float {
                // Both discontinuities are band-limited. Center around zero for arbitrary duty.
                const double shifted = std::fmod(phase + 1.0 - width, 1.0);
                return (phase < width ? 1.0f : -1.0f) +
                    polyBLEP(phase, step) - polyBLEP(shifted, step) - (2.0f * width - 1.0f);
            };
            auto tri = [](double phase) -> float { return static_cast<float>(1.0 - 4.0 * std::abs(phase - 0.5)); };
            // Band-limited hard sync: phase2 (slave saw) restarts when phase1 (master) wraps.
            // Both the slave's own wrap and the reset step get a two-sample polyBLEP residual:
            // the pre-step part is added now, the post-step part on the next sample.
            auto syncSaw = [&](double slaveInc) -> float {
                slaveInc = std::clamp(slaveInc, 1e-7, .45);
                double ps = v.phase2;
                float out = float(2.0 * ps - 1.0) + v.syncCarry;
                float carry = 0.f;
                const bool reset = v.phase1 + inc >= 1.0;
                const double f = reset ? (1.0 - v.phase1) / inc : 1.0;
                if (ps + slaveInc * f >= 1.0) {
                    const double fn = (1.0 - ps) / slaveInc;
                    out -= float((1.0 - fn) * (1.0 - fn));        // h = -2
                    carry += float(fn * fn);
                    ps -= 1.0;
                }
                if (reset) {
                    const double at = std::clamp(ps + slaveInc * f, 0.0, 1.0);
                    const float h = float(-2.0 * at);
                    out += h * .5f * float((1.0 - f) * (1.0 - f));
                    carry -= h * .5f * float(f * f);
                    ps = (1.0 - f) * slaveInc;
                } else {
                    ps += slaveInc;
                }
                v.phase2 = ps - std::floor(ps);
                v.syncCarry = carry;
                return out;
            };
            float accL = 0.f, accR = 0.f, slotB = 0.f, slotC = 0.f, ringTerm = 0.f;
            for (int k = 0; k < nCopies; ++k) {
            if (uniOn) {
                auto& u = v.uni[size_t(k)];
                v.phase1 = u.phase1;
                if (synthesisType == 0) {   // WAVETABLE only uses phase1
                    v.phase2 = u.phase2; v.phase3 = u.phase3; v.phaseSub = u.phaseSub;
                    v.syncCarry = u.syncCarry; v.hyperPhase = u.hyperPhase;
                }
                const double r = lay->ratio[size_t(k)] * u.analogRatio;
                inc = std::clamp(incBase * r, 5e-8, .45);
                inc2 = std::clamp(inc2Base * r, 5e-8, .45);
            }
            const float noiseNow = nCopies > 1 ? copyNoise[size_t(k)] : voiceNoise;
            const float frameOff = lay ? lay->frame[size_t(k)] : 0.f;
            float osc = 0.0f;
            if(synthesisType == 0) switch (cfg.waveType) {
                case 0: osc = saw(v.phase1, inc); break;
                case 1: osc = pulse(v.phase1, inc, pw) * 0.85f; break;
                case 2: osc = tri(v.phase1); break;
                case 3: osc = fastSin(2.0f * PI_F * static_cast<float>(v.phase1)); break;
                case 4: {
                    const float s1 = saw(v.phase1, inc);
                    const float s2 = saw(v.phase2, std::min(0.45, inc * 1.0065));
                    const float s3 = saw(v.phase3, inc * 0.9935);
                    osc = (s1 + 0.82f * (s2 + s3)) * 0.44f;
                    v.phase2 += inc * 1.0065;
                    v.phase3 += inc * 0.9935;
                    if (v.phase2 >= 1.0) v.phase2 -= std::floor(v.phase2);
                    if (v.phase3 >= 1.0) v.phase3 -= std::floor(v.phase3);
                    break;
                }
                case 5:
                    osc = noiseNow * 0.55f;
                    break;
                case 6:
                    osc = readWavetable(cfg.wavetableIdx, v.phase1, inc, cfg.wavetableMorph + morphAdd + frameOff);   // MORPH = position in a multi-frame table
                    break;
                case 7: // hard sync (slave ratio follows OSC 2 tuning)
                    osc = syncSaw(inc * (2.0 + 0.5 * osc2Ratio));
                    break;
                case 10: { // two-operator FM with controlled index
                    const float carrier = static_cast<float>(2.0 * PI_F * v.phase1);
                    const float modulator = fastSin(2.0f*PI_F*static_cast<float>(v.phase2));
                    osc = fastSin(carrier + (1.0f + osc2Level*4.0f)*modulator) * .78f;
                    v.phase2 += std::min(.45, inc * std::max(1.0f,osc2Ratio*2.0f));
                    if (v.phase2 >= 1.0) v.phase2 -= std::floor(v.phase2);
                    break;
                }
                case 11: { // antialiased triple pulse
                    osc = (pulse(v.phase1,inc,pw) +
                           .78f*pulse(v.phase2,std::min(.45,inc*1.008),pw) +
                           .78f*pulse(v.phase3,inc*.992,pw)) * .39f;
                    v.phase2=std::fmod(v.phase2+inc*1.008,1.0);
                    v.phase3=std::fmod(v.phase3+inc*.992,1.0);
                    break;
                }
                case 12: { // ring modulation
                    osc = saw(v.phase1,inc) * fastSin(2.0f*PI_F*static_cast<float>(v.phase2));
                    v.phase2=std::fmod(v.phase2+std::min(.45,inc*osc2Ratio*1.5),1.0);
                    break;
                }
                case 13: { // vocal-formant additive oscillator, bounded harmonics
                    const float p=2.0f*PI_F*static_cast<float>(v.phase1);
                    osc = (.35f*fastSin(p)+.45f*fastSin(2*p)+.26f*fastSin(3*p)
                           +.15f*fastSin(5*p)+.10f*fastSin(7*p))*.72f;
                    break;
                }
                case 14: { // wavefolder with smooth nonlinear folding
                    const float x=1.0f+2.0f*osc2Level;
                    osc = fastSin(x*2.7f*fastSin(2.0f*PI_F*static_cast<float>(v.phase1)))*.75f;
                    break;
                }
                case 8: { // Juno style: simultaneously mix saw, PWM pulse, sub and noise
                    const float sub = pulse(v.phaseSub, inc * 0.5, 0.50f);
                    osc = analogNorm * (sawLevel * saw(v.phase1, inc) +
                        pulseLevel * pulse(v.phase1, inc, pw) +
                        subLevel * sub + noiseLevel * noiseNow);
                    break;
                }
                case 9: { // Jupiter style: same DCO + independently tunable second oscillator
                    float oscB = saw(v.phase2, inc2);
                    if (cfg.osc2Wave == 1) oscB = pulse(v.phase2, inc2, pw);
                    if (cfg.osc2Wave == 2) oscB = tri(v.phase2);
                    osc = analogNorm * (sawLevel * saw(v.phase1, inc) +
                        pulseLevel * pulse(v.phase1, inc, pw) +
                        subLevel * pulse(v.phaseSub, inc * 0.5, 0.50f) +
                        noiseLevel * noiseNow + osc2Level * oscB);
                    v.phase2 += inc2;
                    if (v.phase2 >= 1.0) v.phase2 -= std::floor(v.phase2);
                    break;
                }
                case 15: osc = .62f*fastSin(2.f*PI_F*float(v.phase1)) + .25f*fastSin(6.f*PI_F*float(v.phase1));break; // harmonic sine
                case 16: osc = .58f*saw(v.phase1,inc) + .30f*pulse(v.phase1,inc,.28f);break; // razor
                case 17: osc = fastSin(2.f*PI_F*float(v.phase1) + 1.5f*fastSin(4.f*PI_F*float(v.phase1)));break; // phase warp
                case 18: osc = .72f*fastSin(2.f*PI_F*float(v.phase1))+.22f*fastSin(8.f*PI_F*float(v.phase1));break; // organ harmonics
                case 19: osc = .55f*saw(v.phase1,inc)+.27f*fastSin(10.f*PI_F*float(v.phase1));break; // spectral saw
                case 20: osc = std::tanh(2.2f*saw(v.phase1,inc))*.66f;break; // saturated saw
                case 21: { // PWM ensemble: BLEP discontinuities, three detuned pulses
                    osc=(pulse(v.phase1,inc,pw)+.76f*pulse(v.phase2,std::min(.45,inc*1.004),pw)+
                         .76f*pulse(v.phase3,std::min(.45,inc*.996),pw))*.40f;
                    v.phase2=std::fmod(v.phase2+inc*1.004,1.);
                    v.phase3=std::fmod(v.phase3+inc*.996,1.);
                    break;
                }
                case 22: { // inharmonic bell, inharmonicity softened at high MIDI keys
                    const float p=2.f*PI_F*float(v.phase1);
                    osc=.66f*fastSin(p)+.22f*fastSin(p*2.405f)+.11f*fastSin(p*3.72f);
                    break;
                }
                case 23: { // octave/fifth organ with band limiting at high notes
                    const float p=2.f*PI_F*float(v.phase1);
                    osc=.60f*fastSin(p)+.28f*fastSin(2.f*p)+
                        (inc<.28?.15f*fastSin(3.f*p):0.f);
                    break;
                }
                case 24: { // Reese bass: twin detuned BLEP saws and sub
                    osc=.44f*saw(v.phase1,inc)+.37f*saw(v.phase2,std::min(.45,inc*1.013))+
                        .20f*pulse(v.phaseSub,inc*.5f,.5f);
                    v.phase2=std::fmod(v.phase2+inc*1.013,1.);
                    break;
                }
                case 25: { // softly modulated phase/FM glass
                    const float mod=fastSin(2.f*PI_F*float(v.phase2));
                    const float maxIndex=std::clamp((.44f/float(inc)-1.f)/2.5f-2.f,0.f,3.5f);
                    osc=.75f*fastSin(2.f*PI_F*float(v.phase1)+std::min(2.5f,maxIndex)*mod);
                    v.phase2=std::fmod(v.phase2+std::min(.44,inc*2.5),1.);
                    break;
                }
                case 26: // vocal spectral wavetable: upper harmonics reduced per mip
                    osc=readWavetable(10,v.phase1,inc)*.62f+
                        readWavetable(9,v.phase1,inc)*.38f;
                    break;
                case 27: // bright raspy sync
                    osc=syncSaw(inc*3.5)*.85f;
                    break;
                case 28: // Mip-mapped triangle ensemble
                    osc=.65f*readWavetable(1,v.phase1,inc)+
                        .24f*readWavetable(1,v.phase2,std::min(.44,inc*1.006));
                    v.phase2=std::fmod(v.phase2+std::min(.44,inc*1.006),1.);
                    break;
                case 29: case 30: { // Casio-style phase distortion; OSC2 level = DCW amount,
                    // shaped by the filter envelope like a CZ "DCW" contour.
                    const float dcw = std::clamp(osc2Level * (.25f + .75f * v.filtEnv), 0.f, 1.f);
                    const float p = float(v.phase1);
                    if (cfg.waveType == 29) {
                        // Bend the phase so a cosine becomes a saw; corner softened at high notes.
                        const float amount = dcw * std::clamp(1.f - float(incFull) * 6.f, 0.f, 1.f);   // 1x timbre
                        const float d = .5f - .47f * amount;
                        const float w = p < d ? p * (.5f / d) : .5f + (p - d) * (.5f / (1.f - d));
                        osc = -fastCos(2.f * PI_F * w) * .8f;
                    } else {
                        // Resonant PD: windowed sine at 1-8× the note, continuous at the wrap.
                        const float r = std::min(1.f + 7.f * dcw, float(.4 / std::max(inc, 1e-6)));
                        osc = ((1.f - p) * (1.f - fastCos(2.f * PI_F * r * p)) - .5f) * .9f;
                    }
                    break;
                }
                case 31: { // Triple VCO (1970s mono): VCO1 saw, VCO2 tuned by OSC2, VCO3 an octave down
                    float o2 = saw(v.phase2, inc2);
                    if (cfg.osc2Wave == 1) o2 = pulse(v.phase2, inc2, pw);
                    else if (cfg.osc2Wave == 2) o2 = tri(v.phase2);
                    const double inc3 = std::min(.45, inc * .5 * 1.0009);
                    const float o3 = saw(v.phase3, inc3);
                    const float norm = 1.f / std::max(1.f, sawLevel + osc2Level + subLevel + noiseLevel);
                    osc = norm * (sawLevel * saw(v.phase1, inc) + osc2Level * o2 + subLevel * o3 +
                                  noiseLevel * noiseNow);
                    v.phase2 += inc2; if (v.phase2 >= 1.0) v.phase2 -= std::floor(v.phase2);
                    v.phase3 += inc3; if (v.phase3 >= 1.0) v.phase3 -= std::floor(v.phase3);
                    break;
                }
                case 32: { // Sync sweep: the filter envelope sweeps the slave up to 3 octaves (poly-mod)
                    const double ratio = std::clamp(double(osc2Ratio) * std::exp2(double(osc2Level) * 3.0 * v.filtEnv), 1.0, 16.0);
                    osc = syncSaw(inc * ratio) * .85f;
                    break;
                }
                case 33: { // Hypersaw: seven band-limited saws
                    float sum = saw(v.phase1, inc);
                    for (size_t k = 0; k < 6; ++k) {
                        const double ik = std::min(.45, inc * hyperRatio[k]);
                        sum += .72f * saw(v.hyperPhase[k], ik);
                        v.hyperPhase[k] += ik; if (v.hyperPhase[k] >= 1.0) v.hyperPhase[k] -= std::floor(v.hyperPhase[k]);
                    }
                    osc = sum * .30f;
                    break;
                }
                case 34: // Pink noise (Kellet economy filter, updated once per output sample)
                    osc = pinkNow;
                    break;
                case 35: { // 8-bit pulse: duty quantised to 12.5 / 25 / 50 / 75 %
                    static constexpr float duties[4] = {.125f, .25f, .5f, .75f};
                    osc = pulse(v.phase1, inc, duties[std::clamp(int(basePW * 4.f), 0, 3)]) * .7f;
                    break;
                }
                default: osc = fastSin(2.0f * PI_F * static_cast<float>(v.phase1)); break;
            }
            if (synthesisType == 2 && !wtBank.empty()) {
                const int index=std::clamp(cfg.wavetableIdx,0,int(wtBank.size())-1);
                const int next=(index+1)%int(wtBank.size());
                const float morph=std::clamp(cfg.wavetableMorph+(wheelCustom?wheel:0.f)*cfg.wheelWtMorph+morphAdd,0.f,1.f);
                // A multi-frame table (imported Vital / Surge table) is scanned by MORPH; a
                // factory single-frame table keeps its morph towards the next table.
                if (wtSpecNow) {
                    // v39: the voice's prepared cycle (+ the phase distortion, if any).
                    float win = 1.f;
                    float p;
                    if (wtDistType > 0) p = wtspec::distortPhase(wtDistType, wtdP, wtOrigin, float(v.phase1), win) * float(SYNTH_WAVETABLE_SIZE);
                    else p = float(v.phase1 * double(SYNTH_WAVETABLE_SIZE));
                    const int i0 = std::min(int(p), SYNTH_WAVETABLE_SIZE - 1);
                    const float fr = p - float(i0);
                    const float* B = wtMode == 1 ? wtCopyBuffer(vIdx, k, v.wtsCur) : wtsBuffer(vIdx, v.wtsCur);
                    float val = B[i0] + (B[i0 + 1] - B[i0]) * fr;
                    if (v.wtsT < 1.f) {
                        const float* A = wtMode == 1 ? wtCopyBuffer(vIdx, k, 1 - v.wtsCur) : wtsBuffer(vIdx, 1 - v.wtsCur);
                        const float va = A[i0] + (A[i0 + 1] - A[i0]) * fr;
                        val = va + (val - va) * v.wtsT;
                    }
                    osc = val * win;
                } else if (!wtFxOn) {
                    osc = wtBank[size_t(index)].frameCount()>1
                        ? readWavetable(index,v.phase1,inc,morph+frameOff)
                        : readWavetable(index,v.phase1,inc)*(1.f-morph)+readWavetable(next,v.phase1,inc)*morph;
                } else {
                    // FRAMES spread (each copy reads its own frame) with a phase distortion.
                    float win = 1.f;
                    const double ph = wtspec::distortPhase(wtDistType, wtdP, wtOrigin, float(v.phase1), win);
                    const double st = inc * double(wtSpeed);
                    osc = win * (wtBank[size_t(index)].frameCount()>1
                        ? readWavetable(index,ph,st,morph+frameOff)
                        : readWavetable(index,ph,st)*(1.f-morph)+readWavetable(next,ph,st)*morph);
                }
            }
            if (slotsOn && k == uniCentre) {
                // OSC B / C follow the centre copy (sync, ring) at the note's own pitch.
                const bool syncReset = v.phase1 + incBase >= 1.0;
                slotC = modelC ? renderSlot(1, v, incBase, 0.f, syncReset, voiceNoise) : 0.f;
                slotB = modelB ? renderSlot(0, v, incBase, fmCB * slotC, syncReset, voiceNoise) : 0.f;
                ringTerm = ringAB * osc * slotB * 1.4f;
            }
            v.phase1 += inc;
            if (v.phase1 >= 1.0) v.phase1 -= std::floor(v.phase1);
            v.phaseSub += inc * 0.5;
            if (v.phaseSub >= 1.0) v.phaseSub -= std::floor(v.phaseSub);
            if (uniOn) {
                auto& u = v.uni[size_t(k)];
                u.phase1 = v.phase1;
                if (synthesisType == 0) {
                    u.phase2 = v.phase2; u.phase3 = v.phase3; u.phaseSub = v.phaseSub;
                    u.syncCarry = v.syncCarry; u.hyperPhase = v.hyperPhase;
                }
                accL += osc * lay->gainL[size_t(k)];
                accR += osc * lay->gainR[size_t(k)];
            } else {
                accL = accR = osc;
            }
            }   // copies
            inc = incBase; inc2 = inc2Base;
            // v38 mixer: OSC A + OSC B + OSC C + ring A x B; OSC C can phase-modulate OSC B.
            if (slotsOn) {
                accL = (accL * levelA + slotB * levelB + slotC * levelC + ringTerm) * mixNorm;
                accR = stereoNow ? (accR * levelA + slotB * levelB + slotC * levelC + ringTerm) * mixNorm : accL;
            } else if (levelA < .999f) {
                accL *= levelA; accR *= levelA;
            }
            oscOs[os] = accL;
            oscOsR[os] = accR;
            }
            const double inc = incFull;
            const float osc = v.osDecimator.process(oscOs[0], oscOs[1]);
            const float oscR = stereoNow ? v.osDecimatorR.process(oscOsR[0], oscOsR[1]) : osc;

            // Per-note filter: recalculate expensive frequency coefficients at 1/16th
            // audio rate; run the actual filter at full sample rate.
            if (controlTick) {
                const float keyRatio = std::exp2((v.playedKey - 60) *
                    (cfg.filterKeyTrack / 12.0f));
                const float envRatio = std::exp2(std::clamp(vmv ? vmv->filtEnv : cfg.filterEnvAmt,
                    -1.0f, 1.0f) * 5.0f * v.filtEnv);
                const float velRatio = 1.0f + cfg.velToCutoff * v.velNorm * 2.0f;
                const float cutoff = std::clamp((mainCutoff + filterLfo) *
                    envRatio * velRatio * keyRatio * v.cutoffSpread * v.modCutMul, 30.0f, maxCutoff);
                v.cutoffSmooth = std::clamp(cutoff + smooth * (v.cutoffSmooth - cutoff), 30.0f, maxCutoff);
                v38::filterCoefs(v.f1c, filterType, v.cutoffSmooth, vmv ? vmv->res : cfg.resonanceQ, sr);
                for (auto& st : v.f1.lad) if (std::abs(st) < 1e-20f) st = 0.f;
                if (stereoNow) for (auto& st : v.f1R.lad) if (std::abs(st) < 1e-20f) st = 0.f;
                if (f2On) {
                    // FILTER 2: own cutoff, envelope amount and key tracking; shares the
                    // filter contour, velocity, LFO and modulation of FILTER 1.
                    const float key2 = std::exp2((v.playedKey - 60) * (cfg.filter2KeyTrack / 12.0f));
                    const float env2 = std::exp2(std::clamp(vmv ? vmv->filt2Env : cfg.filter2EnvAmt, -1.f, 1.f) * 5.f * v.filtEnv);
                    const float cut2 = std::clamp(((vmv ? mainCutoff2 * vmv->cut2Mul : mainCutoff2) + filterLfo) * env2 * velRatio * key2 * v.cutoffSpread * v.modCutMul,
                                                  30.f, maxCutoff);
                    v.cutoff2Smooth = std::clamp(cut2 + smooth * (v.cutoff2Smooth - cut2), 30.f, maxCutoff);
                    v38::filterCoefs(v.f2c, filter2Type, v.cutoff2Smooth, vmv ? vmv->res2 : cfg.resonance2Q, sr);
                    for (auto& st : v.f2.lad) if (std::abs(st) < 1e-20f) st = 0.f;
                    if (stereoNow) for (auto& st : v.f2R.lad) if (std::abs(st) < 1e-20f) st = 0.f;
                }
            }

            // One-pole high-pass (pre-VCF), drive, FILTER 1 -> WAVESHAPER -> FILTER 2
            // (serie, Surge's default) or FILTER 1 + FILTER 2 -> WAVESHAPER (paralelo).
            // v39: with a stereo unison spread the block runs once per channel (shared coefficients).
            auto chain = [&](float x, v38::FilterState& s1, v38::FilterState& s2, float& hpState, float& dcState) -> float {
                hpState = (1.0f - hpAlpha) * x + hpAlpha * hpState;
                float input = x - hpState;
                if (driveAmount > 0.001f) input = fastTanh(input * driveGain) * driveNorm;
                auto shape = [&](float y0) {
                    if (shaperType == 0) return y0;
                    const float y = v38::shaperRaw(shaperType, y0 * shGain, shaperDrive) * shNorm;
                    dcState += dcCoef * (y - dcState);     // DC blocker (RECT / ASYM / FUZZ)
                    return y - dcState;
                };
                float filtered;
                if (parallel) {
                    filtered = shape(.6f * (v38::filterProcess(s1, v.f1c, filterType, input) +
                                            v38::filterProcess(s2, v.f2c, filter2Type, input)));
                } else {
                    filtered = shape(v38::filterProcess(s1, v.f1c, filterType, input));
                    if (f2On) filtered = v38::filterProcess(s2, v.f2c, filter2Type, filtered);
                }
                return filtered;
            };
            const float filtered = chain(osc, v.f1, v.f2, v.highpassState, v.shDc);
            float amp = filtered * v.env * v.velGain * v.unisonScale * layerGain * ampLfo * v.modAmpMul;
            float ampR = amp;
            if (stereoNow) {
                const float filteredR = chain(oscR, v.f1R, v.f2R, v.highpassStateR, v.shDcR);
                ampR = filteredR * v.env * v.velGain * v.unisonScale * layerGain * ampLfo * v.modAmpMul;
            }

            // Attack transient (PCM-style partial, procedural): added after the filter and
            // outside the amplitude contour, so a slow pad keeps an immediate attack.
            if (v.transEnv > 1e-4f) {
                const float e = v.transEnv;
                const double tp = v.transPhase;
                auto partial = [&](double ratio) -> float {
                    if (inc * ratio > .45) return 0.f;
                    const double ph = tp * ratio;
                    return fastSin(2.f * PI_F * float(ph - std::floor(ph)));
                };
                auto bandNoise = [&](float coef) -> float {
                    // Chamberlin band-pass, q = 0.6
                    const float in = lcgFloat(v.noiseSeed);
                    v.transBp1 += coef * v.transBp2;
                    const float hp = in - v.transBp1 - .6f * v.transBp2;
                    v.transBp2 += coef * hp;
                    return v.transBp2;
                };
                float t = 0.f;
                switch (transientType) {
                    case 0: t = bandNoise(noiseBandCoef) * 1.6f * e; break;                         // BREATH
                    case 1: t = partial(1.0) * e + .5f * partial(3.93) * e * e + .25f * partial(9.6) * e * e * e; break; // MALLET
                    case 2: {                                                                         // PLUCK
                        v.transLp += noiseLowCoef * (lcgFloat(v.noiseSeed) - v.transLp);
                        t = (.7f * v.transLp * e + .5f * partial(1.0)) * e;
                        break;
                    }
                    case 3: t = (bandNoise(std::min(.95f, 2.f * PI_F * float(inc) * 3.f)) * 1.4f + .4f * partial(2.0)) * e * e; break; // CHIFF
                    case 4: { const float w = lcgFloat(v.noiseSeed); t = (w - v.transLp) * e * e; v.transLp = w; break; } // CLICK
                    case 5: t = (.7f * partial(2.76) + .45f * partial(5.40) * e + .3f * partial(8.93) * e) * e; break;    // GLASS
                    case 6: t = bandNoise(std::min(.95f, 2.f * PI_F * float(inc) * 2.f)) * 2.f * e * (1.f - e) * 4.f; break; // BOW
                    case 7: t = fastSin(2.f * PI_F * float(tp - std::floor(tp)) + 5.f * e * partial(3.5)) * e; break;   // SPIT (FM)
                    default: break;
                }
                v.transEnv *= transDecayCoef;
                v.transPhase += inc;
                const float tAdd = t * transientLevel * v.velGain * v.unisonScale * layerGain * ampLfo;
                amp += tAdd;
                ampR += tAdd;
            }
            if (v.fastRelease) {
                v.killFade -= killStep;
                if (v.killFade <= 0.f) { v.killFade = 0.f; v.active = false; }
                amp *= v.killFade;
                ampR *= v.killFade;
            }
            const float outL=amp*v.panGainL;
            const float outR=ampR*v.panGainR;
            v.lastOutputL=outL;
            v.lastOutputR=outR;
            sumL += outL;
            sumR += outR;
            if(v.stealFrames>0){
                const float tail=float(v.stealFrames)/float(std::max(1,v.stealTotal));
                sumL+=v.stealCarryL*tail;
                sumR+=v.stealCarryR*tail;
                --v.stealFrames;
            }
        }
        mixL[n] += sumL;
        mixR[n] += sumR;
    }
    if(lfo){lfo->phaseAccum=lfoPhase;lfo->currentVal=lastLfoValue;}
}

void StageSynthModule::init(float sr) {
    initFastMath();   // v32.4: build the sine table off the audio thread
    sr_ = (sr > 8000.0f) ? sr : 48000.0f;
    {   // v39: MT-32 emulators run at the host rate: maintainEngines() rebuilds them.
        std::lock_guard<std::mutex> lock(mt32Mutex_);
        for (size_t l = 0; l < mt32Owner_.size(); ++l) {
            mt32Live_[l].store(nullptr, std::memory_order_release);
            if (mt32Owner_[l]) mt32Retired_.push_back({std::move(mt32Owner_[l]), audioEpoch_.now()});
            mt32Owner_[l].reset();
            wtCopyLive_[l].store(nullptr, std::memory_order_release);
            if (wtCopyOwner_[l]) wtCopyRetired_.push_back({std::move(wtCopyOwner_[l]), audioEpoch_.now()});
            wtCopyOwner_[l].reset();
            d50Live_[l].store(nullptr, std::memory_order_release);
            if (d50Owner_[l]) d50Retired_.push_back({std::move(d50Owner_[l]), audioEpoch_.now()});
            d50Owner_[l].reset();
        }
    }
    Dx7LayerEngine::initTables(sr_);
    for (auto& l : layers) l.init(sr_);
    for (auto& fx : layerInsertDSP) fx.init(sr_);
    insertTailActive_.fill(false);insertSilentFrames_.fill(0);
    // Prepared outside the callback for up to 8192 frames per audio block.
    bufL_.assign(8192, 0.0f);
    masterRamp_.assign(8192, 0.0f);
    bufR_.assign(8192, 0.0f);
    generateDefaultWavetables();
    loadBuiltInSynthPreset(synthPresetId);
}

namespace {
namespace {
// In-place radix-2 FFT (inverse when `inverse`), N a power of two. Control thread only.
void wtFft(std::vector<std::complex<double>>& a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2.0 : -2.0) * 3.14159265358979323846 / double(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl;
            }
        }
    }
    if (inverse) for (auto& x : a) x /= double(n);
}
WavetableMips mipsOfFrame(const std::array<float, SYNTH_WAVETABLE_SIZE>& frame, wtspec::Spectrum* spectrum) {
    constexpr int N = SYNTH_WAVETABLE_SIZE;
    std::vector<std::complex<double>> spec(N), work(N);
    for (int n = 0; n < N; ++n) spec[size_t(n)] = frame[size_t(n)];
    wtFft(spec, false);
    if (spectrum) wtspec::spectrumFromDft(spec.data(), *spectrum);
    WavetableMips out{};
    for (int level = 0; level < SYNTH_WT_MIPS; ++level) {
        const int harmonics = std::max(1, (N / 2) >> level);
        std::fill(work.begin(), work.end(), std::complex<double>(0.0));
        work[0] = spec[0];
        for (int k = 1; k <= harmonics && k < N / 2; ++k) { work[size_t(k)] = spec[size_t(k)]; work[size_t(N - k)] = spec[size_t(N - k)]; }
        if (harmonics >= N / 2) work[size_t(N / 2)] = spec[size_t(N / 2)];
        wtFft(work, true);
        for (int n = 0; n < N; ++n) out[size_t(level)][size_t(n)] = float(work[size_t(n)].real());
    }
    return out;
}
}
// Band-limited mips for every frame (FFT: an imported 64-frame table builds in a few ms).
void buildWavetableMip(Wavetable& wt){
    auto mips = std::make_shared<std::vector<WavetableMips>>();
    auto spectra = std::make_shared<std::vector<wtspec::Spectrum>>(1 + wt.extraFrames.size());
    mips->reserve(1 + wt.extraFrames.size());
    mips->push_back(mipsOfFrame(wt.data, &(*spectra)[0]));
    for (size_t i = 0; i < wt.extraFrames.size(); ++i) mips->push_back(mipsOfFrame(wt.extraFrames[i], &(*spectra)[i + 1]));
    wt.mips = std::move(mips);
    wt.spectra = std::move(spectra);
}
}
void StageSynthModule::generateDefaultWavetables() {
    std::lock_guard<std::mutex> lock(wtMutex);
    wavetableBank.clear();
    // First six IDs remain compatible with old user programs; additional spectra
    // enable new morphing sounds with up to 64 harmonics per table.
    const char* names[] = {"Sine","Triangle","Square","Saw","Organ","Bell",
        "Warm Pulse","Shimmer","Glass","Vowel A","Vowel O","Metal",
        "Analog Formant","Hollow","Octave","Bright Strings","Soft Reed",
        "Lunar","Crystal","Nasal","Spectrum","Fifth","Harmonic","Motion",
        "Vox Bloom","PWM Silk","Celesta","Reese Spectrum","Reed Brass","Digital Choir",
        "Sparkle","Reso Motion","Glass Reed","Soft Mallet","Aero Pad","Acid Formant",
        // v31: pulse widths, voices and keys for the LA hybrid and vintage designs.
        "Pulse 25","Pulse 12","Choir Ahh","Choir Ooh","Clav","Harpsichord",
        "Vibes","Breath Flute","Digital Bass","E-Piano Tine","Nasal Brass","Hollow Square"};
    constexpr int kFactoryTables = 48;
    for(int shape=0;shape<kFactoryTables;shape++){
        Wavetable wt;wt.name=names[shape];
        for(int n=0;n<SYNTH_WAVETABLE_SIZE;n++){
            const float ph=2.f*PI_F*float(n)/SYNTH_WAVETABLE_SIZE;
            float value=0.f;
            for(int h=1;h<=64;h++){
                float gain=0.f;
                const float x=float(h);
                switch(shape){
                    case 0: gain=h==1?1.f:0.f;break;
                    case 1: gain=h%2?((h%4==1?1.f:-1.f)/(x*x)):0.f;break;
                    case 2: gain=h%2?1.f/x:0.f;break;
                    case 3: gain=(h%2?1.f:-1.f)/x;break;
                    case 4: gain=h==1?.70f:h==3?.32f:h==5?.22f:h==7?.12f:0.f;break;
                    case 5: gain=h==1?.65f:h==3?.25f:h==6?.40f:h==9?.16f:0.f;break;
                    case 6: gain=h%2?1.f/std::pow(x,1.3f):.06f/x;break;
                    case 7: gain=.85f/x*std::sin(x*.87f);break;
                    case 8: gain=h==1?.62f:h==4?.28f:h==8?.24f:h==11?.14f:0.f;break;
                    case 9: gain=std::exp(-std::pow((x-5.f)/2.4f,2.f))*.28f+.36f/x;break;
                    case 10: gain=std::exp(-std::pow((x-3.f)/1.7f,2.f))*.36f+.33f/x;break;
                    case 11: gain=h%3==0?.7f/x:.16f/x;break;
                    case 12: gain=std::exp(-std::pow((x-9.f)/4.f,2.f))*.13f+.3f/x;break;
                    case 13: gain=h%2?.45f/x:.11f/x;break;
                    case 14: gain=h==1?.63f:h==2?.48f:h==4?.26f:0.f;break;
                    case 15: gain=.75f/x*(1.f+.5f*std::sin(x*.61f));break;
                    case 16: gain=.9f/(x*x*.6f+1.f);break;
                    case 17: gain=.7f/x*std::cos(x*.31f);break;
                    case 18: gain=h==1?.46f:h==5?.40f:h==10?.22f:h==13?.15f:0.f;break;
                    case 19: gain=std::exp(-std::pow((x-7.f)/3.f,2.f))*.26f+.2f/x;break;
                    case 20: gain=(h%5<2?1.f:-1.f)*.67f/x;break;
                    case 21: gain=h==1?.57f:h==3?.26f:h==5?.36f:0.f;break;
                    case 22: gain=.73f/x*(1.f+.36f*std::sin(x*1.73f));break;
                    case 23: gain=.85f/x*std::sin(x*.37f+.5f);break;
                    case 24: gain=.7f*std::exp(-std::pow((x-3.f)/2.2f,2.f))+.2f/x;break;
                    case 25: gain=h%2?.73f/std::pow(x,1.2f):.04f/x;break;
                    case 26: gain=h==1?.85f:h==4?.35f:h==9?.22f:0.f;break;
                    case 27: gain=.7f/x*(1.f+.4f*std::cos(x*.33f));break;
                    case 28: gain=.78f/(x*.35f+1.f)*std::sin(x*.71f);break;
                    case 29: gain=h%3==1?.75f/x:.15f/x;break;
                    case 30: gain=h==1?.65f:h==5?.3f:h==11?.21f:0.f;break;
                    case 31: gain=std::exp(-std::pow((x-9.f)/4.f,2.f))*.25f+.2f/x;break;
                    case 32: gain=.85f/x*std::cos(x*.43f);break;
                    case 33: gain=h==1?.8f:h==2?.25f:h==6?.17f:0.f;break;
                    case 34: gain=.45f/x+.25f*std::exp(-std::pow((x-4.f)/3.f,2.f));break;
                    case 35: gain=h%3==0?.66f/x:.13f/x;break;
                    case 36: gain=std::sin(PI_F*x*.25f)/x;break;
                    case 37: gain=std::sin(PI_F*x*.125f)/x;break;
                    case 38: gain=.5f*std::exp(-std::pow((x-5.f)/1.5f,2.f))+.35f*std::exp(-std::pow((x-9.f)/2.f,2.f))
                                 +.12f*std::exp(-std::pow((x-19.f)/3.f,2.f))+.15f/x;break;
                    case 39: gain=.6f*std::exp(-std::pow((x-3.f)/1.2f,2.f))+.2f*std::exp(-std::pow((x-6.5f)/1.5f,2.f))+.08f/x;break;
                    case 40: gain=1.6f/x*std::abs(std::sin(PI_F*x*.17f));break;
                    case 41: gain=.8f*std::abs(std::sin(PI_F*x*.09f))/std::sqrt(x);break;
                    case 42: gain=h==1?.8f:h==4?.35f:h==10?.15f:0.f;break;
                    case 43: gain=h==1?.9f:h==2?.12f:h==3?.08f:.02f/x;break;
                    case 44: gain=h==1?.8f:h==2?.6f:h==3?.3f:h==4?.1f:0.f;break;
                    case 45: gain=h==1?.85f:h==2?.25f:h==7?.18f:h==14?.1f:0.f;break;
                    case 46: gain=.5f*std::exp(-std::pow((x-8.f)/3.f,2.f))+.45f/x;break;
                    case 47: gain=h%2?(h==3?.2f:1.f)/std::pow(x,.8f):0.f;break;
                    default: gain=0.f;break;
                }
                value+=gain*std::sin(ph*h);
            }
            wt.data[n]=value;
        }
        float peak=.001f;for(float v:wt.data)peak=std::max(peak,std::abs(v));
        for(float& v:wt.data)v*=.85f/peak;
        buildWavetableMip(wt);
        wavetableBank.push_back(std::move(wt));
    }
    for (const auto& user : userTables_)
        if (wavetableBank.size() < size_t(SYNTH_WT_MAX_TABLES)) wavetableBank.push_back(user);
    wavetables_.publish(std::make_shared<const std::vector<Wavetable>>(wavetableBank));
}

void StageSynthModule::addWavetable(const Wavetable& wt) {
    Wavetable prepared=wt;
    buildWavetableMip(prepared);
    std::lock_guard<std::mutex> lock(wtMutex);
    if (wavetableBank.size()<size_t(SYNTH_WT_MAX_TABLES)){
        userTables_.push_back(prepared);
        wavetableBank.push_back(std::move(prepared));
        wavetables_.publish(std::make_shared<const std::vector<Wavetable>>(wavetableBank));
    }
}

void StageSynthModule::clearWavetables() {
    std::lock_guard<std::mutex> lock(wtMutex);
    wavetableBank.clear();
    userTables_.clear();
    wavetables_.publish(std::make_shared<const std::vector<Wavetable>>(wavetableBank));
}

void StageSynthModule::setLFO(int idx, const SynthLFO& lfo) {
    if (idx >= 0 && idx < SYNTH_NUM_LFOS) lfos[idx] = lfo;
}

void StageSynthModule::setEnvelope(int idx, const SynthEnvelope& env) {
    if (idx >= 0 && idx < SYNTH_NUM_ENVS) envelopes[idx] = env;
}

void StageSynthModule::updateLFOsAndEnvs(unsigned int numFrames, float sr) {
    for (auto& lfo : lfos) {
        if (!lfo.enabled) { lfo.currentVal = 0.0f; continue; }
        lfo.phaseAccum += (std::clamp(lfo.rateHz, 0.05f, 30.0f) / sr) * numFrames;
        lfo.phaseAccum -= std::floor(lfo.phaseAccum);
        const float p = static_cast<float>(lfo.phaseAccum);
        float val = std::sin(2.0f * PI_F * p);
        if (lfo.waveType == 1) val = 1.0f - 4.0f * std::abs(p - 0.5f);
        if (lfo.waveType == 2) val = 2.0f * p - 1.0f;
        if (lfo.waveType == 3) val = p < 0.5f ? 1.0f : -1.0f;
        lfo.currentVal = val * std::clamp(lfo.depth, 0.0f, 1.0f);
    }
}

// V15 original 256-program factory: 16 distinct sound families x 16 variations.
// Every patch is generated from scratch and may use 1-4 truly independent layers.
void StageSynthModule::loadBuiltInSynthPreset(int presetId) {
    synthPresetId = std::clamp(presetId,1,SYNTH_FACTORY_PRESET_COUNT);
    const int family=(synthPresetId-1)/16;
    const int variation=(synthPresetId-1)%16;
    const float tone=float(variation)/15.f;
    const int activeLayers=1+(variation%4);
    synthMasterVol=.82f;
    synthMacroCutoff=1.f;
    synthWheelGlobalCutoff=0.f;synthWheelGlobalAmpDb=0.f;synthOutGainDb=0.f;
    // Lead family uses each layer's mono/legato and portamento settings.
    // Other families retain the global polyphonic master behavior.
    synthVoiceMaster=(family!=4);
    synthVoiceMode=0;
    synthPortamentoEnabled=false;
    synthPortamento=0.f;
    synthGlideMode=1;
    synthSlide=0.f;
    seqPhase_.fill(0.0);seqAmp_.fill(1.f);
    for(int layer=0;layer<4;layer++){
        auto& c=layers[layer].cfg;
        c=SynthLayerConfig{};
        c.enabled=layer<activeLayers;
        auto& lfo=lfos[layer];
        lfo=SynthLFO{}; // never inherit the previous patch's modulation phase/routing
        lfo.enabled=c.enabled && ((family+variation+layer)%5==0);
        lfo.waveType=(family+layer)%3;
        lfo.rateHz=0.20f+float((family+variation+layer*3)%17)*.21f;
        lfo.depth=.28f+float((variation+layer)%5)*.09f;
        lfo.destPitch=((family+layer)%4==0)?22:0;
        lfo.destCutoff=((family+layer)%3==1)?(240+60*layer):0;
        lfo.destVolume=((family+layer)%7==2)?.11f:0.f;
        lfo.destPan=((family+layer)%7==4)?.17f:0.f;
        lfo.phaseAccum=double(layer)*.125;

        c.volume=std::clamp((.72f-.10f*layer)/std::sqrt(float(activeLayers)),.20f,.85f);
        c.pan=layer%2 ? (.18f+.15f*tone) : (-.18f-.15f*tone);
        if(activeLayers==1)c.pan=0.f;
        c.detuneCents=(layer%2?1.f:-1.f)*(3.f+float(variation%7)*1.5f);
        c.cutoffHz=std::clamp(900.f+float((variation*773+layer*1193+family*283)%11000),200.f,15000.f);
        c.resonanceQ=.78f+.12f*float((variation+layer)%8);
        c.filterEnvAmt=.10f+.06f*float((variation+layer)%7);
        c.velToAmp=1.f;c.highpassHz=20.f;
        c.unisonVoices=(family==4||family==10)?2:1;
        c.unisonDetune=8.f+variation*1.25f;
        c.unisonSpread=.42f+.18f*tone;
        c.phaseOffset=float((variation*3+layer)%13)/13.f;
        c.attackSec=.004f+.001f*layer;
        c.decaySec=.7f;c.sustainLevel=.7f;c.releaseSec=.45f;
        // Deliberate oscillator and spectral differences even inside one family.
        // Factory performance routes are deliberately useful at any CC1 position;
        // independent layer targets produce filter plucks, evolving pads and leads.
        c.wheelVibratoCents=(family==4||family==14)?(15.f+variation*3.f):30.f;
        c.wheelMode=(family==4||family==14)?0:2; // custom routes + familiar vibrato where applicable
        c.wheelVibratoRateHz=4.2f+.19f*(variation%12);
        c.wheelCutoffOctaves=(family==13 || family==2)?(-3.f+.18f*variation):
            (family==0||family==1||family==8||family==9||family==14)?(1.2f+layer*.3f):0.f;
        c.wheelAmpDb=(family==13 && layer==0)?-5.f:(family==8?3.f:0.f);
        c.wheelWtMorph=(family==8||family==9||family==14)?(.35f+.08f*(layer%3)):0.f;
        c.waveType=(variation+layer)%2?8:9;
        c.pulseWidth=.30f+.03f*float((variation+layer)%9);
        c.pwmDepth=.08f+.015f*(variation%10);
        c.pwmRateHz=.21f+.06f*((variation+layer)%10);
        c.sawLevel=.48f+.025f*(variation%10);
        c.pulseLevel=.37f;c.subLevel=.13f;
        c.osc2Level=.2f+.035f*(variation%8);
        c.osc2Detune=5.f+float(variation)*.9f;
        c.wavetableIdx=(variation*3+layer*5+family)%24;
        c.wavetableMorph=.10f+.052f*float((variation+layer)%16);
        c.fmIndex=.7f+.19f*variation+.24f*layer;
        c.fmRatio=.5f+.37f*float((variation+layer*3)%12);
        for(int effect=0;effect<5;effect++){
            auto& f=c.insertFx[effect];
            f.enabled=false;
            f.rateHz=.16f+.075f*float((variation+layer+effect)%15);
            f.depth=.26f+.043f*float((variation+effect)%13);
            f.mix=.14f+.018f*float((variation+layer)%11);
            f.feedback=(effect==4?.25f:.075f)+.013f*float((variation+effect)%8);
            f.timeMs=105.f+16.f*float((variation+layer*2)%18);
        }
        if(!c.enabled)continue;
        switch(family){
          case 0: // warm DCO pads, first chorus algorithm
          case 1: // ensemble strings, second chorus algorithm
            c.waveType=family==0?8:9;
            c.attackSec=.10f+.16f*tone+layer*.035f;
            c.decaySec=1.2f+.35f*tone;c.sustainLevel=.80f;
            c.releaseSec=1.3f+2.1f*tone;
            c.cutoffHz=1300.f+tone*5000.f+layer*480.f;
            c.insertFx[family==0?0:1].enabled=true;
            c.insertFx[family==0?0:1].mix=.29f+.13f*tone;
            c.insertFx[family==0?0:1].depth=.40f+.40f*tone;
            if(variation%5==0)c.insertFx[4].enabled=true;
            break;
          case 2: // playable analog poly keys
            c.waveType=(variation%3==0)?1:9;
            c.attackSec=.003f;c.decaySec=.24f+.5f*tone;
            c.sustainLevel=.32f+.35f*tone;c.releaseSec=.3f+.35f*tone;
            c.cutoffHz=1600.f+8400.f*tone;
            c.insertFx[variation%2].enabled=true;
            break;
          case 3: // filter-swept dual VCO brass
            c.waveType=9;c.osc2Level=.5f;
            c.cutoffHz=630.f+2000.f*tone;
            c.filterEnvAmt=.65f+.3f*tone;
            c.filtDecaySec=.12f+.48f*tone;
            c.attackSec=.014f;c.sustainLevel=.54f;
            c.insertFx[2+(variation%2)].enabled=variation%3==0;
            break;
          case 4: // mono/legato stage leads
            c.waveType=(variation%3==0)?7:((variation%3==1)?9:14);
            c.attackSec=.002f;c.sustainLevel=.8f;
            c.cutoffHz=1600.f+10000.f*tone;c.releaseSec=.13f+.2f*tone;
            c.drive=.05f+.25f*tone;
            c.voiceMode=1;c.portamentoEnabled=variation%2==0;
            c.portamento=.035f+.23f*tone;
            c.insertFx[(variation%2)?3:2].enabled=true;
            break;
          case 5: // bold sub bass sounds
            c.waveType=variation%3==0?11:8;
            c.octave=layer==0?-1:0;
            c.subLevel=.6f;c.osc2Level=.08f;
            c.cutoffHz=260.f+2400.f*tone;
            c.attackSec=.002f;c.decaySec=.12f+.5f*tone;
            c.sustainLevel=.42f+.28f*tone;c.releaseSec=.1f+.17f*tone;
            c.insertFx[2].enabled=variation%4==0;
            break;
          case 6: // electric FM / struck key
          case 7: // FM metallic bells
            c.synthesisType=1;c.waveType=10;
            c.fmRatio=family==6?(.5f+.5f*(variation%8)):(1.3f+.71f*(variation%11));
            c.fmIndex=.75f+.4f*(variation%9);
            c.attackSec=.002f;c.decaySec=.24f+.11f*(variation%9);
            c.sustainLevel=family==6?.32f:.07f;c.releaseSec=.6f+.22f*layer;
            c.cutoffHz=3000.f+float(variation)*530.f;
            if(variation%4==0)c.insertFx[4].enabled=true;
            break;
          case 8: // airy scanned wavetable pads
          case 9: // morphing digital motion
            c.synthesisType=2;c.waveType=6;
            c.wavetableIdx=(4+variation+layer*3+family)%24;
            c.wavetableMorph=.05f+.057f*float(variation);
            c.attackSec=.14f+tone*.6f;c.decaySec=1.5f;
            c.sustainLevel=.84f;c.releaseSec=1.7f+2.f*tone;
            c.cutoffHz=2000.f+6800.f*tone;
            c.insertFx[family==8?1:3].enabled=true;
            c.insertFx[4].enabled=variation%3==0;
            break;
          case 10: // step-sequenced saws
          case 11: // bass sequencers
          case 12: // sequenced poly textures
            c.synthesisType=family==12?2:0;
            c.waveType=family==11?8:4;
            c.seqEnabled=layer<=1;c.seqBpm=85.f+variation*9.f;
            c.seqSteps=variation%3==0?12:16;
            c.seqGate=.32f+.03f*(variation%12);
            for(int step=0;step<16;step++){
                const int pattern[8]={0,3,7,12,10,7,5,2};
                c.seqNotes[step]=((step+variation)%11==9)?99:pattern[(step+variation*3+layer)%8]-((family==11)?12:0);
            }
            c.attackSec=.003f;c.releaseSec=.11f+.02f*(variation%6);
            c.cutoffHz=900.f+variation*650.f;
            c.insertFx[4].enabled=true;
            c.insertFx[4].mix=.12f;c.insertFx[4].feedback=.20f;
            break;
          case 13: // snappy keys & plucks
            c.synthesisType=variation%3==0?2:0;
            c.waveType=variation%2?1:6;
            c.attackSec=.002f;c.decaySec=.11f+.07f*(variation%8);
            c.sustainLevel=.1f+.04f*(variation%4);c.releaseSec=.18f+.07f*(variation%6);
            c.cutoffHz=2600.f+variation*640.f;
            if(variation%2)c.insertFx[0].enabled=true;
            break;
          case 14: // evolving, expressive wavetable leads
            c.synthesisType=2;c.waveType=6;
            c.wavetableIdx=(variation*2+layer*5+8)%24;
            c.wavetableMorph=.12f+tone*.84f;
            c.attackSec=.005f;c.releaseSec=.22f+tone*.5f;
            c.cutoffHz=2000.f+8500.f*tone;
            c.insertFx[2+(variation%2)].enabled=true;
            break;
          default: // cinematic hybrid stacks
            c.synthesisType=layer%3==0?2:layer%3==1?1:0;
            c.waveType=layer%2?10:8;
            c.attackSec=layer==0?.006f:.15f+tone*.5f;
            c.releaseSec=1.f+tone*3.f;
            c.cutoffHz=1600.f+tone*8000.f;
            c.insertFx[layer%2].enabled=true;
            if(variation%3==0)c.insertFx[4].enabled=true;
            break;
        }
    }
    for(auto& layer:layers){layer.heldKeys.clear();layer.reset();}
    for(auto& fx:layerInsertDSP)fx.reset();
    insertTailActive_.fill(false);insertSilentFrames_.fill(0);
}

void StageSynthModule::noteOn(int rawKey, int playedKey, int velocity, unsigned layerMask) {
    randomSeed_ = randomSeed_ * 1664525u + 1013904223u;
    modRandom = float(randomSeed_ >> 8) / float(1u << 24) * 2.f - 1.f;
    if (!synthEnabled || rawKey < synthKeyLow || rawKey > synthKeyHigh) return;
    for (size_t index=0;index<layers.size();++index) {
        auto& layer=layers[index];
        const auto& c=layer.cfg;
        if (!(layerMask & (1u << index))) continue;              // v33: not routed to this layer
        if (!c.enabled || rawKey < c.keyLow || rawKey > c.keyHigh) continue;
        if(c.seqEnabled){
            // SYNC CLOCK: one key restarts every sequenced layer together.
            if(synthSeqGlobalClock){ for(size_t k=0;k<layers.size();++k)if(layers[k].cfg.seqEnabled)seqPhase_[k]=0.0; }
            else seqPhase_[index]=0.0;
        }
        layer.voiceMode = synthVoiceMaster ? synthVoiceMode : c.voiceMode;
        layer.glideSeconds = synthVoiceMaster ? synthPortamento : c.portamento;
        layer.glideEnabled = synthVoiceMaster ? synthPortamentoEnabled : c.portamentoEnabled;
        layer.glideMode = synthVoiceMaster ? synthGlideMode : c.glideMode;
        layer.slideSemis = synthVoiceMaster ? synthSlide : c.slide;
        // v59: D-50 / MT-32 play their own key modes (WHOLE, DUAL, SPLIT, solo): no MONO stack here.
        if (layer.voiceMode != 0 && c.synthesisType != 6) {
            auto& held=layer.heldKeys;
            held.erase(std::remove_if(held.begin(),held.end(),[rawKey](const auto& n){return n[0]==rawKey;}),held.end());
            if (held.size() < held.capacity()) held.push_back({rawKey,playedKey,velocity});
        }
        layer.noteOn(rawKey, std::clamp(playedKey+c.keyTranspose,0,127), velocity);
    }
}

void StageSynthModule::noteOff(int rawKey, bool pedalDown, unsigned layerMask) {
    for (size_t index=0;index<layers.size();++index) {
        if (!(layerMask & (1u << index))) continue;              // v33: only the layers the note went to
        auto& layer=layers[index];
        if (layer.voiceMode!=0 && layer.cfg.synthesisType != 6) {
            auto& held=layer.heldKeys;
            const bool wasCurrent=!held.empty() && held.back()[0]==rawKey;
            held.erase(std::remove_if(held.begin(),held.end(),[rawKey](const auto& n){return n[0]==rawKey;}),held.end());
            if (!wasCurrent) continue;
            if (!held.empty()) {
                const auto n=held.back();
                layer.noteOn(n[0],std::clamp(n[1]+layer.cfg.keyTranspose,0,127),n[2]);
                continue;
            }
        }
        layer.noteOff(rawKey,pedalDown);
    }
}

void StageSynthModule::setSustain(bool down) {
    for (auto& l : layers) l.setSustain(down);
}

void StageSynthModule::allNotesOff() {
    // v32: every voice fades out in 12 ms (no hard cut, no click). Insert tails
    // (echo, reverb) ring out naturally. Must run on the audio thread: the host
    // queues it (StagePianoEngine::queueSynthAllNotesOff) from UI / HTTP threads.
    monoHeldNotes.clear();
    for(auto& layer:layers)layer.releaseAll();
}

void StageSynthModule::render(float* outInterleavedStereo, unsigned int numFrames,
                             const std::array<float*, SYNTH_LAYER_COUNT>* layerStems) {
    AudioEpoch::Scope epochScope{audioEpoch_};
    // v39: pick up the MT-32 emulators published by maintainEngines() (before any early
    // return: a retired one is freed two callbacks later, so no layer may keep it).
    for (size_t l = 0; l < layers.size(); ++l) {
        Mt32LayerEngine* m = mt32Live_[l].load(std::memory_order_acquire);
        if (layers[l].mt32 != m) { layers[l].mt32 = m; layers[l].mt32AppliedRevision = ~0u; }
        layers[l].d50 = d50Live_[l].load(std::memory_order_acquire);
        float* pool = wtCopyLive_[l].load(std::memory_order_acquire);
        if (layers[l].wtCopyPool != pool) {
            // Another pool (or none): the voices rebuild their cycles from scratch.
            layers[l].wtCopyPool = pool;
            for (auto& v : layers[l].voices) if (v.wtsMode == 1) v.wtsValid = false;
        }
    }
    if (!needsRender()) {
        masterSmooth_ = 0.f;
        return;
    }
    // Avoid allocating inside the real-time audio callback.
    // init() reserves 8192 frames; larger host blocks are split in place.
    if(numFrames>8192){
        for(unsigned int off=0;off<numFrames;off+=8192){
            std::array<float*,SYNTH_LAYER_COUNT> chunkStems{};
            if(layerStems)for(int i=0;i<SYNTH_LAYER_COUNT;++i)chunkStems[i]=(*layerStems)[i]+size_t(off)*2;
            render(outInterleavedStereo+size_t(off)*2,std::min(8192u,numFrames-off),
                   layerStems?&chunkStems:nullptr);
        }
        return;
    }
    const auto* immutableTables=wavetables_.audio();
    const auto& tables=immutableTables ? *immutableTables : wavetableBank;
    // Master level and module ON/OFF: one 10 ms ramp per block, shared by all layers.
    const float smoothK = 1.0f - std::exp(-1.0f / (0.010f * sr_));
    const bool held = patchHold_.load(std::memory_order_acquire) > 0;
    if (seqRestart_.exchange(false, std::memory_order_acq_rel)) { seqPhase_.fill(0.0); seqAmp_.fill(1.f); }
    const float masterTarget = (synthEnabled && !held) ? std::max(0.f, synthMasterVol) * std::pow(10.f, std::clamp(synthOutGainDb, -24.f, 24.f) / 20.f) : 0.f;
    if (masterRamp_.size() < numFrames) masterRamp_.resize(8192);   // init() reserves 8192
    // A patch-change hold fades out faster (2 ms time constant: silent in < 20 ms).
    const float masterK = held ? 1.0f - std::exp(-1.0f / (0.002f * sr_)) : smoothK;
    for (unsigned int n = 0; n < numFrames; ++n) {
        masterSmooth_ += (masterTarget - masterSmooth_) * masterK;
        if (masterTarget <= 0.f && masterSmooth_ < 1e-4f) masterSmooth_ = 0.f;   // below -80 dB: done
        masterRamp_[n] = masterSmooth_;
    }
    masterLevel_.store(masterSmooth_, std::memory_order_release);
    renderBlocks_.fetch_add(1, std::memory_order_relaxed);
    renderThread_.store(std::this_thread::get_id(), std::memory_order_relaxed);
    lastRenderNs_.store(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(), std::memory_order_relaxed);
    // Faded out for a patch change: keep the last consistent config (no half-written copies).
    const bool freezeConfig = held && masterSmooth_ <= 0.f;
    // Per-layer LFO phases are advanced inside renderLayer() at audio rate.
    // ---- v32.3 modulation: global source values, then the per-block copy of every layer.
    const ModMatrixSnapshot* modSnap = modMatrix_.audio();
    std::array<float, MOD_SOURCE_COUNT> modGlobal{};
    modGlobal[MOD_WHEEL] = std::clamp(layers[0].performanceModWheel, 0.f, 1.f);
    modGlobal[MOD_BEND] = std::clamp(modBend, -1.f, 1.f);
    modGlobal[MOD_AFTERTOUCH] = std::clamp(modAftertouch, 0.f, 1.f);
    for (int i = 0; i < 4; ++i) modGlobal[size_t(MOD_LFO1 + i)] = std::clamp(lfos[size_t(i)].currentVal, -1.f, 1.f);
    modGlobal[MOD_RANDOM] = modRandom;
    for (int i = 0; i < 4; ++i) modGlobal[size_t(MOD_MACRO1 + i)] = std::clamp(macros[size_t(i)], 0.f, 1.f);
    const auto& targets = modTargets();
    for (int l = 0; l < SYNTH_LAYER_COUNT; ++l) {
        auto& layer = layers[size_t(l)];
        if (!freezeConfig) layer.runCfg = layer.cfg;
        layer.index = l;
        layer.modSnap = modSnap;
        layer.modGlobal = modGlobal;
    }
    if (modSnap) for (int k = 0; k < modSnap->count; ++k) {
        const auto& c = modSnap->list[size_t(k)];
        if (c.voice != MVT_NONE || modSourceIsVoice(c.source) || c.layer < 0 || c.target < 0) continue;
        const auto& d = targets[size_t(c.target)];
        auto& rc = layers[size_t(c.layer)].runCfg;
        const float m = c.amount * modShape(modGlobal[size_t(c.source)], modSourceIsBipolar(c.source), c.bipolar, c.curve);
        if (d.field) {
            rc.*(d.field) = modDenormalize(d, modNormalize(d, rc.*(d.field)) + m);
        } else if (d.insertUnit >= 0) {
            auto& u = rc.insertFx[size_t(d.insertUnit)];
            float* f = d.insertField == 0 ? &u.mix : d.insertField == 1 ? &u.rateHz : d.insertField == 2 ? &u.depth : &u.feedback;
            *f = modDenormalize(d, modNormalize(d, *f) + m);
        }
    }
    const int permitted=std::clamp(voiceLimitPerLayer,1,SYNTH_MAX_VOICES_PER_LAYER);
    for (int layer = 0; layer < SYNTH_LAYER_COUNT; ++layer) {
        // v32: a smaller shared budget only limits NEW notes; sounding voices above
        // it finish naturally (cutting them was an audible click).
        layers[layer].voiceLimit=permitted;
        layers[layer].d50Polyphony=std::clamp(d50PolyphonyPerLayer,1,SYNTH_MAX_VOICES_PER_LAYER);
        const auto& item=layers[layer];
        // Layer ON/OFF fades in 10 ms; once silent, its voices are released.
        const float gateTarget = item.cfg.enabled ? 1.f : 0.f;
        float& gate = layerGate_[size_t(layer)];
        if (gateTarget <= 0.f && gate <= 1e-5f) {
            gate = 0.f;
            layers[layer].renderWhileDisabled = false;
            if (std::any_of(layers[layer].voices.begin(), layers[layer].voices.end(), [](const SynthPolyVoice& v) { return v.active; }))
                layers[layer].silenceEngines();                       // v59: no note left held inside DX7 / D-50
            for (auto& v : layers[layer].voices) if (v.active) { v.active = false; v.keyHeld = false; v.sustained = false; }
            continue;
        }
        layers[layer].renderWhileDisabled = gateTarget <= 0.f;
        if (item.cfg.volume <= 0.001f) continue;
        const bool hasVoices=std::any_of(item.voices.begin(),item.voices.end(),
                         [](const SynthPolyVoice& voice){return voice.active;});
        const bool hasFx=std::any_of(item.runCfg.insertFx.begin(),item.runCfg.insertFx.end(),
                         [](const SynthLayerFxParams& fx){return fx.enabled && fx.mix>0.0001f;});
        const bool insertFading=layerInsertDSP[layer].busy();
        if (!hasVoices && !insertFading && (!hasFx || !insertTailActive_[layer])) { gate = gateTarget; continue; }
        if (hasVoices){insertTailActive_[layer]=hasFx;insertSilentFrames_[layer]=0;}
        std::fill(bufL_.begin(), bufL_.begin() + numFrames, 0.0f);
        std::fill(bufR_.begin(), bufR_.begin() + numFrames, 0.0f);
        // Render sequenced layers in short segments: no allocations or locks on audio thread.
        // At each step transition, target pitches track held keys, including layer transpose.
        const auto& seq=layers[layer].cfg;
        // SHARE PATTERN: layers B-D play layer A's steps, length, gate, accents and slides.
        const auto& pat=synthSeqSharePattern ? layers[0].cfg : seq;
        if(seq.seqEnabled && hasVoices){
            // Tempo: master BPM with SYNC CLOCK or the layer's SYNC, else its own BPM.
            static const double stepsPerBeat[6]={1.0,2.0,3.0,4.0,6.0,8.0};
            const double bpm=(synthSeqGlobalClock||seq.seqSync)?std::clamp(double(masterBpm),30.0,300.0):std::clamp(double(seq.seqBpm),30.0,300.0);
            const double samplesPerStep=std::max(1.0,double(sr_)*60.0/(bpm*stepsPerBeat[std::clamp(seq.seqDivision,0,5)]));
            unsigned int offset=0;
            while(offset<numFrames){
                const int length=std::clamp(pat.seqSteps,1,16);
                const int index=int(seqPhase_[layer]/samplesPerStep)%length;
                const int prevIndex=(index+length-1)%length;
                const int semis=pat.seqNotes[index];
                const bool accent=pat.seqAccent[size_t(index)]!=0;
                const bool slideIn=pat.seqSlide[size_t(prevIndex)]!=0 && pat.seqNotes[prevIndex]!=99;   // glide into this step
                const bool slideOut=pat.seqSlide[size_t(index)]!=0;                                     // hold the gate to the next step
                seqStep_[layer]=index;
                const double frac=seqPhase_[layer]-std::floor(seqPhase_[layer]/samplesPerStep)*samplesPerStep;
                const unsigned int take=std::min(numFrames-offset,static_cast<unsigned int>(std::max(1.,std::ceil(samplesPerStep-frac))));
                layers[layer].seqGlideSeconds=slideIn?float(std::min(.08,samplesPerStep/sr_*.45)):0.f;
                for(auto& v:layers[layer].voices)if(v.active && v.keyHeld){
                    const double pitch=60.0+(v.playedKey-60.0)*seq.keyTrack + seq.octave*12.0 + seq.semitones+seq.detuneCents/100.0;
                    v.targetFreq=440.0*std::pow(2.0,(pitch+(semis==99?0:semis)-69.0)/12.0);
                }
                layers[layer].renderLayer(bufL_.data()+offset,bufR_.data()+offset,take,sr_,
                                         synthMacroCutoff,tables,&lfos[layer],envelopes.data());
                // A short ramp suppresses click transients at step and gate transitions.
                for(unsigned int n=0;n<take;++n){
                    const double at=frac+n;
                    const bool gateOpen=slideOut || at<samplesPerStep*std::clamp(double(pat.seqGate),0.05,1.0);
                    const float desired=(semis==99||!gateOpen)?0.f:(accent?1.35f:1.f);
                    seqAmp_[layer]+=(desired-seqAmp_[layer])*.006f;
                    bufL_[offset+n]*=seqAmp_[layer];bufR_[offset+n]*=seqAmp_[layer];
                }
                offset+=take;
                seqPhase_[layer]+=take;
                if(seqPhase_[layer]>=samplesPerStep*length)seqPhase_[layer]=std::fmod(seqPhase_[layer],samplesPerStep*length);
            }
            layers[layer].seqGlideSeconds=0.f;
        }else{
            seqPhase_[layer]=0.0;seqAmp_[layer]=1.f;seqStep_[layer]=-1;
            if(hasVoices)layers[layer].renderLayer(bufL_.data(), bufR_.data(), numFrames, sr_,
                                     synthMacroCutoff, tables, &lfos[layer], envelopes.data());
        }
        float* stem = layerStems ? (*layerStems)[layer] : outInterleavedStereo;
        float outputPeak=0.f;
        // v32.4 per-layer output GAIN (after the inserts), smoothed like the master level.
        const float gainTarget=std::pow(10.f,std::clamp(item.runCfg.outGainDb,-24.f,24.f)/20.f);
        float& outGain=outGain_[layer];
        // v32.4 layer EQ, first in the insert chain.
        auto& eqs=layerEq_[layer];
        {
            const auto& c=item.runCfg;
            const bool changed=!eqs.valid||eqs.hp!=c.eqHighPass||eqs.lp!=c.eqLowPass||eqs.hpS!=c.eqHighPassSlope||eqs.lpS!=c.eqLowPassSlope||
                [&]{for(int b=0;b<3;++b)if(eqs.f[b]!=c.eqFreq[size_t(b)]||eqs.q[b]!=c.eqQ[size_t(b)]||eqs.g[b]!=c.eqGain[size_t(b)])return true;return false;}();
            if(changed&&(c.eqEnabled||eqs.gate>0.f)){
                EqBandParams bands[5]{};
                for(int b=0;b<3;++b){bands[b].freqHz=c.eqFreq[size_t(b)];bands[b].q=c.eqQ[size_t(b)];bands[b].gainDb=c.eqGain[size_t(b)];
                    eqs.f[b]=c.eqFreq[size_t(b)];eqs.q[b]=c.eqQ[size_t(b)];eqs.g[b]=c.eqGain[size_t(b)];}
                for(int b=3;b<5;++b){bands[b].freqHz=1000.f;bands[b].q=1.f;bands[b].gainDb=0.f;}
                eqs.eq.update(sr_,true,c.eqHighPass,c.eqLowPass,bands,c.eqHighPassSlope,c.eqLowPassSlope);
                eqs.hp=c.eqHighPass;eqs.lp=c.eqLowPass;eqs.hpS=c.eqHighPassSlope;eqs.lpS=c.eqLowPassSlope;eqs.valid=true;
            }
        }
        const float eqTarget=item.runCfg.eqEnabled?1.f:0.f;
        const bool eqActive=eqTarget>0.f||eqs.gate>0.f;
        for (unsigned int n = 0; n < numFrames; ++n) {
            float sampleL=bufL_[n], sampleR=bufR_[n];
            if(eqActive){
                eqs.gate+=(eqTarget-eqs.gate)*smoothK;
                if(eqTarget<=0.f&&eqs.gate<1e-4f)eqs.gate=0.f;
                float wetL=sampleL,wetR=sampleR;
                eqs.eq.processStereo(wetL,wetR);
                sampleL+=(wetL-sampleL)*eqs.gate;sampleR+=(wetR-sampleR)*eqs.gate;
            }
            if(hasFx||insertFading)layerInsertDSP[layer].process(sampleL,sampleR,item.runCfg.insertFx,masterBpm);
            // Last-resort realtime safety guard for malformed imported patches.
            sampleL=std::isfinite(sampleL)?std::clamp(sampleL,-8.f,8.f):0.f;
            sampleR=std::isfinite(sampleR)?std::clamp(sampleR,-8.f,8.f):0.f;
            outputPeak=std::max(outputPeak,std::max(std::abs(sampleL),std::abs(sampleR)));
            gate += (gateTarget - gate) * smoothK;
            if (gateTarget <= 0.f && gate < 1e-4f) gate = 0.f;
            outGain += (gainTarget - outGain) * smoothK;
            const float level = masterRamp_[n] * gate * outGain;
            stem[n * 2]     += sampleL * level;
            stem[n * 2 + 1] += sampleR * level;
        }
        if(!hasVoices && hasFx){
            // A synchronized delay may have an 8-second first tap. Preserve its
            // pending echoes after note-off instead of truncating the tail at 1s.
            // Non-delay insert chains still release the DSP after 1.5s of silence.
            const float silenceWindowSec = insertTailSeconds(item.runCfg.insertFx);
            if(outputPeak<1e-6f){
                insertSilentFrames_[layer]+=numFrames;
                if(insertSilentFrames_[layer]>=static_cast<unsigned int>(sr_*silenceWindowSec)){
                    insertTailActive_[layer]=false;
                    insertSilentFrames_[layer]=0;
                    // v32: no 3 MB reset() here (an audio-thread spike): units
                    // switched off are cleared incrementally by the chain itself.
                }
            }else insertSilentFrames_[layer]=0;
        }
    }
    if (!synthEnabled && masterSmooth_ < 1e-6f) {
        masterSmooth_ = 0.f;
        for (auto& l : layers) {
            if (std::any_of(l.voices.begin(), l.voices.end(), [](const SynthPolyVoice& v) { return v.active; })) l.silenceEngines();
            for (auto& v : l.voices) if (v.active) { v.active = false; v.keyHeld = false; v.sustained = false; }
        }
    }
}

} // namespace SonusDSP
// ---------------------------------------------------------------- v32.3 modulation matrix
namespace SonusDSP {
void StageSynthModule::setModMatrix(const std::vector<ModConnectionSpec>& specs) {
    auto snap = std::make_shared<ModMatrixSnapshot>();
    std::vector<ModConnectionSpec> kept;
    for (const auto& spec : specs) {
        if (snap->count >= MOD_MAX_CONNECTIONS) break;
        int layer = -1, target = -1;
        if (spec.source < 0 || spec.source >= MOD_SOURCE_COUNT || !modResolveTarget(spec.target, layer, target)) continue;
        const auto& def = modTargets()[size_t(target)];
        int voice = def.voice;
        if (modSourceIsVoice(spec.source) && voice == MVT_NONE) {
            if (def.vfield < 0) continue;                   // per-voice source needs a voice target
            voice = MVT_FIELD;                              // v39: read per voice inside the render
        }
        auto& c = snap->list[size_t(snap->count++)];
        c.source = spec.source; c.layer = layer; c.target = target; c.voice = voice;
        c.amount = std::clamp(spec.amount, -1.f, 1.f); c.bipolar = spec.bipolar; c.curve = std::clamp(spec.curve, 0, 3);
        kept.push_back(spec);
        kept.back().amount = c.amount;
    }
    std::lock_guard<std::mutex> lock(modMutex_);
    modSpecs_ = std::move(kept);
    modMatrix_.publish(std::move(snap));
}

void StageSynthModule::maintainEngines() {
    std::lock_guard<std::mutex> lock(mt32Mutex_);
    for (size_t l = 0; l < layers.size(); ++l) {
        const auto& c = layers[l].cfg;
        // Kept while the layer still sounds after being switched off (its 10 ms fade).
        const bool want = c.synthesisType == 6 && !c.d50Native && (c.enabled || layers[l].voices[0].active);
        auto& owner = mt32Owner_[l];
        if (want && (!owner || mt32Rate_[l] != sr_)) {
            if (owner) {
                mt32Live_[l].store(nullptr, std::memory_order_release);
                mt32Retired_.push_back({std::move(owner), audioEpoch_.now()});
            }
            owner = Mt32LayerEngine::create(sr_);            // null without the user's ROMs
            mt32Rate_[l] = sr_;
            mt32Live_[l].store(owner.get(), std::memory_order_release);
        } else if (!want && owner) {
            mt32Live_[l].store(nullptr, std::memory_order_release);
            mt32Retired_.push_back({std::move(owner), audioEpoch_.now()});
            owner.reset();
        }
    }
    // v45: native D-50 engines, same scheme (they need no ROM: synth partials always sound).
    for (size_t l = 0; l < layers.size(); ++l) {
        const auto& c = layers[l].cfg;
        const bool want = c.synthesisType == 6 && c.d50Native && (c.enabled || layers[l].voices[0].active);
        auto& owner = d50Owner_[l];
        if (want && (!owner || d50Rate_[l] != sr_)) {
            if (owner) {
                d50Live_[l].store(nullptr, std::memory_order_release);
                d50Retired_.push_back({std::move(owner), audioEpoch_.now()});
            }
            owner = D50LayerEngine::create(sr_);
            d50Rate_[l] = sr_;
            d50Live_[l].store(owner.get(), std::memory_order_release);
        } else if (!want && owner) {
            d50Live_[l].store(nullptr, std::memory_order_release);
            d50Retired_.push_back({std::move(owner), audioEpoch_.now()});
            owner.reset();
        }
    }
    // v39: per-copy wavetable cycles (FRAMES spread), only while a sounding WAVETABLE layer
    // spreads the copies over the frames of a multi-frame table (~4 MB per layer).
    for (size_t l = 0; l < layers.size(); ++l) {
        const auto& c = layers[l].cfg;
        bool want = c.synthesisType == 2 && (c.enabled || layers[l].voices[0].active)
                 && c.uniFrameSpread > 1e-4f && c.unisonVoices > 1 && c.wtSpecType == 0;
        if (want) {
            std::lock_guard<std::mutex> wl(wtMutex);
            const int idx = c.wavetableIdx;
            want = idx >= 0 && idx < int(wavetableBank.size()) && wavetableBank[size_t(idx)].frameCount() > 1;
        }
        auto& owner = wtCopyOwner_[l];
        if (want && !owner) {
            owner = std::make_shared<std::vector<float>>(SingleSynthLayer::WT_COPY_POOL_FLOATS, 0.f);
            wtCopyLive_[l].store(owner->data(), std::memory_order_release);
        } else if (!want && owner) {
            wtCopyLive_[l].store(nullptr, std::memory_order_release);
            wtCopyRetired_.push_back({std::move(owner), audioEpoch_.now()});
            owner.reset();
        }
    }
    // Free what the audio thread can no longer see (two callbacks later).
    const uint64_t now = audioEpoch_.now();
    mt32Retired_.erase(std::remove_if(mt32Retired_.begin(), mt32Retired_.end(),
                                      [now](const auto& r) { return now >= r.second + 2; }),
                       mt32Retired_.end());
    d50Retired_.erase(std::remove_if(d50Retired_.begin(), d50Retired_.end(),
                                     [now](const auto& r) { return now >= r.second + 2; }),
                      d50Retired_.end());
    wtCopyRetired_.erase(std::remove_if(wtCopyRetired_.begin(), wtCopyRetired_.end(),
                                        [now](const auto& r) { return now >= r.second + 2; }),
                         wtCopyRetired_.end());
}

int StageSynthModule::wtCopyPoolCount() const {
    std::lock_guard<std::mutex> lock(mt32Mutex_);
    int n = 0;
    for (const auto& o : wtCopyOwner_) n += o ? 1 : 0;
    return n + int(wtCopyRetired_.size());
}

int StageSynthModule::mt32EngineCount() const {
    std::lock_guard<std::mutex> lock(mt32Mutex_);
    int n = 0;
    for (const auto& o : mt32Owner_) n += o ? 1 : 0;
    return n + int(mt32Retired_.size());
}

int StageSynthModule::d50EngineCount() const {
    std::lock_guard<std::mutex> lock(mt32Mutex_);
    int n = 0;
    for (const auto& o : d50Owner_) n += o ? 1 : 0;
    return n + int(d50Retired_.size());
}

std::vector<ModConnectionSpec> StageSynthModule::getModMatrix() const {
    std::lock_guard<std::mutex> lock(modMutex_);
    return modSpecs_;
}
} // namespace SonusDSP
