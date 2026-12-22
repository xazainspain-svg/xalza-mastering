// XAZA RESONANCE SUPPRESSOR - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ResonanceSuppressorEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::reso;

namespace
{
struct Stereo { std::vector<float> l, r; };

/** Portable noise (LCG, sum of 4 uniforms), one-pole tilted (-3 dB/oct-ish) so it resembles programme material. */
Stereo noise (int n, double amp, unsigned long long seed, double corr = 1.0)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    double yl = 0, yr = 0;
    for (int i = 0; i < n; ++i)
    {
        const double c = u() + u() + u() + u(), a = u() + u() + u() + u(), b = u() + u() + u() + u();
        yl = 0.6 * yl + (corr * c + (1 - corr) * a); yr = 0.6 * yr + (corr * c + (1 - corr) * b);
        s.l[(size_t) i] = (float) (amp * yl); s.r[(size_t) i] = (float) (amp * yr);
    }
    return s;
}

void addSine (Stereo& s, double f, double ampDb, double fs, double sideOnly = false)
{
    const double a = dbToGain (ampDb);
    for (size_t i = 0; i < s.l.size(); ++i)
    {
        const double v = a * std::sin (twoPi * f * (double) i / fs);
        s.l[i] += (float) v; s.r[i] += (float) (sideOnly ? -v : v);
    }
}

Stereo run (const Params& p, Stereo in, double fs = 48000.0, int block = 512)
{
    Engine e; e.prepare (fs, 2); e.snapParams (p);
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

/** Energy (dB) in a frequency band via a direct DFT on a 1/12-octave grid (slow but exact enough for tests). */
double bandDb (const std::vector<float>& x, double f1, double f2, double fs, int from, int to)
{
    double e = 0; int k = 0;
    for (double f = f1; f <= f2; f *= std::pow (2.0, 1.0 / 12.0), ++k) { const double d = toneDb (x, f, fs, from, to); e += std::pow (10.0, d / 10.0); }
    return 10.0 * std::log10 (e / std::max (1, k));
}

std::vector<float> side (const Stereo& s) { std::vector<float> m (s.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.l[i] - s.r[i]); return m; }
std::vector<float> midv (const Stereo& s) { std::vector<float> m (s.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.l[i] + s.r[i]); return m; }
} // namespace

TEST_CASE ("Latency is exactly N; without excess the output is the delayed input; noise is barely touched", "[latency]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const int N = Engine::fftSizeFor (fs);
        Stereo imp { std::vector<float> (8192, 0.0f), std::vector<float> (8192, 0.0f) };
        imp.l[100] = imp.r[100] = 0.5f;
        Params p; p.depthDb = 0.0;
        const auto o = run (p, imp, fs);
        int peak = 0; for (int i = 0; i < 8192; ++i) if (std::abs (o.l[(size_t) i]) > std::abs (o.l[(size_t) peak])) peak = i;
        CHECK (peak == 100 + N);
        const auto in = noise (48000, 0.05, 3);
        Params q; q.selectivityDb = 24.0;   // nothing in tilted noise stands 24 dB above its envelope
        const auto out = run (q, in, fs);
        double e = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) e = std::max (e, (double) std::abs (out.l[i] - in.l[i - (size_t) N]));
        // default settings on the same noise: random bins that stay 6 dB above the envelope for ~25 ms get small cuts
        const auto def = run (Params {}, in, fs);
        double si = 0, so = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) { si += (double) in.l[i - (size_t) N] * in.l[i - (size_t) N]; so += (double) def.l[i] * def.l[i]; }
        const double broad = powerToDb (so / si);
        std::printf ("[latency] %.0f Hz: impulse at %d (N = %d); selectivity 24 dB: max |out - delayed in| %.2e; default settings on noise: level %+.3f dB\n", fs, peak - 100, N, e, broad);
        CHECK (e < 1.0e-6);
        CHECK (std::abs (broad) < 0.2);
    }
}

TEST_CASE ("A resonance is pulled down, the rest of the spectrum is not", "[resonance]")
{
    const double fs = 48000.0; const int n = (int) (4.0 * fs);
    auto in = noise (n, 0.05, 7);
    addSine (in, 2500.0, -20.0, fs);
    Params p; p.depthDb = 12.0;
    const auto out = run (p, in, fs);
    const int N = Engine::fftSizeFor (fs);
    std::vector<float> dl (in.l.size(), 0.0f); for (size_t i = (size_t) N; i < dl.size(); ++i) dl[i] = in.l[i - (size_t) N];
    const double res = toneDb (out.l, 2500.0, fs, n / 2, n) - toneDb (dl, 2500.0, fs, n / 2, n);
    const double lowBand = bandDb (out.l, 400.0, 1200.0, fs, n / 2, n) - bandDb (dl, 400.0, 1200.0, fs, n / 2, n);
    const double highBand = bandDb (out.l, 5000.0, 10000.0, fs, n / 2, n) - bandDb (dl, 5000.0, 10000.0, fs, n / 2, n);
    std::printf ("[resonance] 2.5 kHz tone %+.2f dB; noise 400-1200 Hz %+.3f dB, 5-10 kHz %+.3f dB\n", res, lowBand, highBand);
    CHECK (res < -6.0);
    CHECK (std::abs (lowBand) < 0.5);
    CHECK (std::abs (highBand) < 0.5);
}

TEST_CASE ("Frequency range: a peak two octaves outside Low..High is left alone", "[range]")
{
    // region edges are 4th order: one octave outside the weight is 1/17 (-24.6 dB of the reduction), two octaves 1/257
    const double fs = 48000.0; const int n = (int) (3.0 * fs);
    auto in = noise (n, 0.05, 9);
    addSine (in, 1250.0, -20.0, fs);
    Params p; p.depthDb = 12.0; p.lowHz = 5000.0; p.highHz = 16000.0;
    const auto out = run (p, in, fs);
    const int N = Engine::fftSizeFor (fs);
    std::vector<float> dl (in.l.size(), 0.0f); for (size_t i = (size_t) N; i < dl.size(); ++i) dl[i] = in.l[i - (size_t) N];
    const double res = toneDb (out.l, 1250.0, fs, n / 2, n) - toneDb (dl, 1250.0, fs, n / 2, n);
    std::printf ("[range] region 5-16 kHz: 1.25 kHz tone %+.3f dB\n", res);
    CHECK (std::abs (res) < 0.1);
}

TEST_CASE ("Detection Mid only / Side only", "[ms]")
{
    const double fs = 48000.0; const int n = (int) (3.0 * fs);
    auto in = noise (n, 0.05, 11, 0.7);
    addSine (in, 3000.0, -20.0, fs, true);   // resonance in the side only
    const int N = Engine::fftSizeFor (fs);
    Stereo dl { std::vector<float> (in.l.size(), 0.0f), std::vector<float> (in.l.size(), 0.0f) };
    for (size_t i = (size_t) N; i < dl.l.size(); ++i) { dl.l[i] = in.l[i - (size_t) N]; dl.r[i] = in.r[i - (size_t) N]; }
    Params p; p.depthDb = 12.0; p.detection = Detection::MidOnly;
    const double mo = toneDb (side (run (p, in, fs)), 3000.0, fs, n / 2, n) - toneDb (side (dl), 3000.0, fs, n / 2, n);
    p.detection = Detection::SideOnly;
    const auto so = run (p, in, fs);
    const double sd = toneDb (side (so), 3000.0, fs, n / 2, n) - toneDb (side (dl), 3000.0, fs, n / 2, n);
    const double midNoise = bandDb (midv (so), 400.0, 1200.0, fs, n / 2, n) - bandDb (midv (dl), 400.0, 1200.0, fs, n / 2, n);
    std::printf ("[ms] side-only resonance: Mid detection %+.3f dB, Side detection %+.2f dB (mid noise %+.4f dB)\n", mo, sd, midNoise);
    CHECK (std::abs (mo) < 0.5);
    CHECK (sd < -6.0);
    CHECK (std::abs (midNoise) < 0.01);
}

TEST_CASE ("Mix 0 = delayed dry exactly; delta = processed - delayed dry", "[mix]")
{
    const double fs = 48000.0; const int n = (int) (1.0 * fs);
    auto in = noise (n, 0.05, 5); addSine (in, 1500.0, -20.0, fs);
    const int N = Engine::fftSizeFor (fs);
    Params p; p.mix = 0.0; p.depthDb = 12.0;
    const auto d = run (p, in, fs);
    double e = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) e = std::max (e, (double) std::abs (d.l[i] - in.l[i - (size_t) N]));
    CHECK (e == 0.0);
    p.mix = 1.0; const auto wet = run (p, in, fs);
    p.delta = true; const auto del = run (p, in, fs);
    double m = 0; for (size_t i = (size_t) N; i < in.l.size(); ++i) m = std::max (m, (double) std::abs (del.l[i] - (wet.l[i] - in.l[i - (size_t) N])));
    std::printf ("[mix] delta vs (processed - delayed dry): max error %.2e\n", m);
    CHECK (m < 1.0e-6);
}

TEST_CASE ("Output does not depend on the host block size", "[blocks]")
{
    auto in = noise (24000, 0.05, 21, 0.5); addSine (in, 4000.0, -20.0, 48000.0);
    Params p; p.depthDb = 9.0; p.detection = Detection::MidSide; p.tiltDbOct = 2.0;
    const auto ref = run (p, in, 48000.0, 512);
    for (int b : { 1, 37, 4096 })
    {
        const auto o = run (p, in, 48000.0, b);
        CHECK (o.l == ref.l);
        CHECK (o.r == ref.r);
    }
}

TEST_CASE ("Non-finite input is cleaned; mono works", "[robust]")
{
    auto in = noise (9600, 0.05, 2);
    in.l[100] = std::numeric_limits<float>::quiet_NaN(); in.r[300] = std::numeric_limits<float>::infinity();
    const auto o = run (Params {}, in);
    bool ok = true; for (size_t i = 0; i < o.l.size(); ++i) ok = ok && std::isfinite (o.l[i]) && std::isfinite (o.r[i]);
    CHECK (ok);
    Engine e; e.prepare (48000.0, 1); e.snapParams (Params {});
    std::vector<float> x (4096, 0.0f); x[10] = 1.0f; float* ptr[1] = { x.data() };
    e.process (ptr, 4096);
    CHECK (std::abs (x[(size_t) (10 + e.latency())] - 1.0f) < 1.0e-6f);
}
