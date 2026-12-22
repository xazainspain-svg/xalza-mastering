// XAZA PRECISION COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/PrecisionCompEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::prc;

namespace
{
constexpr double fs = 48000.0;
constexpr size_t L = 480;   // latency 10 ms
using Gen = std::function<std::pair<double, double> (size_t)>;
const char* names[] = { "Clean", "Bus", "Vocal", "Bass", "Punch", "Opto" };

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

double settledGain (const Params& p, const Gen& g, double inPeak)
{
    const auto [l, r] = run (p, 3 * 48000, g);
    double a = 0.0; for (size_t i = 2 * 48000; i < l.size(); ++i) a = std::max (a, (double) std::abs (l[i]));
    return gainToDb (a / inPeak);
}
} // namespace

TEST_CASE ("Below the knee: output = input delayed by 10 ms, bit exact, any lookahead and style", "[pass]")
{
    Gen sig = [] (size_t i) { return std::pair<double, double> { 0.03 * std::sin (twoPi * 440.0 * (double) i / fs), 0.02 * std::sin (twoPi * 97.0 * (double) i / fs) }; };
    int exact = 0;
    for (int s = 0; s < 6; ++s)
    {
        Params p; p.style = (Style) s; p.lookaheadMs = s * 2.0;
        const auto [l, r] = run (p, 48000, sig);
        bool same = true;
        for (size_t i = L; i < l.size(); ++i) { const auto [a, b] = sig (i - L); same = same && l[i] == (float) a && r[i] == (float) b; }
        exact += same;
    }
    std::printf ("latency %d samples; peaks -30.5 dBFS (threshold -18, knee 6): 6 of 6 styles (lookahead 0 .. 10 ms) give the delayed input: %d\n", (int) L, exact);
    REQUIRE (exact == 6);
}

TEST_CASE ("Static curve with range and auto gain against the formula, every style", "[static]")
{
    for (int s = 0; s < 6; ++s)
    {
        Params p; p.style = (Style) s; p.thresholdDb = -30.0; p.ratio = 6.0; p.kneeDb = 12.0; p.rangeDb = 12.0; p.autoGain = true; p.outputDb = -1.0; p.attackMs = 0.05; p.releaseMs = 10.0;
        double worst = 0.0;
        for (double inDb = -54.0; inDb <= 0.01; inDb += 3.0)
        {
            const auto [l, r] = run (p, 3 * 48000, dc (dbToGain (inDb)));
            worst = std::max (worst, std::abs (gainToDb (std::abs ((double) l.back())) - steadyOutputDb (inDb, p)));
        }
        std::printf ("%-5s: threshold -30, 6:1, knee 12, range 12 dB, auto gain %+.2f dB: worst error vs formula %.4f dB\n", names[s], autoGainDb (p), worst);
        REQUIRE (worst < 0.01);
    }
}

TEST_CASE ("Lookahead: gain reduction starts before the transient arrives", "[lookahead]")
{
    // -40 dBFS DC, then a 0 dBFS step; threshold -30, ratio 20, knee 0, attack 1 ms, Clean (peak detector)
    Gen g = [] (size_t i) { const double v = i < 9600 ? 0.01 : 1.0; return std::pair<double, double> { v, v }; };
    double over[2] {}; int lead[2] {};
    for (int k = 0; k < 2; ++k)
    {
        Params p; p.thresholdDb = -30.0; p.ratio = 20.0; p.kneeDb = 0.0; p.attackMs = 1.0; p.releaseMs = 200.0; p.lookaheadMs = k == 0 ? 0.0 : 5.0;
        const auto [l, r] = run (p, 24000, g);
        // gain on the output, aligned: output sample i + L carries input sample i
        int first = -1;
        for (size_t i = 9000; i < 9600; ++i) if (gainToDb (std::abs ((double) l[i + L]) / 0.01) < -0.01) { first = (int) i; break; }
        lead[k] = first < 0 ? 0 : 9600 - first;
        double pk = 0.0; for (size_t i = 9600; i < 9600 + 4800; ++i) pk = std::max (pk, (double) std::abs (l[i + L]));
        over[k] = gainToDb (pk);
    }
    std::printf ("step to 0 dBFS, attack 1 ms: lookahead 0 -> reduction starts %d samples early, output peak %.2f dBFS; lookahead 5 ms -> %d samples early (240 = 5 ms), output peak %.2f dBFS\n", lead[0], over[0], lead[1], over[1]);
    REQUIRE (lead[0] == 0);
    REQUIRE (lead[1] == 240);
    REQUIRE (over[1] < over[0] - 6.0);
}

TEST_CASE ("Sidechain filters and audition", "[sidechain]")
{
    Params p; p.thresholdDb = -24.0; p.ratio = 4.0; p.releaseMs = 300.0;
    const double bassOff = settledGain (p, sine (50.0, 0.5), 0.5);
    p.scHpfHz = 500.0; const double bassHp = settledGain (p, sine (50.0, 0.5), 0.5);
    p.scHpfHz = 0.0;
    const double trebOff = settledGain (p, sine (10000.0, 0.5), 0.5);
    p.scLpfHz = 1000.0; const double trebLp = settledGain (p, sine (10000.0, 0.5), 0.5);
    p.scLpfHz = 0.0; p.scHpfHz = 500.0; p.audition = true;
    const double aud = settledGain (p, sine (50.0, 0.5), 0.5);
    const double hpTheory = gainToDb (std::abs (designBiquad (FilterType::HighPass, fs, 500.0, 0.7071067811865476).response (50.0, fs)));
    std::printf ("50 Hz: gain %.2f dB, with SC HPF 500 Hz %.2f dB; 10 kHz: gain %.2f dB, with SC LPF 1 kHz %.2f dB; audition HPF 500 Hz on 50 Hz: %.2f dB (filter %.2f dB)\n",
                 bassOff, bassHp, trebOff, trebLp, aud, hpTheory);
    REQUIRE (bassOff < -8.0); REQUIRE (bassHp > -0.01);
    REQUIRE (trebOff < -8.0); REQUIRE (trebLp > -0.01);
    REQUIRE (std::abs (aud - hpTheory) < 0.05);
}

TEST_CASE ("Styles change the release: Bus and Opto slow down with deep gain reduction", "[styles]")
{
    Gen g = [] (size_t i) { const double v = i < 48000 ? 1.0 : 0.001; return std::pair<double, double> { v, v }; };
    for (Style s : { Style::Clean, Style::Bus, Style::Opto })
    {
        Params p; p.style = s; p.thresholdDb = -36.0; p.ratio = 10.0; p.kneeDb = 0.0; p.attackMs = 1.0; p.releaseMs = 200.0;
        const auto [l, r] = run (p, 4 * 48000, g);
        size_t a = 48000; while (gainToDb (std::abs ((double) l[a + L]) / 0.001) < -24.0) ++a;
        size_t b = a; while (gainToDb (std::abs ((double) l[b + L]) / 0.001) < -3.0) ++b;
        const double t = (double) (b - a) / fs, th = programReleaseSeconds (24.0, 3.0, 0.2, styleDef (s).programScaleDb);
        std::printf ("%-5s: GR 24 -> 3 dB in %.1f ms (formula %.1f ms)\n", names[(int) s], t * 1000, th * 1000);
        REQUIRE (std::abs (t - th) < 0.002);
    }
}

TEST_CASE ("Stereo link 0 / 100 %", "[link]")
{
    Gen g = [] (size_t) { return std::pair<double, double> { 1.0, 0.01 }; };
    Params p; p.thresholdDb = -30.0; p.ratio = 4.0; p.link = 0.0;
    const auto [l0, r0] = run (p, 48000, g);
    p.link = 1.0;
    const auto [l1, r1] = run (p, 48000, g);
    std::printf ("right -40 dBFS next to a 0 dBFS left: link 0 gain %.5f dB, link 100 %% gain %.3f dB (left %.3f dB)\n", gainToDb (r0.back() / 0.01), gainToDb (r1.back() / 0.01), gainToDb (l1.back()));
    REQUIRE (std::abs (gainToDb (r0.back() / 0.01)) < 1.0e-4);
    REQUIRE (std::abs (gainToDb (r1.back() / 0.01) - gainToDb (l1.back())) < 1.0e-4);
}

TEST_CASE ("Mix 0 is the delayed dry signal; output independent of block size", "[mix][blocks]")
{
    Params p; p.thresholdDb = -30.0; p.ratio = 8.0; p.outputDb = 6.0; p.mix = 0.0;
    const Gen s = sine (220.0, 0.5);
    const auto a = run (p, 48000, s).first;
    double err = 0.0;
    for (size_t i = L; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - (float) s (i - L).first));
    std::printf ("Mix 0: max |out - delayed in| = %.3g\n", err);
    REQUIRE (err == 0.0);
    double d = 0.0;
    for (int st = 0; st < 6; ++st)
    {
        p.mix = 0.6; p.style = (Style) st; p.lookaheadMs = 3.0; p.scHpfHz = 120.0; p.scLpfHz = 8000.0; p.link = 0.4; p.autoGain = true;
        Gen sg = [] (size_t i) { return std::pair<double, double> { 0.5 * std::sin (twoPi * 220.0 * (double) i / fs), 0.3 * std::sin (twoPi * 330.0 * (double) i / fs) }; };
        const auto b1 = run (p, 24000, sg, 512), b2 = run (p, 24000, sg, 37), b3 = run (p, 24000, sg, 1);
        for (size_t i = 0; i < b1.first.size(); ++i) d = std::max ({ d, (double) std::abs (b1.first[i] - b2.first[i]), (double) std::abs (b1.second[i] - b3.second[i]) });
    }
    std::printf ("blocks 512 / 37 / 1, six styles, lookahead, filters, link 40 %%, auto gain: max difference %.3g\n", d);
    REQUIRE (d == 0.0);
}
