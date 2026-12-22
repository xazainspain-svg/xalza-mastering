// XAZA MULTIBAND COMP - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultibandCompEngine.h"
#include <cstdio>
#include <limits>

using namespace xaza::mbcomp;

namespace
{
struct Stereo { std::vector<float> l, r; };

Stereo sine (double f, double fs, int n, double ampDb)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    const double a = dbToGain (ampDb);
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (a * std::sin (twoPi * f * i / fs));
    return s;
}

Stereo add (Stereo a, const Stereo& b) { for (size_t i = 0; i < a.l.size(); ++i) { a.l[i] += b.l[i]; a.r[i] += b.r[i]; } return a; }

/** Portable noise (same sequence on every compiler): 64-bit LCG + sum of 4 uniforms. */
Stereo noise (int n, double amp, unsigned long long seed)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = (float) (amp * (u() + u() + u() + u())); s.r[(size_t) i] = (float) (amp * (u() + u() + u() + u())); }
    return s;
}

Stereo run (const Params& p, Stereo in, double fs = 48000.0, int block = 512)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int len = std::min (block, (int) in.l.size() - pos);
        float* ptr[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ptr, len);
    }
    return in;
}

double toneDb (const std::vector<float>& x, double f, double fs, int from, int to)
{
    double re = 0, im = 0;
    for (int i = from; i < to; ++i) { re += x[(size_t) i] * std::cos (twoPi * f * i / fs); im += x[(size_t) i] * std::sin (twoPi * f * i / fs); }
    return gainToDb (2.0 * std::sqrt (re * re + im * im) / (to - from), -240.0);
}

double maxDiff (const std::vector<float>& a, const std::vector<float>& b, int from = 0)
{
    double d = 0; for (size_t i = (size_t) from; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); return d;
}

Params neutral()
{
    Params p;
    for (auto& b : p.bands) { b.thresholdDb = 0.0; b.ratio = 1.0; }
    return p;
}
} // namespace

TEST_CASE ("Without compression the output is the splitter sum (allpass): flat magnitude", "[neutral]")
{
    const double fs = 48000.0;
    for (int nb : { 2, 3, 4 })
    {
        Params p = neutral(); p.numBands = nb;
        const auto in = noise (24000, 0.3, 7);
        const auto out = run (p, in, fs);
        // reference: the same splitter summed directly
        MultibandSplitter ref; std::vector<double> xo; for (int i = 0; i < nb - 1; ++i) xo.push_back (p.crossoverHz[(size_t) i]);
        ref.prepare (fs, xo);
        std::vector<float> r (in.l.size());
        for (size_t i = 0; i < r.size(); ++i) { double b[6]; ref.process (in.l[i], b); double s = 0; for (int k = 0; k < nb; ++k) s += b[k]; r[i] = (float) s; }
        const double e = maxDiff (out.l, r);
        double worst = 0.0;
        for (double f : { 40.0, 150.0, 700.0, 2000.0, 5000.0, 8000.0, 15000.0 })
        {
            const auto t = run (p, sine (f, fs, 48000, -12.0), fs);
            worst = std::max (worst, std::abs (toneDb (t.l, f, fs, 24000, 48000) + 12.0));
        }
        std::printf ("[neutral] %d bands: |out - splitter sum| max %.2e; magnitude deviation max %.4f dB (40 Hz..15 kHz)\n", nb, e, worst);
        CHECK (e < 1.0e-6);
        CHECK (worst < 0.01);
    }
}

TEST_CASE ("Static curve per band (1 kHz tone in band 2, peak detector, hard knee)", "[curve]")
{
    // crossovers 100 Hz / 10 kHz so the tone is fully inside band 2 (an LR4 band edge would leak part of it to a neighbour)
    const double fs = 48000.0;
    Params p = neutral(); p.kneeDb = 0.0; p.crossoverHz = { 100.0, 10000.0, 15000.0 };
    auto& b = p.bands[1]; b.thresholdDb = -24.0; b.ratio = 4.0; b.attackMs = 1.0; b.releaseMs = 500.0;
    double worst = 0.0;
    for (double lev : { -40.0, -30.0, -24.0, -18.0, -12.0, -6.0 })
    {
        const auto out = run (p, sine (1000.0, fs, 48000, lev), fs);
        const double got = toneDb (out.l, 1000.0, fs, 24000, 48000);
        const double want = lev + bandGainDb (lev, b, 0.0);
        worst = std::max (worst, std::abs (got - want));
        std::printf ("[curve] in %.0f dB -> out %.3f dB (static %.3f)\n", lev, got, want);
    }
    CHECK (worst < 0.3);
}

TEST_CASE ("Bands are independent: compressing band 3 does not touch a band-1 tone", "[isolation]")
{
    const double fs = 48000.0; const int n = 48000;
    Params p = neutral();
    p.bands[2].thresholdDb = -60.0; p.bands[2].ratio = 20.0;
    const auto in = add (sine (60.0, fs, n, -12.0), sine (10000.0, fs, n, -12.0));
    const auto out = run (p, in, fs);
    const double low = toneDb (out.l, 60.0, fs, 24000, n) + 12.0, high = toneDb (out.l, 10000.0, fs, 24000, n) + 12.0;
    std::printf ("[isolation] band 3 at -60 dB / 20:1: 60 Hz tone %+.4f dB, 10 kHz tone %+.2f dB\n", low, high);
    CHECK (std::abs (low) < 0.05);
    CHECK (high < -30.0);
}

TEST_CASE ("Solo passes only the soloed band", "[solo]")
{
    const double fs = 48000.0; const int n = 48000;
    Params p = neutral(); p.bands[1].solo = true;
    const auto out = run (p, add (sine (40.0, fs, n, -12.0), sine (700.0, fs, n, -12.0)), fs);
    const double low = toneDb (out.l, 40.0, fs, 24000, n) + 12.0, mid = toneDb (out.l, 700.0, fs, 24000, n) + 12.0;
    // theory: LR4 band-pass = |HP(150 Hz)| x |LP(2 kHz)|, each |H| = r^4/(1+r^4) or 1/(1+r^4)
    const double r1 = std::pow (700.0 / 150.0, 4.0), r2 = std::pow (700.0 / 2000.0, 4.0);
    const double theory = gainToDb (r1 / (1.0 + r1)) + gainToDb (1.0 / (1.0 + r2));
    std::printf ("[solo] band 2 solo: 40 Hz %.1f dB, 700 Hz %+.3f dB (LR4 band-pass theory %+.3f)\n", low, mid, theory);
    CHECK (low < -35.0);
    CHECK (std::abs (mid - theory) < 0.02);
}

TEST_CASE ("Mix 0 = dry splitter sum; ratio 1 gives zero delta; delta = compressed - dry", "[mix]")
{
    const auto in = noise (24000, 0.4, 13);
    Params p; p.mix = 0.0;
    const auto dryOut = run (p, in);
    const auto ref = run (neutral(), in);
    CHECK (maxDiff (dryOut.l, ref.l, 1200) < 1.0e-6);
    Params d = neutral(); d.delta = true;
    const auto z = run (d, in);
    double m = 0; for (auto v : z.l) m = std::max (m, (double) std::abs (v));
    CHECK (m < 1.0e-9);
    Params c; c.delta = true; for (auto& b : c.bands) b.makeupDb = 6.0;
    const auto del = run (c, in);
    Params c2; for (auto& b : c2.bands) b.makeupDb = 0.0;
    const auto comp = run (c2, in);
    std::vector<float> diff (comp.l.size()); for (size_t i = 0; i < diff.size(); ++i) diff[i] = comp.l[i] - ref.l[i];
    const double e = maxDiff (del.l, diff);
    std::printf ("[mix] delta vs (compressed - dry), makeup ignored: max error %.2e\n", e);
    CHECK (e < 1.0e-6);
}

TEST_CASE ("Mid/Side mode: a quiet side is not pulled down by a loud mid", "[ms]")
{
    const double fs = 48000.0; const int n = 48000;
    Stereo in { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
    {
        const double m = dbToGain (-6.0) * std::sin (twoPi * 1000.0 * i / fs), s = dbToGain (-40.0) * std::sin (twoPi * 1300.0 * i / fs);
        in.l[(size_t) i] = (float) (m + s); in.r[(size_t) i] = (float) (m - s);
    }
    Params p = neutral(); p.bands[1].thresholdDb = -30.0; p.bands[1].ratio = 8.0;
    auto sideDb = [&] (const Stereo& o) { std::vector<float> s ((size_t) n); for (int i = 0; i < n; ++i) s[(size_t) i] = 0.5f * (o.l[(size_t) i] - o.r[(size_t) i]); return toneDb (s, 1300.0, fs, 24000, n) + 40.0; };
    const double stereo = sideDb (run (p, in, fs));
    p.stereo = StereoMode::MidSide;
    const double ms = sideDb (run (p, in, fs));
    std::printf ("[ms] side tone change: stereo-linked %.2f dB, M/S %.3f dB\n", stereo, ms);
    CHECK (stereo < -10.0);
    CHECK (std::abs (ms) < 0.05);
}

TEST_CASE ("Output does not depend on the host block size", "[blocks]")
{
    const auto in = noise (24000, 0.5, 21);
    Params p; p.numBands = 4; p.detectorRms = 0.5; p.link = 0.5;
    const auto ref = run (p, in, 48000.0, 512);
    for (int blk : { 1, 37, 4096 })
    {
        const auto o = run (p, in, 48000.0, blk);
        CHECK (maxDiff (o.l, ref.l) == 0.0);
        CHECK (maxDiff (o.r, ref.r) == 0.0);
    }
}

TEST_CASE ("Automation: crossover, threshold, makeup, solo and band count changes stay bounded", "[automation]")
{
    const double fs = 48000.0; const int n = 96000;
    auto in = noise (n, 0.3, 5);
    Engine e; e.prepare (fs, 512, 2); Params p; e.snapParams (p);
    double steady = 0.0, during = 0.0;
    for (int pos = 0; pos < n; pos += 480)
    {
        if (pos == 48000) { p.crossoverHz = { 400.0, 3000.0, 9000.0 }; p.bands[0].thresholdDb = -50.0; p.bands[2].makeupDb = 12.0; p.bands[1].solo = true; e.setParams (p); }
        float* ptr[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ptr, 480);
        float m = 0; for (int i = 0; i < 480; ++i) m = std::max (m, std::abs (in.l[(size_t) (pos + i)]));
        (pos < 48000 ? steady : during) = std::max (pos < 48000 ? steady : during, (double) m);
    }
    bool finite = true; for (auto v : in.l) finite = finite && std::isfinite (v);
    std::printf ("[automation] peak before %.3f, after change %.3f\n", steady, during);
    CHECK (finite);
    CHECK (during < 4.0 * steady);
}

TEST_CASE ("Non-finite input is cleaned; mono layout works", "[robust]")
{
    auto in = noise (4800, 0.3, 2);
    in.l[100] = std::numeric_limits<float>::quiet_NaN(); in.r[300] = -std::numeric_limits<float>::infinity();
    const auto o = run (Params {}, in);
    bool ok = true; for (size_t i = 0; i < o.l.size(); ++i) ok = ok && std::isfinite (o.l[i]) && std::isfinite (o.r[i]);
    CHECK (ok);
    Engine e; e.prepare (48000.0, 512, 1); e.snapParams (neutral());
    std::vector<float> x (4800); for (int i = 0; i < 4800; ++i) x[(size_t) i] = (float) (0.25 * std::sin (twoPi * 1000.0 * i / 48000.0));
    float* ptr[1] = { x.data() }; e.process (ptr, 4800);
    CHECK (std::abs (toneDb (x, 1000.0, 48000.0, 2400, 4800) - gainToDb (0.25)) < 0.02);
}
