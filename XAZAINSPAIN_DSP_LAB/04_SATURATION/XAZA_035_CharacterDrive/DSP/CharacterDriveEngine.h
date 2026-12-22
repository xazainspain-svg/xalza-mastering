// XAZA CHARACTER DRIVE (catalogue 035) - character saturator with four curve styles and post filters.
//
// Per channel:
//   x -> 8x/4x/2x up -> ADAA1 style curve s(d x)/d -> down -> low cut -> high cut -> tone (high shelf 2 kHz)
//   Styles (all with s(0) = 0, s'(0) = 1, so quiet material keeps its level):
//     Soft   tanh(u)                                     odd only
//     Hard   u - u^3/3 for |u| <= 1, +-2/3 beyond         odd only, harder knee
//     Asym   (tanh(u + 0.4) - tanh 0.4) / sech^2(0.4)     even + odd
//     Diode  u >= 0: tanh(u);  u < 0: 2 tanh(u/2)          even + odd, unequal limits
//   y = delay(x) + mix * (wet - delay(x))      (mix 0 -> exact delayed copy)
// Latency = oversampler latency. Values glide over 20 ms (every 32 samples).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::chd
{
using namespace xaza::dsp;

enum class Style { Soft, Hard, Asym, Diode };

struct Params
{
    double driveDb = 12.0;       // 0..36 dB
    Style style = Style::Soft;
    double lowCutHz = 20.0;      // 20 = off .. 500
    double highCutHz = 20000.0;  // 20000 = off, 2000..20000
    double toneDb = 0.0;         // -6..+6 dB high shelf at 2 kHz
    double mix = 1.0;            // 0..1
    double outputDb = 0.0;
};

constexpr double asymB = 0.4;

inline double styleF (Style s, double u)
{
    switch (s)
    {
        case Style::Soft: return std::tanh (u);
        case Style::Hard: return std::abs (u) <= 1.0 ? u - u * u * u / 3.0 : (u > 0.0 ? 2.0 / 3.0 : -2.0 / 3.0);
        case Style::Asym: { const double t = std::tanh (asymB); return (std::tanh (u + asymB) - t) / (1.0 - t * t); }
        case Style::Diode: return u >= 0.0 ? std::tanh (u) : 2.0 * std::tanh (0.5 * u);
    }
    return u;
}
/** Antiderivative in u of styleF. */
inline double styleA (Style s, double u)
{
    switch (s)
    {
        case Style::Soft: return logCosh (u);
        case Style::Hard: { const double a = std::abs (u); return a <= 1.0 ? u * u / 2.0 - u * u * u * u / 12.0 : 5.0 / 12.0 + 2.0 / 3.0 * (a - 1.0); }
        case Style::Asym: { const double t = std::tanh (asymB); return (logCosh (u + asymB) - t * u) / (1.0 - t * t); }
        case Style::Diode: return u >= 0.0 ? logCosh (u) : 4.0 * logCosh (0.5 * u);
    }
    return 0.5 * u * u;
}
/** Static curve with drive (unity small-signal gain), for the editor. */
inline double transfer (const Params& p, double x) { const double d = dbToGain (p.driveDb); return styleF (p.style, d * x) / d; }

struct Filters { BiquadCoeffs lowCut, highCut, tone; };
inline Filters filtersFor (const Params& p, double fs)
{
    const BiquadCoeffs flat { 1.0, 0.0, 0.0, 0.0, 0.0 };
    Filters f;
    f.lowCut = p.lowCutHz > 20.5 ? designBiquad (FilterType::HighPass, fs, p.lowCutHz) : flat;
    f.highCut = p.highCutHz < 19999.0 ? designBiquad (FilterType::LowPass, fs, std::min (p.highCutHz, 0.45 * fs)) : flat;
    f.tone = std::abs (p.toneDb) > 1.0e-3 ? designBiquad (FilterType::HighShelf, fs, 2000.0, 0.7071067811865476, p.toneDb) : flat;
    return f;
}
/** Small-signal magnitude (dB) of the whole chain at mix 100 %. */
inline double smallSignalDb (const Params& p, double fs, double hz)
{
    const auto f = filtersFor (p, fs);
    return f.lowCut.magnitudeDb (hz, fs) + f.highCut.magnitudeDb (hz, fs) + f.tone.magnitudeDb (hz, fs);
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
                    buf[(size_t) k] = (float) x;
                }
                float* hi = os.upsample (c, buf.data(), n);
                for (int j = 0; j < n * factor; ++j)
                    hi[j] = (float) adaa.process (c, hi[j], [this] (double u) { return styleF (cur.style, drive * u) / drive; }, [this] (double u) { return styleA (cur.style, drive * u) / (drive * drive); });
                os.downsample (c, buf.data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const double w = f[2].process (f[1].process (f[0].process ((double) buf[(size_t) k])));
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
        for (auto& c : flt) { c[0].setCoeffs (f.lowCut); c[1].setCoeffs (f.highCut); c[2].setCoeffs (f.tone); }
    }

    void advance()
    {
        bool moved = false;
        cur.driveDb = approach (cur.driveDb, target.driveDb, smoothK, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        bool filt = false;
        cur.lowCutHz = approach (cur.lowCutHz, target.lowCutHz, smoothK, filt);
        cur.highCutHz = approach (cur.highCutHz, target.highCutHz, smoothK, filt);
        cur.toneDb = approach (cur.toneDb, target.toneDb, smoothK, filt);
        if (filt) applyVoicing();
        if (cur.style != target.style) { cur.style = target.style; moved = true; }
        if (moved) rebuild();
    }

    void rebuild()
    {
        drive = dbToGain (cur.driveDb);
        for (int c = 0; c < 2; ++c) adaa.refresh (c, [this] (double u) { return styleA (cur.style, drive * u) / (drive * drive); });
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, drive = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler os;
    Adaa1 adaa;
    DelayLine dry;
    std::array<std::array<Biquad, 3>, 2> flt;
    std::array<float, chunk> buf {};
};
} // namespace xaza::chd
