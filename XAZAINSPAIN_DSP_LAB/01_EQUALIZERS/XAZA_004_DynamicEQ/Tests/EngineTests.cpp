// XAZA DYNAMIC EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/DynamicEqEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::dyq;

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

Gen sine (double hz, double dbfs) { const double a = dbToGain (dbfs); return [hz, a] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / fs); return std::pair<double, double> { v, v }; }; }
Gen impulse() { return [] (size_t i) { const double v = i == 0 ? 1.0 : 0.0; return std::pair<double, double> { v, v }; }; }

std::complex<double> dft (const std::vector<float>& x, double f)
{
    std::complex<double> a {};
    for (size_t i = 0; i < x.size(); ++i) a += (double) x[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
    return a;
}

double tailGainDb (const std::vector<float>& y, double inDb)
{
    double a = 0.0;
    for (size_t i = y.size() - 4800; i < y.size(); ++i) a = std::max (a, (double) std::abs (y[i]));
    return gainToDb (a) - inDb;
}

Params dynBell (double range, double ratio)
{
    Params p;
    auto& b = p.bands[0];
    b.on = true; b.type = BandType::Bell; b.freq = 1000.0; b.q = 2.0; b.gainDb = 0.0;
    b.dynamic = true; b.thresholdDb = -30.0; b.ratio = ratio; b.rangeDb = range; b.attackMs = 5.0; b.releaseMs = 100.0;
    return p;
}
} // namespace

TEST_CASE ("Flat, and a dynamic band below its threshold: bit-exact pass-through", "[neutral]")
{
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.01 * std::sin (twoPi * 1000.0 * t), 0.008 * std::sin (twoPi * 230.0 * t) }; };
    for (int k = 0; k < 2; ++k)
    {
        Params p = k == 0 ? Params {} : dynBell (-12.0, 4.0);
        const auto [l, r] = run (p, 48000, sig);
        bool same = true;
        for (size_t i = 0; i < l.size(); ++i) same = same && l[i] == (float) sig (i).first && r[i] == (float) sig (i).second;
        std::printf ("%s: output == input bit for bit: %s\n", k == 0 ? "no band on" : "dynamic bell 1 kHz, threshold -30, input -40 dBFS", same ? "yes" : "no");
        REQUIRE (same);
    }
}

TEST_CASE ("Static bands: processed curve equals the design", "[static]")
{
    Params p;
    p.bands[0] = { true, BandType::LowCut, 30.0, 0.0, 0.707, 1 };
    p.bands[1] = { true, BandType::LowShelf, 100.0, 2.0, 0.7 };
    p.bands[2] = { true, BandType::Bell, 2500.0, -3.0, 1.5 };
    p.bands[3] = { true, BandType::HighShelf, 10000.0, 1.5, 0.7 };
    p.bands[4] = { true, BandType::HighCut, 20000.0, 0.0, 0.707, 0 };
    const auto [l, r] = run (p, 96000, impulse());
    double worst = 0.0;
    for (double f : { 20.0, 50.0, 100.0, 300.0, 1000.0, 2500.0, 6000.0, 10000.0, 16000.0 })
        worst = std::max (worst, std::abs (gainToDb (std::abs (dft (l, f))) - responseDb (p, fs, f)));
    std::printf ("5 static bands: max |measured - design| 20 Hz .. 16 kHz = %.5f dB\n", worst);
    REQUIRE (worst < 0.001);
}

TEST_CASE ("Dynamic cut and upward boost: steady gain at the band centre against the formula", "[dynamic]")
{
    // sine at the bell centre: detector (band-pass, 0 dB at f) sees the sine RMS = peak - 3.01 dB
    struct Case { double range, ratio, inDb; };
    for (const auto c : { Case { -12.0, 4.0, -20.0 }, Case { -12.0, 4.0, -10.0 }, Case { -12.0, 4.0, -26.0 }, Case { 6.0, 2.0, -16.0 }, Case { 6.0, 2.0, -6.0 } })
    {
        Params p = dynBell (c.range, c.ratio);
        const auto [l, r] = run (p, 2 * 48000, sine (1000.0, c.inDb));
        const double measured = tailGainDb (l, c.inDb);
        const double expected = dynamicOffsetDb (p.bands[0], c.inDb - 3.0103);
        std::printf ("range %+5.1f, ratio %.0f:1, sine %+.0f dBFS: band gain %+.3f dB, formula %+.3f dB\n", c.range, c.ratio, c.inDb, measured, expected);
        REQUIRE (std::abs (measured - expected) < 0.05);
    }
}

TEST_CASE ("Frequency selective: a loud tone outside the band does not move it", "[selective]")
{
    Params p = dynBell (-12.0, 4.0);
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<float> l (48000), r (48000);
    const auto g = sine (100.0, -6.0);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = r[i] = (float) g (i).first; }
    for (size_t s = 0; s < l.size(); s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) 512, l.size() - s)); }
    std::printf ("100 Hz at -6 dBFS into a dynamic bell at 1 kHz (Q 2, threshold -30): offset %.3f dB\n", e.currentOffsetDb (0));
    REQUIRE (e.currentOffsetDb (0) > -0.5);
}

TEST_CASE ("Attack and release time constants of the offset", "[timing]")
{
    Params p = dynBell (-12.0, 20.0);
    p.bands[0].attackMs = 10.0; p.bands[0].releaseMs = 200.0;
    Engine e; e.prepare (fs, 32, 2); e.snapParams (p);
    const auto loud = sine (1000.0, -6.0);
    std::vector<double> off;
    float buf[2][32];
    for (size_t s = 0; s < 3 * 48000; s += 32)
    {
        for (int i = 0; i < 32; ++i) buf[0][i] = buf[1][i] = s < 48000 ? (float) loud (s + (size_t) i).first : 0.0f;
        float* ch[2] = { buf[0], buf[1] };
        e.process (ch, 32);
        off.push_back (e.currentOffsetDb (0));
    }
    // attack: time to 63 % of the full range; release: from the end of the tone to 37 %
    size_t ia = 0; while (off[ia] > -12.0 * (1.0 - std::exp (-1.0))) ++ia;
    size_t ir = 48000 / 32; while (off[ir] < -12.0 * std::exp (-1.0)) ++ir;
    const double attackMs = ia * 32 / 48.0, releaseMs = (ir - 48000 / 32) * 32 / 48.0;
    std::printf ("attack 10 ms: 63 %% of the range after %.2f ms (detector 5 ms included); release 200 ms: 37 %% after %.1f ms\n", attackMs, releaseMs);
    REQUIRE (attackMs > 8.0); REQUIRE (attackMs < 20.0);
    REQUIRE (releaseMs > 190.0); REQUIRE (releaseMs < 230.0);
}

TEST_CASE ("Mid / Side: a dynamic Side band reacts to the side signal only", "[ms]")
{
    Params p = dynBell (-12.0, 4.0);
    p.bands[0].route = Route::Side;
    for (int k = 0; k < 2; ++k)
    {
        const double a = dbToGain (-10.0);
        Gen g = [a, k] (size_t i) { const double v = a * std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { v, k == 0 ? v : -v }; };
        const auto [l, r] = run (p, 48000, g);
        const double gain = tailGainDb (l, -10.0);
        std::printf ("Side band, %s input at -10 dBFS: gain %+.3f dB\n", k == 0 ? "mid-only" : "side-only", gain);
        if (k == 0) REQUIRE (std::abs (gain) < 1.0e-4);
        else REQUIRE (std::abs (gain - dynamicOffsetDb (p.bands[0], -13.0103)) < 0.05);
    }
}

TEST_CASE ("Same output for any host block size", "[blocks]")
{
    Gen g = [] (size_t i) { const double t = (double) i / fs; const double env = std::fmod (t, 0.25) < 0.1 ? 0.5 : 0.02; return std::pair<double, double> { env * std::sin (twoPi * 1000.0 * t), 0.7 * env * std::sin (twoPi * 1000.0 * t + 1.0) }; };
    std::vector<float> ref;
    bool same = true;
    for (int block : { 512, 1, 37, 256 })
    {
        Params p = dynBell (-9.0, 3.0);
        p.bands[1] = { true, BandType::HighShelf, 8000.0, 2.0, 0.7 };
        p.bands[1].dynamic = true; p.bands[1].rangeDb = 4.0; p.bands[1].thresholdDb = -40.0;
        const auto [l, r] = run (p, 24000, g, block);
        if (ref.empty()) ref = l; else same = same && ref == l;
    }
    std::printf ("bursts through two dynamic bands: blocks 512 / 1 / 37 / 256 give identical output: %s\n", same ? "yes" : "no");
    REQUIRE (same);
}
