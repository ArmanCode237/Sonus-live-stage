#pragma once
// v39: the legacy SYNTH / ORGAN send effects (synthFx / organFx + their sends) become slots
// of the module's STUDIO RACK (module 1 = synth, 2 = organ): every enabled section goes to a
// free slot with the same algorithm and settings, its per-source sends become the slot's
// CANAL -> SLOT sends, and the legacy section is switched off. Sections that find no free
// slot stay as they were; a section that no source sends to (silent) is switched off without
// taking a slot. Returns how many sections were moved or switched off.
// Header-only (StageTypes.h only) so tests can check it without the app.
#include "StageTypes.h"
#include <algorithm>
#include <cmath>

namespace SonusDSP {

// ---- v39: legacy module send effects -> STUDIO RACK slots ------------------------------
// Same DSP classes on both sides (StageDspEffects): the slot settings below reproduce the
// legacy calls. Legacy wet = processed - input with the effect's own MIX; a slot runs the
// effect at MIX 1 and scales (processed - input) by its output, which is linear in MIX for
// every effect here, so output = legacy MIX (reverb: the slot runs at .78, so MIX / .78).
inline int migrateLegacyModuleFx(SynthPresetParams& p, int module) {
    if (module != 1 && module != 2) return 0;
    ModuleFxConfig& c = module == 1 ? p.synthFx : p.organFx;
    auto& rack = p.studioRacks[size_t(module)];
    const int sources = module == 1 ? SYNTH_LAYER_COUNT : 1;
    auto send = [&](int source, int bus) -> float {          // bus 0 MOD, 1 DELAY, 2 REVERB, 3 sum
        const FxSendLevels& s = module == 1 ? p.synthFxSends[size_t(source)] : p.organFxSends;
        const float v[3] = {s.modulation, s.delay, s.reverb};
        return std::clamp(bus == 3 ? (v[0] + v[1] + v[2]) / 3.f : v[bus], 0.f, 1.f);
    };
    auto n01 = [](float v, float lo, float hi) { return std::clamp((v - lo) / (hi - lo), 0.f, 1.f); };
    int moved = 0;
    auto place = [&](bool& enabled, int bus, auto&& setup) {
        if (!enabled) return;
        // A section no source sends to is silent: it is switched off without taking a slot
        // (the factory presets store empty sends, so their legacy reverb / delay never sounded).
        bool fed = false;
        for (int src = 0; src < sources; ++src) fed = fed || send(src, bus) > 1e-4f;
        if (!fed) { enabled = false; ++moved; return; }
        for (int slot = 0; slot < STUDIO_SLOTS; ++slot) {
            auto& s = rack.slots[size_t(slot)];
            if (s.type != 0) continue;
            s = StudioSlotConfig{};
            s.enabled = true;
            setup(s);
            for (int src = 0; src < STUDIO_MAX_SOURCES; ++src)
                rack.sends[size_t(src)][size_t(slot)] = src < sources ? send(src, bus) : 0.f;
            enabled = false;
            ++moved;
            return;
        }
    };
    // Modulation first, then colour, delay and reverb (the rack feeds each slot's return
    // into the following ones: echoes reach the reverb, as on a pedalboard).
    place(c.chorusEnabled, 0, [&](StudioSlotConfig& s) {
        s.type = 1; s.version = 2;
        s.p[0] = n01(c.chorusRate, .12f, 6.f); s.p[1] = std::clamp(c.chorusDepth, 0.f, 1.f);
        s.p[2] = .6f;                       // feedback .08
        s.p[3] = std::clamp(c.chorusMix, 0.f, 1.f);
        s.p[4] = .85f;                      // width
        s.p[5] = n01(9500.f, 2000.f, 16000.f);
        s.p[6] = .5f;                       // 2 voices
        s.p[8] = n01(16.f, 7.f, 28.f);      // 16 ms
    });
    place(c.phaserEnabled, 0, [&](StudioSlotConfig& s) {
        s.type = 2; s.version = 1;
        s.p[0] = n01(c.phaserRate, .1f, 6.f); s.p[1] = std::clamp(c.phaserDepth, 0.f, 1.f);
        s.p[2] = std::clamp(c.phaserFeedback / .8f, 0.f, 1.f); s.p[3] = std::clamp(c.phaserMix, 0.f, 1.f);
    });
    place(c.flangerEnabled, 0, [&](StudioSlotConfig& s) {
        s.type = 4; s.version = 1;
        s.p[0] = n01(c.flangerRate, .05f, 5.f); s.p[1] = std::clamp(c.flangerDepth, 0.f, 1.f);
        s.p[2] = n01(c.flangerFeedback, -.8f, .8f); s.p[3] = std::clamp(c.flangerMix, 0.f, 1.f);
    });
    place(c.tremoloEnabled, 0, [&](StudioSlotConfig& s) {
        s.type = 3; s.version = 1;
        s.p[0] = n01(c.tremoloRate, .5f, 14.f); s.p[1] = std::clamp(c.tremoloDepth, 0.f, 1.f); s.p[3] = 1.f;
    });
    place(c.driveEnabled, 3, [&](StudioSlotConfig& s) {
        s.type = 7; s.version = 1;
        s.p[0] = std::clamp(c.driveAmount, 0.f, 1.f); s.p[3] = 1.f;
    });
    place(c.autoPanEnabled, 3, [&](StudioSlotConfig& s) {
        s.type = 8; s.version = 1;
        s.p[0] = n01(c.autoPanRate, .05f, 12.f); s.p[1] = std::clamp(c.autoPanDepth, 0.f, 1.f); s.p[3] = 1.f;
    });
    place(c.delayEnabled, 1, [&](StudioSlotConfig& s) {
        // Version 1 (free time 40 + 1450 p3 ms): the legacy bus runs the delay without the
        // v4 feedback path, as version 1-3 slots do.
        s.type = 5; s.version = 1;
        s.p[0] = std::clamp(c.delayMix, 0.f, 1.f);
        s.p[2] = std::clamp(c.delayFeedback / .88f, 0.f, 1.f);
        s.p[3] = n01(c.delayMs, 40.f, 1490.f);
        s.p[4] = 1.f;                       // ping-pong, as the legacy bus
        s.p[5] = .35f;                      // damping
        s.p[6] = 0.f;                       // free time (no tempo sync)
    });
    place(c.reverbEnabled, 2, [&](StudioSlotConfig& s) {
        s.type = 6;
        const int type = std::clamp(c.reverbType, 0, 3);
        s.p[5] = (float(type) + .5f) / 4.f;  // ROOM / PLATE / HALL / SHIMMER
        if (type == 3) {                     // the legacy shimmer becomes Atmosphere v5
            s.version = SHIMMER_ENGINE_VERSION;
            s.p[0] = std::clamp(c.reverbMix, 0.f, 1.f);
            s.p[4] = std::clamp(c.reverbSize, 0.f, 1.f);
        } else {
            s.version = 1;
            s.p[0] = std::clamp(c.reverbMix / .78f, 0.f, 1.f);
            s.p[1] = .40f;                   // damping
            s.p[3] = 18.f / 240.f;           // pre-delay 18 ms
            s.p[4] = n01(c.reverbSize, .05f, 1.f);
        }
    });
    return moved;
}

} // namespace SonusDSP
