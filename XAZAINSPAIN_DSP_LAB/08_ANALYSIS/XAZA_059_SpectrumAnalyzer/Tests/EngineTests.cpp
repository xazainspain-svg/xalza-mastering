// XAZA SPECTRUM ANALYZER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/SpectrumAnalyzerEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::spec;

namespace
{
constexpr double fs = 48000.0;

std::vector<float> sine (double f, double amp, int n)
{
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (amp * std::sin (twoPi * f * i / fs));
    return x;
}

void feed (Analyzer& a, const std::vector<float>& l, const std::vector<float>& r, int block = 512)
{
    for (int pos = 0; pos < (int) l.size(); pos += block) { const int n = std::min (block, (int) l.size() - pos); a.push (l.data() + pos, r.data() + pos, n); }
}

/** Ideal pink noise 20 Hz .. 20 kHz (FFT synthesis, 1/f power), period 2^18, repeated `periods` times. */
std::vector<float> pink (int periods)
{
    const int M = 1 << 18;
    Fft t; t.prepare (M);
    std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    unsigned long long seed = 5;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0; };
    for (int k = 1; k <= M / 2; ++k) { const double f = k * fs / M; if (f >= 20.0 && f <= 20000.0) X[(size_t) k] = std::polar (1.0 / std::sqrt (f), twoPi * u()); }
    std::vector<double> x ((size_t) M); t.inverseReal (X.data(), x.data());
    double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v));
    std::vector<float> o ((size_t) M * periods);
    for (size_t i = 0; i < o.size(); ++i) o[i] = (float) (0.25 * x[i % (size_t) M] / pk);
    return o;
}
} // namespace

TEST_CASE ("Engine passes the signal untouched", "[pass]")
{
    Engine e; e.prepare (fs, 2);
    std::vector<float> l = sine (997.0, 0.7, 4096), r = sine (313.0, 0.2, 4096);
    const auto l0 = l, r0 = r;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, 4096);
    REQUIRE (l == l0); REQUIRE (r == r0);
    int got = 0; double err = 0;
    e.capture.read ([&] (const float* a, const float* b, int n) { for (int i = 0; i < n; ++i) err = std::max ({ err, (double) std::abs (a[i] - l0[(size_t) (got + i)]), (double) std::abs (b[i] - r0[(size_t) (got + i)]) }); got += n; });
    std::printf ("capture: %d samples, max difference %.3g\n", got, err);
    REQUIRE (got == 4096); REQUIRE (err == 0.0);
}

TEST_CASE ("Sine level and frequency: on a bin, off a bin (readout), every FFT size", "[sine]")
{
    for (int N : { 4096, 8192, 16384, 32768 })
    {
        const double binHz = fs / N;
        for (double f : { 64.0 * binHz, 64.37 * binHz, 1000.0 / binHz * binHz, 1000.0 + 0.5 * binHz, 15000.0 + 0.25 * binHz })
        {
            Analyzer a; a.prepare (fs, N); a.setChannel (Channel::Left); a.setAverageMs (0.0);
            const auto x = sine (f, 0.5, 4 * N); feed (a, x, x);
            const auto ro = a.peakNear (f);
            const double raw = a.level (Analyzer::Curve::Average, f, 0.0, 0.0, f - binHz, f + binHz);
            std::printf ("N %5d  f %9.3f Hz: readout %9.3f Hz %+.3f dB, bin max %+.3f dB (expected -6.021)\n", N, f, ro.freqHz, ro.levelDb, raw);
            REQUIRE (std::abs (ro.freqHz - f) < 0.1 * binHz);
            REQUIRE (std::abs (ro.levelDb + 6.0206) < 0.1);
            REQUIRE (raw <= -6.0206 + 0.01); REQUIRE (raw >= -6.0206 - 1.5);   // Hann scalloping is at most 1.42 dB
        }
    }
}

TEST_CASE ("Channel modes: left-only signal", "[modes]")
{
    const int N = 8192; const double f = 1500.0 / (fs / N) * (fs / N);
    const auto l = sine (f, 0.5, 4 * N); const std::vector<float> r ((size_t) 4 * N, 0.0f);
    struct Row { Channel c; const char* name; double expect; };
    for (auto row : { Row { Channel::Left, "L", -6.02 }, Row { Channel::Right, "R", -200.0 }, Row { Channel::Mid, "M", -12.04 }, Row { Channel::Side, "S", -12.04 }, Row { Channel::MaxLR, "Max", -6.02 } })
    {
        Analyzer a; a.prepare (fs, N); a.setChannel (row.c); a.setAverageMs (0.0); feed (a, l, r);
        const double v = a.peakNear (f).levelDb;
        std::printf ("mode %-3s: %+.2f dB (expected %+.2f)\n", row.name, v, row.expect);
        if (row.expect < -100.0) REQUIRE (v < -150.0); else REQUIRE (std::abs (v - row.expect) < 0.05);
    }
}

TEST_CASE ("Pink noise with the 3 dB/oct slope reads flat (1/3 octave, integrated)", "[pink]")
{
    const auto x = pink (2);
    Analyzer a; a.prepare (fs, 8192); a.setChannel (Channel::Mid); a.setAverageMs (0.0);
    feed (a, x, x);
    double lo = 1e9, hi = -1e9;
    for (double f = 50.0; f <= 15000.0; f *= std::exp2 (1.0 / 3.0))
    {
        const double v = a.level (Analyzer::Curve::Integrated, f, 3.0, 3.0);
        lo = std::min (lo, v); hi = std::max (hi, v);
    }
    std::printf ("pink, 1/3 oct, +3 dB/oct, 50 Hz .. 15 kHz: spread %.2f dB (min %+.2f, max %+.2f), %lld frames\n", hi - lo, lo, hi, a.frameCount());
    REQUIRE (hi - lo < 1.0);
}

TEST_CASE ("Averaging time constant and peak hold", "[avg]")
{
    const int N = 4096, hop = N / 4; const double f = 100.0 * fs / N;
    Analyzer a; a.prepare (fs, N); a.setChannel (Channel::Left); a.setAverageMs (500.0);
    const auto x = sine (f, 0.5, (int) (6 * fs)); feed (a, x, x, hop);   // steady state (6 time constants... 12)
    const double vss = a.peakNear (f).levelDb;
    std::vector<float> z ((size_t) N, 0.0f); feed (a, z, z, hop);        // window now silent: each frame multiplies by a
    const double v0 = a.level (Analyzer::Curve::Average, f, 0.0, 0.0, f - 1, f + 1);
    const int k = (int) std::lround (0.5 * fs / hop);
    std::vector<float> z2 ((size_t) k * hop, 0.0f); feed (a, z2, z2, hop);
    const double v1 = a.level (Analyzer::Curve::Average, f, 0.0, 0.0, f - 1, f + 1);
    const double expect = -10.0 * std::log10 (std::exp (1.0)) * k * hop / (fs * 0.5);
    std::printf ("average 500 ms: steady %+.3f dB; decay over %d frames (%.0f ms) %+.3f dB (expected %+.3f)\n", vss, k, k * hop / fs * 1000.0, v1 - v0, expect);
    REQUIRE (std::abs (vss + 6.0206) < 0.05);
    REQUIRE (std::abs ((v1 - v0) - expect) < 0.01);
    const double pkh = a.level (Analyzer::Curve::Peak, f, 0.0, 0.0, f - 1, f + 1);
    std::printf ("peak hold after the decay: %+.3f dB\n", pkh);
    REQUIRE (std::abs (pkh - vss) < 0.05);
}

TEST_CASE ("Analysis does not depend on how the samples are pushed", "[blocks]")
{
    const auto x = sine (777.0, 0.3, 50000);
    Analyzer ref; ref.prepare (fs, 8192); ref.setAverageMs (200.0); feed (ref, x, x, 512);
    for (int b : { 1, 37, 4096 })
    {
        Analyzer a; a.prepare (fs, 8192); a.setAverageMs (200.0); feed (a, x, x, b);
        double err = 0; for (double f = 30; f < 20000; f *= 1.1) err = std::max (err, std::abs (a.level (Analyzer::Curve::Average, f, 6.0, 0.0) - ref.level (Analyzer::Curve::Average, f, 6.0, 0.0)));
        std::printf ("push block %d: max curve difference %.3g dB\n", b, err);
        REQUIRE (err == 0.0);
    }
}
