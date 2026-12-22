// XAZA TONE EQ (catalogue 006) - four-band musical tone EQ for mastering, with curve styles and
// loudness-neutral auto gain.
//
// Bands: Low (shelf or bell), Low Mid (bell), High Mid (bell), High (shelf or bell).
// Width in octaves (bells; Q = sqrt(2^N) / (2^N - 1)). Style per band:
//   Clean     bell with constant Q; shelf 12 dB/oct, Q 0.707
//   Broad     bell whose Q grows with |gain| (proportional Q: 0.4x the Q at 0 dB, 1x at 12 dB);
//             shelf 6 dB/oct (first order)
//   Contour   bell with constant Q; shelf 12 dB/oct, Q 1.0 (a small opposite bump past the corner)
// Route per band: Stereo, Mid or Side. Auto gain: the output gain cancels the curve's change of
// pink-noise power (mean of |H|^2 over 1/6-octave points from 20 Hz to 20 kHz, Mid and Side
// averaged), so A/B comparisons are at matched level. Minimum phase (magnitude-matched biquads),
// latency 0, values glide over 20 ms, coefficients every 32 samples (block-size independent).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>

namespace xaza::tne
{
using namespace xaza::dsp;

inline constexpr int numBands = 4;
enum Bands { Low, LowMid, HighMid, High };
enum class Shape { Bell, Shelf };
enum class Style { Clean, Broad, Contour };
enum class Route { Stereo, Mid, Side };

struct Band
{
    bool on = true;
    Shape shape = Shape::Bell;          // Low / High only; mids are always bells
    double freq = 1000.0, gainDb = 0.0, widthOct = 1.5;
    Style style = Style::Clean;
    Route route = Route::Stereo;
};

struct Params
{
    std::array<Band, numBands> bands {};
    bool autoGain = true;
    double outputDb = 0.0;
};

/** Frequency ranges of the four bands. */
inline constexpr double bandMin[numBands] = { 20.0, 80.0, 600.0, 2000.0 }, bandMax[numBands] = { 600.0, 2500.0, 10000.0, 30000.0 };

inline double widthToQ (double oct) { const double n = std::pow (2.0, std::clamp (oct, 0.2, 5.0)); return std::sqrt (n) / (n - 1.0); }
inline bool isShelf (int idx, const Band& b) { return (idx == Low || idx == High) && b.shape == Shape::Shelf; }

/** Q actually used by a bell (Broad: proportional to |gain|). */
inline double effectiveQ (const Band& b)
{
    const double q = widthToQ (b.widthOct);
    return b.style == Style::Broad ? q * (0.4 + 0.6 * std::min (1.0, std::abs (b.gainDb) / 12.0)) : q;
}

inline BiquadCoeffs matchedOr (const analog::Prototype& p, double fs, double fc, FilterType fb, double q, double g)
{
    BiquadCoeffs c;
    if (designMatched (p, fs, fc, c)) return c;
    return designBiquad (fb, fs, fc, q, g);
}

/** One section per band; returns false for a flat band. */
inline bool designBand (int idx, const Band& b, double fs, BiquadCoeffs& out)
{
    const double g = std::clamp (b.gainDb, -12.0, 12.0);
    if (! b.on || std::abs (g) < 1.0e-9) return false;
    const double f = std::clamp (b.freq, bandMin[idx], std::min (bandMax[idx], 0.49 * fs));
    if (isShelf (idx, b))
    {
        const bool low = idx == Low;
        if (b.style == Style::Broad)
        {
            const double sg = std::sqrt (dbToGain (g));   // first order: half the gain at f
            const analog::Prototype p = low ? analog::Prototype { 0.0, 1.0, sg, 0.0, 1.0, 1.0 / sg } : analog::Prototype { 0.0, sg, 1.0, 0.0, 1.0 / sg, 1.0 };
            if (designMatched (p, fs, f, out)) return true;
            out = designBiquad (low ? FilterType::LowShelf : FilterType::HighShelf, fs, f, 0.5, g);
            return true;
        }
        const double q = b.style == Style::Contour ? 1.0 : 0.7071067811865476;
        out = matchedOr (low ? analog::lowShelf (g, q) : analog::highShelf (g, q), fs, f, low ? FilterType::LowShelf : FilterType::HighShelf, q, g);
        return true;
    }
    const double q = effectiveQ (b);
    if (g > 0.0) { out = matchedOr (analog::bell (g, q), fs, f, FilterType::Bell, q, g); return true; }
    const auto c = matchedOr (analog::bell (-g, q), fs, f, FilterType::Bell, q, -g);   // cut = exact inverse of the boost
    const BiquadCoeffs inv { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 };
    out = inv.isStable() ? inv : designBiquad (FilterType::Bell, fs, f, q, g);
    return true;
}

inline bool onPath (const Band& b, int path) { return b.route == Route::Stereo || (path == 0 ? b.route == Route::Mid : b.route == Route::Side); }

/** Curve (dB) of the bands on path 0 = Mid (or L/R when nothing is routed), 1 = Side; no output gain. */
inline double curveDb (const Params& p, double fs, double f, int path = 0)
{
    std::complex<double> h { 1.0, 0.0 };
    for (int i = 0; i < numBands; ++i)
    {
        const auto& b = p.bands[(size_t) i];
        BiquadCoeffs c;
        if (onPath (b, path) && designBand (i, b, fs, c)) h *= c.response (f, fs);
    }
    return gainToDb (std::abs (h));
}

/** Auto-gain compensation (dB) from designed sections: minus the change of pink-noise power
    (mean |H|^2 over 1/6-octave points, 20 Hz to 20 kHz; Mid and Side paths averaged). */
inline double autoGainFrom (const std::array<BiquadCoeffs, numBands>& c, const std::array<bool, numBands>& act,
                            const std::array<Route, numBands>& rt, double fs)
{
    bool routed = false;
    for (int b = 0; b < numBands; ++b) routed = routed || (act[(size_t) b] && rt[(size_t) b] != Route::Stereo);
    double acc = 0.0; int n = 0;
    const double top = std::min (20000.0, 0.45 * fs);
    for (int path = 0; path < (routed ? 2 : 1); ++path)
        for (double f = 20.0; f <= top; f *= 1.122462048309373)   // 1/6 octave
        {
            double h2 = 1.0;
            for (int b = 0; b < numBands; ++b)
                if (act[(size_t) b] && (rt[(size_t) b] == Route::Stereo || rt[(size_t) b] == (path == 0 ? Route::Mid : Route::Side)))
                    h2 *= std::norm (c[(size_t) b].response (f, fs));
            acc += h2; ++n;
        }
    return n > 0 ? -powerToDb (acc / n) : 0.0;
}

inline double autoGainDb (const Params& p, double fs)
{
    std::array<BiquadCoeffs, numBands> c {}; std::array<bool, numBands> a {}; std::array<Route, numBands> r {};
    for (int b = 0; b < numBands; ++b) { a[(size_t) b] = designBand (b, p.bands[(size_t) b], fs, c[(size_t) b]); r[(size_t) b] = p.bands[(size_t) b].route; }
    return autoGainFrom (c, a, r, fs);
}

inline double totalOutputDb (const Params& p, double fs) { return p.outputDb + (p.autoGain ? autoGainDb (p, fs) : 0.0); }

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, autoGainDb { 0.0f }; };

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        reset();
    }

    void reset()
    {
        for (auto& b : state) for (auto& s : b) s = {};
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; design(); outDb = agDb * (cur.autoGain ? 1.0 : 0.0) + cur.outputDb; outGain = dbToGain (outDb); }
    int latency() const noexcept { return 0; }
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
            pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
            double a = l, c = r;
            if (anyActive)
            {
                if (anyMs && channels > 1)
                {
                    double m = 0.5 * (l + r), s = 0.5 * (l - r);
                    for (int b = 0; b < numBands; ++b)
                    {
                        if (! active[(size_t) b]) continue;
                        const auto rt = cur.bands[(size_t) b].route;
                        if (rt != Route::Side) m = run (b, 0, m);
                        if (rt != Route::Mid) s = run (b, 1, s);
                    }
                    a = m + s; c = m - s;
                }
                else
                    for (int b = 0; b < numBands; ++b)
                    {
                        if (! active[(size_t) b] || (channels == 1 && cur.bands[(size_t) b].route == Route::Side)) continue;
                        a = run (b, 0, a);
                        if (channels > 1) c = run (b, 1, c);
                    }
            }
            a *= outGain; c *= outGain;
            ch[0][i] = (float) a;
            pkOut = std::max (pkOut, (float) std::abs (a));
            if (channels > 1) { ch[1][i] = (float) c; pkOut = std::max (pkOut, (float) std::abs (c)); }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
        meters.autoGainDb.store ((float) agDb, std::memory_order_relaxed);
    }

private:
    using State = std::array<double, 2>;

    double run (int b, int k, double x)
    {
        const auto& c = coeffs[(size_t) b];
        auto& z = state[(size_t) b][(size_t) k];
        const double y = c.b0 * x + z[0];
        z[0] = c.b1 * x - c.a1 * y + z[1];
        z[1] = c.b2 * x - c.a2 * y;
        return y;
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
            if (c.on != t.on || c.shape != t.shape || c.style != t.style || c.route != t.route)
            {
                if (c.shape != t.shape || c.route != t.route) state[(size_t) b] = {};
                c.on = t.on; c.shape = t.shape; c.style = t.style; c.route = t.route;
                moved = true;
            }
            c.freq = approach (c.freq, t.freq, smoothK, true, moved);
            c.widthOct = approach (c.widthOct, t.widthOct, smoothK, false, moved);
            c.gainDb = approach (c.gainDb, t.gainDb, smoothK, false, moved);
        }
        if (cur.autoGain != target.autoGain) { cur.autoGain = target.autoGain; moved = true; }
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved);
        if (moved) design();
        // output gain glides to its target (auto gain switches without a jump)
        bool dummy = false;
        outDb = approach (outDb, agDb * (cur.autoGain ? 1.0 : 0.0) + cur.outputDb, smoothK, false, dummy);
        outGain = dbToGain (outDb);
    }

    void design()
    {
        anyActive = anyMs = false;
        for (int b = 0; b < numBands; ++b)
        {
            active[(size_t) b] = designBand (b, cur.bands[(size_t) b], fs, coeffs[(size_t) b]);
            anyActive = anyActive || active[(size_t) b];
            anyMs = anyMs || (active[(size_t) b] && cur.bands[(size_t) b].route != Route::Stereo);
        }
        if (anyMs != wasMs) { reset(); wasMs = anyMs; }
        std::array<Route, numBands> rt {};
        for (int b = 0; b < numBands; ++b) rt[(size_t) b] = cur.bands[(size_t) b].route;
        agDb = autoGainFrom (coeffs, active, rt, fs);
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0, outDb = 0.0, agDb = 0.0;
    int channels = 2, chunkPos = 0;
    bool anyActive = false, anyMs = false, wasMs = false;
    Params target, cur;
    std::array<BiquadCoeffs, numBands> coeffs {};
    std::array<bool, numBands> active {};
    std::array<std::array<State, 2>, numBands> state {};
};
} // namespace xaza::tne
