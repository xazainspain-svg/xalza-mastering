// XAZA TUBE OPTO COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TubeOptoCompEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::tub;

namespace
{
constexpr double fs = 48000.0;
constexpr size_t L = 47;   // latency
using Gen = std::function<std::pair<double, double> (size_t)>;

std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { const auto [a, b] = gen (i); l[i] = (float) a; r[i] = (float) b; }
    for (size_t s = 0; s < n; s += (size_t) block)
    {
        float* ch[2] = { l.data() + s, r.data() + s };
        e.process (ch, (int) std::min ((size_t) block, n - s));
    }
    return { l, r };
}

Gen dc (double v) { return [v] (size_t) { return std::pair<double, double> { v, v }; }; }
Gen sine (double hz, double a) { return [hz, a] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / fs); return std::pair<double, double> { v, v }; }; }

double amp (const std::vector<float>& x, size_t from, double hz)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < (size_t) fs; ++i) { const double ph = twoPi * hz * (double) i / fs; re += x[from + i] * std::cos (ph); im += x[from + i] * std::sin (ph); }
    return (hz > 0.0 ? 2.0 : 1.0) * std::sqrt (re * re + im * im) / fs;
}
} // namespace

TEST_CASE ("Colour 0, below the knee: output = input delayed, bit exact", "[pass]")
{
    Gen sig = [] (size_t i) { return std::pair<double, double> { 0.04 * std::sin (twoPi * 440.0 * (double) i / fs), 0.03 * std::sin (twoPi * 97.0 * (double) i / fs) }; };
    Params p;   // threshold -20, knee 10 -> compression starts at -25 dB; peaks -28 dBFS
    const auto [l, r] = run (p, 48000, sig);
    bool same = true;
    for (size_t i = L; i < l.size(); ++i) { const auto [a, b] = sig (i - L); same = same && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples; colour 0, peaks -28 dBFS: output = delayed input: %s\n", (int) L, same ? "yes" : "no");
    REQUIRE (same);
}

TEST_CASE ("Static curve against the formula", "[static]")
{
    for (double ratio : { 1.5, 3.0, 10.0 })
    {
        Params p; p.thresholdDb = -24.0; p.ratio = ratio; p.attackMs = 0.5; p.releaseMs = 50.0; p.outputDb = 2.0;
        double worst = 0.0;
        for (double inDb = -48.0; inDb <= 0.01; inDb += 3.0)
        {
            const auto [l, r] = run (p, 3 * 48000, dc (dbToGain (inDb)));
            worst = std::max (worst, std::abs (gainToDb (std::abs ((double) l.back())) - steadyOutputDb (inDb, p)));
        }
        std::printf ("ratio %.1f, knee 10 dB: worst error vs formula %.4f dB\n", ratio, worst);
        REQUIRE (worst < 0.01);
    }
}

TEST_CASE ("Attack; release memory after short and long compression", "[times]")
{
    // threshold -40, ratio 10: 0 dBFS DC gives about -33 dB of gain; then -60 dBFS. Release 200 ms.
    auto releaseTau = [] (size_t burst, double& att)
    {
        Params p; p.thresholdDb = -40.0; p.ratio = 10.0; p.attackMs = 5.0; p.releaseMs = 200.0;
        Gen g = [burst] (size_t i) { const double v = (i >= 4800 && i < 4800 + burst) ? 1.0 : 0.001; return std::pair<double, double> { v, v }; };
        const size_t n = 4800 + burst + 10 * 48000;
        const auto [l, r] = run (p, n, g);
        auto gainAt = [&] (size_t i) { return gainToDb (std::abs ((double) l[i + L]) / (i >= 4800 && i < 4800 + burst ? 1.0 : 0.001)); };
        const double target = staticGainDb (0.0, p);
        size_t ia = 4800; while (gainAt (ia) > 0.632 * target) ++ia;
        att = (double) (ia - 4800) / fs * 1000.0;
        size_t r0 = 4800 + burst; while (gainAt (r0) < -20.0) ++r0;
        size_t ir = r0; while (gainAt (ir) < -20.0 / std::exp (1.0)) ++ir;
        return (double) (ir - r0) / fs * 1000.0;
    };
    double a1 = 0.0, a2 = 0.0;
    const double tShort = releaseTau (4800, a1), tLong = releaseTau (8 * 48000, a2);
    // memory after the burst: short about 1 - e^(-0.1 / 2) = 0.05 (tau x 1.2), long 1 - e^(-8 / 2) = 0.98 (tau x 4.9);
    // it discharges with 5 s during the measured second, so the long case lands between x4 and x4.9
    std::printf ("attack 5 ms: 63 %% after %.2f ms (5 ms RMS window adds delay); release 200 ms, -20 -> -20/e dB: after 0.1 s burst %.1f ms, after 8 s burst %.1f ms\n", a1, tShort, tLong);
    REQUIRE (a1 > 5.0); REQUIRE (a1 < 9.0);
    REQUIRE (tShort > 200.0); REQUIRE (tShort < 260.0);
    REQUIRE (tLong > 800.0); REQUIRE (tLong < 990.0);
}

TEST_CASE ("Sidechain high-pass: bass compresses less", "[sidechain]")
{
    auto gr = [] (double hz)
    {
        Params p; p.thresholdDb = -24.0; p.ratio = 4.0; p.sidechainHpfHz = hz;
        const auto [l, r] = run (p, 3 * 48000, sine (50.0, 0.5));
        double a = 0.0; for (size_t i = 2 * 48000; i < l.size(); ++i) a = std::max (a, (double) std::abs (l[i]));
        return gainToDb (a / 0.5);
    };
    const double off = gr (0.0), on = gr (200.0);
    std::printf ("50 Hz -6 dBFS: gain with SC HPF off %.2f dB, 200 Hz %.2f dB\n", off, on);
    REQUIRE (off < -8.0);
    REQUIRE (on > -0.5);
}

TEST_CASE ("Colour: mostly 2nd harmonic, scales with the amount; no DC; aliasing; unity small-signal gain", "[colour]")
{
    Params p; p.thresholdDb = 0.0; p.ratio = 1.5;   // compressor idle at -6 dBFS
    double h2full = 0.0, h2abs = 0.0;
    for (double c : { 1.0, 0.5 })
    {
        p.colour = c;
        const auto s = run (p, 96000, sine (1000.0, 0.001)).first;
        const double g = gainToDb (amp (s, 48000, 1000.0) / 0.001);
        const auto y = run (p, 96000, sine (1000.0, 0.5)).first;
        const double f = amp (y, 48000, 1000.0), h2 = gainToDb (amp (y, 48000, 2000.0) / f, -300.0), h3 = gainToDb (amp (y, 48000, 3000.0) / f, -300.0), d = gainToDb (amp (y, 48000, 0.0), -300.0);
        const auto a = run (p, 96000, sine (15000.0, 0.5)).first;
        const double fa = amp (a, 48000, 15000.0);
        double alias = -300.0;
        for (double hz : { 3000.0, 9000.0, 21000.0, 6000.0, 12000.0, 18000.0 }) alias = std::max (alias, gainToDb (amp (a, 48000, hz) / fa, -300.0));
        std::printf ("colour %3.0f %%: -60 dBFS gain %.4f dB; -6 dBFS 1 kHz: H2 %.1f dBc, H3 %.1f dBc, DC %.1f dBFS; 15 kHz worst alias %.1f dBc\n", c * 100, g, h2, h3, d, alias);
        REQUIRE (std::abs (g) < 0.01);
        REQUIRE (d < -80.0);
        REQUIRE (alias < -80.0);
        REQUIRE (h2 > h3);
        const double a2 = amp (y, 48000, 2000.0);
        if (c == 1.0) { h2full = h2; h2abs = a2; }
        else
        {
            std::printf ("H2 amplitude 100 %% / 50 %%: %.3f dB (half the distortion = 6.02 dB)\n", gainToDb (h2abs / a2));
            REQUIRE (std::abs (gainToDb (h2abs / a2) - 6.02) < 0.05);
        }
    }
}

TEST_CASE ("M/S: the Side is not pulled down by a loud Mid; Link does", "[stereo]")
{
    Gen g = [] (size_t) { return std::pair<double, double> { 0.5 + 0.01, 0.5 - 0.01 }; };
    Params p; p.thresholdDb = -30.0;
    p.stereo = Stereo::MidSide;
    const auto [l1, r1] = run (p, 3 * 48000, g);
    p.stereo = Stereo::Link;
    const auto [l2, r2] = run (p, 3 * 48000, g);
    const double sMs = 0.5 * ((double) l1.back() - (double) r1.back()), sLink = 0.5 * ((double) l2.back() - (double) r2.back());
    std::printf ("Side 0.01 under a 0.5 Mid: M/S gain %.4f dB, Link gain %.2f dB\n", gainToDb (sMs / 0.01), gainToDb (sLink / 0.01));
    REQUIRE (std::abs (gainToDb (sMs / 0.01)) < 0.001);
    REQUIRE (gainToDb (sLink / 0.01) < -10.0);
}

TEST_CASE ("Mix 0 is the delayed dry signal; output independent of block size", "[mix][blocks]")
{
    Params p; p.thresholdDb = -30.0; p.colour = 1.0; p.outputDb = 6.0; p.mix = 0.0;
    const Gen s = sine (220.0, 0.5);
    const auto a = run (p, 48000, s).first;
    double err = 0.0;
    for (size_t i = L; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) s (i - L).first));
    std::printf ("Mix 0: max |out - delayed in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    p.mix = 0.6; p.colour = 0.7; p.stereo = Stereo::MidSide; p.sidechainHpfHz = 90.0;
    Gen st = [] (size_t i) { return std::pair<double, double> { 0.5 * std::sin (twoPi * 220.0 * (double) i / fs), 0.3 * std::sin (twoPi * 330.0 * (double) i / fs) }; };
    const auto b1 = run (p, 48000, st, 512), b2 = run (p, 48000, st, 37), b3 = run (p, 48000, st, 1);
    double d = 0.0;
    for (size_t i = 0; i < b1.first.size(); ++i) d = std::max ({ d, (double) std::abs (b1.first[i] - b2.first[i]), (double) std::abs (b1.second[i] - b3.second[i]) });
    std::printf ("blocks 512 / 37 / 1: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
