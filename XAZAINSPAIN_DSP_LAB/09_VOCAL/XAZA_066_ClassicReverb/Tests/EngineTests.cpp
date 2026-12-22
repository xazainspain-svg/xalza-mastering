// XAZA Classic Reverb - engine tests: RT60 vs the Decay control (Schroeder integration), bass multiplier, predelay,
// dry path exact at mix 0, stereo decorrelation and mono width, echo density, stability and block-size independence.
#include <catch2/catch_test_macros.hpp>
#include "ClassicReverbEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::crv;

namespace
{
constexpr double fs = 48000.0;

struct IR { std::vector<float> l, r; };

IR impulse (Settings s, double seconds, int block = 512)
{
    s.mix = 1.0f;
    ReverbEngine e; e.prepare (fs);
    IR ir; ir.l.assign ((size_t) (seconds * fs), 0.0f); ir.r = ir.l;
    ir.l[0] = ir.r[0] = 1.0f;
    for (size_t i = 0; i < ir.l.size(); i += (size_t) block)
    {
        float* p[2] = { ir.l.data() + i, ir.r.data() + i };
        e.process (p, 2, (int) std::min<size_t> ((size_t) block, ir.l.size() - i), s);
    }
    return ir;
}

/** 2nd-order band-pass (RBJ, constant 0 dB peak) applied forward. */
std::vector<double> band (const std::vector<float>& x, double fc, double q)
{
    const double w = 2 * xaza::dsp::pi * fc / fs, al = std::sin (w) / (2 * q), a0 = 1 + al;
    const double b0 = al / a0, b2 = -al / a0, a1 = -2 * std::cos (w) / a0, a2 = (1 - al) / a0;
    std::vector<double> y (x.size()); double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (size_t i = 0; i < x.size(); ++i) { const double v = b0 * x[i] + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; }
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
} // namespace

TEST_CASE ("RT60 follows the Decay control in every mode", "[rt60]")
{
    double worst = 0;
    for (int m = 0; m < 5; ++m)
        for (float d : { 0.8f, 2.5f, 6.0f })
        {
            Settings s; s.mode = (Mode) m; s.decaySec = d; s.highCutHz = 20000.0f; s.modDepth = 0.3f; s.early = 0.0f; s.predelayMs = 0.0f;
            const auto ir = impulse (s, d * 1.6 + 0.5);
            const double t = rt60 (band (mono (ir), 1000.0, 0.7));
            const double err = std::abs (t / d - 1.0);
            std::printf ("[MEDIDO] mode %d decay %.1f s: RT60 @1 kHz %.2f s (%+.1f %%)\n", m, d, t, 100 * (t / d - 1.0));
            worst = std::max (worst, err);
        }
    CHECK (worst < 0.12);
}

TEST_CASE ("bass multiplier scales the low-frequency RT60", "[bass]")
{
    Settings s; s.decaySec = 2.0f; s.highCutHz = 20000.0f; s.early = 0.0f; s.predelayMs = 0.0f;
    double worstLo = 0, worstHi = 0;
    for (float bm : { 0.5f, 1.0f, 2.0f })
    {
        s.bassMult = bm;
        const auto m = mono (impulse (s, 7.0));
        const double lo = rt60 (band (m, 80.0, 1.4)), hi = rt60 (band (m, 4000.0, 1.4));
        std::printf ("[MEDIDO] bass mult %.1f: RT60 80 Hz %.2f s (target %.2f), 4 kHz %.2f s (target 2.00)\n", bm, lo, 2.0 * bm, hi);
        worstLo = std::max (worstLo, std::abs (lo / (2.0 * bm) - 1.0)); worstHi = std::max (worstHi, std::abs (hi / 2.0 - 1.0));
    }
    CHECK (worstLo < 0.25);   // first-order shelf: the 80 Hz band still sees part of the mid decay
    CHECK (worstHi < 0.10);
}

TEST_CASE ("high cut shortens the high-frequency decay", "[highcut]")
{
    Settings s; s.decaySec = 3.0f; s.highCutHz = 3000.0f; s.early = 0.0f; s.predelayMs = 0.0f;
    const auto m = mono (impulse (s, 5.0));
    const double mid = rt60 (band (m, 500.0, 0.7)), top = rt60 (band (m, 8000.0, 0.7));
    std::printf ("[MEDIDO] high cut 3 kHz: RT60 500 Hz %.2f s, 8 kHz %.2f s\n", mid, top);
    CHECK (top < 0.5 * mid);
}

TEST_CASE ("predelay, mix 0 and stability", "[basic]")
{
    // predelay: first wet sample
    Settings s; s.predelayMs = 50.0f; s.early = 1.0f;
    const auto ir = impulse (s, 0.3);
    int first = -1; for (size_t i = 0; i < ir.l.size(); ++i) if (std::abs (ir.l[i]) > 1e-6f || std::abs (ir.r[i]) > 1e-6f) { first = (int) i; break; }
    const int expected = 2400 + (int) std::lround (0.0023 * fs);   // predelay + shortest reflection (Hall 12.1 ms? mode Hall default)
    std::printf ("[MEDIDO] predelay 50 ms: first wet sample at %d (%.2f ms)\n", first, first / fs * 1000.0);
    CHECK (first >= 2400);
    CHECK (first <= 2400 + (int) (0.015 * fs));
    (void) expected;
    // mix 0: output identical to the input
    std::mt19937 rng (1); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    std::vector<float> l (48000), r (48000); for (auto& v : l) v = u (rng); for (auto& v : r) v = u (rng);
    auto l0 = l, r0 = r;
    ReverbEngine e; e.prepare (fs); Settings z; z.mix = 0.0f;
    float* p[2] = { l.data(), r.data() }; e.process (p, 2, (int) l.size(), z);
    double md = 0; for (size_t i = 0; i < l.size(); ++i) md = std::max ({ md, (double) std::abs (l[i] - l0[i]), (double) std::abs (r[i] - r0[i]) });
    std::printf ("[MEDIDO] mix 0: max difference to input %.3g\n", md);
    CHECK (md == 0.0);
    // stability: 20 s decay, bass x2, full modulation, 30 s of loud noise then silence
    ReverbEngine e2; e2.prepare (fs); Settings big; big.decaySec = 20.0f; big.bassMult = 2.0f; big.modDepth = 1.0f; big.modRate = 5.0f; big.highCutHz = 20000.0f; big.mix = 1.0f; big.size = 1.5f;
    double peak = 0; bool finite = true;
    std::vector<float> a (512), b (512);
    for (int blk = 0; blk < (int) (40 * fs / 512); ++blk)
    {
        for (int i = 0; i < 512; ++i) { const bool on = blk * 512 < 30 * fs; a[(size_t) i] = on ? u (rng) : 0.0f; b[(size_t) i] = on ? u (rng) : 0.0f; }
        float* q[2] = { a.data(), b.data() }; e2.process (q, 2, 512, big);
        for (int i = 0; i < 512; ++i) { finite = finite && std::isfinite (a[(size_t) i]); peak = std::max (peak, (double) std::abs (a[(size_t) i])); }
    }
    std::printf ("[MEDIDO] 20 s decay, 30 s full-scale noise: output peak %.2f, finite %d\n", peak, (int) finite);
    CHECK (finite);
    CHECK (peak < 8.0);
}

TEST_CASE ("stereo tail is decorrelated; width 0 is mono; dense echoes", "[stereo]")
{
    Settings s; s.decaySec = 2.5f; s.early = 0.0f;
    const auto ir = impulse (s, 3.0);
    double lr = 0, ll = 0, rr = 0;
    for (size_t i = (size_t) (0.1 * fs); i < (size_t) (1.5 * fs); ++i) { lr += (double) ir.l[i] * ir.r[i]; ll += (double) ir.l[i] * ir.l[i]; rr += (double) ir.r[i] * ir.r[i]; }
    const double corr = lr / std::sqrt (ll * rr);
    // echo density: kurtosis of 20 ms windows of the late tail (Gaussian = 3)
    double kmax = 0;
    for (double t0 = 0.15; t0 < 1.0; t0 += 0.05)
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
}

TEST_CASE ("block size does not change the output", "[blocks]")
{
    Settings s; s.mix = 0.5f;
    const auto a = impulse (s, 1.0, 480), b = impulse (s, 1.0, 37);
    double md = 0; for (size_t i = 0; i < a.l.size(); ++i) md = std::max ({ md, (double) std::abs (a.l[i] - b.l[i]), (double) std::abs (a.r[i] - b.r[i]) });
    std::printf ("[MEDIDO] blocks 480 vs 37: max difference %.3g\n", md);
    CHECK (md == 0.0);
}
