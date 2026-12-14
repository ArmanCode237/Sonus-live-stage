#pragma once
// v39 WAVETABLE read-out: spectral morphs and phase distortions.
//
// Reimplemented after Vital (Matt Tytel, GPL-3): src/synthesis/producers/spectral_morph.h
// and the phase functions of synth_oscillator.cpp. Each voice rebuilds its cycle from the
// spectrum of the current frame (inverse real FFT, 1024 samples) only when the morph
// amount, the frame position, the table or the harmonic limit for its pitch change; the
// render crossfades from the previous cycle in 5 ms. The distortions bend the phase used
// to read the cycle (no FFT).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace SonusDSP {
namespace wtspec {

constexpr int N = 1024;          // samples per cycle (SYNTH_WAVETABLE_SIZE)
constexpr int H = N / 2;         // bins 0..H; H (Nyquist) is never used
constexpr int M = N / 2;         // complex FFT size of the real inverse transform
constexpr int LOG2_H = 9;        // log2(H)

/** One frame's spectrum: x[n] = c0 + sum_k Re(c_k e^(i 2 pi k n / N)), c_k = amp * (re + i im)
 *  with (re, im) a unit phasor (0, 0 where amp is 0). */
struct Spectrum {
    std::array<float, H + 1> amp{}, re{}, im{};
};

enum Morph : int {
    MORPH_OFF = 0, MORPH_VOCODE, MORPH_FORM_SCALE, MORPH_HARM_SCALE, MORPH_INHARM_SCALE, MORPH_SMEAR,
    MORPH_RANDOM_AMP, MORPH_LOW_PASS, MORPH_HIGH_PASS, MORPH_PHASE_DISPERSE, MORPH_SHEPARD, MORPH_SKEW
};
enum Distort : int {
    DIST_OFF = 0, DIST_SYNC, DIST_FORMANT, DIST_QUANTIZE, DIST_BEND, DIST_SQUEEZE, DIST_PULSE
};

/** Spectrum of a cycle from its forward DFT (unnormalized, e^-i): bins 0..H. */
template <class Complex>
inline void spectrumFromDft(const Complex* X, Spectrum& s) {
    for (int k = 0; k <= H; ++k) {
        const double scale = (k == 0 || k == H) ? 1.0 / N : 2.0 / N;
        const double r = X[k].real() * scale, i = k == 0 ? 0.0 : X[k].imag() * scale;
        const double a = std::sqrt(r * r + i * i);
        s.amp[size_t(k)] = float(a);
        s.re[size_t(k)] = a > 1e-12 ? float(r / a) : 0.f;
        s.im[size_t(k)] = a > 1e-12 ? float(i / a) : 0.f;
    }
    s.amp[H] = 0.f;   // Nyquist bin dropped (as the mip-maps do above level 0)
}

struct FftTables {
    std::array<int, M> rev{};
    std::array<float, M / 2> c{}, s{};     // e^(+i 2 pi j / M)
    std::array<float, M> cN{}, sN{};       // e^(+i 2 pi k / N)
};
inline const FftTables& fftTables() {
    static const FftTables t = [] {
        FftTables x;
        int bits = 0;
        while ((1 << bits) < M) ++bits;
        for (int i = 0; i < M; ++i) {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            x.rev[size_t(i)] = r;
        }
        const double tau = 6.283185307179586;
        for (int j = 0; j < M / 2; ++j) { x.c[size_t(j)] = float(std::cos(tau * j / M)); x.s[size_t(j)] = float(std::sin(tau * j / M)); }
        for (int k = 0; k < M; ++k) { x.cN[size_t(k)] = float(std::cos(tau * k / N)); x.sN[size_t(k)] = float(std::sin(tau * k / N)); }
        return x;
    }();
    return t;
}

/** Real cycle (out[0..N-1], out[N] = out[0] for interpolation) from bins c_0..c_{H-1}. */
inline void inverseReal(const float* yr, const float* yi, float* out) {
    const auto& T = fftTables();
    float zr[M], zi[M];
    // Xs_0 = 2 c_0, Xs_k = c_k, Xs_H = 0; even/odd split of the N-point inverse into one
    // M-point complex inverse: Z_k = Fe_k + i Fo_k.
    for (int k = 0; k < M; ++k) {
        const float ar = k == 0 ? 2.f * yr[0] : yr[k], ai = k == 0 ? 0.f : yi[k];
        const int m = M - k;   // conj(X_{M-k}); X_M = 0
        const float br = (m == M) ? 0.f : (m == 0 ? 2.f * yr[0] : yr[m]);
        const float bi = (m == M || m == 0) ? 0.f : -yi[m];
        const float fer = .5f * (ar + br), fei = .5f * (ai + bi);
        const float dr = .5f * (ar - br), di = .5f * (ai - bi);
        const float wr = T.cN[size_t(k)], wi = T.sN[size_t(k)];
        const float for_ = dr * wr - di * wi, foi = dr * wi + di * wr;
        const int j = T.rev[size_t(k)];
        zr[j] = fer - foi;
        zi[j] = fei + for_;
    }
    for (int len = 2; len <= M; len <<= 1) {
        const int half = len >> 1, step = M / len;
        for (int i = 0; i < M; i += len)
            for (int k = 0; k < half; ++k) {
                const float wr = T.c[size_t(k * step)], wi = T.s[size_t(k * step)];
                const int a = i + k, b = a + half;
                const float xr = zr[b] * wr - zi[b] * wi, xi = zr[b] * wi + zi[b] * wr;
                zr[b] = zr[a] - xr; zi[b] = zi[a] - xi;
                zr[a] += xr; zi[a] += xi;
            }
    }
    for (int n = 0; n < M; ++n) { out[2 * n] = zr[n]; out[2 * n + 1] = zi[n]; }
    out[N] = out[0];
}

/** Fixed random gains (16 stages x bins) for RANDOM AMPLITUDES. */
inline const std::array<std::array<float, H + 1>, 16>& randomStages() {
    static const auto t = [] {
        std::array<std::array<float, H + 1>, 16> x{};
        uint32_t seed = 0x9E3779B9u;
        for (auto& st : x) for (auto& v : st) { seed = seed * 1664525u + 1013904223u; v = float(seed >> 8) / 16777216.f; }
        return x;
    }();
    return t;
}

// ---- fast math for the per-bin loops (no libm calls; errors far below audibility) ----------
/** 2^x, relative error ~2e-7 for |x| < 126. */
inline float fexp2(float x) {
    x = std::clamp(x, -126.f, 126.f);
    int i = int(x);
    if (x < float(i)) --i;
    const float f = x - float(i);
    const float p = 1.f + f * (.6931472f + f * (.2402265f + f * (.05550411f + f * (.009618129f + f * .001333355f))));
    union { uint32_t u; float v; } b{uint32_t(i + 127) << 23};
    return b.v * p;
}
/** atan2(y, x), error ~1e-5 rad. */
inline float fatan2(float y, float x) {
    const float ax = std::abs(x), ay = std::abs(y);
    const float mx = std::max(ax, ay);
    if (mx <= 0.f) return 0.f;
    const float a = std::min(ax, ay) / mx, s = a * a;
    float r = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * a + a;
    if (ay > ax) r = 1.57079637f - r;
    if (x < 0.f) r = 3.14159274f - r;
    return y < 0.f ? -r : r;
}
/** sin and cos of x in [-pi, pi], error ~1e-6. */
inline void fsincos(float x, float& s, float& c) {
    auto sinHalf = [](float t) {   // |t| <= pi/2
        const float t2 = t * t;
        return t * (1.f + t2 * (-.16666667f + t2 * (.008333331f + t2 * (-.00019840874f + t2 * 2.7525562e-6f))));
    };
    constexpr float PI = 3.14159265f, HALF = 1.57079633f;
    s = x > HALF ? sinHalf(PI - x) : x < -HALF ? sinHalf(-PI - x) : sinHalf(x);
    float y = x + HALF;                       // cos x = sin(x + pi/2)
    if (y > PI) y -= 2.f * PI;
    c = y > HALF ? sinHalf(PI - y) : y < -HALF ? sinHalf(-PI - y) : sinHalf(y);
}
/** log2(i) / LOG2_H for the bins (INHARMONIC SCALE). */
inline const std::array<float, H + 1>& binOctaves() {
    static const auto t = [] {
        std::array<float, H + 1> x{};
        for (int i = 1; i <= H; ++i) x[size_t(i)] = float(std::log2(double(i)) / LOG2_H);
        return x;
    }();
    return t;
}

/** Source spectrum: a, or a..b blended by w (complex blend, like the time-domain crossfade). */
inline void blend(const Spectrum& a, const Spectrum* b, float w, Spectrum& out) {
    if (!b || w <= 1e-6f) { out = a; return; }
    for (int k = 0; k <= H; ++k) {
        const size_t i = size_t(k);
        const float r = (1.f - w) * a.amp[i] * a.re[i] + w * b->amp[i] * b->re[i];
        const float m = (1.f - w) * a.amp[i] * a.im[i] + w * b->amp[i] * b->im[i];
        const float am = std::sqrt(r * r + m * m);
        out.amp[i] = am;
        out.re[i] = am > 1e-12f ? r / am : 0.f;
        out.im[i] = am > 1e-12f ? m / am : 0.f;
    }
}

struct Work {
    std::array<float, H + 1> yr{}, yi{};
};

/** Applies the morph to src up to harmonic lastHarm and writes the cycle (N + 1 samples).
 *  frames / position: the table's frames, for SKEW (null or one frame: no skew). */
inline void build(int type, float amount, const Spectrum& src, const std::vector<Spectrum>* frames,
                  float position, int lastHarm, Work& w, float* out) {
    const float a = std::clamp(amount, 0.f, 1.f);
    const int L = std::clamp(lastHarm, 1, H - 1);
    auto& yr = w.yr; auto& yi = w.yi;
    std::fill(yr.begin(), yr.end(), 0.f);
    std::fill(yi.begin(), yi.end(), 0.f);
    auto cr = [&](int k) { return (k < 0 || k > H) ? 0.f : src.amp[size_t(k)] * src.re[size_t(k)]; };
    auto ci = [&](int k) { return (k < 0 || k > H) ? 0.f : src.amp[size_t(k)] * src.im[size_t(k)]; };
    auto put = [&](int k, float r, float i) { if (k >= 0 && k <= L) { yr[size_t(k)] += r; yi[size_t(k)] += i; } };
    yr[0] = cr(0);
    switch (type) {
        case MORPH_VOCODE:
        case MORPH_FORM_SCALE: {
            // Formant shift (keeps the even / odd structure): bin i reads bin i * s.
            const float range = type == MORPH_VOCODE ? 1.f : 2.f;
            const float s = std::exp2(-(a - .5f) * 2.f * range);
            const int last = std::min(L, int(float(H) / s));
            for (int i = 1; i <= last; ++i) {
                const float si = std::max(1.f, float(i) * s);
                int is = int(si);
                is -= (i + is) % 2;
                const float t = (si - float(is)) * .5f;
                put(i, s * (cr(is) + (cr(is + 2) - cr(is)) * t), s * (ci(is) + (ci(is + 2) - ci(is)) * t));
            }
            break;
        }
        case MORPH_HARM_SCALE: {
            // Harmonic i moves to (i - 1) * s + 1 (x1/16 .. x16 around the centre).
            const float s = std::exp2((a - .5f) * 8.f);
            const int harmonics = std::min(H - 1, int(float(L - 1) / s) + 1);
            for (int i = 1; i <= harmonics; ++i) {
                const float si = std::max(1.f, float(i - 1) * s + 1.f);
                const int d = int(si);
                const float t = si - float(d);
                put(d, (1.f - t) * cr(i), (1.f - t) * ci(i));
                put(d + 1, t * cr(i), t * ci(i));
            }
            break;
        }
        case MORPH_INHARM_SCALE: {
            // Stretch that grows with the octave of each harmonic: bell-like partials.
            const float e = (a - .5f) * 24.f;
            const auto& oct = binOctaves();
            for (int i = 1; i < H; ++i) {
                const float shift = fexp2(e * oct[size_t(i)]);
                const float si = std::max(1.f, shift * float(i - 1) + 1.f);
                if (si > float(L) + 1.f) continue;
                const int d = int(si);
                const float t = si - float(d);
                put(d, (1.f - t) * cr(i), (1.f - t) * ci(i));
                put(d + 1, t * cr(i), t * ci(i));
            }
            break;
        }
        case MORPH_SMEAR: {
            // Each amplitude drifts towards the one below it (rising slightly with the bin).
            // Starts from the fundamental (from 0 the whole spectrum would fade at the top).
            const float sm = (1.f - (1.f - a) * (1.f - a) * (1.f - a)) * .97f;
            float run = src.amp[1];
            for (int i = 1; i <= L; ++i) {
                run = src.amp[size_t(i)] + (run - src.amp[size_t(i)]) * sm;
                yr[size_t(i)] = run * src.re[size_t(i)];
                yi[size_t(i)] = run * src.im[size_t(i)];
                run *= (float(i) + .25f) / float(i);
            }
            break;
        }
        case MORPH_RANDOM_AMP: {
            // AMOUNT walks through 16 fixed random gain sets; the first quarter fades them in.
            const auto& R = randomStages();
            const float p = a * 15.f;
            const int s0 = std::min(int(p), 14);
            const float t = p - float(s0), depth = std::min(1.f, a * 4.f);
            for (int i = 1; i <= L; ++i) {
                const float r = R[size_t(s0)][size_t(i)] + (R[size_t(s0 + 1)][size_t(i)] - R[size_t(s0)][size_t(i)]) * t;
                const float g = 1.f + (2.f * r - 1.f) * depth;
                put(i, g * cr(i), g * ci(i));
            }
            break;
        }
        case MORPH_LOW_PASS: {
            const float c = std::exp2(float(LOG2_H) * a) + 1.f;
            for (int i = 1; i <= L; ++i) {
                const float g = std::clamp(c - float(i), 0.f, 1.f);
                if (g <= 0.f) break;
                put(i, g * cr(i), g * ci(i));
            }
            break;
        }
        case MORPH_HIGH_PASS: {
            const float c = std::exp2(float(LOG2_H) * a) * float(H + 1) / float(H);
            yr[0] = cr(0) * std::clamp(1.f - c, 0.f, 1.f);
            for (int i = 1; i <= L; ++i) {
                const float g = std::clamp(float(i) + 1.f - c, 0.f, 1.f);
                put(i, g * cr(i), g * ci(i));
            }
            break;
        }
        case MORPH_PHASE_DISPERSE: {
            // Quadratic phase rotation around bin 24 (the fundamental keeps its phase).
            // Angle (i - 24)^2 ps + off: its step grows by 2 ps per bin, so the rotation is
            // a product of complex steps (double precision: no drift over 511 bins).
            const double ps = -(2.0 * a - 1.0) * .05;
            double zr = 1.0, zi = 0.0;                                  // bin 1: angle 0
            const double d0 = (2.0 * 2 - 49.0) * ps;                    // angle(2) - angle(1)
            double sr = std::cos(d0), si = std::sin(d0);                // current step
            const double gr = std::cos(2.0 * ps), gi = std::sin(2.0 * ps);   // step of the step
            for (int i = 1; i <= L; ++i) {
                const float c = float(zr), s = float(zi);
                put(i, cr(i) * c - ci(i) * s, cr(i) * s + ci(i) * c);
                const double nr = zr * sr - zi * si, ni = zr * si + zi * sr;
                zr = nr; zi = ni;
                const double tr = sr * gr - si * gi, ti = sr * gi + si * gr;
                sr = tr; si = ti;
            }
            break;
        }
        case MORPH_SHEPARD: {
            // Towards the cycle one octave up: even bins take bin k/2, odd bins fade out.
            const float sh = a;
            constexpr float kRatio = 2.f, kAdd = .001f;
            for (int i = 1; i <= L; ++i) {
                if (i & 1) { put(i, (1.f - sh) * cr(i), (1.f - sh) * ci(i)); continue; }
                const int h = i / 2;
                const float fa = src.amp[size_t(i)], ha = src.amp[size_t(h)];
                const float amp = fa + (ha - fa) * sh;
                const float ratio = (fa + kAdd) / (ha + kAdd);
                float re, im;
                if (ratio < kRatio && ratio > 1.f / kRatio) {
                    // Shortest phase path: d = angle(u_h * conj(u_i)), rotate u_i by d * sh.
                    const float fr = src.re[size_t(i)], fi = src.im[size_t(i)];
                    const float hr = src.re[size_t(h)], hi = src.im[size_t(h)];
                    const float d = fatan2(hi * fr - hr * fi, hr * fr + hi * fi);
                    float s, c;
                    fsincos(d * sh, s, c);
                    re = fr * c - fi * s; im = fr * s + fi * c;
                } else {
                    re = src.re[size_t(i)] + (src.re[size_t(h)] - src.re[size_t(i)]) * sh;
                    im = src.im[size_t(i)] + (src.im[size_t(h)] - src.im[size_t(i)]) * sh;
                }
                put(i, amp * re, amp * im);
            }
            break;
        }
        case MORPH_SKEW: {
            // Each band reads another frame: the higher the bin, the further it is shifted.
            const int nf = frames ? int(frames->size()) : 0;
            if (nf < 2) { for (int i = 1; i <= L; ++i) put(i, cr(i), ci(i)); break; }
            const float skew = a * a * 16.f, maxF = float(nf - 1), base = std::clamp(position, 0.f, 1.f);
            for (int i = 1; i <= L; ++i) {
                const float x = (base + skew * std::log2(float(i)) / float(LOG2_H + 1)) * .5f;
                const float v = 1.f - (x - std::floor(x)) * 2.f;
                const float sf = (1.f - std::abs(v)) * maxF;
                const int f0 = std::min(int(sf), nf - 2);
                const float t = std::min(1.f, sf - float(f0));
                const Spectrum& A = (*frames)[size_t(f0)];
                const Spectrum& B = (*frames)[size_t(f0 + 1)];
                const size_t k = size_t(i);
                const float amp = A.amp[k] + (B.amp[k] - A.amp[k]) * t;
                put(i, amp * (A.re[k] + (B.re[k] - A.re[k]) * t), amp * (A.im[k] + (B.im[k] - A.im[k]) * t));
            }
            break;
        }
        default:
            for (int i = 1; i <= L; ++i) put(i, cr(i), ci(i));
            break;
    }
    // Never louder than the source up to the same harmonic (SMEAR, the scalings and the
    // shifts can pile energy up); quieter results are kept as they are.
    double eIn = 0.0, eOut = 0.0;
    for (int i = 1; i <= L; ++i) {
        eIn += double(src.amp[size_t(i)]) * src.amp[size_t(i)];
        eOut += double(yr[size_t(i)]) * yr[size_t(i)] + double(yi[size_t(i)]) * yi[size_t(i)];
    }
    if (eOut > eIn && eOut > 1e-20) {
        const float g = float(std::sqrt(eIn / eOut));
        for (int i = 1; i <= L; ++i) { yr[size_t(i)] *= g; yi[size_t(i)] *= g; }
    }
    inverseReal(yr.data(), yi.data(), out);
}

// ---- phase distortions -------------------------------------------------------------------

/** Per-amount parameter of a distortion (computed when the amount changes). */
inline float distortParam(int type, float amount) {
    const float a = std::clamp(amount, 0.f, 1.f);
    switch (type) {
        case DIST_SYNC:
        case DIST_FORMANT: return std::exp2((a - .5f) * 8.f);            // x1/16 .. x16
        case DIST_QUANTIZE: {
            const float d = (1.f - a) * (1.f - a) * (1.f - a);
            return std::exp2(std::min(24.f, 1.f + 27.2f * d));            // steps per cycle
        }
        case DIST_BEND: return a;                                         // .5 = straight
        case DIST_SQUEEZE: return a * 1.9f + .05f;                        // 1 = straight
        case DIST_PULSE: return 1.f / std::max(1.f - a, .02f);            // x1 .. x50
        default: return 1.f;
    }
}
/** How much faster than the note the cycle is read (harmonic limit of the read-out). */
inline float distortSpeed(int type, float p) {
    if (type == DIST_SYNC || type == DIST_FORMANT) return std::max(1.f, p);
    if (type == DIST_PULSE) return std::min(p, 16.f);
    return 1.f;
}
/** x - floor(x) by truncation (one cvttss2si: std::floor is a libm call without SSE4.1). */
inline float frac(float x) {
    const float f = x - float(int(x));
    return f < 0.f ? f + 1.f : f;
}
/** Wrap of a value known to lie in [-1, 2) into [0, 1) (compares and selects only). */
inline float wrap1(float x) {
    x = x < 0.f ? x + 1.f : x;
    return x >= 1.f ? x - 1.f : x;
}
/** Distorted read phase (0..1) of phase (0..1); win = gain of this sample (FORMANT, PULSE).
 *  Runs per unison copy and oversampled step: float math, no libm calls but SQUEEZE's
 *  division and FORMANT's sine. */
inline float distortPhase(int type, float p, float origin, float phase, float& win) {
    win = 1.f;
    const float q = wrap1(phase - origin);
    float out = q;
    switch (type) {
        case DIST_SYNC:
            out = frac((q - .5f) * p + .5f);
            break;
        case DIST_FORMANT: {
            out = frac((q - .5f) * p + .5f);
            // sin(pi q), q in 0..1: Bhaskara-style parabola refined (max error ~0.1 %).
            const float s = 4.f * q * (1.f - q);
            win = s * (.775f + .225f * s);
            break;
        }
        case DIST_QUANTIZE:
            // Each step reads its centre (Vital reads its start: 2 steps of a saw land on its
            // zero crossings and fall silent; here they give a square).
            out = (float(int(q * p)) + .5f) / p;
            break;
        case DIST_BEND: {
            const float x = wrap1(q + .5f), d = p, off = (d - d * d) * 2.f;
            const float x2 = x * x, x3 = x2 * x;
            const float y = x3 + (3.f * d + off) * (x2 - x3) + (3.f * d - off) * (x - 2.f * x2 + x3);
            out = wrap1(std::clamp(y, 0.f, 1.f) + .5f);
            break;
        }
        case DIST_SQUEEZE: {
            const float s = q >= .5f ? q - 1.f : q, m = std::abs(s), d = p;
            const float y = m > d * .25f ? .5f - (.5f - m) / (2.f - d) : m / d;
            out = wrap1(s > 0.f ? y : -y);
            break;
        }
        case DIST_PULSE: {
            const float y = q * p;
            if (y >= 1.f) { win = 0.f; out = 0.f; }
            else out = y;
            break;
        }
        default: break;
    }
    return wrap1(out + origin);
}

} // namespace wtspec
} // namespace SonusDSP
