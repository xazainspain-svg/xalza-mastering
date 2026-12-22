// XAZA CURVE CLIP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/CurveClipEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::cvc;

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
const char* shapeName (Shape s) { static const char* n[] = { "hard", "cubic", "tanh", "alg" }; return n[(int) s]; }

TEST_CASE ("Antiderivatives match the curves; curves bounded by the ceiling", "[curves]")
{
    double worst = 0.0;
    for (Shape s : { Shape::Hard, Shape::Cubic, Shape::Tanh, Shape::Algebraic })
        for (double t = -5.0; t <= 5.0; t += 0.0113)
        {
            const double h = 1.0e-6, d = (shapeA (s, t + h) - shapeA (s, t - h)) / (2 * h);
            worst = std::max (worst, std::abs (d - shapeF (s, t)));
            REQUIRE (std::abs (shapeF (s, t)) <= 1.0);
        }
    std::printf ("[curves] worst |A' - f| = %.2e\n", worst);
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Same latency for every quality; linear below the ceiling", "[linear]")
{
    int lat[numQualities];
    double worst = 0.0;
    for (int q = 0; q < numQualities; ++q)
    {
        Params p; p.quality = q; p.inputDb = 6.0;
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p); lat[q] = e.latency();
        for (double f : { 100.0, 1000.0, 10000.0 })
            worst = std::max (worst, std::abs (levelAt (run (p, 48000, sine (f, -20.0)).first, f) - (-14.0)));
    }
    std::printf ("[linear] latency 4x/8x/16x: %d %d %d samples @48k; worst deviation from +6 dB: %.4f dB\n", lat[0], lat[1], lat[2], worst);
    REQUIRE (lat[0] == lat[1]); REQUIRE (lat[1] == lat[2]);
    REQUIRE (worst < 0.01);
}

TEST_CASE ("Delta = output - input * dry, and silent below the ceiling (Hard)", "[delta]")
{
    Params p; p.inputDb = 12.0; p.shape = Shape::Cubic;
    const auto y = run (p, 48000, sine (1000.0, -6.0)).first;
    p.delta = true;
    const auto r = run (p, 48000, sine (1000.0, -6.0)).first;
    const int L = latency();
    double worst = 0.0;
    auto g = sine (1000.0, -6.0);
    for (size_t i = (size_t) L; i < y.size(); ++i) worst = std::max (worst, std::abs ((double) y[i] - dbToGain (12.0) * (double) (float) g (i - (size_t) L).first - (double) r[i]));
    Params h; h.shape = Shape::Hard; h.delta = true;
    const auto z = run (h, 48000, sine (1000.0, -6.0)).first;
    std::printf ("[delta] |y - g x_d - delta| max %.2e; Hard below ceiling: delta peak %.1f dBFS\n", worst, gainToDb (peakOf (z)));
    REQUIRE (worst < 1.0e-5);
    REQUIRE (gainToDb (peakOf (z)) < -90.0);
}

TEST_CASE ("Gain match keeps the level of quiet material", "[match]")
{
    for (Shape s : { Shape::Hard, Shape::Tanh })
    {
        Params p; p.inputDb = 12.0; p.gainMatch = true; p.shape = s;
        const double lv = levelAt (run (p, 48000, sine (1000.0, -40.0)).first, 1000.0);
        std::printf ("[match] %s input +12, -40 dBFS sine -> %.4f dBFS\n", shapeName (s), lv);
        REQUIRE (std::abs (lv + 40.0) < 0.01);
    }
}

TEST_CASE ("Peaks: curves clip at the ceiling (sample peak after decimation reported)", "[ceiling]")
{
    for (Shape s : { Shape::Hard, Shape::Cubic, Shape::Tanh, Shape::Algebraic })
    {
        Params p; p.inputDb = 18.0; p.ceilingDb = -6.0; p.shape = s;
        const auto y = run (p, 48000, sine (1000.0, 0.0)).first;
        const double h3 = levelAt (y, 3000.0) - levelAt (y, 1000.0);
        std::printf ("[ceiling] %-5s 1 kHz 0 dBFS +18 into -6 dBFS: sample peak %.3f dBFS, H3 %.1f dBc\n", shapeName (s), gainToDb (peakOf (y)), h3);
        REQUIRE (gainToDb (peakOf (y)) < -6.0 + 2.0);
    }
}

TEST_CASE ("Aliasing falls with quality: 15 kHz -6 dBFS, Hard, input +12", "[alias]")
{
    double res[numQualities] {};
    for (int q = 0; q < numQualities; ++q)
    {
        Params p; p.inputDb = 12.0; p.quality = q;
        const auto [l, r] = run (p, 96000, sine (15000.0, -6.0));
        const double fund = levelAt (l, 15000.0);
        double worst = -300.0;
        for (int k = 2; k <= 15; ++k)
        {
            if (k * 15000.0 < fs / 2) continue;
            double f = std::fmod (15000.0 * k, fs); if (f > fs / 2) f = fs - f;
            if (f < 20.0 || f > 20000.0 || std::abs (f - 15000.0) < 50.0) continue;
            worst = std::max (worst, levelAt (l, f) - fund);
        }
        res[q] = worst;
    }
    std::printf ("[alias] Hard +12, worst alias below 20 kHz: 4x %.1f, 8x %.1f, 16x %.1f dBc\n", res[0], res[1], res[2]);
    REQUIRE (res[1] < res[0]);
    REQUIRE (res[2] < res[1]);
    REQUIRE (res[1] < -80.0);
}

TEST_CASE ("Output independent of the host block size; quality switch is safe", "[blocks]")
{
    Params p; p.inputDb = 12.0; p.shape = Shape::Tanh;
    const auto a = run (p, 30000, sine (440.0, -6.0), 512).first;
    const auto b = run (p, 30000, sine (440.0, -6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
    Engine e; e.prepare (fs, 256, 2); e.snapParams (p);
    std::vector<float> l (256), r (256);
    for (int blk = 0; blk < 60; ++blk)
    {
        for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.5 * std::sin (0.05 * (blk * 256 + i)));
        p.quality = blk % numQualities; e.setParams (p);
        float* ch[2] = { l.data(), r.data() }; e.process (ch, 256);
        for (float v : l) REQUIRE (std::isfinite (v));
        for (float v : l) REQUIRE (std::abs (v) < 4.0f);
    }
}
