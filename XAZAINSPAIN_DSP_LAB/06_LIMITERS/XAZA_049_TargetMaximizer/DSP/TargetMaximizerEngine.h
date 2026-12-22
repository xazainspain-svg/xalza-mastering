// XAZA TARGET MAXIMIZER (catalogue 049) - mastering maximizer that can ride its own input gain towards a
// loudness target, with three limiter styles that differ in lookahead.
//
// Per channel, u = x * dB(gain + auto offset):
//   three lookahead gains run side by side (Punch L = 0.5 ms, Clean 2 ms, Smooth 5 ms); style k reads u delayed
//   by (Lmax - L_k), so every style lines up with u delayed by Lmax = 5 ms
//   y = g_style * u delayed by Lmax          -> |y| <= ceiling exactly (sample peak), any style
//   all three always run, so a style change is a gain step but never an over.
// Auto gain (Target): every 32 samples, while Auto is on and the output short-term loudness is above -70 LUFS,
//   offset += clamp(target - ST, -6, 6) * 0.3 / s * dt, offset limited to -12..+24 dB. Auto off holds the offset.
// Link moves each channel towards the smaller gain. Latency = Lmax. Delta = u delayed - y.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace xaza::tmx
{
using namespace xaza::dsp;

constexpr int numStyles = 3;
inline constexpr std::array<double, numStyles> lookS { 0.0005, 0.002, 0.005 };   // Punch, Clean, Smooth
constexpr double autoRatePerS = 0.3, autoMinDb = -12.0, autoMaxDb = 24.0;

struct Params
{
    double gainDb = 0.0;        // 0..24 dB manual gain
    double ceilingDb = -0.3;    // -12..0 dBFS
    double releaseMs = 100.0;   // 5..1000 ms
    int style = 1;              // 0 Punch, 1 Clean, 2 Smooth
    double link = 1.0;          // 0..1
    bool autoGain = false;
    double targetLufs = -10.0;  // -20..-5 LUFS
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
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, grDb { 0.0f }, autoGainDb { 0.0f },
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
        for (int k = 0; k < numStyles; ++k) L[(size_t) k] = std::max (1, (int) std::lround (lookS[(size_t) k] * fs));
        Lmax = L[numStyles - 1];
        main.prepare (2, Lmax); main.setDelay (Lmax);
        for (int k = 0; k < numStyles; ++k)
        {
            pre[(size_t) k].prepare (2, Lmax); pre[(size_t) k].setDelay (Lmax - L[(size_t) k]);
            for (auto& g : lg[(size_t) k]) g.prepare (L[(size_t) k]);
        }
        loud.prepare (fs, channels);
        reset();
    }

    void reset()
    {
        main.reset();
        for (auto& d : pre) d.reset();
        for (auto& s : lg) for (auto& g : s) g.reset();
        loud.reset();
        offsetDb = 0.0;
        chunkPos = 0;
        rebuild();
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return Lmax; }
    double autoOffsetDb() const noexcept { return offsetDb; }
    void setAutoOffsetDb (double db) noexcept { offsetDb = std::clamp (db, autoMinDb, autoMaxDb); rebuild(); }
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
            const int st = std::clamp (cur.style, 0, numStyles - 1);
            std::array<double, 2> u {}, g { 1.0, 1.0 };
            for (int c = 0; c < channels; ++c)
            {
                pkIn = std::max (pkIn, std::abs (ch[c][i]));
                u[(size_t) c] = inGain * ch[c][i];
                for (int k = 0; k < numStyles; ++k)
                {
                    const double gk = lg[(size_t) k][(size_t) c].next (std::abs (pre[(size_t) k].process (c, u[(size_t) c])), ceil);
                    if (k == st) g[(size_t) c] = gk;
                }
            }
            if (channels == 2) { const double gl = std::min (g[0], g[1]); g[0] += link * (gl - g[0]); g[1] += link * (gl - g[1]); }
            float frame[2] { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                const double d = main.process (c, u[(size_t) c]);
                double y = g[(size_t) c] * d;
                frame[c] = (float) y;
                if (cur.delta) y = d - y;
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
        meters.autoGainDb.store ((float) offsetDb, std::memory_order_relaxed);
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
        cur.gainDb = approach (cur.gainDb, target.gainDb, smoothK, moved);
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        cur.link = approach (cur.link, target.link, smoothK, moved);
        if (! exactlyEqual (cur.releaseMs, target.releaseMs)) moved = true;
        cur.releaseMs = target.releaseMs; cur.style = target.style; cur.delta = target.delta;
        cur.autoGain = target.autoGain; cur.targetLufs = target.targetLufs;
        if (cur.autoGain)
        {
            const double st = loud.getShortTerm();
            if (st > -70.0)
            {
                offsetDb = std::clamp (offsetDb + std::clamp (cur.targetLufs - st, -6.0, 6.0) * autoRatePerS * chunk / fs, autoMinDb, autoMaxDb);
                moved = true;
            }
        }
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.gainDb + offsetDb);
        ceil = dbToGain (cur.ceilingDb);
        const double rel = std::max (0.001, cur.releaseMs * 0.001);
        for (auto& s : lg) for (auto& g : s) g.setRelease (rel, fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, ceil = 1.0, offsetDb = 0.0;
    int channels = 2, chunkPos = 0, Lmax = 240;
    std::array<int, numStyles> L { 24, 96, 240 };
    Params target, cur;
    DelayLine main;
    std::array<DelayLine, numStyles> pre;
    std::array<std::array<LookaheadGain, 2>, numStyles> lg;
    LoudnessMeter loud;
};
} // namespace xaza::tmx
