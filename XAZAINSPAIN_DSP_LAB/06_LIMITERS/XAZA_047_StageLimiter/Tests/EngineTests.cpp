// XAZA STAGE LIMITER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/StageLimiterEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::sgl;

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


double h3Of (const Params& p)
{
    const auto y = run (p, 96000, sine (50.0, -6.0)).first;
    return levelAt (y, 150.0) - levelAt (y, 50.0);
}

TEST_CASE ("Below the thresholds: delayed copy bit for bit; latency 3 + 1.5 ms", "[linear]")
{
    Params p; p.ceilingDb = 0.0;
    const auto y = run (p, 48000, sine (997.0, -1.0)).first;
    auto g = sine (997.0, -1.0);
    const int L = latency();
    for (size_t i = (size_t) L; i < y.size(); ++i) REQUIRE (y[i] == (float) g (i - (size_t) L).first);
    std::printf ("[linear] latency %d samples @48k; -1 dBFS sine under a 0 dBFS ceiling: output = input delayed, bit for bit\n", L);
    REQUIRE (L == 216);
}

TEST_CASE ("Ceiling holds on every sample", "[ceiling]")
{
    for (double hr : { 0.0, 2.0, 6.0 })
        for (double ce : { -0.3, -6.0 })
        {
            Params p; p.inputDb = 18.0; p.ceilingDb = ce; p.headroomDb = hr;
            const auto [l, r] = run (p, 96000, noise (0.0));
            const double pk = std::max (peakAll (l), peakAll (r));
            const double ps = peakAll (run (p, 96000, sine (60.0, 0.0)).first);
            std::printf ("[ceiling] headroom %.0f dB, ceiling %.1f: noise +18 peak %.6f, 60 Hz +18 peak %.6f dBFS\n", hr, ce, gainToDb (pk), gainToDb (ps));
            REQUIRE (pk <= dbToGain (ce) * (1.0 + 1.0e-6));
            REQUIRE (ps <= dbToGain (ce) * (1.0 + 1.0e-6));
        }
}

TEST_CASE ("The slow stage lowers distortion against one fast stage", "[stages]")
{
    Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.autoRelease = 0.0;
    p.headroomDb = 6.0; const double one = h3Of (p);     // threshold +5 dBFS vs +6 dBFS peaks: stage 1 nearly idle
    p.headroomDb = 2.0; const double two = h3Of (p);
    p.headroomDb = 0.0; const double all = h3Of (p);
    std::printf ("[stages] 50 Hz -6 dBFS +12 into -1 (fast 20 ms, slow 400 ms): H3 headroom 6 / 2 / 0 dB: %.1f / %.1f / %.1f dBc\n", one, two, all);
    REQUIRE (two < one);
    REQUIRE (all < two);
}

TEST_CASE ("Auto release lowers distortion on sustained limiting", "[auto]")
{
    Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.headroomDb = 2.0;
    p.autoRelease = 0.0; const double off = h3Of (p);
    p.autoRelease = 1.0; const double on = h3Of (p);
    std::printf ("[auto] H3 auto release 0 / 100 %%: %.1f / %.1f dBc\n", off, on);
    REQUIRE (on < off);
}

TEST_CASE ("Delta, link and the loudness meter", "[misc]")
{
    Params p; p.inputDb = 12.0; p.ceilingDb = -3.0;
    const auto y = run (p, 48000, sine (440.0, -6.0)).first;
    Params d = p; d.delta = true;
    const auto r = run (d, 48000, sine (440.0, -6.0)).first;
    auto g = sine (440.0, -6.0);
    const int L = latency();
    double worst = 0.0;
    for (size_t i = (size_t) L; i < y.size(); ++i) worst = std::max (worst, std::abs ((double) y[i] + (double) r[i] - dbToGain (12.0) * (double) (float) g (i - (size_t) L).first));
    Gen lr = [] (size_t i) { const double s = std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { s, dbToGain (-20.0) * s }; };
    Params k; k.inputDb = 6.0; k.ceilingDb = -6.0; k.link = 0.0;
    const double q0 = levelAt (run (k, 96000, lr).second, 1000.0);
    k.link = 1.0;
    const double q1 = levelAt (run (k, 96000, lr).second, 1000.0);
    Engine e; e.prepare (fs, 512, 2); e.snapParams (Params {});
    std::vector<float> l (48000 * 5), rr (48000 * 5);
    auto s = sine (1000.0, -20.0);
    for (size_t i = 0; i < l.size(); ++i) l[i] = rr[i] = (float) s (i).first;
    for (size_t b = 0; b < l.size(); b += 512) { float* ch[2] = { l.data() + b, rr.data() + b }; e.process (ch, (int) std::min ((size_t) 512, l.size() - b)); }
    const double st = e.meters.shortTermLufs.load();
    std::printf ("[misc] |y + delta - u_d| %.2e; quiet channel link 0 / 100 %%: %.3f / %.2f dBFS; 1 kHz -20 dBFS stereo short-term %.2f LUFS (expected -20.00: BS.1770 1 kHz sine per channel = dBFS - 3.01, two channels + 3.01)\n", worst, q0, q1, st);
    REQUIRE (worst < 1.0e-6);
    REQUIRE (std::abs (q0 + 14.0) < 0.01);
    REQUIRE (q1 < -25.0);
    REQUIRE (std::abs (st + 20.0) < 0.1);
}

TEST_CASE ("Output independent of the host block size; parameter moves are safe", "[blocks]")
{
    Params p; p.inputDb = 12.0;
    const auto a = run (p, 30000, noise (-6.0), 512).first;
    const auto b = run (p, 30000, noise (-6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
    Engine e; e.prepare (fs, 256, 2); e.snapParams (p);
    std::vector<float> l (256), r (256);
    for (int blk = 0; blk < 80; ++blk)
    {
        for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.9 * std::sin (0.05 * (blk * 256 + i)));
        p.headroomDb = blk % 7; p.ceilingDb = -(blk % 5); p.fastReleaseMs = 1.0 + 30.0 * (blk % 4); p.autoRelease = (blk % 3) * 0.5; e.setParams (p);
        float* ch[2] = { l.data(), r.data() }; e.process (ch, 256);
        for (float v : l) REQUIRE (std::isfinite (v));
        for (float v : l) REQUIRE (std::abs (v) <= 1.0f + 1.0e-6f);
    }
}
