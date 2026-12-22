// XAZA Vintage Verb - engine tests: Mid RT60 vs control in every program (Schroeder), Bass/Mid split, converter band limit,
// word-length reduction, dry path exact at mix 0, stability, stereo decorrelation and mono width, block-size independence.
#include <catch2/catch_test_macros.hpp>
#include "VintageVerbEngine.h"
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace xaza::vdr;

namespace
{
constexpr double fs = 48000.0;

struct IR { std::vector<float> l, r; };

IR impulse (Settings s, double seconds, int block = 512)
{
    s.mix = 1.0f;
    VintageEngine e; e.prepare (fs);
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

TEST_CASE ("RT60 follows the Mid Decay control in every program", "[rt60]")
{
    double worst = 0;
    for (int m = 0; m < 5; ++m)
        for (float d : { 0.8f, 2.5f, 6.0f })
        {
            Settings s; s.program = (Program) m; s.midDecay = s.bassDecay = d; s.trebleCut = 20000.0f; s.bandwidth = 20000.0f;
            const auto ir = impulse (s, d * 1.6 + 0.5);
            const double t = rt60 (band (mono (ir), 1000.0, 0.7));
            std::printf ("[MEDIDO] program %d decay %.1f s: RT60 @1 kHz %.2f s (%+.1f %%)\n", m, d, t, 100 * (t / d - 1.0));
            worst = std::max (worst, std::abs (t / d - 1.0));
        }
    CHECK (worst < 0.10);
}

TEST_CASE ("bass / mid split and treble cut follow the prediction", "[bands]")
{
    double worst = 0;
    for (auto [bd, tc] : { std::pair { 4.0f, 20000.0f }, std::pair { 1.0f, 5000.0f } })
    {
        Settings s; s.midDecay = 2.0f; s.bassDecay = bd; s.crossover = 400.0f; s.trebleCut = tc; s.bandwidth = 20000.0f;
        const auto m = mono (impulse (s, 7.0));
        auto b4 = [&] (double fc) { auto y = band (m, fc, 1.4); std::vector<float> f (y.begin(), y.end()); return band (f, fc, 1.4); };
        const double lo = rt60 (b4 (60.0)), mid = rt60 (b4 (2000.0)), hi = rt60 (b4 (8000.0));
        const double pl = VintageEngine::rt60At (s, 60.0, fs), pm = VintageEngine::rt60At (s, 2000.0, fs), ph = VintageEngine::rt60At (s, 8000.0, fs);
        std::printf ("[MEDIDO] bass %.1f s, treble cut %.0f Hz: RT60 60 Hz %.2f (predicted %.2f), 2 kHz %.2f (%.2f), 8 kHz %.2f (%.2f) s\n", bd, tc, lo, pl, mid, pm, hi, ph);
        worst = std::max ({ worst, std::abs (lo / pl - 1.0), std::abs (mid / pm - 1.0), std::abs (hi / ph - 1.0) });
    }
    CHECK (worst < 0.25);
}

TEST_CASE ("converter band limit and word length", "[converter]")
{
    // the same sine with and without the band limit (linear, same modes): the level difference = both passes
    Settings s; s.midDecay = s.bassDecay = 1.5f; s.trebleCut = 20000.0f; s.mix = 1.0f; s.depth = 0.0f;
    auto level = [&] (double hz, float bw)
    {
        Settings z = s; z.bandwidth = bw;
        std::vector<float> l ((size_t) (3.0 * fs)), r; for (size_t i = 0; i < l.size(); ++i) l[i] = 0.3f * (float) std::sin (2 * xaza::dsp::pi * hz * i / fs);
        r = l; VintageEngine e; e.prepare (fs); float* p[2] = { l.data(), r.data() }; e.process (p, 2, (int) l.size(), z);
        double a = 0; for (size_t i = (size_t) (2.0 * fs); i < l.size(); ++i) a += (double) l[i] * l[i] + (double) r[i] * r[i];
        return 10 * std::log10 (a);
    };
    s.bandwidth = 8000.0f;
    for (double hz : { 1000.0, 8000.0, 16000.0 })
    {
        const double got = level (hz, 8000.0f) - level (hz, 20000.0f), want = 2 * VintageEngine::bandLimitDb (s, hz, fs);
        std::printf ("[MEDIDO] bandwidth 8 kHz at %.0f Hz: wet %.2f dB vs off (two 4th-order passes predict %.2f dB)\n", hz, got, want);
        CHECK (std::abs (got - want) < 0.5);
    }
    // 12 bits: every reverb output sample is a multiple of 2^-11
    Settings q; q.bits = Bits::B12; q.mix = 1.0f; q.width = 1.0f;
    const auto ir = impulse (q, 1.0);
    double off = 0; int levels = 0;
    for (float v : ir.l) { const double k = v * 2048.0; off = std::max (off, std::abs (k - std::round (k))); }
    for (float v : ir.l) if (v != 0.0f) ++levels;
    std::printf ("[MEDIDO] 12 bits: max distance to the 2^-11 grid %.2g steps (%d non-zero samples)\n", off, levels);
    CHECK (off < 1e-3);
}

TEST_CASE ("predelay, mix 0 and stability", "[basic]")
{
    // predelay: first wet sample
    Settings s; s.predelayMs = 50.0f; s.bandwidth = 20000.0f;
    const auto ir = impulse (s, 0.3);
    int first = -1; for (size_t i = 0; i < ir.l.size(); ++i) if (std::abs (ir.l[i]) > 1e-6f || std::abs (ir.r[i]) > 1e-6f) { first = (int) i; break; }
    std::printf ("[MEDIDO] predelay 50 ms: first wet sample at %.2f ms\n", first / fs * 1000.0);
    CHECK (first >= 2400);
    // mix 0: output identical to the input
    std::mt19937 rng (1); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    std::vector<float> l (48000), r (48000); for (auto& v : l) v = u (rng); for (auto& v : r) v = u (rng);
    auto l0 = l, r0 = r;
    VintageEngine e; e.prepare (fs); Settings z; z.mix = 0.0f;
    float* p[2] = { l.data(), r.data() }; e.process (p, 2, (int) l.size(), z);
    double md = 0; for (size_t i = 0; i < l.size(); ++i) md = std::max ({ md, (double) std::abs (l[i] - l0[i]), (double) std::abs (r[i] - r0[i]) });
    std::printf ("[MEDIDO] mix 0: max difference to input %.3g\n", md);
    CHECK (md == 0.0);
    // stability: 20 s decay, bass x2, full modulation, 30 s of loud noise then silence
    VintageEngine e2; e2.prepare (fs); Settings big; big.midDecay = 20.0f; big.bassDecay = 20.0f; big.trebleCut = 20000.0f; big.depth = 1.0f; big.mix = 1.0f; big.diffusion = 1.0f; big.bandwidth = 20000.0f;
    double peak = 0; bool finite = true;
    std::vector<float> a (512), b (512);
    for (int blk = 0; blk < (int) (40 * fs / 512); ++blk)
    {
        for (int i = 0; i < 512; ++i) { const bool on = blk * 512 < 30 * fs; a[(size_t) i] = on ? u (rng) : 0.0f; b[(size_t) i] = on ? u (rng) : 0.0f; }
        float* q[2] = { a.data(), b.data() }; e2.process (q, 2, 512, big);
        for (int i = 0; i < 512; ++i) { finite = finite && std::isfinite (a[(size_t) i]); peak = std::max (peak, (double) std::abs (a[(size_t) i])); }
    }
    std::printf ("[MEDIDO] 20 s bass and mid decay, controls at maximum, 30 s full-scale noise: output peak %.2f, finite %d\n", peak, (int) finite);
    CHECK (finite);
    CHECK (peak < 8.0);
}

TEST_CASE ("stereo tail is decorrelated; width 0 is mono; dense echoes", "[stereo]")
{
    Settings s; s.midDecay = 2.5f;
    const auto ir = impulse (s, 3.0);
    double lr = 0, ll = 0, rr = 0;
    for (size_t i = (size_t) (0.1 * fs); i < (size_t) (1.5 * fs); ++i) { lr += (double) ir.l[i] * ir.r[i]; ll += (double) ir.l[i] * ir.l[i]; rr += (double) ir.r[i] * ir.r[i]; }
    const double corr = lr / std::sqrt (ll * rr);
    // echo density: kurtosis of 20 ms windows of the late tail (Gaussian = 3)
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
}

TEST_CASE ("block size does not change the output", "[blocks]")
{
    Settings s; s.mix = 0.5f;
    const auto a = impulse (s, 1.0, 480), b = impulse (s, 1.0, 37);
    double md = 0; for (size_t i = 0; i < a.l.size(); ++i) md = std::max ({ md, (double) std::abs (a.l[i] - b.l[i]), (double) std::abs (a.r[i] - b.r[i]) });
    std::printf ("[MEDIDO] blocks 480 vs 37: max difference %.3g\n", md);
    CHECK (md == 0.0);
}
