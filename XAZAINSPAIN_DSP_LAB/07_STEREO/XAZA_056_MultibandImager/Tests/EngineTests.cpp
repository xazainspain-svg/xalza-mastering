// XAZA MULTIBAND IMAGER - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultibandImagerEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::mbi;

namespace
{
constexpr double fs = 48000.0;
struct Stereo { std::vector<float> l, r; };

Stereo tone (double f, double am, double as, double seconds = 1.5)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) { const double v = std::sin (twoPi * f * i / fs); s.l[(size_t) i] = (float) ((am + as) * v); s.r[(size_t) i] = (float) ((am - as) * v); }
    return s;
}

Stereo noise (double seconds, double sideGain, unsigned long long seed = 8)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i) { const double m = 0.3 * (u() + u()), sd = sideGain * 0.3 * (u() + u()); s.l[(size_t) i] = (float) (m + sd); s.r[(size_t) i] = (float) (m - sd); }
    return s;
}

void run (Engine& e, Stereo& s, int block = 512)
{
    for (int pos = 0; pos < (int) s.l.size(); pos += block)
    {
        const int n = std::min (block, (int) s.l.size() - pos);
        float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
        e.process (ch, n);
    }
}

/** Amplitude at f over a whole number of periods (>= 0.5 s) at the end of x. */
double amp (const std::vector<double>& x, double f)
{
    const int n = (int) x.size(), m = (int) std::lround (std::ceil (0.5 * f) * fs / f);
    double c = 0, s = 0;
    for (int i = n - m; i < n; ++i) { c += x[(size_t) i] * std::cos (twoPi * f * i / fs); s += x[(size_t) i] * std::sin (twoPi * f * i / fs); }
    return 2.0 * std::sqrt (c * c + s * s) / m;
}
std::vector<double> mid (const Stereo& o) { std::vector<double> v (o.l.size()); for (size_t i = 0; i < v.size(); ++i) v[i] = 0.5 * ((double) o.l[i] + o.r[i]); return v; }
std::vector<double> side (const Stereo& o) { std::vector<double> v (o.l.size()); for (size_t i = 0; i < v.size(); ++i) v[i] = 0.5 * ((double) o.l[i] - o.r[i]); return v; }
} // namespace

TEST_CASE ("Neutral (widths 100 %, widen 0): mid and side magnitude flat", "[neutral]")
{
    Params p; p.widen = { 0, 0, 0, 0 };
    double worst = 0;
    for (double f : { 30.0, 120.0, 400.0, 800.0, 2000.0, 5000.0, 12000.0 })
    {
        auto x = tone (f, 0.3, 0.15); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        worst = std::max ({ worst, std::abs (gainToDb (amp (mid (x), f) / 0.3)), std::abs (gainToDb (amp (side (x), f) / 0.15)) });
    }
    std::printf ("neutral: worst mid/side deviation %.5f dB\n", worst);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Mono sum magnitude unchanged with any width / widen", "[mono]")
{
    Params p; p.width = { 0.0, 2.0, 0.5, 1.5 }; p.widen = { 1.0, 1.0, 1.0, 1.0 };
    double worst = 0;
    for (double f : { 30.0, 120.0, 400.0, 800.0, 2000.0, 5000.0, 12000.0 })
    {
        auto x = tone (f, 0.3, 0.15); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        worst = std::max (worst, std::abs (gainToDb (amp (mid (x), f) / 0.3)));
    }
    std::printf ("mono sum (all widen 100 %%, widths 0/200/50/150 %%): worst deviation %.5f dB\n", worst);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Bands are independent: width and widen act only in their band", "[bands]")
{
    Params p; p.width = { 0.0, 1.0, 1.0, 2.0 }; p.widen = { 0.0, 0.0, 0.0, 0.0 };
    struct Row { double f, expectDb, tol; };   // tol 0: expectDb is an upper limit
    for (auto r : { Row { 25.0, -30.0, 0.0 }, Row { 400.0, 0.0, 0.1 }, Row { 16000.0, 6.02, 0.15 } })
    {
        auto x = tone (r.f, 0.2, 0.1, 3.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        const double d = gainToDb (amp (side (x), r.f) / 0.1, -200.0);
        std::printf ("side at %5.0f Hz: %+.2f dB\n", r.f, d);
        if (r.tol > 0.0) REQUIRE (std::abs (d - r.expectDb) < r.tol); else REQUIRE (d < r.expectDb);
    }
    // widen only band 3 (800 Hz .. 5 kHz) on mono noise: band meters
    Params q; q.widen = { 0.0, 0.0, 1.0, 0.0 };
    auto x = noise (3.0, 0.0); Engine e; e.prepare (fs, 2); e.snapParams (q); run (e, x);
    std::printf ("mono noise, widen band 3 only: band correlation %+.3f %+.3f %+.3f %+.3f, overall %+.3f\n",
                 e.correlation[0].load(), e.correlation[1].load(), e.correlation[2].load(), e.correlation[3].load(), e.outCorrelation.load());
    REQUIRE (e.correlation[0].load() > 0.999f); REQUIRE (e.correlation[1].load() > 0.999f); REQUIRE (e.correlation[3].load() > 0.999f);
    REQUIRE (e.correlation[2].load() < 0.2f);
}

TEST_CASE ("Block size independence, mono layout, NaN", "[misc]")
{
    Params p;
    auto ref = noise (1.0, 0.3); { Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, ref, 512); }
    for (int b : { 1, 37, 4096 })
    {
        auto x = noise (1.0, 0.3); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x, b);
        double err = 0; for (size_t i = 0; i < x.l.size(); ++i) err = std::max (err, (double) std::abs (x.l[i] - ref.l[i]));
        std::printf ("block %d: max difference %.3g\n", b, err);
        REQUIRE (err == 0.0);
    }
    { auto x = noise (0.5, 0.0); const auto in = x.l; Engine e; e.prepare (fs, 1); e.snapParams (p); float* ch[1] = { x.l.data() }; e.process (ch, (int) x.l.size());
      for (size_t i = 0; i < in.size(); ++i) REQUIRE (x.l[i] == in[i]); }
    { auto x = noise (0.2, 0.3); x.l[100] = std::numeric_limits<float>::quiet_NaN(); x.r[300] = std::numeric_limits<float>::infinity();
      Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
      for (size_t i = 0; i < x.l.size(); ++i) { REQUIRE (std::isfinite (x.l[i])); REQUIRE (std::isfinite (x.r[i])); } }
}
