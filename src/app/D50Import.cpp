// D-50 patch -> Live Stage LA · MT-32 layers (editable MT-32 timbres). See D50Import.h.
// Parameter offsets follow the D-50 MIDI implementation (partial 64 bytes, tone common
// 64 bytes, patch 64 bytes); every field was validated against the ranges of a real bank.
#include "app/D50Import.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>

#include "dsp/D50Engine.h"
#include "dsp/Mt32Engine.h"

namespace D50 {
using json = nlohmann::json;

namespace {
// Patch layout: upper partial 1, upper partial 2, upper common, lower partial 1,
// lower partial 2, lower common, patch block (64 bytes each).
constexpr int UP1 = 0x000, UP2 = 0x040, UCOM = 0x080, LP1 = 0x0C0, LP2 = 0x100, LCOM = 0x140, PATCH = 0x180;
constexpr int BANK_BASE = 0x8000;             // address 02 00 00 (7-bit) = first patch

const char kCharset[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";

std::string decodeName(const Patch& p, int offset, int length) {
    std::string s;
    for (int i = 0; i < length; ++i) { const uint8_t c = p[size_t(offset + i)]; s += c < 64 ? kCharset[c] : '?'; }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

json insertFx() {
    json arr = json::array();
    for (int i = 0; i < 6; ++i)
        arr.push_back({{"enabled", false}, {"rateHz", .5}, {"depth", .5}, {"mix", .3}, {"feedback", .15}, {"timeMs", 280},
                       {"syncEnabled", false}, {"syncDivision", 5}, {"type", 1}, {"damping", .45}, {"preDelayMs", 12}});
    return arr;
}

// The D-50 tone chorus (type, rate, depth, balance) on the layer's insert chain.
void applyChorus(json& layer, const Patch& p, int common) {
    const int type = p[size_t(common + 42)], rate = p[size_t(common + 43)], depth = p[size_t(common + 44)], bal = p[size_t(common + 45)];
    const float mix = std::clamp(bal / 100.f, 0.f, 1.f) * .6f;
    if (mix < .02f) return;
    const float hz = std::clamp(.1f * std::pow(2.f, rate / 15.f), .05f, 7.f);
    // 0 Chorus 1, 1 Chorus 2, 2 Flanger 1, 3 Flanger 2, 4 FB Chorus, 5 Tremolo, 6 Chorus Tremolo, 7 Dimension
    const int unit = (type == 1 || type == 3 || type == 7) ? 1 : 0;
    auto& u = layer["insertFx"][size_t(unit)];
    u["enabled"] = true; u["rateHz"] = hz; u["mix"] = mix;
    u["depth"] = std::clamp(depth / 100.f, .05f, 1.f) * (type == 7 ? .5f : 1.f);
    u["feedback"] = (type == 2 || type == 3) ? .45 : type == 4 ? .3 : .05;
}

// One D-50 partial (64 bytes) as an MT-32 partial (58 bytes). Both are LA32 partials and
// share their parameter set: WG, TVF and TVA copy over with their ranges; the D-50 tone
// pitch envelope and LFO-1 become the partial's pitch envelope and pitch LFO.
void writePartial(SonusDSP::Mt32Timbre& t, int slot, const Patch& p, int base, int common, bool fromPcm, float gain) {
    auto at = [&](int o) { return int(p[size_t(base + o)]); };
    auto cm = [&](int o) { return int(p[size_t(common + o)]); };
    uint8_t* d = t.data() + SonusDSP::MT32_TIMBRE_COMMON + slot * SonusDSP::MT32_PARTIAL_BYTES;
    auto put = [&](int o, int v) { d[o] = uint8_t(std::clamp(v, 0, 127)); };
    // WG
    put(0, std::clamp(at(0), 0, 96));                     // coarse: 36 = C4 on both
    put(1, at(1));                                       // fine (50 = 0 cents)
    put(2, at(2));                                       // pitch key follow (same table)
    put(3, at(5) ? 1 : 0);                               // bender
    put(4, at(6) & 1);                                   // 0 SQU, 1 SAW
    put(5, 0);
    put(6, at(8));                                       // pulse width
    put(7, at(9));                                       // PW velocity (-7..+7)
    // Pitch envelope (tone common on the D-50): depth only when WG MOD ENV is on.
    const int envMode = at(4);                           // 0 off, 1 (+), 2 (-)
    put(8, envMode ? 3 : 0);
    put(9, cm(11) * 50);                                 // velocity range 0-2 -> 0-100
    put(10, cm(12));                                     // time key follow
    for (int i = 0; i < 4; ++i) put(11 + i, std::min(100, cm(13 + i) * 2));   // T1-T4 (0-50 on the D-50)
    for (int i = 0; i < 5; ++i) {
        const int lv = cm(17 + i);
        put(15 + i, envMode == 2 ? 100 - lv : lv);      // L0-L2, SUS, END (50 = no shift)
    }
    // Pitch LFO: LFO-1 rate; depth when WG MOD LFO is on; lever sensitivity.
    put(20, cm(26));
    put(21, at(3) ? std::max(cm(22), 8) : 0);
    put(22, std::max(cm(23), 20));
    // TVF
    if (!fromPcm) {
        for (int i = 0; i < 18; ++i) put(23 + i, at(13 + i));   // cutoff ... L1-L3, SUS
        put(25, std::min(at(15), 14));
    } else {
        // PCM partials bypass the TVF on the D-50: an open, flat filter.
        const uint8_t open[18] = {85, 0, 11, 64, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 100, 100, 100};
        for (int i = 0; i < 18; ++i) put(23 + i, open[i]);
    }
    // TVA
    put(41, int(std::lround(at(35) * (.55f + .45f * std::clamp(gain, 0.f, 1.f)))));
    put(42, at(36));                                     // velocity
    put(43, at(37)); put(44, std::min(at(38), 12));      // bias 1
    put(45, 64);     put(46, 12);                        // bias 2: off
    put(47, 0);      put(48, 0);
    for (int i = 0; i < 5; ++i) put(49 + i, at(39 + i)); // T1-T5
    for (int i = 0; i < 4; ++i) put(54 + i, at(44 + i)); // L1-L3, SUS
    if (fromPcm && at(7) + 1 <= 47) {
        // One-shot PCM attack (wave ROM not available): a short percussive partial.
        put(49, 0); put(50, std::min(at(40), 18)); put(51, 25); put(52, 20); put(53, std::min(at(43), 30));
        put(54, 100); put(55, 45); put(56, 10); put(57, 0);
        put(41, int(d[41] * .7f));
    }
    if (fromPcm) {
        // Loop / attack PCM replaced by a synth partial: organ and EP loops square, others saw.
        const int wave = at(7) + 1;
        put(4, (wave >= 48 && wave <= 53) || wave % 2 == 0 ? 0 : 1);
        put(6, 0);
    }
}

// One D-50 tone (2 partials + common) as an MT-32 timbre: structure 1&2 keeps the D-50
// structure (same LA32 pairs); PCM partials are played as synth partials.
SonusDSP::Mt32Timbre toneTimbre(const Patch& p, int common, int part1, int part2, const std::string& name) {
    SonusDSP::Mt32Timbre t = SonusDSP::mt32InitTimbre();
    std::string n = name.empty() ? std::string("D-50 TONE") : name;
    n.resize(10, ' ');
    for (int i = 0; i < 10; ++i) t[size_t(i)] = uint8_t(n[size_t(i)] >= 32 && n[size_t(i)] < 127 ? n[size_t(i)] : ' ');
    const int structure = std::min<int>(p[size_t(common + 10)], 6);
    // 1 S+S, 2 S+(SxS), 3 P+S, 4 P+(PxS), 5 S+(SxP), 6 P+P, 7 P+(PxP)
    const bool p1pcm = structure == 2 || structure == 3 || structure == 5 || structure == 6;
    const bool p2pcm = structure == 4 || structure == 5 || structure == 6;
    const bool ring = structure == 1 || structure == 3 || structure == 4 || structure == 6;
    t[10] = uint8_t(ring ? 1 : 0);                       // S+S or S+(SxS)
    t[11] = 0;
    const int mute = p[size_t(common + 46)] & 3;         // bit0 = P1, bit1 = P2
    t[12] = uint8_t(mute ? mute : 1);
    t[13] = 0;
    const float bal = p[size_t(common + 47)] / 100.f;    // 0 = P1, 100 = P2
    writePartial(t, 0, p, part1, common, p1pcm, std::min(1.f, (1.f - bal) * 2.f));
    writePartial(t, 1, p, part2, common, p2pcm, std::min(1.f, bal * 2.f));
    // Partials 3-4 stay muted (copies of partial 1, harmless).
    SonusDSP::mt32ClampTimbre(t);
    return t;
}

json makeLayer(const Patch& p, int common, int part1, int part2, int keyShift, float fineCents, float gain,
               const std::string& toneName, int keyLow, int keyHigh) {
    const auto timbre = toneTimbre(p, common, part1, part2, toneName);
    const int octave = int(std::floor(keyShift / 12.0));
    json L = {{"enabled", true}, {"synthesisType", 6}, {"mt32Program", 0}, {"mt32Timbre", SonusDSP::mt32TimbreToHex(timbre)},
              {"insertFx", insertFx()}, {"keyLow", keyLow}, {"keyHigh", keyHigh},
              {"octave", std::clamp(octave, -3, 3)}, {"semitones", keyShift - 12 * octave},
              {"detuneCents", std::clamp(fineCents, -50.f, 50.f)}, {"volume", std::clamp(.8f * gain, 0.f, 1.f)}};
    applyChorus(L, p, common);
    return L;
}
} // namespace

bool parseBank(const std::vector<uint8_t>& d, std::vector<Patch>& patches, std::string& error) {
    std::map<int, uint8_t> mem;
    for (size_t i = 0; i < d.size();) {
        if (d[i] != 0xF0) { ++i; continue; }
        size_t j = i + 1;
        while (j < d.size() && d[j] != 0xF7) ++j;
        if (j >= d.size()) break;
        // F0 41 dev 14 12 a1 a2 a3 data... checksum F7  (Roland DT1, model D-50)
        if (j - i > 10 && d[i + 1] == 0x41 && d[i + 3] == 0x14 && d[i + 4] == 0x12) {
            const int addr = (d[i + 5] << 14) | (d[i + 6] << 7) | d[i + 7];
            for (size_t k = i + 8; k + 1 < j; ++k) mem[addr + int(k - (i + 8))] = d[k] & 0x7f;
        }
        i = j + 1;
    }
    patches.clear();
    for (int n = 0; n < 64; ++n) {
        Patch p{};
        const int base = BANK_BASE + n * PATCH_BYTES;
        for (int k = 0; k < PATCH_BYTES; ++k) {
            const auto it = mem.find(base + k);
            if (it == mem.end()) {
                if (patches.empty()) { error = "No es un volcado de patches del D-50 (mensajes DT1 de Roland, modelo 14h)"; return false; }
                return true;                                     // partial bank: keep what is complete
            }
            p[size_t(k)] = it->second;
        }
        patches.push_back(p);
    }
    return true;
}

std::vector<uint8_t> writeBank(const std::vector<Patch>& patches) {
    std::vector<uint8_t> flat;
    for (size_t n = 0; n < patches.size() && n < 64; ++n) flat.insert(flat.end(), patches[n].begin(), patches[n].end());
    std::vector<uint8_t> out;
    for (size_t pos = 0; pos < flat.size(); pos += 256) {
        const int addr = BANK_BASE + int(pos);
        const uint8_t a1 = uint8_t((addr >> 14) & 0x7f), a2 = uint8_t((addr >> 7) & 0x7f), a3 = uint8_t(addr & 0x7f);
        out.insert(out.end(), {0xF0, 0x41, 0x00, 0x14, 0x12, a1, a2, a3});
        int sum = a1 + a2 + a3;
        for (size_t k = pos; k < std::min(flat.size(), pos + 256); ++k) { out.push_back(flat[k] & 0x7f); sum += flat[k] & 0x7f; }
        out.push_back(uint8_t((128 - sum % 128) % 128));
        out.push_back(0xF7);
    }
    return out;
}

void setPatchName(Patch& p, const std::string& name) {
    for (int i = 0; i < 18; ++i) {
        const char c = i < int(name.size()) ? name[size_t(i)] : ' ';
        const char* hit = std::strchr(kCharset, c);
        p[size_t(PATCH + i)] = uint8_t(hit && c ? hit - kCharset : 0);
    }
}

Patch initPatch() {
    const auto bytes = SonusDSP::d50InitPatch();          // v47: the INIT lives in the engine (WorkstationHost uses it too)
    Patch p{};
    std::copy(bytes.begin(), bytes.end(), p.begin());
    return p;
}

std::string patchName(const Patch& p) { return decodeName(p, PATCH, 18); }
std::string upperToneName(const Patch& p) { return decodeName(p, UCOM, 10); }
std::string lowerToneName(const Patch& p) { return decodeName(p, LCOM, 10); }
std::string keyModeName(const Patch& p) {
    static const char* modes[] = {"WHOLE", "DUAL", "SPLIT", "SEPARATE", "WHOLE-S", "DUAL-S", "SPLIT-US", "SPLIT-LS", "SEPARATE-S"};
    return modes[std::min<int>(p[PATCH + 18], 8)];
}

json toSynthParams(const Patch& p) {
    const int keyMode = std::min<int>(p[PATCH + 18], 8);
    const int splitKey = 36 + std::clamp<int>(p[PATCH + 19], 0, 60);         // split point C2-C7
    const bool useLower = keyMode != 0 && keyMode != 4;
    const bool split = keyMode == 2 || keyMode == 6 || keyMode == 7;
    const bool solo = keyMode >= 4;
    const float toneBalance = p[PATCH + 33] / 100.f;                          // 0 = lower, 100 = upper
    const float total = std::clamp(p[PATCH + 32] / 100.f, .2f, 1.f);

    // One LA · MT-32 layer per D-50 tone (upper, and lower in DUAL / SPLIT / SEPARATE).
    json layers = json::array();
    const float upperGain = useLower ? std::min(1.f, toneBalance * 2.f) : 1.f;
    const float lowerGain = std::min(1.f, (1.f - toneBalance) * 2.f);
    layers.push_back(makeLayer(p, UCOM, UP1, UP2, int(p[PATCH + 22]) - 24, (p[PATCH + 24] - 50) * 1.f, upperGain * total,
                               upperToneName(p), split ? splitKey : 0, 127));
    if (useLower)
        layers.push_back(makeLayer(p, LCOM, LP1, LP2, int(p[PATCH + 23]) - 24, (p[PATCH + 25] - 50) * 1.f, lowerGain * total,
                                   lowerToneName(p), 0, split ? splitKey - 1 : 127));
    while (layers.size() > 4) layers.erase(layers.end() - 1);           // the synth has 4 layers
    while (layers.size() < 4) layers.push_back({{"enabled", false}, {"synthesisType", 0}, {"mt32Timbre", ""}, {"insertFx", insertFx()}});

    // Patch reverb (types 1-32 on the D-50: halls, rooms, plates, delays, gates).
    const int rev = p[PATCH + 30], revBal = p[PATCH + 31];
    const int reverbType = rev < 8 ? 2 : rev < 16 ? 0 : 1;                     // HALL, ROOM, PLATE
    json fx = {{"chorusEnabled", false}, {"delayEnabled", false}, {"driveEnabled", false}, {"autoPanEnabled", false},
               {"phaserEnabled", false}, {"tremoloEnabled", false}, {"flangerEnabled", false},
               {"reverbEnabled", revBal > 2}, {"reverbType", reverbType}, {"reverbMix", std::clamp(revBal / 100.f * .55f, 0.f, .6f)},
               {"reverbSize", rev < 8 ? .75 : rev < 16 ? .45 : .6}};
    json params = {{"synthEnabled", true}, {"synthMasterVol", .82}, {"synthMacroCutoff", 1.0},
                   {"synthWheelGlobalCutoff", 0.0}, {"synthWheelGlobalAmpDb", 0.0}, {"layers", layers},
                   {"synthVoiceMaster", true}, {"synthVoiceMode", solo ? 1 : 0},
                   {"synthPortamentoEnabled", solo && p[PATCH + 28] > 0}, {"synthPortamento", p[PATCH + 28] / 100.f * 1.5f},
                   {"synthGlideMode", 1}, {"synthSlide", 0.0}, {"synthFx", fx}, {"synthFxSends", json::array()}};
    return params;
}

json toNativeParams(const Patch& p) {
    SonusDSP::D50PatchBytes bytes{};
    std::copy(p.begin(), p.end(), bytes.begin());
    // Layer 1 plays the whole patch; its own effects stay off (the D-50 has chorus and reverb).
    json layers = json::array();
    layers.push_back({{"enabled", true}, {"synthesisType", 6}, {"mt32Program", 0}, {"mt32Timbre", ""},
                      {"d50Patch", SonusDSP::d50PatchToHex(bytes)}, {"insertFx", insertFx()},
                      {"keyLow", 0}, {"keyHigh", 127}, {"octave", 0}, {"semitones", 0}, {"detuneCents", 0.0},
                      {"pan", 0.0}, {"volume", .8}});
    while (layers.size() < 4) layers.push_back({{"enabled", false}, {"synthesisType", 0}, {"mt32Timbre", ""}, {"d50Patch", ""}, {"insertFx", insertFx()}});
    json fx = {{"chorusEnabled", false}, {"delayEnabled", false}, {"driveEnabled", false}, {"autoPanEnabled", false},
               {"phaserEnabled", false}, {"tremoloEnabled", false}, {"flangerEnabled", false}, {"reverbEnabled", false}};
    // Solo key modes, portamento and the bender range are the patch's own (the engine plays them).
    return {{"synthEnabled", true}, {"synthMasterVol", .82}, {"synthMacroCutoff", 1.0},
            {"synthWheelGlobalCutoff", 0.0}, {"synthWheelGlobalAmpDb", 0.0}, {"layers", layers},
            {"synthVoiceMaster", true}, {"synthVoiceMode", 0}, {"synthPortamentoEnabled", false}, {"synthPortamento", 0.0},
            {"synthGlideMode", 1}, {"synthSlide", 0.0}, {"synthFx", fx}, {"synthFxSends", json::array()}};
}

} // namespace D50
