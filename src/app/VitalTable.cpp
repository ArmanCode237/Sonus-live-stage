// v37: Vital (.vitaltable) wavetable import. See VitalTable.h.
//
// Format (JSON): { name, author, version, remove_all_dc, full_normalize,
//   groups: [ { components: [ { type, keyframes: [ { position 0..256, ... } ], ... } ] } ] }
// Component types (number in early files, name in later ones):
//   0 "Wave Source"        keyframe.wave_data: base64 float32 x 2048; "interpolation" 0 = time
//                          (crossfade), 1 = spectral
//   1 "Line Source"        keyframe.points: x,y pairs (x 0..1, y -1..1), powers: curve per segment
//   2 "Audio File Source"  audio_file: base64 PCM16; keyframe.start_position / window_size /
//                          window_fade: one window of the audio per frame
//   3 "Shepard Tone Source" rendered like a Wave Source
//   other types are modifiers (phase, window, filter, fold, warp...): reported, not applied.
// Component "interpolation_style": 0 = none (step to the next keyframe), else linear;
// a keyframe's "pull_power" curves the transition towards the next one.
#include "VitalTable.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>

namespace SonusDSP {
namespace {
using json = nlohmann::json;
constexpr int kVitalFrame = 2048;
constexpr double kPi = 3.14159265358979323846;

double num(const json& j, const char* key, double fallback) {
    if (!j.is_object() || !j.contains(key)) return fallback;
    const auto& v = j[key];
    if (v.is_number()) return v.get<double>();
    if (v.is_boolean()) return v.get<bool>() ? 1.0 : 0.0;
    if (v.is_string()) { try { return std::stod(v.get<std::string>()); } catch (...) { return fallback; } }
    return fallback;
}
bool flag(const json& j, const char* key, bool fallback) {
    if (!j.is_object() || !j.contains(key)) return fallback;
    const auto& v = j[key];
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_string()) return v.get<std::string>() == "True" || v.get<std::string>() == "true" || v.get<std::string>() == "1";
    if (v.is_number()) return v.get<double>() != 0.0;
    return fallback;
}
std::vector<uint8_t> base64(const std::string& s) {
    static int8_t map[256]; static bool ready = false;
    if (!ready) {
        std::memset(map, -1, sizeof(map));
        const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) map[uint8_t(a[i])] = int8_t(i);
        ready = true;
    }
    std::vector<uint8_t> out; out.reserve(s.size() * 3 / 4);
    uint32_t buf = 0; int bits = 0;
    for (unsigned char c : s) {
        if (map[c] < 0) continue;              // '=', whitespace
        buf = (buf << 6) | uint32_t(map[c]); bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back(uint8_t((buf >> bits) & 0xFF)); }
    }
    return out;
}
// Vital's power curve (futils::powerScale): 0 = linear.
double powerScale(double t, double power) {
    if (std::abs(power) < 0.01) return t;
    return (std::exp(power * t) - 1.0) / (std::exp(power) - 1.0);
}
void fft(std::vector<std::complex<double>>& a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2 : -2) * kPi / double(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0);
            for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; }
        }
    }
    if (inverse) for (auto& x : a) x /= double(n);
}
using Frame = std::vector<double>;          // kVitalFrame samples

struct Keyed { double position; const json* j; };
std::vector<Keyed> keyframesOf(const json& component) {
    std::vector<Keyed> out;
    if (component.contains("keyframes") && component["keyframes"].is_array())
        for (const auto& k : component["keyframes"]) out.push_back({num(k, "position", 0), &k});
    std::sort(out.begin(), out.end(), [](const Keyed& a, const Keyed& b) { return a.position < b.position; });
    return out;
}
// The two keyframes around `pos` and the (curved) mix between them.
void bracket(const std::vector<Keyed>& keys, double pos, bool interpolate, const Keyed*& a, const Keyed*& b, double& t) {
    a = &keys.front(); b = a; t = 0;
    for (size_t i = 0; i < keys.size(); ++i) {
        if (keys[i].position <= pos) { a = &keys[i]; b = i + 1 < keys.size() ? &keys[i + 1] : &keys[i]; }
    }
    if (pos < keys.front().position) { a = b = &keys.front(); return; }
    if (!interpolate || b == a || b->position <= a->position) return;
    t = std::clamp((pos - a->position) / (b->position - a->position), 0.0, 1.0);
    t = powerScale(t, num(*a->j, "pull_power", 0));
}

Frame waveData(const json& k) {
    Frame f(kVitalFrame, 0.0);
    if (!k.contains("wave_data") || !k["wave_data"].is_string()) return f;
    const auto bytes = base64(k["wave_data"].get<std::string>());
    const size_t n = std::min<size_t>(kVitalFrame, bytes.size() / 4);
    for (size_t i = 0; i < n; ++i) { float v; std::memcpy(&v, &bytes[i * 4], 4); f[i] = std::isfinite(v) ? v : 0.0; }
    return f;
}
Frame renderWave(const std::vector<Keyed>& keys, const json& c, double pos, bool interpolate) {
    const Keyed *a, *b; double t;
    bracket(keys, pos, interpolate, a, b, t);
    Frame fa = waveData(*a->j);
    if (t <= 0 || a == b) return fa;
    Frame fb = waveData(*b->j);
    if (num(c, "interpolation", 0) < 0.5) {                         // time: crossfade
        for (int i = 0; i < kVitalFrame; ++i) fa[size_t(i)] += (fb[size_t(i)] - fa[size_t(i)]) * t;
        return fa;
    }
    // spectral: magnitude and phase interpolated per harmonic
    std::vector<std::complex<double>> A(fa.begin(), fa.end()), B(fb.begin(), fb.end());
    fft(A, false); fft(B, false);
    for (int k = 0; k <= kVitalFrame / 2; ++k) {
        const double ma = std::abs(A[size_t(k)]), mb = std::abs(B[size_t(k)]);
        const double pa = std::arg(A[size_t(k)]);
        double d = std::arg(B[size_t(k)]) - pa;
        while (d > kPi) d -= 2 * kPi;
        while (d < -kPi) d += 2 * kPi;
        const auto v = std::polar(ma + (mb - ma) * t, pa + d * t);
        A[size_t(k)] = v;
        if (k > 0 && k < kVitalFrame / 2) A[size_t(kVitalFrame - k)] = std::conj(v);
    }
    fft(A, true);
    for (int i = 0; i < kVitalFrame; ++i) fa[size_t(i)] = A[size_t(i)].real();
    return fa;
}

struct Line { std::vector<double> x, y, p; };
Line lineOf(const json& k) {
    Line l;
    if (!k.contains("points") || !k["points"].is_array()) return l;
    const auto& pts = k["points"];
    for (size_t i = 0; i + 1 < pts.size(); i += 2) { l.x.push_back(pts[i].get<double>()); l.y.push_back(pts[i + 1].get<double>()); }
    if (k.contains("powers") && k["powers"].is_array()) for (const auto& v : k["powers"]) l.p.push_back(v.get<double>());
    l.p.resize(l.x.size(), 0.0);
    return l;
}
Frame renderLine(const std::vector<Keyed>& keys, double pos, bool interpolate) {
    const Keyed *a, *b; double t;
    bracket(keys, pos, interpolate, a, b, t);
    Line l = lineOf(*a->j);
    if (t > 0 && a != b) {
        const Line m = lineOf(*b->j);
        if (m.x.size() == l.x.size())
            for (size_t i = 0; i < l.x.size(); ++i) {
                l.x[i] += (m.x[i] - l.x[i]) * t; l.y[i] += (m.y[i] - l.y[i]) * t; l.p[i] += (m.p[i] - l.p[i]) * t;
            }
    }
    Frame f(kVitalFrame, 0.0);
    const size_t n = l.x.size();
    if (n == 0) return f;
    if (n == 1) { std::fill(f.begin(), f.end(), l.y[0]); return f; }
    // The line loops: after the last point it continues to the first one, one cycle later.
    for (int i = 0; i < kVitalFrame; ++i) {
        const double x = (double(i) + .5) / kVitalFrame;
        // Segment that contains x: from the last point at or before x to the next one. Before
        // the first point, the segment comes from the last point of the previous cycle.
        bool beforeFirst = true; size_t j = n - 1;
        for (size_t k = 0; k < n; ++k) if (l.x[k] <= x) { j = k; beforeFirst = false; }
        const size_t nx = (j + 1) % n;
        const double x0 = beforeFirst ? l.x[n - 1] - 1.0 : l.x[j];
        const double x1 = beforeFirst ? l.x[0] : (j + 1 < n ? l.x[nx] : l.x[0] + 1.0);
        const double span = x1 - x0;
        const double u = span > 1e-9 ? std::clamp((x - x0) / span, 0.0, 1.0) : 1.0;
        f[size_t(i)] = l.y[j] + (l.y[nx] - l.y[j]) * powerScale(u, l.p[j]);
    }
    return f;
}

Frame renderAudio(const std::vector<Keyed>& keys, const std::vector<double>& audio, const json& c, double pos, bool interpolate) {
    const Keyed *a, *b; double t;
    bracket(keys, pos, interpolate, a, b, t);
    const double start = num(*a->j, "start_position", 0) + (num(*b->j, "start_position", 0) - num(*a->j, "start_position", 0)) * t;
    double size = num(*a->j, "window_size", num(c, "window_size", kVitalFrame));
    size = std::clamp(size, 16.0, double(std::max<size_t>(16, audio.size())));
    const double fade = std::clamp(num(*a->j, "window_fade", 1.0), 0.0, 1.0);
    Frame f(kVitalFrame, 0.0);
    if (audio.empty()) return f;
    const size_t n = audio.size();
    auto at = [&](double i) {                     // linear read, wrapping inside the recording
        double w = std::fmod(i, double(n)); if (w < 0) w += double(n);
        const size_t i0 = size_t(w) % n, i1 = (i0 + 1) % n; const double fr = w - std::floor(w);
        return audio[i0] + (audio[i1] - audio[i0]) * fr;
    };
    const double fadeLen = fade * size;
    for (int i = 0; i < kVitalFrame; ++i) {
        const double s = double(i) * size / kVitalFrame;            // position inside the window
        double v = at(start + s);
        // Seamless cycle: the start of the window is crossfaded (equal power) with the audio
        // that follows the window, so the last sample flows into the first.
        if (s < fadeLen) { const double w = s / fadeLen; v = std::sqrt(w) * v + std::sqrt(1 - w) * at(start + size + s); }
        f[size_t(i)] = v;
    }
    return f;
}

std::string typeName(const json& c) {
    if (!c.contains("type")) return "";
    const auto& t = c["type"];
    if (t.is_string()) {
        const auto s = t.get<std::string>();
        if (s == "0") return "Wave Source";
        if (s == "1") return "Line Source";
        if (s == "2") return "Audio File Source";
        if (s == "3") return "Shepard Tone Source";
        return s;
    }
    if (t.is_number()) {
        switch (t.get<int>()) {
            case 0: return "Wave Source"; case 1: return "Line Source"; case 2: return "Audio File Source";
            case 3: return "Shepard Tone Source"; default: return "Modificador " + std::to_string(t.get<int>());
        }
    }
    return "";
}

// 2048 → SYNTH_WAVETABLE_SIZE samples, band-limited (harmonics above the table's limit dropped).
std::array<float, SYNTH_WAVETABLE_SIZE> toTable(const Frame& f, double gain) {
    std::vector<std::complex<double>> s(f.begin(), f.end());
    fft(s, false);
    constexpr int N = SYNTH_WAVETABLE_SIZE;
    std::vector<std::complex<double>> o(N, 0.0);
    const int M = int(f.size());
    const double scale = double(N) / M;
    o[0] = s[0] * scale;
    for (int k = 1; k < N / 2 && k < M / 2; ++k) { o[size_t(k)] = s[size_t(k)] * scale; o[size_t(N - k)] = s[size_t(M - k)] * scale; }
    fft(o, true);
    std::array<float, SYNTH_WAVETABLE_SIZE> out{};
    for (int i = 0; i < N; ++i) out[size_t(i)] = float(o[size_t(i)].real() * gain);
    return out;
}
} // namespace

VitalTableImport importVitalTable(const std::string& text, const std::string& fallbackName) {
    VitalTableImport r;
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("groups") || !doc["groups"].is_array() || doc["groups"].empty()) {
        r.error = "No es una tabla de Vital válida (falta \"groups\").";
        return r;
    }
    // What to render: one frame if nothing moves, otherwise frames across positions 0..256.
    struct Source { std::string type; const json* c; std::vector<Keyed> keys; bool interpolate; std::vector<double> audio; };
    std::vector<Source> sources;
    bool animated = false;
    for (const auto& g : doc["groups"]) {
        if (!g.contains("components") || !g["components"].is_array()) continue;
        for (const auto& c : g["components"]) {
            const auto type = typeName(c);
            const bool isSource = type == "Wave Source" || type == "Line Source" || type == "Audio File Source" || type == "Shepard Tone Source";
            if (!isSource) { r.warnings.push_back("«" + (type.empty() ? std::string("?") : type) + "» de Vital no se aplica (modificador)."); continue; }
            Source s{type, &c, keyframesOf(c), true, {}};
            if (s.keys.empty()) continue;
            if (c.contains("interpolation_style")) s.interpolate = num(c, "interpolation_style", 1) >= 0.5;
            if (type == "Shepard Tone Source") r.warnings.push_back("Shepard Tone Source se reproduce como Wave Source.");
            if (type == "Audio File Source") {
                const auto bytes = base64(c.value("audio_file", std::string{}));
                s.audio.resize(bytes.size() / 2);
                for (size_t i = 0; i < s.audio.size(); ++i) { int16_t v; std::memcpy(&v, &bytes[i * 2], 2); s.audio[i] = v / 32768.0; }
                if (num(c, "phase_style", 0) >= 0.5) r.warnings.push_back("Audio File Source: el modo de fase de Vital no se aplica.");
            }
            r.vitalKeyframes += int(s.keys.size());
            if (s.keys.size() > 1 && s.keys.back().position > s.keys.front().position) animated = true;
            sources.push_back(std::move(s));
        }
    }
    if (sources.empty()) { r.error = "La tabla no contiene fuentes de onda que se puedan reproducir."; return r; }
    const int frames = animated ? SYNTH_WT_MAX_FRAMES : 1;
    std::vector<Frame> rendered;
    for (int k = 0; k < frames; ++k) {
        const double pos = frames == 1 ? 0.0 : 256.0 * k / (frames - 1);
        Frame sum(kVitalFrame, 0.0);
        for (const auto& s : sources) {
            Frame f = s.type == "Line Source" ? renderLine(s.keys, pos, s.interpolate)
                    : s.type == "Audio File Source" ? renderAudio(s.keys, s.audio, *s.c, pos, s.interpolate)
                    : renderWave(s.keys, *s.c, pos, s.interpolate);
            for (int i = 0; i < kVitalFrame; ++i) sum[size_t(i)] += f[size_t(i)];
        }
        rendered.push_back(std::move(sum));
    }
    // Vital's defaults: DC removed and the whole table normalised.
    if (flag(doc, "remove_all_dc", true))
        for (auto& f : rendered) { double m = 0; for (double v : f) m += v; m /= kVitalFrame; for (double& v : f) v -= m; }
    double peak = 1e-9;
    for (const auto& f : rendered) for (double v : f) peak = std::max(peak, std::abs(v));
    const double gain = (flag(doc, "full_normalize", true) || peak > 1.0) ? .85 / peak : .85;
    r.table.name = doc.contains("name") && doc["name"].is_string() && !doc["name"].get<std::string>().empty()
        ? doc["name"].get<std::string>().substr(0, 64) : fallbackName.substr(0, 64);
    r.table.custom = true;
    r.table.source = "vital";
    r.table.data = toTable(rendered[0], gain);
    for (size_t k = 1; k < rendered.size(); ++k) r.table.extraFrames.push_back(toTable(rendered[k], gain));
    std::sort(r.warnings.begin(), r.warnings.end());
    r.warnings.erase(std::unique(r.warnings.begin(), r.warnings.end()), r.warnings.end());
    r.ok = true;
    return r;
}


// v38: Surge wavetables (.wt, "vawt"): see improveRef/surge/resources/data/wavetables/WT fileformat.txt.
// Each wave (2..4096 samples, power of two) is resampled band-limited to SYNTH_WAVETABLE_SIZE;
// long tables keep `maxFrames` evenly spaced waves. Samples (flag 0x01) are not wavetables.
VitalTableImport importSurgeWavetable(const std::string& bytes, const std::string& name, int maxFrames) {
    VitalTableImport r;
    auto u16 = [&](size_t o) { return uint32_t(uint8_t(bytes[o])) | uint32_t(uint8_t(bytes[o + 1])) << 8; };
    auto u32 = [&](size_t o) { return u16(o) | u16(o + 2) << 16; };
    if (bytes.size() < 12 || bytes.compare(0, 4, "vawt") != 0) { r.error = "No es una wavetable .wt (cabecera «vawt»)."; return r; }
    const uint32_t size = u32(4), count = u16(8), flags = u16(10);
    if (size < 2 || size > 4096 || (size & (size - 1)) != 0 || count < 1 || count > 512) { r.error = "Cabecera .wt no válida."; return r; }
    if (flags & 1u) { r.error = "El archivo .wt es una muestra (one-shot), no una tabla de ondas."; return r; }
    const bool int16 = (flags & 4u) != 0;
    const size_t need = 12 + size_t(size) * count * (int16 ? 2 : 4);
    if (bytes.size() < need) { r.error = "El archivo .wt está incompleto."; return r; }
    const double intScale = (flags & 8u) ? 1.0 / 32768.0 : 1.0 / 16384.0;
    auto sample = [&](size_t i) -> double {
        const size_t o = 12 + i * (int16 ? 2 : 4);
        if (int16) return double(int16_t(uint16_t(u16(o)))) * intScale;
        const uint32_t bits = u32(o);
        float v; std::memcpy(&v, &bits, 4);
        return std::isfinite(v) ? double(v) : 0.0;
    };
    const int frames = std::clamp(int(count), 1, std::max(1, std::min(maxFrames, SYNTH_WT_MAX_FRAMES)));
    std::vector<Frame> waves;
    double peak = 1e-9;
    for (int k = 0; k < frames; ++k) {
        const uint32_t src = frames == 1 ? 0u : uint32_t(std::lround(double(k) * (count - 1) / (frames - 1)));
        Frame w(size);
        double mean = 0;
        for (uint32_t i = 0; i < size; ++i) { w[i] = sample(size_t(src) * size + i); mean += w[i]; }
        mean /= size;
        for (double& v : w) { v -= mean; peak = std::max(peak, std::abs(v)); }
        waves.push_back(std::move(w));
    }
    if (frames < int(count)) r.warnings.push_back("Tabla de " + std::to_string(count) + " ondas: se usan " + std::to_string(frames) + " repartidas.");
    const double gain = .85 / peak;
    r.table.name = name.substr(0, 64);
    r.table.custom = true;
    r.table.source = "surge";
    r.table.data = toTable(waves[0], gain);
    for (size_t k = 1; k < waves.size(); ++k) r.table.extraFrames.push_back(toTable(waves[k], gain));
    r.ok = true;
    return r;
}

} // namespace SonusDSP
