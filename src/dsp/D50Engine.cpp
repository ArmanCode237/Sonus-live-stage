// v45 D-50 layer engine on PicoFaceD5 (GPL-3.0-or-later). See D50Engine.h.
#include <cstring>
#include "D50Engine.h"

// PicoFaceD5: blocks of up to 128 samples, the effects in step with the voices (no lag:
// that was the FM-1's second-core split).
#define D5_MAX_BLOCK 128
#define D5_FX_LAG 0
// v54: each tone owns as many slots as a synth layer may play (SYNTH_MAX_VOICES_PER_LAYER); the
// layer's voice budget sets the polyphony (D50LayerEngine::setPolyphony).
#define D5_UPPER_SLOTS 32
#define D5_LOWER_SLOTS 32
#include "d5_engine/d5_patch.h"
#include "d5_engine/d5_patch_map.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>

namespace SonusDSP {
namespace fs = std::filesystem;

namespace {
constexpr int kBlockPatch = 6 * 64;                 // the patch block
constexpr float kD50Rate = 32000.f;
constexpr size_t kPcmWords = 262144;
constexpr size_t kPcmGuard = 4096;                  // zeros past the end (interpolation reads ahead)

// ---- the PCM space ------------------------------------------------------------------
std::mutex pcmMutex;
std::vector<int16_t> pcmSpace(kPcmWords + kPcmGuard, 0);   // zeros until the user's ROMs load
D50PcmStatus pcmStatus;

// CRC32 (zlib) of the known-good images, after de-doubling (PicoFaceD5 tools/d5_extract/d5_rom.py).
constexpr uint32_t kPcmA = 0x1461C0FBu;             // TC532000P-7469, IC30, lower 128K words
constexpr uint32_t kPcmB = 0xE50599BFu;             // TC532000P-7470, IC29, upper 128K words
constexpr uint32_t kPcmCombined = 0xE2AED2D9u;      // TC534000P-7477, IC30 on late boards, A + B

uint32_t crc32(const std::vector<uint8_t>& d) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (uint8_t b : d) c = table[(c ^ b) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// A doubled dump (a 256 KB mask ROM read out as 512 KB) folds to one copy.
void fold(std::vector<uint8_t>& d) {
    while (d.size() >= 2 && std::equal(d.begin(), d.begin() + std::ptrdiff_t(d.size() / 2), d.begin() + std::ptrdiff_t(d.size() / 2)))
        d.resize(d.size() / 2);
}

// The ROM holds 16-bit big-endian words whose bits the board routing permutes; the value is
// a sign bit and a 15-bit log2 magnitude (VOGONS t=77094, as d5_rom.py decodes it).
int16_t decodeWord(uint16_t raw) {
    uint32_t o = raw & 0x8000u;
    o |= (uint32_t(raw) << 8) & 0x4000u;
    o |= (uint32_t(raw) >> 1) & 0x3F80u;
    o |= (uint32_t(raw) << 1) & 0x007Eu;
    o |= (uint32_t(raw) >> 7) & 0x0001u;
    const double amp = std::pow(2.0, (double(o & 0x7FFFu) - 32767.0) / 2048.0);
    const double v = (o & 0x8000u) ? -amp : amp;
    return int16_t(std::clamp(int(v * 32767.0), -32767, 32767));
}

void decodeInto(const std::vector<uint8_t>& rom, int16_t* out, size_t words) {
    static std::vector<int16_t> lut;
    if (lut.empty()) {
        lut.resize(65536);
        for (uint32_t r = 0; r < 65536; ++r) lut[r] = decodeWord(uint16_t(r));
    }
    for (size_t i = 0; i < words && 2 * i + 1 < rom.size(); ++i) out[i] = lut[size_t(rom[2 * i]) << 8 | rom[2 * i + 1]];
}

std::atomic<uint32_t> revisionCounter{1};
} // namespace

// ---- patch helpers ------------------------------------------------------------------
std::string d50PatchToHex(const D50PatchBytes& p) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    s.reserve(p.size() * 2);
    for (uint8_t b : p) { s += digits[b >> 4]; s += digits[b & 15]; }
    return s;
}

bool d50PatchFromHex(const std::string& hex, D50PatchBytes& p) {
    if (hex.size() != p.size() * 2) return false;
    auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    D50PatchBytes out{};
    for (size_t i = 0; i < p.size(); ++i) {
        const int hi = nib(hex[2 * i]), lo = nib(hex[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = uint8_t((hi << 4 | lo) & 0x7F);
    }
    p = out;
    return true;
}

std::string d50PatchName(const D50PatchBytes& p) {
    static const char kCharset[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";
    std::string s;
    for (int i = 0; i < 18; ++i) { const uint8_t c = p[size_t(kBlockPatch + i)]; s += c < 64 ? kCharset[c] : '?'; }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

uint32_t nextD50Revision() { return revisionCounter.fetch_add(1); }

namespace {
// Structures 1..7 (stored 0..6): 1 S-S, 2 S-S ring, 3 P-S, 4 P-S ring, 5 S-P ring, 6 P-P, 7 P-P ring.
int partialBits(const D50PatchBytes& p, bool pcmOnly) {
    const int mode = p[size_t(kBlockPatch + 18)];
    const bool lower = !(mode == 0 || mode == 4);   // WHOLE and WHOLE-S play the Upper only
    int bits = 0;
    for (int tone = 0; tone < 2; ++tone) {
        if (tone == 1 && !lower) break;
        const int common = tone ? 5 * 64 : 2 * 64;
        const int s = std::min<int>(p[size_t(common + 10)], 6) + 1;
        const int on = p[size_t(common + 46)] & 3;
        const bool p1Pcm = s == 3 || s == 4 || s == 6 || s == 7;
        const bool p2Pcm = s == 5 || s == 6 || s == 7;
        if ((on & 1) && (!pcmOnly || p1Pcm)) bits |= 1 << (tone * 2);
        if ((on & 2) && (!pcmOnly || p2Pcm)) bits |= 2 << (tone * 2);
    }
    return bits;
}
} // namespace

int d50PcmPartials(const D50PatchBytes& p) { return partialBits(p, true); }
int d50ActivePartials(const D50PatchBytes& p) { return partialBits(p, false); }

// ---- ROM loading --------------------------------------------------------------------
bool D50Pcm::load(const std::vector<std::string>& folders) {
    std::lock_guard<std::mutex> lock(pcmMutex);
    pcmStatus.folders = folders;
    if (pcmStatus.loaded) return true;                     // once per process
    std::vector<uint8_t> a, b, combined;
    for (const auto& folder : folders) {
        std::error_code ec;
        if (!fs::is_directory(folder, ec)) continue;
        for (fs::recursive_directory_iterator it(folder, ec), end; it != end; it.increment(ec)) {
            if (ec || !it->is_regular_file(ec)) continue;
            const auto size = it->file_size(ec);
            if (ec || size < 65536 || size > 2u * 1024u * 1024u) continue;
            std::ifstream in(it->path(), std::ios::binary);
            std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            fold(data);
            const uint32_t crc = crc32(data);
            if (crc == kPcmA && a.empty()) a = std::move(data);
            else if (crc == kPcmB && b.empty()) b = std::move(data);
            else if (crc == kPcmCombined && combined.empty()) combined = std::move(data);
        }
    }
    if ((a.empty() || b.empty()) && !combined.empty()) {
        a.assign(combined.begin(), combined.begin() + std::ptrdiff_t(combined.size() / 2));
        b.assign(combined.begin() + std::ptrdiff_t(combined.size() / 2), combined.end());
    }
    if (a.empty() || b.empty()) {
        pcmStatus.loaded = false;
        pcmStatus.message = std::string(a.empty() && b.empty() ? "No se encontraron las ROMs de ondas del D-50. "
                                        : a.empty() ? "Falta la ROM PCM A (IC30). " : "Falta la ROM PCM B (IC29). ") +
            "Las parciales sintéticas suenan; las PCM quedan mudas. Copia tus volcados (IC30 + IC29, o la IC30 combinada) "
            "en una de las carpetas y reinicia la app.";
        return false;
    }
    std::vector<int16_t> space(kPcmWords + kPcmGuard, 0);
    decodeInto(a, space.data(), kPcmWords / 2);
    decodeInto(b, space.data() + kPcmWords / 2, kPcmWords / 2);
    pcmSpace.swap(space);
    pcmStatus.loaded = true;
    pcmStatus.message = "ROMs de ondas del D-50 cargadas (IC30 + IC29): parciales PCM disponibles.";
    return true;
}

D50PcmStatus D50Pcm::status() {
    std::lock_guard<std::mutex> lock(pcmMutex);
    return pcmStatus;
}

// v47 INIT patch for creating a D-50 sound from scratch: WHOLE, one tone of two sawtooth
// partials (S + S, the second 3 cents up), filter open, organ envelope, a little Small Hall.
D50PatchBytes d50InitPatch() {
    D50PatchBytes p{};
    constexpr int UP1 = 0x000, UP2 = 0x040, UCOM = 0x080, LP1 = 0x0C0, LP2 = 0x100, LCOM = 0x140, PATCH = 0x180;
    static const char kCharset[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";
    auto setName = [&](int base, int len, const char* name) {
        bool ended = false;
        for (int i = 0; i < len; ++i) {
            ended = ended || name[i] == 0;
            const char ch = ended ? ' ' : name[i];
            const char* hit = std::strchr(kCharset, ch);
            p[size_t(base + i)] = uint8_t(hit && ch ? hit - kCharset : 0);
        }
    };
    auto partial = [&](int base, int fine) {
        const uint8_t v[] = {
            36, uint8_t(fine), 11, 0, 0, 2, 1, 0, 0, 7,      // WG: pitch C4, fine, KF 1, no LFO, no P-ENV, bend normal, SAW, PCM 1, PW 0, PW velo 0
            0, 0, 7,                                         // PW LFO / depth / aftertouch
            100, 0, 11, 27, 7, 0, 0, 0, 0,                   // TVF: cutoff open, no reso, KF 1, bias C4 / 0, no env, velo, KFs
            0, 0, 0, 0, 0,  0, 0, 0, 0, 0,  0, 0, 7,         // TVF env T1-T5, L1-L3, sustain, end; LFO / depth; aftertouch
            100, 50, 27, 12,                                 // TVA level, velo 0, bias C4 / 0
            0, 50, 50, 50, 30, 100, 100, 100, 100, 0,        // TVA env T1-T5, L1-L3, sustain, end (organ-like)
            0, 0, 0, 0, 7};                                  // TVA vel / time KF, LFO, aftertouch
        static_assert(sizeof(v) == 54, "partial bytes 0-53");
        std::copy(std::begin(v), std::end(v), p.begin() + base);
    };
    auto common = [&](int base, const char* name) {
        setName(base, 10, name);
        const uint8_t v[] = {
            0, 0, 0, 0, 0, 0, 0,                             // structure S + S; P-ENV velo, time KF, T1-T4
            50, 50, 50, 50, 50,                              // P-ENV L0-L2, sustain, end (centre = no pitch change)
            0, 0, 0,                                         // P-Mod LFO depth, lever, aftertouch
            0, 50, 0, 0,  0, 50, 0, 0,  0, 50, 0, 0,         // LFO 1-3: TRI, rate 50, no delay, sync off
            5, 12, 8, 0, 12,                                 // EQ: low freq / gain 0 dB, high freq / Q / gain 0 dB
            0, 50, 50, 0,                                    // chorus 1, rate, depth, balance dry
            3, 50};                                          // both partials on, partial balance centred
        static_assert(sizeof(v) == 38, "common bytes 10-47");
        std::copy(std::begin(v), std::end(v), p.begin() + base + 10);
    };
    partial(UP1, 50); partial(UP2, 53); common(UCOM, "INIT TONE");
    partial(LP1, 50); partial(LP2, 53); common(LCOM, "INIT TONE");
    setName(PATCH, 18, "INIT PATCH");
    const uint8_t pb[] = {
        0, 24, 2, 2, 24, 24, 50, 50,                         // WHOLE, split C4, porta U+L, hold U+L, key shift 0 / 0, fine 0 / 0
        2, 12, 0, 0, 0, 20, 80, 50,                          // bend 2, AT bend 0, porta time 0, output 1, reverb Small Hall 20 %, volume 80, tone balance
        0, 0, 0};                                            // chase off
    static_assert(sizeof(pb) == 19, "patch bytes 18-36");
    std::copy(std::begin(pb), std::end(pb), p.begin() + PATCH + 18);
    return p;
}

// ---- the layer engine ---------------------------------------------------------------
struct D50LayerEngine::Impl {
    d5::Patch patch;
    d5::PatchSpec spec{};
    const int16_t* pcm = nullptr;
    bool configured = false;
    uint32_t serial = ~0u, revision = ~0u;
    float hostRate = 48000.f;
    // v47 32 kHz -> host: 32-tap Kaiser-windowed sinc (beta 8) at 256 phases, cutoff 0.47 of the
    // D-50's rate (15 kHz). Measured against the v45 Hermite + 2-pole 14 kHz low-pass on a band-limited
    // saw: flat to 12.5 kHz (was -3.6 / -4.4 dB) and images above 16.5 kHz at -65 / -75 dB (was -35 / -45).
    // fm1-d50 uses the same kind of filter (12 taps, beta 6) for this engine.
    static constexpr int kTaps = 32, kPhases = 256;
    std::vector<float> fir;                     // kPhases + 1 rows of kTaps (the last row = phase 1.0)
    float step = 32000.f / 48000.f;
    float phase = 0.f;
    float histL[kTaps] = {}, histR[kTaps] = {};
    float blockL[d5::Tone<16>::kMaxBlock] = {}, blockR[d5::Tone<16>::kMaxBlock] = {};
    int blockPos = 0, blockLen = 0;
    // Keys and the hold pedal (the engine itself has no pedal: the FM-1's glue held the notes).
    bool down[128] = {}, held[128] = {}, sep[128] = {};
    bool pedal = false;
    float bendNorm = 0.f, bendOffset = 0.f, bendApplied = 0.f, wheel = 0.f, pressure = 0.f;
    int tailFrames = 0;                 // the reverb and chorus ring on after the last voice

    void buildFir(double cutoff) {      // cutoff in cycles per input sample (0.47 = 15 kHz)
        auto bessel0 = [](double x) { double sum = 1.0, term = 1.0; for (int k = 1; k < 32; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; } return sum; };
        const double beta = 8.0, half = kTaps / 2.0, i0b = bessel0(beta), pi = 3.14159265358979323846;
        fir.assign(size_t(kPhases + 1) * kTaps, 0.f);
        for (int p = 0; p <= kPhases; ++p) {
            const double frac = double(p) / kPhases;
            double row[kTaps], sum = 0.0;
            for (int k = 0; k < kTaps; ++k) {
                const double x = double(k - (kTaps / 2 - 1)) - frac;            // taps n-15 .. n+16 around n + frac
                const double sinc = std::fabs(x) < 1e-9 ? 2.0 * cutoff : std::sin(2.0 * pi * cutoff * x) / (pi * x);
                const double r = x / half;
                const double w = std::fabs(r) >= 1.0 ? 0.0 : bessel0(beta * std::sqrt(1.0 - r * r)) / i0b;
                row[k] = sinc * w; sum += row[k];
            }
            for (int k = 0; k < kTaps; ++k) fir[size_t(p) * kTaps + size_t(k)] = float(row[k] / sum);   // unity gain at DC
        }
    }
    static void push(float* hist, float in) {
        for (int k = 0; k + 1 < kTaps; ++k) hist[k] = hist[k + 1];
        hist[kTaps - 1] = in;
    }
    void nextInput() {
        if (blockPos >= blockLen) {
            blockLen = d5::Tone<16>::kMaxBlock;
            std::fill(blockL, blockL + blockLen, 0.f);
            std::fill(blockR, blockR + blockLen, 0.f);
            if (configured) patch.render_block(blockL, blockR, blockLen, nullptr);
            blockPos = 0;
        }
        push(histL, blockL[blockPos]);
        push(histR, blockR[blockPos]);
        ++blockPos;
    }
    void interpolate(float t, float& l, float& r) const {
        const float pos = t * kPhases;
        const int p = std::min(kPhases - 1, int(pos));
        const float mix = pos - float(p);
        const float* a = &fir[size_t(p) * kTaps];
        const float* b = a + kTaps;
        float sl = 0.f, sr = 0.f;
        for (int k = 0; k < kTaps; ++k) {
            const float c = a[k] + (b[k] - a[k]) * mix;
            sl += c * histL[k]; sr += c * histR[k];
        }
        l = sl; r = sr;
    }
    // The patch's Hold Mode (pb[21]: 0 U, 1 L, 2 UL), as the firmware (0x249F) and fm1-d50 apply it:
    // WHOLE and DUAL hold both tones; the split and separate modes only the tone(s) it names.
    bool holds(int note) const {
        if (spec.key_mode != d5::KeyMode::kSplit) return true;
        const bool upper = sep[note] || (!spec.separate && note >= spec.split_point);
        return upper ? spec.hold_mode != 1 : spec.hold_mode != 0;
    }
    void applyBend() {
        // v47: the bender range is the patch's own (pb[26], 0-12 semitones), as on the D-50.
        const float semis = bendNorm * float(spec.bend_range) + bendOffset;
        bendApplied = semis;
        if (configured) patch.set_bend_semis(semis);
    }
    void releaseKey(int note) {
        if (sep[note]) { patch.sep_note_off(note); sep[note] = false; }
        else patch.note_off(note);
    }
};

std::shared_ptr<D50LayerEngine> D50LayerEngine::create(double sampleRate) {
    std::shared_ptr<D50LayerEngine> e(new D50LayerEngine());
    auto& m = *e->impl_;
    {
        std::lock_guard<std::mutex> lock(pcmMutex);
        m.pcm = pcmSpace.data();          // the space is decoded once, before audio starts
    }
    m.hostRate = sampleRate > 8000.0 ? float(sampleRate) : 48000.f;
    m.step = kD50Rate / m.hostRate;
    // Below 32 kHz the cutoff follows the host's Nyquist (never the case at 44.1 / 48 / 96 kHz).
    m.buildFir(0.47 * std::min(1.0, double(m.hostRate) / double(kD50Rate)));
    return e;
}

D50LayerEngine::D50LayerEngine() : impl_(std::make_unique<Impl>()) {}
D50LayerEngine::~D50LayerEngine() = default;

void D50LayerEngine::setPatch(const D50PatchBytes& bytes, uint32_t serial, uint32_t revision) {
    auto& m = *impl_;
    if (m.configured && serial == m.serial && revision == m.revision) return;
    m.spec = d5::patch_from_bytes(bytes.data(), m.pcm);
    if (!m.configured || serial != m.serial) {
        m.patch.configure(m.spec, kD50Rate);           // a new patch: what sounds stops
        for (int n = 0; n < 128; ++n) m.down[n] = m.held[n] = m.sep[n] = false;
        m.configured = true;
    } else {
        m.patch.reconfigure(m.spec);                    // a live edit: what sounds goes on
    }
    m.patch.set_volume(m.spec.volume);
    m.applyBend();                                      // this patch's bender range
    m.patch.set_mod_wheel(m.wheel);
    m.patch.set_aftertouch(m.pressure);
    m.serial = serial;
    m.revision = revision;
}

void D50LayerEngine::noteOn(int note, int velocity) {
    auto& m = *impl_;
    if (!m.configured || note < 0 || note > 127) return;
    if (m.down[note] || m.held[note]) m.releaseKey(note);     // struck again: the old note ends
    m.down[note] = true;
    m.held[note] = false;
    const float v = std::clamp(velocity, 1, 127) / 127.f;
    // SEP / SEP-S take the Upper from a second channel on the D-50; one layer has one, so
    // they play as the D-50 VST plays them on one channel: Upper from the split point up.
    if (m.patch.separate() && note >= m.spec.split_point) { m.patch.sep_note_on(note, v); m.sep[note] = true; }
    else m.patch.note_on(note, v);
    m.tailFrames = int(m.hostRate * 6.f);
}

void D50LayerEngine::noteOff(int note) {
    auto& m = *impl_;
    if (!m.configured || note < 0 || note > 127 || !m.down[note]) return;
    m.down[note] = false;
    if (m.pedal && m.holds(note)) { m.held[note] = true; return; }
    m.releaseKey(note);
}

void D50LayerEngine::sustain(bool on) {
    auto& m = *impl_;
    m.pedal = on;
    if (on || !m.configured) return;
    for (int n = 0; n < 128; ++n)
        if (m.held[n]) { m.held[n] = false; m.releaseKey(n); }
}

void D50LayerEngine::setBend(float bend, float offsetSemitones) {
    auto& m = *impl_;
    bend = std::clamp(bend, -1.f, 1.f);
    if (std::fabs(bend - m.bendNorm) < 1e-5f && std::fabs(offsetSemitones - m.bendOffset) < 1e-4f) return;
    m.bendNorm = bend;
    m.bendOffset = offsetSemitones;
    m.applyBend();
}

void D50LayerEngine::setAftertouch(float amount) {
    auto& m = *impl_;
    amount = std::clamp(amount, 0.f, 1.f);
    if (std::fabs(amount - m.pressure) < 1e-4f) return;
    m.pressure = amount;
    if (m.configured) m.patch.set_aftertouch(amount);
}

void D50LayerEngine::setModWheel(float amount) {
    auto& m = *impl_;
    amount = std::clamp(amount, 0.f, 1.f);
    if (std::fabs(amount - m.wheel) < 1e-4f) return;
    m.wheel = amount;
    if (m.configured) m.patch.set_mod_wheel(amount);
}

void D50LayerEngine::setPolyphony(int notes) {
    impl_->patch.set_polyphony(std::clamp(notes, 1, kMaxPolyphony));
}

int D50LayerEngine::voicesSounding() const {
    const auto& m = *impl_;
    return m.configured ? m.patch.voices_sounding() : 0;
}

void D50LayerEngine::allNotesOff() {
    auto& m = *impl_;
    m.pedal = false;
    if (!m.configured) return;
    for (int n = 0; n < 128; ++n) {
        if (m.down[n] || m.held[n]) m.releaseKey(n);
        m.down[n] = m.held[n] = false;
    }
}

bool D50LayerEngine::active() const {
    const auto& m = *impl_;
    return m.configured && (m.tailFrames > 0 || m.patch.voices_sounding() > 0);
}

void D50LayerEngine::render(float* left, float* right, unsigned numFrames) {
    auto& m = *impl_;
    if (!m.configured) return;
    for (unsigned n = 0; n < numFrames; ++n) {
        m.phase += m.step;
        while (m.phase >= 1.f) { m.phase -= 1.f; m.nextInput(); }
        float yl, yr;
        m.interpolate(m.phase, yl, yr);
        left[n] += yl;
        right[n] += yr;
    }
    if (m.patch.voices_sounding() > 0) m.tailFrames = int(m.hostRate * 6.f);
    else m.tailFrames = std::max(0, m.tailFrames - int(numFrames));
}

} // namespace SonusDSP
