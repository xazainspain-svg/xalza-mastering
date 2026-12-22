// XAZA DYNAMIC EQ (catalogue 004) - mastering EQ whose bands can follow the level of their own band.
//
// 6 bands (Bell, Low Shelf, High Shelf, Low Cut, High Cut). Each bell / shelf can be dynamic:
//   detector  = the band's own region (bell: band-pass at f, Q; low shelf: low-pass at f;
//               high shelf: high-pass at f), mean square over 5 ms, in dB (RMS level)
//   offset    = sign(range) * min(|range|, -compressorGainDb(level, threshold, ratio, knee 6 dB))
//               range < 0: the band cuts when its region is loud (dynamic compression of the band)
//               range > 0: the band boosts when its region is loud (upward expansion of the band)
//   band gain = static gain + offset, offset smoothed with attack / release (one pole, in dB)
// Routing per band: Stereo (linked: detector = louder of L and R), Mid or Side (M/S processing).
// Minimum phase (magnitude-matched biquads, XazaDSP MatchedFilter), latency 0. Detectors run every
// sample; gains and coefficients are updated every 32 samples (block-size independent).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>

namespace xaza::dyq
{
using namespace xaza::dsp;

inline constexpr int numBands = 6, maxSections = 4;
inline constexpr double minFreq = 10.0, maxFreq = 30000.0, detectorMs = 5.0, kneeDb = 6.0;
inline constexpr int slopesDbPerOct[] = { 12, 24, 36, 48 };

enum class BandType { Bell, LowShelf, HighShelf, LowCut, HighCut };
enum class Route { Stereo, Mid, Side };

struct Band
{
    bool on = false;
    BandType type = BandType::Bell;
    double freq = 1000.0, gainDb = 0.0, q = 0.707;
    int slope = 1;
    Route route = Route::Stereo;
    bool dynamic = false;
    double thresholdDb = -30.0, ratio = 3.0, rangeDb = -6.0, attackMs = 10.0, releaseMs = 150.0;
};

struct Params
{
    std::array<Band, numBands> bands {};
    double outputDb = 0.0;
};

inline bool usesGain (BandType t) { return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf; }
inline bool canBeDynamic (BandType t) { return usesGain (t); }

/** Dynamic offset for a detector level (dB), before attack / release. */
inline double dynamicOffsetDb (const Band& b, double levelDb)
{
    if (! b.dynamic || ! canBeDynamic (b.type) || exactlyEqual (b.rangeDb, 0.0)) return 0.0;
    const double amount = -compressorGainDb (levelDb, b.thresholdDb, std::max (1.0, b.ratio), kneeDb);
    return b.rangeDb < 0.0 ? -std::min (-b.rangeDb, amount) : std::min (b.rangeDb, amount);
}

struct Sections { std::array<BiquadCoeffs, maxSections> c {}; int count = 0; };

inline BiquadCoeffs matchedOr (const analog::Prototype& p, double fs, double fc, FilterType fb, double q, double g)
{
    BiquadCoeffs c;
    if (designMatched (p, fs, fc, c)) return c;
    return designBiquad (fb, fs, fc, q, g);
}

/** Sections of a band with an explicit gain (static + dynamic). */
inline void designBand (const Band& b, double gainDb, double fs, Sections& out)
{
    out.count = 0;
    if (! b.on) return;
    const double f = std::clamp (b.freq, minFreq, std::min (maxFreq, 0.49 * fs)), q = std::clamp (b.q, 0.1, 30.0), g = gainDb;
    auto add = [&] (const BiquadCoeffs& c) { if (out.count < maxSections) out.c[(size_t) out.count++] = c; };
    const bool flat = std::abs (g) < 1.0e-9;
    switch (b.type)
    {
        case BandType::Bell:
            if (flat) return;
            if (g > 0.0) add (matchedOr (analog::bell (g, q), fs, f, FilterType::Bell, q, g));
            else
            {
                const auto c = matchedOr (analog::bell (-g, q), fs, f, FilterType::Bell, q, -g);
                const BiquadCoeffs inv { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 };
                add (inv.isStable() ? inv : designBiquad (FilterType::Bell, fs, f, q, g));
            }
            return;
        case BandType::LowShelf:  if (! flat) add (matchedOr (analog::lowShelf (g, q), fs, f, FilterType::LowShelf, q, g)); return;
        case BandType::HighShelf: if (! flat) add (matchedOr (analog::highShelf (g, q), fs, f, FilterType::HighShelf, q, g)); return;
        case BandType::LowCut:
        case BandType::HighCut:
        {
            const bool hp = b.type == BandType::LowCut;
            const int order = slopesDbPerOct[std::clamp (b.slope, 0, 3)] / 6;
            for (int k = 1; k <= order / 2; ++k)
            {
                const double qk = order == 2 ? q : 1.0 / (2.0 * std::cos ((2.0 * k - 1.0) * pi / (2.0 * order)));
                add (matchedOr (hp ? analog::highPass2 (qk) : analog::lowPass2 (qk), fs, f, hp ? FilterType::HighPass : FilterType::LowPass, qk, 0.0));
            }
            return;
        }
    }
}

/** Detector filter of a band (unity gain in its region). */
inline BiquadCoeffs detectorFilter (const Band& b, double fs)
{
    const double f = std::clamp (b.freq, minFreq, std::min (maxFreq, 0.49 * fs)), q = std::clamp (b.q, 0.1, 30.0);
    switch (b.type)
    {
        case BandType::LowShelf:  return designBiquad (FilterType::LowPass, fs, f, 0.7071067811865476);
        case BandType::HighShelf: return designBiquad (FilterType::HighPass, fs, f, 0.7071067811865476);
        default:                  return designBiquad (FilterType::BandPass, fs, f, q);   // 0 dB at f
    }
}

inline bool bandOnPath (const Band& b, int path) { return b.route == Route::Stereo || (path == 0 ? b.route == Route::Mid : b.route == Route::Side); }

/** Static response (dynamic offsets given per band, 0 = static curve) on path 0 = Mid / L+R, 1 = Side. */
inline double responseDb (const Params& p, double fs, double f, int path = 0, const double* offsets = nullptr)
{
    std::complex<double> h { 1.0, 0.0 };
    for (int i = 0; i < numBands; ++i)
    {
        const auto& b = p.bands[(size_t) i];
        if (! b.on || ! bandOnPath (b, path)) continue;
        Sections s; designBand (b, b.gainDb + (offsets != nullptr ? offsets[i] : 0.0), fs, s);
        for (int k = 0; k < s.count; ++k) h *= s.c[(size_t) k].response (f, fs);
    }
    return gainToDb (std::abs (h)) + p.outputDb;
}

struct Meters
{
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f };
    std::array<std::atomic<float>, numBands> offsetDb {}, levelDb {};
};

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        detK = 1.0 - std::exp (-1.0 / (detectorMs * 0.001 * fs));
        reset();
    }

    void reset()
    {
        for (auto& p : state) for (auto& b : p) for (auto& s : b) s = {};
        for (auto& b : detState) for (auto& s : b) s = {};
        for (auto& b : ms) b = {};
        offset.fill (0.0);
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; outGain = dbToGain (p.outputDb); offset.fill (0.0); design(); }
    int latency() const noexcept { return 0; }
    double currentOffsetDb (int band) const noexcept { return offset[(size_t) band]; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advance();
            chunkPos = (chunkPos + 1) % chunk;
            const double l = ch[0][i], r = channels > 1 ? ch[1][i] : l;
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            detect (l, r, m, s);
            double ol, orr;
            if (! anyActive) { ol = l; orr = r; }
            else if (! anyMs || channels == 1)
            {
                ol = run (0, l);
                orr = channels > 1 ? run (1, r) : ol;
            }
            else
            {
                const double mo = run (0, m), so = run (1, s);
                ol = mo + so; orr = mo - so;
            }
            ol *= outGain; orr *= outGain;
            pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
            ch[0][i] = (float) ol;
            pkOut = std::max (pkOut, (float) std::abs (ol));
            if (channels > 1) { ch[1][i] = (float) orr; pkOut = std::max (pkOut, (float) std::abs (orr)); }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        for (int b = 0; b < numBands; ++b)
        {
            meters.offsetDb[(size_t) b].store ((float) offset[(size_t) b], std::memory_order_relaxed);
            meters.levelDb[(size_t) b].store ((float) levelDb (b), std::memory_order_relaxed);
        }
    }

private:
    using State = std::array<double, 2>;

    /** Detector of every dynamic band: band-limited mean square of its path (Stereo: L and R). */
    void detect (double l, double r, double m, double s)
    {
        for (int b = 0; b < numBands; ++b)
        {
            if (! detActive[(size_t) b]) continue;
            const auto& c = detCoeffs[(size_t) b];
            auto one = [&] (int k, double x)
            {
                auto& z = detState[(size_t) b][(size_t) k];
                const double y = c.b0 * x + z[0];
                z[0] = c.b1 * x - c.a1 * y + z[1];
                z[1] = c.b2 * x - c.a2 * y;
                ms[(size_t) b][(size_t) k] += detK * (y * y - ms[(size_t) b][(size_t) k]);
            };
            switch (cur.bands[(size_t) b].route)
            {
                case Route::Stereo: one (0, l); if (channels > 1) one (1, r); break;
                case Route::Mid:    one (0, channels > 1 ? m : l); break;
                case Route::Side:   one (0, s); break;
            }
        }
    }

    double levelDb (int b) const
    {
        const auto& v = ms[(size_t) b];
        return powerToDb (std::max ({ v[0], v[1], 1.0e-12 }));
    }

    /** Path p (0 = L or Mid, 1 = R or Side). */
    double run (int p, double x)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto& sec = secs[(size_t) p][(size_t) b];
            for (int k = 0; k < sec.count; ++k)
            {
                const auto& c = sec.c[(size_t) k];
                auto& z = state[(size_t) p][(size_t) b][(size_t) k];
                const double y = c.b0 * x + z[0];
                z[0] = c.b1 * x - c.a1 * y + z[1];
                z[1] = c.b2 * x - c.a2 * y;
                x = y;
            }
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
        for (int b = 0; b < numBands; ++b)
        {
            auto& c = cur.bands[(size_t) b];
            const auto& t = target.bands[(size_t) b];
            if (c.on != t.on || c.type != t.type || c.slope != t.slope || c.route != t.route || c.dynamic != t.dynamic)
            {
                if (c.type != t.type || c.slope != t.slope || c.route != t.route)
                {
                    for (auto& p : state) for (auto& s : p[(size_t) b]) s = {};
                    detState[(size_t) b] = {}; ms[(size_t) b] = {};
                }
                c.on = t.on; c.type = t.type; c.slope = t.slope; c.route = t.route; c.dynamic = t.dynamic;
                moved = true;
            }
            c.freq = approach (c.freq, t.freq, smoothK, true, moved);
            c.q = approach (c.q, t.q, smoothK, true, moved);
            c.gainDb = approach (c.gainDb, t.gainDb, smoothK, false, moved);
            c.thresholdDb = t.thresholdDb; c.ratio = t.ratio; c.rangeDb = t.rangeDb; c.attackMs = t.attackMs; c.releaseMs = t.releaseMs;

            // dynamic offset: target from the detector, attack when |offset| grows, release when it shrinks
            const double want = c.on ? dynamicOffsetDb (c, levelDb (b)) : 0.0;
            double& o = offset[(size_t) b];
            if (! exactlyEqual (o, want))
            {
                const double tau = std::abs (want) > std::abs (o) ? c.attackMs : c.releaseMs;
                const double k = 1.0 - std::exp (-chunk / (std::max (0.1, tau) * 0.001 * fs));
                o += (want - o) * k;
                if (std::abs (o - want) < 1.0e-5) o = want;
                moved = true;
            }
        }
        if (! exactlyEqual (cur.outputDb, target.outputDb)) { cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved); }
        outGain = dbToGain (cur.outputDb);
        if (moved) design();
    }

    void design()
    {
        anyActive = anyMs = false;
        for (const auto& b : cur.bands) anyMs = anyMs || (b.on && b.route != Route::Stereo);
        for (int b = 0; b < numBands; ++b)
        {
            const auto& d = cur.bands[(size_t) b];
            for (int p = 0; p < 2; ++p)
            {
                auto& s = secs[(size_t) p][(size_t) b];
                // L/R processing when no band is Mid/Side: both paths carry every (Stereo) band
                if (d.on && (! anyMs || bandOnPath (d, p))) designBand (d, d.gainDb + offset[(size_t) b], fs, s);
                else s.count = 0;
                anyActive = anyActive || s.count > 0;
            }
            detActive[(size_t) b] = d.on && d.dynamic && canBeDynamic (d.type);
            if (detActive[(size_t) b]) detCoeffs[(size_t) b] = detectorFilter (d, fs);
        }
        if (anyMs != wasMs) { for (auto& p : state) for (auto& b : p) for (auto& s : b) s = {}; wasMs = anyMs; }
    }

    double fs = 48000.0, smoothK = 0.1, detK = 0.01, outGain = 1.0;
    int channels = 2, chunkPos = 0;
    bool anyActive = false, anyMs = false, wasMs = false;
    Params target, cur;
    std::array<double, numBands> offset {};
    std::array<std::array<Sections, numBands>, 2> secs {};
    std::array<std::array<std::array<State, maxSections>, numBands>, 2> state {};
    std::array<BiquadCoeffs, numBands> detCoeffs {};
    std::array<bool, numBands> detActive {};
    std::array<std::array<State, 2>, numBands> detState {};
    std::array<std::array<double, 2>, numBands> ms {};
};
} // namespace xaza::dyq
