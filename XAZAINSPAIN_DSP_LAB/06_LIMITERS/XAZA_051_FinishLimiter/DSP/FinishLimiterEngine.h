// XAZA FINISH LIMITER (catalogue 051) - final-stage limiter: optional Enhance (slow upward level lift for density),
// lookahead sample-peak limiter, and output word-length reduction with TPDF dither and optional noise shaping.
//
// Per channel, u = x * dB(input):
//   Enhance e (0..1): stereo-linked RMS (one pole on the mean square, 300 ms); upward gain
//     gu = clamp((ref / rms)^(e / 2), 1, dB(6)), ref = ceiling - 6 dB; gu smoothed by a 20 ms one-pole
//     (quiet passages are lifted more than loud ones; e = 0 -> gain 1)
//   limiter: lookahead gain (L = 2 ms) keeping |v| <= threshold, release Release; y = g * v delayed by L
//     threshold = ceiling, minus 4 LSB of the output word length when dither is on (room for the dither)
//   word length (Off / 24 / 20 / 16 bit): q = round((y + e_s + tpdf) / D) * D, D = 2^(1 - bits);
//     tpdf = (r1 - r2) * D (r in [0,1)), noise shaping (1st order error feedback) e_s = error of the previous sample
//   Gain Match multiplies the output by dB(-input) (listening at matched level; with it on the ceiling is not
//   guaranteed, it is a monitoring aid).
// Link moves each channel towards the smaller gain. Latency = L. Delta = v delayed - y (before word length).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace xaza::fnl
{
using namespace xaza::dsp;

constexpr double lookS = 0.002, rmsTauS = 0.3, enhanceSmoothS = 0.02, enhanceMaxDb = 6.0, enhanceRefBelowCeilDb = 6.0;
enum WordLength { wlOff = 0, wl24, wl20, wl16 };
inline int bitsOf (int wl) noexcept { return wl == wl24 ? 24 : wl == wl20 ? 20 : wl == wl16 ? 16 : 0; }

struct Params
{
    double inputDb = 0.0;      // 0..24 dB
    double ceilingDb = -0.3;   // -12..0 dBFS
    double releaseMs = 100.0;  // 5..1000 ms
    double enhance = 0.0;      // 0..1
    double link = 1.0;         // 0..1
    int wordLength = wlOff;
    bool shaping = false;
    bool gainMatch = false;
    bool delta = false;
};

/** Sliding-window minimum (monotonic deque in a ring). */
class WindowMin
{
public:
    void prepare (int window)
    {
        cap = std::max (1, window) + 1; w = cap - 1;
        vals.assign ((size_t) cap, 0.0); idx.assign ((size_t) cap, 0);
        reset();
    }
    void reset() noexcept { head = tail = count = 0; t = 0; }
    double process (double v) noexcept
    {
        while (count > 0)
        {
            int back = tail - 1; if (back < 0) back += cap;
            if (vals[(size_t) back] >= v) { tail = back; --count; } else break;
        }
        vals[(size_t) tail] = v; idx[(size_t) tail] = t;
        if (++tail == cap) tail = 0;
        ++count;
        while (idx[(size_t) head] <= t - w) { if (++head == cap) head = 0; --count; }
        ++t;
        return vals[(size_t) head];
    }
private:
    std::vector<double> vals;
    std::vector<long long> idx;
    int cap = 2, w = 1, head = 0, tail = 0, count = 0;
    long long t = 0;
};

/** Lookahead gain for one channel (see the header comment). */
class LookaheadGain
{
public:
    void prepare (int L)
    {
        look = std::max (1, L);
        minFilt.prepare (look + 1);
        box.assign ((size_t) look, 1.0);
        reset();
    }
    void reset() noexcept { minFilt.reset(); std::fill (box.begin(), box.end(), 1.0); boxSum = look; boxPos = 0; gr = 1.0; }
    void setRelease (double seconds, double fs) noexcept { aR = timeConstantCoeff (seconds, fs); }
    double next (double detector, double threshold) noexcept
    {
        const double gd = detector > threshold ? threshold / detector : 1.0;
        const double gm = minFilt.process (gd);
        gr = std::min (gm, 1.0 + aR * (gr - 1.0));
        boxSum += gr - box[(size_t) boxPos];
        box[(size_t) boxPos] = gr;
        if (++boxPos == look)
        {
            boxPos = 0; boxSum = 0.0;
            for (int i = 0; i < look; ++i) boxSum += box[(size_t) i];   // no drift
        }
        return std::min (1.0, boxSum / look);
    }
private:
    WindowMin minFilt;
    std::vector<double> box;
    double aR = 0.0, gr = 1.0, boxSum = 1.0;
    int look = 1, boxPos = 0;
};

struct Meters
{
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, grDb { 0.0f }, enhanceDb { 0.0f },
                       shortTermLufs { -120.0f }, integratedLufs { -120.0f };
};

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        L = std::max (1, (int) std::lround (lookS * fs));
        dly.prepare (2, L); dly.setDelay (L);
        for (auto& g : lg) g.prepare (L);
        aRms = timeConstantCoeff (rmsTauS, fs); aEnh = timeConstantCoeff (enhanceSmoothS, fs);
        loud.prepare (fs, channels);
        reset();
    }

    void reset()
    {
        dly.reset();
        for (auto& g : lg) g.reset();
        ms = 0.0; gu = 1.0; err = { 0.0, 0.0 };
        rng = { 0x9E3779B97F4A7C15ULL, 0xD1B54A32D192ED03ULL };
        loud.reset();
        chunkPos = 0;
        rebuild();
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return L; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        double minG = 1.0;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            const double link = std::clamp (cur.link, 0.0, 1.0);
            std::array<double, 2> v {}, g { 1.0, 1.0 };
            double sq = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                pkIn = std::max (pkIn, std::abs (ch[c][i]));
                v[(size_t) c] = inGain * ch[c][i];
                sq += v[(size_t) c] * v[(size_t) c];
            }
            ms = sq / channels + aRms * (ms - sq / channels);
            double gt = 1.0;
            if (cur.enhance > 0.0 && ms > 1.0e-12)
                gt = std::clamp (std::pow (enhRef / std::sqrt (ms), 0.5 * cur.enhance), 1.0, enhMax);
            gu = gt + aEnh * (gu - gt);
            for (int c = 0; c < channels; ++c)
            {
                v[(size_t) c] *= gu;
                g[(size_t) c] = lg[(size_t) c].next (std::abs (v[(size_t) c]), thr);
            }
            if (channels == 2) { const double gl = std::min (g[0], g[1]); g[0] += link * (gl - g[0]); g[1] += link * (gl - g[1]); }
            float frame[2] { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                const double d = dly.process (c, (float) v[(size_t) c]);
                double y = g[(size_t) c] * d;
                if (D > 0.0)
                {
                    const double r1 = rand01 (c), r2 = rand01 (c);
                    const double want = y - (cur.shaping ? err[(size_t) c] : 0.0);
                    const double q = std::clamp (std::round ((want + (r1 - r2) * D) / D) * D, -qMax, qMax);
                    err[(size_t) c] = q - want;
                    y = q;
                }
                frame[c] = (float) y;
                if (cur.delta) y = d - g[(size_t) c] * d;
                if (cur.gainMatch) y *= matchGain;
                ch[c][i] = (float) y;
                pkOut = std::max (pkOut, (float) std::abs (frame[c]));
                minG = std::min (minG, g[(size_t) c]);
            }
            loud.processFrame (frame);
            chunkPos = (chunkPos + 1) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.grDb.store ((float) gainToDb (minG), std::memory_order_relaxed);
        meters.enhanceDb.store ((float) gainToDb (gu), std::memory_order_relaxed);
        meters.shortTermLufs.store ((float) std::max (-120.0, loud.getShortTerm()), std::memory_order_relaxed);
        meters.integratedLufs.store ((float) std::max (-120.0, loud.getIntegrated()), std::memory_order_relaxed);
    }

private:
    double rand01 (int c) noexcept
    {
        auto& s = rng[(size_t) c];
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        return (double) (s >> 11) / 9007199254740992.0;
    }

    static double approach (double c, double t, double k, bool& moved)
    {
        if (exactlyEqual (c, t)) return c;
        moved = true;
        const double nx = c + (t - c) * k;
        return std::abs (nx - t) <= 1.0e-4 * std::max (1.0, std::abs (t)) ? t : nx;
    }

    void advance()
    {
        bool moved = false;
        cur.inputDb = approach (cur.inputDb, target.inputDb, smoothK, moved);
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        cur.enhance = approach (cur.enhance, target.enhance, smoothK, moved);
        cur.link = approach (cur.link, target.link, smoothK, moved);
        if (! exactlyEqual (cur.releaseMs, target.releaseMs) || cur.wordLength != target.wordLength) moved = true;
        cur.releaseMs = target.releaseMs; cur.wordLength = target.wordLength; cur.shaping = target.shaping;
        cur.gainMatch = target.gainMatch; cur.delta = target.delta;
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.inputDb);
        matchGain = 1.0 / inGain;
        ceil = dbToGain (cur.ceilingDb);
        const int bits = bitsOf (cur.wordLength);
        D = bits > 0 ? std::ldexp (1.0, 1 - bits) : 0.0;
        thr = std::max (ceil - 4.0 * D, 0.5 * ceil);
        qMax = std::floor (ceil / std::max (D, 1.0e-30)) * D;     // largest code at or below the ceiling
        if (D <= 0.0) qMax = ceil;
        enhRef = dbToGain (cur.ceilingDb - enhanceRefBelowCeilDb); enhMax = dbToGain (enhanceMaxDb);
        for (auto& g : lg) g.setRelease (std::max (0.001, cur.releaseMs * 0.001), fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, matchGain = 1.0, ceil = 1.0, thr = 1.0, D = 0.0, qMax = 1.0;
    double aRms = 0.0, aEnh = 0.0, ms = 0.0, gu = 1.0, enhRef = 0.5, enhMax = 2.0;
    int channels = 2, chunkPos = 0, L = 96;
    Params target, cur;
    DelayLine dly;
    std::array<LookaheadGain, 2> lg;
    std::array<double, 2> err { 0.0, 0.0 };
    std::array<std::uint64_t, 2> rng {};
    LoudnessMeter loud;
};
} // namespace xaza::fnl
