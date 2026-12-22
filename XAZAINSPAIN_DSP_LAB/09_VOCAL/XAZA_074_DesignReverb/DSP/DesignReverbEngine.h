// XAZA DESIGN REVERB (catalogue 074) - engine. Original design: an 8-line feedback delay network whose decay time is
// shaped per frequency by the user (a "decay curve"), with per-line attenuation equalizers fitted to that curve.
//  - Target decay: log RT(f) = log Decay + log(LowMul)*sL(f) + log(MidMul)*bell(f) + log(HighMul)*sH(f), with
//    sL = 1/(1+(f/fL)^2), sH = 1/(1+(fH/f)^2), bell = exp(-0.5*log2(f/fM)^2) (one-octave Gaussian on log frequency).
//  - Each line of length L samples must lose 60*L/(fs*RT(f)) dB per pass. The loss is made by a low shelf (46 Hz), eight
//    octave bells (62.5 Hz .. 8 kHz, Q 1) and a high shelf (11.3 kHz); their gains are solved so that the cascade hits
//    the target at the ten octave centres 31.25 Hz .. 16 kHz (linear least squares with the interaction matrix, then two
//    correction passes on the exact responses). Finally the whole cascade is scaled so it never exceeds -0.05 dB at any
//    frequency (dense check), which keeps the loop strictly lossy.
//  - Network: Hadamard 8x8 (orthonormal), lines 31.3..71.3 ms x Space scale (0.35..1.4), all-pass interpolated reads
//    with slow modulation, 4 input diffusers, predelay, post low/high cut on the wet signal, M/S width, mix.
//  - Freeze: the attenuation filters are bypassed and the input is muted (lossless loop).
// No code, curves, tunings or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace xaza::dsv
{
struct Settings
{
    float decay = 2.0f;        // 0.3 .. 20 s (mid)
    float lowMul = 1.0f, lowFreq = 250.0f;     // 0.25 .. 4, 50 .. 1000 Hz
    float midMul = 1.0f, midFreq = 1000.0f;    // 0.25 .. 4, 200 .. 5000 Hz
    float highMul = 0.6f, highFreq = 4000.0f;  // 0.25 .. 4, 1 k .. 16 kHz
    float space = 0.6f;        // 0 .. 1
    float diffusion = 0.7f;    // 0 .. 1
    float modulation = 0.3f;   // 0 .. 1
    float predelayMs = 10.0f;  // 0 .. 250
    float lowCut = 60.0f;      // 20 .. 500 Hz (wet), <= 20.5 = off
    float highCut = 16000.0f;  // 2 k .. 20 kHz (wet), >= 19.9 k = off
    float width = 1.0f;        // 0 .. 1.5
    float mix = 0.25f;         // 0 .. 1
    bool freeze = false;
};

namespace detail
{
constexpr int N = 8, K = 10;
constexpr double kLineMs[N] = { 31.3, 37.9, 41.9, 46.1, 51.7, 57.1, 62.9, 71.3 };
constexpr double kDiffMs[4] = { 1.3, 1.9, 2.9, 4.3 };
constexpr double kModHz[N] = { 0.43, 0.51, 0.57, 0.63, 0.71, 0.77, 0.83, 0.97 };
constexpr double kMaxScale = 1.4, kMaxPredelayMs = 250.0;
constexpr double kLsHz = 46.0, kHsHz = 11314.0, kBellQ = 1.0;
inline double centre (int k) { return 31.25 * std::pow (2.0, k); }

struct Line
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 8) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
    float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    float readAllpass (double d, float& ap) const
    {
        const int i = (int) std::floor (d - 0.5);
        const float eta = (float) (d - i), a = (1.0f - eta) / (1.0f + eta);
        const float y = a * tap (i) + tap (i + 1) - a * ap;
        ap = y;
        return y;
    }
};

struct Allpass
{
    Line l; int len = 1; float g = 0.5f;
    float process (float x) { const float d = l.tap (len - 1), v = x + g * d; l.push (v); return d - g * v; }
};

inline dsp::BiquadCoeffs bandFilter (int k, double fs, double gainDb)
{
    if (k == 0) return dsp::designBiquad (dsp::FilterType::LowShelf, fs, kLsHz, 0.7071067811865476, gainDb);
    if (k == K - 1) return dsp::designBiquad (dsp::FilterType::HighShelf, fs, std::min (kHsHz, 0.45 * fs), 0.7071067811865476, gainDb);
    return dsp::designBiquad (dsp::FilterType::Bell, fs, centre (k), kBellQ, gainDb);
}

/** Solve A x = b (10x10, partial pivoting). */
inline std::array<double, K> solve (std::array<std::array<double, K>, K> A, std::array<double, K> b)
{
    for (int c = 0; c < K; ++c)
    {
        int p = c; for (int r = c + 1; r < K; ++r) if (std::abs (A[r][c]) > std::abs (A[p][c])) p = r;
        std::swap (A[c], A[p]); std::swap (b[c], b[p]);
        for (int r = c + 1; r < K; ++r)
        {
            const double f = A[r][c] / A[c][c];
            for (int j = c; j < K; ++j) A[r][j] -= f * A[c][j];
            b[r] -= f * b[c];
        }
    }
    std::array<double, K> x {};
    for (int r = K - 1; r >= 0; --r) { double s = b[r]; for (int j = r + 1; j < K; ++j) s -= A[r][j] * x[j]; x[r] = s / A[r][r]; }
    return x;
}
}

class DesignEngine
{
public:
    /** Target decay time (s) of the user curve at hz. */
    static double targetRt (const Settings& s, double hz)
    {
        const double sL = 1.0 / (1.0 + std::pow (hz / std::clamp ((double) s.lowFreq, 20.0, 2000.0), 2.0));
        const double sH = 1.0 / (1.0 + std::pow (std::clamp ((double) s.highFreq, 500.0, 20000.0) / hz, 2.0));
        const double o = std::log2 (hz / std::clamp ((double) s.midFreq, 100.0, 8000.0)), bell = std::exp (-0.5 * o * o);
        const double l = std::log (std::clamp ((double) s.decay, 0.3, 20.0))
                       + std::log (std::clamp ((double) s.lowMul, 0.25, 4.0)) * sL
                       + std::log (std::clamp ((double) s.midMul, 0.25, 4.0)) * bell
                       + std::log (std::clamp ((double) s.highMul, 0.25, 4.0)) * sH;
        return std::clamp (std::exp (l), 0.05, 80.0);
    }

    static double sizeScale (const Settings& s) { return 0.35 + 1.05 * std::clamp ((double) s.space, 0.0, 1.0); }
    /** Input diffuser length k in samples (they delay by their length even at diffusion 0). */
    static int diffuserLength (const Settings& s, int k, double fs) { return std::max (1, (int) std::lround (detail::kDiffMs[k] * 0.001 * (0.5 + 0.5 * sizeScale (s)) * fs)); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int i = 0; i < detail::N; ++i) line[i].prepare ((int) std::ceil (detail::kLineMs[i] * 0.001 * detail::kMaxScale * fs) + 64);
        for (auto& d : diff) d.l.prepare ((int) std::ceil (0.0045 * 1.25 * fs) + 4);
        pre.prepare ((int) std::ceil (detail::kMaxPredelayMs * 0.001 * fs) + 4);
        // interaction matrix: dB response at each centre per dB of band gain (prototype -6 dB)
        for (int j = 0; j < detail::K; ++j)
        {
            const auto c = detail::bandFilter (j, fs, -6.0);
            for (int k = 0; k < detail::K; ++k) B[k][j] = c.magnitudeDb (std::min (detail::centre (k), 0.49 * fs), fs) / -6.0;
        }
        configured = false;
        reset();
    }

    void reset()
    {
        for (auto& l : line) l.clear();
        for (auto& d : diff) d.l.clear();
        pre.clear();
        for (int i = 0; i < detail::N; ++i) { apState[i] = 0; ph[i] = 0.7 * i; for (auto& b : eq[i]) b.reset(); }
        for (auto& b : post) b.reset();
    }

    /** Applies settings; the attenuation filters are only refitted when the decay curve or the size changes. */
    void setSettings (const Settings& ns)
    {
        const bool refit = ! configured || ns.decay != s.decay || ns.lowMul != s.lowMul || ns.lowFreq != s.lowFreq || ns.midMul != s.midMul
                        || ns.midFreq != s.midFreq || ns.highMul != s.highMul || ns.highFreq != s.highFreq || ns.space != s.space;
        const bool post0 = ! configured || ns.lowCut != s.lowCut || ns.highCut != s.highCut;
        const bool diff0 = ! configured || ns.space != s.space || ns.diffusion != s.diffusion;
        s = ns;
        if (refit) fit();
        if (diff0)
        {
            for (int k = 0; k < 4; ++k) { diff[k].len = diffuserLength (s, k, fs); diff[k].g = 0.75f * std::clamp (s.diffusion, 0.0f, 1.0f); }
        }
        if (post0)
            for (int c = 0; c < 2; ++c)
            {
                post[2 * c].setCoeffs (s.lowCut > 20.5f ? dsp::designBiquad (dsp::FilterType::HighPass, fs, s.lowCut) : dsp::BiquadCoeffs {});
                post[2 * c + 1].setCoeffs (s.highCut < 19900.0f ? dsp::designBiquad (dsp::FilterType::LowPass, fs, std::min ((double) s.highCut, 0.45 * fs)) : dsp::BiquadCoeffs {});
            }
        configured = true;
    }

    /** Loop attenuation (dB per pass) of line i at hz, as fitted (filters x broadband scale). */
    double lineLossDb (int i, double hz) const
    {
        double db = dsp::gainToDb (bb[i]);
        for (int k = 0; k < detail::K; ++k) db += coeffs[i][k].magnitudeDb (hz, fs);
        return db;
    }
    /** Decay time that line i realises at hz (from its length and fitted loss). */
    double realisedRt (int i, double hz) const { return -60.0 * len[i] / (fs * std::min (-1e-9, lineLossDb (i, hz))); }
    double lineLength (int i) const { return len[i]; }

    void process (float* const* ch, int numCh, int n)
    {
        const float mix = std::clamp (s.mix, 0.0f, 1.0f), wid = std::clamp (s.width, 0.0f, 1.5f);
        const int pd = std::clamp ((int) std::lround (s.predelayMs * 0.001 * fs), 0, (int) (detail::kMaxPredelayMs * 0.001 * fs));
        const double depth = std::clamp (s.modulation, 0.0f, 1.0f) * 0.0006 * fs;   // up to 0.6 ms
        const float inGain = s.freeze ? 0.0f : 0.35f;
        constexpr float h = 0.35355339059327373f;   // 1/sqrt(8)
        float* L = ch[0]; float* R = numCh > 1 ? ch[1] : ch[0];
        for (int n0 = 0; n0 < n; ++n0)
        {
            const float inL = L[n0], inR = R[n0];
            pre.push (0.5f * (inL + inR));
            float x = pre.tap (pd) * inGain;
            for (auto& d : diff) x = d.process (x);
            float y[detail::N];
            for (int i = 0; i < detail::N; ++i)
            {
                ph[i] += dPh[i]; if (ph[i] > dsp::twoPi) ph[i] -= dsp::twoPi;
                float v = line[i].readAllpass (std::max (1.5, len[i] - 1.0 + depth * std::sin (ph[i])), apState[i]);
                if (! s.freeze) { double u = v; for (auto& b : eq[i]) u = b.process (u); v = (float) (u * bb[i]); }
                y[i] = v;
            }
            // fast Walsh-Hadamard transform (orthonormal)
            float t[detail::N];
            for (int i = 0; i < detail::N; ++i) t[i] = y[i];
            for (int len2 = 1; len2 < detail::N; len2 <<= 1)
                for (int i = 0; i < detail::N; i += 2 * len2)
                    for (int j = i; j < i + len2; ++j) { const float a = t[j], b = t[j + len2]; t[j] = a + b; t[j + len2] = a - b; }
            static constexpr float sgn[detail::N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
            for (int i = 0; i < detail::N; ++i) line[i].push (t[i] * h + sgn[i] * x);
            float wl = h * (y[0] - y[1] + y[2] - y[3] + y[4] - y[5] + y[6] - y[7]);
            float wr = h * (y[0] + y[1] - y[2] - y[3] + y[4] + y[5] - y[6] - y[7]);
            wl = (float) post[1].process (post[0].process (wl));
            wr = (float) post[3].process (post[2].process (wr));
            const float m = 0.5f * (wl + wr), sd = 0.5f * (wl - wr) * wid;
            const float eL = m + sd, eR = m - sd;
            L[n0] = inL + mix * (eL - inL);
            if (numCh > 1) R[n0] = inR + mix * (eR - inR);
        }
    }

private:
    void fit()
    {
        const double sc = sizeScale (s);
        std::array<double, detail::K> rt {};
        for (int k = 0; k < detail::K; ++k) rt[k] = targetRt (s, detail::centre (k));
        for (int i = 0; i < detail::N; ++i)
        {
            len[i] = std::round (detail::kLineMs[i] * 0.001 * sc * fs);
            dPh[i] = dsp::twoPi * detail::kModHz[i] / fs;
            std::array<double, detail::K> target {};
            for (int k = 0; k < detail::K; ++k) target[k] = -60.0 * len[i] / (fs * rt[k]);
            auto g = detail::solve (B, target);
            for (int it = 0; it < 2; ++it)
            {
                std::array<double, detail::K> err {};
                for (int k = 0; k < detail::K; ++k)
                {
                    double a = 0; for (int j = 0; j < detail::K; ++j) a += detail::bandFilter (j, fs, g[j]).magnitudeDb (std::min (detail::centre (k), 0.49 * fs), fs);
                    err[k] = target[k] - a;
                }
                const auto d = detail::solve (B, err);
                for (int j = 0; j < detail::K; ++j) g[j] += d[j];
            }
            for (int j = 0; j < detail::K; ++j) { coeffs[i][j] = detail::bandFilter (j, fs, std::clamp (g[j], -90.0, 24.0)); eq[i][j].setCoeffs (coeffs[i][j]); }
            // keep the loop strictly lossy: dense log grid 10 Hz .. 0.5 fs
            double mx = -1e9;
            for (int q = 0; q <= 160; ++q)
            {
                const double hz = 10.0 * std::pow (0.4999 * fs / 10.0, q / 160.0);
                double db = 0; for (int j = 0; j < detail::K; ++j) db += coeffs[i][j].magnitudeDb (hz, fs);
                mx = std::max (mx, db);
            }
            bb[i] = mx > -0.05 ? dsp::dbToGain (-0.05 - mx) : 1.0;
        }
    }

    Settings s;
    double fs = 48000.0;
    std::array<std::array<double, detail::K>, detail::K> B {};
    detail::Line line[detail::N], pre;
    detail::Allpass diff[4];
    dsp::Biquad eq[detail::N][detail::K], post[4];
    dsp::BiquadCoeffs coeffs[detail::N][detail::K];
    double len[detail::N] {}, dPh[detail::N] {}, ph[detail::N] {}, bb[detail::N] {};
    float apState[detail::N] {};
    bool configured = false;
};
}
