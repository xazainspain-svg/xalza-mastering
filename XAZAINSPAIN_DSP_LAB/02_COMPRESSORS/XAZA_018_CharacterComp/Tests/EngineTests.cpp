// XAZA CHARACTER COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/CharacterCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::chr;

namespace
{
constexpr double fs = 48000.0;

double steady (const Params& p, double inDb)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<float> l (24000, (float) dbToGain (inDb)), r = l;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, (int) l.size());
    return gainToDb (std::abs ((double) l.back()));
}

std::vector<double> stepTrace (const Params& p, double a, double b, int at, int total)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    const int L = e.latency();
    std::vector<double> gr ((size_t) total);
    for (int i = 0; i < total + L; ++i)
    {
        const double inDb = i < at ? a : b;
        float l = (float) dbToGain (inDb), r = l; float* ch[2] = { &l, &r };
        e.process (ch, 1);
        if (i >= L) gr[(size_t) (i - L)] = gainToDb (std::abs ((double) l)) - (i - L < at ? a : b);
    }
    return gr;
}

int samples63 (const std::vector<double>& gr, int from, double final)
{
    const double start = gr[(size_t) from], goal = start + (1.0 - std::exp (-1.0)) * (final - start);
    for (size_t i = (size_t) from; i < gr.size(); ++i)
        if ((final < start && gr[i] <= goal) || (final > start && gr[i] >= goal)) return (int) (i - (size_t) from);
    return -1;
}

double amp (const std::vector<float>& x, size_t from, double hz)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < (size_t) fs; ++i) { const double ph = twoPi * hz * (double) i / fs; re += x[from + i] * std::cos (ph); im += x[from + i] * std::sin (ph); }
    return (hz > 0.0 ? 2.0 : 1.0) * std::sqrt (re * re + im * im) / fs;
}

std::vector<float> runSine (const Params& p, double hz, double peak, double seconds, int block = 512)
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

/** Gain (dB) of the last 0.1 s of a sine. */
double sineGain (const Params& p, double hz, double peak)
{
    const auto y = runSine (p, hz, peak, 2.0);
    double pk = 0.0; for (size_t i = y.size() - 4800; i < y.size(); ++i) pk = std::max (pk, (double) std::abs (y[i]));
    return gainToDb (pk / peak);
}
} // namespace

TEST_CASE ("Below the knee, Clean: output = input delayed by the latency, bit exact", "[pass]")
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
        same = same && l[i] == (i < (size_t) L ? 0.0f : l0[i - (size_t) L]) && r[i] == (i < (size_t) L ? 0.0f : r0[i - (size_t) L]);
    std::printf ("latency %d samples; peaks -24.4 dBFS (threshold -18, knee 8): output = delayed input: %s\n", L, same ? "yes" : "no");
    REQUIRE (L == osTaps - 1);
    REQUIRE (same);
}

TEST_CASE ("Static curves for the whole ratio set against the formula", "[static]")
{
    const char* names[] = { "1:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1", "Nuke" };
    for (int idx = 0; idx < 8; ++idx)
    {
        Params p; p.ratioIndex = idx; p.inputDb = 12.0; p.attackMs = 0.05; p.releaseMs = 50.0; p.outputDb = -3.0;
        double worst = 0.0;
        for (double inDb = -48.0; inDb <= 0.01; inDb += 2.0) worst = std::max (worst, std::abs (steady (p, inDb) - steadyOutputDb (inDb, p)));
        const double slope = (steady (p, 0.0) - steady (p, -10.0)) / 10.0, theory = 1.0 / ratioFor (idx);
        std::printf ("%-5s: worst error vs formula %.4f dB, slope above knee %.4f (theory %.4f)\n", names[idx], worst, slope, theory);
        REQUIRE (worst < 0.01);
        REQUIRE (std::abs (slope - theory) < 0.002);
    }
}

TEST_CASE ("Attack and release times (63 % of the gain change)", "[times]")
{
    for (double ms : { 0.05, 1.0, 30.0 })
    {
        Params p; p.ratioIndex = 7; p.attackMs = ms; p.releaseMs = 3600.0;
        const int at = 1000;
        const auto gr = stepTrace (p, -60.0, 0.0, at, at + std::max (200, (int) (ms * 0.001 * fs * 8)));
        const int s = samples63 (gr, at - 1, staticGainDb (0.0, 7));
        std::printf ("attack %5.2f ms: 63 %% after %d samples (theory %.2f)\n", ms, s, ms * 0.001 * fs);
        REQUIRE (std::abs (s - ms * 0.001 * fs) <= 1.0);
    }
    for (double ms : { 50.0, 1000.0, 3600.0 })
    {
        Params p; p.ratioIndex = 7; p.attackMs = 0.05; p.releaseMs = ms;
        const int at = 4800;
        const auto gr = stepTrace (p, 0.0, -60.0, at, at + (int) (ms * 0.001 * fs * 4));
        const double t = samples63 (gr, at - 1, 0.0) / fs * 1000.0;
        std::printf ("release %4.0f ms: 63 %% after %.2f ms\n", ms, t);
        REQUIRE (std::abs (t - ms) < 0.01 * ms);
    }
}

TEST_CASE ("Detector emphasis: HP ignores bass, Band reacts more to sibilance", "[detector]")
{
    Params p; p.ratioIndex = 5; p.inputDb = 12.0;
    const double bassN = sineGain (p, 60.0, 0.25);
    p.detector = Detector::HighPass; const double bassHp = sineGain (p, 60.0, 0.25);
    p.detector = Detector::Normal; const double sibN = sineGain (p, 6500.0, 0.1);
    p.detector = Detector::Band; const double sibB = sineGain (p, 6500.0, 0.1);
    std::printf ("60 Hz -12 dBFS, Input +12 dB: gain %.2f dB (Normal), %.2f dB (HP)\n", bassN, bassHp);
    std::printf ("6.5 kHz -20 dBFS, Input +12 dB: gain %.2f dB (Normal), %.2f dB (Band, +6 dB detector emphasis)\n", sibN, sibB);
    REQUIRE (bassHp > bassN + 6.0);
    REQUIRE (sibB < sibN - 4.0);
}

TEST_CASE ("Harmonic modes: 2nd mostly even, 3rd odd; unity small-signal gain; no DC; aliasing", "[harmonics]")
{
    Params p; p.ratioIndex = 0;   // 1:1: harmonics only
    for (Harmonics h : { Harmonics::Second, Harmonics::Third })
    {
        p.harmonics = h;
        const auto s = runSine (p, 1000.0, 0.001, 2.0);
        const double g = gainToDb (amp (s, 48000, 1000.0) / 0.001);
        const auto y = runSine (p, 1000.0, 0.25, 2.0);
        const double f = amp (y, 48000, 1000.0), h2 = gainToDb (amp (y, 48000, 2000.0) / f, -300.0), h3 = gainToDb (amp (y, 48000, 3000.0) / f, -300.0), dc = gainToDb (amp (y, 48000, 0.0), -300.0);
        const auto a = runSine (p, 15000.0, 0.25, 2.0);
        const double fa = amp (a, 48000, 15000.0);
        double alias = -300.0;
        for (double hz : { 3000.0, 9000.0, 21000.0, 6000.0, 12000.0, 18000.0 }) alias = std::max (alias, gainToDb (amp (a, 48000, hz) / fa, -300.0));
        std::printf ("%s: -60 dBFS gain %.4f dB; -12 dBFS 1 kHz: H2 %.1f dBc, H3 %.1f dBc, DC %.1f dBFS; 15 kHz worst alias %.1f dBc\n",
                     h == Harmonics::Second ? "2nd" : "3rd", g, h2, h3, dc, alias);
        REQUIRE (std::abs (g) < 0.01);
        REQUIRE (dc < -80.0);
        REQUIRE (alias < -80.0);
        if (h == Harmonics::Second) { REQUIRE (h2 > h3); REQUIRE (h2 > -50.0); }
        else { REQUIRE (h3 > -50.0); REQUIRE (h2 < -100.0); }
    }
    p.harmonics = Harmonics::Clean;
    const auto y = runSine (p, 1000.0, 0.25, 2.0);
    const double h3 = gainToDb (amp (y, 48000, 3000.0) / amp (y, 48000, 1000.0), -300.0);
    std::printf ("Clean: H3 %.1f dBc\n", h3);
    REQUIRE (h3 < -120.0);
}

TEST_CASE ("Mode switch completes through a fade; Mix 0; block-size independence", "[switch][mix][blocks]")
{
    {
        Engine e; e.prepare (fs, 512, 2); Params p; p.ratioIndex = 0; p.harmonics = Harmonics::Second; e.snapParams (p);
        std::vector<float> l (96000), r (96000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.25 * std::sin (twoPi * 1000.0 * (double) i / fs));
        double jump = 0.0;
        for (size_t s = 0; s < l.size(); s += 512)
        {
            if (s == 24064) { p.harmonics = Harmonics::Third; e.setParams (p); }
            float* ch[2] = { l.data() + s, r.data() + s };
            e.process (ch, (int) std::min<size_t> (512, l.size() - s));
        }
        for (size_t i = 24000; i < 30000; ++i) jump = std::max (jump, (double) std::abs (l[i] - l[i - 1]));
        const double h2 = gainToDb (amp (l, 48000, 2000.0) / amp (l, 48000, 1000.0), -300.0), h3 = gainToDb (amp (l, 48000, 3000.0) / amp (l, 48000, 1000.0), -300.0);
        std::printf ("2nd -> 3rd: after the switch H2 %.1f dBc, H3 %.1f dBc; largest sample step around the switch %.4f (sine alone 0.0327)\n", h2, h3, jump);
        REQUIRE (h2 < -100.0); REQUIRE (h3 > -50.0);
        REQUIRE (jump < 0.034);
    }
    Params p; p.ratioIndex = 7; p.inputDb = 20.0; p.harmonics = Harmonics::Second; p.mix = 0.0;
    const auto a = runSine (p, 220.0, 0.5, 1.0);
    double err = 0.0;
    for (size_t i = 47; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) (0.5 * std::sin (twoPi * 220.0 * (double) (i - 47) / fs))));
    std::printf ("Mix 0: max |out - delayed in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    p.mix = 0.6; p.detector = Detector::Band; p.harmonics = Harmonics::Third;
    const auto b1 = runSine (p, 220.0, 0.5, 1.0, 512), b2 = runSine (p, 220.0, 0.5, 1.0, 37), b3 = runSine (p, 220.0, 0.5, 1.0, 1);
    double d = 0.0;
    for (size_t i = 0; i < b1.size(); ++i) d = std::max ({ d, (double) std::abs (b1[i] - b2[i]), (double) std::abs (b1[i] - b3[i]) });
    std::printf ("blocks 512 / 37 / 1: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
