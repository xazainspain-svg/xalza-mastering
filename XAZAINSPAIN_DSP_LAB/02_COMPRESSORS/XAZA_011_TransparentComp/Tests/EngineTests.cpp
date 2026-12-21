// XAZA TRANSPARENT COMP - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TransparentCompEngine.h"
#include <cstdio>
#include <limits>

using namespace xaza::tcomp;

namespace
{
struct Stereo { std::vector<float> l, r; };

Stereo sine (double f, double fs, int n, double ampDb, double ampDbR = -1000.0, double fR = -1.0)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    const double a = dbToGain (ampDb), b = ampDbR > -999.0 ? dbToGain (ampDbR) : a, f2 = fR > 0 ? fR : f;
    for (int i = 0; i < n; ++i)
    {
        s.l[(size_t) i] = (float) (a * std::sin (twoPi * f * i / fs));
        s.r[(size_t) i] = (float) (b * std::sin (twoPi * f2 * i / fs));
    }
    return s;
}

/** Portable noise (same sequence on every compiler): 64-bit LCG + sum of 4 uniforms. */
Stereo noise (int n, double amp, unsigned long long seed)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i)
    {
        const double burst = ((i / 4000) % 5 == 0) ? 3.0 : 1.0;
        s.l[(size_t) i] = (float) (amp * burst * (u() + u() + u() + u()));
        s.r[(size_t) i] = (float) (amp * burst * (u() + u() + u() + u()));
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

double rmsDb (const std::vector<float>& x, int start, int len)
{
    double s = 0; for (int i = start; i < start + len; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return powerToDb (s / len);
}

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

TEST_CASE ("zero latency; bit-exact below the knee; mix 0 is bit-exact")
{
    const double fs = 48000.0;
    const Stereo in = noise (48000, 0.004, 1);   // about -40 dBFS peaks, far below -18 - 3
    Params p;
    const Stereo out = run (p, in, fs);
    for (size_t i = 0; i < in.l.size(); ++i) { REQUIRE (out.l[i] == in.l[i]); REQUIRE (out.r[i] == in.r[i]); }
    Stereo loud = noise (48000, 0.3, 2);
    p.thresholdDb = -30.0; p.ratio = 8.0; p.mix = 0.0;
    const Stereo m0 = run (p, loud, fs);
    for (size_t i = 0; i < loud.l.size(); ++i) REQUIRE (m0.l[i] == loud.l[i]);
}

TEST_CASE ("static curve: measured gain = theoretical soft-knee curve (peak and RMS detectors)")
{
    const double fs = 48000.0;
    double worst = 0.0;
    struct Setting { double ratio, knee, rms; };
    for (const auto& s : { Setting { 2.0, 6.0, 0.0 }, Setting { 4.0, 0.0, 0.0 }, Setting { 10.0, 12.0, 1.0 }, Setting { 1.5, 24.0, 1.0 } })
        for (double level = -40.0; level <= 0.0; level += 2.0)
        {
            Params p; p.thresholdDb = -20.0; p.ratio = s.ratio; p.kneeDb = s.knee; p.detectorRms = s.rms;
            p.attackMs = 1.0; p.releaseMs = 2000.0;
            const int n = 48000;
            const Stereo in = sine (1000.0, fs, n, level);
            const Stereo out = run (p, in, fs);
            const double measured = rmsDb (out.l, n - 9600, 9600) - rmsDb (in.l, n - 9600, 9600);
            const double expected = staticGainDb (level, p);
            worst = std::max (worst, std::abs (measured - expected));
            INFO ("ratio " << s.ratio << " knee " << s.knee << " rms " << s.rms << " level " << level << ": " << measured << " vs " << expected);
            CHECK (std::abs (measured - expected) < 0.1);
        }
    std::printf ("[curve] worst |measured - theoretical| = %.4f dB\n", worst);
}

TEST_CASE ("attack and release time constants are the set values (63 % in the dB domain)")
{
    const double fs = 48000.0;
    for (double att : { 1.0, 10.0, 50.0 })
        for (double rel : { 50.0, 300.0 })
        {
            // DC steps: -40 dBFS -> -6 dBFS (target -18 dB at thr -30, ratio 4, knee 0) -> -40 dBFS
            Params p; p.thresholdDb = -30.0; p.ratio = 4.0; p.kneeDb = 0.0; p.attackMs = att; p.releaseMs = rel;
            const int seg = (int) (fs * 2.0);
            Stereo in { std::vector<float> ((size_t) (3 * seg)), std::vector<float> ((size_t) (3 * seg)) };
            for (int i = 0; i < 3 * seg; ++i) in.l[(size_t) i] = in.r[(size_t) i] = (float) dbToGain (i >= seg && i < 2 * seg ? -6.0 : -40.0);
            const Stereo out = run (p, in, fs);
            auto gDb = [&] (int i) { return gainToDb (out.l[(size_t) i] / in.l[(size_t) i]); };
            int ia = seg; while (gDb (ia) > -18.0 * (1.0 - std::exp (-1.0))) ++ia;
            int ir = 2 * seg; while (gDb (ir) < -18.0 * std::exp (-1.0)) ++ir;
            const double attMeas = 1000.0 * (ia - seg) / fs, relMeas = 1000.0 * (ir - 2 * seg) / fs;
            std::printf ("[times] attack %.1f -> %.3f ms, release %.0f -> %.2f ms\n", att, attMeas, rel, relMeas);
            CHECK (std::abs (attMeas - att) < 0.02 * att + 0.03);
            CHECK (std::abs (relMeas - rel) < 0.02 * rel + 0.03);
        }
}

TEST_CASE ("automatic release: slow after sustained compression, fast after a short peak")
{
    const double fs = 48000.0;
    auto recoveryMs = [&] (double autoRel, double burstS)
    {
        Params p; p.thresholdDb = -30.0; p.ratio = 4.0; p.kneeDb = 0.0; p.attackMs = 2.0; p.releaseMs = 80.0; p.autoRelease = autoRel;
        const int pre = (int) fs, burst = (int) (fs * burstS), post = (int) (fs * 3);
        const int n = pre + burst + post;
        Stereo in { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
        for (int i = 0; i < n; ++i) in.l[(size_t) i] = in.r[(size_t) i] = (float) dbToGain (i >= pre && i < pre + burst ? -6.0 : -40.0);
        const Stereo out = run (p, in, fs);
        int i = pre + burst;
        while (i < n - 1 && gainToDb (out.l[(size_t) i] / in.l[(size_t) i]) < -1.0) ++i;
        return 1000.0 * (i - pre - burst) / fs;
    };
    const double shortOff = recoveryMs (0.0, 0.02), longOff = recoveryMs (0.0, 2.0);
    const double shortOn = recoveryMs (1.0, 0.02), longOn = recoveryMs (1.0, 2.0);
    std::printf ("[auto release] recovery to -1 dB after 20 ms / 2 s at 18 dB GR: auto 0 %% %.0f / %.0f ms, auto 100 %% %.0f / %.0f ms\n",
                 shortOff, longOff, shortOn, longOn);
    CHECK (longOn > 2.5 * shortOn);
    CHECK (shortOn < 1.5 * shortOff + 10.0);
    CHECK (std::abs (longOff - shortOff) < 0.25 * shortOff + 10.0);
}

TEST_CASE ("THD at moderate gain reduction (1 kHz, -6 dBFS, threshold -18, ratio 2)")
{
    const double fs = 48000.0;
    const int n = 1 << 15, k0 = 683;
    for (double rms : { 0.0, 1.0 })
    {
        Params p; p.thresholdDb = -18.0; p.ratio = 2.0; p.kneeDb = 6.0; p.attackMs = 10.0; p.releaseMs = 150.0; p.detectorRms = rms;
        Stereo in { std::vector<float> ((size_t) (3 * n)), std::vector<float> ((size_t) (3 * n)) };
        for (int i = 0; i < 3 * n; ++i) in.l[(size_t) i] = in.r[(size_t) i] = (float) (dbToGain (-6.0) * std::sin (twoPi * k0 * i / n));
        const Stereo out = run (p, in, fs);
        const double thd = thdDb (out.l, 2 * n, n, k0);
        std::printf ("[thd] detector %s: %.1f dB\n", rms > 0.5 ? "RMS" : "peak", thd);
        CHECK (thd < (rms > 0.5 ? -60.0 : -55.0));
    }
}

TEST_CASE ("block independence")
{
    const double fs = 48000.0;
    Params p; p.thresholdDb = -24.0; p.ratio = 3.0; p.autoRelease = 0.5; p.detectorRms = 0.3; p.sidechainHpfHz = 80.0; p.mix = 0.8; p.makeupDb = 3.0;
    const Stereo in = noise (48000, 0.2, 3);
    const Stereo a = run (p, in, fs, 512, 512), b = run (p, in, fs, 1, 512), c = run (p, in, fs, 37, 64), d = run (p, in, fs, 4096, 512);
    for (size_t i = 0; i < in.l.size(); ++i)
    {
        REQUIRE (a.l[i] == b.l[i]); REQUIRE (a.l[i] == c.l[i]); REQUIRE (a.l[i] == d.l[i]);
        REQUIRE (a.r[i] == b.r[i]); REQUIRE (a.r[i] == c.r[i]); REQUIRE (a.r[i] == d.r[i]);
    }
}

TEST_CASE ("parameter automation does not click")
{
    const double fs = 48000.0;
    Engine e; e.prepare (fs, 128, 2);
    Params p; p.thresholdDb = -20.0; p.ratio = 3.0; p.attackMs = 0.1; p.releaseMs = 50.0;
    e.snapParams (p);
    const int n = (int) (fs * 4);
    Stereo x = sine (150.0, fs, n, -6.0);
    for (int pos = 0, b = 0; pos < n; pos += 128, ++b)
    {
        if (b % 75 == 0)
        {
            const bool odd = (b / 75) % 2;
            p.thresholdDb = odd ? -40.0 : -10.0; p.ratio = odd ? 10.0 : 1.5; p.kneeDb = odd ? 0.0 : 12.0;
            p.makeupDb = odd ? 12.0 : 0.0; p.mix = odd ? 0.5 : 1.0; p.sidechainHpfHz = odd ? 300.0 : 0.0;
        }
        e.setParams (p);
        float* ch[2] = { x.l.data() + pos, x.r.data() + pos };
        e.process (ch, 128);
    }
    double maxStep = 0.0, maxAmp = 0.0;
    for (int i = (int) fs; i < n; ++i)
    {
        maxStep = std::max (maxStep, (double) std::abs (x.l[(size_t) i] - x.l[(size_t) i - 1]));
        maxAmp = std::max (maxAmp, (double) std::abs (x.l[(size_t) i]));
    }
    const double sineStep = twoPi * 150.0 / fs * maxAmp;
    std::printf ("[automation] max step %.4f, sine of the same peak %.4f\n", maxStep, sineStep);
    CHECK (maxStep < 1.3 * sineStep);
}

TEST_CASE ("stereo link, mid/side and sidechain high-pass")
{
    const double fs = 48000.0;
    const int n = 48000;
    // link 0: quiet channel untouched; link 1: same gain on both
    const Stereo in = sine (200.0, fs, n, -3.0, -40.0, 300.0);
    Params p; p.thresholdDb = -20.0; p.ratio = 4.0; p.link = 0.0;
    const Stereo unl = run (p, in, fs);
    for (int i = 0; i < n; ++i) REQUIRE (unl.r[(size_t) i] == in.r[(size_t) i]);
    p.link = 1.0;
    const Stereo lnk = run (p, in, fs);
    const double gl = rmsDb (lnk.l, n / 2, n / 2) - rmsDb (in.l, n / 2, n / 2), gr = rmsDb (lnk.r, n / 2, n / 2) - rmsDb (in.r, n / 2, n / 2);
    std::printf ("[link] 100 %%: L %.3f dB, R %.3f dB\n", gl, gr);
    CHECK (std::abs (gl - gr) < 0.05);
    CHECK (gl < -6.0);

    // M/S: a mono signal stays mono (S = 0 is never compressed into a non-zero side)
    p = {}; p.stereo = StereoMode::MidSide; p.thresholdDb = -30.0; p.ratio = 4.0;
    const Stereo mono = run (p, sine (440.0, fs, n, -6.0), fs);
    for (int i = 0; i < n; ++i) REQUIRE (mono.l[(size_t) i] == mono.r[(size_t) i]);

    // sidechain HPF at 200 Hz: a 40 Hz tone triggers far less reduction
    auto grOf = [&] (double hpf)
    {
        Params q; q.thresholdDb = -30.0; q.ratio = 4.0; q.kneeDb = 0.0; q.sidechainHpfHz = hpf; q.releaseMs = 300.0;
        const Stereo s = sine (40.0, fs, n, -6.0);
        const Stereo o = run (q, s, fs);
        return rmsDb (o.l, n / 2, n / 2) - rmsDb (s.l, n / 2, n / 2);
    };
    const double off = grOf (0.0), on = grOf (200.0);
    std::printf ("[sidechain] 40 Hz at -6 dBFS: GR %.2f dB without HPF, %.2f dB with HPF 200 Hz\n", off, on);
    CHECK (on > off + 10.0);
}

TEST_CASE ("delta, auto makeup and NaN input")
{
    const double fs = 48000.0;
    const int n = 24000;
    const Stereo in = noise (n, 0.3, 4);
    Params p; p.thresholdDb = -24.0; p.ratio = 4.0;
    const Stereo wet = run (p, in, fs);
    p.delta = true;
    const Stereo d = run (p, in, fs);
    for (int i = 0; i < n; ++i) REQUIRE (std::abs ((in.l[(size_t) i] + d.l[(size_t) i]) - wet.l[(size_t) i]) < 1.0e-6f);

    Params a; a.thresholdDb = -20.0; a.ratio = 4.0; a.kneeDb = 0.0;
    CHECK (std::abs (autoMakeupDb (a) - 7.5) < 1.0e-9);   // -0.5 * (20 * (1/4 - 1))

    Stereo bad = in;
    bad.l[100] = std::numeric_limits<float>::quiet_NaN();
    bad.r[200] = std::numeric_limits<float>::infinity();
    const Stereo o = run ({}, bad, fs);
    for (int i = 0; i < n; ++i) { REQUIRE (std::isfinite (o.l[(size_t) i])); REQUIRE (std::isfinite (o.r[(size_t) i])); }
}
