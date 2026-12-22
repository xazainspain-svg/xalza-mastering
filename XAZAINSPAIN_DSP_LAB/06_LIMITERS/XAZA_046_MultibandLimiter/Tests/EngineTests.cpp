// XAZA MULTIBAND LIMITER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultibandLimiterEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::mbl;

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

TEST_CASE ("Below every threshold: flat magnitude (allpass) with gain = input; latency 2 x 2 ms", "[linear]")
{
    Params p; p.inputDb = 6.0;
    double worst = 0.0;
    for (double f : { 20.0, 40.0, 100.0, 120.0, 300.0, 1000.0, 3000.0, 6000.0, 10000.0, 18000.0 })
        worst = std::max (worst, std::abs (levelAt (run (p, 48000, sine (f, -30.0)).first, f) - (-24.0)));
    std::printf ("[linear] latency %d samples @48k; worst deviation from +6 dB, 20 Hz-18 kHz: %.4f dB\n", latency(), worst);
    REQUIRE (latency() == 192);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Final ceiling holds on every sample", "[ceiling]")
{
    for (double ce : { -0.3, -1.0, -6.0 })
    {
        Params p; p.inputDb = 18.0; p.ceilingDb = ce;
        const auto [l, r] = run (p, 96000, noise (0.0));
        const double pk = std::max (peakAll (l), peakAll (r));
        const auto s = run (p, 96000, sine (60.0, 0.0)).first;
        std::printf ("[ceiling] ceiling %.1f: noise +18 dB peak %.6f dBFS, 60 Hz sine +18 dB peak %.6f dBFS\n", ce, gainToDb (pk), gainToDb (peakAll (s)));
        REQUIRE (pk <= dbToGain (ce) * (1.0 + 1.0e-6));
        REQUIRE (peakAll (s) <= dbToGain (ce) * (1.0 + 1.0e-6));
    }
}

TEST_CASE ("Band thresholds act on their band only", "[bands]")
{
    // 40 Hz at -6 dBFS + 5 kHz (40 Hz: 1.6 octaves below the 120 Hz crossover, so the mid band carries little of it) at -20 dBFS; low band threshold -18 dBFS, others 0
    Gen two = [] (size_t i) { const double v = dbToGain (-6.0) * std::sin (twoPi * 40.0 * (double) i / fs) + dbToGain (-20.0) * std::sin (twoPi * 5000.0 * (double) i / fs); return std::pair<double, double> { v, v }; };
    Params p; p.ceilingDb = 0.0; p.thresholdDb[0] = -18.0; p.releaseMs[0] = 200.0;
    const auto y = run (p, 96000, two).first;
    const double l60 = levelAt (y, 40.0), l5k = levelAt (y, 5000.0);
    Params q = p; q.thresholdDb[0] = 0.0;
    const auto z = run (q, 96000, two).first;
    std::printf ("[bands] low threshold -18: 40 Hz %.2f dBFS (was %.2f), 5 kHz %.3f dBFS (was %.3f)\n", l60, levelAt (z, 40.0), l5k, levelAt (z, 5000.0));
    REQUIRE (l60 < -17.0);
    REQUIRE (std::abs (l5k - levelAt (z, 5000.0)) < 0.05);
}

TEST_CASE ("Release: longer release, less distortion on a limited bass tone", "[release]")
{
    double h3[3]; int j = 0;
    for (double rel : { 5.0, 50.0, 500.0 })
    {
        Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.finalReleaseMs = rel;
        for (auto& r : p.releaseMs) r = rel;
        const auto y = run (p, 96000, sine (50.0, -6.0)).first;
        h3[j++] = levelAt (y, 150.0) - levelAt (y, 50.0);
    }
    std::printf ("[release] 50 Hz -6 dBFS +12 into -1: H3 at release 5 / 50 / 500 ms: %.1f / %.1f / %.1f dBc\n", h3[0], h3[1], h3[2]);
    REQUIRE (h3[2] < h3[1]); REQUIRE (h3[1] < h3[0]);
}

TEST_CASE ("Link: 100 % gives the quiet channel the same reduction, 0 % leaves it alone", "[link]")
{
    Gen lr = [] (size_t i) { const double s = std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { dbToGain (0.0) * s, dbToGain (-20.0) * s }; };
    double rq[2]; int j = 0;
    for (double link : { 1.0, 0.0 })
    {
        Params p; p.inputDb = 6.0; p.ceilingDb = -6.0; p.link = link;
        rq[j++] = levelAt (run (p, 96000, lr).second, 1000.0);
    }
    std::printf ("[link] quiet channel (-20 dBFS in, +6 dB input): link 100 %% %.2f dBFS, link 0 %% %.3f dBFS\n", rq[0], rq[1]);
    REQUIRE (std::abs (rq[1] - (-14.0)) < 0.01);
    REQUIRE (rq[0] < -25.0);
}

TEST_CASE ("Output independent of the host block size; parameter moves are safe", "[blocks]")
{
    Params p; p.inputDb = 12.0; p.thresholdDb[1] = -12.0;
    const auto a = run (p, 30000, noise (-6.0), 512).first;
    const auto b = run (p, 30000, noise (-6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
    Engine e; e.prepare (fs, 256, 2); e.snapParams (p);
    std::vector<float> l (256), r (256);
    for (int blk = 0; blk < 80; ++blk)
    {
        for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.9 * std::sin (0.05 * (blk * 256 + i)));
        p.xoHz[0] = 60.0 + 20.0 * (blk % 9); p.xoHz[1] = 300.0 + 400.0 * (blk % 5); p.xoHz[2] = 2000.0 + 1500.0 * (blk % 7);
        p.thresholdDb[(size_t) (blk % 4)] = -(blk % 13); p.ceilingDb = -(blk % 5); e.setParams (p);
        float* ch[2] = { l.data(), r.data() }; e.process (ch, 256);
        for (float v : l) REQUIRE (std::isfinite (v));
        for (float v : l) REQUIRE (std::abs (v) <= 1.0f + 1.0e-6f);
    }
}
