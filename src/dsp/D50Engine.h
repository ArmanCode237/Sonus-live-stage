#pragma once
// v45 Roland D-50 layer engine: native LA synthesis of a whole D-50 patch (Upper + Lower
// tone, 2 partials each, the 7 structures with ring modulation, TVF / TVA / pitch
// envelopes, the three LFOs, key modes, chorus, EQ and the patch reverb) on PicoFaceD5
// (Michi71, GPL-3.0-or-later, third_party/picofaced5). It lives inside the LA · MT-32
// engine (synthesis type 6, SynthLayerConfig::d50Native): the layer plays the 448 raw
// bytes of a D-50 patch instead of an MT-32 timbre. Munt still plays the MT-32 timbres.
//
// The engine is calibrated at the D-50's 32 kHz: it renders there and is resampled to
// the host rate with a 32-tap Kaiser-windowed sinc (flat to ~12.5 kHz, -3 dB near 15 kHz).
//
// ROMs: synth partials need none. PCM partials read the D-50's wave ROM (Roland's
// copyrighted data, NOT part of this project): put your own dumps of IC30 + IC29 (or the
// combined IC30 of late boards) in <project>/roms/d50 or <user data>/roms/d50; they are
// identified by CRC32 and decoded at start-up. Without them the PCM partials are silent.
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace SonusDSP {

constexpr int D50_PATCH_BYTES = 448;          // seven 64-byte blocks: U-P1 U-P2 U-COM L-P1 L-P2 L-COM PATCH
using D50PatchBytes = std::array<uint8_t, D50_PATCH_BYTES>;

std::string d50PatchToHex(const D50PatchBytes& p);
bool d50PatchFromHex(const std::string& hex, D50PatchBytes& p);
/** Patch name (18 characters, D-50 character set), trimmed. */
std::string d50PatchName(const D50PatchBytes& p);
uint32_t nextD50Revision();
/** v47: INIT patch (new D-50 sound from scratch: WHOLE, two SAW partials, filter open). */
D50PatchBytes d50InitPatch();
/** Partials that play PCM waves in the tones the key mode sounds: bit 0 U1, 1 U2, 2 L1, 3 L2
 *  (muted partials excluded). */
int d50PcmPartials(const D50PatchBytes& p);
/** Partials that sound at all (same bits). */
int d50ActivePartials(const D50PatchBytes& p);

struct D50PcmStatus {
    bool loaded = false;
    std::string message;
    std::vector<std::string> folders;
};

/** Process-wide decoded PCM space (262144 words). Load on a control thread before audio starts. */
class D50Pcm {
public:
    static bool load(const std::vector<std::string>& folders);
    static D50PcmStatus status();
};

class D50LayerEngine {
public:
    /** Control thread (the engine is 170 KB). */
    static std::shared_ptr<D50LayerEngine> create(double sampleRate);
    ~D50LayerEngine();
    D50LayerEngine(const D50LayerEngine&) = delete;
    D50LayerEngine& operator=(const D50LayerEngine&) = delete;

    // Audio thread only.
    /** A new `serial` loads the patch (what sounds stops); a new `revision` with the same
     *  serial is a live edit (what sounds goes on, as a SysEx edit on the D-50). */
    void setPatch(const D50PatchBytes& patch, uint32_t serial, uint32_t revision);
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void sustain(bool down);
    /** v47: bender position -1..1 (scaled by the patch's own bender range, pb[26]) plus a fixed
     *  offset in semitones (module tune, layer detune). */
    void setBend(float bend, float offsetSemitones);
    void setModWheel(float amount);            // 0..1
    void setAftertouch(float amount);          // 0..1, channel pressure
    void allNotesOff();
    /** v54: notes each tone may hold (DUAL: one Upper + one Lower voice per note), 1..kMaxPolyphony.
     *  The D-50 itself had 16 in WHOLE and 8 in the other key modes; here the layer's voice budget
     *  (Settings > voices) sets it. A lower count only refuses new notes. */
    void setPolyphony(int notes);
    static constexpr int kMaxPolyphony = 32;
    /** v54: voices sounding now (Upper + Lower), for the voice meter. */
    int voicesSounding() const;
    bool active() const;
    /** Adds numFrames stereo frames into left / right at the host rate. */
    void render(float* left, float* right, unsigned numFrames);

private:
    D50LayerEngine();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace SonusDSP
