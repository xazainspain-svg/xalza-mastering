// XAZA TWIN DRIVE - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TwinDriveEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::twd;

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

TEST_CASE ("Both amounts 0: output = input delayed by the latency, bit-exact", "[neutral]")
{
    Params p; p.evenDb = 18.0; p.oddDb = 12.0; p.evenMix = 0.0; p.oddMix = 0.0;
    const int lat = latency();
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.5 * std::sin (twoPi * 997.0 * t), 0.3 * std::sin (twoPi * 131.0 * t) }; };
    const auto [l, r] = run (p, 24000, g);
    bool exact = true;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = g (i - (size_t) lat); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples @48k; amounts 0: %s\n", lat, exact ? "bit-exact delayed copy" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Even generator makes only even harmonics, odd generator only odd", "[purity]")
{
    Params pe; pe.evenDb = 12.0; pe.evenMix = 1.0; pe.oddMix = 0.0;
    Params po; po.oddDb = 12.0; po.oddMix = 1.0; po.evenMix = 0.0;
    const auto ye = run (pe, 48000, sine (1000.0, -6.0)).first, yo = run (po, 48000, sine (1000.0, -6.0)).first;
    const double fe = levelAt (ye, 1000.0), fo = levelAt (yo, 1000.0);
    const double e2 = levelAt (ye, 2000.0) - fe, e3 = std::max (levelAt (ye, 3000.0), levelAt (ye, 5000.0)) - fe;
    const double o3 = levelAt (yo, 3000.0) - fo, o2 = std::max (levelAt (yo, 2000.0), levelAt (yo, 4000.0)) - fo;
    std::printf ("even +12 dB, -6 dBFS: H2 %.1f dBc, largest odd (H3/H5) %.1f dBc\n", e2, e3);
    std::printf ("odd  +12 dB, -6 dBFS: H3 %.1f dBc, largest even (H2/H4) %.1f dBc\n", o3, o2);
    CHECK (e2 > -30.0); CHECK (e3 < -110.0);
    CHECK (o3 > -30.0); CHECK (o2 < -110.0);
}

TEST_CASE ("Small-signal levels match the formulas (checked above -100 dBc)", "[formula]")
{
    // z = d A. even: H2 = mix * z/4 * (1 - z^2/4) ; odd: H3 = mix * z^2/12 * (1 - z^2/2) / (1 - mix * z^2/4)
    // (series of sqrt(1+z^2) and tanh(z) to the next order; relative to the output fundamental)
    double worst = 0.0;
    const double a = dbToGain (-40.0);
    for (double d : { 0.0, 12.0, 24.0 })
        for (double m : { 0.5, 1.0 })
        {
            Params pe; pe.evenDb = d; pe.evenMix = m; pe.oddMix = 0.0;
            Params po; po.oddDb = d; po.oddMix = m; po.evenMix = 0.0;
            const auto ye = run (pe, 48000, sine (1000.0, -40.0)).first, yo = run (po, 48000, sine (1000.0, -40.0)).first;
            const double g = dbToGain (d);
            const double h2 = levelAt (ye, 2000.0) - levelAt (ye, 1000.0), z = g * a, p2 = gainToDb (m * z / 4.0 * (1.0 - z * z / 4.0));
            const double h3 = levelAt (yo, 3000.0) - levelAt (yo, 1000.0), p3 = gainToDb (m * z * z / 12.0 * (1.0 - z * z / 2.0) / (1.0 - m * z * z / 4.0));
            std::printf ("drive %4.1f mix %.1f, -40 dBFS: even H2 %.3f (pred %.3f)  odd H3 %.3f (pred %.3f)\n", d, m, h2, p2, h3, p3);
            // below -100 dBc the float output (resolution ~1e-9 at -40 dBFS) limits the measurement: printed only
            worst = std::max (worst, std::abs (h2 - p2));
            if (p3 > -100.0) worst = std::max (worst, std::abs (h3 - p3));
        }
    CHECK (worst < 0.01);
}

TEST_CASE ("Focus: Low keeps highs clean, High keeps lows clean", "[focus]")
{
    auto h2 = [] (Focus f, double hz)
    {
        Params p; p.evenDb = 12.0; p.evenMix = 1.0; p.oddMix = 0.0; p.evenFocus = f;
        const auto y = run (p, 48000, sine (hz, -12.0)).first;
        return levelAt (y, 2.0 * hz) - levelAt (y, hz);
    };
    const double hiFull = h2 (Focus::Full, 6000.0), hiLow = h2 (Focus::Low, 6000.0);
    const double loFull = h2 (Focus::Full, 150.0), loHigh = h2 (Focus::High, 150.0);
    std::printf ("6 kHz tone H2: Full %.1f, Low focus %.1f dBc;  150 Hz tone H2: Full %.1f, High focus %.1f dBc\n", hiFull, hiLow, loFull, loHigh);
    CHECK (hiFull - hiLow > 20.0);
    CHECK (loFull - loHigh > 20.0);
}

TEST_CASE ("Even generator DC is removed", "[dc]")
{
    Params p; p.evenDb = 24.0; p.evenMix = 1.0; p.oddMix = 0.0;
    const auto y = run (p, 96000, sine (1000.0, -6.0)).first;
    double mean = 0.0;
    for (size_t i = 48000; i < 96000; ++i) mean += y[i];
    mean /= 48000.0;
    std::printf ("even +24 dB, 1 kHz -6 dBFS: DC over the 2nd second %.1f dBFS\n", gainToDb (std::max (std::abs (mean), 1.0e-12)));
    CHECK (std::abs (mean) < 1.0e-4);
}

TEST_CASE ("Aliasing: 15 kHz at -3 dBFS (checked up to +12 dB drives; +24 reported)", "[alias]")
{
  for (double dr : { 6.0, 12.0, 24.0 })
  {
    Params p; p.evenDb = dr; p.oddDb = dr; p.evenMix = 1.0; p.oddMix = 1.0;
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

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.evenDb = 12.0; p.oddDb = 6.0; p.evenMix = 0.7; p.oddMix = 0.4; p.evenFocus = Focus::Low; p.oddFocus = Focus::High;
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.6 * std::sin (twoPi * 220.0 * t), 0.4 * std::sin (twoPi * 3300.0 * t) }; };
    const auto ref = run (p, 20000, g, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, g, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
