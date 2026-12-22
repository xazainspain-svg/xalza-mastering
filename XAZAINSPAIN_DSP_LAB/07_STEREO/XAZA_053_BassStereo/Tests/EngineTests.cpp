// XAZA BASS STEREO - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/BassStereoEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::bst;

namespace
{
constexpr double fs = 48000.0;
struct Stereo { std::vector<float> l, r; };

/** Tone at f: mid amplitude am, side amplitude as (L = M + S, R = M - S). */
Stereo tone (double f, double am, double as, double seconds = 1.5)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) { const double v = std::sin (twoPi * f * i / fs); s.l[(size_t) i] = (float) ((am + as) * v); s.r[(size_t) i] = (float) ((am - as) * v); }
    return s;
}

Stereo noise (double seconds, unsigned long long seed = 4)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = (float) (0.2 * u()); s.r[(size_t) i] = (float) (0.2 * u()); }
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

/** Amplitude of the component at f in x over the last 0.5 s (correlation with sin/cos). */
double amp (const std::vector<float>& x, double f)
{
    const int n = (int) x.size(), m = (int) (0.5 * fs);
    double c = 0, s = 0;
    for (int i = n - m; i < n; ++i) { c += x[(size_t) i] * std::cos (twoPi * f * i / fs); s += x[(size_t) i] * std::sin (twoPi * f * i / fs); }
    return 2.0 * std::sqrt (c * c + s * s) / m;
}

double sideDb (const Stereo& o, double f, double ref)
{
    std::vector<float> s (o.l.size()); for (size_t i = 0; i < s.size(); ++i) s[i] = 0.5f * (o.l[i] - o.r[i]);
    return gainToDb (amp (s, f) / ref, -200.0);
}
double midDb (const Stereo& o, double f, double ref)
{
    std::vector<float> m (o.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (o.l[i] + o.r[i]);
    return gainToDb (amp (m, f) / ref, -200.0);
}
} // namespace

TEST_CASE ("All widths 100 %: flat magnitude on mid and side", "[neutral]")
{
    Params p; p.width = { 1.0, 1.0, 1.0, 1.0 };
    double worst = 0.0;
    for (double f : { 20.0, 40.0, 60.0, 100.0, 150.0, 250.0, 400.0, 1000.0, 5000.0, 15000.0 })
    {
        auto x = tone (f, 0.3, 0.2); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        const double dm = midDb (x, f, 0.3), ds = sideDb (x, f, 0.2);
        worst = std::max ({ worst, std::abs (dm), std::abs (ds) });
    }
    std::printf ("neutral: worst mid/side magnitude deviation %.5f dB (20 Hz .. 15 kHz)\n", worst);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Width 0 below f1: side removed below the crossover, untouched well above, mid unchanged", "[mono]")
{
    Params p; p.width = { 0.0, 1.0, 1.0, 1.0 }; p.crossoverHz = { 80.0, 300.0, 1000.0 };
    struct Row { double f, maxDb, minDb; };
    for (auto r : { Row { 20.0, -36.0, -200.0 }, Row { 27.0, -30.0, -200.0 }, Row { 40.0, -20.0, -200.0 }, Row { 80.0, -5.0, -7.0 }, Row { 320.0, 0.05, -0.05 }, Row { 2000.0, 0.01, -0.01 } })
    {
        auto x = tone (r.f, 0.3, 0.2, 3.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        const double ds = sideDb (x, r.f, 0.2), dm = midDb (x, r.f, 0.3);
        std::printf ("width 0 (f1 80 Hz) at %6.0f Hz: side %+8.2f dB, mid %+.4f dB\n", r.f, ds, dm);
        REQUIRE (ds <= r.maxDb); REQUIRE (ds >= r.minDb);
        REQUIRE (std::abs (dm) < 0.01);
    }
}

TEST_CASE ("Width 200 % doubles the side in its band; band widths are independent", "[wide]")
{
    Params p; p.width = { 2.0, 1.0, 0.5, 1.0 }; p.crossoverHz = { 60.0, 150.0, 2000.0 };   // band 3 is 150 Hz .. 2 kHz (wide: skirts do not overlap at its centre)
    auto x = tone (25.0, 0.2, 0.1, 3.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
    const double lowS = sideDb (x, 25.0, 0.1);
    auto y = tone (550.0, 0.2, 0.1, 3.0); Engine e2; e2.prepare (fs, 2); e2.snapParams (p); run (e2, y);
    const double midBandS = sideDb (y, 550.0, 0.1);
    auto z = tone (16000.0, 0.2, 0.1, 3.0); Engine e3; e3.prepare (fs, 2); e3.snapParams (p); run (e3, z);
    const double topS = sideDb (z, 16000.0, 0.1);
    std::printf ("width 200 %% at 25 Hz: side %+.3f dB; width 50 %% band at 550 Hz: %+.3f dB; top band 16 kHz: %+.4f dB\n", lowS, midBandS, topS);
    REQUIRE (std::abs (lowS - 6.02) < 0.15);
    REQUIRE (std::abs (midBandS + 6.02) < 0.15);
    REQUIRE (std::abs (topS) < 0.01);
}

TEST_CASE ("Correlation and side/mid meters", "[meters]")
{
    Params p; p.width = { 1.0, 1.0, 1.0, 1.0 };
    auto check = [&] (double am, double as, double f, int band, const char* what)
    {
        auto x = tone (f, am, as, 2.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        const float c = e.correlation[(size_t) band].load(), sm = e.sideToMidDb[(size_t) band].load();
        std::printf ("%s at %.0f Hz (band %d): correlation %+.4f, side/mid %+.2f dB\n", what, f, band, c, sm);
        return std::pair<float, float> { c, sm };
    };
    REQUIRE (check (0.3, 0.0, 30.0, 0, "mono").first > 0.999f);
    REQUIRE (check (0.0, 0.3, 30.0, 0, "anti-phase").first < -0.999f);
    const auto h = check (0.3, 0.15, 1000.0, 3, "side -6 dB");
    REQUIRE (std::abs (h.second + 6.02f) < 0.1f);
    REQUIRE (std::abs (h.first - 0.6f) < 0.01f);   // (1 - 0.25) / (1 + 0.25)
}

TEST_CASE ("Block size independence, listen side, mono layout, NaN", "[misc]")
{
    Params p;
    auto ref = noise (1.0); { Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, ref, 512); }
    for (int b : { 1, 37, 4096 })
    {
        auto x = noise (1.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x, b);
        double err = 0; for (size_t i = 0; i < x.l.size(); ++i) err = std::max ({ err, (double) std::abs (x.l[i] - ref.l[i]), (double) std::abs (x.r[i] - ref.r[i]) });
        std::printf ("block %d: max difference %.3g\n", b, err);
        REQUIRE (err == 0.0);
    }
    { Params q = p; q.listen = Listen::Side; auto x = tone (1000.0, 0.3, 0.0); Engine e; e.prepare (fs, 2); e.snapParams (q); run (e, x);
      std::printf ("listen side with a mono tone: %.1f dB\n", gainToDb (amp (x.l, 1000.0) / 0.3, -200.0)); REQUIRE (amp (x.l, 1000.0) < 1e-6); }
    { auto x = noise (0.5); const auto in = x.l; Engine e; e.prepare (fs, 1); e.snapParams (p); float* ch[1] = { x.l.data() }; e.process (ch, (int) x.l.size());
      for (size_t i = 0; i < in.size(); ++i) REQUIRE (x.l[i] == in[i]); }
    { auto x = noise (0.2); x.l[100] = std::numeric_limits<float>::quiet_NaN(); x.r[300] = -std::numeric_limits<float>::infinity();
      Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
      for (size_t i = 0; i < x.l.size(); ++i) { REQUIRE (std::isfinite (x.l[i])); REQUIRE (std::isfinite (x.r[i])); } }
}
