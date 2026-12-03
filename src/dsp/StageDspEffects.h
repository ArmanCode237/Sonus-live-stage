#pragma once
#include "StageTypes.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <array>

namespace SonusDSP {

constexpr float PI_F = 3.14159265358979323846f;

class StateVariableFilter {
public:
    void reset() { ic1eqL_ = ic2eqL_ = ic1eqR_ = ic2eqR_ = 0.0f; }

    void setParams(float sampleRate, float cutoffHz, float resonanceQ) {
        cutoffHz = std::clamp(cutoffHz, 20.0f, std::min(20000.0f, sampleRate * 0.48f));
        resonanceQ = std::clamp(resonanceQ, 0.5f, 15.0f);
        g_ = std::tan(PI_F * cutoffHz / sampleRate);
        k_ = 1.0f / resonanceQ;
        a1_ = 1.0f / (1.0f + g_ * (g_ + k_));
        a2_ = g_ * a1_;
        a3_ = g_ * a2_;
    }

    inline void processStereo(float& left, float& right) {
        float v3L = left - ic2eqL_;
        float v1L = a1_ * ic1eqL_ + a2_ * v3L;
        float v2L = ic2eqL_ + a2_ * ic1eqL_ + a3_ * v3L;
        ic1eqL_ = 2.0f * v1L - ic1eqL_;
        ic2eqL_ = 2.0f * v2L - ic2eqL_;
        left = v2L;

        float v3R = right - ic2eqR_;
        float v1R = a1_ * ic1eqR_ + a2_ * v3R;
        float v2R = ic2eqR_ + a2_ * ic1eqR_ + a3_ * v3R;
        ic1eqR_ = 2.0f * v1R - ic1eqR_;
        ic2eqR_ = 2.0f * v2R - ic2eqR_;
        right = v2R;
    }

private:
    float g_ = 0.0f, k_ = 1.414f, a1_ = 0.0f, a2_ = 0.0f, a3_ = 0.0f;
    float ic1eqL_ = 0.0f, ic2eqL_ = 0.0f;
    float ic1eqR_ = 0.0f, ic2eqR_ = 0.0f;
};

class StereoBiquad {
public:
    void reset() { x1L_ = x2L_ = y1L_ = y2L_ = x1R_ = x2R_ = y1R_ = y2R_ = 0.0f; }

    void setPeakingEQ(float sr, float freqHz, float q, float gainDb) {
        freqHz = std::clamp(freqHz, 20.0f, sr * 0.46f);
        q = std::clamp(q, 0.20f, 15.0f);
        gainDb = std::clamp(gainDb, -18.0f, 18.0f);

        float A = std::pow(10.0f, gainDb / 40.0f);
        float w0 = 2.0f * PI_F * freqHz / sr;
        float cosw0 = std::cos(w0);
        float alpha = std::sin(w0) / (2.0f * q);

        float b0 = 1.0f + alpha * A;
        float b1 = -2.0f * cosw0;
        float b2 = 1.0f - alpha * A;
        float a0 = 1.0f + alpha / A;
        float a1 = -2.0f * cosw0;
        float a2 = 1.0f - alpha / A;
        setCoeffs(b0, b1, b2, a0, a1, a2);
    }

    void setHighPass(float sr, float freqHz, float q = 0.7071f) {
        freqHz = std::clamp(freqHz, 20.0f, sr * 0.45f);
        float w0 = 2.0f * PI_F * freqHz / sr;
        float cosw0 = std::cos(w0);
        float alpha = std::sin(w0) / (2.0f * q);

        float b0 = (1.0f + cosw0) * 0.5f;
        float b1 = -(1.0f + cosw0);
        float b2 = (1.0f + cosw0) * 0.5f;
        float a0 = 1.0f + alpha;
        float a1 = -2.0f * cosw0;
        float a2 = 1.0f - alpha;
        setCoeffs(b0, b1, b2, a0, a1, a2);
    }

    void setLowPass(float sr, float freqHz, float q = 0.7071f) {
        freqHz = std::clamp(freqHz, 40.0f, sr * 0.48f);
        float w0 = 2.0f * PI_F * freqHz / sr;
        float cosw0 = std::cos(w0);
        float alpha = std::sin(w0) / (2.0f * q);

        float b0 = (1.0f - cosw0) * 0.5f;
        float b1 = 1.0f - cosw0;
        float b2 = (1.0f - cosw0) * 0.5f;
        float a0 = 1.0f + alpha;
        float a1 = -2.0f * cosw0;
        float a2 = 1.0f - alpha;
        setCoeffs(b0, b1, b2, a0, a1, a2);
    }

    inline void processStereo(float& L, float& R) {
        float outL = b0_ * L + b1_ * x1L_ + b2_ * x2L_ - a1_ * y1L_ - a2_ * y2L_;
        x2L_ = x1L_; x1L_ = L; y2L_ = y1L_; y1L_ = outL;
        L = outL;

        float outR = b0_ * R + b1_ * x1R_ + b2_ * x2R_ - a1_ * y1R_ - a2_ * y2R_;
        x2R_ = x1R_; x1R_ = R; y2R_ = y1R_; y1R_ = outR;
        R = outR;
    }

private:
    void setCoeffs(float b0, float b1, float b2, float a0, float a1, float a2) {
        b0_ = b0 / a0; b1_ = b1 / a0; b2_ = b2 / a0;
        a1_ = a1 / a0; a2_ = a2 / a0;
    }
    float b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f, a1_ = 0.0f, a2_ = 0.0f;
    float x1L_ = 0.0f, x2L_ = 0.0f, y1L_ = 0.0f, y2L_ = 0.0f;
    float x1R_ = 0.0f, x2R_ = 0.0f, y1R_ = 0.0f, y2R_ = 0.0f;
};

// Cascaded second-order Butterworth sections: order 2/4/8 produces
// 12/24/48 dB/oct. Q values are the poles of the analog Butterworth prototype.
// All coefficients are prepared off the inner sample loop; no allocations.
inline int normalizeEqSlope(int slope) { return slope==48?48:slope==24?24:12; }
class MasterEqualizer {
public:
    void update(float sr, bool enabled, float lowCutHz, float highCutHz,
                const EqBandParams bands[5],int hpSlope=12,int lpSlope=12) {
        enabled_ = enabled;
        lowCutActive_ = (lowCutHz > 22.0f);
        highCutActive_ = (highCutHz < 19500.0f);
        hpStages_=normalizeEqSlope(hpSlope)/12;
        lpStages_=normalizeEqSlope(lpSlope)/12;
        const float q2[1]={0.70710678f};
        const float q4[2]={0.54119610f,1.30656296f};
        const float q8[4]={0.50979558f,0.60134489f,0.89997622f,2.56291545f};
        const float* hpQ=hpStages_==4?q8:hpStages_==2?q4:q2;
        const float* lpQ=lpStages_==4?q8:lpStages_==2?q4:q2;
        for(int i=0;i<hpStages_;++i)hpf_[i].setHighPass(sr,lowCutHz,hpQ[i]);
        for(int i=0;i<lpStages_;++i)lpf_[i].setLowPass(sr,highCutHz,lpQ[i]);
        for(int i=0;i<5;++i)bands_[i].setPeakingEQ(sr,bands[i].freqHz,bands[i].q,bands[i].gainDb);
    }
    inline void processStereo(float& L,float& R){
        if(!enabled_)return;
        if(lowCutActive_)for(int i=0;i<hpStages_;++i)hpf_[i].processStereo(L,R);
        if(highCutActive_)for(int i=0;i<lpStages_;++i)lpf_[i].processStereo(L,R);
        for(auto& band:bands_)band.processStereo(L,R);
    }
private:
    bool enabled_=true,lowCutActive_=false,highCutActive_=false;
    int hpStages_=1,lpStages_=1;
    std::array<StereoBiquad,4> hpf_{},lpf_{};
    std::array<StereoBiquad,5> bands_{};
};

class SoundLayerEqualizer {
public:
    void update(float sr,const PianoLayerSampleConfig& cfg){
        EqBandParams b[5]{};
        for(int i=0;i<3;++i){b[i].freqHz=cfg.soundEqFreq[i];b[i].q=cfg.soundEqQ[i];b[i].gainDb=cfg.soundEqGain[i];}
        for(int i=3;i<5;++i){b[i].freqHz=1000.f;b[i].q=1.f;b[i].gainDb=0.f;}
        eq_.update(sr,cfg.soundEqEnabled,cfg.soundEqHighPass,cfg.soundEqLowPass,b,
                   cfg.soundEqHighPassSlope,cfg.soundEqLowPassSlope);
    }
    inline void processStereo(float& L,float& R){eq_.processStereo(L,R);}
private:
    MasterEqualizer eq_{};
};

class ModulationRack {
public:
    void init(float sr) {
        sr_ = sr;
        size_t maxChorusSamples = static_cast<size_t>(sr * 0.06f) + 16;
        chorusBufL_.assign(maxChorusSamples, 0.0f);
        chorusBufR_.assign(maxChorusSamples, 0.0f);
        writePos_ = 0;
        chorusFbL_=chorusFbR_=chorusToneL_=chorusToneR_=0.0f;
        chorusPhase_=0.0f;
    }

    void processStereo(float& L, float& R,
                       bool tremOn, float tremRate, float tremDepth,
                       bool phaserOn, float phaserRate, float phaserDepth, float phaserFb, float phaserMix,
                       bool chorusOn, float chorusRate, float chorusDepth, float chorusMix,
                       int chorusVoices = 2, float chorusWidth = 0.85f,
                       float chorusFeedback = 0.08f, float chorusToneHz = 9500.0f,
                       float chorusDelayMs = 16.0f,
                       int phaserStages = 6,float phaserMinHz = 220.f,
                       float phaserMaxHz = 3620.f,float phaserStereoPhase = .25f) {
        if (tremOn && tremDepth > 0.001f) {
            tremPhase_ += tremRate / sr_;
            if (tremPhase_ >= 1.0f) tremPhase_ -= 1.0f;
            float modL = 1.0f - tremDepth * 0.5f * (1.0f + std::sin(2.0f * PI_F * tremPhase_));
            float modR = 1.0f - tremDepth * 0.5f * (1.0f + std::sin(2.0f * PI_F * (tremPhase_ + 0.25f)));
            L *= modL;
            R *= modR;
        }

        if (phaserOn && phaserMix > 0.001f) {
            phaserPhase_ += phaserRate / sr_;
            if (phaserPhase_ >= 1.0f) phaserPhase_ -= 1.0f;

            float lfoL = 0.5f * (1.0f + std::sin(2.0f * PI_F * phaserPhase_));
            float lfoR = 0.5f * (1.0f + std::sin(2.0f * PI_F * (phaserPhase_+phaserStereoPhase)));

            const float fMin = std::clamp(phaserMinHz,40.f,2500.f);
            const float fMax = std::max(fMin+10.f,phaserMaxHz);
            // v1 has the same effective sweep 220 -> 220+depth*3400.
            // v2's min/max are explicit normalized controls.
            const float fTop = fMin+(fMax-fMin)*std::clamp(phaserDepth,0.f,1.f);
            float freqL = fMin + (fTop - fMin) * lfoL;
            float freqR = fMin + (fTop - fMin) * lfoR;

            float tL = std::tan(PI_F * freqL / sr_);
            float aL = (1.0f - tL) / (1.0f + tL);
            float tR = std::tan(PI_F * freqR / sr_);
            float aR = (1.0f - tR) / (1.0f + tR);

            float yL = L + phaserLastL_ * std::clamp(phaserFb, 0.0f, 0.85f);
            float yR = R + phaserLastR_ * std::clamp(phaserFb, 0.0f, 0.85f);

            for (int s = 0; s < std::clamp(phaserStages,2,8); ++s) {
                float outL = aL * yL + apStateL_[s];
                apStateL_[s] = yL - aL * outL;
                yL = outL;

                float outR = aR * yR + apStateR_[s];
                apStateR_[s] = yR - aR * outR;
                yR = outR;
            }
            phaserLastL_ = std::clamp(yL, -1.5f, 1.5f);
            phaserLastR_ = std::clamp(yR, -1.5f, 1.5f);

            L = L * (1.0f - phaserMix * 0.5f) + yL * (phaserMix * 0.5f);
            R = R * (1.0f - phaserMix * 0.5f) + yR * (phaserMix * 0.5f);
        }

        // Three independently phased delay taps per channel. The feedback path is
        // bounded and filtered; no heap allocation is performed in processStereo.
        if (!chorusBufL_.empty() && !chorusOn) {
            chorusBufL_[writePos_] = L;
            chorusBufR_[writePos_] = R;
            writePos_ = (writePos_ + 1) % chorusBufL_.size();
            chorusFbL_ *= 0.995f; chorusFbR_ *= 0.995f;
            chorusToneL_ *= 0.995f; chorusToneR_ *= 0.995f;
        } else if (!chorusBufL_.empty()) {
            const size_t sz = chorusBufL_.size();
            const float mix = std::clamp(chorusMix, 0.0f, 1.0f);
            const float fb = std::clamp(chorusFeedback, -0.50f, 0.50f);
            const float width = std::clamp(chorusWidth, 0.0f, 1.0f);
            const int voices = std::clamp(chorusVoices, 1, 3);
            const float tone = std::clamp(chorusToneHz, 500.0f, sr_ * 0.45f);
            const float lp = 1.0f - std::exp(-2.0f * PI_F * tone / sr_);
            const float inL = L, inR = R;
            chorusBufL_[writePos_] = std::clamp(inL + chorusFbL_ * fb, -3.0f, 3.0f);
            chorusBufR_[writePos_] = std::clamp(inR + chorusFbR_ * fb, -3.0f, 3.0f);
            chorusPhase_ += std::clamp(chorusRate, 0.05f, 8.0f) / sr_;
            if (chorusPhase_ >= 1.0f) chorusPhase_ -= 1.0f;
            const float base = std::clamp(chorusDelayMs, 7.0f, 28.0f) * sr_ * 0.001f;
            const float excursion = 0.0065f * std::clamp(chorusDepth, 0.0f, 1.0f) * sr_;
            auto tap = [&](const std::vector<float>& buf, float delay) -> float {
                float pos = static_cast<float>(writePos_) - std::clamp(delay, 2.0f, static_cast<float>(sz-4));
                if (pos < 0.0f) pos += static_cast<float>(sz);
                size_t i0 = static_cast<size_t>(pos) % sz;
                const float frac = pos - std::floor(pos);
                return buf[i0] + (buf[(i0+1)%sz] - buf[i0]) * frac;
            };
            float wetL = 0.0f, wetR = 0.0f;
            for (int v=0; v<voices; ++v) {
                const float phase = 2.0f * PI_F * (chorusPhase_ + static_cast<float>(v) / voices);
                const float dl = base + excursion * std::sin(phase);
                const float dr = base + excursion * std::sin(phase + width * PI_F * 0.83f);
                wetL += tap(chorusBufL_, dl);
                wetR += tap(chorusBufR_, dr);
            }
            wetL /= static_cast<float>(voices); wetR /= static_cast<float>(voices);
            chorusToneL_ += lp * (wetL - chorusToneL_);
            chorusToneR_ += lp * (wetR - chorusToneR_);
            chorusFbL_ = chorusToneL_; chorusFbR_ = chorusToneR_;
            if (chorusOn && mix > 0.0001f) {
                // Mid/side wet width; no cancellation of the dry signal at zero mix.
                float mid = (chorusToneL_ + chorusToneR_) * 0.5f;
                float side = (chorusToneL_ - chorusToneR_) * 0.5f * (0.55f + width * 0.75f);
                L = inL * (1.0f - mix * 0.15f) + (mid + side) * mix * 0.72f;
                R = inR * (1.0f - mix * 0.15f) + (mid - side) * mix * 0.72f;
            }
            writePos_ = (writePos_ + 1) % sz;
        }
    }

private:
    float sr_ = 48000.0f;
    float tremPhase_ = 0.0f;
    float phaserPhase_ = 0.0f;
    float chorusPhase_ = 0.0f;
    float apStateL_[8] = {0.0f}, apStateR_[8] = {0.0f};
    float phaserLastL_ = 0.0f, phaserLastR_ = 0.0f;
    std::vector<float> chorusBufL_, chorusBufR_;
    size_t writePos_ = 0;
    float chorusFbL_ = 0.0f, chorusFbR_ = 0.0f;
    float chorusToneL_ = 0.0f, chorusToneR_ = 0.0f;
};

class StereoDelayEffect {
public:
    void init(float sr) {
        sr_ = sr;
        size_t maxFrames = static_cast<size_t>(sr * 8.1f) + 64;
        bufL_.assign(maxFrames, 0.0f);
        bufR_.assign(maxFrames, 0.0f);
        writePos_ = 0;
        lpL_ = lpR_ = 0.0f;
        currentDelayFrames_=targetDelayFrames_=0;
        transitionRemaining_=0;
        transitionSamples_=std::max(16,int(sr_*.025f));
    }

    /** v4=true (Studio DELAY v4): DAMPING darkens every echo, the first one included, and
     *  PING-PONG starts the mono sum on the left and alternates L / R. */
    inline void processStereo(float& L, float& R, bool enabled, float timeMs, float feedback, float damping, float mix, bool pingPong, bool v4 = false) {
        if (!enabled || mix <= 0.001f || bufL_.empty()) return;

        const size_t sz = bufL_.size();
        const size_t frames=static_cast<size_t>(std::clamp(timeMs*.001f*sr_,32.f,float(sz-8)));
        if(currentDelayFrames_==0){ currentDelayFrames_=targetDelayFrames_=frames; }
        else if(frames!=targetDelayFrames_){
            // Two read heads with a short crossfade prevent hard jumps when the
            // musician taps a new BPM or changes NOTE during a sustained tail.
            if(transitionRemaining_>0)currentDelayFrames_=targetDelayFrames_;
            targetDelayFrames_=frames;
            transitionRemaining_=transitionSamples_;
        }
        const size_t oldPos=(writePos_+sz-currentDelayFrames_)%sz;
        float dL=bufL_[oldPos],dR=bufR_[oldPos];
        if(transitionRemaining_>0){
            const size_t newPos=(writePos_+sz-targetDelayFrames_)%sz;
            const float blend=1.f-float(transitionRemaining_)/float(transitionSamples_);
            dL=dL+(bufL_[newPos]-dL)*blend;
            dR=dR+(bufR_[newPos]-dR)*blend;
            if(--transitionRemaining_==0)currentDelayFrames_=targetDelayFrames_;
        }

        float dampCoef = std::clamp(damping * 0.82f, v4 ? 0.0f : 0.05f, 0.85f);
        lpL_ = dL * (1.0f - dampCoef) + lpL_ * dampCoef;
        lpR_ = dR * (1.0f - dampCoef) + lpR_ * dampCoef;

        float fb = std::clamp(feedback, 0.0f, 0.92f);
        if (v4) {
            if (pingPong) {
                bufL_[writePos_] = (L + R) * 0.5f + lpR_ * fb;
                bufR_[writePos_] = lpL_ * fb;
            } else {
                bufL_[writePos_] = L + lpL_ * fb;
                bufR_[writePos_] = R + lpR_ * fb;
            }
            writePos_ = (writePos_ + 1) % sz;
            L += lpL_ * mix;
            R += lpR_ * mix;
            return;
        }
        if (pingPong) {
            bufL_[writePos_] = L + lpR_ * fb;
            bufR_[writePos_] = R * 0.5f + lpL_ * fb;
        } else {
            bufL_[writePos_] = L + lpL_ * fb;
            bufR_[writePos_] = R + lpR_ * fb;
        }

        writePos_ = (writePos_ + 1) % sz;

        L += dL * mix;
        R += dR * mix;
    }

private:
    float sr_ = 48000.0f;
    std::vector<float> bufL_, bufR_;
    size_t writePos_ = 0;
    float lpL_ = 0.0f, lpR_ = 0.0f;
    size_t currentDelayFrames_=0,targetDelayFrames_=0;
    int transitionRemaining_=0,transitionSamples_=1024;
};

// Shimmer mode enums (shared by the UI contract and StageAtmosphericShimmer). v36: the
// FDN 8x8 "ShimmerReverbEngine" that used to live here is gone; every shimmer in the app
// (Studio slots and the synth / organ bus reverbs) runs Shimmer Atmosphere.
struct ShimmerReverbEngine {
    enum class PitchMode : int { Bypass = 0, Single = 1, Dual = 2, SingleReverse = 3, DualReverse = 4 };
    enum class ReverbMode : int { Mono = 0, SmallStereo = 1, MediumStereo = 2, BigStereo = 3 };
    enum class ColorMode : int { Bright = 0, Dark = 1 };
};

#include "StageAtmosphericShimmer.h"

// ============================================================================
//  StageReverbEffect — Room / Plate / Hall, and type 3 (SHIMMER) through Shimmer
//  Atmosphere with an ambient preset driven by SIZE / DAMPING / SHIMMER amount.
// ============================================================================
class StageReverbEffect {
public:
    /** withShimmer=false: Room / Plate / Hall only, the Shimmer engine is never allocated
     *  (per-layer inserts). Type 3 then falls back to Hall. */
    void init(float sr, bool withShimmer = true) {
        shimmerReady_ = withShimmer;
        sr_ = sr > 8000.0f ? sr : 48000.0f;
        const float scale = sr_ / 44100.0f;
        const int early[4] = {149, 223, 337, 521};
        const int fdnL[8] = {1471, 1811, 2203, 2633, 3083, 3557, 4019, 4621};
        const int fdnR[8] = {1523, 1907, 2287, 2689, 3167, 3631, 4211, 4783};
        for(int i=0;i<4;i++){
            preDiffL_[i].assign(static_cast<size_t>(early[i]*scale)+8,0.0f);
            preDiffR_[i].assign(static_cast<size_t>((early[i]+37)*scale)+8,0.0f);
            outDiffL_[i].assign(static_cast<size_t>((early[3-i]+149)*scale)+8,0.0f);
            outDiffR_[i].assign(static_cast<size_t>((early[3-i]+193)*scale)+8,0.0f);
            pdPosL_[i]=pdPosR_[i]=odPosL_[i]=odPosR_[i]=0;
        }
        for(int i=0;i<8;i++){
            baseL_[i]=fdnL[i]*scale; baseR_[i]=fdnR[i]*scale;
            tankL_[i].assign(static_cast<size_t>(baseL_[i]*2.2f)+128,0.0f);
            tankR_[i].assign(static_cast<size_t>(baseR_[i]*2.2f)+128,0.0f);
            tankPosL_[i]=tankPosR_[i]=0; dampL_[i]=dampR_[i]=0.0f;
        }
        preL_.assign(static_cast<size_t>(sr_*0.26f)+16,0.0f);
        preR_.assign(preL_.size(),0.0f);
        prePos_=0; phase_=0.0f;
        cachedType_=-1;cachedSize_=cachedDamp_=cachedDecay_=-1.0f;
        dcXL_=dcYL_=dcXR_=dcYR_=0.0f;
        if(withShimmer)shimmerEngine_.init(sr_);
        shSize_=shDamp_=shPre_=shAmt_=-1.f;
    }
    /** Silences the tails without reallocating (safe on the audio thread). */
    void clear() {
        for(auto* group:{preDiffL_,preDiffR_,outDiffL_,outDiffR_})for(int i=0;i<4;i++)std::fill(group[i].begin(),group[i].end(),0.0f);
        for(int i=0;i<8;i++){std::fill(tankL_[i].begin(),tankL_[i].end(),0.0f);std::fill(tankR_[i].begin(),tankR_[i].end(),0.0f);dampL_[i]=dampR_[i]=0.0f;}
        std::fill(preL_.begin(),preL_.end(),0.0f);std::fill(preR_.begin(),preR_.end(),0.0f);
        dcXL_=dcYL_=dcXR_=dcYR_=0.0f;
    }

    inline void processStereo(float& L,float& R,bool enabled,int type,float mix,float size,
                              float damping,float preDelayMs,float shimmerAmt,
                              float diffusion=.5f,float decay=.5f,float stereoWidth=.5f) {
        if(!enabled || mix<0.0001f || preL_.empty()) return;
        if(type==3 && !shimmerReady_) type=2;
        if(type==3) {
            // Reconfigured only when an argument changes (no filter design per sample).
            if(size!=shSize_||damping!=shDamp_||preDelayMs!=shPre_||shimmerAmt!=shAmt_){
                shSize_=size;shDamp_=damping;shPre_=preDelayMs;shAmt_=shimmerAmt;
                const float amt=std::clamp(shimmerAmt,0.f,1.f),sz=std::clamp(size,0.f,1.f),dp=std::clamp(damping,0.f,1.f);
                shimmerEngine_.setParams(1.f,12.f,.55f+.40f*sz,.85f,.55f+.40f*sz,140.f,11000.f-5000.f*dp,.35f,.35f,
                    amt<=.02f?ShimmerReverbEngine::PitchMode::Bypass:ShimmerReverbEngine::PitchMode::Dual,
                    ShimmerReverbEngine::ReverbMode::BigStereo,
                    dp>.45f?ShimmerReverbEngine::ColorMode::Dark:ShimmerReverbEngine::ColorMode::Bright);
                shimmerEngine_.setMultiPitch(7.f,.25f,184.f,.5f,.8f,.5f);
                shimmerEngine_.setPitchReturnAmount(.25f+.6f*amt);
                shimmerEngine_.setDamping(dp);
                shimmerEngine_.setPreDelayMs(preDelayMs);
                shimmerEngine_.setAtmosphere(.6f,false);
            }
            // Same contract as Room / Plate / Hall: dry * (1 - .28 mix) + wet * mix.
            const float dryL=L,dryR=R;
            shimmerEngine_.processStereo(L,R);   // 100 % wet
            const float m=std::clamp(mix,0.f,1.f);
            L=dryL*(1.f-m*.28f)+L*m*1.4f;
            R=dryR*(1.f-m*.28f)+R*m*1.4f;
            return;
        }
        type=std::clamp(type,0,2);
        mix=std::clamp(mix,0.0f,1.0f);
        size=std::clamp(size,0.05f,1.0f);
        damping=std::clamp(damping,0.0f,1.0f);
        const float dryL=L,dryR=R;
        const size_t sz=preL_.size();
        preL_[prePos_]=dryL;preR_[prePos_]=dryR;
        const size_t pred=static_cast<size_t>(std::clamp(preDelayMs*0.001f*sr_,0.0f,static_cast<float>(sz-8)));
        const size_t read=(prePos_+sz-pred)%sz;
        float inL=preL_[read],inR=preR_[read];
        // Source stereo is preserved, while early reflections cross-feed softly.
        const size_t er1=static_cast<size_t>(0.008f*sr_);
        const size_t er2=static_cast<size_t>(0.018f*sr_);
        float earlyL=0.40f*preL_[(read+sz-er1)%sz]+0.19f*preR_[(read+sz-er2)%sz];
        float earlyR=0.40f*preR_[(read+sz-er1)%sz]+0.19f*preL_[(read+sz-er2)%sz];
        prePos_=(prePos_+1)%sz;
        const float difBase=(type==0)?0.52f:(type==1?0.74f:0.67f);
        const float difCoef=std::clamp(difBase+(diffusion-.5f)*.26f,.25f,.85f);
        for(int i=0;i<4;i++){
            inL=allpass(inL,preDiffL_[i],pdPosL_[i],difCoef);
            inR=allpass(inR,preDiffR_[i],pdPosR_[i],difCoef);
        }
        phase_+=0.31f/sr_; if(phase_>=1.0f)phase_-=1.0f;
        // Update expensive coefficients only when a reverb parameter changes.
        if (cachedType_!=type || cachedSize_!=size || cachedDamp_!=damping || cachedDecay_!=decay) {
            cachedType_=type;cachedSize_=size;cachedDamp_=damping;cachedDecay_=decay;
            const float baseRt60=(type==0?0.75f+size*2.65f:(type==1?1.4f+size*5.0f:2.0f+size*8.2f));
            const float rt60=baseRt60*std::clamp(.35f+1.3f*decay,.35f,1.65f);
            cachedScale_=0.78f+size*0.87f;
            const float cutoff=std::clamp(15000.0f*std::pow(0.24f,damping),1100.0f,17000.0f);
            cachedLp_=1.0f-std::exp(-2.0f*PI_F*cutoff/sr_);
            for(int i=0;i<8;i++) {
                cachedFbL_[i]=std::pow(10.0f,-3.0f*(baseL_[i]*cachedScale_/sr_)/rt60);
                cachedFbR_[i]=std::pow(10.0f,-3.0f*(baseR_[i]*cachedScale_/sr_)/rt60);
            }
        }
        const float scale=cachedScale_,lp=cachedLp_;
        float vL[8],vR[8]; float sumL=0.0f,sumR=0.0f;
        for(int i=0;i<8;i++){
            float ph=2.0f*PI_F*(phase_+i*0.125f);
            float dl=baseL_[i]*scale+std::sin(ph)*sr_*0.00013f;
            float dr=baseR_[i]*scale+std::cos(ph)*sr_*0.00013f;
            vL[i]=readDelay(tankL_[i],tankPosL_[i],dl);
            vR[i]=readDelay(tankR_[i],tankPosR_[i],dr);
            dampL_[i]+=lp*(vL[i]-dampL_[i]);
            dampR_[i]+=lp*(vR[i]-dampR_[i]);
            sumL+=dampL_[i];sumR+=dampR_[i];
        }
        // Householder 8x8 matrix, spectral radius 1; decay from RT60, not arbitrary FB.
        const float hsL=sumL*0.25f,hsR=sumR*0.25f;
        float wetL=0.0f,wetR=0.0f;
        for(int i=0;i<8;i++){
            const float fbL=cachedFbL_[i], fbR=cachedFbR_[i];
            float vfbL=(dampL_[i]-hsL)*fbL;
            float vfbR=(dampR_[i]-hsR)*fbR;
            const float sign=(i&1)?-1.0f:1.0f;
            tankL_[i][tankPosL_[i]]=std::clamp(inL*0.36f*sign+vfbL*0.94f+vfbR*0.06f,-6.0f,6.0f);
            tankR_[i][tankPosR_[i]]=std::clamp(inR*0.36f*sign+vfbR*0.94f+vfbL*0.06f,-6.0f,6.0f);
            tankPosL_[i]=(tankPosL_[i]+1)%tankL_[i].size();
            tankPosR_[i]=(tankPosR_[i]+1)%tankR_[i].size();
            wetL+=vL[i]*sign;
            wetR+=vR[i]*((i&2)?1.0f:-1.0f);
        }
        // Stronger diffuse tail, clearer early reflections; keep wet return independent of dry.
        const float tailGain=(type==0?0.31f:(type==1?0.47f:0.42f));
        wetL=wetL*tailGain+earlyL*(type==0?0.48f:0.29f);
        wetR=wetR*tailGain+earlyR*(type==0?0.48f:0.29f);
        for(int i=0;i<4;i++){
            const float base=(type==0?0.43f:(type==1?0.69f:0.60f));
            const float g=std::clamp(base+(diffusion-.5f)*.25f,.23f,.84f);
            wetL=allpass(wetL,outDiffL_[i],odPosL_[i],g);
            wetR=allpass(wetR,outDiffR_[i],odPosR_[i],g);
        }
        const float cleanL=wetL-dcXL_+0.995f*dcYL_;
        const float cleanR=wetR-dcXR_+0.995f*dcYR_;
        dcXL_=wetL;dcYL_=cleanL;dcXR_=wetR;dcYR_=cleanR;
        // Output M/S width, with .5 = unmodified legacy response.
        const float mid=(cleanL+cleanR)*.5f,side=(cleanL-cleanR)*.5f;
        const float width=std::clamp(.25f+1.5f*stereoWidth,.25f,1.75f);
        const float wideL=mid+side*width,wideR=mid-side*width;
        // Keep legacy dry-gain contract used by wet-only AUX subtraction in StagePianoEngine.
        L=dryL*(1.0f-mix*0.28f)+wideL*(mix*1.02f);
        R=dryR*(1.0f-mix*0.28f)+wideR*(mix*1.02f);
    }
private:
    static float readDelay(const std::vector<float>& b,size_t write,float delay){
        const size_t n=b.size();
        float pos=static_cast<float>(write)-std::clamp(delay,2.0f,static_cast<float>(n-4));
        if(pos<0.0f)pos+=static_cast<float>(n);
        const size_t i=static_cast<size_t>(pos)%n;
        return b[i]+(b[(i+1)%n]-b[i])*(pos-std::floor(pos));
    }
    static float allpass(float in,std::vector<float>& buf,size_t& pos,float g){
        float old=buf[pos];float out=old-g*in;
        buf[pos]=in+g*out;pos=(pos+1)%buf.size();return out;
    }
    float sr_=48000.0f,phase_=0.0f;
    std::vector<float> preL_,preR_;size_t prePos_=0;
    std::vector<float> preDiffL_[4],preDiffR_[4],outDiffL_[4],outDiffR_[4];
    size_t pdPosL_[4]{},pdPosR_[4]{},odPosL_[4]{},odPosR_[4]{};
    std::vector<float> tankL_[8],tankR_[8];
    size_t tankPosL_[8]{},tankPosR_[8]{};
    float baseL_[8]{},baseR_[8]{},dampL_[8]{},dampR_[8]{};
    float dcXL_=0,dcYL_=0,dcXR_=0,dcYR_=0;
    int cachedType_=-1;
    float cachedSize_=-1.0f,cachedDamp_=-1.0f,cachedDecay_=-1.f,cachedScale_=1.0f,cachedLp_=0.4f;
    float cachedFbL_[8]{},cachedFbR_[8]{};
    StageAtmosphericShimmer shimmerEngine_;
    bool shimmerReady_ = true;
    float shSize_=-1.f,shDamp_=-1.f,shPre_=-1.f,shAmt_=-1.f;
};


// Common stereo colour effects, available to MASTER, SYNTH and ORGAN.
class StageColorEffects {
public:
    void init(float sr) { sr_ = sr > 8000.f ? sr : 48000.f; phase_=0.f; }
    void processStereo(float& l,float& r, bool driveOn,float drive,
                       bool panOn,float rate,float depth) {
        if(driveOn) {
            const float g=1.f+std::clamp(drive,0.f,1.f)*5.f;
            const float norm=std::tanh(g);
            l=std::tanh(l*g)/norm; r=std::tanh(r*g)/norm;
        }
        if(panOn) {
            phase_+=std::clamp(rate,.05f,12.f)/sr_;
            if(phase_>=1.f) phase_-=1.f;
            const float d=std::clamp(depth,0.f,1.f);
            const float sw=std::sin(6.28318530718f*phase_);
            l*=1.f-d*.5f*(1.f+sw);
            r*=1.f-d*.5f*(1.f-sw);
        }
    }
private: float sr_=48000.f,phase_=0.f;
};

// Stereo modulated short delay (flanger). Circular buffers allocated only during init().
// processStereo() does not allocate, lock, or perform system calls.
class StageFlangerEffect {
public:
    void init(float sr) {
        sr_ = std::max(8000.f, sr);
        const size_t n=static_cast<size_t>(std::ceil(sr_*.022f))+8;
        left_.assign(n,0.f); right_.assign(n,0.f); write_=0;phase_=0.f;
    }
    void processStereo(float& l,float& r,float rate,float depth,float feedback,float mix){
        if(left_.empty() || mix<=.0001f) return;
        rate=std::clamp(rate,.05f,5.f); depth=std::clamp(depth,0.f,1.f);
        feedback=std::clamp(feedback,-.85f,.85f);mix=std::clamp(mix,0.f,1.f);
        phase_+=rate/sr_; if(phase_>=1.f)phase_-=1.f;
        const float phaseL=std::sin(6.28318530718f*phase_);
        const float phaseR=std::sin(6.28318530718f*(phase_+.25f));
        const size_t n=left_.size();
        const auto read=[n,this](const std::vector<float>& buf,float ms){
            float back=ms*.001f*sr_;
            const float pos=static_cast<float>(write_)+static_cast<float>(n)-back;
            const float fixed=pos-std::floor(pos/static_cast<float>(n))*static_cast<float>(n);
            const size_t a=static_cast<size_t>(fixed)%n,b=(a+1)%n;
            return buf[a]+(buf[b]-buf[a])*(fixed-static_cast<float>(a));
        };
        const float delayL=1.5f+depth*(6.f+4.f*phaseL);
        const float delayR=1.5f+depth*(6.f+4.f*phaseR);
        const float wetL=read(left_,delayL), wetR=read(right_,delayR);
        left_[write_]=std::clamp(l+wetL*feedback,-3.f,3.f);
        right_[write_]=std::clamp(r+wetR*feedback,-3.f,3.f);
        write_=(write_+1)%n;
        l+=wetL*mix*.7f; r+=wetR*mix*.7f;
    }
private:
    float sr_=48000.f,phase_=0.f;
    std::vector<float> left_,right_;
    size_t write_=0;
};

// Independent effects chain for one instrument (SYNTH / ORGAN bus FX), with per-source
// wet bus sends. v36: it is processed again (it had been disconnected since Studio 7.3).
//  - Switching a section ON/OFF fades its wet in 10 ms (no click).
//  - Delay and reverb tails ring out after the section is switched off.
//  - A section whose input has been silent longer than its tail costs no CPU.
// Delays and reverbs keep their state between notes; only dry audio is bypassed.
class StageModuleFxRack {
public:
    void init(float sr) {
        sr_ = sr > 8000.f ? sr : 48000.f;
        mod_.init(sr_); delay_.init(sr_); reverb_.init(sr_); color_.init(sr_); flanger_.init(sr_);
        for (auto& g : sec_) g = Section{};
        step_ = 1.f / (.010f * sr_);
    }
    /** True while any section is enabled or still ringing (call once per block). */
    bool busy(const ModuleFxConfig& c) const {
        if (c.chorusEnabled || c.phaserEnabled || c.tremoloEnabled || c.flangerEnabled || c.delayEnabled ||
            c.reverbEnabled || c.driveEnabled || c.autoPanEnabled) return true;
        for (const auto& g : sec_) if (g.gate > 0.f || g.hold > 0) return true;
        return false;
    }
    void process(float& wetL,float& wetR, const float in[3][2],const ModuleFxConfig& c) {
        wetL=wetR=0.f;
        // ---- modulation bus: chorus / phaser / tremolo / flanger (wet = processed - input)
        {
            Section& g=sec_[0];
            const bool on=c.chorusEnabled||c.phaserEnabled||c.tremoloEnabled||c.flangerEnabled;
            if(on)modCfg_=c;                     // fading out keeps the last settings
            if(advance(g,on,in[0][0],in[0][1],.5f)){
                float l=in[0][0],r=in[0][1];
                const auto& m=modCfg_;
                if(m.chorusEnabled||m.phaserEnabled||m.tremoloEnabled)
                    mod_.processStereo(l,r,m.tremoloEnabled,m.tremoloRate,m.tremoloDepth,
                                       m.phaserEnabled,m.phaserRate,m.phaserDepth,m.phaserFeedback,m.phaserMix,
                                       m.chorusEnabled,m.chorusRate,m.chorusDepth,m.chorusMix,
                                       2,.85f,.08f,9500.f,16.f);
                if(m.flangerEnabled)flanger_.processStereo(l,r,m.flangerRate,m.flangerDepth,m.flangerFeedback,m.flangerMix);
                wetL+=(l-in[0][0])*g.gate;wetR+=(r-in[0][1])*g.gate;
            }
        }
        // ---- delay bus: input ramps with the switch, the echoes ring out
        {
            Section& g=sec_[1];
            if(c.delayEnabled)delayCfg_=c;
            const float repeats=std::clamp(6.f/(1.05f-delayCfg_.delayFeedback),4.f,40.f);
            if(advance(g,c.delayEnabled,in[1][0],in[1][1],.5f+delayCfg_.delayMs*.001f*(1.f+repeats))){
                const float l0=in[1][0]*g.gate,r0=in[1][1]*g.gate;
                float l=l0,r=r0;
                delay_.processStereo(l,r,true,delayCfg_.delayMs,delayCfg_.delayFeedback,.35f,std::max(delayCfg_.delayMix,.001f),true);
                wetL+=l-l0;wetR+=r-r0;
            }
        }
        // ---- reverb bus (Room / Plate / Hall / Shimmer)
        {
            Section& g=sec_[2];
            if(c.reverbEnabled)reverbCfg_=c;
            const int type=std::clamp(reverbCfg_.reverbType,0,3);
            if(advance(g,c.reverbEnabled,in[2][0],in[2][1],type==3?28.f:type==2?13.f:type==1?9.f:5.f)){
                const float l0=in[2][0]*g.gate,r0=in[2][1]*g.gate;
                float l=l0,r=r0;
                const float mix=std::max(reverbCfg_.reverbMix,.001f);
                reverb_.processStereo(l,r,true,type,mix,reverbCfg_.reverbSize,.40f,18.f,.3f);
                const float gain=1.f-mix*.28f;   // every type, Shimmer included
                wetL+=l-l0*gain;wetR+=r-r0*gain;
            }
        }
        // ---- drive & auto-pan on the sum of the three buses
        {
            Section& g=sec_[3];
            const bool on=c.driveEnabled||c.autoPanEnabled;
            if(on)colorCfg_=c;
            const float mixIn[2]={(in[0][0]+in[1][0]+in[2][0])*.3333f,(in[0][1]+in[1][1]+in[2][1])*.3333f};
            if(advance(g,on,mixIn[0],mixIn[1],.05f)){
                float l=mixIn[0],r=mixIn[1];
                color_.processStereo(l,r,colorCfg_.driveEnabled,colorCfg_.driveAmount,colorCfg_.autoPanEnabled,colorCfg_.autoPanRate,colorCfg_.autoPanDepth);
                wetL+=(l-mixIn[0])*g.gate;wetR+=(r-mixIn[1])*g.gate;
            }
        }
    }
private:
    struct Section { float gate=0.f; int hold=0; };
    // Moves the switch ramp; returns true while the section must be processed.
    bool advance(Section& g,bool on,float xL,float xR,float tailSec){
        g.gate=on?std::min(1.f,g.gate+step_):std::max(0.f,g.gate-step_);
        if(std::abs(xL)+std::abs(xR)>2.e-6f && g.gate>0.f)g.hold=int(tailSec*sr_);
        else if(g.hold>0)--g.hold;
        return g.gate>0.f||g.hold>0;
    }
    float sr_=48000.f,step_=.002f;
    Section sec_[4]{};
    ModuleFxConfig modCfg_{},delayCfg_{},reverbCfg_{},colorCfg_{};
    ModulationRack mod_;
    StereoDelayEffect delay_;
    StageReverbEffect reverb_;
    StageColorEffects color_;
    StageFlangerEffect flanger_;
};

} // namespace SonusDSP