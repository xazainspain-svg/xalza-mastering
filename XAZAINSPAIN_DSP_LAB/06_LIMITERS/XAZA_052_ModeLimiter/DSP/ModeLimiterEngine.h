// XAZA MODE LIMITER (catalogue 052) - mastering limiter with four gain laws (modes) and optional inter-sample
// peak detection.
//
// Per channel, u = x * dB(input). Detector d:
//   ISP off: |u| delayed by T (T = latency of the true-peak detector, 16 samples)
//   ISP on : max of |u| and the 4x (or more, >= 192 kHz) interpolated values around it (TruePeakDetector of the
//            Core: BS.1770 method), which is also delayed by T
// Modes (lookahead L, gain law):
//   Modern 1.5 ms, Classic 5 ms, Aggressive 0.3 ms with half the release: gd = min(1, ceiling / d)
//   Soft 1.5 ms: soft knee from 6 dB under the ceiling: z = d / ceiling, f(z) = z for z <= 0.5,
//        f(z) = 0.5 + 0.5 tanh((z - 0.5) / 0.5) above; gd = f(z) / z  (f < 1, so the ceiling still holds)
//   each mode reads d delayed by (Lmax - L), so all line up with u delayed by Lmax + T; all 8 gains (4 modes x
//   ISP off/on) always run, so switching never lets an over through.
// Lookahead gain (as 045-051): gm = min of gd over L+1 samples, gr = min(gm, 1 + aR (gr - 1)), g = mean(gr, L).
// y = g * u delayed (Lmax + T): sample peak <= ceiling exactly in every mode; with ISP the inter-sample peaks are
// lowered too (measured, not guaranteed: the gain moves between samples).
// Link moves each channel towards the smaller gain. Delta = u delayed - y.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace xaza::mdl
{
using namespace xaza::dsp;

enum Mode { modern = 0, classic, aggressive, soft, numModes };
inline constexpr std::array<double, numModes> lookS { 0.0015, 0.005, 0.0003, 0.0015 };
inline constexpr std::array<double, numModes> releaseScale { 1.0, 1.0, 0.5, 1.0 };

struct Params
{
    double inputDb = 0.0;      // 0..24 dB
    double ceilingDb = -0.3;   // -12..0 dBFS
    double releaseMs = 100.0;  // 5..1000 ms
    int mode = modern;
    bool isp = false;
    double link = 1.0;         // 0..1
    bool delta = false;
};

inline double softGain (double z) noexcept   // z = level / ceiling
{
    if (z <= 0.5) return 1.0;
    return (0.5 + 0.5 * std::tanh ((z - 0.5) / 0.5)) / z;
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
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, grDb { 0.0f },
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
        tpd.prepare (fs, 2);
        T = tpd.latency();
        for (int k = 0; k < numModes; ++k) L[(size_t) k] = std::max (1, (int) std::lround (lookS[(size_t) k] * fs));
        Lmax = *std::max_element (L.begin(), L.end());
        main.prepare (2, Lmax + T); main.setDelay (Lmax + T);
        samp.prepare (2, T); samp.setDelay (T);
        for (int i = 0; i < 2; ++i)
            for (int k = 0; k < numModes; ++k)
            {
                pre[(size_t) i][(size_t) k].prepare (2, Lmax); pre[(size_t) i][(size_t) k].setDelay (Lmax - L[(size_t) k]);
                for (auto& g : lg[(size_t) i][(size_t) k]) g.prepare (L[(size_t) k]);
            }
        loud.prepare (fs, channels);
        reset();
    }

    void reset()
    {
        main.reset(); samp.reset(); tpd.reset();
        for (auto& a : pre) for (auto& d : a) d.reset();
        for (auto& a : lg) for (auto& b : a) for (auto& g : b) g.reset();
        loud.reset();
        chunkPos = 0;
        rebuild();
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return Lmax + T; }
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
            const int md = std::clamp (cur.mode, 0, numModes - 1), ip = cur.isp ? 1 : 0;
            std::array<double, 2> u {}, g { 1.0, 1.0 };
            for (int c = 0; c < channels; ++c)
            {
                pkIn = std::max (pkIn, std::abs (ch[c][i]));
                u[(size_t) c] = inGain * ch[c][i];
                const float uf = (float) u[(size_t) c];
                const double det[2] = { std::abs ((double) samp.process (c, uf)), tpd.process (c, uf) };
                for (int s = 0; s < 2; ++s)
                    for (int k = 0; k < numModes; ++k)
                    {
                        const double d = std::abs ((double) pre[(size_t) s][(size_t) k].process (c, (float) det[s]));
                        const double gd = k == soft ? softGain (d / ceil) : (d > ceil ? ceil / d : 1.0);
                        // the lookahead gain keeps |d| <= ceil * (gd at the peak); feed it the level that gd maps to
                        const double gk = lg[(size_t) s][(size_t) k][(size_t) c].next (gd < 1.0 ? ceil / gd : 0.0, ceil);
                        if (s == ip && k == md) g[(size_t) c] = gk;
                    }
            }
            if (channels == 2) { const double gl = std::min (g[0], g[1]); g[0] += link * (gl - g[0]); g[1] += link * (gl - g[1]); }
            float frame[2] { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                const double d = main.process (c, (float) u[(size_t) c]);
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
        cur.link = approach (cur.link, target.link, smoothK, moved);
        if (! exactlyEqual (cur.releaseMs, target.releaseMs)) moved = true;
        cur.releaseMs = target.releaseMs; cur.mode = target.mode; cur.isp = target.isp; cur.delta = target.delta;
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.inputDb);
        ceil = dbToGain (cur.ceilingDb);
        const double rel = std::max (0.001, cur.releaseMs * 0.001);
        for (auto& a : lg)
            for (int k = 0; k < numModes; ++k)
                for (auto& g : a[(size_t) k]) g.setRelease (rel * releaseScale[(size_t) k], fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, ceil = 1.0;
    int channels = 2, chunkPos = 0, Lmax = 240, T = 16;
    std::array<int, numModes> L { 72, 240, 14, 72 };
    Params target, cur;
    TruePeakDetector tpd;
    DelayLine main, samp;
    std::array<std::array<DelayLine, numModes>, 2> pre;
    std::array<std::array<std::array<LookaheadGain, 2>, numModes>, 2> lg;
    LoudnessMeter loud;
};
} // namespace xaza::mdl
