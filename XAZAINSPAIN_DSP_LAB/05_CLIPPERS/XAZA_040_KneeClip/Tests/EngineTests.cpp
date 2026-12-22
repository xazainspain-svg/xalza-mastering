// XAZA KNEE CLIP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/KneeClipEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::knc;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { const auto [a, b] = gen (i); l[i] = (float) a; r[i] = (float) b; }
    for (size_t s = 0; s < n; s += (size_t) block) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) block, n - s)); }
    return { l, r };
}

Gen sine (double hz, double dbfs) { const double a = dbToGain (dbfs); return [=] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / fs); return std::pair<double, double> { v, v }; }; }

double levelAt (const std::vector<float>& y, double f)
{
    const size_t n = y.size() / 2, s0 = y.size() - n;
    std::complex<double> a {}; double wsum = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = twoPi * (double) i / (double) (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a += w * (double) y[s0 + i] * std::polar (1.0, -twoPi * f / fs * (double) (s0 + i)); wsum += w;
    }
    return gainToDb (std::max (2.0 * std::abs (a) / wsum, 1.0e-15));
}

int latency() { Engine e; e.prepare (fs, 512, 2); return e.latency(); }
} // namespace

double peakOf (const std::vector<float>& y) { double m = 0; for (size_t i = y.size() / 2; i < y.size(); ++i) m = std::max (m, (double) std::abs (y[i])); return m; }
double hDbc (const std::vector<float>& y, double f0, int h) { return levelAt (y, f0 * h) - levelAt (y, f0); }

TEST_CASE ("Mix 0: output = input delayed by the latency, bit-exact", "[neutral]")
{
    const int L = latency();
    std::printf ("[neutral] latency %d samples @48k\n", L);
    auto noise = [] (size_t i) { unsigned s = (unsigned) i * 2654435761u; s ^= s >> 13; s *= 1274126177u; const double v = ((double) (s >> 8) / 16777216.0 - 0.5) * 1.6; return std::pair<double, double> { v, -v }; };
    Params p; p.inputDb = 18.0; p.mix = 0.0; p.colourDb = 6.0;
    const auto [l, r] = run (p, 20000, noise);
    for (size_t i = (size_t) L; i < l.size(); ++i) { REQUIRE (l[i] == (float) noise (i - (size_t) L).first); REQUIRE (r[i] == (float) noise (i - (size_t) L).second); }
}

TEST_CASE ("Antiderivative matches the knee curve (numerical derivative)", "[curves]")
{
    double worst = 0.0;
    for (double knee : { 0.0, 0.3, 1.0 })
        for (double asym : { 0.0, 1.0 })
        {
            Params p; p.knee = knee; p.asym = asym; p.ceilingDb = -3.0;
            const auto c = curveFor (p);
            for (double u = -3.0; u <= 3.0; u += 0.0137)
            {
                const double h = 1.0e-6, d = (c.a (u + h) - c.a (u - h)) / (2 * h);
                worst = std::max (worst, std::abs (d - c.f (u)));
                REQUIRE (std::abs (c.f (u)) <= std::max (c.cp, c.cn) + 1e-12);
            }
        }
    std::printf ("[curves] worst |A' - f| = %.2e\n", worst);
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Linear below the knee: gain = Input, flat with any Colour", "[linear]")
{
    double worst = 0.0;
    for (double col : { -6.0, 0.0, 6.0 })
        for (double f : { 100.0, 1000.0, 3000.0, 10000.0 })
        {
            Params p; p.inputDb = 6.0; p.colourDb = col;
            const auto [l, r] = run (p, 48000, sine (f, -40.0));
            worst = std::max (worst, std::abs (levelAt (l, f) - (-34.0)));
        }
    std::printf ("[linear] worst deviation from +6 dB: %.4f dB\n", worst);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Ceiling holds; hard knee is clean below the ceiling, soft knee is not", "[ceiling]")
{
    Params p; p.inputDb = 18.0; p.ceilingDb = -6.0;
    for (bool guard : { true, false })
        for (double knee : { 0.0, 1.0 })
        {
            p.knee = knee; p.guard = guard;
            const auto [l, r] = run (p, 48000, sine (1000.0, 0.0));
            const double pk = peakOf (l);
            std::printf ("[ceiling] guard %s knee %.0f %%: 1 kHz 0 dBFS +18 into -6 dBFS ceiling -> sample peak %.4f dBFS\n", guard ? "on " : "off", knee * 100, gainToDb (pk));
            if (guard) REQUIRE (pk <= dbToGain (-6.0) * (1.0 + 1.0e-6));
        }
    Params q; q.knee = 0.0;
    const auto a = run (q, 48000, sine (1000.0, -1.0)).first;
    q.knee = 1.0;
    const auto b = run (q, 48000, sine (1000.0, -1.0)).first;
    std::printf ("[ceiling] 1 kHz -1 dBFS, ceiling 0: H3 knee 0 %.1f dBc, knee 100 %% %.1f dBc\n", hDbc (a, 1000.0, 3), hDbc (b, 1000.0, 3));
    REQUIRE (hDbc (a, 1000.0, 3) < -100.0);
    REQUIRE (hDbc (b, 1000.0, 3) > -60.0);
}

TEST_CASE ("Asym adds even harmonics; symmetric clip only odd", "[asym]")
{
    Params p; p.inputDb = 12.0;
    const auto a = run (p, 48000, sine (1000.0, -6.0)).first;
    p.asym = 1.0;
    const auto b = run (p, 48000, sine (1000.0, -6.0)).first;
    std::printf ("[asym] H2: symmetric %.1f dBc, asym 100 %% %.1f dBc\n", hDbc (a, 1000.0, 2), hDbc (b, 1000.0, 2));
    REQUIRE (hDbc (a, 1000.0, 2) < -100.0);
    REQUIRE (hDbc (b, 1000.0, 2) > -40.0);
}

TEST_CASE ("Colour +6 dB clips highs first", "[colour]")
{
    Params p; p.knee = 0.0;
    const auto a = run (p, 48000, sine (6000.0, -3.0)).first;
    p.colourDb = 6.0;
    const auto b = run (p, 48000, sine (6000.0, -3.0)).first;
    std::printf ("[colour] 6 kHz -3 dBFS H3: colour 0 %.1f dBc, colour +6 %.1f dBc\n", hDbc (a, 6000.0, 3), hDbc (b, 6000.0, 3));
    REQUIRE (hDbc (a, 6000.0, 3) < -100.0);
    REQUIRE (hDbc (b, 6000.0, 3) > -60.0);
}

TEST_CASE ("Aliasing: 15 kHz at -6 dBFS, input +12 (knee 50 %, guard off checked); hard knee, +24 and guard on reported", "[alias]")
{
    for (int guard = 0; guard < 2; ++guard)
    for (double knee : { 0.5, 0.0 })
        for (double in : { 12.0, 24.0 })
        {
            Params p; p.inputDb = in; p.knee = knee; p.guard = guard == 1;
            const auto [l, r] = run (p, 96000, sine (15000.0, -6.0));
            const double fund = levelAt (l, 15000.0);
            double worst = -300.0;
            for (int k = 2; k <= 15; ++k)
            {
                if (k * 15000.0 < fs / 2) continue;
                double f = std::fmod (15000.0 * k, fs); if (f > fs / 2) f = fs - f;
                if (f < 20.0 || f > 20000.0 || std::abs (f - 15000.0) < 50.0) continue;
                worst = std::max (worst, levelAt (l, f) - fund);
            }
            std::printf ("[alias] guard %s knee %.0f %% input +%.0f: worst alias below 20 kHz %.1f dBc\n", guard ? "on " : "off", knee * 100, in, worst);
            if (guard == 0 && knee > 0.0 && in <= 12.0) REQUIRE (worst < -90.0);
        }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.inputDb = 12.0; p.asym = 0.5; p.colourDb = 3.0;
    const auto a = run (p, 30000, sine (440.0, -6.0), 512).first;
    const auto b = run (p, 30000, sine (440.0, -6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
}
