// XAZA ZERO CLIP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ZeroClipEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::zcl;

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


} // namespace

double peakOf (const std::vector<float>& y) { double m = 0; for (size_t i = y.size() / 2; i < y.size(); ++i) m = std::max (m, (double) std::abs (y[i])); return m; }
const char* shapeName (Shape s) { static const char* n[] = { "hard", "cubic", "tanh", "alg" }; return n[(int) s]; }

double aliasWorst (const std::vector<float>& l, double f0)
{
    const double fund = levelAt (l, f0);
    double worst = -300.0;
    for (int k = 2; k <= 15; ++k)
    {
        if (k * f0 < fs / 2) continue;
        double f = std::fmod (f0 * k, fs); if (f > fs / 2) f = fs - f;
        if (f < 20.0 || f > 20000.0 || std::abs (f - f0) < 50.0) continue;
        worst = std::max (worst, levelAt (l, f) - fund);
    }
    return worst;
}

double phaseAt (const std::vector<float>& y, double f)
{
    const size_t n = y.size() / 2, s0 = y.size() - n;
    std::complex<double> a {};
    for (size_t i = 0; i < n; ++i)
    {
        const double t = twoPi * (double) i / (double) (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a += w * (double) y[s0 + i] * std::polar (1.0, -twoPi * f / fs * (double) (s0 + i));
    }
    return std::arg (a);
}
const char* osName (int o) { static const char* n[] = { "Off", "2x", "4x", "8x" }; return n[o]; }

TEST_CASE ("Half-band design: passband flat, image band rejected", "[halfband]")
{
    const std::vector<double> cf[3] = { halfbandCoefs (10, 0.0417), halfbandCoefs (6, 0.14), halfbandCoefs (4, 0.19) };
    const double tb[3] = { 0.0417, 0.14, 0.19 };
    for (int k = 0; k < 3; ++k)
    {
        double pass = 0.0, stop = -400.0;
        for (int i = 0; i <= 4000; ++i)
        {
            const double f = 0.5 * i / 4000.0;   // of the high rate
            const auto z1 = std::polar (1.0, -twoPi * f), z2 = z1 * z1;
            std::complex<double> A0 (1.0), A1 (1.0);
            for (size_t j = 0; j < cf[k].size(); ++j) ((j % 2 == 0) ? A0 : A1) *= (cf[k][j] + z2) / (1.0 + cf[k][j] * z2);
            const double m = gainToDb (std::abs (0.5 * (A0 + z1 * A1)));
            if (f <= 0.25 - tb[k]) pass = std::max (pass, std::abs (m));
            if (f >= 0.25 + tb[k]) stop = std::max (stop, m);
        }
        std::printf ("[halfband] stage %d (%zu coefs, transition %.4f): passband ripple %.2e dB, stopband %.1f dB\n", k, cf[k].size(), tb[k], pass, stop);
        REQUIRE (pass < 1.0e-6);
        REQUIRE (stop < -90.0);
    }
}

TEST_CASE ("Off: zero latency, bit-exact below the ceiling; oversampled paths flat in magnitude", "[linear]")
{
    Engine e; e.prepare (fs, 512, 2);
    REQUIRE (e.latencyFor (0) == 0);
    {
        Params p; p.shape = Shape::Hard;
        const auto y = run (p, 48000, sine (15000.0, -0.5)).first;
        auto g = sine (15000.0, -0.5);
        for (size_t i = 0; i < y.size(); ++i) REQUIRE (y[i] == (float) g (i).first);
    }
    for (int o = 1; o <= 3; ++o)
    {
        Params p; p.shape = Shape::Hard; p.oversampling = o;
        double worst = 0.0;
        for (double f : { 20.0, 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 18000.0, 20000.0 })
            worst = std::max (worst, std::abs (levelAt (run (p, 48000, sine (f, -20.0)).first, f) + 20.0));
        double gd[3]; int j = 0;
        for (double f : { 100.0, 1000.0, 10000.0 })
        {
            const auto y = run (p, 48000, sine (f, -20.0)).first;
            const auto x = run ({ 0.0, 0.0, Shape::Hard, 0 }, 48000, sine (f, -20.0)).first;
            const double df = 1.0;
            const auto y2 = run (p, 48000, sine (f + df, -20.0)).first;
            const auto x2 = run ({ 0.0, 0.0, Shape::Hard, 0 }, 48000, sine (f + df, -20.0)).first;
            double d1 = phaseAt (y, f) - phaseAt (x, f), d2 = phaseAt (y2, f + df) - phaseAt (x2, f + df);
            double dd = d2 - d1; while (dd > 3.14159) dd -= twoPi; while (dd < -3.14159) dd += twoPi;
            gd[j++] = -dd / (twoPi * df) * fs;
        }
        std::printf ("[linear] %s: magnitude 20 Hz-20 kHz within %.4f dB; group delay 100 Hz %.2f, 1 kHz %.2f, 10 kHz %.2f samples @48k; reported latency %d\n", osName (o), worst, gd[0], gd[1], gd[2], e.latencyFor (o));
        REQUIRE (worst < 0.001);
        REQUIRE (std::abs (gd[1] - e.latencyFor (o)) <= 0.5);
    }
}

TEST_CASE ("Off never exceeds the ceiling; oversampled peaks reported", "[ceiling]")
{
    for (Shape s : { Shape::Hard, Shape::Cubic, Shape::Tanh, Shape::Algebraic })
    {
        Params p; p.inputDb = 18.0; p.ceilingDb = -6.0; p.shape = s;
        const auto y = run (p, 48000, sine (997.0, 0.0)).first;
        double pk[4] {};
        for (int o = 1; o <= 3; ++o) { p.oversampling = o; pk[o] = gainToDb (peakOf (run (p, 48000, sine (997.0, 0.0)).first)); }
        std::printf ("[ceiling] %-5s 1 kHz +18 into -6 dBFS: sample peak Off %.4f, 2x %.3f, 4x %.3f, 8x %.3f dBFS\n", shapeName (s), gainToDb (peakOf (y)), pk[1], pk[2], pk[3]);
        REQUIRE (peakOf (y) <= dbToGain (-6.0) * (1.0 + 1.0e-6));
    }
}

TEST_CASE ("Oversampling lowers aliasing: 15 kHz and 5 kHz -6 dBFS, input +12", "[alias]")
{
    for (Shape s : { Shape::Hard, Shape::Tanh })
    {
        double a15[4], a5[4];
        for (int o = 0; o <= 3; ++o)
        {
            a15[o] = aliasWorst (run ({ 12.0, 0.0, s, o }, 96000, sine (15000.0, -6.0)).first, 15000.0);
            a5[o] = aliasWorst (run ({ 12.0, 0.0, s, o }, 96000, sine (5000.0, -6.0)).first, 5000.0);
        }
        std::printf ("[alias] %-5s worst alias below 20 kHz, 15 kHz: Off %.1f, 2x %.1f, 4x %.1f, 8x %.1f dBc; 5 kHz: Off %.1f, 2x %.1f, 4x %.1f, 8x %.1f dBc\n",
                     shapeName (s), a15[0], a15[1], a15[2], a15[3], a5[0], a5[1], a5[2], a5[3]);
        REQUIRE (a15[1] < a15[0]); REQUIRE (a15[2] < a15[1]); REQUIRE (a15[3] < a15[2]);
    }
}

TEST_CASE ("Delta and mix line up with the curve-free path; gain match", "[delta]")
{
    for (int o : { 0, 2 })
    {
        Params p; p.inputDb = 12.0; p.shape = Shape::Tanh; p.oversampling = o;
        const auto y = run (p, 48000, sine (1000.0, -6.0)).first;
        Params d = p; d.delta = true;
        const auto r = run (d, 48000, sine (1000.0, -6.0)).first;
        Params m = p; m.mix = 0.0;
        const auto u = run (m, 48000, sine (1000.0, -6.0)).first;
        double worst = 0.0;
        for (size_t i = 0; i < y.size(); ++i) worst = std::max (worst, std::abs ((double) y[i] - (double) r[i] - (double) u[i]));
        std::printf ("[delta] %s: |y - delta - (mix 0)| max %.2e\n", osName (o), worst);
        REQUIRE (worst < 1.0e-5);
    }
    Params q; q.inputDb = 12.0; q.gainMatch = true;
    const double lv = levelAt (run (q, 48000, sine (1000.0, -40.0)).first, 1000.0);
    std::printf ("[delta] gain match +12 at -40 dBFS -> %.4f dBFS\n", lv);
    REQUIRE (std::abs (lv + 40.0) < 0.001);
}

TEST_CASE ("Output independent of the host block size; mode switch is safe", "[blocks]")
{
    Params p; p.inputDb = 12.0; p.shape = Shape::Tanh; p.oversampling = 2;
    const auto a = run (p, 30000, sine (440.0, -6.0), 512).first;
    const auto b = run (p, 30000, sine (440.0, -6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
    Engine e; e.prepare (fs, 256, 2); e.snapParams (p);
    std::vector<float> l (256), r (256);
    for (int blk = 0; blk < 60; ++blk)
    {
        for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.5 * std::sin (0.05 * (blk * 256 + i)));
        p.oversampling = blk % 4; p.shape = (Shape) (blk % 4); p.ceilingDb = -(blk % 7); p.mix = (blk % 3) * 0.5; e.setParams (p);
        float* ch[2] = { l.data(), r.data() }; e.process (ch, 256);
        for (float v : l) REQUIRE (std::isfinite (v));
        for (float v : l) REQUIRE (std::abs (v) < 4.0f);
    }
}
