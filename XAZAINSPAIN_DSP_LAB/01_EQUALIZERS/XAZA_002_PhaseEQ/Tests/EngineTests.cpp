// XAZA PHASE EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/PhaseEqEngine.h"
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::phq;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

Params program()
{
    Params p;
    p.bands[0] = { true, BandType::LowCut, 30.0, 0.0, 0.707, 1, Route::Stereo };
    p.bands[1] = { true, BandType::Bell, 120.0, 6.0, 1.0, 1, Route::Stereo };
    p.bands[2] = { true, BandType::Bell, 2500.0, -4.0, 2.0, 1, Route::Stereo };
    p.bands[3] = { true, BandType::HighShelf, 9000.0, 3.0, 0.707, 1, Route::Stereo };
    return p;
}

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

Gen impulse() { return [] (size_t i) { const double v = i == 0 ? 1.0 : 0.0; return std::pair<double, double> { v, v }; }; }

std::complex<double> dft (const std::vector<float>& x, double f)
{
    std::complex<double> a {};
    for (size_t i = 0; i < x.size(); ++i) a += (double) x[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
    return a;
}

/** Unwrapped phase of the Minimum curve at f, stepped on the kernel grid as the engine does. */
double unwrappedPhase (const Params& p, double f, int n)
{
    double prev = std::arg (response (p, fs, 0.0, 0)), u = prev;
    const double step = fs / n;
    for (double g = step; g <= f + 1e-9; g += std::min (step, f - g + step))
    {
        const double ph = std::arg (response (p, fs, std::min (g, f), 0));
        double d = ph - prev;
        while (d > pi) d -= twoPi;
        while (d < -pi) d += twoPi;
        u += d; prev = ph;
        if (g >= f) break;
    }
    return u;
}

double wrap (double a) { while (a > pi) a -= twoPi; while (a < -pi) a += twoPi; return a; }
const double freqs[] = { 50, 80, 120, 200, 500, 1000, 2500, 4000, 9000, 15000 };
} // namespace

TEST_CASE ("Neutral: Minimum passes the input, FIR modes give the input delayed by the latency", "[neutral]")
{
    Gen sig = [] (size_t i) { return std::pair<double, double> { 0.5 * std::sin (twoPi * 440.0 * (double) i / fs), 0.3 * std::sin (twoPi * 97.0 * (double) i / fs) }; };
    for (int m = 0; m < 3; ++m)
    {
        Params p; p.mode = (Mode) m;
        Engine e; e.prepare (fs, 512, 2);
        const size_t L = (size_t) (m == 0 ? 0 : 4096 + 256);
        const auto [l, r] = run (p, 48000, sig);
        double err = 0.0;
        for (size_t i = L; i < l.size(); ++i) { const auto [a, b] = sig (i - L); err = std::max ({ err, std::abs (l[i] - a), std::abs (r[i] - b) }); }
        std::printf ("%s: latency %zu samples, max |out - delayed in| = %.2e\n", std::vector<const char*> { "Minimum", "Linear", "Mixed" }[m], L, err);
        REQUIRE (err < 1.0e-6);
    }
}

TEST_CASE ("Magnitude of the three modes against the designed curve (impulse response)", "[magnitude]")
{
    for (int m = 0; m < 3; ++m)
    {
        Params p = program(); p.mode = (Mode) m;
        const auto [l, r] = run (p, 2 * 48000, impulse());
        double worst = 0.0;
        for (double f : freqs) worst = std::max (worst, std::abs (gainToDb (std::abs (dft (l, f))) - responseDb (p, fs, f)));
        std::printf ("%s: max |measured - design| over 50 Hz .. 15 kHz = %.4f dB\n", std::vector<const char*> { "Minimum", "Linear", "Mixed 50 %" }[m], worst);
        REQUIRE (worst < (m == 0 ? 0.001 : 0.05));
    }
}

TEST_CASE ("Phase: Linear = pure delay, Mixed = blend x Minimum phase, Minimum = IIR phase", "[phase]")
{
    const int n = firLength (fs);
    const double lat = n / 2 + n / partitionsPerFir;
    for (double blend : { 0.0, 0.5, 1.0 })
    {
        Params p = program(); p.mode = blend == 0.0 ? Mode::Linear : Mode::Mixed; p.blend = blend;
        const auto [l, r] = run (p, 2 * 48000, impulse());
        double worst = 0.0, lf = 0.0;
        for (double f : freqs)
        {
            const double measured = std::arg (dft (l, f) * std::polar (1.0, twoPi * f / fs * lat));
            const double e = std::abs (wrap (measured - blend * unwrappedPhase (p, f, n)));
            if (f < 200.0) lf = std::max (lf, e); else worst = std::max (worst, e);
        }
        std::printf ("blend %.1f: max |phase - (blend * minimum phase + delay %d)| = %.4f rad from 200 Hz up, %.4f rad at 50-120 Hz\n", blend, (int) lat, worst, lf);
        REQUIRE (worst < 0.01);
        REQUIRE (lf < 0.15);
    }
    Params p = program();
    const auto [l, r] = run (p, 2 * 48000, impulse());
    double worst = 0.0;
    for (double f : freqs) worst = std::max (worst, std::abs (wrap (std::arg (dft (l, f)) - std::arg (response (p, fs, f, 0)))));
    std::printf ("Minimum: max |phase - IIR design phase| = %.2e rad, latency 0\n", worst);
    REQUIRE (worst < 1.0e-3);
}

TEST_CASE ("Pre-ringing energy falls as the blend moves from Linear to Minimum", "[preecho]")
{
    Params base; base.bands[0] = { true, BandType::Bell, 200.0, 12.0, 6.0, 1, Route::Stereo };
    double pre[4];
    const double blends[] = { 0.0, 0.5, 1.0 };
    for (int k = 0; k < 4; ++k)
    {
        Params p = base;
        if (k < 3) { p.mode = k == 0 ? Mode::Linear : Mode::Mixed; p.blend = blends[k]; }
        const auto [l, r] = run (p, 48000, impulse());
        const size_t L = k < 3 ? 4096 + 256 : 0;
        double before = 0.0, total = 0.0;
        for (size_t i = 0; i < l.size(); ++i)
        {
            const double v = l[i] - (i == L ? 1.0 : 0.0);
            total += v * v;
            if (i < L) before += v * v;
        }
        pre[k] = before > 0.0 ? powerToDb (before / total) : -400.0;
    }
    std::printf ("ringing energy before the impulse (relative to all ringing): Linear %.2f dB, Mixed 50 %% %.2f dB, Mixed 100 %% %.2f dB, Minimum %.0f dB\n",
                 pre[0], pre[1], pre[2], pre[3]);
    REQUIRE (pre[0] > -4.0);
    REQUIRE (pre[1] < pre[0] - 3.0);
    REQUIRE (pre[2] < pre[1] - 6.0);
    REQUIRE (pre[3] < -300.0);
}

TEST_CASE ("Mid / Side routing: a Mid band leaves the side signal untouched", "[ms]")
{
    for (int m = 0; m < 2; ++m)
    {
        Params p; p.mode = (Mode) m;
        p.bands[0] = { true, BandType::Bell, 1000.0, 9.0, 1.0, 1, Route::Mid };
        Gen side = [] (size_t i) { const double v = 0.25 * std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { v, -v }; };
        Gen mid = [] (size_t i) { const double v = 0.25 * std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { v, v }; };
        auto peak = [] (const std::vector<float>& x) { double a = 0; for (size_t i = x.size() / 2; i < x.size(); ++i) a = std::max (a, (double) std::abs (x[i])); return a; };
        const double gs = gainToDb (peak (run (p, 24000, side).first) / 0.25), gm = gainToDb (peak (run (p, 24000, mid).first) / 0.25);
        std::printf ("%s, Mid bell +9 dB @1 kHz: mid gain %.3f dB, side gain %.4f dB\n", m == 0 ? "Minimum" : "Linear", gm, gs);
        REQUIRE (std::abs (gm - 9.0) < 0.02);
        REQUIRE (std::abs (gs) < 0.001);
    }
}

TEST_CASE ("Same output for any host block size, with parameter changes", "[blocks]")
{
    Gen sig = [] (size_t i) { return std::pair<double, double> { 0.4 * std::sin (twoPi * 330.0 * (double) i / fs), 0.4 * std::sin (twoPi * 1700.0 * (double) i / fs) }; };
    for (int m = 0; m < 3; ++m)
    {
        std::vector<float> ref;
        bool same = true;
        for (int block : { 512, 1, 37, 256 })
        {
            Engine e; e.prepare (fs, block, 2); Params p = program(); p.mode = (Mode) m; e.snapParams (p);
            const size_t n = 24000;
            std::vector<float> l (n), r (n);
            for (size_t i = 0; i < n; ++i) { const auto [a, b] = sig (i); l[i] = (float) a; r[i] = (float) b; }
            for (size_t s = 0; s < n; )
            {
                const size_t len = std::min ({ (size_t) block, n - s, s < 6000 ? 6000 - s : n });
                if (s >= 6000) { p.bands[1].gainDb = -3.0; p.bands[2].freq = 3500.0; e.setParams (p); }
                float* ch[2] = { l.data() + s, r.data() + s };
                e.process (ch, (int) len);
                s += len;
            }
            if (ref.empty()) ref = l; else same = same && ref == l;
        }
        std::printf ("%s: blocks 512 / 1 / 37 / 256 with a change at 6000 samples give identical output: %s\n", std::vector<const char*> { "Minimum", "Linear", "Mixed" }[m], same ? "yes" : "no");
        REQUIRE (same);
    }
}

TEST_CASE ("Latency per mode and sample rate", "[latency]")
{
    for (double r : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (r, 512, 2);
        Params p; p.mode = Mode::Linear; e.snapParams (p);
        std::printf ("%.0f Hz: FIR %d taps, latency Linear/Mixed %d samples (%.1f ms), Minimum 0\n", r, e.firTaps(), e.latency(), 1000.0 * e.latency() / r);
        REQUIRE (e.latency() == e.firTaps() / 2 + e.firTaps() / partitionsPerFir);
    }
}
