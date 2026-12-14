#pragma once
// Roland MT-32 layer engine (synthesis type 6) on Munt's libmt32emu
// (LGPL-2.1+, third_party/mt32emu). libmt32emu is a bit-accurate emulation of the
// LA32 chip, its PCM partials, TVA/TVF/TVP envelopes and the MT-32 reverb, driven
// by the timbre data of the MT-32 control ROM.
//
// ROMs: the MT-32 control ROM and PCM ROM are Roland's copyrighted firmware and are
// NOT part of this project. Place your own dumps (e.g. MT32_CONTROL.ROM and
// MT32_PCM.ROM) in <project>/roms/mt32 or <user data>/roms/mt32; they are
// identified by their SHA-1 like in Munt. Without ROMs the type stays silent.
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace SonusDSP {

// v38 editable MT-32 timbre: the 246-byte TIMBRE block of the MT-32 MIDI implementation
// (common 14 bytes: name[10], structure 1&2, structure 3&4, partial mute, env mode; then
// 4 partials x 58 bytes: WG 8, pitch env 12, pitch LFO 3, TVF 18, TVA 17). It is written
// to the Part 1 timbre temporary area (sysex 04 00 00h), as an editor would on a real MT-32.
constexpr int MT32_TIMBRE_BYTES = 246;
constexpr int MT32_TIMBRE_COMMON = 14;
constexpr int MT32_PARTIAL_BYTES = 58;
using Mt32Timbre = std::array<uint8_t, MT32_TIMBRE_BYTES>;
/** Largest legal value of each timbre byte (the name takes ASCII 32-127). */
int mt32TimbreMax(int offset);
/** Clamps every byte into its MT-32 range. */
void mt32ClampTimbre(Mt32Timbre& t);
/** A plain one-partial sawtooth timbre ("INIT SAW"). */
Mt32Timbre mt32InitTimbre();
std::string mt32TimbreName(const Mt32Timbre& t);
std::string mt32TimbreToHex(const Mt32Timbre& t);
bool mt32TimbreFromHex(const std::string& hex, Mt32Timbre& t);
uint32_t nextMt32Revision();

struct Mt32RomStatus {
    bool loaded = false;
    std::string control;               // ROM description, e.g. "MT-32 Control v1.07"
    std::string pcm;
    std::string message;               // what was found / missing
    std::vector<std::string> folders;  // where ROMs are searched
    std::vector<std::string> sounds;   // 128 timbre names (group A 0-63, group B 64-127)
};

/** Process-wide ROM images. Load on a control thread before audio starts. */
class Mt32Roms {
public:
    static bool load(const std::vector<std::string>& folders);
    static Mt32RomStatus status();
    /** The ROM timbre of a program (0-127) as an editable block. False without ROMs. */
    static bool readTimbre(int program, Mt32Timbre& out);
};

class Mt32LayerEngine {
public:
    /** Opens an emulated MT-32 at the host rate (control thread). Null without ROMs. */
    static std::shared_ptr<Mt32LayerEngine> create(double sampleRate);
    ~Mt32LayerEngine();
    Mt32LayerEngine(const Mt32LayerEngine&) = delete;
    Mt32LayerEngine& operator=(const Mt32LayerEngine&) = delete;

    // Audio thread only. The layer plays Part 1 of its own MT-32.
    void setProgram(int program);              // 0-127 (group A 1-64, group B 1-64)
    /** v38: plays an edited timbre on Part 1 (program change to `baseProgram` for the
     *  patch defaults, then the timbre written to the timbre temporary area). */
    void setTimbre(int baseProgram, const Mt32Timbre& timbre);
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void sustain(bool down);
    void setBend(float semitones);             // MT-32 default bender range: 12 semitones
    void setModWheel(float amount);            // 0..1
    void allNotesOff();
    bool active();
    /** Adds numFrames stereo frames into left / right. */
    void render(float* left, float* right, unsigned numFrames);

private:
    Mt32LayerEngine();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace SonusDSP
