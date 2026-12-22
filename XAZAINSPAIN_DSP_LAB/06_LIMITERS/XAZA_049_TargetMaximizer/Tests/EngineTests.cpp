// XAZA TARGET MAXIMIZER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TargetMaximizerEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::tmx;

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


TEST_CASE ("below the ceiling the output is the input times gain, delayed, bit for bit")
{
    Params p; p.ceilingDb = 0.0; p.gainDb = 0.0;
    const auto g = sine (1000.0, -12.0);
    const auto y = run (p, 48000, g).first;
    const int L = latency();
    bool same = true;
    for (size_t i = (size_t) L; i < y.size(); ++i) same = same && y[i] == (float) g (i - (size_t) L).first;
    std::printf ("latency %d samples @48k, bit-exact delayed copy: %s\n", L, same ? "yes" : "no");
    CHECK (L == 240);
    CHECK (same);
}

TEST_CASE ("sample peak never exceeds the ceiling, every style")
{
    for (int st = 0; st < numStyles; ++st)
        for (double ce : { -0.3, -6.0 })
        {
            Params p; p.gainDb = 18.0; p.ceilingDb = ce; p.style = st; p.link = 0.0; p.releaseMs = 20.0;
            const auto [l, r] = run (p, 96000, noise (-6.0, 5));
            const auto s = run (p, 96000, sine (60.0, -6.0)).first;
            const double pk = std::max ({ peakAll (l), peakAll (r), peakAll (s) });
            std::printf ("style %d ceiling %+.1f: peak %.6f dBFS\n", st, ce, gainToDb (pk));
            CHECK (pk <= dbToGain (ce) * (1.0 + 1.0e-6));
        }
}

TEST_CASE ("longer lookahead (Smooth) distorts a limited bass less than Punch")
{
    double h[numStyles];
    for (int st = 0; st < numStyles; ++st)
    {
        Params p; p.gainDb = 12.0; p.ceilingDb = -1.0; p.style = st; p.releaseMs = 100.0;
        const auto y = run (p, 96000, sine (50.0, -6.0)).first;
        h[st] = levelAt (y, 150.0) - levelAt (y, 50.0);
    }
    std::printf ("50 Hz H3 (+12 into -1, release 100 ms): Punch %.1f, Clean %.1f, Smooth %.1f dBc\n", h[0], h[1], h[2]);
    CHECK (h[2] < h[1]);
    CHECK (h[1] < h[0]);
}

TEST_CASE ("auto gain reaches the loudness target and holds the offset when switched off")
{
    Params p; p.ceilingDb = -1.0; p.autoGain = true; p.targetLufs = -12.0;
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    auto gen = noise (-26.0, 9);
    std::vector<float> l (512), r (512);
    auto feed = [&] (double seconds)
    {
        for (int b = 0; b < (int) (seconds * fs / 512); ++b)
        {
            for (int i = 0; i < 512; ++i) { const auto v = gen (0); l[(size_t) i] = (float) v.first; r[(size_t) i] = (float) v.second; }
            float* ch[2] = { l.data(), r.data() }; e.process (ch, 512);
        }
    };
    feed (40.0);
    const double st = e.meters.shortTermLufs.load(), off = e.autoOffsetDb();
    p.autoGain = false; e.setParams (p);
    feed (5.0);
    std::printf ("target -12 LUFS: short-term after 40 s %.2f LUFS, offset %+.2f dB; offset 5 s after Auto off %+.2f dB\n", st, off, e.autoOffsetDb());
    CHECK (std::abs (st + 12.0) < 0.5);
    CHECK (e.autoOffsetDb() == off);
}

TEST_CASE ("delta is the delayed gained input minus the output")
{
    Params p; p.gainDb = 12.0; p.ceilingDb = -1.0;
    const auto g = sine (80.0, -6.0);
    const auto y = run (p, 48000, g).first;
    p.delta = true;
    const auto d = run (p, 48000, g).first;
    const int L = latency();
    double e = 0; for (size_t i = (size_t) L; i < y.size(); ++i) e = std::max (e, std::abs ((double) y[i] + d[i] - (double) (float) (dbToGain (12.0) * g (i - (size_t) L).first)));
    std::printf ("max |y + delta - delayed input| %.3g\n", e);
    CHECK (e < 1.0e-5);
}

TEST_CASE ("output does not depend on the host block size (auto gain on)")
{
    Params p; p.gainDb = 6.0; p.ceilingDb = -0.5; p.autoGain = true; p.targetLufs = -9.0;
    const auto a = run (p, 60000, noise (-3.0, 11), 512).first;
    const auto b = run (p, 60000, noise (-3.0, 11), 37).first;
    double e = 0; for (size_t i = 0; i < a.size(); ++i) e = std::max (e, (double) std::abs (a[i] - b[i]));
    std::printf ("block 512 vs 37: max diff %.3g\n", e);
    CHECK (e < 1.0e-9);
}
