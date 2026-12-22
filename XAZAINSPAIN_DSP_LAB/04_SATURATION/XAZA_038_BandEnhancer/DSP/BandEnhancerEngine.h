// XAZA BAND ENHANCER (catalogue 038) - frequency-selective saturation: up to five bands are each
// extracted with a band-pass, saturated on their own and added back with their gain.
//
// Per channel, band k:  b_k = BP_k(x)  (RBJ band-pass, 0 dB peak, shared width Q)
//   up 8x/4x/2x -> ADAA1  s(d u) / d  -> weighted sum  sum_k (G_k - 1) * s_k  -> down
//   (BP_k = two identical RBJ band-passes in series: 0 dB at the centre, 12 dB/oct skirts)
//   y = delay(x) + mix * r      (all gains 0 dB or mix 0 -> exact delayed copy)
// Modes (s(0) = 0, s'(0) = 1): Clean u (a parallel EQ), Soft tanh u, Warm asymmetric tanh,
// Rectify u + sqrt(1 + u^2) - 1 (strong even harmonics).
// Small-signal response = 1 + sum_k (G_k - 1) BP_k(f)  (complex sum). Latency = oversampler latency.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::bde
{
using namespace xaza::dsp;

constexpr int numBands = 5;
enum class Mode { Clean, Soft, Warm, Rectify };

struct Params
{
    std::array<double, numBands> freqHz { 80.0, 250.0, 1000.0, 4000.0, 12000.0 };
    std::array<double, numBands> gainDb {};      // -6..+12 dB
    double width = 1.0;                           // band-pass Q, 0.3..4
    double driveDb = 6.0;                         // 0..24 dB
    Mode mode = Mode::Soft;
    double mix = 1.0;                             // 0..1
    double outputDb = 0.0;
};

constexpr double warmA = 0.3;

inline double modeF (Mode m, double u)
{
    switch (m)
    {
        case Mode::Clean: return u;
        case Mode::Soft: return std::tanh (u);
        case Mode::Warm: { const double t = std::tanh (warmA); return (std::tanh (u + warmA) - t) / (1.0 - t * t); }
        case Mode::Rectify: return u + std::sqrt (1.0 + u * u) - 1.0;
    }
    return u;
}
inline double modeA (Mode m, double u)
{
    switch (m)
    {
        case Mode::Clean: return 0.5 * u * u;
        case Mode::Soft: return logCosh (u);
        case Mode::Warm: { const double t = std::tanh (warmA); return (logCosh (u + warmA) - t * u) / (1.0 - t * t); }
        case Mode::Rectify: return 0.5 * u * u + 0.5 * (u * std::sqrt (1.0 + u * u) + std::asinh (u)) - u;
    }
    return 0.5 * u * u;
}

inline BiquadCoeffs bandCoeffs (const Params& p, int k, double fs)
{
    return designBiquad (FilterType::BandPass, fs, std::min (p.freqHz[(size_t) k], 0.45 * fs), std::clamp (p.width, 0.3, 4.0));
}
/** Small-signal magnitude (dB) at mix 100 %. */
inline double smallSignalDb (const Params& p, double fs, double hz)
{
    std::complex<double> h { 1.0, 0.0 };
    for (int k = 0; k < numBands; ++k) h += (dbToGain (p.gainDb[(size_t) k]) - 1.0) * std::pow (bandCoeffs (p, k, fs).response (hz, fs), 2);
    return gainToDb (std::abs (h));
}
/** Static curve of the selected mode with drive (unity small-signal gain), for the editor. */
inline double transfer (const Params& p, double x) { const double d = dbToGain (p.driveDb); return modeF (p.mode, d * x) / d; }

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, colourDb { -120.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32;
    static int factorFor (double sr) noexcept { return sr < 80000.0 ? 4 : 2; }
    static int tapsFor (double sr) noexcept { return sr < 80000.0 ? 64 : 2 * (int) std::lround (16.0 * sr / 96000.0); }   // per phase

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        factor = factorFor (fs);
        for (auto& a : adaa) a.prepare (2, factor);
        for (auto& o : os) o.prepare (2, factor, tapsFor (fs), chunk, fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), fs < 80000.0 ? 12.0 : 10.0, adaa[0].latency());
        lat = os[0].getLatency();
        dry.prepare (2, lat); dry.setDelay (lat);
        reset();
    }

    void reset()
    {
        for (auto& o : os) o.reset();
        for (auto& a : adaa) a.reset();
        dry.reset();
        for (auto& c : bp) for (auto& b : c) b.reset();
        for (auto& c : bp2) for (auto& b : c) b.reset();
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; applyFilters(); rebuild(); }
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
            bool active = cur.mix > 0.0;
            bool anyBand = false;
            for (double w : weight) anyBand = anyBand || ! exactlyEqual (w, 0.0);
            active = active && anyBand;
            for (int c = 0; c < channels; ++c)
            {
                std::array<float*, numBands> hi {};
                for (int k = 0; k < numBands; ++k)
                {
                    for (int j = 0; j < n; ++j) buf[(size_t) j] = (float) bp2[(size_t) c][(size_t) k].process (bp[(size_t) c][(size_t) k].process ((double) ch[c][i + j]));
                    hi[(size_t) k] = os[(size_t) k].upsample (c, buf.data(), n);
                }
                for (int j = 0; j < n * factor; ++j)
                {
                    double sum = 0.0;
                    for (int k = 0; k < numBands; ++k)
                        sum += weight[(size_t) k] * adaa[(size_t) k].process (c, hi[(size_t) k][j],
                                   [this] (double u) { return modeF (cur.mode, drive * u) / drive; },
                                   [this] (double u) { return modeA (cur.mode, drive * u) / (drive * drive); });
                    hi[0][j] = (float) sum;
                }
                os[0].downsample (c, buf.data(), n);
                for (int j = 0; j < n; ++j)
                {
                    const double x = ch[c][i + j];
                    pkIn = std::max (pkIn, (float) std::abs (x));
                    const double d = dry.process (c, (float) x);
                    const double r = active ? cur.mix * (double) buf[(size_t) j] : 0.0;
                    pkCol = std::max (pkCol, (float) std::abs (r));
                    const double y = (d + r) * outGain;
                    ch[c][i + j] = (float) y;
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
        return std::abs (nx - t) <= 1.0e-4 * std::max (1.0, std::abs (t)) ? t : nx;
    }

    void applyFilters()
    {
        for (int k = 0; k < numBands; ++k)
        {
            const auto co = bandCoeffs (cur, k, fs);
            for (auto& c : bp) c[(size_t) k].setCoeffs (co);
            for (auto& c : bp2) c[(size_t) k].setCoeffs (co);
        }
    }

    void advance()
    {
        bool moved = false, filt = false;
        for (int k = 0; k < numBands; ++k)
        {
            cur.gainDb[(size_t) k] = approach (cur.gainDb[(size_t) k], target.gainDb[(size_t) k], smoothK, moved);
            cur.freqHz[(size_t) k] = approach (cur.freqHz[(size_t) k], target.freqHz[(size_t) k], smoothK, filt);
        }
        cur.width = approach (cur.width, target.width, smoothK, filt);
        cur.driveDb = approach (cur.driveDb, target.driveDb, smoothK, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        if (cur.mode != target.mode) { cur.mode = target.mode; moved = true; }
        if (filt) applyFilters();
        if (moved) rebuild();
    }

    void rebuild()
    {
        drive = dbToGain (cur.driveDb);
        for (int k = 0; k < numBands; ++k)
        {
            weight[(size_t) k] = dbToGain (cur.gainDb[(size_t) k]) - 1.0;
            if (std::abs (cur.gainDb[(size_t) k]) < 1.0e-9) weight[(size_t) k] = 0.0;
            for (int c = 0; c < 2; ++c) adaa[(size_t) k].refresh (c, [this] (double u) { return modeA (cur.mode, drive * u) / (drive * drive); });
        }
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, drive = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Params target, cur;
    std::array<Oversampler, numBands> os;
    std::array<Adaa1, numBands> adaa;
    std::array<double, numBands> weight {};
    DelayLine dry;
    std::array<std::array<Biquad, numBands>, 2> bp, bp2;
    std::array<float, chunk> buf {};
};
} // namespace xaza::bde
