// XAZA MORPH CLIP (catalogue 042) - clipper whose curve morphs continuously from soft (tanh) to hard,
// in Stereo or Mid/Side, with gain match, delta listen and mix.
//
// Per channel pair:
//   Stereo: a = L, b = R.   Mid/Side: a = (L + R) / 2, b = (L - R) / 2   (decode L = a + b, R = a - b)
//   each of a, b: * drive -> 8x/4x/2x up -> ADAA1 c s_h(u / c) -> down -> w
//   s_h(t) = (1 - h) tanh t + h clamp(t, -1, 1)        S_h(t) = (1 - h) ln cosh t + h S_hard(t)
//   (h = Morph; s_h(0) = 0, s_h'(0) = 1, |s_h| <= 1; c = ceiling)
//   wet = w * (gain match ? 1 / drive : 1);  delta: wet = (w - drive x_d) * (gain match ? 1 / drive : 1)
//   y = (x_d + mix (wet - x_d)) * output         (x_d = input delayed by the latency; mix 0 -> exact delayed copy)
// In Mid/Side the ceiling applies to Mid and Side, so L/R peaks may reach twice the ceiling.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::mph
{
using namespace xaza::dsp;

struct Params
{
    double driveDb = 6.0;       // 0..24 dB
    double morph = 0.5;         // 0 (tanh) .. 1 (hard)
    double ceilingDb = 0.0;     // -12..0 dBFS
    bool midSide = false;
    bool gainMatch = false;
    bool delta = false;
    double mix = 1.0;
    double outputDb = 0.0;
};

inline double morphF (double h, double t) { return (1.0 - h) * std::tanh (t) + h * std::clamp (t, -1.0, 1.0); }
inline double morphA (double h, double t)
{
    const double a = std::abs (t);
    return (1.0 - h) * logCosh (t) + h * (a <= 1.0 ? 0.5 * t * t : a - 0.5);
}
/** Static curve: output for input x (drive applied, no gain match), for the editor. */
inline double transfer (const Params& p, double x)
{
    const double c = dbToGain (p.ceilingDb);
    return c * morphF (p.morph, dbToGain (p.driveDb) * x / c);
}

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

    void reset() { os.reset(); adaa.reset(); dry.reset(); chunkPos = 0; }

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
            const bool msNow = cur.midSide && channels == 2;
            for (int k = 0; k < n; ++k)
            {
                const double l = ch[0][i + k], r = channels == 2 ? (double) ch[1][i + k] : 0.0;
                pkIn = std::max (pkIn, (float) std::max (std::abs (l), std::abs (r)));
                encA[(size_t) k] = (float) (drive * (msNow ? 0.5 * (l + r) : l));
                encB[(size_t) k] = (float) (drive * (msNow ? 0.5 * (l - r) : r));
            }
            for (int c = 0; c < channels; ++c)
            {
                auto& src = c == 0 ? encA : encB;
                float* hi = os.upsample (c, src.data(), n);
                for (int j = 0; j < n * factor; ++j)
                    hi[j] = (float) adaa.process (c, hi[j], [this] (double u) { return ceil * morphF (cur.morph, u / ceil); },
                                                  [this] (double u) { return ceil * ceil * morphA (cur.morph, u / ceil); });
                os.downsample (c, src.data(), n);
            }
            for (int k = 0; k < n; ++k)
            {
                const double a = encA[(size_t) k], b = encB[(size_t) k];
                double w[2] = { msNow ? a + b : a, msNow ? a - b : b };
                for (int c = 0; c < channels; ++c)
                {
                    const double d = dry.process (c, ch[c][i + k]);
                    const double removed = w[c] - drive * d;
                    const double wet = (cur.delta ? removed : w[c]) * matchGain;
                    const double y = (d + cur.mix * (wet - d)) * outGain;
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
        cur.driveDb = approach (cur.driveDb, target.driveDb, smoothK, moved);
        cur.morph = approach (cur.morph, target.morph, smoothK, moved);
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        if (cur.gainMatch != target.gainMatch) moved = true;
        cur.gainMatch = target.gainMatch; cur.delta = target.delta;
        if (cur.midSide != target.midSide) { cur.midSide = target.midSide; os.reset(); adaa.reset(); moved = true; }
        if (moved) rebuild();
    }

    void rebuild()
    {
        ceil = dbToGain (cur.ceilingDb);
        drive = dbToGain (cur.driveDb);
        for (int c = 0; c < 2; ++c) adaa.refresh (c, [this] (double u) { return ceil * ceil * morphA (cur.morph, u / ceil); });
        matchGain = cur.gainMatch ? 1.0 / drive : 1.0;
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, drive = 1.0, ceil = 1.0, matchGain = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler os;
    Adaa1 adaa;
    DelayLine dry;
    std::array<float, chunk> encA {}, encB {};
};
} // namespace xaza::mph
