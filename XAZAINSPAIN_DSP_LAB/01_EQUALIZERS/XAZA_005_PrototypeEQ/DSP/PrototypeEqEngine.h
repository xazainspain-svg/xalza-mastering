// XAZA PROTOTYPE EQ (catalogue 005) - parametric mastering EQ with a choice of filter prototypes.
//
// 8 bands. Types: Bell, Low Shelf, High Shelf, Low Cut, High Cut, Band Pass, Notch, Tilt, All Pass.
// Cuts: prototype Butterworth, Bessel (-3 dB at f, maximally flat group delay), Chebyshev I
// (0.5 dB ripple, ripple edge at f) or Linkwitz-Riley (-6 dB at f, LP + HP sum = all-pass),
// order 1..8 (6..48 dB/oct; Linkwitz-Riley rounds odd orders up and uses bilinear sections so
// that its low-pass and high-pass stay exactly complementary). The analog low-pass poles are
// computed (Bessel: roots of the reverse Bessel polynomial, scaled to -3 dB at 1) and every
// pole pair becomes one magnitude-matched biquad (XazaDSP MatchedFilter). Shelves: order 1
// (6 dB/oct, no Q) or 2 (Q). Bell: matched, cut = exact inverse of the boost.
// Routing per band: Stereo, Left, Right, Mid or Side, applied in band order (the signal is
// converted between L/R and M/S only where the route changes). Minimum phase, latency 0.
// Coefficients are updated every 32 samples while a value glides (20 ms), so the output does
// not depend on the host block size.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::pte
{
using namespace xaza::dsp;

inline constexpr int numBands = 8, maxSections = 4, maxOrder = 8;
inline constexpr double minFreq = 10.0, maxFreq = 30000.0, chebyRippleDb = 0.5;

enum class BandType { Bell, LowShelf, HighShelf, LowCut, HighCut, BandPass, Notch, Tilt, AllPass };
enum class Proto { Butterworth, Bessel, Chebyshev, LinkwitzRiley };
enum class Route { Stereo, Left, Right, Mid, Side };

struct Band
{
    bool on = false;
    BandType type = BandType::Bell;
    double freq = 1000.0, gainDb = 0.0, q = 0.707;
    int order = 2;                     // cuts 1..8, shelves 1..2
    Proto proto = Proto::Butterworth;
    Route route = Route::Stereo;
};

struct Params
{
    std::array<Band, numBands> bands {};
    double outputDb = 0.0;
};

inline bool usesGain (BandType t) { return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf || t == BandType::Tilt; }
inline bool usesQ (BandType t, int order) { return t == BandType::Bell || t == BandType::BandPass || t == BandType::Notch || t == BandType::AllPass
                                                   || ((t == BandType::LowShelf || t == BandType::HighShelf) && order >= 2); }
inline bool isCut (BandType t) { return t == BandType::LowCut || t == BandType::HighCut; }

// ---------------------------------------------------------------------------------------------
// Analog low-pass prototypes (corner normalised to 1): pole pairs (w, Q) and an optional real pole.
struct PoleSet
{
    std::array<double, 4> w {}, q {};
    int pairs = 0;
    double real = 0.0;                 // > 0: first-order section with pole at -real
    double gain = 1.0;                 // overall passband gain (Chebyshev even orders)
};

inline PoleSet butterworth (int n)
{
    PoleSet s;
    for (int k = 1; k <= n / 2; ++k) { s.w[(size_t) s.pairs] = 1.0; s.q[(size_t) s.pairs++] = -1.0 / (2.0 * std::cos ((2.0 * k + n - 1.0) * pi / (2.0 * n))); }
    if (n % 2 == 1) s.real = 1.0;
    return s;
}

inline PoleSet chebyshev (int n, double rippleDb)
{
    PoleSet s;
    const double eps = std::sqrt (std::pow (10.0, rippleDb / 10.0) - 1.0), v = std::asinh (1.0 / eps) / n;
    for (int k = 1; k <= n / 2; ++k)
    {
        const double th = (2.0 * k - 1.0) * pi / (2.0 * n), sg = std::sinh (v) * std::sin (th), om = std::cosh (v) * std::cos (th);
        const double w = std::sqrt (sg * sg + om * om);
        s.w[(size_t) s.pairs] = w; s.q[(size_t) s.pairs++] = w / (2.0 * sg);
    }
    if (n % 2 == 1) s.real = std::sinh (v);
    else s.gain = 1.0 / std::sqrt (1.0 + eps * eps);   // passband between -ripple and 0 dB
    return s;
}

/** Bessel (Thomson) poles: roots of the reverse Bessel polynomial (Durand-Kerner), scaled so
    that |H(j1)| = -3.01 dB. Computed once per order. */
inline PoleSet bessel (int n)
{
    static const std::array<PoleSet, maxOrder + 1> table = []
    {
        std::array<PoleSet, maxOrder + 1> t {};
        for (int N = 1; N <= maxOrder; ++N)
        {
            std::vector<double> a ((size_t) N + 1);   // a[k] s^k
            auto fact = [] (int x) { double f = 1.0; for (int i = 2; i <= x; ++i) f *= i; return f; };
            for (int k = 0; k <= N; ++k) a[(size_t) k] = fact (2 * N - k) / (std::pow (2.0, N - k) * fact (k) * fact (N - k));
            std::vector<std::complex<double>> r ((size_t) N);
            for (int i = 0; i < N; ++i) r[(size_t) i] = std::pow (std::complex<double> (0.4, 0.9), i);
            auto poly = [&] (std::complex<double> s) { std::complex<double> y = a[(size_t) N]; for (int k = N - 1; k >= 0; --k) y = y * s + a[(size_t) k]; return y; };
            for (int it = 0; it < 500; ++it)
                for (int i = 0; i < N; ++i)
                {
                    std::complex<double> den = a[(size_t) N];
                    for (int j = 0; j < N; ++j) if (j != i) den *= r[(size_t) i] - r[(size_t) j];
                    r[(size_t) i] -= poly (r[(size_t) i]) / den;
                }
            auto mag2 = [&] (double W) { const auto y = poly ({ 0.0, W }); return a[0] * a[0] / std::norm (y); };
            double lo = 0.01, hi = 100.0;
            for (int it = 0; it < 200; ++it) { const double mid = std::sqrt (lo * hi); (mag2 (mid) > 0.5 ? lo : hi) = mid; }
            const double w3 = std::sqrt (lo * hi);
            PoleSet s;
            for (const auto& p : r)
            {
                const auto ps = p / w3;
                if (std::abs (p.imag()) < 1.0e-9) s.real = -ps.real();
                else if (p.imag() > 0.0) { const double w = std::abs (ps); s.w[(size_t) s.pairs] = w; s.q[(size_t) s.pairs++] = w / (-2.0 * ps.real()); }
            }
            t[(size_t) N] = s;
        }
        return t;
    }();
    return table[(size_t) std::clamp (n, 1, maxOrder)];
}

/** Linkwitz-Riley of even order n: Butterworth n/2 squared (two real poles merge into Q = 0.5). */
inline PoleSet linkwitzRiley (int n)
{
    const auto b = butterworth (std::max (1, n / 2));
    PoleSet s;
    for (int k = 0; k < b.pairs; ++k) for (int r = 0; r < 2; ++r) { s.w[(size_t) s.pairs] = 1.0; s.q[(size_t) s.pairs++] = b.q[(size_t) k]; }
    if (b.real > 0.0) { s.w[(size_t) s.pairs] = 1.0; s.q[(size_t) s.pairs++] = 0.5; }
    return s;
}

inline int effectiveOrder (const Band& b)
{
    const int n = std::clamp (b.order, 1, maxOrder);
    return b.proto == Proto::LinkwitzRiley ? std::min (maxOrder, n + (n % 2)) : n;
}

inline PoleSet poles (Proto p, int n)
{
    switch (p)
    {
        case Proto::Bessel:        return bessel (n);
        case Proto::Chebyshev:     return chebyshev (n, chebyRippleDb);
        case Proto::LinkwitzRiley: return linkwitzRiley (n);
        case Proto::Butterworth:   break;
    }
    return butterworth (n);
}

// ---------------------------------------------------------------------------------------------
struct Sections { std::array<BiquadCoeffs, maxSections> c {}; int count = 0; };

inline BiquadCoeffs matchedOr (const analog::Prototype& p, double fs, double fc, FilterType fb, double q, double g)
{
    BiquadCoeffs c;
    if (designMatched (p, fs, fc, c)) return c;
    return designBiquad (fb, fs, fc, q, g);
}

inline double clampF (double f, double fs) { return std::clamp (f, minFreq, std::min (maxFreq, 0.49 * fs)); }

inline void designBand (const Band& b, double fs, Sections& out)
{
    out.count = 0;
    if (! b.on) return;
    const double f = clampF (b.freq, fs), q = std::clamp (b.q, 0.1, 30.0), g = b.gainDb;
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
        case BandType::LowShelf:
        case BandType::HighShelf:
        {
            if (flat) return;
            const bool low = b.type == BandType::LowShelf;
            if (b.order <= 1)
            {
                const double sg = std::sqrt (dbToGain (g));   // pole / zero at 1/sqrt(G), sqrt(G): half the gain at f
                const analog::Prototype p = low ? analog::Prototype { 0.0, 1.0, sg, 0.0, 1.0, 1.0 / sg }
                                                : analog::Prototype { 0.0, sg, 1.0, 0.0, 1.0 / sg, 1.0 };
                BiquadCoeffs c;
                if (designMatched (p, fs, f, c)) add (c);
                return;
            }
            add (matchedOr (low ? analog::lowShelf (g, q) : analog::highShelf (g, q), fs, f, low ? FilterType::LowShelf : FilterType::HighShelf, q, g));
            return;
        }
        case BandType::LowCut:
        case BandType::HighCut:
        {
            const bool hp = b.type == BandType::LowCut;
            const auto ps = poles (b.proto, effectiveOrder (b));
            const double ny = 0.495 * fs;
            for (int k = 0; k < ps.pairs; ++k)
            {
                const double fk = std::min (ny, hp ? f / ps.w[(size_t) k] : f * ps.w[(size_t) k]), qk = ps.q[(size_t) k];
                // Linkwitz-Riley: bilinear sections (pre-warped at f), so LP and HP stay exactly complementary
                if (b.proto == Proto::LinkwitzRiley) add (designBiquad (hp ? FilterType::HighPass : FilterType::LowPass, fs, fk, qk));
                else add (matchedOr (hp ? analog::highPass2 (qk) : analog::lowPass2 (qk), fs, fk, hp ? FilterType::HighPass : FilterType::LowPass, qk, 0.0));
            }
            if (ps.real > 0.0)
            {
                const double fk = std::min (ny, hp ? f / ps.real : f * ps.real);
                add (matchedOr (hp ? analog::highPass1() : analog::lowPass1(), fs, fk, hp ? FilterType::HighPass1 : FilterType::LowPass1, 0.707, 0.0));
            }
            if (! exactlyEqual (ps.gain, 1.0) && out.count > 0) { auto& c = out.c[0]; c.b0 *= ps.gain; c.b1 *= ps.gain; c.b2 *= ps.gain; }
            return;
        }
        case BandType::BandPass: add (matchedOr (analog::bandPass2 (q), fs, f, FilterType::BandPass, q, 0.0)); return;
        case BandType::Notch:    add (designBiquad (FilterType::Notch, fs, f, q)); return;      // exact null at f
        case BandType::AllPass:  add (designBiquad (FilterType::AllPass, fs, f, q)); return;    // exactly 0 dB
        case BandType::Tilt:     if (! flat) add (matchedOr (analog::tilt1 (g), fs, f, FilterType::Tilt1, 0.707, g)); return;
    }
}

/** Response of one band (complex). */
inline std::complex<double> bandResponse (const Band& b, double fs, double f)
{
    Sections s; designBand (b, fs, s);
    std::complex<double> h { 1.0, 0.0 };
    for (int k = 0; k < s.count; ++k) h *= s.c[(size_t) k].response (f, fs);
    return h;
}

/** Curve of the bands that act on `view` (Stereo bands always; plus bands routed to `view`). */
inline double responseDb (const Params& p, double fs, double f, Route view = Route::Stereo)
{
    std::complex<double> h { 1.0, 0.0 };
    for (const auto& b : p.bands)
        if (b.on && (b.route == Route::Stereo || b.route == view)) h *= bandResponse (b, fs, f);
    return gainToDb (std::abs (h)) + p.outputDb;
}

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }; };

// ---------------------------------------------------------------------------------------------
class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        (void) bessel (1);   // build the Bessel table outside the audio thread
        reset();
    }

    void reset()
    {
        for (auto& b : state) for (auto& c : b) for (auto& s : c) s = {};
        chunkPos = 0;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; outGain = dbToGain (p.outputDb); design(); }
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
                bool ms = false;
                for (int b = 0; b < numBands; ++b)
                {
                    if (secs[(size_t) b].count == 0) continue;
                    if (needMs[(size_t) b] != ms) { const double x = a, y = c; if (ms) { a = x + y; c = x - y; } else { a = 0.5 * (x + y); c = 0.5 * (x - y); } ms = ! ms; }
                    switch (cur.bands[(size_t) b].route)
                    {
                        case Route::Stereo: a = run (b, 0, a); if (channels > 1) c = run (b, 1, c); break;
                        case Route::Left:
                        case Route::Mid:    a = run (b, 0, a); break;
                        case Route::Right:
                        case Route::Side:   c = run (b, 1, c); break;
                    }
                }
                if (ms) { const double x = a, y = c; a = x + y; c = x - y; }
            }
            a *= outGain; c *= outGain;
            ch[0][i] = (float) a;
            pkOut = std::max (pkOut, (float) std::abs (a));
            if (channels > 1) { ch[1][i] = (float) c; pkOut = std::max (pkOut, (float) std::abs (c)); }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    using State = std::array<double, 2>;

    double run (int b, int k, double x)
    {
        const auto& sec = secs[(size_t) b];
        for (int s = 0; s < sec.count; ++s)
        {
            const auto& c = sec.c[(size_t) s];
            auto& z = state[(size_t) b][(size_t) k][(size_t) s];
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
        for (int b = 0; b < numBands; ++b)
        {
            auto& c = cur.bands[(size_t) b];
            const auto& t = target.bands[(size_t) b];
            if (c.on != t.on || c.type != t.type || c.order != t.order || c.proto != t.proto || c.route != t.route)
            {
                if (c.type != t.type || c.order != t.order || c.proto != t.proto || c.route != t.route)
                    for (auto& s : state[(size_t) b]) s = {};
                c.on = t.on; c.type = t.type; c.order = t.order; c.proto = t.proto; c.route = t.route;
                moved = true;
            }
            c.freq = approach (c.freq, t.freq, smoothK, true, moved);
            c.q = approach (c.q, t.q, smoothK, true, moved);
            c.gainDb = approach (c.gainDb, t.gainDb, smoothK, false, moved);
        }
        if (! exactlyEqual (cur.outputDb, target.outputDb)) cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved);
        outGain = dbToGain (cur.outputDb);
        if (moved) design();
    }

    void design()
    {
        anyActive = false;
        bool ms = false;
        for (int b = 0; b < numBands; ++b)
        {
            auto& d = cur.bands[(size_t) b];
            const bool skip = channels == 1 && (d.route == Route::Right || d.route == Route::Side);
            if (skip) secs[(size_t) b].count = 0;
            else designBand (d, fs, secs[(size_t) b]);
            if (secs[(size_t) b].count == 0) continue;
            anyActive = true;
            // domain of this band: L/R and M/S routes fix it, Stereo bands keep the current one
            bool want = ms;
            if (channels > 1 && (d.route == Route::Mid || d.route == Route::Side)) want = true;
            if (d.route == Route::Left || d.route == Route::Right) want = false;
            if (want != needMs[(size_t) b]) { for (auto& s : state[(size_t) b]) s = {}; needMs[(size_t) b] = want; }
            ms = want;
        }
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0;
    int channels = 2, chunkPos = 0;
    bool anyActive = false;
    Params target, cur;
    std::array<Sections, numBands> secs {};
    std::array<bool, numBands> needMs {};
    std::array<std::array<std::array<State, maxSections>, 2>, numBands> state {};
};
} // namespace xaza::pte
