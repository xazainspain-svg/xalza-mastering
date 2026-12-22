// XAZA TUBE STAGE MS (catalogue 030) - two-stage tube-style saturation for mastering, with separate
// amounts for Mid and Side.
//
// Per path (L/R in Stereo mode, M/S in M/S mode), at 8x/4x/2x oversampling (>= 352.8 kHz) with first-order ADAA:
//   Triode stage (even harmonics):  t(x) = (tanh(dT x + b) - tanh(b)) / (dT sech^2(b)),  b = bias
//   Pentode stage (odd harmonics):  p(x) = tanh(dP x) / dP
// Both stages have unity small-signal gain, so quiet material passes at its level and only peaks
// colour. The distortion residual (wet - dry) is DC-blocked, then mixed per path:
//   y = dry + mix_path * DCblock(wet - dry)
// Latency = oversampler latency (dry delayed to match). Values glide over 20 ms (every 32 samples).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::tvm
{
using namespace xaza::dsp;

enum class Mode { Stereo, MidSide };

struct Params
{
    double triodeDb = 6.0, pentodeDb = 0.0;   // 0..24 dB drive of each stage
    double bias = 0.3;                         // 0..1 -> b = 0.6 * bias (asymmetry of the triode)
    Mode mode = Mode::Stereo;
    double mixMid = 1.0, mixSide = 1.0;        // Stereo mode: mixMid for both channels
    double outputDb = 0.0;
};

struct Stage { double d = 1.0, b = 0.0, norm = 1.0, tb = 0.0; };

inline Stage triode (double driveDb, double bias)
{
    Stage s; s.d = dbToGain (driveDb); s.b = 0.6 * std::clamp (bias, 0.0, 1.0); s.tb = std::tanh (s.b);
    s.norm = 1.0 / (s.d * (1.0 - s.tb * s.tb));
    return s;
}
inline double triodeF (const Stage& s, double x) { return (std::tanh (s.d * x + s.b) - s.tb) * s.norm; }
/** Antiderivative of triodeF in x. */
inline double triodeA (const Stage& s, double x) { return (logCosh (s.d * x + s.b) / s.d - s.tb * x) * s.norm; }

inline Stage pentode (double driveDb) { Stage s; s.d = dbToGain (driveDb); s.norm = 1.0 / s.d; return s; }
inline double pentodeF (const Stage& s, double x) { return std::tanh (s.d * x) * s.norm; }
inline double pentodeA (const Stage& s, double x) { return logCosh (s.d * x) / s.d * s.norm; }

/** Static curve of both stages (no mix), for the editor. */
inline double transfer (const Params& p, double x) { return pentodeF (pentode (p.pentodeDb), triodeF (triode (p.triodeDb, p.bias), x)); }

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
        adaaT.prepare (2, factor); adaaP.prepare (2, factor);
        os.prepare (2, factor, tapsFor (fs), chunk, fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), fs < 80000.0 ? 12.0 : 10.0,
                    adaaT.latency() + adaaP.latency());
        lat = os.getLatency();
        dry.prepare (2, lat); dry.setDelay (lat);
        for (auto& d : dc) d.prepare (fs, 5.0);
        reset();
    }

    void reset()
    {
        os.reset(); dry.reset(); adaaT.reset(); adaaP.reset();
        for (auto& d : dc) d.reset();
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
            const bool ms = cur.mode == Mode::MidSide && channels > 1;
            for (int k = 0; k < n; ++k)
            {
                const double l = ch[0][i + k], r = channels > 1 ? ch[1][i + k] : l;
                pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
                in[0][(size_t) k] = (float) (ms ? 0.5 * (l + r) : l);
                in[1][(size_t) k] = (float) (ms ? 0.5 * (l - r) : r);
            }
            for (int p = 0; p < 2; ++p)
            {
                const bool used = (channels > 1 || p == 0) && mixOf (p) > 0.0;
                float* hi = os.upsample (p, in[(size_t) p].data(), n);
                if (used)
                    for (int j = 0; j < n * factor; ++j)
                    {
                        const double a = adaaT.process (p, hi[j], [this] (double x) { return triodeF (tri, x); }, [this] (double x) { return triodeA (tri, x); });
                        hi[j] = (float) adaaP.process (p, a, [this] (double x) { return pentodeF (pen, x); }, [this] (double x) { return pentodeA (pen, x); });
                    }
                else
                    for (int j = 0; j < n * factor; ++j) { const double x = hi[j]; hi[j] = (float) adaaP.processPlain (p, adaaT.processPlain (p, x, x), x); }
                os.downsample (p, wet[(size_t) p].data(), n);
                for (int k = 0; k < n; ++k)
                {
                    const float d = dry.process (p, in[(size_t) p][(size_t) k]);
                    const double res = used ? dc[(size_t) p].process ((double) wet[(size_t) p][(size_t) k] - d) * mixOf (p) : 0.0;
                    pathOut[(size_t) p][(size_t) k] = d + res;
                    resOut[(size_t) p][(size_t) k] = res;
                }
            }
            for (int k = 0; k < n; ++k)
            {
                const double a = pathOut[0][(size_t) k], b = pathOut[1][(size_t) k];
                double ol = ms ? a + b : a, orr = ms ? a - b : b;
                const double ra = resOut[0][(size_t) k], rb = resOut[1][(size_t) k];
                pkCol = std::max ({ pkCol, (float) std::abs (ms ? ra + rb : ra), (float) std::abs (ms ? ra - rb : rb) });
                ol *= outGain; orr *= outGain;
                ch[0][i + k] = (float) ol;
                pkOut = std::max (pkOut, (float) std::abs (ol));
                if (channels > 1) { ch[1][i + k] = (float) orr; pkOut = std::max (pkOut, (float) std::abs (orr)); }
            }
            i += n; chunkPos = (chunkPos + n) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.colourDb.store ((float) gainToDb (std::max (pkCol, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    int factor = 8;
    double mixOf (int p) const noexcept { return cur.mode == Mode::MidSide && channels > 1 ? (p == 0 ? cur.mixMid : cur.mixSide) : cur.mixMid; }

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
        cur.triodeDb = approach (cur.triodeDb, target.triodeDb, smoothK, moved);
        cur.pentodeDb = approach (cur.pentodeDb, target.pentodeDb, smoothK, moved);
        cur.bias = approach (cur.bias, target.bias, smoothK, moved);
        cur.mixMid = approach (cur.mixMid, target.mixMid, smoothK, moved);
        cur.mixSide = approach (cur.mixSide, target.mixSide, smoothK, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, moved);
        if (cur.mode != target.mode) { cur.mode = target.mode; reset(); moved = true; }
        if (moved) rebuild();
    }

    void rebuild()
    {
        tri = triode (cur.triodeDb, cur.bias);
        pen = pentode (cur.pentodeDb);
        for (int p = 0; p < 2; ++p)
        {
            adaaT.refresh (p, [this] (double x) { return triodeA (tri, x); });
            adaaP.refresh (p, [this] (double x) { return pentodeA (pen, x); });
        }
        outGain = dbToGain (cur.outputDb);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    Stage tri, pen;
    Params target, cur;
    Oversampler os;
    Adaa1 adaaT, adaaP;
    DelayLine dry;
    std::array<DcBlocker, 2> dc;
    std::array<std::array<float, chunk>, 2> in {}, wet {};
    std::array<std::array<double, chunk>, 2> pathOut {}, resOut {};
};
} // namespace xaza::tvm
