// XAZA EASY MAXIMIZER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/EasyMaximizerEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::emx;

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


TEST_CASE ("Loudness 0, ceiling 0: output is the input delayed, bit for bit")
{
    Params p; p.ceilingDb = 0.0;
    const auto g = sine (1000.0, -12.0);
    const auto y = run (p, 48000, g).first;
    const int L = latency();
    bool same = true;
    for (size_t i = (size_t) L; i < y.size(); ++i) same = same && y[i] == (float) g (i - (size_t) L).first;
    std::printf ("latency %d samples @48k, bit-exact delayed copy: %s\n", L, same ? "yes" : "no");
    CHECK (L == 240);
    CHECK (same);
}

TEST_CASE ("Loudness sets the gain: 0.15 dB per percent")
{
    for (double ld : { 0.25, 0.5, 1.0 })
    {
        Params p; p.loudness = ld; p.ceilingDb = 0.0;
        const double out = levelAt (run (p, 48000, sine (1000.0, -30.0)).first, 1000.0);
        std::printf ("loudness %.0f %%: 1 kHz -30 dBFS -> %.3f dBFS (expected %.3f)\n", ld * 100, out, -30.0 + loudnessGainDb (ld));
        CHECK (std::abs (out - (-30.0 + loudnessGainDb (ld))) < 0.01);
    }
}

TEST_CASE ("sample peak never exceeds the ceiling, every style")
{
    for (int st = 0; st < numStyles; ++st)
        for (double ce : { -0.3, -3.0 })
        {
            Params p; p.loudness = 1.0; p.ceilingDb = ce; p.style = st;
            const auto [l, r] = run (p, 96000, noise (-6.0, 5));
            const auto s = run (p, 96000, sine (60.0, -3.0)).first;
            const double pk = std::max ({ peakAll (l), peakAll (r), peakAll (s) });
            std::printf ("style %d ceiling %+.1f: peak %.6f dBFS\n", st, ce, gainToDb (pk));
            CHECK (pk <= dbToGain (ce) * (1.0 + 1.0e-6));
        }
}

TEST_CASE ("Wide raises the side by 3 dB at full Loudness and leaves the mid")
{
    Params p; p.loudness = 1.0; p.ceilingDb = 0.0; p.style = wide;
    const auto a = sine (500.0, -40.0), b = sine (1300.0, -40.0);
    const auto [l, r] = run (p, 48000, [&] (size_t i) { return std::pair<double, double> { a (i).first + b (i).first, a (i).first - b (i).first }; });
    std::vector<float> m (l.size()), s (l.size());
    for (size_t i = 0; i < l.size(); ++i) { m[i] = 0.5f * (l[i] + r[i]); s[i] = 0.5f * (l[i] - r[i]); }
    const double gm = levelAt (m, 500.0) + 40.0, gs = levelAt (s, 1300.0) + 40.0;
    std::printf ("Wide, loudness 100 %%: mid gain %+.3f dB, side gain %+.3f dB (expected +15 / +18)\n", gm, gs);
    CHECK (std::abs (gm - 15.0) < 0.01);
    CHECK (std::abs (gs - 18.0) < 0.01);
}

TEST_CASE ("De-ess lowers a loud 7 kHz burst and leaves the bass")
{
    double hf[2], lf[2];
    for (int k = 0; k < 2; ++k)
    {
        Params p; p.loudness = 0.0; p.ceilingDb = 0.0; p.style = k == 0 ? transparent : deess;
        const auto lo = sine (200.0, -20.0), hi = sine (7000.0, -14.0);
        const auto y = run (p, 96000, [&] (size_t i) { const double v = lo (i).first + hi (i).first; return std::pair<double, double> { v, v }; }).first;
        hf[k] = levelAt (y, 7000.0); lf[k] = levelAt (y, 200.0);
    }
    std::printf ("7 kHz: transparent %.2f, de-ess %.2f dBFS; 200 Hz: %.3f / %.3f dBFS\n", hf[0], hf[1], lf[0], lf[1]);
    CHECK (hf[1] < hf[0] - 3.0);
    {   // highs below the bass: De-ess stays idle
        Params p; p.style = deess; p.ceilingDb = 0.0;
        const auto lo = sine (200.0, -14.0), hi = sine (7000.0, -26.0);
        const auto y = run (p, 96000, [&] (size_t i) { const double v = lo (i).first + hi (i).first; return std::pair<double, double> { v, v }; }).first;
        std::printf ("7 kHz 12 dB under the bass: de-ess output %.3f dBFS (input -26)\n", levelAt (y, 7000.0));
        CHECK (std::abs (levelAt (y, 7000.0) + 26.0) < 0.05);
    }
    CHECK (std::abs (lf[1] - lf[0]) < 0.1);
}

TEST_CASE ("delta and block size")
{
    Params p; p.loudness = 0.8; p.ceilingDb = -1.0; p.style = loud;
    const auto g = sine (80.0, -6.0);
    const auto y = run (p, 48000, g).first;
    p.delta = true;
    const auto d = run (p, 48000, g).first;
    const int L = latency();
    double e = 0; for (size_t i = (size_t) L; i < y.size(); ++i) e = std::max (e, std::abs ((double) y[i] + d[i] - (double) (float) (dbToGain (loudnessGainDb (0.8)) * g (i - (size_t) L).first)));
    p.delta = false; p.style = deess;
    const auto a = run (p, 30000, noise (-3.0, 11), 512).first;
    const auto b = run (p, 30000, noise (-3.0, 11), 37).first;
    double eb = 0; for (size_t i = 0; i < a.size(); ++i) eb = std::max (eb, (double) std::abs (a[i] - b[i]));
    std::printf ("max |y + delta - delayed input| %.3g; block 512 vs 37 max diff %.3g\n", e, eb);
    CHECK (e < 1.0e-5);
    CHECK (eb < 1.0e-9);
}
