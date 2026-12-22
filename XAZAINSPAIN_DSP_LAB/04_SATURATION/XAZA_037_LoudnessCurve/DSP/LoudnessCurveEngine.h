// XAZA LOUDNESS CURVE (catalogue 037) - density / loudness enhancer by a bounded transfer curve.
//
// Per channel: x -> input gain -> 8x/4x/2x up -> ADAA1 curve -> down -> optional 0 dBFS clamp -> output gain
//   g3(x) = (3x - x^3) / 2              g5(x) = (15x - 10x^3 + 3x^5) / 8         (|x| <= 1; sign(x) beyond)
//   g = (1 - c) g3 + c g5               c = Curve (0..1)
//   y = x + e (g(x) - x)                e = Effect (0..1)
// g(+-1) = +-1 with zero slope, so full-scale peaks stay at full scale while lower levels are raised:
// small-signal gain = 1 + e (0.5 + 0.375 c)  (up to +5.46 dB). Effect 0 -> exact delayed copy.
// Latency = oversampler latency. Values glide over 20 ms (every 32 samples).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::lcv
{
using namespace xaza::dsp;

struct Params
{
    double inputDb = 0.0;      // -6..+12 dB
    double effect = 0.5;       // 0..1
    double curve = 0.5;        // 0..1
    bool clip = true;          // clamp the output of the curve stage at 0 dBFS
    double outputDb = 0.0;     // -12..+6 dB
};

inline double curveG (double c, double x)
{
    if (x >= 1.0) return 1.0;
    if (x <= -1.0) return -1.0;
    const double x2 = x * x;
    return (1.0 - c) * (3.0 * x - x * x2) / 2.0 + c * (15.0 * x - 10.0 * x * x2 + 3.0 * x * x2 * x2) / 8.0;
}
/** Antiderivative of curveG in x (even). */
inline double curveGA (double c, double x)
{
    const double a = std::abs (x);
    if (a >= 1.0) return (1.0 - c) * 0.625 + c * 0.6875 + (a - 1.0);
    const double x2 = x * x, x4 = x2 * x2;
    return (1.0 - c) * (1.5 * x2 - 0.25 * x4) / 2.0 + c * (7.5 * x2 - 2.5 * x4 + 0.5 * x4 * x2) / 8.0;
}
inline double shapeF (double e, double c, double x) { return x + e * (curveG (c, x) - x); }
inline double shapeA (double e, double c, double x) { return 0.5 * x * x + e * (curveGA (c, x) - 0.5 * x * x); }
inline double smallSignalGain (const Params& p) { return 1.0 + p.effect * (0.5 + 0.375 * p.curve); }
/** Static curve (input gain applied, before output gain), for the editor. */
inline double transfer (const Params& p, double x) { return shapeF (p.effect, p.curve, dbToGain (p.inputDb) * x); }

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, colourDb { -120.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32;
    static int factorFor (double sr) noexcept { return sr < 80000.0 ? 8 : (sr < 160000.0 ? 4 : 2); }
    static int tapsFor (double sr) noexcept { return sr < 80000.0 ? 64 : 2 * (int) std::lround (16.0 * sr / 96000.0); }   // per phase

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        factor = factorFor (fs);
        adaa.prepare (2, factor);
        os.prepare (2, factor, tapsFor (fs), chunk, fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), fs < 80000.0 ? 12.0 : 10.0, adaa.latency());
        lat = os.getLatency();
        dry.prepare (2, lat); dry.setDelay (lat);
        reset();
    }

    void reset()
    {
        os.reset(); dry.reset(); adaa.reset();
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return lat; }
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
            const bool active = cur.effect > 0.0 || ! exactlyEqual (cur.inputDb, 0.0);
            for (int c = 0; c < channels; ++c)
            {
                for (int k = 0; k < n; ++k)
                {
                    const double x = ch[c][i + k];
                    pkIn = std::max (pkIn, (float) std::abs (x));
                    buf[(size_t) k] = (float) (x * inGain);
                }
                float* hi = os.upsample (c, buf.data(), n);
                for (int j = 0; j < n * factor; ++j)
                    hi[j] = (float) adaa.process (c, hi[j], [this] (double u) { return shapeF (cur.effect, cur.curve, u); }, [this] (double u) { return shapeA (cur.effect, cur.curve, u); });
                os.downsample (c, buf.data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const double w = cur.clip ? std::clamp ((double) buf[(size_t) k], -1.0, 1.0) : (double) buf[(size_t) k];
                    const double d = dry.process (c, ch[c][i + k]);
                    const double y = (active ? w : d) * outGain;
                    pkCol = std::max (pkCol, (float) std::abs (w - d));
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
    int factor = 8;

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
        cur.effect = approach (cur.effect, target.effect, smoothK, moved);
        cur.curve = approach (cur.curve, target.curve, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        cur.clip = target.clip;
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.inputDb);
        for (int c = 0; c < 2; ++c) adaa.refresh (c, [this] (double u) { return shapeA (cur.effect, cur.curve, u); });
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, inGain = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler os;
    Adaa1 adaa;
    DelayLine dry;
    std::array<float, chunk> buf {};
};
} // namespace xaza::lcv
