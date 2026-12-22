// XAZA IRON STAGE (catalogue 034) - transformer-style saturation for mix and master buses.
//
// Per channel:
//   x -> low-frequency emphasis (low shelf at fc, +E dB) -> 8x/4x/2x up -> ADAA1 saturator -> down
//     -> exact inverse of the emphasis -> bandwidth (2nd-order low-pass, optional resonance)
//   saturator s(u) = (tanh(d u + a) - tanh a) / (d sech^2 a), a = core asymmetry, d = drive:
//   unity small-signal gain, so Drive sets how hard peaks hit the core, not the level.
// Lows are emphasised before the curve and restored after it, so low frequencies saturate earlier
// than highs (as a core does with flux). Small-signal response = bandwidth low-pass only.
//   y = delay(x) + mix * (wet - delay(x))      (mix 0 -> exact delayed copy)
// Latency = oversampler latency. Values glide over 20 ms (every 32 samples).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::irn
{
using namespace xaza::dsp;

enum class Core { Nickel, Steel };
enum class Band { Wide, Classic, Vintage };

struct Params
{
    double inputDb = 0.0;        // -12..+18 dB drive
    Core core = Core::Nickel;
    Band band = Band::Classic;
    double mix = 1.0;            // 0..1
    double outputDb = 0.0;
};

/** Core and bandwidth voicing (HYPOTHESIS values, see RESEARCH.md). */
struct Voicing { double emphDb, emphHz, asym, lpHz, lpQ; };
inline Voicing voicing (Core c, Band b)
{
    Voicing v = c == Core::Nickel ? Voicing { 6.0, 120.0, 0.02, 0.0, 0.0 } : Voicing { 10.0, 180.0, 0.08, 0.0, 0.0 };
    if (b == Band::Wide)    { v.lpHz = 40000.0; v.lpQ = 0.7071067811865476; }
    if (b == Band::Classic) { v.lpHz = 24000.0; v.lpQ = 0.9; }
    if (b == Band::Vintage) { v.lpHz = 16000.0; v.lpQ = 1.1; }
    return v;
}

inline double satF (double d, double a, double u) { const double t = std::tanh (a); return (std::tanh (d * u + a) - t) / (d * (1.0 - t * t)); }
inline double satA (double d, double a, double u) { const double t = std::tanh (a); return (logCosh (d * u + a) / d - t * u) / (d * (1.0 - t * t)); }
inline double transfer (const Params& p, double x) { return satF (dbToGain (p.inputDb), voicing (p.core, p.band).asym, x); }

/** Exact inverse of a minimum-phase biquad (numerator and denominator swapped). */
inline BiquadCoeffs inverse (const BiquadCoeffs& c) { return { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 }; }

struct Filters { BiquadCoeffs emph, deemph, lp; };
inline Filters filtersFor (const Params& p, double fs)
{
    const auto v = voicing (p.core, p.band);
    Filters f;
    f.emph = designBiquad (FilterType::LowShelf, fs, v.emphHz, 0.7071067811865476, v.emphDb);
    f.deemph = inverse (f.emph);
    f.lp = designBiquad (FilterType::LowPass, fs, std::min (v.lpHz, 0.45 * fs), v.lpQ);
    return f;
}
/** Small-signal magnitude (dB) of the whole chain at mix 100 %. */
inline double smallSignalDb (const Params& p, double fs, double hz) { return filtersFor (p, fs).lp.magnitudeDb (hz, fs); }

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
        for (auto& c : flt) for (auto& b : c) b.reset();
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
                    buf[(size_t) k] = (float) f[0].process (x);
                }
                float* hi = os.upsample (c, buf.data(), n);
                for (int j = 0; j < n * factor; ++j)
                    hi[j] = (float) adaa.process (c, hi[j], [this] (double u) { return satF (drive, asym, u); }, [this] (double u) { return satA (drive, asym, u); });
                os.downsample (c, buf.data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const double w = f[2].process (f[1].process ((double) buf[(size_t) k]));
                    const double d = dry.process (c, ch[c][i + k]);
                    const double y = (m > 0.0 ? d + m * (w - d) : d) * outGain;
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

    void applyVoicing()
    {
        const auto f = filtersFor (cur, fs);
        for (auto& c : flt) { c[0].setCoeffs (f.emph); c[1].setCoeffs (f.deemph); c[2].setCoeffs (f.lp); }
        asym = voicing (cur.core, cur.band).asym;
    }

    void advance()
    {
        bool moved = false;
        cur.inputDb = approach (cur.inputDb, target.inputDb, smoothK, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        if (cur.core != target.core || cur.band != target.band) { cur.core = target.core; cur.band = target.band; applyVoicing(); moved = true; }
        if (moved) rebuild();
    }

    void rebuild()
    {
        drive = dbToGain (cur.inputDb);
        for (int c = 0; c < 2; ++c) adaa.refresh (c, [this] (double u) { return satA (drive, asym, u); });
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, drive = 1.0, asym = 0.02;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler os;
    Adaa1 adaa;
    DelayLine dry;
    std::array<std::array<Biquad, 3>, 2> flt;
    std::array<float, chunk> buf {};
};
} // namespace xaza::irn
