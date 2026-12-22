// XAZA EASY MAXIMIZER (catalogue 050) - one-knob maximizer: Loudness sets the gain into a lookahead limiter, and
// Style chooses how the loudness is made.
//
// Per channel, u = x * dB(0.15 * Loudness%)            (0..+15 dB)
//   Wide:   M/S, side x dB(3 * Loudness)                (0..+3 dB of extra side, mid untouched)
//   De-ess: LR4 split at 5 kHz; the high band is reduced so its envelope stays <= the envelope of the low band
//           further low-passed at 2.5 kHz (detector only, keeps the crossover skirt of the highs out of it)
//           (sibilance = highs louder than the rest), at most 12 dB (envelopes: peak followers, attack 1 ms,
//           release 60 ms, linked between channels)
//   limiter: two lookahead gains run side by side, short (0.5 ms, Punch) and long (5 ms, the other styles); the
//            short one reads u delayed by 4.5 ms so both line up with u delayed by 5 ms
//   y = g_style * u delayed 5 ms           -> |y| <= ceiling exactly (sample peak)
// Release per style: Transparent 200, Loud 40, Punch 80, Wide 200, De-ess 150 ms. Link 100 %.
// Delta = u delayed - y (after Wide / De-ess: it is what the limiter removes).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace xaza::emx
{
using namespace xaza::dsp;

enum Style { transparent = 0, loud, punch, wide, deess, numStyles };
inline constexpr std::array<double, numStyles> releaseMs { 200.0, 40.0, 80.0, 200.0, 150.0 };
constexpr double shortLookS = 0.0005, longLookS = 0.005, deessHz = 5000.0, deessMaxCutDb = 12.0;

struct Params
{
    double loudness = 0.0;      // 0..1
    double ceilingDb = -0.3;    // -6..0 dBFS
    int style = transparent;
    bool delta = false;
};

inline double loudnessGainDb (double loudness) noexcept { return 15.0 * std::clamp (loudness, 0.0, 1.0); }
inline double wideSideDb (double loudness) noexcept { return 3.0 * std::clamp (loudness, 0.0, 1.0); }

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
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, grDb { 0.0f }, deessDb { 0.0f },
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
        Ls = std::max (1, (int) std::lround (shortLookS * fs));
        Ll = std::max (Ls, (int) std::lround (longLookS * fs));
        main.prepare (2, Ll); main.setDelay (Ll);
        preShort.prepare (2, Ll); preShort.setDelay (Ll - Ls);
        for (auto& g : gShort) g.prepare (Ls);
        for (auto& g : gLong) g.prepare (Ll);
        for (auto& s : split) s.prepare (fs, { deessHz });
        for (auto& f : detLp) f.setCoeffs (designBiquad (FilterType::LowPass, fs, 2500.0));
        aAtt = timeConstantCoeff (0.001, fs); aRel = timeConstantCoeff (0.060, fs);
        loud.prepare (fs, channels);
        reset();
    }

    void reset()
    {
        main.reset(); preShort.reset();
        for (auto& g : gShort) g.reset();
        for (auto& g : gLong) g.reset();
        for (auto& s : split) s.reset();
        for (auto& f : detLp) f.reset();
        envL = envH = 0.0;
        loud.reset();
        chunkPos = 0;
        rebuild();
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return Ll; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        double minG = 1.0, minD = 1.0;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            const int st = std::clamp (cur.style, 0, numStyles - 1);
            std::array<double, 2> u {};
            for (int c = 0; c < channels; ++c) { pkIn = std::max (pkIn, std::abs (ch[c][i])); u[(size_t) c] = inGain * ch[c][i]; }
            if (st == wide && channels == 2)
            {
                const double m = 0.5 * (u[0] + u[1]), s = 0.5 * (u[0] - u[1]) * sideGain;
                u[0] = m + s; u[1] = m - s;
            }
            if (st == deess)
            {
                std::array<std::array<double, 2>, 2> b {};
                double pl = 0.0, ph = 0.0;
                for (int c = 0; c < channels; ++c)
                {
                    split[(size_t) c].process (u[(size_t) c], b[(size_t) c].data());
                    pl = std::max (pl, std::abs (detLp[(size_t) c].process (b[(size_t) c][0]))); ph = std::max (ph, std::abs (b[(size_t) c][1]));
                }
                envL = pl > envL ? pl + aAtt * (envL - pl) : pl + aRel * (envL - pl);
                envH = ph > envH ? ph + aAtt * (envH - ph) : ph + aRel * (envH - ph);
                const double gh = envH > envL ? std::max (dbToGain (-deessMaxCutDb), envL / envH) : 1.0;
                for (int c = 0; c < channels; ++c) u[(size_t) c] = b[(size_t) c][0] + gh * b[(size_t) c][1];
                minD = std::min (minD, gh);
            }
            std::array<double, 2> g { 1.0, 1.0 };
            for (int c = 0; c < channels; ++c)
            {
                const double gs = gShort[(size_t) c].next (std::abs (preShort.process (c, u[(size_t) c])), ceil);
                const double gl = gLong[(size_t) c].next (std::abs (u[(size_t) c]), ceil);
                g[(size_t) c] = st == punch ? gs : gl;
            }
            if (channels == 2) g[0] = g[1] = std::min (g[0], g[1]);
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
        meters.deessDb.store ((float) gainToDb (minD), std::memory_order_relaxed);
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
        cur.loudness = approach (cur.loudness, target.loudness, smoothK, moved);
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        if (cur.style != target.style) moved = true;
        cur.style = target.style; cur.delta = target.delta;
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (loudnessGainDb (cur.loudness));
        sideGain = dbToGain (wideSideDb (cur.loudness));
        ceil = dbToGain (cur.ceilingDb);
        const double rel = releaseMs[(size_t) std::clamp (cur.style, 0, numStyles - 1)] * 0.001;
        for (auto& g : gShort) g.setRelease (rel, fs);
        for (auto& g : gLong) g.setRelease (rel, fs);
    }

    double fs = 48000.0, smoothK = 0.1, inGain = 1.0, sideGain = 1.0, ceil = 1.0, aAtt = 0.0, aRel = 0.0, envL = 0.0, envH = 0.0;
    int channels = 2, chunkPos = 0, Ls = 24, Ll = 240;
    Params target, cur;
    DelayLine main, preShort;
    std::array<LookaheadGain, 2> gShort, gLong;
    std::array<MultibandSplitter, 2> split;
    std::array<Biquad, 2> detLp;
    LoudnessMeter loud;
};
} // namespace xaza::emx
