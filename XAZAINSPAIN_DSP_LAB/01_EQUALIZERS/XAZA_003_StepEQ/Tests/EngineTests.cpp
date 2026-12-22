// XAZA STEP EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/StepEqEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::stq;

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

Gen music() { return [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 220.0 * t) + 0.1 * std::sin (twoPi * 3100.0 * t), 0.25 * std::sin (twoPi * 97.0 * t) - 0.1 * std::sin (twoPi * 7000.0 * t) }; }; }
Gen impulse() { return [] (size_t i) { const double v = i == 0 ? 1.0 : 0.0; return std::pair<double, double> { v, v }; }; }

std::complex<double> dft (const std::vector<float>& x, double f)
{
    std::complex<double> a {};
    for (size_t i = 0; i < x.size(); ++i) a += (double) x[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
    return a;
}

Set busy()
{
    Set s;
    s.hpf = 4; s.lsFreq = 5; s.lsGain = 1.5; s.lowFreq = 8; s.lowGain = 2.0; s.lowQ = 2;
    s.midFreq = 9; s.midGain = -2.5; s.midQ = 4; s.highFreq = 6; s.highGain = 1.0; s.highQ = 3;
    s.hsFreq = 9; s.hsGain = 2.0; s.lpf = 2;
    return s;
}
} // namespace

TEST_CASE ("Flat settings: bit-exact pass-through in Linked, Dual and Mid/Side", "[neutral]")
{
    for (int m = 0; m < 3; ++m)
    {
        Params p; p.channels = (Channels) m;
        const auto [l, r] = run (p, 48000, music());
        bool same = true;
        for (size_t i = 0; i < l.size(); ++i) { const auto [a, b] = music() (i); same = same && l[i] == (float) a && r[i] == (float) b; }
        std::printf ("%s: all gains 0, filters off: output == input bit for bit: %s\n", std::vector<const char*> { "Linked", "Dual", "Mid/Side" }[m], same ? "yes" : "no");
        REQUIRE (same);
    }
}

TEST_CASE ("Processed curve equals the design (impulse response, all sections, both curve laws)", "[curve]")
{
    for (int c = 0; c < 2; ++c)
    {
        Params p; p.qlaw = (QLaw) c; p.sets[0] = busy();
        const auto [l, r] = run (p, 96000, impulse());
        double worst = 0.0;
        for (double f : { 20.0, 40.0, 80.0, 125.0, 300.0, 1000.0, 1250.0, 2500.0, 5000.0, 10000.0, 18000.0 })
            worst = std::max (worst, std::abs (gainToDb (std::abs (dft (l, f))) - responseDb (p, 0, fs, f)));
        std::printf ("%s: 7 sections on, max |measured - design| 20 Hz .. 18 kHz = %.5f dB\n", c == 0 ? "Constant Q" : "Proportional Q", worst);
        REQUIRE (worst < 0.001);
    }
}

TEST_CASE ("Bells reach the stepped gain exactly at the stepped frequency", "[steps]")
{
    double worst = 0.0;
    int checked = 0;
    for (double g : { -16.0, -6.5, -0.5, 0.5, 3.0, 12.0, 16.0 })
        for (int fi = 0; fi < count (midFreqs); fi += 4)
            for (int qi = 0; qi < count (bellQs); qi += 3)
            {
                Params p; p.sets[0].midFreq = fi; p.sets[0].midGain = g; p.sets[0].midQ = qi;
                worst = std::max (worst, std::abs (responseDb (p, 0, fs, midFreqs[fi]) - g));
                ++checked;
            }
    std::printf ("%d mid-bell steps (gain -16 .. +16, 200 Hz .. 8 kHz, Q 0.35 .. 4): max |gain at centre - step| = %.6f dB\n", checked, worst);
    REQUIRE (worst < 0.001);
    std::printf ("gain 0.3 dB is stored as %.1f dB, 15.8 as %.1f, 20 as %.1f\n", snapGain (0.3), snapGain (15.8), snapGain (20.0));
    REQUIRE (snapGain (0.3) == 0.5);
    REQUIRE (snapGain (20.0) == 16.0);
}

TEST_CASE ("Proportional Q: the bell narrows with gain as Q (1 + |g| / 12)", "[propq]")
{
    auto halfWidthOct = [] (QLaw c, double g)
    {
        Params p; p.qlaw = c; p.sets[0].midFreq = 7; p.sets[0].midGain = g; p.sets[0].midQ = 3;   // 1 kHz, Q 1
        double lo = 1000.0, hi = 1000.0;
        while (responseDb (p, 0, fs, lo) > g / 2) lo /= 1.0005;
        while (responseDb (p, 0, fs, hi) > g / 2) hi *= 1.0005;
        return std::log2 (hi / lo);
    };
    for (double g : { 3.0, 12.0 })
    {
        const double wc = halfWidthOct (QLaw::ConstantQ, g), wp = halfWidthOct (QLaw::ProportionalQ, g);
        std::printf ("+%.0f dB @1 kHz, Q 1: half-gain width constant %.3f oct, proportional %.3f oct (Q x %.2f)\n", g, wc, wp, 1.0 + g / 12.0);
        REQUIRE (wp < wc);
    }
    REQUIRE (halfWidthOct (QLaw::ConstantQ, 12.0) / halfWidthOct (QLaw::ProportionalQ, 12.0) > 1.7);
}

TEST_CASE ("High-pass and low-pass: 12 dB per octave", "[filters]")
{
    Params p; p.sets[0].hpf = 11; p.sets[0].lpf = 6;   // 100 Hz, 10 kHz
    const double hpAt = responseDb (p, 0, fs, 100.0), oct = responseDb (p, 0, fs, 25.0) - responseDb (p, 0, fs, 12.5);
    const double lpAt = responseDb (p, 0, fs, 10000.0);
    std::printf ("HPF 100 Hz: %.2f dB at 100 Hz, slope 25 -> 12.5 Hz %.2f dB/oct; LPF 10 kHz: %.2f dB at 10 kHz\n", hpAt, oct, lpAt);
    REQUIRE (std::abs (hpAt + 3.01) < 0.05);
    REQUIRE (std::abs (oct - 12.0) < 0.2);
    REQUIRE (std::abs (lpAt + 3.01) < 0.05);
}

TEST_CASE ("Dual and Mid/Side: set B on the right / side channel only", "[channels]")
{
    Params p; p.sets[0] = busy();
    p.channels = Channels::Dual;
    {
        const auto [l, r] = run (p, 48000, music());
        bool rSame = true;
        for (size_t i = 0; i < r.size(); ++i) rSame = rSame && r[i] == (float) music() (i).second;
        std::printf ("Dual, set B flat: right channel bit-exact: %s\n", rSame ? "yes" : "no");
        REQUIRE (rSame);
    }
    p.channels = Channels::MidSide;
    Gen side = [] (size_t i) { const double v = 0.3 * std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { v, -v }; };
    const auto [l, r] = run (p, 48000, side);
    bool same = true;
    for (size_t i = 0; i < l.size(); ++i) same = same && l[i] == (float) side (i).first && r[i] == (float) side (i).second;
    std::printf ("Mid/Side, set A busy, set B flat, side-only input: output bit-exact: %s\n", same ? "yes" : "no");
    REQUIRE (same);
}

TEST_CASE ("Same output for any host block size, with step changes", "[blocks]")
{
    for (int m = 0; m < 3; ++m)
    {
        std::vector<float> ref;
        bool same = true;
        for (int block : { 512, 1, 37, 256 })
        {
            Engine e; e.prepare (fs, block, 2); Params p; p.channels = (Channels) m; p.sets[0] = busy(); e.snapParams (p);
            const size_t n = 24000;
            std::vector<float> l (n), r (n);
            for (size_t i = 0; i < n; ++i) { const auto [a, b] = music() (i); l[i] = (float) a; r[i] = (float) b; }
            for (size_t s = 0; s < n; )
            {
                const size_t len = std::min ({ (size_t) block, n - s, s < 6000 ? 6000 - s : n });
                if (s >= 6000) { p.sets[0].midGain = 4.0; p.sets[0].midFreq = 3; p.sets[1].hsGain = -3.0; e.setParams (p); }
                float* ch[2] = { l.data() + s, r.data() + s };
                e.process (ch, (int) len);
                s += len;
            }
            if (ref.empty()) ref = l; else same = same && ref == l;
        }
        std::printf ("%s: blocks 512 / 1 / 37 / 256 with step changes at 6000 samples give identical output: %s\n", std::vector<const char*> { "Linked", "Dual", "Mid/Side" }[m], same ? "yes" : "no");
        REQUIRE (same);
    }
}
