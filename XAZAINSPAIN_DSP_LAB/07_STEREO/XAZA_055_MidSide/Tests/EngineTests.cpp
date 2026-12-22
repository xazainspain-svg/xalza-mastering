// XAZA MID/SIDE - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MidSideEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::ms;

namespace
{
struct Stereo { std::vector<float> l, r; };

/** Portable noise (same sequence on every compiler): 64-bit LCG + sum of 4 uniforms. Partially correlated. */
Stereo noise (int n, double amp, unsigned long long seed, double corr = 0.5)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i)
    {
        const double c = u() + u() + u() + u(), a = u() + u() + u() + u(), b = u() + u() + u() + u();
        s.l[(size_t) i] = (float) (amp * (corr * c + (1 - corr) * a));
        s.r[(size_t) i] = (float) (amp * (corr * c + (1 - corr) * b));
    }
    return s;
}

/** L = m*sin(f), R = m*sin(f) + side term: mid sine at fm, side sine at fs_. */
Stereo midSide (double fm, double am, double fsd, double as, double rate, int n)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
    {
        const double m = am * std::sin (twoPi * fm * i / rate), sd = as * std::sin (twoPi * fsd * i / rate);
        s.l[(size_t) i] = (float) (m + sd); s.r[(size_t) i] = (float) (m - sd);
    }
    return s;
}

Stereo run (Engine& e, Stereo in, int block = 512)
{
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int len = std::min (block, (int) in.l.size() - pos);
        float* p[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (p, len);
    }
    return in;
}

Stereo run (const Params& p, Stereo in, double fs = 48000.0, int block = 512, bool force = false)
{
    Engine e; e.prepare (fs, 512, 2); e.setForceProcessing (force); e.snapParams (p);
    return run (e, std::move (in), block);
}

double rmsDb (const std::vector<float>& x, int from, int to)
{
    double s = 0; for (int i = from; i < to; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return powerToDb (s / (to - from), -240.0);
}

/** Level of one frequency (single-bin DFT on a whole number of cycles). */
double toneDb (const std::vector<float>& x, double f, double fs, int from, int to)
{
    double re = 0, im = 0;
    for (int i = from; i < to; ++i) { re += x[(size_t) i] * std::cos (twoPi * f * i / fs); im += x[(size_t) i] * std::sin (twoPi * f * i / fs); }
    return gainToDb (2.0 * std::sqrt (re * re + im * im) / (to - from), -240.0);
}

std::vector<float> mid (const Stereo& s) { std::vector<float> m (s.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.l[i] + s.r[i]); return m; }
std::vector<float> side (const Stereo& s) { std::vector<float> m (s.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.l[i] - s.r[i]); return m; }

double maxDiff (const std::vector<float>& a, const std::vector<float>& b, int from = 0)
{
    double d = 0; for (size_t i = (size_t) from; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); return d;
}
} // namespace

TEST_CASE ("Neutral settings: bit-exact pass-through; forced processing reconstructs to float precision", "[neutral]")
{
    const auto in = noise (48000, 0.5, 11);
    const auto out = run (Params {}, in);
    CHECK (out.l == in.l);
    CHECK (out.r == in.r);
    const auto forced = run (Params {}, in, 48000.0, 512, true);
    const double e = std::max (maxDiff (forced.l, in.l), maxDiff (forced.r, in.r));
    std::printf ("[neutral] forced encode/decode max error %.3g (%.1f dBFS)\n", e, gainToDb (e, -400.0));
    CHECK (e <= 1.0e-7);
}

TEST_CASE ("Mid and side gains act only on their component", "[gains]")
{
    const double fs = 48000.0; const int n = 48000;
    const auto in = midSide (1000.0, 0.25, 3000.0, 0.25, fs, n);
    Params p; p.midDb = -12.0; p.sideDb = 6.0;
    const auto out = run (p, in, fs);
    const double dm = toneDb (mid (out), 1000.0, fs, 4800, n) - toneDb (mid (in), 1000.0, fs, 4800, n);
    const double ds = toneDb (side (out), 3000.0, fs, 4800, n) - toneDb (side (in), 3000.0, fs, 4800, n);
    const double leakS = toneDb (side (out), 1000.0, fs, 4800, n), leakM = toneDb (mid (out), 3000.0, fs, 4800, n);
    std::printf ("[gains] mid %.4f dB (target -12), side %.4f dB (target +6), leakage mid->side %.1f, side->mid %.1f dBFS\n", dm, ds, leakS, leakM);
    CHECK (std::abs (dm + 12.0) < 0.01);
    CHECK (std::abs (ds - 6.0) < 0.01);
    CHECK (leakS < -120.0);
    CHECK (leakM < -120.0);
}

TEST_CASE ("Width: 0 gives L == R (mono), 2 doubles the side", "[width]")
{
    const double fs = 48000.0; const int n = 48000;
    const auto in = noise (n, 0.4, 3, 0.3);
    Params p; p.width = 0.0;
    const auto mono = run (p, in, fs);
    CHECK (maxDiff (mono.l, mono.r, 2400) == 0.0);
    CHECK (maxDiff (mono.l, mid (in), 2400) < 1.0e-7);
    p.width = 2.0;
    const auto wide = run (p, in, fs);
    const double d = rmsDb (side (wide), 2400, n) - rmsDb (side (in), 2400, n);
    const double dm = rmsDb (mid (wide), 2400, n) - rmsDb (mid (in), 2400, n);
    std::printf ("[width] width 2: side %+.4f dB (target +6.0206), mid %+.5f dB\n", d, dm);
    CHECK (std::abs (d - 6.0206) < 0.001);
    CHECK (std::abs (dm) < 0.001);
}

TEST_CASE ("Mono bass: side removed below the cutoff, image intact above, flat mono", "[monobass]")
{
    const double fs = 48000.0; const int n = 96000;
    Params p; p.monoBass = true; p.monoHz = 120.0;
    // side tone at 40 Hz (1.58 octaves below) and 2 kHz; mid tone at 40 Hz
    const auto in = midSide (40.0, 0.25, 40.0, 0.25, fs, n);
    const auto out = run (p, in, fs);
    const double sideCut = toneDb (side (out), 40.0, fs, 48000, n) - toneDb (side (in), 40.0, fs, 48000, n);
    const double midKeep = toneDb (mid (out), 40.0, fs, 48000, n) - toneDb (mid (in), 40.0, fs, 48000, n);
    const auto hi = midSide (2000.0, 0.25, 2000.0, 0.25, fs, n);
    const auto outHi = run (p, hi, fs);
    const double sideHi = toneDb (side (outHi), 2000.0, fs, 48000, n) - toneDb (side (hi), 2000.0, fs, 48000, n);
    const double midHi = toneDb (mid (outHi), 2000.0, fs, 48000, n) - toneDb (mid (hi), 2000.0, fs, 48000, n);
    // Above the cutoff M and S share the same allpass phase: L stays silent when the input was L-silent... check R/L ratio.
    const auto lr = midSide (2000.0, 0.25, 2000.0, 0.25, fs, n);   // L = 0.5 sin, R = 0
    const auto outLr = run (p, lr, fs);
    const double rLeak = rmsDb (outLr.r, 48000, n) - rmsDb (outLr.l, 48000, n);
    std::printf ("[monobass] 120 Hz: side @40 Hz %.2f dB, mid @40 Hz %+.4f dB, side @2k %+.4f dB, mid @2k %+.4f dB, hard-left 2k leak to R %.1f dB\n",
                 sideCut, midKeep, sideHi, midHi, rLeak);
    CHECK (sideCut < -35.0);                 // LR4 theory at f/fc = 1/3: -38.2 dB
    CHECK (std::abs (midKeep) < 0.01);       // mid only goes through an allpass
    CHECK (std::abs (sideHi) < 0.05);
    CHECK (std::abs (midHi) < 0.01);
    CHECK (rLeak < -40.0);
}

TEST_CASE ("Correlation meter: mono +1, polarity-inverted -1, independent noise ~0", "[meter]")
{
    const double fs = 48000.0; const int n = 48000;
    auto measure = [&] (Stereo s) { Engine e; e.prepare (fs, 512, 2); e.snapParams (Params {}); run (e, std::move (s)); return std::pair { e.meters().correlationOut.load(), e.meters().monoSumDb.load() }; };
    auto m = noise (n, 0.3, 5, 1.0);
    const auto [cMono, sMono] = measure (m);
    auto inv = m; for (auto& v : inv.r) v = -v;
    const auto [cInv, sInv] = measure (inv);
    const auto [cInd, sInd] = measure (noise (n, 0.3, 9, 0.0));
    std::printf ("[meter] correlation mono %.4f (mono sum %+.2f dB), inverted %.4f (%.1f dB), independent %.4f (%+.2f dB)\n", cMono, sMono, cInv, sInv, cInd, sInd);
    CHECK (cMono > 0.9999f);
    CHECK (cInv < -0.9999f);
    CHECK (std::abs (cInd) < 0.05f);
    CHECK (std::abs (sMono) < 0.01f);
    CHECK (sInv <= -59.0f);
    CHECK (std::abs (sInd + 3.01f) < 0.3f);
}

TEST_CASE ("Listen, M/S input-output, swap, polarity and balance", "[routing]")
{
    const double fs = 48000.0; const int n = 9600;
    const auto in = noise (n, 0.3, 21, 0.4);
    const auto M = mid (in), S = side (in);
    const int from = 2400;   // after the 20 ms ramps (only relevant when parameters change; here they are snapped)
    Params p; p.listen = Listen::Mid;
    auto o = run (p, in, fs);
    CHECK (maxDiff (o.l, M, from) < 1.0e-7); CHECK (maxDiff (o.r, M, from) < 1.0e-7);
    p.listen = Listen::Side; o = run (p, in, fs);
    CHECK (maxDiff (o.l, S, from) < 1.0e-7); CHECK (maxDiff (o.r, S, from) < 1.0e-7);
    p = {}; p.outputMs = true; o = run (p, in, fs);
    CHECK (maxDiff (o.l, M, from) < 1.0e-7); CHECK (maxDiff (o.r, S, from) < 1.0e-7);
    // M/S in -> L/R out decodes what M/S out encoded
    Params q; q.inputMs = true; auto back = run (q, o, fs);
    CHECK (maxDiff (back.l, in.l, from) < 2.0e-7); CHECK (maxDiff (back.r, in.r, from) < 2.0e-7);
    p = {}; p.swap = true; o = run (p, in, fs);
    CHECK (maxDiff (o.l, in.r, from) < 1.0e-7); CHECK (maxDiff (o.r, in.l, from) < 1.0e-7);
    p = {}; p.invertL = true; o = run (p, in, fs);
    std::vector<float> negL (in.l); for (auto& v : negL) v = -v;
    CHECK (maxDiff (o.l, negL, from) < 1.0e-7); CHECK (maxDiff (o.r, in.r, from) < 1.0e-7);
    p = {}; p.balance = 1.0; o = run (p, in, fs);
    CHECK (rmsDb (o.l, from, n) < -200.0); CHECK (maxDiff (o.r, in.r, from) < 1.0e-7);
    p.balance = -0.5; o = run (p, in, fs);
    CHECK (maxDiff (o.l, in.l, from) < 1.0e-7);
    CHECK (std::abs (rmsDb (o.r, from, n) - rmsDb (in.r, from, n) - gainToDb (0.5)) < 1.0e-4);
}

TEST_CASE ("Output does not depend on the host block size", "[blocks]")
{
    const auto in = noise (24000, 0.4, 33, 0.3);
    Params p; p.midDb = -1.5; p.sideDb = 2.0; p.width = 1.3; p.monoBass = true; p.monoHz = 150.0; p.balance = 0.2;
    const auto ref = run (p, in, 48000.0, 512);
    for (int b : { 1, 37, 4096 })
    {
        const auto o = run (p, in, 48000.0, b);
        CHECK (maxDiff (o.l, ref.l) == 0.0);
        CHECK (maxDiff (o.r, ref.r) == 0.0);
    }
}

TEST_CASE ("Parameter jumps are ramped (no steps)", "[automation]")
{
    // A 50 Hz side tone; width 1 -> 0, polarity, listen and mono bass switched at once mid-signal.
    const double fs = 48000.0; const int n = 48000;
    auto in = midSide (50.0, 0.3, 50.0, 0.3, fs, n);
    Engine e; e.prepare (fs, 512, 2); e.snapParams (Params {});
    Stereo out = in;
    double maxStep = 0.0, steadyStep = 0.0;
    for (int pos = 0; pos < n; pos += 480)
    {
        if (pos == 24000) { Params p; p.width = 0.0; p.invertR = true; p.monoBass = true; p.monoHz = 300.0; p.listen = Listen::Mid; e.setParams (p); }
        float* ptr[2] = { out.l.data() + pos, out.r.data() + pos };
        e.process (ptr, 480);
    }
    for (int i = 1; i < n; ++i)
    {
        const double d = std::max (std::abs (out.l[(size_t) i] - out.l[(size_t) i - 1]), std::abs (out.r[(size_t) i] - out.r[(size_t) i - 1]));
        if (i < 24000) steadyStep = std::max (steadyStep, d); else maxStep = std::max (maxStep, d);
    }
    std::printf ("[automation] max sample step: steady %.5f, during/after switch %.5f\n", steadyStep, maxStep);
    CHECK (maxStep < 2.0 * steadyStep);
}

TEST_CASE ("Non-finite input does not poison the state; mono layout", "[robust]")
{
    auto in = noise (4800, 0.3, 2);
    in.l[100] = std::numeric_limits<float>::quiet_NaN(); in.r[200] = std::numeric_limits<float>::infinity();
    Params p; p.monoBass = true; p.sideDb = 3.0;
    const auto o = run (p, in);
    bool ok = true; for (size_t i = 0; i < o.l.size(); ++i) ok = ok && std::isfinite (o.l[i]) && std::isfinite (o.r[i]);
    CHECK (ok);
    Engine e; e.prepare (48000.0, 512, 1); Params q; q.midDb = -6.0; e.snapParams (q);
    std::vector<float> x (480, 0.5f); float* ptr[1] = { x.data() };
    e.process (ptr, 480);
    CHECK (std::abs (x[479] - 0.5f * (float) dbToGain (-6.0)) < 1.0e-6f);
}
