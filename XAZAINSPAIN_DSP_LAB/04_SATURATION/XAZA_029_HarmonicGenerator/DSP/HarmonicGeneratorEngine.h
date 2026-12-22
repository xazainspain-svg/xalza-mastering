// XAZA HARMONIC GENERATOR (catalogue 029) - adds 2nd to 5th harmonics at levels set one by one.
//
// Generator: g(u) = c2 u^2 - c3 u^3 + c4 u^4 - c5 u^5 (even terms in phase, odd inverted = compressive;
// no linear term: small signals pass unchanged), u = drive * focus(x) clamped to +-1 (the reference:
// above it the generator stops growing). Each term alone gives, for a sine of amplitude 1 at u, exactly
// its set level Hn (dBc, relative to the output fundamental). Terms also feed the lower harmonics of
// the same parity (u^4 -> 2nd, u^5 -> 3rd); predictHarmonicsDb() gives the exact total. Below the
// reference the nth term falls n-1 dB per dB of input, so quiet passages get less distortion.
//   y = delay(x) + mix * DCblock(down(g(up(u)))) / drive
// Oversampling 4x, linear phase: a 5th-order polynomial on a band-limited signal at 4x has no alias
// below Nyquist (5 * 24 kHz < 4 * 48 kHz - 24 kHz). Latency = oversampler latency (dry aligned).
// Focus: HP / LP (2nd order) on the generator input only - the dry signal is untouched.
// Route: Stereo (L and R), Mid or Side. Values glide over 20 ms, coefficients every 32 samples.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::hgn
{
using namespace xaza::dsp;

inline constexpr int numHarmonics = 4;   // 2nd .. 5th
inline constexpr double offDb = -96.0;
enum class Route { Stereo, Mid, Side };

struct Params
{
    double driveDb = 0.0;                                  // reference level = -drive dBFS
    std::array<double, numHarmonics> levelDb { -40.0, -50.0, -60.0, -70.0 };   // H2..H5 at the reference, dBc
    double focusLowHz = 20.0, focusHighHz = 20000.0;
    double mix = 1.0, outputDb = 0.0;
    Route route = Route::Stereo;
};

struct Poly { double a2 = 0, a3 = 0, a4 = 0, a5 = 0, fund = 1.0; };

inline double levelLin (double db) { return db <= offDb ? 0.0 : dbToGain (db); }

/** Coefficients: term n alone gives harmonic n = t_n x output fundamental at amplitude 1. */
inline Poly solvePoly (const std::array<double, numHarmonics>& levelDb)
{
    const double t2 = levelLin (levelDb[0]), t3 = levelLin (levelDb[1]), t4 = levelLin (levelDb[2]), t5 = levelLin (levelDb[3]);
    // u^n with u = cos: top harmonic 1 / 2^(n-1); odd terms change the fundamental by -(3/4) c3 - (10/16) c5
    Poly p;
    p.fund = 1.0 / (1.0 + 3.0 * t3 + 10.0 * t5);
    p.a2 = 2.0 * t2 * p.fund;
    p.a3 = -4.0 * t3 * p.fund;
    p.a4 = 8.0 * t4 * p.fund;
    p.a5 = -16.0 * t5 * p.fund;
    return p;
}

inline double evalPoly (const Poly& p, double u)
{
    const double u2 = u * u;
    return u2 * (p.a2 + u * (p.a3 + u * (p.a4 + u * p.a5)));
}

/** Fundamental change (linear factor) at the reference caused by the odd terms. */
inline double fundamentalAtReference (const Poly& p) { return p.fund; }

/** Exact harmonic levels (dBc re the output fundamental) for a sine at the reference, mix 1. */
inline std::array<double, numHarmonics> predictHarmonicsDb (const std::array<double, numHarmonics>& levelDb)
{
    const Poly p = solvePoly (levelDb);
    const double h[numHarmonics] = { p.a2 / 2.0 + p.a4 / 2.0, p.a3 / 4.0 + 5.0 * p.a5 / 16.0, p.a4 / 8.0, p.a5 / 16.0 };
    std::array<double, numHarmonics> out {};
    for (int k = 0; k < numHarmonics; ++k) out[(size_t) k] = gainToDb (std::max (std::abs (h[k]) / p.fund, 1.0e-12));
    return out;
}

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, genPeakDb { -120.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32, factor = 4;

    static int tapsFor (double sr) noexcept { return sr < 80000.0 ? 64 : 2 * (int) std::lround (16.0 * sr / 96000.0); }

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        const int taps = tapsFor (fs);
        os.prepare (2, factor, taps, chunk, fs < 80000.0 ? 0.95 : std::min (1.0, 48000.0 / fs), fs < 80000.0 ? 12.0 : 10.0);
        lat = os.getLatency();
        dry.prepare (2, lat); dry.setDelay (lat);
        for (auto& d : dc) d.prepare (fs, 5.0);
        reset();
    }

    void reset()
    {
        os.reset(); dry.reset();
        for (auto& d : dc) d.reset();
        for (auto& f : focusState) for (auto& s : f) s = {};
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; rebuild(); }
    int latency() const noexcept { return lat; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f, pkGen = 0.0f;
        int i = 0;
        while (i < numSamples)
        {
            if (chunkPos == 0) advance();
            const int n = std::min (numSamples - i, chunk - chunkPos);
            const bool ms = cur.route != Route::Stereo && channels > 1;
            // generator inputs (paths 0/1 = L/R or M/S) and delayed dry
            for (int k = 0; k < n; ++k)
            {
                const double l = ch[0][i + k], r = channels > 1 ? ch[1][i + k] : l;
                pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
                const double a = ms ? 0.5 * (l + r) : l, b = ms ? 0.5 * (l - r) : r;
                gin[0][(size_t) k] = (float) std::clamp (drive * focus (0, a), -1.0, 1.0);
                gin[1][(size_t) k] = (float) std::clamp (drive * focus (1, b), -1.0, 1.0);
                dryOut[0][(size_t) k] = dry.process (0, (float) l);
                dryOut[1][(size_t) k] = dry.process (1, (float) r);
            }
            for (int p = 0; p < 2; ++p)
            {
                const bool used = active && (channels > 1 ? (! ms || (p == 0 ? cur.route == Route::Mid : cur.route == Route::Side)) : p == 0);
                float* hi = os.upsample (p, gin[(size_t) p].data(), n);
                if (used) for (int j = 0; j < n * factor; ++j) hi[j] = (float) evalPoly (poly, hi[j]);
                else std::fill (hi, hi + n * factor, 0.0f);
                os.downsample (p, gen[(size_t) p].data(), n);
                for (int k = 0; k < n; ++k) gen[(size_t) p][(size_t) k] = used ? (float) (dc[(size_t) p].process (gen[(size_t) p][(size_t) k]) * genScale) : 0.0f;
            }
            for (int k = 0; k < n; ++k)
            {
                const double g0 = gen[0][(size_t) k], g1 = gen[1][(size_t) k];
                double gl = ms ? g0 + g1 : g0, gr = ms ? g0 - g1 : g1;
                pkGen = std::max ({ pkGen, (float) std::abs (gl), (float) std::abs (gr) });
                double ol = dryOut[0][(size_t) k], orr = dryOut[1][(size_t) k];
                if (active) { ol += gl; orr += gr; }
                ol *= outGain; orr *= outGain;
                ch[0][i + k] = (float) ol;
                pkOut = std::max (pkOut, (float) std::abs (ol));
                if (channels > 1) { ch[1][i + k] = (float) orr; pkOut = std::max (pkOut, (float) std::abs (orr)); }
            }
            i += n; chunkPos = (chunkPos + n) % chunk;
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.genPeakDb.store ((float) gainToDb (std::max (pkGen, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    using State = std::array<double, 2>;

    double focus (int p, double x)
    {
        for (int s = 0; s < 2; ++s)
            if (focusOn[(size_t) s])
            {
                const auto& c = focusC[(size_t) s];
                auto& z = focusState[(size_t) p][(size_t) s];
                const double y = c.b0 * x + z[0];
                z[0] = c.b1 * x - c.a1 * y + z[1];
                z[1] = c.b2 * x - c.a2 * y;
                x = y;
            }
        return x;
    }

    static double approach (double c, double t, double k, bool logDomain, bool& moved)
    {
        if (exactlyEqual (c, t)) return c;
        moved = true;
        const double nx = logDomain ? c * std::pow (t / c, k) : c + (t - c) * k;
        return std::abs (nx - t) <= (logDomain ? 1.0e-4 * t : 1.0e-4) ? t : nx;
    }

    void advance()
    {
        bool moved = false;
        cur.driveDb = approach (cur.driveDb, target.driveDb, smoothK, false, moved);
        for (int h = 0; h < numHarmonics; ++h) cur.levelDb[(size_t) h] = approach (cur.levelDb[(size_t) h], target.levelDb[(size_t) h], smoothK, false, moved);
        cur.focusLowHz = approach (cur.focusLowHz, target.focusLowHz, smoothK, true, moved);
        cur.focusHighHz = approach (cur.focusHighHz, target.focusHighHz, smoothK, true, moved);
        cur.mix = approach (cur.mix, target.mix, smoothK, false, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved);
        if (cur.route != target.route) { cur.route = target.route; for (auto& f : focusState) for (auto& s : f) s = {}; for (auto& d : dc) d.reset(); moved = true; }
        if (moved) rebuild();
    }

    void rebuild()
    {
        poly = solvePoly (cur.levelDb);
        drive = dbToGain (cur.driveDb);
        genScale = cur.mix / drive;
        outGain = dbToGain (cur.outputDb);
        active = cur.mix > 0.0 && (std::abs (poly.a2) + std::abs (poly.a3) + std::abs (poly.a4) + std::abs (poly.a5)) > 0.0;
        focusOn[0] = cur.focusLowHz > 20.5;
        focusOn[1] = cur.focusHighHz < std::min (19900.0, 0.45 * fs);
        if (focusOn[0]) focusC[0] = designBiquad (FilterType::HighPass, fs, cur.focusLowHz, 0.7071067811865476);
        if (focusOn[1]) focusC[1] = designBiquad (FilterType::LowPass, fs, std::min (cur.focusHighHz, 0.45 * fs), 0.7071067811865476);
    }

    double fs = 48000.0, smoothK = 0.1, drive = 1.0, genScale = 1.0, outGain = 1.0;
    int channels = 2, chunkPos = 0, lat = 0;
    bool active = false;
    std::array<bool, 2> focusOn {};
    std::array<BiquadCoeffs, 2> focusC {};
    std::array<std::array<State, 2>, 2> focusState {};
    Poly poly;
    Params target, cur;
    Oversampler os;
    DelayLine dry;
    std::array<DcBlocker, 2> dc;
    std::array<std::array<float, chunk>, 2> gin {}, gen {}, dryOut {};
};
} // namespace xaza::hgn
