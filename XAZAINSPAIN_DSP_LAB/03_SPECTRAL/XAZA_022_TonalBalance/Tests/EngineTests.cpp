// XAZA TONAL BALANCE - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TonalBalanceEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::tonal;

namespace
{
struct Stereo { std::vector<float> l, r; };

/** Portable white noise (LCG, sum of 4 uniforms), optionally one-pole tilted (pole > 0 = darker). */
Stereo noise (int n, double amp, unsigned long long seed, double pole = 0.0)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    double yl = 0, yr = 0;
    for (int i = 0; i < n; ++i)
    {
        yl = pole * yl + (u() + u() + u() + u()); yr = pole * yr + (u() + u() + u() + u());
        s.l[(size_t) i] = (float) (amp * yl); s.r[(size_t) i] = (float) (amp * yr);
    }
    return s;
}

Stereo run (Engine& e, const Params& p, Stereo in, int block = 512, double fs = 48000.0)
{
    e.prepare (fs, 2); e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int len = std::min (block, (int) in.l.size() - pos);
        float* ptr[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ptr, len);
    }
    return in;
}

/** 1/3-octave band levels (dB) of x[from, from + 65536) with a Hann-windowed FFT. */
std::vector<double> bands (const std::vector<float>& x, int from, double fs = 48000.0)
{
    const int M = 65536;
    Fft f; f.prepare (M);
    auto win = window::hann (M, true);
    std::vector<double> buf ((size_t) M);
    std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    for (int i = 0; i < M; ++i) buf[(size_t) i] = x[(size_t) (from + i)] * win[(size_t) i];
    f.forwardReal (buf.data(), X.data());
    std::vector<double> out;
    for (int b = 0; b < maxBands; ++b)
    {
        const double lo = bandCentre (b) * std::exp2 (-1.0 / 6.0), hi = bandCentre (b) * std::exp2 (1.0 / 6.0);
        double s = 0; for (int k = (int) std::ceil (lo * M / fs); k < hi * M / fs && k <= M / 2; ++k) s += std::norm (X[(size_t) k]);
        out.push_back (10.0 * std::log10 (s + 1.0e-30));
    }
    return out;
}

/** Least-squares slope (dB/oct) of band levels between bands b0..b1. */
double slope (const std::vector<double>& v, int b0, int b1)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    for (int b = b0; b <= b1; ++b) { const double x = b / 3.0; sx += x; sy += v[(size_t) b]; sxx += x * x; sxy += x * v[(size_t) b]; ++n; }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}
constexpr int b100 = 7, b10k = 27;   // 1/3-octave bands centred at 100.8 Hz and 10.24 kHz
} // namespace

TEST_CASE ("Latency is exactly N; Amount 0 = delayed input, exactly", "[latency]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Engine e;
        Stereo imp { std::vector<float> (20000, 0.0f), std::vector<float> (20000, 0.0f) };
        imp.l[100] = imp.r[100] = 0.5f;
        const auto o = run (e, Params {}, imp, 512, fs);
        int peak = 0; for (int i = 0; i < 20000; ++i) if (std::abs (o.l[(size_t) i]) > std::abs (o.l[(size_t) peak])) peak = i;
        CHECK (peak == 100 + e.latency());
        Params p; p.amount = 0.0;
        const auto in = noise (96000, 0.02, 3);
        const auto out = run (e, p, in, 512, fs);
        const int N = e.latency();
        double err = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) err = std::max (err, (double) std::abs (out.l[i] - in.l[i - (size_t) N]));
        std::printf ("[latency] %.0f Hz: impulse at %d (N = %d), amount 0: max |out - delayed in| %.2e\n", fs, peak - 100, N, err);
        CHECK (err == 0.0);
    }
}

TEST_CASE ("A signal already on the target is left (almost) alone", "[ontarget]")
{
    // white noise reads +3.01 dB/oct in 1/3-octave bands: target tilt +3
    Engine e; Params p; p.tiltDbOct = 3.0; p.amount = 1.0; p.speedSec = 1.0; p.maxBoostDb = 12; p.maxCutDb = 12;
    const int n = 48000 * 8;
    const auto in = noise (n, 0.02, 5);
    const auto out = run (e, p, in);
    double worst = 0; for (int b = 3; b < e.numBands() - 1; ++b) worst = std::max (worst, std::abs (e.appliedBandDb (b)));
    const auto bi = bands (in.l, n - 65536 - e.latency()), bo = bands (out.l, n - 65536);
    double dmax = 0; for (int b = b100; b <= b10k; ++b) dmax = std::max (dmax, std::abs (bo[(size_t) b] - bi[(size_t) b]));
    std::printf ("[ontarget] white noise, target +3 dB/oct: largest applied correction %.2f dB; output vs input 100 Hz-10 kHz max %.2f dB\n", worst, dmax);
    CHECK (worst < 1.0);
    CHECK (dmax < 1.0);
}

TEST_CASE ("An off-target tilt is moved to the target", "[tilt]")
{
    Engine e; Params p; p.tiltDbOct = 0.0; p.amount = 1.0; p.speedSec = 1.0; p.maxBoostDb = 12; p.maxCutDb = 12;
    const int n = 48000 * 8;
    const auto in = noise (n, 0.02, 7);   // +3.01 dB/oct
    const auto out = run (e, p, in);
    const double si = slope (bands (in.l, n - 65536 - e.latency()), b100, b10k), so = slope (bands (out.l, n - 65536), b100, b10k);
    p.amount = 0.5; Engine e2;
    const auto half = run (e2, p, in);
    const double sh = slope (bands (half.l, n - 65536), b100, b10k);
    std::printf ("[tilt] slope 100 Hz-10 kHz: input %+.2f dB/oct, target 0: amount 100 %% %+.2f, amount 50 %% %+.2f dB/oct\n", si, so, sh);
    CHECK (std::abs (so) < 0.5);
    CHECK (std::abs (sh - si / 2.0) < 0.5);
}

TEST_CASE ("Max boost / max cut are respected", "[limits]")
{
    Engine e; Params p; p.tiltDbOct = -6.0; p.amount = 1.0; p.speedSec = 0.5; p.maxBoostDb = 2.0; p.maxCutDb = 3.0;
    const auto in = noise (48000 * 4, 0.02, 9);
    run (e, p, in);
    double mx = -99, mn = 99; for (int b = 0; b < e.numBands(); ++b) { mx = std::max (mx, e.appliedBandDb (b)); mn = std::min (mn, e.appliedBandDb (b)); }
    std::printf ("[limits] boost 2 / cut 3: applied range %+.3f .. %+.3f dB\n", mn, mx);
    CHECK (mx <= 2.0 + 1e-9);
    CHECK (mn >= -3.0 - 1e-9);
    CHECK (mn < -2.9);   // the limit is actually reached on this strongly off-target input
}

TEST_CASE ("Hold freezes the curve; silence below the gate does not move it", "[hold]")
{
    Engine e; Params p; p.tiltDbOct = 0.0; p.amount = 1.0; p.speedSec = 0.5; p.maxBoostDb = 12; p.maxCutDb = 12;
    e.prepare (48000.0, 2); e.snapParams (p);
    auto feed = [&e] (Stereo s) { for (int pos = 0; pos < (int) s.l.size(); pos += 512) { float* c[2] = { s.l.data() + pos, s.r.data() + pos }; e.process (c, std::min (512, (int) s.l.size() - pos)); } };
    feed (noise (48000 * 4, 0.02, 11));
    std::vector<double> before;
    feed (noise (48000, 0.00001, 12));   // frames that still overlap the noise count, and the 100 ms glide settles; then silence must not move the curve
    before.clear(); for (int b = 0; b < e.numBands(); ++b) before.push_back (e.appliedBandDb (b));
    feed (noise (48000 * 3, 0.00001, 12));   // about -100 dBFS: gate closed
    double dg = 0; for (int b = 0; b < e.numBands(); ++b) dg = std::max (dg, std::abs (e.appliedBandDb (b) - before[(size_t) b]));
    p.hold = true; e.setParams (p);
    feed (noise (48000 * 3, 0.02, 13, 0.95));   // much darker input while holding
    double dh = 0; for (int b = 0; b < e.numBands(); ++b) dh = std::max (dh, std::abs (e.appliedBandDb (b) - before[(size_t) b]));
    p.hold = false; e.setParams (p);
    feed (noise (48000 * 3, 0.02, 14, 0.95));
    double dr = 0; for (int b = 0; b < e.numBands(); ++b) dr = std::max (dr, std::abs (e.appliedBandDb (b) - before[(size_t) b]));
    std::printf ("[hold] max curve change: silence %.4f dB, hold + darker input %.4f dB, released %.2f dB\n", dg, dh, dr);
    CHECK (dg < 1.0e-3);
    CHECK (dh < 1.0e-3);
    CHECK (dr > 3.0);
}

TEST_CASE ("Mix 0 / delta; block independence; NaN; mono", "[misc]")
{
    Engine e; Params p; p.amount = 1.0; p.tiltDbOct = 0.0; p.speedSec = 0.5; p.mix = 0.0;
    const auto in = noise (48000 * 2, 0.02, 15);
    const auto d = run (e, p, in);
    const int N = e.latency();
    double err = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) err = std::max (err, (double) std::abs (d.l[i] - in.l[i - (size_t) N]));
    CHECK (err == 0.0);
    p.mix = 1.0; const auto wet = run (e, p, in);
    p.delta = true; const auto del = run (e, p, in);
    double m = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) m = std::max (m, (double) std::abs (del.l[i] - (wet.l[i] - in.l[i - (size_t) N])));
    std::printf ("[misc] delta vs (processed - delayed dry): max error %.2e\n", m);
    CHECK (m < 1.0e-6);
    p.delta = false;
    const auto ref = run (e, p, in, 512);
    for (int b : { 1, 37, 4096 }) { const auto o = run (e, p, in, b); CHECK (o.l == ref.l); CHECK (o.r == ref.r); }
    auto bad = noise (9600, 0.02, 2); bad.l[50] = std::numeric_limits<float>::quiet_NaN(); bad.r[70] = std::numeric_limits<float>::infinity();
    const auto ob = run (e, p, bad);
    bool ok = true; for (size_t i = 0; i < ob.l.size(); ++i) ok = ok && std::isfinite (ob.l[i]) && std::isfinite (ob.r[i]);
    CHECK (ok);
    Params pm; pm.amount = 0.0; Engine mono; mono.prepare (48000.0, 1); mono.snapParams (pm);
    std::vector<float> x (8192, 0.0f); x[10] = 1.0f; float* ptr[1] = { x.data() };
    mono.process (ptr, 8192);
    CHECK (std::abs (x[(size_t) (10 + mono.latency())] - 1.0f) < 1.0e-6f);
}
