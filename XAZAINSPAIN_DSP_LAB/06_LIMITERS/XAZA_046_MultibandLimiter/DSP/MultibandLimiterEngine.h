// XAZA MULTIBAND LIMITER (catalogue 046) - four-band lookahead peak limiter followed by a full-band
// lookahead limiter that holds the output ceiling on every sample.
//
// Per channel (L = 2 ms lookahead in samples):
//   u = input * x -> LR4 split into 4 bands (allpass-compensated: sum of the bands = allpass(u))
//   band k:  g_k = lookahead gain that keeps |band_k| <= threshold_k (release_k), linked across channels
//            v_k = band_k delayed by L, times g_k
//   sum s = v_1 + .. + v_4
//   final:   g = lookahead gain that keeps |s| <= ceiling (final release), linked; y = s delayed by L, times g
// Lookahead gain (per channel, same construction as 045, without adaptive release):
//   gd = min(1, thr / |d|), gm = min(gd over the last L+1 samples), gr = min(gm, 1 + aR (gr[n-1] - 1)),
//   g = mean(gr over the last L samples).  Every term of the mean is <= gd of the sample now leaving the
//   delay line, so |delayed d| * g <= thr exactly (sample peak). Linking moves each channel towards the
//   smaller gain, which keeps both below their own requirement.
// Below every threshold the plug-in is an allpass with gain "input" and latency 2 L.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::mbl
{
using namespace xaza::dsp;

constexpr int numBands = 4;
constexpr double lookaheadS = 0.002;

struct Params
{
    double inputDb = 0.0;                                         // 0..24 dB
    std::array<double, numBands - 1> xoHz { 120.0, 1000.0, 6000.0 };
    std::array<double, numBands> thresholdDb { 0.0, 0.0, 0.0, 0.0 };   // -24..0 dBFS per band
    std::array<double, numBands> releaseMs { 120.0, 80.0, 50.0, 30.0 }; // 1..1000 ms per band
    double ceilingDb = -0.3;                                      // -12..0 dBFS, final stage
    double finalReleaseMs = 50.0;                                 // 1..1000 ms
    double link = 1.0;                                            // 0..1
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
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, finalGrDb { 0.0f };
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
        L = std::max (1, (int) std::lround (lookaheadS * fs));
        for (auto& s : split) s.prepare (fs, { cur.xoHz[0], cur.xoHz[1], cur.xoHz[2] });
        for (auto& d : bandDelay) { d.prepare (2, L); d.setDelay (L); }
        finalDelay.prepare (2, L); finalDelay.setDelay (L);
        for (auto& b : bandGain) for (auto& g : b) g.prepare (L);
        for (auto& g : finalGain) g.prepare (L);
        reset();
    }

    void reset()
    {
        for (auto& s : split) s.prepare (fs, { cur.xoHz[0], cur.xoHz[1], cur.xoHz[2] });
        for (auto& d : bandDelay) d.reset();
        finalDelay.reset();
        for (auto& b : bandGain) for (auto& g : b) g.reset();
        for (auto& g : finalGain) g.reset();
        chunkPos = 0;
        rebuild (true);
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild (true); }
    int latency() const noexcept { return 2 * L; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        double minFinal = 1.0;
        std::array<double, numBands> minBand { 1.0, 1.0, 1.0, 1.0 };
        const double link = std::clamp (cur.link, 0.0, 1.0);
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            std::array<std::array<double, numBands>, 2> bands {};
            std::array<double, 2> sum { 0.0, 0.0 };
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                pkIn = std::max (pkIn, (float) std::abs (x));
                split[(size_t) c].process (inGain * x, bands[(size_t) c].data());
            }
            for (int k = 0; k < numBands; ++k)
            {
                std::array<double, 2> g { 1.0, 1.0 };
                for (int c = 0; c < channels; ++c) g[(size_t) c] = bandGain[(size_t) k][(size_t) c].next (std::abs (bands[(size_t) c][(size_t) k]), thr[(size_t) k]);
                if (channels == 2) { const double gl = std::min (g[0], g[1]); g[0] += link * (gl - g[0]); g[1] += link * (gl - g[1]); }
                for (int c = 0; c < channels; ++c)
                {
                    sum[(size_t) c] += g[(size_t) c] * bandDelay[(size_t) k].process (c, bands[(size_t) c][(size_t) k]);
                    minBand[(size_t) k] = std::min (minBand[(size_t) k], g[(size_t) c]);
                }
            }
            std::array<double, 2> g { 1.0, 1.0 };
            for (int c = 0; c < channels; ++c) g[(size_t) c] = finalGain[(size_t) c].next (std::abs (sum[(size_t) c]), ceil);
            if (channels == 2) { const double gl = std::min (g[0], g[1]); g[0] += link * (gl - g[0]); g[1] += link * (gl - g[1]); }
            for (int c = 0; c < channels; ++c)
            {
                const double y = g[(size_t) c] * finalDelay.process (c, sum[(size_t) c]);
                ch[c][i] = (float) y;
                pkOut = std::max (pkOut, (float) std::abs (y));
                minFinal = std::min (minFinal, g[(size_t) c]);
            }
            chunkPos = (chunkPos + 1) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.finalGrDb.store ((float) gainToDb (minFinal), std::memory_order_relaxed);
        for (int k = 0; k < numBands; ++k) meters.bandGrDb[(size_t) k].store ((float) gainToDb (minBand[(size_t) k]), std::memory_order_relaxed);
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
        for (size_t k = 0; k < numBands - 1; ++k) cur.xoHz[k] = approach (cur.xoHz[k], target.xoHz[k], smoothK, moved);
        for (size_t k = 0; k < numBands; ++k)
        {
            cur.thresholdDb[k] = approach (cur.thresholdDb[k], target.thresholdDb[k], smoothK, moved);
            if (! exactlyEqual (cur.releaseMs[k], target.releaseMs[k])) { cur.releaseMs[k] = target.releaseMs[k]; moved = true; }
        }
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        if (! exactlyEqual (cur.finalReleaseMs, target.finalReleaseMs)) { cur.finalReleaseMs = target.finalReleaseMs; moved = true; }
        cur.link = approach (cur.link, target.link, smoothK, moved);
        if (moved) rebuild (false);
    }

    void rebuild (bool crossoversToo)
    {
        inGain = dbToGain (cur.inputDb);
        ceil = dbToGain (cur.ceilingDb);
        // crossovers: keep them ordered and below 0.45 fs
        std::array<double, numBands - 1> xo = cur.xoHz;
        xo[0] = std::clamp (xo[0], 20.0, 0.45 * fs);
        for (size_t k = 1; k < xo.size(); ++k) xo[k] = std::clamp (xo[k], xo[k - 1] * 1.25, 0.45 * fs);
        for (size_t k = 0; k < xo.size(); ++k)
            if (crossoversToo || ! exactlyEqual (xo[k], appliedXo[k]))
            {
                for (auto& s : split) s.setCrossover ((int) k, xo[k]);
                appliedXo[k] = xo[k];
            }
        for (size_t k = 0; k < numBands; ++k)
        {
            thr[k] = dbToGain (cur.thresholdDb[k]);
            for (auto& g : bandGain[k]) g.setRelease (std::max (0.001, cur.releaseMs[k] * 0.001), fs);
        }
        for (auto& g : finalGain) g.setRelease (std::max (0.001, cur.finalReleaseMs * 0.001), fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, ceil = 1.0;
    int channels = 2, chunkPos = 0, L = 96;
    Params target, cur;
    std::array<double, numBands> thr { 1.0, 1.0, 1.0, 1.0 };
    std::array<double, numBands - 1> appliedXo {};
    std::array<MultibandSplitter, 2> split;
    std::array<DelayLine, numBands> bandDelay;
    DelayLine finalDelay;
    std::array<std::array<LookaheadGain, 2>, numBands> bandGain;
    std::array<LookaheadGain, 2> finalGain;
};
} // namespace xaza::mbl
