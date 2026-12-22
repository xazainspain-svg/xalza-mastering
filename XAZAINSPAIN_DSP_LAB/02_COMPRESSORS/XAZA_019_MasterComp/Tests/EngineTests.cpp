// XAZA MASTER COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MasterCompEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::mst;

namespace
{
constexpr double fs = 48000.0;

double steady (const Params& p, double inDb)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<float> l (96000, (float) dbToGain (inDb)), r = l;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, (int) l.size());
    return gainToDb (std::abs ((double) l.back()));
}

/** Runs a stereo signal generated per sample; returns both outputs. */
std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const std::function<std::pair<double, double> (size_t)>& gen, int block = 512)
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

/** Seconds after `from` until the gain (out/in, dB) of a DC signal is back above -0.01 dB. */
double recoveryTime (const std::vector<float>& out, double level, size_t from)
{
    for (size_t i = from; i < out.size(); ++i) if (gainToDb (std::abs ((double) out[i]) / level) > -0.01) return (double) (i - from) / fs;
    return -1.0;
}
} // namespace

TEST_CASE ("Below the knee the signal passes bit exact", "[pass]")
{
    Engine e; e.prepare (fs, 512, 2); Params p; e.snapParams (p);   // threshold -18, knee 6 -> starts at -21 dB
    std::vector<float> l (48000), r (48000);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = (float) (0.06 * std::sin (twoPi * 440.0 * i / fs)); r[i] = (float) (0.05 * std::sin (twoPi * 660.0 * i / fs)); }
    const auto l0 = l, r0 = r;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, (int) l.size());
    std::printf ("threshold -18, knee 6, crest 12, peaks -24.4 dBFS: output identical: %s\n", (l == l0 && r == r0) ? "yes" : "no");
    REQUIRE (l == l0); REQUIRE (r == r0);
}

TEST_CASE ("Static curve with a continuous knee against the formula", "[static]")
{
    struct Case { double ratio, knee; };
    for (const Case c : { Case { 1.5, 0.0 }, Case { 3.0, 6.0 }, Case { 3.0, 24.0 }, Case { 8.0, 12.0 } })
    {
        Params p; p.thresholdDb = -24.0; p.ratio = c.ratio; p.kneeDb = c.knee; p.outputDb = 2.0; p.attackMs = 0.1;
        double worst = 0.0;
        for (double inDb = -48.0; inDb <= 0.01; inDb += 2.0) worst = std::max (worst, std::abs (steady (p, inDb) - steadyOutputDb (inDb, p)));
        std::printf ("ratio %.1f, knee %2.0f dB: worst error vs formula %.4f dB\n", c.ratio, c.knee, worst);
        REQUIRE (worst < 0.01);
    }
}

TEST_CASE ("Peak release and RMS release act separately", "[release]")
{
    // DC burst at 0 dBFS for 1 s, then -60 dBFS; threshold -30, knee 0: compression ends when the detector reaches -30 dB
    auto burst = [] (size_t i) { const double v = i < 48000 ? 1.0 : 0.001; return std::pair<double, double> { v, v }; };
    {
        Params p; p.thresholdDb = -30.0; p.kneeDb = 0.0; p.ratio = 4.0; p.attackMs = 0.1; p.crestDb = 0.0; p.peakReleaseMs = 200.0; p.rmsReleaseMs = 50.0;
        const auto [l, r] = run (p, 3 * 48000, burst);
        const double t = recoveryTime (l, 0.001, 48000), theory = 30.0 / (20.0 / std::log (10.0)) * 0.2;   // peak env falls 8.686 dB per time constant
        std::printf ("peak path (crest 0, peak release 200 ms, RMS release 50 ms): compression ends after %.1f ms (theory %.1f ms)\n", t * 1000, theory * 1000);
        REQUIRE (std::abs (t - theory) < 0.02 * theory);
    }
    {
        Params p; p.thresholdDb = -30.0; p.kneeDb = 0.0; p.ratio = 4.0; p.attackMs = 0.1; p.crestDb = 30.0; p.peakReleaseMs = 5.0; p.rmsReleaseMs = 500.0;
        const auto [l, r] = run (p, 3 * 48000, burst);
        const double t = recoveryTime (l, 0.001, 48000);
        // reference: continuous model, 1 us Euler steps. Mean square P(t) = e^(-t / 10 ms) + 1e-6 (window), L_rms follows
        // L_now = 10 log10 P downwards with tau = 500 ms (dL/dt = (L_now - L) / tau); compression ends when L_rms = -30 dB.
        double L = 0.0, tt = 0.0;
        while (L > -30.0) { tt += 1.0e-6; const double now = 10.0 * std::log10 (std::exp (-tt / rmsWindowS) + 1.0e-6); if (now < L) L += (now - L) * 1.0e-6 / 0.5; }
        std::printf ("RMS path (crest 30, RMS release 500 ms, peak release 5 ms): compression ends after %.1f ms (continuous model %.1f ms)\n", t * 1000, tt * 1000);
        REQUIRE (std::abs (t - tt) < 0.002);
    }
}

TEST_CASE ("Crest decides whether short peaks drive the compressor", "[crest]")
{
    // sine at -26 dB RMS (below threshold -18 with knee 6) plus one full-scale click every 100 ms
    auto sig = [] (size_t i) { const double v = 0.071 * std::sin (twoPi * 220.0 * (double) i / fs) + (i % 4800 == 100 ? 0.9 : 0.0); return std::pair<double, double> { v, v }; };
    auto minGain = [&] (double crest)
    {
        Params p; p.crestDb = crest; p.peakReleaseMs = 50.0;
        const auto [l, r] = run (p, 48000, sig);
        double worst = 0.0;
        for (size_t i = 0; i < l.size(); ++i)
        {
            const double x = sig (i).first;
            if (std::abs (x) > 0.01 && i % 4800 != 100) worst = std::min (worst, gainToDb (std::abs ((double) l[i]) / std::abs (x)));
        }
        return worst;
    };
    const double g6 = minGain (6.0), g24 = minGain (24.0);
    std::printf ("clicks at -0.9 dBFS over a -26 dB RMS sine: deepest gain on the sine %.2f dB with crest 6, %.4f dB with crest 24\n", g6, g24);
    REQUIRE (g6 < -3.0);
    REQUIRE (g24 > -0.0001);
}

TEST_CASE ("Stereo sensitivity: unlinked channels vs fully linked", "[link]")
{
    auto sig = [] (size_t) { return std::pair<double, double> { 1.0, 0.01 }; };   // left 0 dBFS, right -40 dBFS (DC)
    Params p; p.thresholdDb = -30.0; p.ratio = 4.0; p.link = 0.0;
    const auto [l0, r0] = run (p, 48000, sig);
    p.link = 1.0;
    const auto [l1, r1] = run (p, 48000, sig);
    p.link = 0.5;
    const auto [lh, rh] = run (p, 48000, sig);
    const double gR0 = gainToDb (std::abs ((double) r0.back()) / 0.01), gR1 = gainToDb (std::abs ((double) r1.back()) / 0.01), gL1 = gainToDb (std::abs ((double) l1.back())),
                 gRh = gainToDb (std::abs ((double) rh.back()) / 0.01);
    std::printf ("right channel gain: link 0 %.5f dB, link 50 %% %.3f dB (formula %.3f), link 100 %% %.3f dB (left %.3f dB)\n", gR0, gRh,
                 staticGainDb (-20.0, p), gR1, gL1);
    REQUIRE (std::abs (gR0) < 1.0e-6);
    REQUIRE (std::abs (gR1 - gL1) < 1.0e-6);
    REQUIRE (std::abs (gRh - staticGainDb (-20.0, p)) < 0.01);
}

TEST_CASE ("Mix 0 is the dry signal; output independent of block size", "[mix][blocks]")
{
    auto sig = [] (size_t i) { const double v = 0.7 * std::sin (twoPi * 220.0 * (double) i / fs); return std::pair<double, double> { v, 0.5 * v }; };
    Params p; p.thresholdDb = -30.0; p.ratio = 6.0; p.outputDb = 6.0; p.mix = 0.0;
    const auto [a, ar] = run (p, 48000, sig);
    double err = 0.0;
    for (size_t i = 0; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) sig (i).first));
    std::printf ("Mix 0: max |out - in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    p.mix = 0.5; p.link = 0.3; p.crestDb = 3.0;
    const auto b1 = run (p, 48000, sig, 512), b2 = run (p, 48000, sig, 37), b3 = run (p, 48000, sig, 1);
    double d = 0.0;
    for (size_t i = 0; i < b1.first.size(); ++i) d = std::max ({ d, (double) std::abs (b1.first[i] - b2.first[i]), (double) std::abs (b1.second[i] - b3.second[i]) });
    std::printf ("blocks 512 / 37 / 1: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
