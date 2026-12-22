// XAZA FET COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/FetCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::fet;

namespace
{
constexpr double fs = 48000.0;

/** Runs a constant (DC) stereo level through the engine; returns the last output sample in dB. */
double steady (Engine& e, double inDb, int n)
{
    std::vector<float> l ((size_t) n, (float) dbToGain (inDb)), r = l;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, n);
    return gainToDb (std::abs ((double) l.back()));
}

/** Gain trace (dB, per sample, latency removed) for a DC input switching from `a` dB to `b` dB at sample `at`. */
std::vector<double> stepTrace (const Params& p, double a, double b, int at, int total)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    const int L = e.latency();
    std::vector<double> gr ((size_t) total);
    for (int i = 0; i < total + L; ++i)
    {
        const double inDb = i < at ? a : b;
        float l = (float) dbToGain (inDb), r = l;
        float* ch[2] = { &l, &r };
        e.process (ch, 1);
        if (i >= L) gr[(size_t) (i - L)] = gainToDb (std::abs ((double) l)) - (i - L < at ? a : b);
    }
    return gr;
}

/** Samples after `from` until the trace has covered 63.2 % of the way from its value at `from` to `final`. */
int samples63 (const std::vector<double>& gr, int from, double final)
{
    const double start = gr[(size_t) from], goal = start + (1.0 - std::exp (-1.0)) * (final - start);
    for (size_t i = (size_t) from; i < gr.size(); ++i)
        if ((final < start && gr[i] <= goal) || (final > start && gr[i] >= goal)) return (int) (i - (size_t) from);
    return -1;
}

/** Amplitude of an integer-Hz component over exactly one second (coherent, rectangular window). */
double amp (const std::vector<float>& x, size_t from, double hz)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < (size_t) fs; ++i)
    {
        const double ph = twoPi * hz * (double) i / fs;
        re += x[from + i] * std::cos (ph); im += x[from + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / fs;
}

std::vector<float> runSine (const Params& p, double hz, double peak, int seconds, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    const size_t n = (size_t) (fs * seconds);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) (peak * std::sin (twoPi * hz * (double) i / fs));
    for (size_t s = 0; s < n; s += (size_t) block)
    {
        float* ch[2] = { l.data() + s, r.data() + s };
        e.process (ch, (int) std::min ((size_t) block, n - s));
    }
    return l;
}
} // namespace

TEST_CASE ("Below the knee, Color off: output = input delayed by the latency, bit exact", "[pass]")
{
    Engine e; e.prepare (fs, 512, 2); Params p; e.snapParams (p);
    const int L = e.latency();
    std::vector<float> l (48000), r (48000);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = (float) (0.06 * std::sin (twoPi * 440.0 * i / fs)); r[i] = (float) (0.05 * std::sin (twoPi * 660.0 * i / fs)); }
    const auto l0 = l, r0 = r;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, (int) l.size());
    bool same = true;
    for (size_t i = 0; i < l.size(); ++i)
    {
        const float el = i < (size_t) L ? 0.0f : l0[i - (size_t) L], er = i < (size_t) L ? 0.0f : r0[i - (size_t) L];
        same = same && l[i] == el && r[i] == er;
    }
    std::printf ("latency %d samples; peaks -24.4 dBFS (threshold -20, knee 6): output = delayed input: %s\n", L, same ? "yes" : "no");
    REQUIRE (L == osTaps - 1);
    REQUIRE (same);
}

TEST_CASE ("Static curves: ratios 4 / 8 / 12 / 20 and All against the formula", "[static]")
{
    for (double ratio : { 4.0, 8.0, 12.0, 20.0, 0.0 })
    {
        Params p; p.ratio = ratio; p.inputDb = 12.0; p.attackUs = 20.0; p.releaseMs = 50.0;
        double worst = 0.0, y1 = 0.0, y2 = 0.0;
        for (double inDb = -48.0; inDb <= 0.01; inDb += 2.0)
        {
            Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
            const double out = steady (e, inDb, 24000);
            worst = std::max (worst, std::abs (out - steadyOutputDb (inDb, p)));
            if (std::abs (inDb + 12.0) < 0.01) y1 = out;   // driven level 0 dBFS, above every knee
            if (std::abs (inDb + 2.0) < 0.01) y2 = out;
        }
        const double slope = (y2 - y1) / 10.0, theory = ratio > 0.0 ? 1.0 / ratio : 1.0 / 20.0 - allOverSlope;
        std::printf ("ratio %-4s: worst error vs formula %.4f dB, slope above knee %.4f dB/dB (theory %.4f)\n",
                     ratio > 0.0 ? std::to_string ((int) ratio).c_str() : "All", worst, slope, theory);
        REQUIRE (worst < 0.01);
        REQUIRE (std::abs (slope - theory) < 0.002);
    }
}

TEST_CASE ("Attack and release times (63 % of the gain change, in samples at 48 kHz)", "[times]")
{
    for (double us : { 20.0, 200.0, 800.0 })
    {
        Params p; p.ratio = 20.0; p.attackUs = us; p.releaseMs = 1100.0;
        const auto gr = stepTrace (p, -40.0, 0.0, 1000, 6000);
        const double final = staticGainDb (0.0, 20.0);
        const int s = samples63 (gr, 999, final);
        const double expect = us * 1.0e-6 * fs;
        std::printf ("attack %5.0f us: 63 %% after %d samples (%.1f us), theory %.2f samples\n", us, s, s / fs * 1.0e6, expect);
        REQUIRE (std::abs (s - expect) <= 1.0);
    }
    for (double ms : { 50.0, 300.0, 1100.0 })
    {
        Params p; p.ratio = 20.0; p.attackUs = 20.0; p.releaseMs = ms;
        const int at = 4800, total = at + (int) (ms * 0.001 * fs * 4);
        const auto gr = stepTrace (p, 0.0, -40.0, at, total);
        const int s = samples63 (gr, at - 1, 0.0);
        const double t = s / fs * 1000.0;
        std::printf ("release %4.0f ms: 63 %% after %.2f ms\n", ms, t);
        REQUIRE (std::abs (t - ms) < 0.01 * ms);
    }
}

TEST_CASE ("Color: unity small-signal gain, measured THD, aliasing", "[color]")
{
    Params p; p.ratio = 4.0; p.color = 100.0;   // drive +12 dB into tanh
    // small-signal: -60 dBFS 1 kHz, level change
    {
        const auto y = runSine (p, 1000.0, 0.001, 2);
        const double g = gainToDb (amp (y, 48000, 1000.0) / 0.001);
        std::printf ("Color 100 %%, -60 dBFS 1 kHz: gain %.4f dB\n", g);
        REQUIRE (std::abs (g) < 0.01);
    }
    // THD at -24 dBFS (below the threshold)
    {
        const auto y = runSine (p, 1000.0, 0.063, 2);
        const double f = amp (y, 48000, 1000.0);
        double h = 0.0;
        for (int k = 2; k <= 15; ++k) h += std::pow (amp (y, 48000, 1000.0 * k), 2.0);
        const double thd = gainToDb (std::sqrt (h) / f);
        std::printf ("Color 100 %%, -24 dBFS 1 kHz: THD %.1f dB, H3 %.1f dBc\n", thd, gainToDb (amp (y, 48000, 3000.0) / f));
        REQUIRE (thd > -60.0);   // audible colour exists
        REQUIRE (thd < -20.0);
    }
    // aliasing: 15 kHz, -24 dBFS; odd harmonics fold to 3 / 9 / 21 kHz (non-harmonic positions)
    {
        const auto y = runSine (p, 15000.0, 0.063, 2);
        const double f = amp (y, 48000, 15000.0);
        double worst = -300.0;
        for (double hz : { 3000.0, 9000.0, 21000.0, 6000.0, 12000.0, 18000.0 }) worst = std::max (worst, gainToDb (amp (y, 48000, hz) / f));
        std::printf ("Color 100 %%, -24 dBFS 15 kHz: worst alias component %.1f dBc\n", worst);
        REQUIRE (worst < -80.0);
    }
    // Color off with the same settings: no harmonics at all (clean path)
    {
        p.color = 0.0;
        const auto y = runSine (p, 1000.0, 0.063, 2);
        const double h3 = gainToDb (amp (y, 48000, 3000.0) / amp (y, 48000, 1000.0));
        std::printf ("Color off, -24 dBFS 1 kHz: H3 %.1f dBc\n", h3);
        REQUIRE (h3 < -120.0);
    }
}

TEST_CASE ("Color path frequency response and alignment with the clean path", "[colorflat]")
{
    Params p; p.color = 1.0;   // drive -11.76 dB: practically linear
    double worst = 0.0;
    for (double hz : { 20.0, 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 18000.0, 20000.0 })
    {
        const auto y = runSine (p, hz, 0.01, 2);
        { const double dv = gainToDb (amp (y, 48000, hz) / 0.01); std::printf ("  %.0f Hz %.4f\n", hz, dv); worst = std::max (worst, std::abs (dv)); }
    }
    std::printf ("Color 1 %%, -40 dBFS: worst deviation 20 Hz .. 20 kHz %.4f dB\n", worst);
    REQUIRE (worst < 0.05);
    // impulse: colour and clean paths peak on the same sample
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<float> l (256, 0.0f), r (256, 0.0f); l[10] = r[10] = 0.01f;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, 256);
    int pk = 0; for (int i = 0; i < 256; ++i) if (std::abs (l[(size_t) i]) > std::abs (l[(size_t) pk])) pk = i;
    std::printf ("impulse at 10 -> colour path peak at %d (latency %d)\n", pk, e.latency());
    REQUIRE (pk == 10 + e.latency());
}

TEST_CASE ("Mix 0 returns the delayed input; output independent of block size", "[mix][blocks]")
{
    Params p; p.ratio = 0.0; p.inputDb = 24.0; p.color = 60.0; p.mix = 0.0;
    const auto a = runSine (p, 220.0, 0.5, 1);
    double err = 0.0;
    for (size_t i = 47; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) (0.5 * std::sin (twoPi * 220.0 * (double) (i - 47) / fs))));
    std::printf ("Mix 0: max |out - delayed in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    p.mix = 0.7;
    const auto b1 = runSine (p, 220.0, 0.5, 1, 512), b2 = runSine (p, 220.0, 0.5, 1, 37), b3 = runSine (p, 220.0, 0.5, 1, 1);
    double d = 0.0;
    for (size_t i = 0; i < b1.size(); ++i) d = std::max ({ d, (double) std::abs (b1[i] - b2[i]), (double) std::abs (b1[i] - b3[i]) });
    std::printf ("blocks 512 / 37 / 1: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
