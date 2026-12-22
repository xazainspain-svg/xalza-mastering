// XAZA MULTIMODE COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultimodeCompEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::mmc;

namespace
{
constexpr double fs = 48000.0;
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

double steady (const Params& p, double inDb)
{
    const double v = dbToGain (inDb);
    const auto [l, r] = run (p, 96000, [v] (size_t) { return std::pair<double, double> { v, v }; });
    return gainToDb (std::abs ((double) l.back()));
}

/** THD (dB) of a sine at bin k0 over the last `len` samples (integer number of cycles), harmonics 2 .. 10. */
double thdDb (const std::vector<float>& x, size_t len, double f0)
{
    const size_t start = x.size() - len;
    auto mag = [&] (double f)
    {
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < len; ++i) { const double w = twoPi * f * (double) i / fs; re += x[start + i] * std::cos (w); im += x[start + i] * std::sin (w); }
        return std::hypot (re, im);
    };
    const double fund = mag (f0);
    double h = 0.0;
    for (int k = 2; k <= 10; ++k) { const double m = mag (f0 * k); h += m * m; }
    return 10.0 * std::log10 (h / (fund * fund));
}

const char* modeName (Mode m) { return m == Mode::Clean ? "Clean" : m == Mode::Program ? "Program" : "Smooth"; }
} // namespace

TEST_CASE ("Below the knee the signal passes bit exact in every mode", "[pass]")
{
    Gen sig = [] (size_t i) { return std::pair<double, double> { 0.03 * std::sin (twoPi * 440.0 * (double) i / fs), 0.025 * std::sin (twoPi * 660.0 * (double) i / fs) }; };
    std::vector<float> l0 (48000), r0 (48000);
    for (size_t i = 0; i < l0.size(); ++i) { const auto [a, b] = sig (i); l0[i] = (float) a; r0[i] = (float) b; }
    int exact = 0;
    for (Mode m : { Mode::Clean, Mode::Program, Mode::Smooth })
        for (Stereo s : { Stereo::Link, Stereo::MidSide, Stereo::Dual })
        {
            Params p; p.mode = m; p.stereo = s;
            if (s == Stereo::MidSide) { auto [l, r] = run (p, 48000, sig); double d = 0.0; for (size_t i = 0; i < l.size(); ++i) d = std::max ({ d, (double) std::abs (l[i] - l0[i]), (double) std::abs (r[i] - r0[i]) }); exact += d < 1.0e-8; }
            else { auto [l, r] = run (p, 48000, sig); exact += (l == l0 && r == r0); }
        }
    std::printf ("peaks -30.5 dBFS, threshold -18, knee 6: 9 of 9 mode/stereo combinations pass unchanged: %d (M/S: |error| < 1e-8, float rounding of M/S matrix)\n", exact);
    REQUIRE (exact == 9);
}

TEST_CASE ("Static curve is the same in every mode and matches the formula", "[static]")
{
    for (Mode m : { Mode::Clean, Mode::Program, Mode::Smooth })
        for (double knee : { 0.0, 12.0 })
        {
            Params p; p.mode = m; p.thresholdDb = -24.0; p.ratio = 4.0; p.kneeDb = knee; p.outputDb = 3.0; p.attackMs = 0.05; p.releaseMs = 10.0;
            double worst = 0.0;
            for (double inDb = -48.0; inDb <= 0.01; inDb += 3.0) worst = std::max (worst, std::abs (steady (p, inDb) - steadyOutputDb (inDb, p)));
            std::printf ("%-7s knee %2.0f dB: worst error vs formula %.4f dB\n", modeName (m), knee, worst);
            REQUIRE (worst < 0.01);
        }
}

TEST_CASE ("Clean: attack and release time constants", "[clean]")
{
    // DC: -40 dBFS, step to 0 dBFS (threshold -30, ratio 10, knee 0 -> target -27 dB), back to -40 after 1 s
    Gen sig = [] (size_t i) { const double v = (i >= 4800 && i < 52800) ? 1.0 : 0.01; return std::pair<double, double> { v, v }; };
    Params p; p.thresholdDb = -30.0; p.ratio = 10.0; p.kneeDb = 0.0; p.attackMs = 5.0; p.releaseMs = 100.0;
    const auto [l, r] = run (p, 4800 + 48000 + 48000, sig);
    auto gainAt = [&] (size_t i) { return gainToDb (std::abs ((double) l[i]) / (i >= 4800 && i < 52800 ? 1.0 : 0.01)); };
    const double target = staticGainDb (0.0, p);
    size_t ia = 4800; while (gainAt (ia) > 0.632 * target) ++ia;
    // release measured once the detector has settled: from -20 dB to -20 / e dB
    size_t r0 = 52800; while (gainAt (r0) < -20.0) ++r0;
    size_t ir = r0; while (gainAt (ir) < -20.0 / std::exp (1.0)) ++ir;
    const double att = (double) (ia - 4800) / fs * 1000.0, rel = (double) (ir - r0) / fs * 1000.0;
    std::printf ("Clean: 63 %% of %.1f dB reached after %.3f ms (attack 5 ms, plus 1 ms detector window); release from -20 dB to -20/e dB in %.2f ms (release 100 ms)\n", target, att, rel);
    REQUIRE (att > 5.0); REQUIRE (att < 6.5);
    REQUIRE (std::abs (rel - 100.0) < 0.1);
}

TEST_CASE ("Program: release slows down with deep gain reduction", "[program]")
{
    // 0 dBFS DC for 1 s with threshold -36, ratio 10 (GR 32.4 dB), then -60 dBFS: time from 24 dB to 3 dB of GR
    Gen sig = [] (size_t i) { const double v = i < 48000 ? 1.0 : 0.001; return std::pair<double, double> { v, v }; };
    auto measure = [&] (Mode m)
    {
        Params p; p.mode = m; p.thresholdDb = -36.0; p.ratio = 10.0; p.kneeDb = 0.0; p.attackMs = 1.0; p.releaseMs = 200.0;
        const auto [l, r] = run (p, 4 * 48000, sig);
        size_t a = 48000, b;
        while (gainToDb (std::abs ((double) l[a]) / 0.001) < -24.0) ++a;
        b = a; while (gainToDb (std::abs ((double) l[b]) / 0.001) < -3.0) ++b;
        return (double) (b - a) / fs;
    };
    const double tc = measure (Mode::Clean), tp = measure (Mode::Program);
    const double thc = 0.2 * std::log (24.0 / 3.0), thp = programReleaseSeconds (24.0, 3.0, 0.2);
    std::printf ("GR 24 -> 3 dB, release 200 ms: Clean %.1f ms (theory %.1f), Program %.1f ms (theory %.1f)\n", tc * 1000, thc * 1000, tp * 1000, thp * 1000);
    REQUIRE (std::abs (tc - thc) < 0.002);
    REQUIRE (std::abs (tp - thp) < 0.002);
}

TEST_CASE ("Smooth: less distortion on a low sine with fast times", "[smooth]")
{
    Gen sig = [] (size_t i) { const double v = 0.5 * std::sin (twoPi * 50.0 * (double) i / fs); return std::pair<double, double> { v, v }; };
    double thd[3] {};
    for (Mode m : { Mode::Clean, Mode::Program, Mode::Smooth })
    {
        Params p; p.mode = m; p.thresholdDb = -24.0; p.ratio = 4.0; p.kneeDb = 6.0; p.attackMs = 1.0; p.releaseMs = 30.0;
        const auto [l, r] = run (p, 96000, sig);
        thd[(int) m] = thdDb (l, 48000, 50.0);
    }
    std::printf ("50 Hz at -6 dBFS, attack 1 ms, release 30 ms: THD Clean %.1f dB, Program %.1f dB, Smooth %.1f dB\n", thd[0], thd[1], thd[2]);
    REQUIRE (thd[2] < thd[0] - 3.0);
}

TEST_CASE ("Sidechain high-pass: low frequencies compress less", "[sidechain]")
{
    Gen sig = [] (size_t i) { const double v = 0.5 * std::sin (twoPi * 50.0 * (double) i / fs); return std::pair<double, double> { v, v }; };
    auto gr = [&] (double hz)
    {
        Params p; p.thresholdDb = -24.0; p.ratio = 4.0; p.sidechainHpfHz = hz; p.releaseMs = 300.0;
        const auto [l, r] = run (p, 96000, sig);
        double a = 0.0;
        for (size_t i = 48000; i < 96000; ++i) a = std::max (a, (double) std::abs (l[i]));
        return gainToDb (a / 0.5);
    };
    const double off = gr (0.0), on = gr (200.0);
    std::printf ("50 Hz sine -6 dBFS: gain with sidechain HPF off %.2f dB, HPF 200 Hz %.2f dB\n", off, on);
    REQUIRE (off < -8.0);
    REQUIRE (on > -0.5);
}

TEST_CASE ("Stereo modes: Link, M/S and Dual", "[stereo]")
{
    // loud Mid (0 dBFS DC on both sides) plus a quiet Side (+-0.01)
    Gen ms = [] (size_t) { return std::pair<double, double> { 0.5 + 0.01, 0.5 - 0.01 }; };
    Params p; p.thresholdDb = -30.0; p.ratio = 4.0;
    p.stereo = Stereo::MidSide;
    auto [l1, r1] = run (p, 48000, ms);
    const double sideMs = 0.5 * ((double) l1.back() - (double) r1.back());
    p.stereo = Stereo::Link;
    auto [l2, r2] = run (p, 48000, ms);
    const double sideLink = 0.5 * ((double) l2.back() - (double) r2.back());
    // Dual: left loud, right quiet
    Gen dual = [] (size_t) { return std::pair<double, double> { 1.0, 0.01 }; };
    p.stereo = Stereo::Dual;
    auto [l3, r3] = run (p, 48000, dual);
    p.stereo = Stereo::Link;
    auto [l4, r4] = run (p, 48000, dual);
    std::printf ("Side 0.01 under a loud Mid: M/S %.6f (gain %.4f dB), Link %.6f (gain %.2f dB)\n", sideMs, gainToDb (sideMs / 0.01), sideLink, gainToDb (sideLink / 0.01));
    std::printf ("right channel -40 dBFS next to a 0 dBFS left: Dual gain %.5f dB, Link gain %.2f dB\n", gainToDb (r3.back() / 0.01), gainToDb (r4.back() / 0.01));
    REQUIRE (std::abs (gainToDb (sideMs / 0.01)) < 0.001);
    REQUIRE (gainToDb (sideLink / 0.01) < -10.0);
    REQUIRE (std::abs (gainToDb (r3.back() / 0.01)) < 1.0e-4);
    REQUIRE (gainToDb (r4.back() / 0.01) < -10.0);
}

TEST_CASE ("Mix 0 is the dry signal; output independent of block size", "[mix][blocks]")
{
    Gen sig = [] (size_t i) { const double v = 0.7 * std::sin (twoPi * 220.0 * (double) i / fs); return std::pair<double, double> { v, 0.4 * v + 0.1 * std::sin (twoPi * 3000.0 * (double) i / fs) }; };
    Params p; p.thresholdDb = -30.0; p.ratio = 6.0; p.outputDb = 6.0; p.mix = 0.0;
    const auto [a, ar] = run (p, 48000, sig);
    double err = 0.0;
    for (size_t i = 0; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) sig (i).first));
    std::printf ("Mix 0: max |out - in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    double d = 0.0;
    for (Mode m : { Mode::Clean, Mode::Program, Mode::Smooth })
    {
        p.mix = 0.6; p.mode = m; p.stereo = Stereo::MidSide; p.sidechainHpfHz = 120.0;
        const auto b1 = run (p, 24000, sig, 512), b2 = run (p, 24000, sig, 37), b3 = run (p, 24000, sig, 1);
        for (size_t i = 0; i < b1.first.size(); ++i) d = std::max ({ d, (double) std::abs (b1.first[i] - b2.first[i]), (double) std::abs (b1.second[i] - b3.second[i]) });
    }
    std::printf ("blocks 512 / 37 / 1, three modes, M/S, sidechain HPF: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
