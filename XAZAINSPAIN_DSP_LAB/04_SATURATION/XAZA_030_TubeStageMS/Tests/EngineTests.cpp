// XAZA TUBE STAGE MS - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TubeStageEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::tvm;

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

TEST_CASE ("Mix 0: output = input delayed by the latency, bit-exact", "[neutral]")
{
    Params p; p.triodeDb = 18.0; p.pentodeDb = 12.0; p.mixMid = 0.0;
    const int lat = latency();
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.5 * std::sin (twoPi * 997.0 * t), 0.3 * std::sin (twoPi * 131.0 * t) }; };
    const auto [l, r] = run (p, 24000, g);
    bool exact = true;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = g (i - (size_t) lat); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples @48k; mix 0: %s\n", lat, exact ? "bit-exact delayed copy" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Unity small-signal gain: quiet material passes at its level", "[small]")
{
    double worst = 0.0;
    for (double t : { 0.0, 12.0, 24.0 })
        for (double pe : { 0.0, 12.0, 24.0 })
        {
            Params p; p.triodeDb = t; p.pentodeDb = pe; p.bias = 1.0;
            const auto y = run (p, 48000, sine (1000.0, -60.0)).first;
            const double g = levelAt (y, 1000.0) + 60.0, h2 = levelAt (y, 2000.0) - levelAt (y, 1000.0);
            std::printf ("triode %4.1f pentode %4.1f, -60 dBFS: gain %+.4f dB, H2 %+.1f dBc\n", t, pe, g, h2);
            worst = std::max (worst, std::abs (g));
        }
    CHECK (worst < 0.05);
}

TEST_CASE ("Triode bias gives even harmonics; pentode gives odd only", "[harmonics]")
{
    Params a; a.triodeDb = 12.0; a.pentodeDb = 0.0; a.bias = 0.0;
    Params b = a; b.bias = 0.5;
    Params c; c.triodeDb = 0.0; c.pentodeDb = 12.0; c.bias = 0.0;
    const auto ya = run (a, 48000, sine (1000.0, -6.0)).first, yb = run (b, 48000, sine (1000.0, -6.0)).first, yc = run (c, 48000, sine (1000.0, -6.0)).first;
    auto rel = [] (const std::vector<float>& y, int n) { return levelAt (y, 1000.0 * n) - levelAt (y, 1000.0); };
    std::printf ("triode 12 dB bias 0:   H2 %+.1f H3 %+.1f dBc\n", rel (ya, 2), rel (ya, 3));
    std::printf ("triode 12 dB bias 0.5: H2 %+.1f H3 %+.1f dBc\n", rel (yb, 2), rel (yb, 3));
    std::printf ("pentode 12 dB:         H2 %+.1f H3 %+.1f dBc\n", rel (yc, 2), rel (yc, 3));
    CHECK (rel (ya, 2) < -100.0);
    CHECK (rel (yb, 2) > -40.0);
    CHECK (rel (yc, 2) < -100.0);
    CHECK (rel (yc, 3) > -40.0);
}

TEST_CASE ("Distortion grows with drive", "[drive]")
{
    double prev = -300.0; bool rising = true;
    for (double d : { 0.0, 6.0, 12.0, 18.0, 24.0 })
    {
        Params p; p.triodeDb = d; p.pentodeDb = d; p.bias = 0.3;
        const auto y = run (p, 48000, sine (1000.0, -12.0)).first;
        double pw = 0.0;
        for (int n = 2; n <= 9; ++n) pw += std::pow (10.0, (levelAt (y, 1000.0 * n) - levelAt (y, 1000.0)) / 10.0);
        const double thd = 10.0 * std::log10 (pw);
        std::printf ("drives %4.1f dB, -12 dBFS: THD %+.1f dB\n", d, thd);
        rising = rising && thd > prev; prev = thd;
    }
    CHECK (rising);
}

TEST_CASE ("Aliasing: 15 kHz at -3 dBFS (checked up to +12 dB drives; +24 reported)", "[alias]")
{
  for (double dr : { 6.0, 12.0, 24.0 })
  {
    Params p; p.triodeDb = dr; p.pentodeDb = dr; p.bias = 0.5;
    const auto y = run (p, 96000, sine (15000.0, -3.0)).first;
    const double fund = levelAt (y, 15000.0);
    double worst = -300.0;
    for (int n = 2; n <= 15; ++n)
    {
        double fa = std::fmod (n * 15000.0, 48000.0); if (fa > 24000.0) fa = 48000.0 - fa;
        if (fa > 20.0 && fa < 20000.0 && std::abs (fa - 15000.0) > 50.0) worst = std::max (worst, levelAt (y, fa) - fund);
    }
    std::printf ("15 kHz, drives +%g/+%g: largest alias below 20 kHz %.1f dBc\n", dr, dr, worst);
    if (dr <= 12.0) CHECK (worst < -90.0);
  }
}

TEST_CASE ("M/S mode: Side mix 0 leaves a pure side signal untouched; Mid saturates", "[ms]")
{
    Params p; p.mode = Mode::MidSide; p.triodeDb = 18.0; p.pentodeDb = 12.0; p.mixMid = 1.0; p.mixSide = 0.0;
    const Gen side = [] (size_t i) { const double v = 0.5 * std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { v, -v }; };
    const auto [l, r] = run (p, 48000, side);
    const int lat = latency();
    double worst = 0.0;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = side (i - (size_t) lat); worst = std::max ({ worst, std::abs ((double) l[i] - a), std::abs ((double) r[i] - b) }); }
    const auto mono = run (p, 48000, sine (1000.0, -6.0)).first;
    const double h3 = levelAt (mono, 3000.0) - levelAt (mono, 1000.0);
    std::printf ("M/S, side mix 0: pure side max |error| %.2e; mono (mid) H3 %+.1f dBc\n", worst, h3);
    CHECK (worst < 1.0e-6);
    CHECK (h3 > -50.0);
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.triodeDb = 12.0; p.pentodeDb = 6.0; p.bias = 0.4; p.mode = Mode::MidSide; p.mixSide = 0.5;
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.6 * std::sin (twoPi * 220.0 * t), 0.4 * std::sin (twoPi * 3300.0 * t) }; };
    const auto ref = run (p, 20000, g, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, g, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
