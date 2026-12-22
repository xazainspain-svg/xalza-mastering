// XAZA OPTO COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/OptoCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::opto;

namespace
{
constexpr double fs = 48000.0;

double steady (Engine& e, double inDb, int n)
{
    std::vector<float> l ((size_t) n, (float) dbToGain (inDb)), r = l;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, n);
    return gainToDb (std::abs ((double) l.back()));
}

/** Gain (dB) trace: DC at `burstDb` for `burstS`, then -60 dBFS; returns gain per sample after the burst. */
std::vector<double> recovery (const Params& p, double burstDb, double burstS, double afterS)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    const int nb = (int) (burstS * fs), na = (int) (afterS * fs);
    std::vector<double> g ((size_t) (na + 1));
    for (int i = 0; i < nb + na; ++i)
    {
        const double inDb = i < nb ? burstDb : -60.0;
        float l = (float) dbToGain (inDb), r = l; float* ch[2] = { &l, &r };
        e.process (ch, 1);
        if (i >= nb - 1) g[(size_t) (i - nb + 1)] = gainToDb (std::abs ((double) l)) - inDb;
    }
    return g;
}

double timeToRecover (const std::vector<double>& g, double fraction)
{
    const double start = g[0];
    for (size_t i = 1; i < g.size(); ++i) if (g[i] >= start * (1.0 - fraction)) return (double) i / fs;
    return -1.0;
}

std::vector<float> runSine (const Params& p, double hz, double peak, double seconds, int block)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    const size_t n = (size_t) (fs * seconds);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { l[i] = (float) (peak * std::sin (twoPi * hz * (double) i / fs)); r[i] = (float) (0.8 * l[i]); }
    for (size_t s = 0; s < n; s += (size_t) block)
    {
        float* ch[2] = { l.data() + s, r.data() + s };
        e.process (ch, (int) std::min ((size_t) block, n - s));
    }
    return l;
}
} // namespace

TEST_CASE ("Below the knee the signal passes bit exact", "[pass]")
{
    Engine e; e.prepare (fs, 512, 2); Params p; e.snapParams (p);   // threshold -12 dBFS, knee 18 -> starts at -21 dB RMS
    std::vector<float> l (48000), r (48000);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = (float) (0.08 * std::sin (twoPi * 440.0 * i / fs)); r[i] = (float) (0.06 * std::sin (twoPi * 660.0 * i / fs)); }
    const auto l0 = l, r0 = r;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, (int) l.size());
    std::printf ("Peak Reduction 30 %%, RMS -26 dB: output identical: %s\n", (l == l0 && r == r0) ? "yes" : "no");
    REQUIRE (l == l0); REQUIRE (r == r0);
}

TEST_CASE ("Static curve (Compress and Limit) against the formula", "[static]")
{
    for (Mode m : { Mode::Compress, Mode::Limit })
    {
        Params p; p.mode = m; p.peakReduction = 50.0; p.gainDb = 6.0;
        double worst = 0.0, y1 = 0.0, y2 = 0.0;
        for (double inDb = -48.0; inDb <= 0.01; inDb += 4.0)
        {
            Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
            const double out = steady (e, inDb, (int) (12.0 * fs));
            worst = std::max (worst, std::abs (out - steadyOutputDb (inDb, p)));
            if (std::abs (inDb + 8.0) < 0.01) y1 = out;
            if (std::abs (inDb) < 0.01) y2 = out;
        }
        const double slope = (y2 - y1) / 8.0, theory = 1.0 / ratioFor (m);
        std::printf ("%s: worst error vs formula %.4f dB, slope above knee %.4f (theory %.4f)\n", m == Mode::Limit ? "Limit   " : "Compress", worst, slope, theory);
        REQUIRE (worst < 0.01);
        REQUIRE (std::abs (slope - theory) < 0.002);
    }
}

TEST_CASE ("Program-dependent release: short burst vs sustained compression", "[memory]")
{
    Params p; p.peakReduction = 50.0;
    const auto shortB = recovery (p, 0.0, 0.05, 6.0), longB = recovery (p, 0.0, 8.0, 6.0);
    const double s50 = timeToRecover (shortB, 0.5), s90 = timeToRecover (shortB, 0.9), l50 = timeToRecover (longB, 0.5), l90 = timeToRecover (longB, 0.9);
    // model for the long burst (both followers settled): g(t)/G = 0.6 e^(-t/0.08) + 0.4 e^(-t/2.5) -> 90 % at 2.5 ln 4 = 3.47 s
    std::printf ("after 50 ms burst: GR %.2f dB, 50 %% back in %.0f ms, 90 %% in %.0f ms\n", shortB[0], s50 * 1000, s90 * 1000);
    std::printf ("after 8 s burst  : GR %.2f dB, 50 %% back in %.0f ms, 90 %% in %.0f ms (model 3466 ms)\n", longB[0], l50 * 1000, l90 * 1000);
    REQUIRE (s90 > 0.0); REQUIRE (s90 < 0.4);
    REQUIRE (l50 < 0.3);                         // first stage quick
    REQUIRE (std::abs (l90 - 3.466) < 0.1);      // second stage slow, as modelled
}

TEST_CASE ("Detector high-pass: bass drives less compression", "[schpf]")
{
    Params p; p.peakReduction = 60.0;
    auto grFor = [&] (double hpf)
    {
        p.sidechainHpfHz = hpf;
        const auto y = runSine (p, 50.0, 0.5, 6.0, 512);
        double pk = 0.0; for (size_t i = y.size() - 4800; i < y.size(); ++i) pk = std::max (pk, (double) std::abs (y[i]));
        return gainToDb (pk / 0.5);
    };
    const double off = grFor (0.0), on = grFor (150.0);
    std::printf ("50 Hz at -6 dBFS, Peak Reduction 60 %%: gain %.2f dB without SC HPF, %.2f dB with 150 Hz\n", off, on);
    REQUIRE (on > off + 6.0);
}

TEST_CASE ("Mix 0 is the dry signal; output independent of block size", "[mix][blocks]")
{
    Params p; p.peakReduction = 80.0; p.gainDb = 10.0; p.mix = 0.0;
    const auto a = runSine (p, 220.0, 0.7, 1.0, 512);
    double err = 0.0;
    for (size_t i = 0; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) (0.7 * std::sin (twoPi * 220.0 * (double) i / fs))));
    std::printf ("Mix 0: max |out - in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    p.mix = 0.6; p.mode = Mode::Limit; p.sidechainHpfHz = 90.0;
    const auto b1 = runSine (p, 220.0, 0.7, 1.0, 512), b2 = runSine (p, 220.0, 0.7, 1.0, 37), b3 = runSine (p, 220.0, 0.7, 1.0, 1);
    double d = 0.0;
    for (size_t i = 0; i < b1.size(); ++i) d = std::max ({ d, (double) std::abs (b1[i] - b2[i]), (double) std::abs (b1[i] - b3[i]) });
    std::printf ("blocks 512 / 37 / 1: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
