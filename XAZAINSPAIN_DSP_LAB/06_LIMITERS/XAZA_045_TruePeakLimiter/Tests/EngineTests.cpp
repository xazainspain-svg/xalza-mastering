// XAZA TRUE PEAK LIMITER - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TruePeakLimiterEngine.h"
#include <cstdio>
#include <limits>
#include <random>

using namespace xaza::tpl;

namespace
{
struct Stereo { std::vector<float> l, r; };

/** Test-signal set (amplitude before drive = 0.5 peak-ish):
    0 sine 997 Hz, 1 fs/4 at 45 deg (worst-case inter-sample peak, L/R opposite polarity), 2 sine 19 kHz,
    3 pink noise with +12 dB bursts, 4 square 100 Hz, 5 impulse train, 6 bass + decaying 3 kHz transients + noise. */
Stereo signal (int kind, double fs, int n)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    std::mt19937 rng ((unsigned) kind + 7);
    std::normal_distribution<double> g;
    double p0[3] {}, p1[3] {};
    auto pink = [] (double* q, double w) { q[0] = 0.99765 * q[0] + w * 0.0990460; q[1] = 0.96300 * q[1] + w * 0.2965164; q[2] = 0.57000 * q[2] + w * 1.0526913; return (q[0] + q[1] + q[2] + w * 0.1848) * 0.25; };
    for (int i = 0; i < n; ++i)
    {
        double a = 0, b = 0;
        const double t = i / fs;
        switch (kind)
        {
            case 0: a = b = std::sin (twoPi * 997.0 * t); break;
            case 1: a = std::sin (twoPi * 0.25 * i + pi / 4); b = -a; break;
            case 2: a = b = std::sin (twoPi * 19000.0 * t); break;
            case 3: { const double burst = ((i / 3000) % 4 == 0) ? 4.0 : 1.0; const double pa = pink (p0, g (rng)); a = burst * pa; b = burst * (0.7 * pa + 0.3 * pink (p1, g (rng))); break; }
            case 4: a = b = (std::fmod (t * 100.0, 1.0) < 0.5 ? 0.9 : -0.9); break;
            case 5: a = b = (i % 4800 == 0) ? 1.0 : 0.0; break;
            default:
            {
                const double ph = std::fmod (t, 0.5);
                a = 0.6 * std::sin (twoPi * 55.0 * t) + (ph < 0.03 ? 0.8 * std::sin (twoPi * 3000.0 * t) * std::exp (-ph * 80.0) : 0.0) + 0.2 * g (rng);
                b = 0.9 * a + 0.05 * g (rng);
            }
        }
        s.l[(size_t) i] = (float) (0.5 * a);
        s.r[(size_t) i] = (float) (0.5 * b);
    }
    return s;
}

Stereo run (const Params& p, Stereo in, double fs, int block = 512, int maxBlock = 512)
{
    Engine e;
    e.prepare (fs, maxBlock, 2);
    e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int n = std::min (block, (int) in.l.size() - pos);
        float* ch[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ch, n);
    }
    return in;
}

int latencyOf (double fs) { Engine e; e.prepare (fs, 512, 2); return e.latency(); }

/** Reference true peak: 16x, 128 taps per phase (independent of the 8x / 96-tap guard detector). */
double refTruePeakDb (const std::vector<float>& x, double fs, int skip)
{
    TruePeakDetector t; t.prepare (fs, 1, 16, 128);
    for (int i = 0; i < (int) x.size(); ++i) { if (i == skip) t.resetMax(); t.process (0, x[(size_t) i]); }
    return t.getMaxTruePeakDb();
}

/** THD+N-free harmonic distortion: power of harmonics 2..10 relative to the fundamental (bin-centred). */
double thdDb (const std::vector<float>& y, int start, int n, int k0)
{
    Fft fft (n);
    std::vector<std::complex<double>> X ((size_t) n);
    const auto w = window::blackmanHarris (n);
    for (int i = 0; i < n; ++i) X[(size_t) i] = y[(size_t) (start + i)] * w[(size_t) i];
    fft.forward (X.data());
    auto band = [&] (int k) { double s = 0; for (int d = -3; d <= 3; ++d) if (k + d > 0 && k + d < n / 2) s += std::norm (X[(size_t) (k + d)]); return s; };
    double h = 0;
    for (int m = 2; m <= 10 && m * k0 < n / 2 - 4; ++m) h += band (m * k0);
    return powerToDb (h / band (k0));
}
} // namespace

TEST_CASE ("latency is constant over every parameter and exact (1x path is a bit-exact delay below the ceiling)")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const int lat = latencyOf (fs);
        for (int os = 0; os < 3; ++os)
            for (double la : { 0.5, 2.0, 5.0 })
            {
                Params p; p.oversamplingIndex = os; p.lookaheadMs = la; p.ceilingDb = 0.0;
                Stereo in = signal (6, fs, (int) fs / 2);
                for (auto* v : { &in.l, &in.r }) for (auto& x : *v) x *= 0.25f;   // far below the ceiling
                const Stereo out = run (p, in, fs);
                // impulse alignment: cross-correlation peak at exactly `lat`
                int best = -1; double bestV = -1;
                for (int d = lat - 8; d <= lat + 8; ++d)
                {
                    double s = 0;
                    for (int i = 0; i + d < (int) in.l.size(); ++i) s += (double) in.l[(size_t) i] * out.l[(size_t) (i + d)];
                    if (s > bestV) { bestV = s; best = d; }
                }
                CHECK (best == lat);
                if (os == 0)
                    for (int i = 0; i + lat < (int) in.l.size(); ++i)
                    {
                        REQUIRE (out.l[(size_t) (i + lat)] == in.l[(size_t) i]);
                        REQUIRE (out.r[(size_t) (i + lat)] == in.r[(size_t) i]);
                    }
            }
    }
}

TEST_CASE ("output true peak never exceeds the ceiling (16x reference, test-signal set, all factors and rates)")
{
    double worstAll = -100.0;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int os = 0; os < 3; ++os)
            for (int kind = 0; kind < 7; ++kind)
                for (double drive : { 6.0, 18.0 })
                    for (double ceiling : { -1.0, -0.1 })
                    {
                        Params p; p.inputDb = drive; p.oversamplingIndex = os; p.ceilingDb = ceiling; p.releaseMs = 40.0;
                        const Stereo out = run (p, signal (kind, fs, (int) (fs * 2)), fs, 333);
                        const double tp = std::max (refTruePeakDb (out.l, fs, (int) fs / 2), refTruePeakDb (out.r, fs, (int) fs / 2));
                        worstAll = std::max (worstAll, tp - ceiling);
                        INFO ("fs " << fs << " os " << os << " kind " << kind << " drive " << drive << " ceiling " << ceiling << " -> " << tp);
                        CHECK (tp <= ceiling);
                    }
    std::printf ("[ceiling] worst true peak relative to the ceiling: %+.4f dB\n", worstAll);
}

TEST_CASE ("block independence: output identical for any host block size")
{
    const double fs = 48000.0;
    Params p; p.inputDb = 12.0; p.releaseMs = 60.0;
    const Stereo in = signal (6, fs, 48000);
    const Stereo a = run (p, in, fs, 512, 512), b = run (p, in, fs, 1, 512), c = run (p, in, fs, 37, 64), d = run (p, in, fs, 4096, 512);
    for (size_t i = 0; i < in.l.size(); ++i)
    {
        REQUIRE (a.l[i] == b.l[i]); REQUIRE (a.l[i] == c.l[i]); REQUIRE (a.l[i] == d.l[i]);
        REQUIRE (a.r[i] == b.r[i]); REQUIRE (a.r[i] == c.r[i]); REQUIRE (a.r[i] == d.r[i]);
    }
}

TEST_CASE ("THD at low gain reduction (~1 dB GR, 200 ms release, 1 kHz and 100 Hz)")
{
    const double fs = 48000.0;
    const int n = 1 << 15;
    for (int k0 : { 683, 68 })   // 1000.5 Hz and 99.6 Hz, bin-centred
    for (int os = 0; os < 3; ++os)
    {
        Params p; p.ceilingDb = -1.0; p.inputDb = 0.0; p.releaseMs = 200.0; p.adaptive = 0.5; p.oversamplingIndex = os;
        Stereo in { std::vector<float> ((size_t) (3 * n)), std::vector<float> ((size_t) (3 * n)) };
        const double amp = dbToGain (-1.0 + 1.0);   // 0 dBFS sine into a -1 dBTP ceiling -> ~1 dB GR
        for (int i = 0; i < 3 * n; ++i) in.l[(size_t) i] = in.r[(size_t) i] = (float) (amp * std::sin (twoPi * k0 * i / n));
        const Stereo out = run (p, in, fs);
        const double thd = thdDb (out.l, 2 * n - n / 2, n, k0);
        std::printf ("[thd] %.0f Hz os %dx: %.1f dB\n", k0 * fs / n, Engine::factors[os], thd);
        CHECK (thd < (k0 > 100 ? -100.0 : -65.0));
    }
}

TEST_CASE ("stereo link: 100 % applies the same gain to both channels, 0 % leaves a quiet channel untouched")
{
    const double fs = 48000.0;
    const int n = 24000;
    Stereo in { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
    {
        in.l[(size_t) i] = (float) (0.9 * std::sin (twoPi * 200.0 * i / fs));
        in.r[(size_t) i] = (float) (0.1 * std::sin (twoPi * 300.0 * i / fs));
    }
    const int lat = latencyOf (fs);
    Params p; p.ceilingDb = -6.0; p.oversamplingIndex = 0;
    p.link = 0.0;
    const Stereo unl = run (p, in, fs);
    for (int i = lat; i < n; ++i) REQUIRE (unl.r[(size_t) i] == in.r[(size_t) (i - lat)]);
    p.link = 1.0;
    const Stereo lnk = run (p, in, fs);
    // the gain applied to R equals the gain applied to L (ratio out/in identical where both are non-negligible)
    double maxDiffDb = 0.0;
    for (int i = n / 2; i < n; ++i)
    {
        const double il = in.l[(size_t) (i - lat)], ir = in.r[(size_t) (i - lat)];
        if (std::abs (il) < 0.2 || std::abs (ir) < 0.03) continue;
        maxDiffDb = std::max (maxDiffDb, std::abs (gainToDb (lnk.l[(size_t) i] / il) - gainToDb (lnk.r[(size_t) i] / ir)));
    }
    std::printf ("[link] max L/R gain difference at 100 %% link: %.4f dB\n", maxDiffDb);
    CHECK (maxDiffDb < 0.05);
}

TEST_CASE ("adaptive release: less distortion on sustained bass, same fast recovery after an isolated peak")
{
    const double fs = 48000.0;
    const int n = 1 << 16, k0 = 75;   // 75 * 48000 / 65536 = 54.9 Hz, bin-centred
    auto bassThd = [&] (double adaptive)
    {
        Params p; p.inputDb = 6.0; p.ceilingDb = -1.0; p.releaseMs = 30.0; p.adaptive = adaptive; p.oversamplingIndex = 0;
        Stereo in { std::vector<float> ((size_t) (3 * n)), std::vector<float> ((size_t) (3 * n)) };
        for (int i = 0; i < 3 * n; ++i) in.l[(size_t) i] = in.r[(size_t) i] = (float) (0.9 * std::sin (twoPi * k0 * i / n));
        const Stereo out = run (p, in, fs);
        return thdDb (out.l, 2 * n - n / 2, n, k0);
    };
    // isolated peak: quiet 1 kHz bed at -20 dBFS, one 5 ms burst at +12 dB over the ceiling; time for the gain
    // to come back within 0.5 dB of 0 dB after the burst
    auto recoveryMs = [&] (double adaptive)
    {
        Engine e; e.prepare (fs, 16, 2);
        Params p; p.inputDb = 0.0; p.ceilingDb = -1.0; p.releaseMs = 30.0; p.adaptive = adaptive; p.oversamplingIndex = 0;
        e.snapParams (p);
        const int len = (int) fs * 3, burst = (int) fs * 2;
        std::vector<float> l ((size_t) len), r ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            const double a = (i >= burst && i < burst + 240) ? 3.5 : 0.1;
            l[(size_t) i] = r[(size_t) i] = (float) (a * std::sin (twoPi * 1000.0 * i / fs));
        }
        int last = burst;
        for (int pos = 0; pos < len; pos += 16)
        {
            float* ch[2] = { l.data() + pos, r.data() + pos };
            e.process (ch, 16);
            if (e.meters.gainReductionDb.load() < -0.5f) last = pos + 16;
        }
        return 1000.0 * (last - burst) / fs;
    };
    const double t0 = bassThd (0.0), t1 = bassThd (1.0), r0 = recoveryMs (0.0), r1 = recoveryMs (1.0);
    std::printf ("[adaptive] 55 Hz THD at ~6 dB GR, release 30 ms: adaptive 0 %% %.1f dB, 100 %% %.1f dB\n", t0, t1);
    std::printf ("[adaptive] recovery after an isolated 5 ms peak: adaptive 0 %% %.1f ms, 100 %% %.1f ms\n", r0, r1);
    CHECK (t1 < t0 - 6.0);
    CHECK (r1 < r0 * 1.5 + 5.0);
}

TEST_CASE ("parameter changes do not click and do not break the ceiling")
{
    const double fs = 48000.0;
    Engine e; e.prepare (fs, 128, 2);
    Params p; p.inputDb = 10.0; p.ceilingDb = -1.0; p.oversamplingIndex = 1;
    e.snapParams (p);
    const int n = (int) (fs * 4);
    Stereo x { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) x.l[(size_t) i] = x.r[(size_t) i] = (float) (0.5 * std::sin (twoPi * 150.0 * i / fs));
    for (int pos = 0, b = 0; pos < n; pos += 128, ++b)
    {
        if (b % 75 == 0)
        {
            p.lookaheadMs = (b / 75) % 2 ? 0.7 : 4.0;
            p.releaseMs = (b / 75) % 2 ? 10.0 : 300.0;
            p.ceilingDb = (b / 75) % 2 ? -3.0 : -1.0;
            p.inputDb = (b / 75) % 2 ? 14.0 : 8.0;
        }
        e.setParams (p);
        float* ch[2] = { x.l.data() + pos, x.r.data() + pos };
        e.process (ch, 128);
    }
    // a click = a sample-to-sample step far above what a 150 Hz sine at the ceiling can produce
    const double maxStepSine = twoPi * 150.0 / fs * dbToGain (-1.0);
    double maxStep = 0.0;
    for (int i = (int) fs; i < n; ++i) maxStep = std::max (maxStep, (double) std::abs (x.l[(size_t) i] - x.l[(size_t) i - 1]));
    std::printf ("[automation] max step %.4f (pure sine at the ceiling %.4f)\n", maxStep, maxStepSine);
    CHECK (maxStep < 1.25 * maxStepSine);
    CHECK (refTruePeakDb (x.l, fs, (int) fs) <= -1.0);
}

TEST_CASE ("delta is zero below the ceiling; gain match trims by -input; NaN input is sanitised")
{
    const double fs = 48000.0;
    Stereo in = signal (0, fs, 24000);
    for (auto* v : { &in.l, &in.r }) for (auto& x : *v) x *= 0.2f;
    Params p; p.delta = true; p.oversamplingIndex = 0;
    const Stereo d = run (p, in, fs);
    for (size_t i = 0; i < d.l.size(); ++i) REQUIRE (d.l[i] == 0.0f);

    p = {}; p.inputDb = 6.0; p.gainMatch = true; p.oversamplingIndex = 0; p.ceilingDb = 0.0;
    const Stereo m = run (p, in, fs);
    const int lat = latencyOf (fs);
    for (int i = lat; i < (int) in.l.size(); ++i) REQUIRE (std::abs (m.l[(size_t) i] - in.l[(size_t) (i - lat)]) < 1.0e-6f);

    Stereo bad = in;
    bad.l[100] = std::numeric_limits<float>::quiet_NaN();
    bad.r[200] = std::numeric_limits<float>::infinity();
    const Stereo o = run ({}, bad, fs);
    for (size_t i = 0; i < o.l.size(); ++i) { REQUIRE (std::isfinite (o.l[i])); REQUIRE (std::isfinite (o.r[i])); }
}
