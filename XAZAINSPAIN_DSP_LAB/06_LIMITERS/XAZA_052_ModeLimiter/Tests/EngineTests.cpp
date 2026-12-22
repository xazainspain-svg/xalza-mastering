// XAZA MODE LIMITER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ModeLimiterEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::mdl;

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


TEST_CASE ("below the ceiling: output is the input delayed, bit for bit")
{
    Params p; p.ceilingDb = 0.0; p.isp = true;
    const auto g = sine (1000.0, -12.0);
    const auto y = run (p, 48000, g).first;
    const int L = latency();
    bool same = true;
    for (size_t i = (size_t) L; i < y.size(); ++i) same = same && y[i] == (float) g (i - (size_t) L).first;
    std::printf ("latency %d samples @48k, bit-exact delayed copy: %s\n", L, same ? "yes" : "no");
    CHECK (L == 240 + 16);
    CHECK (same);
}

TEST_CASE ("sample peak never exceeds the ceiling, every mode, ISP off and on")
{
    for (int md = 0; md < numModes; ++md)
        for (bool isp : { false, true })
        {
            Params p; p.inputDb = 18.0; p.ceilingDb = -0.3; p.mode = md; p.isp = isp; p.link = 0.0; p.releaseMs = 30.0;
            const auto [l, r] = run (p, 96000, noise (-6.0, 5));
            const auto s = run (p, 96000, sine (60.0, -6.0)).first;
            const double pk = std::max ({ peakAll (l), peakAll (r), peakAll (s) });
            std::printf ("mode %d isp %d: peak %.6f dBFS\n", md, (int) isp, gainToDb (pk));
            CHECK (pk <= dbToGain (-0.3) * (1.0 + 1.0e-6));
        }
}

namespace
{
double truePeakDb (const std::vector<float>& y)
{
    TruePeakDetector t; t.prepare (fs, 1, 8, 64);
    for (size_t i = y.size() / 2; i < y.size(); ++i) t.process (0, y[i]);
    return t.getMaxTruePeakDb();
}
}

TEST_CASE ("ISP lowers inter-sample peaks")
{
    double tp[2];
    for (int k = 0; k < 2; ++k)
    {
        Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.isp = k == 1;
        // fs/4 sine at 45 degrees: every sample is at 0.707 of the waveform peak (worst case +3 dB between samples)
        const double a = dbToGain (-6.0);
        const auto y = run (p, 96000, [&] (size_t i) { const double v = a * std::sin (twoPi * 0.25 * (double) i + 0.25 * 3.14159265358979); return std::pair<double, double> { v, v }; }).first;
        tp[k] = truePeakDb (y);
    }
    std::printf ("fs/4 sine, ceiling -1 dBFS: true peak (8x) ISP off %.2f dBTP, on %.2f dBTP\n", tp[0], tp[1]);
    CHECK (tp[0] > -1.0 + 2.5);
    CHECK (tp[1] < -1.0 + 0.1);
}

TEST_CASE ("modes: lookahead orders the distortion, Soft bends below the ceiling")
{
    double h[3];
    for (int md = 0; md < 3; ++md)
    {
        Params p; p.inputDb = 12.0; p.ceilingDb = -1.0; p.mode = md; p.releaseMs = 100.0;
        const auto y = run (p, 96000, sine (50.0, -6.0)).first;
        h[md] = levelAt (y, 150.0) - levelAt (y, 50.0);
    }
    double pk[2];
    for (int k = 0; k < 2; ++k)
    {
        Params p; p.ceilingDb = 0.0; p.mode = k == 0 ? modern : soft;
        pk[k] = gainToDb (peakOf (run (p, 96000, sine (1000.0, -3.0)).first));
    }
    std::printf ("50 Hz H3: Modern %.1f, Classic %.1f, Aggressive %.1f dBc; 1 kHz -3 dBFS under a 0 dBFS ceiling: Modern %.3f, Soft %.3f dBFS\n", h[0], h[1], h[2], pk[0], pk[1]);
    CHECK (h[1] < h[0]);
    CHECK (h[0] < h[2]);
    CHECK (std::abs (pk[0] + 3.0) < 0.01);
    const double expectSoft = -3.0 + gainToDb (softGain (dbToGain (-3.0)));
    std::printf ("Soft expected from the gain law: %.3f dBFS\n", expectSoft);
    CHECK (std::abs (pk[1] - expectSoft) < 0.02);
    CHECK (pk[1] < -3.0 - 0.1);
}

TEST_CASE ("delta and block size")
{
    Params q; q.inputDb = 12.0; q.ceilingDb = -1.0; q.mode = soft;
    const auto g2 = sine (80.0, -6.0);
    const auto a = run (q, 48000, g2).first;
    q.delta = true;
    const auto d = run (q, 48000, g2).first;
    const int L = latency();
    double ed = 0; for (size_t i = (size_t) L; i < a.size(); ++i) ed = std::max (ed, std::abs ((double) a[i] + d[i] - (double) (float) (dbToGain (12.0) * g2 (i - (size_t) L).first)));
    Params r; r.inputDb = 10.0; r.isp = true; r.mode = classic;
    const auto b1 = run (r, 30000, noise (-6.0, 11), 512).first;
    const auto b2 = run (r, 30000, noise (-6.0, 11), 37).first;
    double eb = 0; for (size_t i = 0; i < b1.size(); ++i) eb = std::max (eb, (double) std::abs (b1[i] - b2[i]));
    std::printf ("max |y + delta - u_d| %.3g; block 512 vs 37 max diff %.3g\n", ed, eb);
    CHECK (ed < 1.0e-5);
    CHECK (eb < 1.0e-9);
}
