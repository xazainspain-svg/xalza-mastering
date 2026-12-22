// XAZA BAND MAXIMIZER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/BandMaximizerEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::bmx;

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
double peakAll (const std::vector<float>& y) { double m = 0; for (float v : y) m = std::max (m, (double) std::abs (v)); return m; }

Gen noise (double dbfsPeak, unsigned long long seed0 = 7)
{
    auto seed = std::make_shared<unsigned long long> (seed0);
    const double a = dbToGain (dbfsPeak);
    return [=] (size_t) {
        auto u = [&] { *seed = *seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (*seed >> 11) / 9007199254740992.0 * 2.0 - 1.0; };
        return std::pair<double, double> { a * u(), a * u() };
    };
}


namespace
{
std::vector<float> refSum (const Gen& gen, size_t n, double inputDb)
{
    MultibandSplitter sp; sp.prepare (fs, std::vector<double> (crossoverHz.begin(), crossoverHz.end()));
    const int L = latency();
    std::vector<float> y (n, 0.0f);
    double b[numBands];
    for (size_t i = 0; i < n; ++i)
    {
        sp.process (dbToGain (inputDb) * gen (i).first, b);
        double s = 0; for (double v : b) s += v;
        if (i + (size_t) L < n) y[i + (size_t) L] = (float) s;
    }
    return y;
}

double sidebands (const std::vector<float>& y)
{   // modulation sidebands of the 5 kHz tone by the 50 Hz tone, relative to the 5 kHz carrier
    double p = 0; for (double f : { 4900.0, 4950.0, 5050.0, 5100.0 }) p += std::pow (10.0, levelAt (y, f) / 10.0);
    return 10.0 * std::log10 (p) - levelAt (y, 5000.0);
}

Gen twoTone() { const auto a = sine (50.0, -6.0), b = sine (5000.0, -20.0); return [=] (size_t i) { const double v = a (i).first + b (i).first; return std::pair<double, double> { v, v }; }; }
} // namespace

TEST_CASE ("below the ceiling the output is the delayed band sum (no gain change)")
{
    Params p; p.ceilingDb = 0.0;
    const auto g = sine (1000.0, -12.0);
    const auto y = run (p, 48000, [&] (size_t i) { return std::pair<double, double> { g (i).first, g (i).first }; }).first;
    const auto r = refSum (g, 48000, 0.0);
    double e = 0; for (size_t i = 0; i < y.size(); ++i) e = std::max (e, (double) std::abs (y[i] - r[i]));
    std::printf ("latency %d samples @48k, max |y - delayed band sum| %.3g\n", latency(), e);
    CHECK (latency() == 96 + 72);
    CHECK (e < 1.0e-6);
}

TEST_CASE ("sample peak never exceeds the ceiling, any Spectral amount")
{
    for (double sp : { 0.0, 0.5, 1.0 })
        for (double ce : { -0.3, -1.0, -6.0 })
        {
            Params p; p.inputDb = 18.0; p.ceilingDb = ce; p.spectral = sp; p.link = 0.0;
            const auto n1 = noise (-6.0, 3); const auto t = twoTone();
            const auto [l, r] = run (p, 96000, [&] (size_t i) { const auto a = n1 (i); return std::pair<double, double> { a.first + t (i).first, a.second }; });
            const double pk = std::max (peakAll (l), peakAll (r));
            std::printf ("spectral %.1f ceiling %+.1f: peak %.6f dBFS\n", sp, ce, gainToDb (pk));
            CHECK (pk <= dbToGain (ce) * (1.0 + 1.0e-6));
        }
}

TEST_CASE ("band limiting lowers the modulation of highs by a loud bass")
{
    double sb[2];
    for (int k = 0; k < 2; ++k)
    {
        Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.spectral = k == 0 ? 0.0 : 1.0; p.releaseMs = 40.0;
        sb[k] = sidebands (run (p, 96000, twoTone()).first);
    }
    std::printf ("5 kHz sidebands (+-50/100 Hz) vs carrier: spectral 0 %.1f dB, spectral 1 %.1f dB\n", sb[0], sb[1]);
    CHECK (sb[1] < sb[0] - 6.0);
}

TEST_CASE ("adaptive release lowers the distortion of the low band")
{
    double h[2];
    for (int k = 0; k < 2; ++k)
    {
        Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.spectral = 1.0; p.releaseMs = 30.0; p.adaptive = k;
        const auto y = run (p, 96000, sine (50.0, -6.0)).first;
        h[k] = levelAt (y, 150.0) - levelAt (y, 50.0);
    }
    std::printf ("50 Hz H3: adaptive 0 %.1f dBc, adaptive 1 %.1f dBc (band release x%.2f)\n", h[0], h[1], bandReleaseScale (0, 1.0));
    CHECK (h[1] < h[0] - 3.0);
}

TEST_CASE ("delta is the delayed band sum minus the output")
{
    Params p; p.inputDb = 12.0; p.ceilingDb = -1.0;
    const auto g = twoTone();
    const auto y = run (p, 48000, g).first;
    p.delta = true;
    const auto d = run (p, 48000, g).first;
    const auto r = refSum (g, 48000, 12.0);
    double e = 0; for (size_t i = 0; i < y.size(); ++i) e = std::max (e, (double) std::abs (y[i] + d[i] - r[i]));
    std::printf ("max |y + delta - band sum| %.3g\n", e);
    CHECK (e < 1.0e-5);
}

TEST_CASE ("output does not depend on the host block size")
{
    Params p; p.inputDb = 15.0; p.ceilingDb = -0.5;
    const auto a = run (p, 30000, noise (-3.0, 11), 512).first;
    const auto b = run (p, 30000, noise (-3.0, 11), 37).first;
    double e = 0; for (size_t i = 0; i < a.size(); ++i) e = std::max (e, (double) std::abs (a[i] - b[i]));
    std::printf ("block 512 vs 37: max diff %.3g\n", e);
    CHECK (e < 1.0e-9);
}
