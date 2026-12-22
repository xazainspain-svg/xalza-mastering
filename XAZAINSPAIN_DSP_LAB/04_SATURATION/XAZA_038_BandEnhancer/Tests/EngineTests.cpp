// XAZA BAND ENHANCER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/BandEnhancerEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::bde;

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

Params flat() { Params p; p.gainDb.fill (0.0); return p; }

TEST_CASE ("All gains 0 dB or mix 0: output = input delayed by the latency, bit-exact", "[neutral]")
{
    const int L = latency();
    auto noise = [s = 1u] (size_t) mutable { s = s * 1664525u + 1013904223u; const double v = ((double) (s >> 8) / 16777216.0 - 0.5); return std::pair<double, double> { v, -0.7 * v }; };
    Params a = flat(); a.driveDb = 18.0;
    Params b; b.gainDb = { 6, 3, 9, 6, 12 }; b.mix = 0.0;
    for (const auto& p : { a, b })
    {
        const auto [l, r] = run (p, 20000, noise);
        auto ref = noise; std::vector<float> x (20000); auto g = noise;
        for (size_t i = 0; i < x.size(); ++i) x[i] = (float) g (i).first;
        for (size_t i = (size_t) L; i < x.size(); ++i) REQUIRE (l[i] == x[i - (size_t) L]);
    }
}

TEST_CASE ("Antiderivatives match the curves (numerical derivative)", "[curves]")
{
    double worst = 0.0;
    for (Mode m : { Mode::Clean, Mode::Soft, Mode::Warm, Mode::Rectify })
        for (double u = -6.0; u <= 6.0; u += 0.05)
        {
            const double h = 1.0e-5, d = (modeA (m, u + h) - modeA (m, u - h)) / (2 * h);
            worst = std::max (worst, std::abs (d - modeF (m, u)));
        }
    std::printf ("[curves] worst |A' - f| = %.2e\n", worst);
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Small-signal response = 1 + sum (G_k - 1) BP_k, every mode", "[response]")
{
    Params p; p.gainDb = { 6, -3, 4, 8, 10 }; p.width = 1.5; p.driveDb = 12.0;
    double worst = 0.0;
    for (Mode m : { Mode::Clean, Mode::Soft, Mode::Warm, Mode::Rectify })
    {
        p.mode = m;
        for (double f : { 60.0, 250.0, 1000.0, 3000.0, 8000.0, 14000.0 })
        {
            const auto [l, r] = run (p, 48000, sine (f, -80.0));
            worst = std::max (worst, std::abs ((levelAt (l, f) + 80.0) - smallSignalDb (p, fs, f)));
        }
    }
    std::printf ("[response] worst deviation = %.4f dB\n", worst);
    REQUIRE (worst < 0.02);
}

TEST_CASE ("Saturation stays in its band: a 100 Hz band leaves a 5 kHz tone linear", "[selective]")
{
    Params p = flat(); p.gainDb[0] = 12.0; p.freqHz[0] = 100.0; p.width = 2.0; p.driveDb = 24.0; p.mode = Mode::Soft;
    auto two = [] (size_t i) { const double t = (double) i / fs; const double v = 0.3 * std::sin (twoPi * 100.0 * t) + 0.1 * std::sin (twoPi * 5000.0 * t); return std::pair<double, double> { v, v }; };
    const auto [l, r] = run (p, 96000, two);
    const double h3 = levelAt (l, 300.0) - levelAt (l, 100.0);
    const double im = levelAt (l, 5000.0 + 200.0) - levelAt (l, 5000.0);
    std::printf ("[selective] H3 of 100 Hz = %.1f dBc, IMD 5.2 kHz = %.1f dBc\n", h3, im);
    REQUIRE (h3 > -40.0);
    REQUIRE (im < -70.0);
}

TEST_CASE ("Rectify adds even harmonics; Soft only odd", "[modes]")
{
    Params p = flat(); p.gainDb[2] = 12.0; p.freqHz[2] = 1000.0; p.driveDb = 18.0;
    p.mode = Mode::Soft;
    auto [a, a2] = run (p, 96000, sine (1000.0, -12.0));
    p.mode = Mode::Rectify;
    auto [b, b2] = run (p, 96000, sine (1000.0, -12.0));
    const double sH2 = levelAt (a, 2000.0) - levelAt (a, 1000.0), sH3 = levelAt (a, 3000.0) - levelAt (a, 1000.0);
    const double rH2 = levelAt (b, 2000.0) - levelAt (b, 1000.0);
    std::printf ("[modes] Soft H2 %.1f H3 %.1f dBc, Rectify H2 %.1f dBc\n", sH2, sH3, rH2);
    REQUIRE (sH2 < -100.0);
    REQUIRE (sH3 > -50.0);
    REQUIRE (rH2 > -40.0);
}

TEST_CASE ("Aliasing: 15 kHz band, 15 kHz at -6 dBFS, drive +12 (checked), +24 reported", "[alias]")
{
    for (double dr : { 12.0, 24.0 })
    {
        Params p = flat(); p.gainDb[4] = 12.0; p.freqHz[4] = 15000.0; p.driveDb = dr; p.mode = Mode::Soft;
        const auto [l, r] = run (p, 96000, sine (15000.0, -6.0));
        const double fund = levelAt (l, 15000.0);
        double worst = -300.0;
        for (int k = 2; k <= 9; ++k)
        {
            double f = std::fmod (15000.0 * k, fs); if (f > fs / 2) f = fs - f;
            if (std::abs (f - 15000.0) < 50.0 || f < 20.0) continue;
            if (k * 15000.0 < fs / 2) continue;
            worst = std::max (worst, levelAt (l, f) - fund);
        }
        std::printf ("[alias] drive +%.0f: worst alias %.1f dBc\n", dr, worst);
        if (dr <= 12.0) REQUIRE (worst < -90.0);
    }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.gainDb = { 6, 3, 9, 6, 12 }; p.mode = Mode::Warm;
    const auto a = run (p, 30000, sine (440.0, -6.0), 512).first;
    const auto b = run (p, 30000, sine (440.0, -6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
}
