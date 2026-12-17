#pragma once
#include "SynthModMatrix.h"
#include "SynthV38Dsp.h"
#include "SynthWtSpectral.h"
#include "../dsp/Mt32Engine.h"
#include "../dsp/RtPublish.h"
#include "../dsp/StageDspEffects.h"
#include "../dsp/LayerInsertChain.h"
#include <array>
#include <vector>
#include <string>
#include <cstdint>
#include <atomic>
#include <mutex>
#include <chrono>
#include <thread>
#include <memory>

namespace SonusDSP {

constexpr int SYNTH_MAX_VOICES_PER_LAYER = 32;
constexpr int SYNTH_NUM_LFOS = 4;
constexpr int SYNTH_NUM_ENVS = 3;
// v37: 1024 samples per cycle (512 harmonics: full bandwidth down to ~43 Hz) and up to
// 64 frames per table (imported Vital tables): WT MORPH scans the frames like Vital's
// wavetable position. Factory tables keep one frame and their morph to the next table.
constexpr int SYNTH_WAVETABLE_SIZE = 1024;
static_assert(SYNTH_WAVETABLE_SIZE == wtspec::N, "SynthWtSpectral.h works on the same cycle size");
constexpr int SYNTH_WT_MIPS = 10;            // 512, 256, … 1 harmonics
constexpr int SYNTH_WT_MAX_FRAMES = 64;
constexpr int SYNTH_WT_MAX_TABLES = 192;     // 48 factory + 28 Surge (v38) + imported
static_assert(SYNTH_WT_MAX_TABLES == 192, "keep SynthV38Fields.h oscBTable / oscCTable max in step");
constexpr int SYNTH_MAX_UNISON = 8;

using WavetableMips = std::array<std::array<float, SYNTH_WAVETABLE_SIZE>, SYNTH_WT_MIPS>;
struct Wavetable {
    std::string name = "Sine";
    std::array<float, SYNTH_WAVETABLE_SIZE> data{};          // frame 0 (source shape)
    std::vector<std::array<float, SYNTH_WAVETABLE_SIZE>> extraFrames;   // frames 1..N-1
    bool custom = false;
    std::string source;                                      // "vital": imported .vitaltable
    // Band-limited mip levels per frame, built before the audio callback (FFT). Shared:
    // publishing the bank to the audio thread copies pointers, not megabytes of tables.
    std::shared_ptr<const std::vector<WavetableMips>> mips;
    // v39: spectrum of every frame (same FFT), for the per-voice spectral morph.
    std::shared_ptr<const std::vector<wtspec::Spectrum>> spectra;
    int frameCount() const { return mips ? int(mips->size()) : 0; }
};

struct SynthLFO {
    bool enabled = false;
    int   waveType = 0;          // 0=sine,1=tri,2=saw,3=sqr,4=S&H,5=smooth random
    float rateHz = 2.0f;
    float depth = 0.5f;
    float phase = 0.0f;
    float delaySec = 0.0f;
    float fadeSec = 0.0f;
    int   destPitch = 0;
    int   destCutoff = 0;
    float destVolume = 0.0f;
    float destPan = 0.0f;
    float destPhase = 0.0f;
    bool  keySync = false;       // restart the cycle when a phrase starts (no keys held)
    float deform = 0.0f;         // v38: -1..1 shape bend (pulse width for the square)
    bool  unipolar = false;      // v38: 0..1 instead of -1..1
    float startPhase = 0.0f;     // v38: phase used by KEY SYNC
    bool  randomStart = false;   // v38: KEY SYNC starts at a random phase
    double phaseAccum = 0.0;
    float currentVal = 0.0f;
    float delayRemain = 0.0f;
    float fadeGain = 0.0f;
};

struct SynthEnvelope {
    float delaySec = 0.0f;
    float attackSec = 0.01f;
    float holdSec = 0.0f;
    float decaySec = 0.2f;
    float sustainLevel = 0.8f;
    float releaseSec = 0.3f;
};

// v37: 2x -> 1x half-band decimator for a voice's oscillator (63-tap Kaiser half-band,
// beta 9: flat to 20 kHz within 0.01 dB, -92 dB from 30 kHz, i.e. everything that would fold
// into the audible band). Only the 16 symmetric pairs and the centre tap are non-zero.
struct OsHalfbandDecimator {
    static constexpr int K = 16;
    float even[2 * 2 * K]{};   // last 32 second sub-samples, stored twice (contiguous window)
    float odd[K]{};            // first sub-samples, for the centre tap (15 outputs back)
    int we = 0, wo = 0;
    inline float process(float s0, float s1) {
        static constexpr float h[K] = {
            -9.389310007e-06f, 5.675717155e-05f, -1.759721180e-04f, 4.232286690e-04f,
            -8.778709210e-04f, 1.645846552e-03f, -2.863517431e-03f, 4.703943371e-03f,
            -7.390471621e-03f, 1.122838447e-02f, -1.668022648e-02f, 2.455424234e-02f,
            -3.653117457e-02f, 5.697131625e-02f, -1.019614888e-01f, 3.169068980e-01f};
        static constexpr float centre = 4.999989889e-01f;
        we = (we == 0 ? 2 * K - 1 : we - 1);
        even[we] = even[we + 2 * K] = s1;
        odd[wo] = s0;
        const float delayed = odd[(wo + K - 1) & (K - 1)];
        wo = (wo == 0 ? K - 1 : wo - 1);
        const float* w = even + we;             // w[0] newest ... w[31] oldest
        float y = centre * delayed;
        for (int k = 0; k < K; ++k) y += h[k] * (w[k] + w[2 * K - 1 - k]);
        return y;
    }
    void reset() { *this = OsHalfbandDecimator{}; }
};

struct SynthPolyVoice {
    bool active = false;
    int  rawKey = 0;
    int  playedKey = 60;
    bool keyHeld = false;
    bool sustained = false;
    int  stage = 0;              // 0=idle,1=atk,2=dec,3=sus,4=rel
    float env = 0.0f;
    float filtEnv = 0.0f;
    float velGain = 1.0f;
    float velNorm = 0.8f;
    float unisonScale = 1.0f;
    float noiseFilterState = 0.0f;
    uint32_t noiseSeed = 1u;
    float filterIc1 = 0.0f;
    float filterIc2 = 0.0f;
    float highpassState = 0.0f;
    float cutoffSmooth = 8500.0f;
    float filterA1 = 1.0f;
    float filterA2 = 0.0f;
    float filterA3 = 0.0f;
    double freq = 440.0;
    double targetFreq = 440.0;
    float slidePitch = 0.0f;
    double phase1 = 0.0;
    double phase2 = 0.0;
    double phase3 = 0.0;
    double phaseSub = 0.0;
    float panOffset = 0.0f;
    float panGainL = 0.7071f;
    float panGainR = 0.7071f;
    // Last rendered oscillator contribution, for a bounded click-free
    // continuation if all voice slots are occupied during a new NoteOn.
    float lastOutputL = 0.0f, lastOutputR = 0.0f;
    OsHalfbandDecimator osDecimator;   // v37: 2x oscillators
    float stealCarryL = 0.0f, stealCarryR = 0.0f;
    int stealFrames = 0, stealTotal = 0;
    float detuneMult = 1.0f;
    float phaseInit = 0.0f;
    int   sampleFrame = 0;
    float sampleLoopStart = 0;
    float sampleLoopEnd = 0;
    std::vector<float>* sampleDataL = nullptr;
    std::vector<float>* sampleDataR = nullptr;
    double sampleStep = 1.0;

    // v31: independent filter-envelope stage (1=attack, 2=decay/sustain, 4=release).
    int fStage = 0;
    // v31: 4-pole ladder / OTA filter (TPT one-pole stages) and its coefficient.
    std::array<float,4> ladder{};
    float ladderG = 0.5f;
    // v31: band-limited hard sync (post-step polyBLEP residual for the next sample).
    float syncCarry = 0.0f;
    // v31: extra oscillator state (hypersaw side saws, pink noise filters).
    std::array<double,6> hyperPhase{};
    std::array<float,3> pink{};
    // v31: analog drift.
    float driftCents = 0.0f, driftTarget = 0.0f, staticCents = 0.0f, cutoffSpread = 1.0f;
    float driftRatio = 1.0f;
    int driftTimer = 0;
    // v31: FM4 operators.
    std::array<double,4> opPhase{};
    std::array<float,4> opEnv{};
    std::array<int,4> opStage{};
    std::array<float,4> opScale{{1.f,1.f,1.f,1.f}};
    float fbPrev1 = 0.0f, fbPrev2 = 0.0f;
    // v31: attack transient.
    float transEnv = 0.0f;
    double transPhase = 0.0;
    float transBp1 = 0.0f, transBp2 = 0.0f, transLp = 0.0f;
    // v32.3 per-voice modulation (computed every 16 samples).
    float modCutMul = 1.f, modAmpMul = 1.f, modPanAdd = 0.f, modPitchMul = 1.f;
    // v39 per-voice values of the voice field targets (ModVoiceField), refreshed every 16
    // samples while the layer has a per-voice connection on one of them (vmActive).
    struct VoiceModValues {
        float res = .707f, filtEnv = 0.f, cut2Mul = 1.f, res2 = .707f, filt2Env = 0.f;
        float driveAmount = 0.f, driveGain = 1.f, driveNorm = 1.f;
        float shaperDrive = 0.f, shGain = 1.f, shNorm = 1.f, hpAlpha = 0.f;
        float morphAdd = 0.f, pwAdd = 0.f, osc2 = 0.f, specAdd = 0.f, distAdd = 0.f;
        float levelA = 1.f, levelB = 0.f, levelC = 0.f, ringAB = 0.f, fmCB = 0.f, mixNorm = 1.f;
        std::array<std::array<float,3>,2> slotP{};
        std::array<std::array<double,7>,2> superR{};
        float atkCoef = 0.f, decCoef = 0.f, relCoef = 0.f, sus = 1.f, dAtk = 0.f, dDec = 0.f, dRel = 0.f;
        float fAtk = 0.f, fDec = 0.f, fRel = 0.f, fSus = 1.f, dfAtk = 0.f, dfDec = 0.f, dfRel = 0.f;
    };
    VoiceModValues vm;
    bool vmActive = false;
    // v39 per-voice sources: the layer LFO restarted by this note, and a random value per note.
    double vlfoPhase = 0.0, vlfoElapsed = 0.0;
    float vlfoValue = 0.f, vlfoHeld = 0.f, vlfoPrev = 0.f, vlfoNext = 0.f;
    uint32_t vlfoSeed = 1u;
    float noteRandom = 0.f;
    // v32: panic / all-notes-off fades the voice out in 12 ms (never a hard cut).
    bool fastRelease = false;
    float killFade = 1.0f;
    // ---- v38 voice (OSC B/C, filter block, shaper, digital envelopes) ----
    bool v38Start = false;                 // set by noteOn: the render resets the v38 state
    struct OscSlot {
        double phase = 0.0, phase2 = 0.0, sub = 0.0;
        std::array<double,7> sup{};
        float fb1 = 0.f, fb2 = 0.f, held = 0.f, lp = 0.f, last = 0.f;
        double shPhase = 0.0;
        std::vector<float> str;            // STRING delay line (allocated in init)
        int strW = 0;
        float strLp = 0.f;
    };
    std::array<OscSlot,2> slot{};
    v38::FilterState f1, f2;
    v38::FilterCoefs f1c, f2c;
    float cutoff2Smooth = 2000.f;
    float shDc = 0.f;
    v38::DigitalEnv ampDig, filtDig;
    // v39 unison inside the oscillator (engines 0 / 2): up to 16 copies of OSC A share this
    // voice's envelopes and filter. Each copy keeps the oscillator state the waveforms use
    // (loaded into phase1... for its sample, stored back after). uniCount 0 = not in use
    // (DX7 keeps one voice per unison copy). With a stereo spread the filter block runs a
    // second channel (the *R states).
    struct UniCopy {
        double phase1 = 0.0, phase2 = 0.0, phase3 = 0.0, phaseSub = 0.0;
        float syncCarry = 0.f;
        std::array<double,6> hyperPhase{};
        double analogRatio = 1.0;   // fixed per-copy offset of ANALOG
        uint32_t seed = 1u;         // own noise
    };
    std::array<UniCopy, SYNTH_MAX_UNISON_COPIES> uni{};
    int uniCount = 0;
    bool uniStereo = false;
    v38::FilterState f1R, f2R;
    float highpassStateR = 0.f, shDcR = 0.f;
    OsHalfbandDecimator osDecimatorR;
    // v39 WAVETABLE spectral morph: two cycles in the layer's pool (wtsCur = the newest),
    // crossfaded by wtsT; rebuilt when the amount, frame, table or harmonic limit change.
    bool wtsValid = false;
    int wtsCur = 0, wtsHarm = 0, wtsType = 0;
    float wtsT = 1.f, wtsAmt = -1.f, wtsPos = -1.f;
    const void* wtsSrc = nullptr;
    int wtsMode = 0, wtsN = 0;      // 0 = one cycle for the voice, 1 = one per copy (FRAMES)
    float wtsFs = 0.f;
    // v39 phase distortion parameter, cached for its amount.
    float wtdAmt = -1.f, wtdPar = 1.f;
    int wtdType = 0;
};

class SingleSynthLayer {
public:
    SynthLayerConfig cfg;
    float performancePitchBendSemis = 0.f;
    float performancePitchBend = 0.f;          // v47: raw bender -1..1 (the D-50 scales it by its patch's range)
    float performanceTuneSemis = 0.f;          // v47: module tune alone, in semitones
    float performanceAftertouch = 0.f;         // v47: channel pressure 0..1 (the D-50's aftertouch)
    float performanceModWheel = 0.f;
    float performanceWheelGlobalCutoff = 0.f;
    float performanceWheelGlobalAmpDb = 0.f;
    int voiceMode = 0;
    int voiceLimit = SYNTH_MAX_VOICES_PER_LAYER;
    // v54 D-50: notes the patch may hold (the configured voices shared by the synth layers on; a steady
    // number, not the per-block budget, so the engine's free list is not rebuilt on every block) and
    // the voices it sounds now (the meter counts them instead of the one slot that stands for the patch).
    int d50Polyphony = 16;
    int d50Sounding = 0;
    std::vector<std::array<int,3>> heldKeys; // [raw,played,velocity] per layer
    // v59: keys sounding on an engine that owns its voices (D-50, MT-32): [raw key, note sent to the
    // engine]. Kept apart from heldKeys (the MONO / LEGATO note stack) and with the exact note the
    // engine received, so the note-off always reaches it (octave / transpose changed meanwhile).
    std::vector<std::array<int,2>> engineKeys;
    int dx7EngineType = -1;               // v59: engine rendered last block (DX7 notes cut when it changes)
    bool glideEnabled = false;
    float glideSeconds = 0.0f;
    int glideMode = 1;
    float slideSemis = 0.0f;
    std::array<SynthPolyVoice, SYNTH_MAX_VOICES_PER_LAYER> voices{};
    // v32: set by the module while a layer switched OFF fades out (renders anyway).
    bool renderWhileDisabled = false;
    // v32.3: glide time requested by the sequencer for a SLIDE step (0 = none).
    float seqGlideSeconds = 0.f;
    // v32.3 modulation: the configuration rendered this block (cfg + global modulation),
    // the matrix snapshot and the global source values (set by the module per block).
    SynthLayerConfig runCfg;
    int index = 0;
    const ModMatrixSnapshot* modSnap = nullptr;
    std::array<float, MOD_SOURCE_COUNT> modGlobal{};
    // v32.2: DX7 engine for synthesisType 5 (allocated in init(), never on the audio thread).
    std::shared_ptr<Dx7LayerEngine> dx7;
    uint32_t dx7AppliedRevision = ~0u;
    uint32_t mt32AppliedRevision = ~0u;   // v38: custom MT-32 timbre last sent
    std::vector<float> dx7Buffer;
    // v32.2: MT-32 engine for synthesisType 6 (null without the user's ROMs).
    // v39: owned by StageSynthModule, which creates it only while the layer is LA · MT-32
    // and switched on (maintainEngines). Audio thread: refreshed at the start of every block.
    Mt32LayerEngine* mt32 = nullptr;
    // v45: native D-50 engine (LA · MT-32 layer with d50Native), same ownership scheme.
    D50LayerEngine* d50 = nullptr;
    // v39: per-copy wavetable cycles for FRAMES spread (null = per-copy read-out instead).
    float* wtCopyPool = nullptr;
    static constexpr size_t WT_COPY_POOL_FLOATS =
        size_t(SYNTH_MAX_VOICES_PER_LAYER) * SYNTH_MAX_UNISON_COPIES * 2 * (SYNTH_WAVETABLE_SIZE + 1);
    std::vector<float> mt32BufferR;

    void init(float sr);
    void reset();
    /** Fades every sounding voice out in 12 ms (all-notes-off without clicks). */
    void releaseAll();
    /** v59: silences the voice engines that keep their own notes (DX7, D-50, MT-32) when the
        layer's voices are cleared without a note-off (layer / synth switched off). Audio thread. */
    void silenceEngines();
    void noteOn(int rawKey, int playedKey, int velocity);
    void noteOff(int rawKey, bool pedalDown);
    void setSustain(bool down);
    void renderLayer(float* mixL, float* mixR, unsigned int numFrames, float sr,
                     float macroCutoff, const std::vector<Wavetable>& wtBank,
                     SynthLFO* lfos, const SynthEnvelope* envs);

private:
    // Puts every envelope of a voice into its release stage.
    static void releaseVoice(SynthPolyVoice& v);
    // v31 LFO state: delay/fade timer, S&H and smooth-random values.
    bool lfoRetrigger_ = false;
    double lfoElapsed_ = 0.0;
    float lfoHeld_ = 0.0f, lfoPrevRandom_ = 0.0f, lfoNextRandom_ = 0.0f;
    uint32_t lfoSeed_ = 0x2545F491u;
    float sr_ = 48000.0f;
    StateVariableFilter filter;
    float smoothedCutoff_ = 8500.0f;
    float smoothedQ_ = 0.85f;
    double pwmPhase_ = 0.0;
    double wheelVibratoPhase_ = 0.0; // Separate oscillator: CC1 vibrato must not follow PWM speed
    double lastNoteFrequency_ = 0.0;
    const std::vector<Wavetable>* wtBank_ = nullptr;
    std::array<double,2> slotRatio_{{1.0,1.0}};               // v38 OSC B/C pitch ratio (per block)
    std::array<std::array<double,7>,2> superRatio_{};          // v38 SUPER detune ratios (per block)
    // v39 unison layout per copy count (pitch ratio, L/R gain, frame offset), rebuilt per block.
    struct UniLayout {
        int n = 0;
        int center = 0;
        std::array<double, SYNTH_MAX_UNISON_COPIES> ratio{};
        std::array<float, SYNTH_MAX_UNISON_COPIES> gainL{}, gainR{}, frame{};
    };
    std::array<UniLayout, SYNTH_MAX_UNISON_COPIES + 1> uniLayouts_{};
    std::array<bool, SYNTH_MAX_UNISON_COPIES + 1> uniLayoutValid_{};
    uint32_t voiceRandSeed_ = 0x2545F491u;   // v39 VOICE RAND / voice LFO seeds
    const UniLayout& uniLayout(int n, const SynthLayerConfig& c);
    // v39 spectral morph: 2 cycles of N + 1 samples per voice (allocated in init).
    std::vector<float> wtsPool_;
    wtspec::Spectrum wtsBlend_;
    wtspec::Work wtsWork_;
    float* wtsBuffer(int voice, int which) { return wtsPool_.data() + size_t(voice * 2 + which) * (SYNTH_WAVETABLE_SIZE + 1); }
    // v39 FRAMES spread: a cycle per unison copy, 2 per copy (crossfade). Owned by the module,
    // which allocates it only while the layer needs it; refreshed at the start of a block.
    float* wtCopyBuffer(int voice, int copy, int which) {
        return wtCopyPool + size_t((voice * SYNTH_MAX_UNISON_COPIES + copy) * 2 + which) * (SYNTH_WAVETABLE_SIZE + 1);
    }
    void mixWtCycle(const std::vector<Wavetable>& bank, int index, float position, int lastHarm, float* out);
    bool wtCopyBuild(SynthPolyVoice& v, int voice, const std::vector<Wavetable>& bank, int index,
                     float position, int lastHarm, int copies, const float* frameOff, float spread);
    // Rebuilds the voice's newest cycle; false when the table has no spectra.
    bool wtSpecBuild(SynthPolyVoice& v, int voice, const std::vector<Wavetable>& bank, int index,
                     float position, int type, float amount, int lastHarm);

    inline float polyBLEP(double t, double dt);
    inline float naiveSaw(double phase);
    inline float naiveSquare(double phase);
    float readWavetable(int idx, double phase, double step, float position = 0.f) const;
    // v38: OSC B (s = 0) or OSC C (s = 1) of a voice, one oversampled step.
    float renderSlot(int s, SynthPolyVoice& v, double inc, float pm, bool syncReset, float noiseNow);
};

class StageSynthModule {
public:
    bool  synthEnabled = false;
    int   synthPresetId = 1;
    float synthMasterVol = 0.8f;
    float masterBpm = 120.f; // Shared BPM from host, updated per audio block
    // Set on the audio callback thread before processing MIDI events.
    // Four layers share a finite voice allocation with piano and organ.
    int voiceLimitPerLayer = SYNTH_MAX_VOICES_PER_LAYER;
    int d50PolyphonyPerLayer = 16;              // v54: configured voices / synth layers on (1..32)
    float synthMacroCutoff = 1.0f;
    float synthWheelGlobalCutoff = 0.f;
    float synthWheelGlobalAmpDb = 0.f;
    float synthOutGainDb = 0.f;
    bool synthVoiceMaster = true;
    int synthKeyLow = 0, synthKeyHigh = 127;
    int synthVoiceMode = 0;
    bool synthSeqGlobalClock = false;
    bool synthSeqSharePattern = false;
    // v32.3 modulation sources owned by the module / set by the host per block.
    std::array<float,4> macros{};
    float modBend = 0.f, modAftertouch = 0.f, modRandom = 0.f;
    /** Control threads: replace the matrix (invalid connections are dropped). */
    void setModMatrix(const std::vector<ModConnectionSpec>& specs);
    /** v39 control thread (never the audio callback): creates the MT-32 emulator of a layer
     *  that is LA · MT-32 and on, and retires the others (freed two callbacks later). */
    void maintainEngines();
    /** v39: emulators currently alive (tests, diagnostics). */
    int mt32EngineCount() const;
    /** v45: native D-50 engines currently alive (tests, diagnostics). */
    int d50EngineCount() const;
    /** v39: layers holding a per-copy wavetable pool (FRAMES spread), retired ones included. */
    int wtCopyPoolCount() const;
    std::vector<ModConnectionSpec> getModMatrix() const;
    bool synthPortamentoEnabled = false;
    float synthPortamento = 0.0f;
    int synthGlideMode = 1;
    float synthSlide = 0.0f;
    struct HeldNote { int rawKey, playedKey, velocity; };
    std::vector<HeldNote> monoHeldNotes; // retained for legacy callers

    std::array<SingleSynthLayer, SYNTH_LAYER_COUNT> layers;

    std::array<SynthLFO, SYNTH_NUM_LFOS> lfos{};
    std::array<SynthEnvelope, SYNTH_NUM_ENVS> envelopes{};
    std::vector<Wavetable> wavetableBank;
    // v37: tables added at run time (imported .vitaltable / custom), kept across init() so a
    // sample-rate change, which rebuilds the factory bank, does not drop them. Same order.
    std::vector<Wavetable> userTables_;
    std::array<SynthLayerInsertDSP, SYNTH_LAYER_COUNT> layerInsertDSP;
    std::mutex wtMutex;
    // Immutable wavetable snapshot published lock-free (RtPublish.h): the audio
    // thread reads a raw pointer, replaced banks are freed on the control thread.
    AudioEpoch audioEpoch_;
    RtPublished<std::vector<Wavetable>> wavetables_{audioEpoch_};
    RtPublished<ModMatrixSnapshot> modMatrix_{audioEpoch_};
    // v39: one MT-32 emulator per layer, only while that layer is LA · MT-32 and on.
    // Control thread: mt32Owner_ / mt32Retired_ (mt32Mutex_). Audio thread: mt32Live_.
    std::array<std::atomic<Mt32LayerEngine*>, SYNTH_LAYER_COUNT> mt32Live_{};
    std::array<std::shared_ptr<Mt32LayerEngine>, SYNTH_LAYER_COUNT> mt32Owner_{};
    std::array<float, SYNTH_LAYER_COUNT> mt32Rate_{};
    std::vector<std::pair<std::shared_ptr<Mt32LayerEngine>, uint64_t>> mt32Retired_;
    // v45: one D-50 engine per layer, only while that layer plays a native D-50 patch.
    std::array<std::atomic<D50LayerEngine*>, SYNTH_LAYER_COUNT> d50Live_{};
    std::array<std::shared_ptr<D50LayerEngine>, SYNTH_LAYER_COUNT> d50Owner_{};
    std::array<float, SYNTH_LAYER_COUNT> d50Rate_{};
    std::vector<std::pair<std::shared_ptr<D50LayerEngine>, uint64_t>> d50Retired_;
    // v39: per-copy wavetable cycle pools (FRAMES spread), same ownership scheme.
    std::array<std::atomic<float*>, SYNTH_LAYER_COUNT> wtCopyLive_{};
    std::array<std::shared_ptr<std::vector<float>>, SYNTH_LAYER_COUNT> wtCopyOwner_{};
    std::vector<std::pair<std::shared_ptr<std::vector<float>>, uint64_t>> wtCopyRetired_;
    mutable std::mutex mt32Mutex_;
    std::vector<ModConnectionSpec> modSpecs_;
    mutable std::mutex modMutex_;
    uint32_t randomSeed_ = 0x9E3779B9u;

    void init(float sr);
    void loadBuiltInSynthPreset(int presetId);
    /** layerMask (v33 MIDI routing): bit n = layer n (A..D); default every layer. */
    void noteOn(int rawKey, int playedKey, int velocity, unsigned layerMask = 0xFu);
    void noteOff(int rawKey, bool pedalDown, unsigned layerMask = 0xFu);
    void setSustain(bool down);
    void allNotesOff();
    void render(float* outInterleavedStereo, unsigned int numFrames,
                const std::array<float*, SYNTH_LAYER_COUNT>* layerStems = nullptr);

    void addWavetable(const Wavetable& wt);
    void clearWavetables();
    void generateDefaultWavetables();
    const std::vector<Wavetable>& getWavetableBank() const { return wavetableBank; } // offline/test access
    std::shared_ptr<const std::vector<Wavetable>> getWavetableSnapshot() const { return wavetables_.owner(); }
    /** Audio to produce: enabled with level, or still fading out after OFF.
        The host skips the synth (no CPU) when this is false. */
    // v32.4 patch-change hold: whole-patch writes from control threads (preset, program,
    // layer INIT / PASTE, DX7 voice) first fade the synth out (~10 ms); while held, the
    // audio thread keeps its last consistent per-block config instead of copying a
    // half-written one. Nested holds are allowed. See PatchChangeGuard.
    std::atomic<int> patchHold_{0};
    /** MIDI START: restart every sequencer on the next block (audio thread consumes it). */
    void requestSeqRestart() { seqRestart_.store(true, std::memory_order_release); }
    std::atomic<bool> seqRestart_{false};
    std::atomic<float> masterLevel_{0.f};       // published per block for the guard
    std::atomic<uint64_t> renderBlocks_{0};     // audio is running when this advances
    std::atomic<int64_t> lastRenderNs_{0};      // steady-clock time of the last block
    std::atomic<std::thread::id> renderThread_{};   // the thread that renders (audio callback)
    bool needsRender() const { return (synthEnabled && synthMasterVol > 0.001f) || masterSmooth_ > 1e-6f; }
    /** Voices currently allocated in all layers. */
    int activeVoices() const {
        int n = 0;
        for (const auto& l : layers) {
            if (l.d50Sounding > 0) { n += l.d50Sounding; continue; }   // v54: a D-50 layer counts its real voices
            for (const auto& v : l.voices) n += v.active ? 1 : 0;
        }
        return n;
    }

    void setLFO(int idx, const SynthLFO& lfo);
    void setEnvelope(int idx, const SynthEnvelope& env);
    void updateLFOsAndEnvs(unsigned int numFrames, float sr);

private:
    float sr_ = 48000.0f;
    std::vector<float> bufL_, bufR_;
    std::array<double,SYNTH_LAYER_COUNT> seqPhase_{};
    std::array<float,SYNTH_LAYER_COUNT> seqAmp_{{1.f,1.f,1.f,1.f}};
public:
    /** Step each layer's sequencer is playing (-1 = stopped), for the UI. */
    std::array<std::atomic<int>,SYNTH_LAYER_COUNT> seqStep_{{-1,-1,-1,-1}};
private:
    // Stop rendering idle insert racks after their audible tails have decayed.
    std::array<bool,SYNTH_LAYER_COUNT> insertTailActive_{};
    std::array<unsigned int,SYNTH_LAYER_COUNT> insertSilentFrames_{};
    // v32 live smoothing: master level / module ON-OFF and per-layer ON-OFF ramps.
    std::vector<float> masterRamp_;
    float masterSmooth_ = 0.0f;
    std::array<float,SYNTH_LAYER_COUNT> layerGate_{};
    std::array<float,SYNTH_LAYER_COUNT> outGain_{{1.f,1.f,1.f,1.f}};   // smoothed per-layer output trim
    // v32.4 layer EQ (MasterEqualizer, the piano Sound EQ): coefficients are recomputed only
    // when the layer's EQ settings change; ON / OFF crossfades the EQ'd signal in 10 ms.
    struct EqState {
        MasterEqualizer eq{};
        float gate = 0.f;
        bool valid = false;
        float hp = 0.f, lp = 0.f, f[3]{}, q[3]{}, g[3]{};
        int hpS = 0, lpS = 0;
    };
    std::array<EqState,SYNTH_LAYER_COUNT> layerEq_{};
};

/** RAII: fade the synth out before rewriting a whole patch, back in afterwards.
 *  Waits (max ~30 ms) only when the audio callback is running and the synth is audible. */
class PatchChangeGuard {
public:
    explicit PatchChangeGuard(StageSynthModule& m) : m_(m) {
        m_.patchHold_.fetch_add(1, std::memory_order_acq_rel);
        if (m_.masterLevel_.load(std::memory_order_acquire) <= 0.f) return;
        // Called from the rendering thread itself (offline render, tests): nothing to wait for.
        if (m_.renderThread_.load(std::memory_order_relaxed) == std::this_thread::get_id()) return;
        // No block rendered in the last 50 ms: no live audio callback (offline / tests).
        const int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (now - m_.lastRenderNs_.load(std::memory_order_relaxed) > 50'000'000) return;
        // Deadline-based wait (sleep_for(1 ms) can last ~15 ms on Windows): yield until the
        // audio thread reports silence and has rendered one more block, max 30 ms.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
        uint64_t silentAt = 0; bool silent = false;
        while (std::chrono::steady_clock::now() < deadline) {
            if (!silent && m_.masterLevel_.load(std::memory_order_acquire) <= 0.f) {
                silent = true; silentAt = m_.renderBlocks_.load(std::memory_order_relaxed);
            }
            if (silent && m_.renderBlocks_.load(std::memory_order_relaxed) != silentAt) return;
            std::this_thread::yield();
        }
    }
    ~PatchChangeGuard() { m_.patchHold_.fetch_sub(1, std::memory_order_acq_rel); }
    PatchChangeGuard(const PatchChangeGuard&) = delete;
    PatchChangeGuard& operator=(const PatchChangeGuard&) = delete;
private:
    StageSynthModule& m_;
};

} // namespace SonusDSP