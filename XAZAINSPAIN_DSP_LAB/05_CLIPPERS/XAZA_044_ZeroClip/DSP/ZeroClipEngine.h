// XAZA ZERO CLIP (catalogue 044) - clipper with no reported latency: four curves, optional minimum-phase
// IIR oversampling (Off / 2x / 4x / 8x), mix, delta and gain match.
//
// Per channel, u = input * x, c = ceiling:
//   Off:      w = c s(u / c)                      (sample-exact; peaks never exceed the ceiling)
//   2x/4x/8x: u -> IIR half-band up (cascade) -> c s(. / c) -> IIR half-band down -> w
//             The half-bands are polyphase all-pass designs (DSP/IirHalfband.h): minimum phase, no
//             lookahead. Their low-frequency delay (measured at 1 kHz in prepare(), rounded) is reported as
//             latency: 0 for Off, a few samples otherwise (TEST_REPORT.md). Above that the delay grows a
//             little with frequency, and filter ringing can carry peaks past the ceiling.
//   normal: y = (mix w + (1 - mix) u_a) * output * (gain match ? 1 / input : 1)
//   delta:  y = (w - u_a) * output * (gain match ? 1 / input : 1)
//   u_a = u passed through the same up / down chain without the curve (so delta and mix line up).
// Curves (s(0) = 0, s'(0) = 1, |s| <= 1):
//   Hard  clamp(t) · Cubic t - 4 t^3 / 27 (|t| <= 1.5), +-1 · Tanh tanh t · Alg t / sqrt(1 + t^2)
#pragma once
#include <xazadsp/XazaDSP.h>
#include "IirHalfband.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::zcl
{
using namespace xaza::dsp;

enum class Shape { Hard, Cubic, Tanh, Algebraic };

struct Params
{
    double inputDb = 0.0;       // 0..24 dB
    double ceilingDb = 0.0;     // -12..0 dBFS
    Shape shape = Shape::Hard;
    int oversampling = 0;       // 0..3 -> Off / 2x / 4x / 8x
    double mix = 1.0;           // 0..1
    bool delta = false;
    bool gainMatch = false;
    double outputDb = 0.0;
};

inline double shapeF (Shape s, double t)
{
    switch (s)
    {
        case Shape::Hard: return std::clamp (t, -1.0, 1.0);
        case Shape::Cubic: return std::abs (t) <= 1.5 ? t - 4.0 * t * t * t / 27.0 : (t > 0.0 ? 1.0 : -1.0);
        case Shape::Tanh: return std::tanh (t);
        case Shape::Algebraic: return t / std::sqrt (1.0 + t * t);
    }
    return t;
}
inline double shapeA (Shape s, double t)
{
    const double a = std::abs (t);
    switch (s)
    {
        case Shape::Hard: return a <= 1.0 ? 0.5 * t * t : a - 0.5;
        case Shape::Cubic: return a <= 1.5 ? 0.5 * t * t - t * t * t * t / 27.0 : 0.9375 + (a - 1.5);
        case Shape::Tanh: return logCosh (t);
        case Shape::Algebraic: return std::sqrt (1.0 + t * t) - 1.0;
    }
    return 0.5 * t * t;
}
/** Static curve: output for input x (input gain applied), for the editor. */
inline double transfer (const Params& p, double x)
{
    const double c = dbToGain (p.ceilingDb);
    return c * shapeF (p.shape, dbToGain (p.inputDb) * x / c);
}

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, colourDb { -120.0f }; };

constexpr int maxStages = 3;

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        // stage 0 keeps 20 kHz at 44.1-48 kHz (transition 0.0417 of the 2x rate); later stages are wider
        const std::vector<double> cf[maxStages] = { halfbandCoefs (10, 0.0417), halfbandCoefs (6, 0.14), halfbandCoefs (4, 0.19) };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < maxStages; ++k) { wet[(size_t) c][(size_t) k].prepare (cf[k]); ref[(size_t) c][(size_t) k].prepare (cf[k]); }
        reset();
        // measure the low-frequency delay of each chain (curve-free) with a 1 kHz sine; round to samples
        latFor[0] = 0;
        for (int o = 1; o <= maxStages; ++o)
        {
            const double w = twoPi * 1000.0 / fs;
            std::complex<double> acc {};
            const int n = (int) std::lround (fs * 0.2), n0 = n / 2;
            for (int i = 0; i < n; ++i)
            {
                const double y = run (ref[0].data(), o, std::sin (w * i), false);
                if (i >= n0) acc += y * std::polar (1.0, -w * i);
            }
            double ph = std::arg (acc) + 0.5 * pi;   // sin = cos shifted by -pi/2
            while (ph > 0.0) ph -= twoPi;
            latFor[(size_t) o] = (int) std::lround (-ph / w);
            for (auto& s : ref[0]) s.reset();
        }
        reset();
    }

    void reset()
    {
        for (auto& ch : wet) for (auto& s : ch) s.reset();
        for (auto& ch : ref) for (auto& s : ch) s.reset();
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    /** Reported latency of the current mode (target, so the host hears about a change at once). */
    int latency() const noexcept { return latFor[(size_t) std::clamp (target.oversampling, 0, maxStages)]; }
    int latencyFor (int o) const noexcept { return latFor[(size_t) std::clamp (o, 0, maxStages)]; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f, pkCol = 0.0f;
        int i = 0;
        while (i < numSamples)
        {
            if (chunkPos == 0) advance();
            const int n = std::min (numSamples - i, chunk - chunkPos);
            const int stages = std::clamp (cur.oversampling, 0, maxStages);
            for (int c = 0; c < channels; ++c)
            {
                for (int k = 0; k < n; ++k)
                {
                    const double x = ch[c][i + k];
                    pkIn = std::max (pkIn, (float) std::abs (x));
                    const double u = inGain * x;
                    double w, ua;
                    if (stages == 0) { w = clip (u); ua = u; }
                    else
                    {
                        w = run (wet[(size_t) c].data(), stages, u, true);
                        ua = cur.delta || cur.mix < 1.0 ? run (ref[(size_t) c].data(), stages, u, false) : 0.0;
                    }
                    const double r = w - ua;
                    pkCol = std::max (pkCol, (float) std::abs (r));
                    const double y = (cur.delta ? r : (cur.mix >= 1.0 ? w : ua + cur.mix * r)) * outGain;
                    ch[c][i + k] = (float) y;
                    pkOut = std::max (pkOut, (float) std::abs (y));
                }
            }
            i += n; chunkPos = (chunkPos + n) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.colourDb.store ((float) gainToDb (std::max (pkCol, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    double clip (double u) const noexcept { return ceil * shapeF (cur.shape, u / ceil); }

    // recursive up -> curve -> down through `stages` half-band stages
    double run (HalfbandStage* st, int stages, double u, bool shape) noexcept
    {
        if (stages == 0) return shape ? clip (u) : u;
        double a, b;
        st[0].up (u, a, b);
        a = run (st + 1, stages - 1, a, shape);
        b = run (st + 1, stages - 1, b, shape);
        return st[0].down (a, b);
    }

    static double approach (double c, double t, double k, bool& moved)
    {
        if (exactlyEqual (c, t)) return c;
        moved = true;
        const double nx = c + (t - c) * k;
        return std::abs (nx - t) <= 1.0e-4 ? t : nx;
    }

    void advance()
    {
        bool moved = false;
        cur.inputDb = approach (cur.inputDb, target.inputDb, smoothK, moved);
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, moved);
        if (cur.gainMatch != target.gainMatch) moved = true;
        cur.shape = target.shape; cur.gainMatch = target.gainMatch; cur.delta = target.delta;
        if (cur.oversampling != target.oversampling)
        {
            cur.oversampling = std::clamp (target.oversampling, 0, maxStages);
            reset();   // filter states of the new chain start clean (short transient, not click-free)
        }
        if (moved) rebuild();
    }

    void rebuild()
    {
        ceil = dbToGain (cur.ceilingDb);
        inGain = dbToGain (cur.inputDb);
        outGain = dbToGain (cur.outputDb) / (cur.gainMatch ? inGain : 1.0);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, inGain = 1.0, ceil = 1.0;
    int channels = 2, chunkPos = 0;
    Params target, cur;
    std::array<std::array<HalfbandStage, maxStages>, 2> wet, ref;
    std::array<int, maxStages + 1> latFor { 0, 0, 0, 0 };
    static constexpr double pi = 3.14159265358979323846;
};
} // namespace xaza::zcl
