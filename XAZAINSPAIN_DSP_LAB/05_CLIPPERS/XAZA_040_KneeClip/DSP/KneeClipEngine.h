// XAZA KNEE CLIP (catalogue 040) - clipper with an adjustable knee, asymmetry and colour emphasis.
//
// Per channel:
//   x * input -> pre-emphasis (high shelf 3 kHz, Colour dB) -> 4x/2x up -> ADAA1 knee clip -> down
//   -> exact inverse of the pre-emphasis -> w
//   wet = g x_d + DCblock(w - g x_d)        (x_d = latency-aligned input; only the clipped residual is DC-blocked)
//   Guard on: wet clamped to +-ceiling at the base rate (the decimation filter alone overshoots, see TEST_REPORT)
//   y = (x_d + mix (wet - x_d)) * output
// Knee clip (positive ceiling c, negative ceiling c (1 - asym/2), knee k = Knee/2 as a fraction of the ceiling):
//   g(t) = t                         t <= 1 - k
//        = t - (t - (1 - k))^2 / 4k  1 - k < t < 1 + k     (C1: slope 1 -> 0)
//        = 1                         t >= 1 + k
//   f(u) = c+ g(u / c+) for u >= 0, -c- g(-u / c-) for u < 0; analytic antiderivative for ADAA.
// Below the knee the plug-in is linear with gain "input". Latency = oversampler latency.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::knc
{
using namespace xaza::dsp;

struct Params
{
    double inputDb = 0.0;       // 0..24 dB
    double ceilingDb = 0.0;     // -12..0 dBFS
    double knee = 0.5;          // 0..1 (0 = hard)
    double asym = 0.0;          // 0..1 (negative ceiling down to half)
    double colourDb = 0.0;      // -6..+6 dB pre-emphasis at 3 kHz
    bool guard = false;         // clamp the wet signal to the ceiling after decimation (exact peak, adds aliasing)
    double mix = 1.0;           // 0..1
    double outputDb = 0.0;
};

constexpr double colourHz = 3000.0;

/** Normalised knee curve g (t >= 0) and its antiderivative G. */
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

struct Curve
{
    double cp = 1.0, cn = 1.0, k = 0.25;
    double f (double u) const noexcept { return u >= 0.0 ? cp * kneeG (u / cp, k) : -cn * kneeG (-u / cn, k); }
    double a (double u) const noexcept { return u >= 0.0 ? cp * cp * kneeA (u / cp, k) : cn * cn * kneeA (-u / cn, k); }
};
inline Curve curveFor (const Params& p)
{
    Curve c; c.cp = dbToGain (p.ceilingDb); c.cn = c.cp * (1.0 - 0.5 * std::clamp (p.asym, 0.0, 1.0)); c.k = 0.5 * std::clamp (p.knee, 0.0, 1.0);
    return c;
}
/** Static curve: output for input x (input gain applied, no colour), for the editor. */
inline double transfer (const Params& p, double x) { return curveFor (p).f (dbToGain (p.inputDb) * x); }

inline BiquadCoeffs emphasis (double db, double fs) { return designBiquad (FilterType::HighShelf, fs, std::min (colourHz, 0.45 * fs), 0.7071067811865476, db); }
inline BiquadCoeffs inverseOf (const BiquadCoeffs& c) { return { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 }; }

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
        for (auto& d : dc) d.prepare (fs, 5.0);
        reset();
    }

    void reset()
    {
        os.reset(); dry.reset(); adaa.reset();
        for (auto& c : flt) for (auto& b : c) b.reset();
        for (auto& d : dc) d.reset();
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; applyVoicing(); rebuild(); }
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
            const double m = cur.mix;
            for (int c = 0; c < channels; ++c)
            {
                auto& f = flt[(size_t) c];
                for (int k = 0; k < n; ++k)
                {
                    const double x = ch[c][i + k];
                    pkIn = std::max (pkIn, (float) std::abs (x));
                    buf[(size_t) k] = (float) f[0].process (inGain * x);
                }
                float* hi = os.upsample (c, buf.data(), n);
                for (int j = 0; j < n * factor; ++j)
                    hi[j] = (float) adaa.process (c, hi[j], [this] (double u) { return curve.f (u); }, [this] (double u) { return curve.a (u); });
                os.downsample (c, buf.data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const double d = dry.process (c, ch[c][i + k]);
                    const double w = f[1].process ((double) buf[(size_t) k]);
                    const double lin = inGain * d, res = dc[(size_t) c].process (w - lin);
                    double wet = lin + res;
                    if (cur.guard) wet = std::clamp (wet, -curve.cp, curve.cp);
                    const double y = (m > 0.0 ? d + m * (wet - d) : d) * outGain;
                    pkCol = std::max (pkCol, (float) std::abs (res));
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

    void applyVoicing()
    {
        const auto e = emphasis (cur.colourDb, fs), inv = inverseOf (e);
        for (auto& c : flt) { c[0].setCoeffs (e); c[1].setCoeffs (inv); }
    }

    void advance()
    {
        bool moved = false, filt = false;
        cur.inputDb = approach (cur.inputDb, target.inputDb, smoothK, moved);
        cur.ceilingDb = approach (cur.ceilingDb, target.ceilingDb, smoothK, moved);
        cur.knee = approach (cur.knee, target.knee, smoothK, moved);
        cur.asym = approach (cur.asym, target.asym, smoothK, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        cur.colourDb = approach (cur.colourDb, target.colourDb, smoothK, filt);
        cur.guard = target.guard;
        if (filt) applyVoicing();
        if (moved) rebuild();
    }

    void rebuild()
    {
        curve = curveFor (cur);
        inGain = dbToGain (cur.inputDb);
        for (int c = 0; c < 2; ++c) adaa.refresh (c, [this] (double u) { return curve.a (u); });
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, inGain = 1.0;
    Curve curve;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler os;
    Adaa1 adaa;
    DelayLine dry;
    std::array<std::array<Biquad, 2>, 2> flt;
    std::array<DcBlocker, 2> dc;
    std::array<float, chunk> buf {};
};
} // namespace xaza::knc
