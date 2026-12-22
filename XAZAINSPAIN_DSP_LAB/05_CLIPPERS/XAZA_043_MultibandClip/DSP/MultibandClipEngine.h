// XAZA MULTIBAND CLIP (catalogue 043) - three-band clipper with a final full-band clip stage.
//
// Per channel, everything at the oversampled rate (8x / 4x / 2x):
//   x * input -> up -> LR4 split (Low | Mid | High, allpass-compensated: Low + Mid + High = allpass(x))
//   band k: knee clip at ceiling c_k after drive g_k, then / g_k  (so unclipped material keeps its level)
//   sum -> final knee clip at the output ceiling (optional) -> down -> * output
// Knee clip (shared Knee): g(t) = t (t <= 1 - k), t - (t - (1 - k))^2 / 4k (|t| < 1 + k), 1 beyond; ADAA1 with
// the exact antiderivative. Below every ceiling the plug-in is an allpass (flat magnitude) with gain "input".
// Latency = oversampler latency (the decimator also absorbs the two ADAA delays).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::mbc
{
using namespace xaza::dsp;

constexpr int numBands = 3;

struct Params
{
    double inputDb = 0.0;                         // 0..18 dB
    double xoLowHz = 150.0, xoHighHz = 2500.0;    // 40..500 / 1000..8000 Hz
    std::array<double, numBands> driveDb {};      // 0..12 dB per band
    std::array<double, numBands> ceilingDb {};    // -12..0 dB per band
    double knee = 0.5;                            // 0..1
    bool finalClip = true;
    double finalCeilingDb = 0.0;                  // -12..0 dBFS
    double outputDb = 0.0;
};

inline double kneeG (double t, double k)
{
    if (k < 1.0e-9) return std::min (t, 1.0);
    const double t0 = 1.0 - k;
    if (t <= t0) return t;
    if (t < 1.0 + k) { const double d = t - t0; return t - d * d / (4.0 * k); }
    return 1.0;
}
inline double kneeA (double t, double k)
{
    if (k < 1.0e-9) return t <= 1.0 ? 0.5 * t * t : 0.5 + (t - 1.0);
    const double t0 = 1.0 - k, t1 = 1.0 + k;
    if (t <= t0) return 0.5 * t * t;
    if (t < t1) { const double d = t - t0; return 0.5 * t * t - d * d * d / (12.0 * k); }
    return 0.5 * t1 * t1 - 2.0 * k * k / 3.0 + (t - t1);
}
/** Symmetric knee clip at ceiling c and its antiderivative. */
inline double clipF (double u, double c, double k) { return u >= 0.0 ? c * kneeG (u / c, k) : -c * kneeG (-u / c, k); }
inline double clipA (double u, double c, double k) { return c * c * kneeA (std::abs (u) / c, k); }

/** Static curve of band k (input and band drive applied, gain-compensated), for the editor. */
inline double bandTransfer (const Params& p, int band, double x)
{
    const double g = dbToGain (p.driveDb[(size_t) band]), c = dbToGain (p.ceilingDb[(size_t) band]);
    return clipF (g * dbToGain (p.inputDb) * x, c, 0.5 * p.knee) / g;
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
        for (auto& a : bandAdaa) a.prepare (2, factor);
        finalAdaa.prepare (2, factor);
        os.prepare (2, factor, tapsFor (fs), chunk, fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), fs < 80000.0 ? 12.0 : 10.0,
                    bandAdaa[0].latency() + finalAdaa.latency());
        lat = os.getLatency();
        for (auto& s : split) s.prepare (fs * factor, { target.xoLowHz, target.xoHighHz });
        reset();
    }

    void reset()
    {
        os.reset(); finalAdaa.reset();
        for (auto& a : bandAdaa) a.reset();
        for (auto& s : split) s.reset();
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p)
    {
        target = cur = p;
        for (auto& s : split) { s.setCrossover (0, cur.xoLowHz); s.setCrossover (1, cur.xoHighHz); }
        rebuild();
    }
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
            for (int c = 0; c < channels; ++c)
            {
                for (int k = 0; k < n; ++k)
                {
                    const double x = ch[c][i + k];
                    pkIn = std::max (pkIn, (float) std::abs (x));
                    buf[(size_t) k] = (float) (inGain * x);
                }
                float* hi = os.upsample (c, buf.data(), n);
                auto& sp = split[(size_t) c];
                for (int j = 0; j < n * factor; ++j)
                {
                    double b[numBands];
                    sp.process ((double) hi[j], b);
                    double sum = 0.0;
                    for (int k = 0; k < numBands; ++k)
                    {
                        const double g = bandDrive[(size_t) k], cc = bandCeil[(size_t) k];
                        sum += bandAdaa[(size_t) k].process (c, b[k] * g, [cc, this] (double u) { return clipF (u, cc, kk); },
                                                             [cc, this] (double u) { return clipA (u, cc, kk); }) / g;
                    }
                    const double y = cur.finalClip ? finalAdaa.process (c, sum, [this] (double u) { return clipF (u, finalCeil, kk); },
                                                                        [this] (double u) { return clipA (u, finalCeil, kk); })
                                                   : finalAdaa.processPlain (c, sum, sum);
                    hi[j] = (float) y;
                }
                os.downsample (c, buf.data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const double y = buf[(size_t) k] * outGain;
                    ch[c][i + k] = (float) y;
                    pkOut = std::max (pkOut, (float) std::abs (y));
                    pkCol = std::max (pkCol, (float) std::abs (buf[(size_t) k]));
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
        return std::abs (nx - t) <= 1.0e-4 * std::max (1.0, std::abs (t)) ? t : nx;
    }

    void advance()
    {
        bool moved = false, xo = false;
        cur.inputDb = approach (cur.inputDb, target.inputDb, smoothK, moved);
        for (int k = 0; k < numBands; ++k)
        {
            cur.driveDb[(size_t) k] = approach (cur.driveDb[(size_t) k], target.driveDb[(size_t) k], smoothK, moved);
            cur.ceilingDb[(size_t) k] = approach (cur.ceilingDb[(size_t) k], target.ceilingDb[(size_t) k], smoothK, moved);
        }
        cur.knee = approach (cur.knee, target.knee, smoothK, moved);
        cur.finalCeilingDb = approach (cur.finalCeilingDb, target.finalCeilingDb, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        cur.xoLowHz = approach (cur.xoLowHz, target.xoLowHz, smoothK, xo);
        cur.xoHighHz = approach (cur.xoHighHz, target.xoHighHz, smoothK, xo);
        if (cur.finalClip != target.finalClip) { cur.finalClip = target.finalClip; moved = true; }
        if (xo) for (auto& s : split) { s.setCrossover (0, cur.xoLowHz); s.setCrossover (1, cur.xoHighHz); }
        if (moved) rebuild();
    }

    void rebuild()
    {
        inGain = dbToGain (cur.inputDb);
        kk = 0.5 * std::clamp (cur.knee, 0.0, 1.0);
        for (int k = 0; k < numBands; ++k)
        {
            bandDrive[(size_t) k] = dbToGain (cur.driveDb[(size_t) k]);
            bandCeil[(size_t) k] = dbToGain (cur.ceilingDb[(size_t) k]);
            const double cc = bandCeil[(size_t) k];
            for (int c = 0; c < 2; ++c) bandAdaa[(size_t) k].refresh (c, [cc, this] (double u) { return clipA (u, cc, kk); });
        }
        finalCeil = dbToGain (cur.finalCeilingDb);
        for (int c = 0; c < 2; ++c) finalAdaa.refresh (c, [this] (double u) { return clipA (u, finalCeil, kk); });
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, inGain = 1.0, finalCeil = 1.0, kk = 0.15;
    std::array<double, numBands> bandDrive { 1.0, 1.0, 1.0 }, bandCeil { 1.0, 1.0, 1.0 };
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler os;
    std::array<Adaa1, numBands> bandAdaa;
    Adaa1 finalAdaa;
    std::array<MultibandSplitter, 2> split;
    std::array<float, chunk> buf {};
};
} // namespace xaza::mbc
