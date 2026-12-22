// XAZA CURVE CLIP (catalogue 041) - clipper with four curve shapes, selectable oversampling, delta listen
// and gain match.
//
// Per channel:
//   x * input -> up (quality: 4x / 8x / 16x at 44.1-48 kHz) -> ADAA1 curve c s(u / c) -> down -> pad -> w
//   normal: y = w * output * (gain match ? 1 / input : 1)
//   delta:  y = (w - input x_d) * output * (gain match ? 1 / input : 1)     (what the clipper removed)
// Curves (s(0) = 0, s'(0) = 1, |s| <= 1; c = ceiling):
//   Hard  clamp(t)                       S = t^2/2 (|t| <= 1), |t| - 1/2
//   Cubic t - 4 t^3 / 27 (|t| <= 1.5), +-1  S = t^2/2 - t^4/27, 0.9375 + |t| - 1.5
//   Tanh  tanh t                         S = ln cosh t
//   Alg   t / sqrt(1 + t^2)              S = sqrt(1 + t^2) - 1
// Latency is the same for every quality (each path is padded to the longest).
// Changing the quality resets the newly selected oversampler (a short transient, not click-free).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::cvc
{
using namespace xaza::dsp;

enum class Shape { Hard, Cubic, Tanh, Algebraic };
constexpr int numQualities = 3;

struct Params
{
    double inputDb = 0.0;       // 0..24 dB
    double ceilingDb = 0.0;     // -12..0 dBFS
    Shape shape = Shape::Hard;
    int quality = 1;            // 0, 1, 2 -> 4x / 8x / 16x at 44.1-48 kHz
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
inline int factorFor (double fs, int quality)
{
    static constexpr int base[3][numQualities] = { { 4, 8, 16 }, { 2, 4, 8 }, { 2, 2, 4 } };
    const int tier = fs < 80000.0 ? 0 : (fs < 160000.0 ? 1 : 2);
    return base[tier][std::clamp (quality, 0, numQualities - 1)];
}

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, colourDb { -120.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32;
    static int tapsFor (double sr) noexcept { return sr < 80000.0 ? 64 : 2 * (int) std::lround (16.0 * sr / 96000.0); }   // per phase

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        lat = 0;
        for (int q = 0; q < numQualities; ++q)
        {
            factor[(size_t) q] = factorFor (fs, q);
            adaa[(size_t) q].prepare (2, factor[(size_t) q]);
            os[(size_t) q].prepare (2, factor[(size_t) q], tapsFor (fs), chunk, fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), fs < 80000.0 ? 12.0 : 10.0, adaa[(size_t) q].latency());
            lat = std::max (lat, os[(size_t) q].getLatency());
        }
        for (int q = 0; q < numQualities; ++q) { pad[(size_t) q].prepare (2, lat); pad[(size_t) q].setDelay (lat - os[(size_t) q].getLatency()); }
        dry.prepare (2, lat); dry.setDelay (lat);
        reset();
    }

    void reset()
    {
        for (auto& o : os) o.reset();
        for (auto& a : adaa) a.reset();
        for (auto& d : pad) d.reset();
        dry.reset();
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
            const auto q = (size_t) cur.quality;
            for (int c = 0; c < channels; ++c)
            {
                for (int k = 0; k < n; ++k)
                {
                    const double x = ch[c][i + k];
                    pkIn = std::max (pkIn, (float) std::abs (x));
                    buf[(size_t) k] = (float) (inGain * x);
                }
                float* hi = os[q].upsample (c, buf.data(), n);
                for (int j = 0; j < n * factor[q]; ++j)
                    hi[j] = (float) adaa[q].process (c, hi[j], [this] (double u) { return ceil * shapeF (cur.shape, u / ceil); },
                                                     [this] (double u) { return ceil * ceil * shapeA (cur.shape, u / ceil); });
                os[q].downsample (c, buf.data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const double w = pad[q].process (c, buf[(size_t) k]);
                    const double d = dry.process (c, ch[c][i + k]);
                    const double removed = w - inGain * d;
                    const double y = (cur.delta ? removed : w) * outGain;
                    pkCol = std::max (pkCol, (float) std::abs (removed));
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
        if (cur.shape != target.shape || cur.gainMatch != target.gainMatch) moved = true;
        cur.shape = target.shape; cur.gainMatch = target.gainMatch; cur.delta = target.delta;
        if (cur.quality != target.quality)
        {
            cur.quality = std::clamp (target.quality, 0, numQualities - 1);
            const auto q = (size_t) cur.quality;
            os[q].reset(); adaa[q].reset(); pad[q].reset();
            moved = true;
        }
        if (moved) rebuild();
    }

    void rebuild()
    {
        cur.quality = std::clamp (cur.quality, 0, numQualities - 1);
        ceil = dbToGain (cur.ceilingDb);
        inGain = dbToGain (cur.inputDb);
        for (auto& a : adaa)
            for (int c = 0; c < 2; ++c) a.refresh (c, [this] (double u) { return ceil * ceil * shapeA (cur.shape, u / ceil); });
        outGain = dbToGain (cur.outputDb) / (cur.gainMatch ? inGain : 1.0);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, inGain = 1.0, ceil = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    std::array<int, numQualities> factor { 4, 8, 16 };
    std::array<Oversampler, numQualities> os;
    std::array<Adaa1, numQualities> adaa;
    std::array<DelayLine, numQualities> pad;
    DelayLine dry;
    std::array<float, chunk> buf {};
};
} // namespace xaza::cvc
