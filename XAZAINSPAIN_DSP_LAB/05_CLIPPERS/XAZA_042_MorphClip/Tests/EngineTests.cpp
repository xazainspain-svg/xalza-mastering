// XAZA MORPH CLIP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MorphClipEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::mph;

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

double hDbc (const std::vector<float>& y, double f0, int h) { return levelAt (y, f0 * h) - levelAt (y, f0); }

TEST_CASE ("Mix 0: output = input delayed by the latency, bit-exact (Stereo and M/S)", "[neutral]")
{
    const int L = latency();
    auto noise = [] (size_t i) { unsigned s = (unsigned) i * 2654435761u; s ^= s >> 13; s *= 1274126177u; const double v = ((double) (s >> 8) / 16777216.0 - 0.5) * 1.6; return std::pair<double, double> { v, 0.3 - v }; };
    for (bool ms : { false, true })
    {
        Params p; p.driveDb = 18.0; p.mix = 0.0; p.midSide = ms;
        const auto [l, r] = run (p, 20000, noise);
        for (size_t i = (size_t) L; i < l.size(); ++i) { REQUIRE (l[i] == (float) noise (i - (size_t) L).first); REQUIRE (r[i] == (float) noise (i - (size_t) L).second); }
    }
    std::printf ("[neutral] latency %d samples @48k\n", L);
}

TEST_CASE ("Antiderivative matches the morphing curve; bounded", "[curves]")
{
    double worst = 0.0;
    for (double h : { 0.0, 0.3, 0.7, 1.0 })
        for (double t = -5.0; t <= 5.0; t += 0.0113)
        {
            const double e = 1.0e-6, d = (morphA (h, t + e) - morphA (h, t - e)) / (2 * e);
            worst = std::max (worst, std::abs (d - morphF (h, t)));
            REQUIRE (std::abs (morphF (h, t)) <= 1.0);
        }
    std::printf ("[curves] worst |A' - f| = %.2e\n", worst);
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Small signals: gain = Drive (or unity with Gain Match) at any Morph", "[linear]")
{
    double worst = 0.0;
    for (double h : { 0.0, 0.5, 1.0 })
        for (bool gm : { false, true })
        {
            Params p; p.driveDb = 6.0; p.morph = h; p.gainMatch = gm;
            const double lv = levelAt (run (p, 48000, sine (1000.0, -40.0)).first, 1000.0);
            worst = std::max (worst, std::abs (lv - (gm ? -40.0 : -34.0)));
        }
    std::printf ("[linear] worst deviation %.4f dB\n", worst);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Morph moves from soft to hard: high harmonics grow", "[morph]")
{
    double h9[3] {}, h3[3] {};
    int k = 0;
    for (double h : { 0.0, 0.5, 1.0 })
    {
        Params p; p.driveDb = 12.0; p.morph = h;
        const auto y = run (p, 48000, sine (1000.0, -6.0)).first;
        h3[k] = hDbc (y, 1000.0, 3); h9[k] = hDbc (y, 1000.0, 9); ++k;
    }
    std::printf ("[morph] 1 kHz -6 dBFS drive +12: H3 %.1f / %.1f / %.1f, H9 %.1f / %.1f / %.1f dBc (morph 0 / 50 / 100 %%)\n", h3[0], h3[1], h3[2], h9[0], h9[1], h9[2]);
    REQUIRE (h9[1] > h9[0]);
    REQUIRE (h9[2] > h9[1]);
}

TEST_CASE ("Mid/Side: mono input as in Stereo; pure side keeps L+R silent", "[ms]")
{
    Params p; p.driveDb = 12.0;
    const auto a = run (p, 24000, sine (500.0, -3.0)).first;
    p.midSide = true;
    const auto b = run (p, 24000, sine (500.0, -3.0)).first;
    double worst = 0.0;
    for (size_t i = 0; i < a.size(); ++i) worst = std::max (worst, (double) std::abs (a[i] - b[i]));
    auto side = [] (size_t i) { const double v = 0.7 * std::sin (twoPi * 500.0 * (double) i / fs); return std::pair<double, double> { v, -v }; };
    const auto [l, r] = run (p, 24000, side);
    double sum = 0.0;
    for (size_t i = 0; i < l.size(); ++i) sum = std::max (sum, (double) std::abs (l[i] + r[i]));
    std::printf ("[ms] mono: max |stereo - M/S| %.2e; pure side: max |L + R| %.2e\n", worst, sum);
    REQUIRE (worst < 1.0e-6);
    REQUIRE (sum < 1.0e-6);
}

TEST_CASE ("Delta = output - drive * dry", "[delta]")
{
    Params p; p.driveDb = 12.0;
    const auto y = run (p, 48000, sine (1000.0, -6.0)).first;
    p.delta = true;
    const auto r = run (p, 48000, sine (1000.0, -6.0)).first;
    const int L = latency();
    auto g = sine (1000.0, -6.0);
    double worst = 0.0;
    for (size_t i = (size_t) L; i < y.size(); ++i) worst = std::max (worst, std::abs ((double) y[i] - dbToGain (12.0) * (double) (float) g (i - (size_t) L).first - (double) r[i]));
    std::printf ("[delta] max |y - g x_d - delta| %.2e\n", worst);
    REQUIRE (worst < 1.0e-5);
}

TEST_CASE ("Aliasing: 15 kHz -6 dBFS drive +12 (morph 50 % checked), morph 0/100 % and +24 reported", "[alias]")
{
    for (double h : { 0.5, 0.0, 1.0 })
        for (double dr : { 12.0, 24.0 })
        {
            Params p; p.driveDb = dr; p.morph = h;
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
            std::printf ("[alias] morph %.0f %% drive +%.0f: worst alias below 20 kHz %.1f dBc\n", h * 100, dr, worst);
            if (h == 0.5 && dr <= 12.0) REQUIRE (worst < -85.0);
        }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.driveDb = 12.0; p.midSide = true; p.morph = 0.7;
    const auto a = run (p, 30000, sine (440.0, -6.0), 512).first;
    const auto b = run (p, 30000, sine (440.0, -6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
}
