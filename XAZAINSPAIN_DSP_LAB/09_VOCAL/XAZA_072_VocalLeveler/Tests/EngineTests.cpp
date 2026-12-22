// XAZA VOCAL LEVELER - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/VocalLevelerEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::vlv;

namespace
{
constexpr double fs = 48000.0;

struct Lcg
{
    unsigned long long s = 1;
    double next() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (s >> 11) / 9007199254740992.0 * 2.0 - 1.0; }
};

/** RMS in dB of the last `measS` seconds of a 1 kHz sine at `inRmsDb` (dBFS RMS) after `settleS`. */
double sineOutRms (const Params& p, double inRmsDb, double settleS = 1.0, double measS = 0.5)
{
    Engine e; e.prepare (fs, 480, 2); e.snapParams (p);
    const int n = (int) ((settleS + measS) * fs), m0 = (int) (settleS * fs);
    const double a = dbToGain (inRmsDb) * std::sqrt (2.0);
    std::vector<float> l ((size_t) n), r;
    for (int i = 0; i < n; ++i) l[(size_t) i] = (float) (a * std::sin (twoPi * 1000.0 * i / fs));
    r = l;
    for (int b = 0; b < n; b += 480) { float* ch[2] = { l.data() + b, r.data() + b }; e.process (ch, std::min (480, n - b)); }
    double s = 0.0; for (int i = m0; i < n; ++i) s += (double) l[(size_t) i] * l[(size_t) i];
    return 10.0 * std::log10 (s / (n - m0));
}
} // namespace

TEST_CASE ("compressor and gate follow the static curve; auto make-up holds -18 dBFS RMS", "[curve]")
{
    // The detector is a 5 ms RMS; on a 1 kHz sine it ripples, so the measured RMS gain differs slightly from the static
    // prediction. Criterion: |measured - predicted| <= 0.25 dB.
    double worst = 0.0;
    for (double c : { 0.0, 40.0, 100.0 })
        for (double lvl : { -50.0, -30.0, -18.0, -10.0, -3.0 })
        {
            Params p; p.compression = c; p.gateDb = -80.0; p.ceilingDb = 0.0;
            const double got = sineOutRms (p, lvl), want = steadyOutputDb (lvl, p);
            worst = std::max (worst, std::abs (got - want));
            if (lvl == -18.0) CHECK (std::abs (got - (-18.0)) < 0.25);
        }
    std::printf ("[MEDIDO] static curve, compression 0/40/100, levels -50..-3 dBFS RMS: worst deviation %.3f dB\n", worst);
    for (double c : { 40.0, 100.0 })
    {
        Params p; p.compression = c; p.ceilingDb = 0.0;
        std::printf ("[MEDIDO] compression %.0f: -18 dBFS RMS in -> %.3f dBFS RMS out (auto make-up %.2f dB)\n", c, sineOutRms (p, -18.0), makeupDb (p));
    }
    CHECK (worst < 0.25);

    double gWorst = 0.0;
    for (double lvl : { -70.0, -60.0, -52.0, -45.0 })
    {
        Params p; p.compression = 0.0; p.gateDb = -50.0; p.ceilingDb = 0.0;
        const double got = sineOutRms (p, lvl) - lvl, want = gateGainDb (lvl, -50.0);
        gWorst = std::max (gWorst, std::abs (got - want));
        std::printf ("[MEDIDO] gate -50: %.0f dBFS RMS -> gain %.2f dB (static %.2f)\n", lvl, got, want);
    }
    CHECK (gWorst < 0.25);
}

TEST_CASE ("compression 0, gate off, ceiling 0 dB: output = input delayed by the look-ahead, bit exact", "[neutral]")
{
    Engine e; e.prepare (fs, 512, 2); Params p; p.compression = 0.0; p.gateDb = -80.0; p.ceilingDb = 0.0; p.autoMakeup = true; e.snapParams (p);
    const int L = e.latency(), n = 48000;
    CHECK (L == 96);
    Lcg g; std::vector<float> l ((size_t) n), r ((size_t) n);
    for (int i = 0; i < n; ++i) { l[(size_t) i] = (float) (0.5 * g.next()); r[(size_t) i] = (float) (0.5 * g.next()); }
    auto l0 = l, r0 = r;
    for (int b = 0; b < n; b += 512) { float* ch[2] = { l.data() + b, r.data() + b }; e.process (ch, std::min (512, n - b)); }
    double worst = 0.0;
    for (int i = L; i < n; ++i) worst = std::max ({ worst, (double) std::abs (l[(size_t) i] - l0[(size_t) (i - L)]), (double) std::abs (r[(size_t) i] - r0[(size_t) (i - L)]) });
    std::printf ("[MEDIDO] neutral: latency %d samples (2 ms @48k), max difference to delayed input %.3g\n", L, worst);
    CHECK (worst == 0.0);
}

TEST_CASE ("ceiling: sample peak never exceeds the ceiling", "[ceiling]")
{
    for (double ceil : { -1.0, -6.0 })
        for (double c : { 0.0, 60.0 })
        {
            Engine e; e.prepare (fs, 256, 2); Params p; p.compression = c; p.outputDb = 12.0; p.ceilingDb = ceil; e.snapParams (p);
            Lcg g; double peak = 0.0, inPk = 0.0;
            const int n = (int) (5.0 * fs);
            std::vector<float> l (256), r (256);
            for (int b = 0; b < n; b += 256)
            {
                for (int i = 0; i < 256; ++i)
                {
                    const double env = 0.2 + 0.8 * std::abs (std::sin (twoPi * 1.3 * (b + i) / fs));   // level jumps
                    l[(size_t) i] = (float) (env * g.next()); r[(size_t) i] = (float) (env * g.next());
                    inPk = std::max ({ inPk, (double) std::abs (l[(size_t) i]), (double) std::abs (r[(size_t) i]) });
                }
                float* ch[2] = { l.data(), r.data() }; e.process (ch, 256);
                for (int i = 0; i < 256; ++i) peak = std::max ({ peak, (double) std::abs (l[(size_t) i]), (double) std::abs (r[(size_t) i]) });
            }
            const double over = gainToDb (peak) - ceil;
            std::printf ("[MEDIDO] ceiling %.0f dB, compression %.0f, output +12, noise in peak %.2f dBFS: out peak %.6f dBFS (%.2e dB over)\n", ceil, c, gainToDb (inPk), gainToDb (peak), over);
            CHECK (over <= 1e-5);
            CHECK (over > -0.5);   // the limiter is actually working near the ceiling
        }
}

TEST_CASE ("gate timing: opens within 2 ms, closes after detector fall + 50 ms hold", "[gate]")
{
    Params p; p.compression = 0.0; p.gateDb = -40.0; p.ceilingDb = 0.0;
    Engine e; e.prepare (fs, 1, 2); e.snapParams (p);
    const int L = e.latency();
    // -20 dBFS DC for 0.3 s, then -60 dBFS DC; gain = output / delayed input
    const int n1 = (int) (0.3 * fs), n2 = (int) (0.4 * fs);
    std::vector<double> gain;
    std::vector<double> in;
    for (int i = 0; i < n1 + n2; ++i)
    {
        const double x = dbToGain (i < n1 ? -20.0 : -60.0);
        in.push_back (x);
        float l = (float) x, r = l; float* ch[2] = { &l, &r }; e.process (ch, 1);
        if (i >= L) gain.push_back (gainToDb (std::abs ((double) l) / in[(size_t) (i - L)]));
    }
    int holdEnd = -1, closeAt = -1;
    for (size_t i = (size_t) n1; i < gain.size(); ++i) { if (holdEnd < 0 && gain[i] < -0.1) holdEnd = (int) i; if (closeAt < 0 && gain[i] < -39.0) closeAt = (int) i; }
    const double holdMs = (holdEnd - n1) * 1000.0 / fs, closeMs = (closeAt - n1) * 1000.0 / fs;
    // predicted start: the 5 ms RMS detector needs 5 ms * ln(100) to fall 20 dB below -20 dBFS, then the 50 ms hold
    const double predicted = 1000.0 * (detectorS * std::log (100.0) + gateHoldS);
    std::printf ("[MEDIDO] gate -40, level step -20 -> -60 dBFS: gain starts falling after %.1f ms (predicted %.1f = detector + 50 ms hold), reaches -39 dB after %.1f ms\n", holdMs, predicted, closeMs);
    CHECK (std::abs (holdMs - predicted) < 2.0);
    CHECK (closeMs < 450.0);

    // re-open: from closed, step up to -20 dBFS
    Engine e2; e2.prepare (fs, 1, 2); e2.snapParams (p);
    for (int i = 0; i < (int) (0.5 * fs); ++i) { float l = (float) dbToGain (-60.0), r = l; float* ch[2] = { &l, &r }; e2.process (ch, 1); }
    int openAt = -1;
    for (int i = 0; i < (int) (0.05 * fs); ++i)
    {
        float l = (float) dbToGain (-20.0), r = l; float* ch[2] = { &l, &r }; e2.process (ch, 1);
        if (i >= L && openAt < 0 && gainToDb (std::abs ((double) l) / dbToGain (-20.0)) > -1.0) openAt = i - L;
    }
    std::printf ("[MEDIDO] gate re-open (-60 -> -20 dBFS): within 1 dB after %.2f ms\n", openAt * 1000.0 / fs);
    CHECK (openAt >= 0); CHECK (openAt * 1000.0 / fs < 2.0);
}

TEST_CASE ("release choice changes the recovery time; blocks and mono are consistent", "[release]")
{
    double prev = 0.0;
    for (Release rl : { Release::Fast, Release::Medium, Release::Slow })
    {
        Params p; p.compression = 80.0; p.release = rl; p.ceilingDb = 0.0; p.autoMakeup = false;
        Engine e; e.prepare (fs, 1, 2); e.snapParams (p);
        for (int i = 0; i < (int) fs; ++i) { float l = (float) dbToGain (-6.0), r = l; float* ch[2] = { &l, &r }; e.process (ch, 1); }
        // after the step to -50 dBFS, time until the gain reduction is down to 10 % of its value
        const double gr0 = compGainDb (-6.0, 80.0);
        int k = 0; const int L = e.latency();
        for (; k < (int) (3.0 * fs); ++k)
        {
            float l = (float) dbToGain (-50.0), r = l; float* ch[2] = { &l, &r }; e.process (ch, 1);
            if (k > L + 10 && gainToDb (std::abs ((double) l) / dbToGain (-50.0)) > 0.1 * gr0) break;
        }
        const double t = (k - L) / fs;
        std::printf ("[MEDIDO] release %d: 90 %% recovery from %.1f dB in %.0f ms (time constant %.0f ms, ln 10 = %.0f ms)\n", (int) rl, gr0, t * 1000.0, releaseSeconds (rl) * 1000.0, releaseSeconds (rl) * 2302.6);
        CHECK (t > prev);
        CHECK (std::abs (t - releaseSeconds (rl) * 2.3026) < 0.25 * releaseSeconds (rl) * 2.3026);
        prev = t;
    }

    Params p; p.compression = 70.0; p.gateDb = -45.0; p.ceilingDb = -3.0; p.outputDb = 6.0; p.sidechainHpfHz = 90.0;
    auto run = [&] (int block, int chans)
    {
        Engine e; e.prepare (fs, block, chans); e.snapParams (p);
        Lcg g; const int n = 96000;
        std::vector<float> l ((size_t) n), r ((size_t) n);
        for (int i = 0; i < n; ++i) { const double env = std::abs (std::sin (twoPi * 0.7 * i / fs)); l[(size_t) i] = (float) (env * 0.9 * g.next()); r[(size_t) i] = chans == 1 ? 0.0f : l[(size_t) i]; }
        for (int b = 0; b < n; b += block) { float* ch[2] = { l.data() + b, r.data() + b }; e.process (ch, std::min (block, n - b)); }
        return l;
    };
    const auto a = run (480, 2), b = run (37, 2), m = run (480, 1);
    double d = 0.0, dm = 0.0;
    for (size_t i = 0; i < a.size(); ++i) { d = std::max (d, (double) std::abs (a[i] - b[i])); dm = std::max (dm, (double) std::abs (a[i] - m[i])); }
    std::printf ("[MEDIDO] blocks 480 vs 37: max difference %.3g; mono vs identical stereo: %.3g\n", d, dm);
    CHECK (d == 0.0);
    CHECK (dm < 1e-6);
}
