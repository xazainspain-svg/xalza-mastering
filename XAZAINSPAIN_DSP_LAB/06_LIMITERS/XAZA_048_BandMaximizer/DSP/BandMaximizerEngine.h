// XAZA BAND MAXIMIZER (catalogue 048) - loudness maximizer that limits in six frequency bands before a final
// sample-peak limiter, so a loud low-frequency peak does not pull down the whole spectrum.
//
// Per channel, u = input * x:
//   split u into 6 bands with LR4 crossovers 120 / 400 / 1200 / 3500 / 9000 Hz (sum = all-pass of u)
//   band k: g_k = lookahead gain keeping |band_k| <= ceiling (Lb = 2 ms), release_k (see below)
//           applied gain = 1 + spectral * (g_k - 1)       (spectral 0 = bands untouched)
//   w = sum of the delayed, gained bands
//   final:  g_f = lookahead gain keeping |w| <= ceiling (Lf = 1.5 ms, release = Release)
//           y = g_f * w delayed by Lf          -> |y| <= ceiling exactly (sample peak)
// Adaptive release scales each band's release by (1000 Hz / centre_k)^(adaptive / 2), clamped to 0.33..4:
//   low bands release slower (less distortion of long periods), high bands faster.
// Link moves each channel towards the smaller gain, per band and in the final stage. Latency = Lb + Lf.
// Delta = what the limiting removes: the delayed band sum without gain - y.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace xaza::bmx
{
using namespace xaza::dsp;

constexpr int numBands = 6;
constexpr double lookBandS = 0.002, lookFinalS = 0.0015;
inline constexpr std::array<double, numBands - 1> crossoverHz { 120.0, 400.0, 1200.0, 3500.0, 9000.0 };
inline constexpr std::array<double, numBands> centreHz { 60.0, 220.0, 700.0, 2050.0, 5600.0, 14000.0 };

struct Params
{
    double inputDb = 0.0;       // 0..24 dB
    double ceilingDb = -0.3;    // -12..0 dBFS
    double releaseMs = 80.0;    // 5..1000 ms
    double spectral = 0.7;      // 0..1: how much of the limiting happens per band
    double adaptive = 0.5;      // 0..1: frequency-dependent band release
    double link = 1.0;          // 0..1
    bool delta = false;
};

inline double bandReleaseScale (int band, double adaptive) noexcept
{
    return std::clamp (std::pow (1000.0 / centreHz[(size_t) band], 0.5 * std::clamp (adaptive, 0.0, 1.0)), 0.33, 4.0);
}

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
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, finalGrDb { 0.0f },
                       shortTermLufs { -120.0f }, integratedLufs { -120.0f };
    std::array<std::atomic<float>, numBands> bandGrDb {};
};

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        Lb = std::max (1, (int) std::lround (lookBandS * fs));
        Lf = std::max (1, (int) std::lround (lookFinalS * fs));
        const std::vector<double> xo (crossoverHz.begin(), crossoverHz.end());
        for (auto& s : split) s.prepare (fs, xo);
        for (auto& d : bandDelay) { d.prepare (2, Lb); d.setDelay (Lb); }
        dFinal.prepare (2, Lf); dFinal.setDelay (Lf);
        dRef.prepare (2, Lf); dRef.setDelay (Lf);
        for (auto& ch : gb) for (auto& g : ch) g.prepare (Lb);
        for (auto& g : gf) g.prepare (Lf);
        loud.prepare (fs, channels);
        for (auto& m : meters.bandGrDb) m.store (0.0f);
        reset();
    }

    void reset()
    {
        for (auto& s : split) s.reset();
        for (auto& d : bandDelay) d.reset();
        dFinal.reset(); dRef.reset();
        for (auto& ch : gb) for (auto& g : ch) g.reset();
        for (auto& g : gf) g.reset();
        loud.reset();
        chunkPos = 0;
        rebuild();
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return Lb + Lf; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        std::array<double, numBands> minB; minB.fill (1.0);
        double minF = 1.0;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            const double link = std::clamp (cur.link, 0.0, 1.0), spec = std::clamp (cur.spectral, 0.0, 1.0);
            std::array<std::array<double, numBands>, 2> band {}, g {};
            for (int c = 0; c < channels; ++c)
            {
                pkIn = std::max (pkIn, std::abs (ch[c][i]));
                split[(size_t) c].process (inGain * ch[c][i], band[(size_t) c].data());
                for (int k = 0; k < numBands; ++k)
                    g[(size_t) c][(size_t) k] = gb[(size_t) c][(size_t) k].next (std::abs (band[(size_t) c][(size_t) k]), ceil);
            }
            if (channels == 2)
                for (int k = 0; k < numBands; ++k)
                {
                    const double gl = std::min (g[0][(size_t) k], g[1][(size_t) k]);
                    g[0][(size_t) k] += link * (gl - g[0][(size_t) k]); g[1][(size_t) k] += link * (gl - g[1][(size_t) k]);
                }
            std::array<double, 2> w {}, ref {}, f { 1.0, 1.0 };
            for (int c = 0; c < channels; ++c)
            {
                for (int k = 0; k < numBands; ++k)
                {
                    const double b = bandDelay[(size_t) k].process (c, band[(size_t) c][(size_t) k]);
                    const double ga = 1.0 + spec * (g[(size_t) c][(size_t) k] - 1.0);
                    ref[(size_t) c] += b; w[(size_t) c] += ga * b;
                    minB[(size_t) k] = std::min (minB[(size_t) k], ga);
                }
                f[(size_t) c] = gf[(size_t) c].next (std::abs (w[(size_t) c]), ceil);
            }
            if (channels == 2) { const double gl = std::min (f[0], f[1]); f[0] += link * (gl - f[0]); f[1] += link * (gl - f[1]); }
            float frame[2] { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                double y = f[(size_t) c] * dFinal.process (c, w[(size_t) c]);
                const double r = dRef.process (c, ref[(size_t) c]);
                frame[c] = (float) y;
                if (cur.delta) y = r - y;
                ch[c][i] = (float) y;
                pkOut = std::max (pkOut, (float) std::abs (frame[c]));
                minF = std::min (minF, f[(size_t) c]);
            }
            loud.processFrame (frame);
            chunkPos = (chunkPos + 1) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.finalGrDb.store ((float) gainToDb (minF), std::memory_order_relaxed);
        for (int k = 0; k < numBands; ++k) meters.bandGrDb[(size_t) k].store ((float) gainToDb (minB[(size_t) k]), std::memory_order_relaxed);
        meters.shortTermLufs.store ((float) std::max (-120.0, loud.getShortTerm()), std::memory_order_relaxed);
        meters.integratedLufs.store ((float) std::max (-120.0, loud.getIntegrated()), std::memory_order_relaxed);
    }

private:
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
        cur.spectral = approach (cur.spectral, target.spectral, smoothK, moved);
        cur.link = approach (cur.link, target.link, smoothK, moved);
        if (! exactlyEqual (cur.releaseMs, target.releaseMs) || ! exactlyEqual (cur.adaptive, target.adaptive)) moved = true;
        cur.releaseMs = target.releaseMs; cur.adaptive = target.adaptive; cur.delta = target.delta;
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.inputDb);
        ceil = dbToGain (cur.ceilingDb);
        const double rel = std::max (0.001, cur.releaseMs * 0.001);
        for (auto& chg : gb)
            for (int k = 0; k < numBands; ++k) chg[(size_t) k].setRelease (rel * bandReleaseScale (k, cur.adaptive), fs);
        for (auto& g : gf) g.setRelease (rel, fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, ceil = 1.0;
    int channels = 2, chunkPos = 0, Lb = 96, Lf = 72;
    Params target, cur;
    std::array<MultibandSplitter, 2> split;
    std::array<DelayLine, numBands> bandDelay;
    DelayLine dFinal, dRef;
    std::array<std::array<LookaheadGain, numBands>, 2> gb;
    std::array<LookaheadGain, 2> gf;
    LoudnessMeter loud;
};
} // namespace xaza::bmx
