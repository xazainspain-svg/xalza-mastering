// XAZA Design Reverb - engine tests: fitted line loss vs target at the octave centres, measured RT60 per octave vs the
// user decay curve (Schroeder, 4th-order bands), loop always lossy, freeze holds the energy, stability, mix 0, predelay,
// stereo decorrelation, width 0 mono, echo density, block-size independence.
#include <catch2/catch_test_macros.hpp>
#include "DesignReverbEngine.h"
#include <cstdio>
#include <complex>
#include <random>

using namespace xaza::dsv;

namespace
{
constexpr double fs = 48000.0;

struct IR { std::vector<float> l, r; };

IR impulse (Settings s, double seconds, int block = 512, bool unitWet = true)
{
    if (unitWet) { s.mix = 1.0f; s.lowCut = 20.0f; s.highCut = 20000.0f; }
    DesignEngine e; e.prepare (fs); e.setSettings (s); e.reset();
    IR ir; ir.l.assign ((size_t) (seconds * fs), 0.0f); ir.r = ir.l;
    ir.l[0] = ir.r[0] = 1.0f;
    for (size_t i = 0; i < ir.l.size(); i += (size_t) block)
    {
        float* p[2] = { ir.l.data() + i, ir.r.data() + i };
        e.process (p, 2, (int) std::min<size_t> ((size_t) block, ir.l.size() - i));
    }
    return ir;
}

/** 2nd-order band-pass (RBJ, 0 dB peak), applied twice (4th order). */
std::vector<double> band (const std::vector<float>& x, double fc, double q)
{
    const double w = 2 * xaza::dsp::pi * fc / fs, al = std::sin (w) / (2 * q), a0 = 1 + al;
    const double b0 = al / a0, b2 = -al / a0, a1 = -2 * std::cos (w) / a0, a2 = (1 - al) / a0;
    std::vector<double> y (x.begin(), x.end());
    for (int pass = 0; pass < 2; ++pass)
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& s : y) { const double v = b0 * s + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = s; y2 = y1; y1 = v; s = v; }
    }
    return y;
}

/** RT60 from the Schroeder curve: slope between -5 and -25 dB (T20 x 3). */
double rt60 (const std::vector<double>& h)
{
    std::vector<double> e (h.size() + 1, 0.0);
    for (size_t i = h.size(); i-- > 0;) e[i] = e[i + 1] + h[i] * h[i];
    const double t = e[0];
    int i5 = -1, i25 = -1;
    for (size_t i = 0; i < h.size(); ++i)
    {
        const double db = 10 * std::log10 (e[i] / t + 1e-300);
        if (i5 < 0 && db <= -5) i5 = (int) i;
        if (db <= -25) { i25 = (int) i; break; }
    }
    return i5 < 0 || i25 < 0 ? -1.0 : 3.0 * (i25 - i5) / fs;
}

std::vector<float> mono (const IR& ir) { std::vector<float> m (ir.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (ir.l[i] + ir.r[i]); return m; }

Settings curve (int which)
{
    Settings s; s.modulation = 0.0f; s.space = 0.6f;
    switch (which)
    {
        case 0: s.decay = 2.0f; s.lowMul = s.midMul = s.highMul = 1.0f; break;                                   // flat
        case 1: s.decay = 1.5f; s.lowMul = 2.5f; s.lowFreq = 250.0f; s.highMul = 0.3f; s.highFreq = 4000.0f; s.midMul = 1.0f; break;
        case 2: s.decay = 1.0f; s.lowMul = 1.0f; s.highMul = 1.0f; s.midMul = 3.0f; s.midFreq = 1000.0f; break;  // mid bump
        default: s.decay = 6.0f; s.lowMul = 0.5f; s.lowFreq = 150.0f; s.highMul = 0.25f; s.highFreq = 6000.0f; s.midMul = 1.0f; break;
    }
    return s;
}
/** Predicted T20-based RT60 of the measurement band: energy decay summed over frequency, weighted by the
    squared 4th-order band response, each frequency decaying with the target RT(f) (white impulse spectrum). */
double predictedBandRt (const Settings& s, double fc, double q)
{
    const double w0 = 2 * xaza::dsp::pi * fc / fs, al = std::sin (w0) / (2 * q), a0 = 1 + al;
    const double b0 = al / a0, b2 = -al / a0, a1 = -2 * std::cos (w0) / a0, a2 = (1 - al) / a0;
    std::vector<double> wt, rt;
    for (int i = 0; i <= 2000; ++i)
    {
        const double hz = 20.0 * std::pow (1000.0, i / 2000.0); if (hz > 0.49 * fs) break;
        const double w = 2 * xaza::dsp::pi * hz / fs;
        const std::complex<double> z = std::polar (1.0, -w), num = b0 + b2 * z * z, den = 1.0 + a1 * z + a2 * z * z;
        const double m2 = std::norm (num / den);
        wt.push_back (m2 * m2 * hz);   // squared magnitude of two passes, x hz for the log-spaced grid
        rt.push_back (DesignEngine::targetRt (s, hz));
    }
    auto sch = [&] (double t) { double e = 0; for (size_t i = 0; i < wt.size(); ++i) e += wt[i] * rt[i] * std::exp (-13.815510557964274 * t / rt[i]); return e; };
    const double e0 = sch (0.0);
    auto find = [&] (double db) { double lo = 0, hi = 200; for (int it = 0; it < 80; ++it) { const double m = 0.5 * (lo + hi); if (10 * std::log10 (sch (m) / e0) > db) lo = m; else hi = m; } return lo; };
    return 3.0 * (find (-25.0) - find (-5.0));
}
const char* curveName[] = { "flat 2 s", "bass x2.5 / treble x0.3", "mid x3 @1 kHz", "6 s, bass x0.5, treble x0.25" };
} // namespace

TEST_CASE ("fitted line loss hits the target at every octave centre; the loop is always lossy", "[fit]")
{
    double worstRel = 0, worstMax = -1e9;
    for (int c = 0; c < 4; ++c)
    {
        DesignEngine e; e.prepare (fs); e.setSettings (curve (c));
        for (int i = 0; i < 8; ++i)
            for (int k = 0; k < 10; ++k)
            {
                const double hz = 31.25 * std::pow (2.0, k);
                worstRel = std::max (worstRel, std::abs (e.realisedRt (i, hz) / DesignEngine::targetRt (curve (c), hz) - 1.0));
            }
        for (int i = 0; i < 8; ++i)
            for (int q = 0; q <= 400; ++q) worstMax = std::max (worstMax, e.lineLossDb (i, 10.0 * std::pow (2399.0, q / 400.0)));
    }
    std::printf ("[MEDIDO] fit: worst realised/target RT at the 10 octave centres (8 lines, 4 curves) %.3f %%; highest loop gain %.3f dB\n", 100 * worstRel, worstMax);
    CHECK (worstRel < 0.02);
    CHECK (worstMax <= -0.0499);
}

TEST_CASE ("measured RT60 per octave follows the drawn decay curve", "[rt60]")
{
    double worst = 0;
    for (int c = 0; c < 4; ++c)
    {
        const Settings s = curve (c);
        const double longest = std::max ({ DesignEngine::targetRt (s, 125), DesignEngine::targetRt (s, 1000), DesignEngine::targetRt (s, 250) });
        const auto m = mono (impulse (s, longest * 1.3 + 0.5));
        std::printf ("[MEDIDO] %s:", curveName[c]);
        for (double hz : { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
        {
            const double t = rt60 (band (m, hz, 1.4)), want = predictedBandRt (s, hz, 1.4);
            std::printf (" %.0f Hz %.2f/%.2f (curve %.2f)", hz, t, want, DesignEngine::targetRt (s, hz));
            worst = std::max (worst, std::abs (t / want - 1.0));
        }
        std::printf (" s (measured/band prediction)\n");
    }
    std::printf ("[MEDIDO] worst RT60 deviation from the band prediction %.1f %%\n", 100 * worst);
    CHECK (worst < 0.10);
}

TEST_CASE ("freeze holds the tail energy; stable at the extremes; mix 0 exact; predelay", "[safety]")
{
    {
        Settings s; s.decay = 3.0f; s.mix = 1.0f; s.lowCut = 20.0f; s.highCut = 20000.0f; s.modulation = 0.5f;
        DesignEngine e; e.prepare (fs); e.setSettings (s); e.reset();
        std::mt19937 rng (5); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
        std::vector<float> l (480), r (480);
        auto blockEnergy = [&] (bool noise) { double en = 0; for (int i = 0; i < 480; ++i) { l[i] = noise ? u (rng) : 0.0f; r[i] = l[i]; } float* p[2] = { l.data(), r.data() }; e.process (p, 2, 480); for (int i = 0; i < 480; ++i) en += (double) l[i] * l[i] + (double) r[i] * r[i]; return en; };
        for (int b = 0; b < 100; ++b) blockEnergy (true);
        s.freeze = true; e.setSettings (s);
        double e1 = 0, e2 = 0;
        for (int b = 0; b < 100; ++b) blockEnergy (false);               // settle 1 s
        for (int b = 0; b < 100; ++b) e1 += blockEnergy (true);          // input is muted while frozen
        for (int b = 0; b < 800; ++b) blockEnergy (false);
        for (int b = 0; b < 100; ++b) e2 += blockEnergy (false);
        std::printf ("[MEDIDO] freeze: tail energy 1-2 s %.4g, 10-11 s %.4g (change %.2f dB)\n", e1, e2, 10 * std::log10 (e2 / e1));
        CHECK (std::abs (10 * std::log10 (e2 / e1)) < 1.0);
    }
    {
        Settings s; s.decay = 20.0f; s.lowMul = 4.0f; s.midMul = 4.0f; s.highMul = 4.0f; s.space = 1.0f; s.modulation = 1.0f; s.diffusion = 1.0f; s.mix = 1.0f;
        DesignEngine e; e.prepare (fs); e.setSettings (s); e.reset();
        std::mt19937 rng (7); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        std::vector<float> l (480), r (480); double pk = 0; bool fin = true;
        for (int b = 0; b < 3000; ++b)
        {
            for (int i = 0; i < 480; ++i) { l[i] = u (rng); r[i] = u (rng); }
            float* p[2] = { l.data(), r.data() }; e.process (p, 2, 480);
            for (int i = 0; i < 480; ++i) { pk = std::max ({ pk, (double) std::abs (l[i]), (double) std::abs (r[i]) }); fin = fin && std::isfinite (l[i]); }
        }
        std::printf ("[MEDIDO] RT up to 80 s (all multipliers x4 on 20 s), size max, 30 s full-scale noise: peak %.2f, finite %d\n", pk, (int) fin);
        CHECK (fin); CHECK (pk < 20.0);
    }
    {
        std::mt19937 rng (3); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        std::vector<float> l (48000), r (48000); for (auto& v : l) v = u (rng); r = l; auto l0 = l;
        Settings s; s.mix = 0.0f; DesignEngine e; e.prepare (fs); e.setSettings (s); e.reset();
        float* p[2] = { l.data(), r.data() }; e.process (p, 2, 48000);
        double d = 0; for (size_t i = 0; i < l.size(); ++i) d = std::max (d, (double) std::abs (l[i] - l0[i]));
        std::printf ("[MEDIDO] mix 0: max difference to input %.3g\n", d);
        CHECK (d == 0.0);
    }
    {
        Settings s; s.predelayMs = 50.0f; s.diffusion = 0.0f; s.modulation = 0.0f;
        const auto ir = impulse (s, 0.2);
        size_t first = 0; while (first < ir.l.size() && std::abs (ir.l[first]) < 1e-9f && std::abs (ir.r[first]) < 1e-9f) ++first;
        int d = (int) std::lround (0.05 * fs) + (int) std::round (31.3 * 0.001 * DesignEngine::sizeScale (s) * fs);
        for (int k = 0; k < 4; ++k) d += DesignEngine::diffuserLength (s, k, fs);
        std::printf ("[MEDIDO] predelay 50 ms, diffusion 0: first wet sample %zu (predelay + diffusers + shortest line = %d samples, %.2f ms)\n", first, d, d / fs * 1000.0);
        CHECK ((int) first == d);
    }
}

TEST_CASE ("stereo tail is decorrelated; width 0 is mono; dense echoes; blocks identical", "[stereo]")
{
    Settings s; s.decay = 2.5f;
    const auto ir = impulse (s, 3.0);
    double lr = 0, ll = 0, rr = 0;
    for (size_t i = (size_t) (0.1 * fs); i < (size_t) (1.5 * fs); ++i) { lr += (double) ir.l[i] * ir.r[i]; ll += (double) ir.l[i] * ir.l[i]; rr += (double) ir.r[i] * ir.r[i]; }
    const double corr = lr / std::sqrt (ll * rr);
    double kmax = 0;
    for (double t0 = 0.15; t0 < 1.0; t0 += 0.04)
    {
        double m2 = 0, m4 = 0; int n = 0;
        for (size_t i = (size_t) (t0 * fs); i < (size_t) ((t0 + 0.02) * fs); ++i, ++n) { const double v = ir.l[i]; m2 += v * v; m4 += v * v * v * v; }
        kmax = std::max (kmax, (m4 / n) / ((m2 / n) * (m2 / n)));
    }
    Settings w0 = s; w0.width = 0.0f;
    const auto irm = impulse (w0, 1.0);
    double md = 0; for (size_t i = 0; i < irm.l.size(); ++i) md = std::max (md, (double) std::abs (irm.l[i] - irm.r[i]));
    std::printf ("[MEDIDO] tail L/R correlation %.3f; worst 20 ms kurtosis after 150 ms %.2f (Gaussian 3); width 0 max L-R %.3g\n", corr, kmax, md);
    CHECK (std::abs (corr) < 0.2);
    CHECK (kmax < 4.5);
    CHECK (md == 0.0);
    Settings b = s; b.mix = 0.5f;
    const auto a1 = impulse (b, 1.0, 480, false), a2 = impulse (b, 1.0, 37, false);
    double bd = 0; for (size_t i = 0; i < a1.l.size(); ++i) bd = std::max ({ bd, (double) std::abs (a1.l[i] - a2.l[i]), (double) std::abs (a1.r[i] - a2.r[i]) });
    std::printf ("[MEDIDO] blocks 480 vs 37: max difference %.3g\n", bd);
    CHECK (bd == 0.0);
}
