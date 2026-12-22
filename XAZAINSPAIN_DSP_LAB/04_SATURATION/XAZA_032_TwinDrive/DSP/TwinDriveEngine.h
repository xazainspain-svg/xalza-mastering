// XAZA TWIN DRIVE (catalogue 032) - two parallel harmonic generators for mix and master buses:
// one makes only even harmonics, the other only odd harmonics, each with its own drive, amount and
// frequency focus. The dry signal is never shaped: only the generated residuals are added.
//
// Per channel, at 8x/4x/2x oversampling (>= 352.8 kHz) with first-order ADAA:
//   Even:  rE(u) = (sqrt(1 + (dE u)^2) - 1) / dE      (even function -> only even harmonics; ~ dE u^2 / 2)
//   Odd:   rO(u) = tanh(dO u) / dO - u                 (odd function  -> only odd harmonics;  ~ -dO^2 u^3 / 3)
//   uE = focusE(x), uO = focusO(x)   (Low = low-pass 1 kHz, Full = none, High = high-pass 2 kHz)
//   y = delay(x) + DCblock(down(mixE * rE(up uE) + mixO * rO(up uO)))
// Latency = oversampler latency (dry delayed to match). Values glide over 20 ms (every 32 samples).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::twd
{
using namespace xaza::dsp;

enum class Focus { Low, Full, High };

struct Params
{
    double evenDb = 0.0, oddDb = 0.0;          // -12..+24 dB drive of each generator
    double evenMix = 0.5, oddMix = 0.0;        // 0..1 amount of each residual
    Focus evenFocus = Focus::Full, oddFocus = Focus::Full;
    double outputDb = 0.0;
};

inline double evenR (double d, double u) { const double z = d * u; return (std::sqrt (1.0 + z * z) - 1.0) / d; }
inline double evenA (double d, double u) { const double z = d * u, s = std::sqrt (1.0 + z * z); return (z * s + std::asinh (z)) / (2.0 * d * d) - u / d; }
inline double oddR (double d, double u) { return std::tanh (d * u) / d - u; }
inline double oddA (double d, double u) { return logCosh (d * u) / (d * d) - 0.5 * u * u; }

/** Static curve (Full focus, no DC block), for the editor. */
inline double transfer (const Params& p, double x)
{
    return x + p.evenMix * evenR (dbToGain (p.evenDb), x) + p.oddMix * oddR (dbToGain (p.oddDb), x);
}

inline BiquadCoeffs focusCoeffs (Focus f, double fs)
{
    if (f == Focus::Low) return designBiquad (FilterType::LowPass, fs, 1000.0);
    if (f == Focus::High) return designBiquad (FilterType::HighPass, fs, 2000.0);
    return { 1.0, 0.0, 0.0, 0.0, 0.0 };
}

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, colourDb { -120.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32;
    /** 8x up to 48 kHz, 4x at 88.2/96 kHz, 2x above: the oversampled rate stays >= 352.8 kHz. */
    static int factorFor (double sr) noexcept { return sr < 80000.0 ? 8 : (sr < 160000.0 ? 4 : 2); }
    static int tapsFor (double sr) noexcept { return sr < 80000.0 ? 64 : 2 * (int) std::lround (16.0 * sr / 96000.0); }   // per phase

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        factor = factorFor (fs);
        adaaE.prepare (2, factor); adaaO.prepare (2, factor);
        const double cut = fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), beta = fs < 80000.0 ? 12.0 : 10.0;
        osE.prepare (2, factor, tapsFor (fs), chunk, cut, beta, adaaE.latency());
        osO.prepare (2, factor, tapsFor (fs), chunk, cut, beta, adaaO.latency());
        lat = osE.getLatency();
        dry.prepare (2, lat); dry.setDelay (lat);
        for (auto& d : dc) d.prepare (fs, 5.0);
        reset();
    }

    void reset()
    {
        osE.reset(); osO.reset(); dry.reset(); adaaE.reset(); adaaO.reset();
        for (auto& d : dc) d.reset();
        for (auto& f : fE) f.reset();
        for (auto& f : fO) f.reset();
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; applyFocus(); rebuild(); }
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
                    inE[(size_t) k] = (float) fE[(size_t) c].process (x);
                    inO[(size_t) k] = (float) fO[(size_t) c].process (x);
                }
                float* hiE = osE.upsample (c, inE.data(), n);
                float* hiO = osO.upsample (c, inO.data(), n);
                const double mE = cur.evenMix, mO = cur.oddMix;
                for (int j = 0; j < n * factor; ++j)
                {
                    const double e = adaaE.process (c, hiE[j], [this] (double u) { return evenR (dE, u); }, [this] (double u) { return evenA (dE, u); });
                    const double o = adaaO.process (c, hiO[j], [this] (double u) { return oddR (dO, u); }, [this] (double u) { return oddA (dO, u); });
                    hiE[j] = (float) (mE * e + mO * o);
                }
                osE.downsample (c, res.data(), n);
                const bool active = mE > 0.0 || mO > 0.0;
                for (int k = 0; k < n; ++k)
                {
                    const float d = dry.process (c, ch[c][i + k]);
                    const double r = active ? dc[(size_t) c].process ((double) res[(size_t) k]) : 0.0;
                    pkCol = std::max (pkCol, (float) std::abs (r));
                    const double y = ((double) d + r) * outGain;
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

    void applyFocus()
    {
        for (auto& f : fE) f.setCoeffs (focusCoeffs (cur.evenFocus, fs));
        for (auto& f : fO) f.setCoeffs (focusCoeffs (cur.oddFocus, fs));
    }

    void advance()
    {
        bool moved = false;
        cur.evenDb = approach (cur.evenDb, target.evenDb, smoothK, moved);
        cur.oddDb = approach (cur.oddDb, target.oddDb, smoothK, moved);
        cur.evenMix = approach (cur.evenMix, target.evenMix, smoothK, moved);
        cur.oddMix = approach (cur.oddMix, target.oddMix, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        if (cur.evenFocus != target.evenFocus || cur.oddFocus != target.oddFocus)
        {
            cur.evenFocus = target.evenFocus; cur.oddFocus = target.oddFocus; applyFocus();
        }
        if (moved) rebuild();
    }

    void rebuild()
    {
        dE = dbToGain (cur.evenDb); dO = dbToGain (cur.oddDb);
        for (int c = 0; c < 2; ++c)
        {
            adaaE.refresh (c, [this] (double u) { return evenA (dE, u); });
            adaaO.refresh (c, [this] (double u) { return oddA (dO, u); });
        }
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, dE = 1.0, dO = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    Oversampler osE, osO;
    Adaa1 adaaE, adaaO;
    DelayLine dry;
    std::array<DcBlocker, 2> dc;
    std::array<Biquad, 2> fE, fO;
    std::array<float, chunk> inE {}, inO {}, res {};
};
} // namespace xaza::twd
