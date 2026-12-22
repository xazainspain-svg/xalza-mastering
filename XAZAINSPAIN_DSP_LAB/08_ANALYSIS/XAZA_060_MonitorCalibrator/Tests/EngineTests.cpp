// XAZA MONITOR CALIBRATOR - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MonitorCalibratorEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace xaza::mcal;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

std::vector<Point> gMeas;   // measurement used by run()
std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.setMeasurement (gMeas); e.snapParams (p); e.applyMeasurementNow();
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

int latency (bool linear = false) { Engine e; e.prepare (fs, 512, 2); return e.latencyFor (linear); }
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
double bellDb (double f, double f0, double gainDb, double q)
{   // RBJ peaking magnitude, evaluated in the analog prototype (a "room" for the tests)
    const double r = f / f0, A = gainDb / 40.0;
    const double a = std::pow (10.0, A);
    const double num = std::pow (1 - r * r, 2) + std::pow (r * a / q, 2), den = std::pow (1 - r * r, 2) + std::pow (r / (a * q), 2);
    return 10.0 * std::log10 (num / den);
}
std::vector<Point> room()
{
    std::vector<Point> m;
    for (double f = 20.0; f <= 20000.0; f *= std::exp2 (1.0 / 24.0)) m.push_back ({ f, 3.0 + bellDb (f, 80.0, 8.0, 2.0) + bellDb (f, 3000.0, -5.0, 1.5) });
    return m;
}
double kernelDb (const std::vector<double>& h, double f)
{
    std::complex<double> a {};
    for (size_t i = 0; i < h.size(); ++i) a += h[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
    return gainToDb (std::max (std::abs (a), 1.0e-15));
}
struct Designed { std::vector<double> k; const std::vector<double>& kernel() const { return k; } };
Designed designed (const std::vector<Point>& m, const Params& p)
{
    Engine e; e.prepare (fs, 512, 2); e.setMeasurement (m); e.snapParams (p); e.applyMeasurementNow(); return { e.kernel() };
}
} // namespace

TEST_CASE ("parser reads frequency / dB lines and skips the rest")
{
    const auto m = parseMeasurement ("* header\nFreq(Hz) SPL(dB)\n20, 70.5, 10\n1000\t75\n\n500 72.0 -45\nfoo bar\n");
    std::printf ("parsed %zu points: %.0f Hz %.1f dB, %.0f Hz %.1f dB, %.0f Hz %.1f dB\n", m.size(), m[0].hz, m[0].db, m[1].hz, m[1].db, m[2].hz, m[2].db);
    REQUIRE (m.size() == 3);
    CHECK (m[0].hz == 20.0); CHECK (m[1].hz == 500.0); CHECK (m[2].db == 75.0);
}

TEST_CASE ("no measurement and no tilt: output is the input delayed, both phase modes")
{
    gMeas.clear();
    for (bool lin : { false, true })
    {
        Params p; p.linearPhase = lin;
        const auto y = run (p, 48000, noise (-12.0, 3)).first;
        const int L = latency (lin);
        const auto g2 = noise (-12.0, 3);   // same sequence (noise() keeps its state per generator)
        std::vector<double> x (y.size()); for (auto& v : x) v = (double) (float) g2 (0).first;
        double e = 0; for (size_t i = (size_t) L; i < y.size(); ++i) e = std::max (e, std::abs ((double) y[i] - x[i - (size_t) L]));
        std::printf ("%s phase: latency %d samples, max |y - x delayed| %.3g\n", lin ? "linear" : "minimum", L, e);
        CHECK (L == (lin ? 4096 / 2 + 256 : 256));
        CHECK (e < 1.0e-6);
    }
}

TEST_CASE ("the correction flattens a measured room response")
{
    const auto m = room();
    for (bool lin : { false, true })
    {
        Params p; p.smoothing = 3; p.maxBoostDb = 12.0; p.safeGain = false; p.linearPhase = lin;
        const auto e = designed (m, p);
        double worst = 0, worstF = 0, ref = 0; int nr = 0;
        std::vector<std::pair<double, double>> res;
        for (double f = 40.0; f <= 16000.0; f *= std::exp2 (1.0 / 6.0)) res.push_back ({ f, measuredAt (m, f) + kernelDb (e.kernel(), f) });
        for (auto& [f, v] : res) if (f >= 200 && f <= 2000) { ref += v; ++nr; }
        ref /= nr;
        for (auto& [f, v] : res) if (std::abs (v - ref) > worst) { worst = std::abs (v - ref); worstF = f; }
        std::printf ("%s phase: measured + correction 40 Hz-16 kHz within +-%.2f dB (worst at %.0f Hz); correction at 80 Hz %.2f dB, 3 kHz %.2f dB\n",
                     lin ? "linear" : "minimum", worst, worstF, kernelDb (e.kernel(), 80.0), kernelDb (e.kernel(), 3000.0));
        CHECK (worst < 0.75);
    }
}

TEST_CASE ("boost limit, safe gain and tilt")
{
    std::vector<Point> dip;
    for (double f = 20.0; f <= 20000.0; f *= std::exp2 (1.0 / 24.0)) dip.push_back ({ f, bellDb (f, 200.0, -15.0, 2.0) });
    Params p; p.smoothing = 3; p.maxBoostDb = 6.0; p.safeGain = false;
    const auto a = designed (dip, p);
    const double boost = kernelDb (a.kernel(), 200.0);
    p.safeGain = true;
    const auto b = designed (dip, p);
    double mx = -100; for (double f = 20; f < 20000; f *= std::exp2 (1.0 / 24.0)) mx = std::max (mx, kernelDb (b.kernel(), f));
    Params t; t.tiltDbOct = -1.0; t.safeGain = false;
    const auto c = designed ({}, t);
    std::printf ("-15 dB dip at 200 Hz, max boost 6: correction %.2f dB; safe gain: max %.2f dB; tilt -1 dB/oct: 125 Hz %+.2f, 1 kHz %+.2f, 8 kHz %+.2f dB\n",
                 boost, mx, kernelDb (c.kernel(), 125.0), kernelDb (c.kernel(), 1000.0), kernelDb (c.kernel(), 8000.0));
    CHECK (std::abs (boost - 6.0) < 0.2);
    CHECK (mx < 0.1);
    CHECK (std::abs (kernelDb (c.kernel(), 125.0) - 3.0) < 0.2);
    CHECK (std::abs (kernelDb (c.kernel(), 8000.0) + 3.0) < 0.2);
}

TEST_CASE ("minimum phase is front-loaded, linear phase is symmetric; block size")
{
    const auto m = room();
    Params p; p.smoothing = 2;
    const auto a = designed (m, p);
    size_t pk = 0; for (size_t i = 0; i < a.kernel().size(); ++i) if (std::abs (a.kernel()[i]) > std::abs (a.kernel()[pk])) pk = i;
    p.linearPhase = true;
    const auto b = designed (m, p);
    const auto& h = b.kernel(); const size_t N = h.size();
    double asym = 0; for (size_t i = 1; i < N / 2; ++i) asym = std::max (asym, std::abs (h[N / 2 - i] - h[N / 2 + i]));
    gMeas = m; Params q; q.smoothing = 1;
    const auto y1 = run (q, 30000, noise (-6.0, 11), 512).first;
    const auto y2 = run (q, 30000, noise (-6.0, 11), 37).first;
    double eb = 0; for (size_t i = 0; i < y1.size(); ++i) eb = std::max (eb, (double) std::abs (y1[i] - y2[i]));
    std::printf ("minimum phase peak at sample %zu; linear phase max asymmetry %.3g; block 512 vs 37 max diff %.3g\n", pk, asym, eb);
    CHECK (pk < 32);
    CHECK (asym < 1.0e-6);   // FFT rounding (kernel peak ~1)
    CHECK (eb < 1.0e-9);
}
