// MT-32 layer engine on libmt32emu (Munt, LGPL-2.1+). See Mt32Engine.h.
#include "Mt32Engine.h"

#include <mt32emu.h>

#include <algorithm>
#include <atomic>
#include <iterator>
#include <cmath>
#include <filesystem>
#include <mutex>

namespace SonusDSP {
namespace fs = std::filesystem;

namespace {
std::mutex romMutex;
const MT32Emu::ROMImage* controlRom = nullptr;
const MT32Emu::ROMImage* pcmRom = nullptr;
Mt32RomStatus romStatus;

std::string describe(const MT32Emu::ROMInfo* info) {
    if (!info) return {};
    return std::string(info->description ? info->description : info->shortName ? info->shortName : "ROM");
}

// Timbre temporary area of Part 1: sysex 04 00 00h (7-bit), decoded 0x10000.
constexpr uint32_t kTimbreTempSysex = 0x040000;
constexpr uint32_t kTimbreTempDecoded = 0x10000;

// Per-byte maxima of one partial (MT-32 MIDI implementation, TIMBRE PARTIAL).
constexpr uint8_t kPartialMax[MT32_PARTIAL_BYTES] = {
    96, 100, 16, 1, 3, 127, 100, 14,                         // WG
    10, 100, 4, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // pitch env (depth, velo, time kf, T1-4, L0-L3/sus, end)
    100, 100, 100,                                           // pitch LFO
    100, 30, 14, 127, 14, 100, 100, 4, 4, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // TVF
    100, 100, 127, 12, 127, 12, 4, 4, 100, 100, 100, 100, 100, 100, 100, 100, 100};    // TVA

std::atomic<uint32_t> mt32RevisionCounter{1};
} // namespace

int mt32TimbreMax(int offset) {
    if (offset < 0 || offset >= MT32_TIMBRE_BYTES) return 0;
    if (offset < 10) return 127;                               // name
    if (offset < 12) return 12;                                // structures 1-13
    if (offset == 12) return 15;                               // partial mute
    if (offset == 13) return 1;                                // env mode
    return kPartialMax[(offset - MT32_TIMBRE_COMMON) % MT32_PARTIAL_BYTES];
}

void mt32ClampTimbre(Mt32Timbre& t) {
    for (int i = 0; i < MT32_TIMBRE_BYTES; ++i) {
        int v = std::min<int>(t[size_t(i)], mt32TimbreMax(i));
        if (i < 10 && v < 32) v = 32;
        t[size_t(i)] = uint8_t(v);
    }
}

Mt32Timbre mt32InitTimbre() {
    Mt32Timbre t{};
    const char* name = "INIT SAW  ";
    for (int i = 0; i < 10; ++i) t[size_t(i)] = uint8_t(name[i]);
    t[10] = 0; t[11] = 0; t[12] = 1; t[13] = 0;               // S+S, only partial 1
    static const uint8_t partial[MT32_PARTIAL_BYTES] = {
        36, 50, 11, 1, 1, 0, 0, 7,                            // C4, fine 0, key follow 1, bender on, SAW
        0, 0, 0, 0, 0, 0, 0, 50, 50, 50, 50, 50,              // pitch env off
        50, 0, 30,                                            // LFO (mod wheel vibrato)
        70, 0, 11, 64, 7, 30, 30, 0, 0, 0, 30, 40, 40, 30, 100, 80, 60, 60,   // TVF
        100, 50, 64, 12, 64, 12, 0, 0, 1, 30, 30, 30, 25, 100, 100, 100, 90}; // TVA
    for (int p = 0; p < 4; ++p)
        std::copy(std::begin(partial), std::end(partial), t.begin() + MT32_TIMBRE_COMMON + p * MT32_PARTIAL_BYTES);
    return t;
}

std::string mt32TimbreName(const Mt32Timbre& t) {
    std::string s;
    for (int i = 0; i < 10; ++i) s += char(t[size_t(i)] >= 32 && t[size_t(i)] < 127 ? t[size_t(i)] : ' ');
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

std::string mt32TimbreToHex(const Mt32Timbre& t) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    s.reserve(MT32_TIMBRE_BYTES * 2);
    for (uint8_t b : t) { s += digits[b >> 4]; s += digits[b & 15]; }
    return s;
}

bool mt32TimbreFromHex(const std::string& hex, Mt32Timbre& t) {
    if (hex.size() != size_t(MT32_TIMBRE_BYTES) * 2) return false;
    auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    Mt32Timbre out{};
    for (int i = 0; i < MT32_TIMBRE_BYTES; ++i) {
        const int hi = nib(hex[size_t(2 * i)]), lo = nib(hex[size_t(2 * i + 1)]);
        if (hi < 0 || lo < 0) return false;
        out[size_t(i)] = uint8_t(hi * 16 + lo);
    }
    mt32ClampTimbre(out);
    t = out;
    return true;
}

uint32_t nextMt32Revision() { return mt32RevisionCounter.fetch_add(1) + 1; }

bool Mt32Roms::load(const std::vector<std::string>& folders) {
    std::lock_guard<std::mutex> lock(romMutex);
    romStatus.folders = folders;
    if (controlRom && pcmRom) return true;                 // loaded once per process
    // Only complete (non-split) MT-32 / CM-32L ROM images are accepted.
    const MT32Emu::ROMImage* control = nullptr;
    const MT32Emu::ROMImage* pcm = nullptr;
    std::vector<std::string> seen;
    for (const auto& folder : folders) {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(folder, ec)) {
            if (!entry.is_regular_file()) continue;
            const auto size = entry.file_size(ec);
            if (ec || size < 32768 || size > 4 * 1024 * 1024) continue;
            auto* file = new MT32Emu::FileStream();
            if (!file->open(entry.path().string().c_str())) { delete file; continue; }
            const MT32Emu::ROMImage* image = MT32Emu::ROMImage::makeROMImage(file);
            const MT32Emu::ROMInfo* info = image ? image->getROMInfo() : nullptr;
            if (!info || info->pairType != MT32Emu::ROMInfo::Full) {
                if (image) MT32Emu::ROMImage::freeROMImage(image);
                delete file;
                continue;
            }
            seen.push_back(entry.path().filename().string() + " = " + describe(info));
            if (info->type == MT32Emu::ROMInfo::Control && !control) control = image;
            else if (info->type == MT32Emu::ROMInfo::PCM && !pcm) pcm = image;
            else { MT32Emu::ROMImage::freeROMImage(image); delete file; }   // duplicates
        }
    }
    if (!control || !pcm) {
        romStatus.loaded = false;
        romStatus.message = std::string(control ? "Falta la PCM ROM. " : "Falta la Control ROM. ") +
            (pcm || control ? "" : "No se encontraron ROMs del MT-32. ") +
            "Copia tus volcados (p. ej. MT32_CONTROL.ROM y MT32_PCM.ROM) en una de las carpetas y reinicia la app.";
        if (control) MT32Emu::ROMImage::freeROMImage(control);
        if (pcm) MT32Emu::ROMImage::freeROMImage(pcm);
        return false;
    }
    controlRom = control; pcmRom = pcm;
    romStatus.loaded = true;
    romStatus.control = describe(control->getROMInfo());
    romStatus.pcm = describe(pcm->getROMInfo());
    romStatus.message = "ROMs cargadas: " + romStatus.control + " + " + romStatus.pcm;
    // Timbre names straight from the control ROM (group A and B, 64 each).
    MT32Emu::Synth probe;
    romStatus.sounds.clear();
    if (probe.open(*controlRom, *pcmRom)) {
        char name[32];
        for (int group = 0; group < 2; ++group)
            for (int n = 0; n < 64; ++n)
                romStatus.sounds.push_back(probe.getSoundName(name, MT32Emu::Bit8u(group), MT32Emu::Bit8u(n)) ? std::string(name) : "#" + std::to_string(group * 64 + n + 1));
        probe.close();
    }
    return true;
}

Mt32RomStatus Mt32Roms::status() {
    std::lock_guard<std::mutex> lock(romMutex);
    return romStatus;
}

bool Mt32Roms::readTimbre(int program, Mt32Timbre& out) {
    std::lock_guard<std::mutex> lock(romMutex);
    if (!controlRom || !pcmRom) return false;
    MT32Emu::Synth probe;
    if (!probe.open(*controlRom, *pcmRom)) return false;
    // Program change on Part 1 (MIDI channel 2) loads the timbre into its temporary area.
    probe.playMsgOnPart(0, 0xC, uint8_t(std::clamp(program, 0, 127)), 0);
    probe.readMemory(kTimbreTempDecoded, MT32_TIMBRE_BYTES, out.data());
    probe.close();
    mt32ClampTimbre(out);
    return true;
}

// ---------------------------------------------------------------- layer engine
struct Mt32LayerEngine::Impl {
    MT32Emu::Synth synth;
    std::unique_ptr<MT32Emu::SampleRateConverter> converter;
    std::vector<float> interleaved;
    int program = -1;
    int bend = 0x2000;
    int wheel = -1;
    // Part 1 listens on MIDI channel 2 (MT-32 default): status bytes carry channel 1.
    void send(uint8_t status, uint8_t d1, uint8_t d2) {
        synth.playMsgOnPart(0, uint8_t(status >> 4), d1, d2);
    }
};

Mt32LayerEngine::Mt32LayerEngine() : impl_(std::make_unique<Impl>()) {}
Mt32LayerEngine::~Mt32LayerEngine() {
    if (impl_) { impl_->converter.reset(); impl_->synth.close(); }
}

std::shared_ptr<Mt32LayerEngine> Mt32LayerEngine::create(double sampleRate) {
    std::lock_guard<std::mutex> lock(romMutex);
    if (!controlRom || !pcmRom) return nullptr;
    std::shared_ptr<Mt32LayerEngine> engine(new Mt32LayerEngine());
    auto& d = *engine->impl_;
    if (!d.synth.open(*controlRom, *pcmRom, 32u /* MT-32 partial count */, MT32Emu::AnalogOutputMode_ACCURATE)) return nullptr;
    d.synth.setReverbEnabled(true);       // the MT-32's own reverb is part of its sound
    d.converter = std::make_unique<MT32Emu::SampleRateConverter>(d.synth, sampleRate,
        MT32Emu::SamplerateConversionQuality_GOOD);
    d.interleaved.assign(2 * 8192, 0.f);
    return engine;
}

void Mt32LayerEngine::setProgram(int program) {
    program = std::clamp(program, 0, 127);
    if (program == impl_->program) return;
    impl_->program = program;
    impl_->send(0xC0, uint8_t(program), 0);
}
void Mt32LayerEngine::setTimbre(int baseProgram, const Mt32Timbre& timbre) {
    // Program change first (patch defaults: key shift, bender range, reverb switch), then
    // the edited timbre as one Roland DT1 message to Part 1's timbre temporary area.
    impl_->program = -1;
    setProgram(baseProgram);
    impl_->program = -1;                         // the next setProgram() reloads the ROM timbre
    std::array<uint8_t, MT32_TIMBRE_BYTES + 10> msg{};
    size_t n = 0;
    msg[n++] = 0xF0; msg[n++] = 0x41; msg[n++] = 0x10; msg[n++] = 0x16; msg[n++] = 0x12;
    const uint8_t addr[3] = {uint8_t((kTimbreTempSysex >> 16) & 0x7f), uint8_t((kTimbreTempSysex >> 8) & 0x7f), uint8_t(kTimbreTempSysex & 0x7f)};
    unsigned sum = 0;
    for (uint8_t a : addr) { msg[n++] = a; sum += a; }
    for (uint8_t b : timbre) { msg[n++] = uint8_t(b & 0x7f); sum += b & 0x7f; }
    msg[n++] = uint8_t((128 - (sum & 0x7f)) & 0x7f);
    msg[n++] = 0xF7;
    impl_->synth.playSysexNow(msg.data(), MT32Emu::Bit32u(n));
}

void Mt32LayerEngine::noteOn(int note, int velocity) {
    impl_->send(0x90, uint8_t(std::clamp(note, 0, 127)), uint8_t(std::clamp(velocity, 1, 127)));
}
void Mt32LayerEngine::noteOff(int note) { impl_->send(0x80, uint8_t(std::clamp(note, 0, 127)), 0); }
void Mt32LayerEngine::sustain(bool down) { impl_->send(0xB0, 64, down ? 127 : 0); }
void Mt32LayerEngine::setBend(float semitones) {
    const int value = std::clamp(0x2000 + int(std::lround(semitones / 12.f * 8192.f)), 0, 0x3fff);
    if (value == impl_->bend) return;
    impl_->bend = value;
    impl_->send(0xE0, uint8_t(value & 0x7f), uint8_t(value >> 7));
}
void Mt32LayerEngine::setModWheel(float amount) {
    const int value = std::clamp(int(std::lround(amount * 127.f)), 0, 127);
    if (value == impl_->wheel) return;
    impl_->wheel = value;
    impl_->send(0xB0, 1, uint8_t(value));
}
void Mt32LayerEngine::allNotesOff() { impl_->send(0xB0, 123, 0); }
bool Mt32LayerEngine::active() { return impl_->synth.isActive(); }

void Mt32LayerEngine::render(float* left, float* right, unsigned numFrames) {
    auto& d = *impl_;
    unsigned done = 0;
    while (done < numFrames) {
        const unsigned take = std::min<unsigned>(numFrames - done, unsigned(d.interleaved.size() / 2));
        d.converter->getOutputSamples(d.interleaved.data(), take);
        for (unsigned i = 0; i < take; ++i) {
            left[done + i] += d.interleaved[2 * i];
            right[done + i] += d.interleaved[2 * i + 1];
        }
        done += take;
    }
}

} // namespace SonusDSP
