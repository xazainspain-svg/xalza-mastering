// XAZA FINISH LIMITER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/FinishLimiterEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::fnl;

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


TEST_CASE ("below the ceiling, no Enhance, no dither: output is the input delayed, bit for bit")
{
    Params p; p.ceilingDb = 0.0;
    const auto g = sine (1000.0, -12.0);
    const auto y = run (p, 48000, g).first;
    const int L = latency();
    bool same = true;
    for (size_t i = (size_t) L; i < y.size(); ++i) same = same && y[i] == (float) g (i - (size_t) L).first;
    std::printf ("latency %d samples @48k, bit-exact delayed copy: %s\n", L, same ? "yes" : "no");
    CHECK (L == 96);
    CHECK (same);
}

TEST_CASE ("sample peak never exceeds the ceiling, with Enhance and with dither")
{
    for (int wl : { (int) wlOff, (int) wl16 })
        for (double ce : { -0.3, -6.0 })
        {
            Params p; p.inputDb = 18.0; p.ceilingDb = ce; p.enhance = 1.0; p.wordLength = wl; p.shaping = true; p.link = 0.0;
            const auto [l, r] = run (p, 96000, noise (-6.0, 5));
            const auto s = run (p, 96000, sine (60.0, -6.0)).first;
            const double pk = std::max ({ peakAll (l), peakAll (r), peakAll (s) });
            std::printf ("word length %d ceiling %+.1f: peak %.6f dBFS\n", bitsOf (wl), ce, gainToDb (pk));
            CHECK (pk <= dbToGain (ce) * (1.0 + 1.0e-6));
        }
}

TEST_CASE ("Enhance lifts quiet passages more than loud ones, as specified")
{
    for (double lv : { -30.0, -10.0 })
    {
        Params p; p.ceilingDb = 0.0; p.enhance = 1.0;
        const double out = levelAt (run (p, 96000, sine (1000.0, lv)).first, 1000.0);
        const double rms = lv - 3.0103, expect = std::clamp (0.5 * (-6.0 - rms), 0.0, 6.0);
        std::printf ("Enhance 100 %%, 1 kHz %.0f dBFS: lift %+.3f dB (expected %+.3f)\n", lv, out - lv, expect);
        CHECK (std::abs (out - lv - expect) < 0.05);
    }
}

namespace
{
double rmsDb (const std::vector<float>& y) { double s = 0; for (size_t i = y.size() / 2; i < y.size(); ++i) s += (double) y[i] * y[i]; return 10.0 * std::log10 (s / (double) (y.size() - y.size() / 2)); }
double lowBandDb (const std::vector<float>& y)
{   // boxcar of 24 samples (first null 2 kHz) as a crude low-pass
    std::vector<float> f (y.size(), 0.0f); double acc = 0;
    for (size_t i = 0; i < y.size(); ++i) { acc += y[i]; if (i >= 24) acc -= y[i - 24]; f[i] = (float) (acc / 24.0); }
    return rmsDb (f);
}
}

TEST_CASE ("16-bit TPDF dither: noise at theory, output on the grid, shaping moves noise up")
{
    Params p; p.wordLength = wl16;
    const auto silent = [] (size_t) { return std::pair<double, double> { 0.0, 0.0 }; };
    const auto flat = run (p, 96000, silent).first;
    p.shaping = true;
    const auto shaped = run (p, 96000, silent).first;
    const double D = std::ldexp (1.0, -15);
    bool onGrid = true;
    for (float v : flat) onGrid = onGrid && std::abs ((double) v / D - std::round ((double) v / D)) < 1.0e-6;
    std::printf ("TPDF 16 bit: noise %.2f dBFS RMS (theory %.2f), on grid %s; below ~2 kHz flat %.2f, shaped %.2f dBFS\n",
                 rmsDb (flat), gainToDb (D / 2.0), onGrid ? "yes" : "no", lowBandDb (flat), lowBandDb (shaped));
    CHECK (std::abs (rmsDb (flat) - gainToDb (D / 2.0)) < 0.3);
    CHECK (onGrid);
    CHECK (lowBandDb (shaped) < lowBandDb (flat) - 6.0);
}

TEST_CASE ("Gain Match, delta and block size")
{
    Params p; p.inputDb = 6.0; p.ceilingDb = 0.0; p.gainMatch = true;
    const auto g = sine (1000.0, -20.0);
    const auto y = run (p, 48000, g).first;
    const int L = latency();
    double em = 0; for (size_t i = (size_t) L; i < y.size(); ++i) em = std::max (em, std::abs ((double) y[i] - g (i - (size_t) L).first));
    Params q; q.inputDb = 12.0; q.ceilingDb = -1.0;
    const auto g2 = sine (80.0, -6.0);
    const auto a = run (q, 48000, g2).first;
    q.delta = true;
    const auto d = run (q, 48000, g2).first;
    double ed = 0; for (size_t i = (size_t) L; i < a.size(); ++i) ed = std::max (ed, std::abs ((double) a[i] + d[i] - (double) (float) (dbToGain (12.0) * g2 (i - (size_t) L).first)));
    Params r; r.inputDb = 10.0; r.enhance = 0.7; r.wordLength = wl16; r.shaping = true;
    const auto b1 = run (r, 30000, noise (-6.0, 11), 512).first;
    const auto b2 = run (r, 30000, noise (-6.0, 11), 37).first;
    double eb = 0; for (size_t i = 0; i < b1.size(); ++i) eb = std::max (eb, (double) std::abs (b1[i] - b2[i]));
    std::printf ("Gain Match max |y - x_d| %.3g; max |y + delta - u_d| %.3g; block 512 vs 37 max diff %.3g\n", em, ed, eb);
    CHECK (em < 1.0e-6);
    CHECK (ed < 1.0e-5);
    CHECK (eb < 1.0e-9);
}
