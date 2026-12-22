// XAZA STAGE LIMITER (catalogue 047) - two-stage transparent peak limiter: a slow stage takes the sustained
// part of the reduction, a fast stage catches what is left, and the fast stage holds the ceiling on every
// sample.
//
// Per channel, u = input * x:
//   stage 1: g1 = lookahead gain keeping |u| <= ceiling * headroom (L1 = 3 ms, slow release)
//            v = u delayed by L1, times g1
//   stage 2: g2 = lookahead gain keeping |v| <= ceiling (L2 = 1.5 ms, fast release)
//            y = v delayed by L2, times g2           -> |y| <= ceiling exactly (sample peak)
// Lookahead gain (as 045/046): gd = min(1, thr / |d|), gm = min(gd over L+1 samples),
//   gr = min(gm, 1 + aR (gr[n-1] - 1)), g = mean(gr over L samples); each term <= gd of the sample leaving
//   the delay line, so |delayed d| g <= thr.
// Auto release (0..1) lengthens the fast release while stage 1 is reducing: aR2 uses
//   release2 * (1 + 4 auto (1 - g1)), so sustained loud passages release slower (less distortion) and
//   isolated peaks release at the set speed.
// Link moves each channel towards the smaller gain of each stage. Latency = L1 + L2.
// Delta = what the limiter removes: input * x (delayed) - y.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::sgl
{
using namespace xaza::dsp;

constexpr double look1S = 0.003, look2S = 0.0015;

struct Params
{
    double inputDb = 0.0;          // 0..24 dB
    double ceilingDb = -0.3;       // -12..0 dBFS
    double headroomDb = 2.0;       // 0..6 dB: stage 1 threshold above the ceiling (6 = stage 1 almost idle)
    double slowReleaseMs = 400.0;  // 50..3000 ms
    double fastReleaseMs = 20.0;   // 1..300 ms
    double autoRelease = 0.5;      // 0..1
    double link = 1.0;             // 0..1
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
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, gr1Db { 0.0f }, gr2Db { 0.0f },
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
        L1 = std::max (1, (int) std::lround (look1S * fs));
        L2 = std::max (1, (int) std::lround (look2S * fs));
        d1.prepare (2, L1); d1.setDelay (L1);
        d2.prepare (2, L2); d2.setDelay (L2);
        dry.prepare (2, L1 + L2); dry.setDelay (L1 + L2);
        for (auto& g : g1) g.prepare (L1);
        for (auto& g : g2) g.prepare (L2);
        loud.prepare (fs, channels);
        reset();
    }

    void reset()
    {
        d1.reset(); d2.reset(); dry.reset();
        for (auto& g : g1) g.reset();
        for (auto& g : g2) g.reset();
        last1 = { 1.0, 1.0 };
        loud.reset();
        chunkPos = 0;
        rebuild();
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return L1 + L2; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        double min1 = 1.0, min2 = 1.0;
        const double link = std::clamp (cur.link, 0.0, 1.0);
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            std::array<double, 2> u {}, a { 1.0, 1.0 }, v {}, b { 1.0, 1.0 };
            for (int c = 0; c < channels; ++c)
            {
                pkIn = std::max (pkIn, std::abs (ch[c][i]));
                u[(size_t) c] = inGain * ch[c][i];
                a[(size_t) c] = g1[(size_t) c].next (std::abs (u[(size_t) c]), thr1);
            }
            if (channels == 2) { const double gl = std::min (a[0], a[1]); a[0] += link * (gl - a[0]); a[1] += link * (gl - a[1]); }
            for (int c = 0; c < channels; ++c)
            {
                v[(size_t) c] = a[(size_t) c] * d1.process (c, u[(size_t) c]);
                // fast release follows stage 1's current reduction (auto release)
                g2[(size_t) c].setRelease (rel2 * (1.0 + 4.0 * cur.autoRelease * (1.0 - a[(size_t) c])), fs);
                b[(size_t) c] = g2[(size_t) c].next (std::abs (v[(size_t) c]), ceil);
            }
            if (channels == 2) { const double gl = std::min (b[0], b[1]); b[0] += link * (gl - b[0]); b[1] += link * (gl - b[1]); }
            float frame[2] { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                double y = b[(size_t) c] * d2.process (c, v[(size_t) c]);
                const double ref = dry.process (c, u[(size_t) c]);
                frame[c] = (float) y;
                if (cur.delta) y = ref - y;
                ch[c][i] = (float) y;
                pkOut = std::max (pkOut, (float) std::abs (frame[c]));
                min1 = std::min (min1, a[(size_t) c]); min2 = std::min (min2, b[(size_t) c]);
            }
            loud.processFrame (frame);
            chunkPos = (chunkPos + 1) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.gr1Db.store ((float) gainToDb (min1), std::memory_order_relaxed);
        meters.gr2Db.store ((float) gainToDb (min2), std::memory_order_relaxed);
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
        cur.headroomDb = approach (cur.headroomDb, target.headroomDb, smoothK, moved);
        cur.link = approach (cur.link, target.link, smoothK, moved);
        cur.autoRelease = approach (cur.autoRelease, target.autoRelease, smoothK, moved);
        if (! exactlyEqual (cur.slowReleaseMs, target.slowReleaseMs) || ! exactlyEqual (cur.fastReleaseMs, target.fastReleaseMs)) moved = true;
        cur.slowReleaseMs = target.slowReleaseMs; cur.fastReleaseMs = target.fastReleaseMs; cur.delta = target.delta;
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.inputDb);
        ceil = dbToGain (cur.ceilingDb);
        thr1 = dbToGain (cur.ceilingDb + std::clamp (cur.headroomDb, 0.0, 6.0));
        for (auto& g : g1) g.setRelease (std::max (0.001, cur.slowReleaseMs * 0.001), fs);
        rel2 = std::max (0.001, cur.fastReleaseMs * 0.001);
        for (auto& g : g2) g.setRelease (rel2, fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, ceil = 1.0, thr1 = 1.0, rel2 = 0.02;
    int channels = 2, chunkPos = 0, L1 = 144, L2 = 72;
    Params target, cur;
    DelayLine d1, d2, dry;
    std::array<LookaheadGain, 2> g1, g2;
    std::array<double, 2> last1 { 1.0, 1.0 };
    LoudnessMeter loud;
};
} // namespace xaza::sgl
