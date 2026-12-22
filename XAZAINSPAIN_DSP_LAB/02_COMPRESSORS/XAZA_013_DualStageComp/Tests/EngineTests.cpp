// XAZA DUAL STAGE COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/DualStageCompEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::dst;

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

double steady (const Params& p, double inDb)
{
    const auto [l, r] = run (p, 4 * 48000, dc (dbToGain (inDb)));
    return gainToDb (std::abs ((double) l.back()));
}

double amp (const std::vector<float>& x, size_t from, double hz)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < (size_t) fs; ++i) { const double ph = twoPi * hz * (double) i / fs; re += x[from + i] * std::cos (ph); im += x[from + i] * std::sin (ph); }
    return (hz > 0.0 ? 2.0 : 1.0) * std::sqrt (re * re + im * im) / fs;
}
} // namespace

TEST_CASE ("Stages off or below threshold, Clean: output = input delayed, bit exact", "[pass]")
{
    Gen sig = [] (size_t i) { return std::pair<double, double> { 0.9 * std::sin (twoPi * 440.0 * (double) i / fs), 0.7 * std::sin (twoPi * 97.0 * (double) i / fs) }; };
    auto check = [&] (const Params& p, const Gen& g)
    {
        const auto [l, r] = run (p, 48000, g);
        bool same = true;
        for (size_t i = L; i < l.size(); ++i) { const auto [a, b] = g (i - L); same = same && l[i] == (float) a && r[i] == (float) b; }
        return same;
    };
    Params off; off.stage1On = false; off.stage2On = false;
    const bool a = check (off, sig);
    Params below;   // thresholds -20 / -14, input peaks -32 dBFS
    Gen quiet = [] (size_t i) { return std::pair<double, double> { 0.025 * std::sin (twoPi * 440.0 * (double) i / fs), 0.02 * std::sin (twoPi * 97.0 * (double) i / fs) }; };
    const bool b = check (below, quiet);
    std::printf ("latency %d samples; both stages off at -1 dBFS: delayed input %s; both on, peaks -32 dBFS: delayed input %s\n", (int) L, a ? "yes" : "no", b ? "yes" : "no");
    REQUIRE (a); REQUIRE (b);
}

TEST_CASE ("Static curve of each stage and of the series against the formula", "[static]")
{
    for (int mode = 0; mode < 3; ++mode)
        for (int ri : { 0, 2, 5 })
        {
            Params p; p.stage1On = mode != 2; p.stage2On = mode != 1; p.stage2RatioIndex = ri; p.stage2AttackMs = 0.1; p.stage2ReleaseMs = 50.0; p.outputDb = 2.0;
            if (mode == 1 && ri != 0) continue;
            double worst = 0.0;
            for (double inDb = -40.0; inDb <= 0.01; inDb += 2.0) worst = std::max (worst, std::abs (steady (p, inDb) - steadyOutputDb (inDb, p)));
            std::printf ("%s, stage 2 ratio %.1f: worst error vs formula %.4f dB\n", mode == 0 ? "stage 1 + 2" : mode == 1 ? "stage 1 only" : "stage 2 only", stage2Ratio (ri), worst);
            REQUIRE (worst < 0.01);
        }
}

TEST_CASE ("Stage 1: recovery depends on how long the level stayed high", "[stage1]")
{
    // stage 1 only, threshold -30: a burst at -6 dBFS (GR 12 dB after the knee), then -60 dBFS
    auto recovery = [] (size_t burst, double& gainAt500)
    {
        Params p; p.stage2On = false; p.stage1ThresholdDb = -30.0;
        Gen g = [burst] (size_t i) { const double v = (i >= 4800 && i < 4800 + burst) ? 0.5 : 0.001; return std::pair<double, double> { v, v }; };
        const size_t n = 4800 + burst + 6 * 48000;
        const auto [l, r] = run (p, n, g);
        auto gain = [&] (size_t i) { const size_t k = i + L; return gainToDb (std::abs ((double) l[k]) / 0.001); };
        double deepest = 0.0; size_t end = 4800 + burst;
        for (size_t i = 4800; i < end; ++i) { const double gg = gainToDb (std::abs ((double) l[i + L]) / 0.5); deepest = std::min (deepest, gg); }
        gainAt500 = gain (end + 24000);
        size_t i = end; while (i + L < n && gain (i) < 0.1 * deepest) ++i;
        return std::pair<double, double> { deepest, (double) (i - end) / fs };
    };
    double g500s = 0.0, g500l = 0.0;
    const auto [ds, ts] = recovery (2400, g500s);
    const auto [dl, tl] = recovery (8 * 48000, g500l);
    // long burst: both followers at G0 -> y(t) = G0 (0.6 e^(-t/60 ms) + 0.4 e^(-t/1.5 s))
    const double model = dl * (0.6 * std::exp (-0.5 / s1FastRelS) + 0.4 * std::exp (-0.5 / s1SlowRelS));
    std::printf ("50 ms burst: GR %.2f dB, 90 %% recovered after %.0f ms; 8 s burst: GR %.2f dB, 90 %% recovered after %.0f ms; gain 500 ms after the long burst %.3f dB (model %.3f dB)\n",
                 ds, ts * 1000, dl, tl * 1000, g500l, model);
    REQUIRE (tl > 4.0 * ts);
    REQUIRE (std::abs (g500l - model) < 0.15);
}

TEST_CASE ("Stage 2: attack and release time constants", "[stage2]")
{
    // stage 2 only, threshold -30, ratio 6, knee 3: DC step -40 -> 0 dBFS and back
    Params p; p.stage1On = false; p.stage2ThresholdDb = -30.0; p.stage2RatioIndex = 5; p.stage2AttackMs = 2.0; p.stage2ReleaseMs = 100.0;
    Gen g = [] (size_t i) { const double v = (i >= 4800 && i < 52800) ? 1.0 : 0.01; return std::pair<double, double> { v, v }; };
    const auto [l, r] = run (p, 4800 + 48000 + 48000, g);
    auto gainAt = [&] (size_t i) { return gainToDb (std::abs ((double) l[i + L]) / (i >= 4800 && i < 52800 ? 1.0 : 0.01)); };
    const double target = compressorGainDb (0.0, -30.0, 6.0, s2Knee);
    size_t ia = 4800; while (gainAt (ia) > 0.632 * target) ++ia;
    size_t r0 = 52800; while (gainAt (r0) < -20.0) ++r0;
    size_t ir = r0; while (gainAt (ir) < -20.0 / std::exp (1.0)) ++ir;
    const double att = (double) (ia - 4800) / fs * 1000.0, rel = (double) (ir - r0) / fs * 1000.0;
    std::printf ("stage 2: 63 %% of %.2f dB after %.3f ms (attack 2 ms); release -20 -> -20/e dB in %.2f ms (release 100 ms)\n", target, att, rel);
    REQUIRE (std::abs (att - 2.0) <= 1000.0 / fs);
    REQUIRE (std::abs (rel - 100.0) < 0.1);
}

TEST_CASE ("Colour: Warm mostly even, Iron odd; unity small-signal gain; no DC; aliasing", "[colour]")
{
    Params p; p.stage1On = false; p.stage2On = false;
    for (Colour c : { Colour::Warm, Colour::Iron })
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
        std::printf ("%s: -60 dBFS gain %.4f dB; -6 dBFS 1 kHz: H2 %.1f dBc, H3 %.1f dBc, DC %.1f dBFS; 15 kHz worst alias %.1f dBc\n", c == Colour::Warm ? "Warm" : "Iron", g, h2, h3, d, alias);
        REQUIRE (std::abs (g) < 0.01);
        REQUIRE (d < -80.0);
        REQUIRE (alias < -80.0);
        if (c == Colour::Warm) { REQUIRE (h2 > h3); REQUIRE (h2 > -50.0); }
        else { REQUIRE (h3 > -50.0); REQUIRE (h2 < -100.0); }
    }
}

TEST_CASE ("M/S: the Side is not pulled down by a loud Mid; Link does", "[stereo]")
{
    Gen g = [] (size_t) { return std::pair<double, double> { 0.5 + 0.01, 0.5 - 0.01 }; };
    Params p; p.stage1ThresholdDb = -30.0; p.stage2ThresholdDb = -30.0;
    p.stereo = Stereo::MidSide;
    const auto [l1, r1] = run (p, 4 * 48000, g);
    p.stereo = Stereo::Link;
    const auto [l2, r2] = run (p, 4 * 48000, g);
    const double sMs = 0.5 * ((double) l1.back() - (double) r1.back()), sLink = 0.5 * ((double) l2.back() - (double) r2.back());
    std::printf ("Side 0.01 under a 0.5 Mid: M/S gain %.4f dB, Link gain %.2f dB\n", gainToDb (sMs / 0.01), gainToDb (sLink / 0.01));
    REQUIRE (std::abs (gainToDb (sMs / 0.01)) < 0.001);
    REQUIRE (gainToDb (sLink / 0.01) < -10.0);
}

TEST_CASE ("Mix 0 is the delayed dry signal; output independent of block size", "[mix][blocks]")
{
    Params p; p.stage1ThresholdDb = -30.0; p.stage2ThresholdDb = -30.0; p.colour = Colour::Warm; p.outputDb = 6.0; p.mix = 0.0;
    const Gen s = sine (220.0, 0.5);
    const auto a = run (p, 48000, s).first;
    double err = 0.0;
    for (size_t i = L; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) s (i - L).first));
    std::printf ("Mix 0: max |out - delayed in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    p.mix = 0.6; p.colour = Colour::Iron; p.stereo = Stereo::MidSide;
    Gen st = [] (size_t i) { return std::pair<double, double> { 0.5 * std::sin (twoPi * 220.0 * (double) i / fs), 0.3 * std::sin (twoPi * 330.0 * (double) i / fs) }; };
    const auto b1 = run (p, 48000, st, 512), b2 = run (p, 48000, st, 37), b3 = run (p, 48000, st, 1);
    double d = 0.0;
    for (size_t i = 0; i < b1.first.size(); ++i) d = std::max ({ d, (double) std::abs (b1.first[i] - b2.first[i]), (double) std::abs (b1.second[i] - b3.second[i]) });
    std::printf ("blocks 512 / 37 / 1: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
