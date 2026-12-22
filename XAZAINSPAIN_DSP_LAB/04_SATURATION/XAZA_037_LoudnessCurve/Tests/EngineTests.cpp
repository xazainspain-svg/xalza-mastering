// XAZA LOUDNESS CURVE - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/LoudnessCurveEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::lcv;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { const auto [a, b] = gen (i); l[i] = (float) a; r[i] = (float) b; }
    for (size_t s = 0; s < n; s += (size_t) block) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) block, n - s)); }
    return { l, r };
}

Gen sine (double hz, double dbfs) { const double a = dbToGain (dbfs); return [=] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / fs); return std::pair<double, double> { v, v }; }; }

double levelAt (const std::vector<float>& y, double f)
{
    const size_t n = y.size() / 2, s0 = y.size() - n;
    std::complex<double> a {}; double wsum = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = twoPi * (double) i / (double) (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a += w * (double) y[s0 + i] * std::polar (1.0, -twoPi * f / fs * (double) (s0 + i)); wsum += w;
    }
    return gainToDb (std::max (2.0 * std::abs (a) / wsum, 1.0e-15));
}

int latency() { Engine e; e.prepare (fs, 512, 2); return e.latency(); }
} // namespace

TEST_CASE ("Effect 0, input 0 dB: output = input delayed by the latency, bit-exact", "[neutral]")
{
    Params p; p.effect = 0.0; p.inputDb = 0.0; p.curve = 1.0;
    const int lat = latency();
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.9 * std::sin (twoPi * 997.0 * t), 0.3 * std::sin (twoPi * 131.0 * t) }; };
    const auto [l, r] = run (p, 24000, g);
    bool exact = true;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = g (i - (size_t) lat); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples @48k; effect 0: %s\n", lat, exact ? "bit-exact delayed copy" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Curve is bounded, monotonic, and its antiderivative matches", "[curve]")
{
    double worstA = 0.0, maxAbs = 0.0; bool mono = true;
    for (double c : { 0.0, 0.5, 1.0 })
        for (double e : { 0.5, 1.0 })
        {
            double prev = -10.0;
            for (double x = -1.5; x <= 1.5; x += 0.001)
            {
                const double h = 1.0e-5, num = (shapeA (e, c, x + h) - shapeA (e, c, x - h)) / (2.0 * h);
                worstA = std::max (worstA, std::abs (num - shapeF (e, c, x)));
                const double y = shapeF (e, c, x);
                if (std::abs (x) <= 1.0) maxAbs = std::max (maxAbs, std::abs (y));
                mono = mono && y >= prev - 1.0e-12; prev = y;
            }
        }
    std::printf ("max |dA/dx - f| %.2e; max |f(x)| for |x| <= 1: %.12f; monotonic: %s\n", worstA, maxAbs, mono ? "yes" : "NO");
    CHECK (worstA < 1.0e-6);
    CHECK (maxAbs <= 1.0 + 1.0e-12);
    CHECK (mono);
}

TEST_CASE ("Small-signal gain = 1 + e (0.5 + 0.375 c)", "[gain]")
{
    double worst = 0.0;
    for (double e : { 0.25, 0.5, 1.0 })
        for (double c : { 0.0, 0.5, 1.0 })
        {
            Params p; p.effect = e; p.curve = c;
            const auto y = run (p, 48000, sine (1000.0, -60.0)).first;
            const double g = levelAt (y, 1000.0) + 60.0, pred = gainToDb (smallSignalGain (p));
            std::printf ("effect %.2f curve %.1f, -60 dBFS: gain %+.4f dB (pred %+.4f)\n", e, c, g, pred);
            worst = std::max (worst, std::abs (g - pred));
        }
    CHECK (worst < 0.01);
}

TEST_CASE ("Level raised below full scale, peaks bounded at 0 dBFS", "[level]")
{
    Params p; p.effect = 1.0; p.curve = 1.0;
    double prevGain = 1.0e9; bool falling = true;
    for (double in : { -40.0, -24.0, -12.0, -6.0, -3.0, 0.0 })
    {
        const auto y = run (p, 48000, sine (1000.0, in)).first;
        const double g = levelAt (y, 1000.0) - in;
        std::printf ("effect 100 %% curve 100 %%, 1 kHz %+5.1f dBFS: fundamental gain %+.2f dB\n", in, g);
        falling = falling && g <= prevGain + 1.0e-6; prevGain = g;
    }
    for (bool clip : { true, false })
    {
        Params q; q.effect = 1.0; q.curve = 1.0; q.inputDb = 6.0; q.clip = clip;
        const Gen g = [] (size_t i) { const double t = (double) i / fs; const double v = 0.9 * std::sin (twoPi * 997.0 * t) + 0.3 * std::sin (twoPi * 7013.0 * t); return std::pair<double, double> { v, v }; };
        const auto y = run (q, 48000, g).first;
        double pk = 0.0; for (size_t i = 2000; i < y.size(); ++i) pk = std::max (pk, (double) std::abs (y[i]));
        std::printf ("input +6 dB, 2-tone 1.2 peak, clip %s: output sample peak %.6f (%+.3f dBFS)\n", clip ? "on " : "off", pk, gainToDb (pk));
        if (clip) CHECK (pk <= 1.0);
    }
    CHECK (falling);
}

TEST_CASE ("Aliasing: 15 kHz (checked at -3 dBFS input 0; driven into the limit reported)", "[alias]")
{
    for (double in : { 0.0, 6.0, 12.0 })
    {
        Params p; p.effect = 1.0; p.curve = 1.0; p.inputDb = in; p.clip = false;
        const auto y = run (p, 96000, sine (15000.0, -3.0)).first;
        const double fund = levelAt (y, 15000.0);
        double worst = -300.0;
        for (int n = 2; n <= 15; ++n)
        {
            double fa = std::fmod (n * 15000.0, 48000.0); if (fa > 24000.0) fa = 48000.0 - fa;
            if (fa > 20.0 && fa < 20000.0 && std::abs (fa - 15000.0) > 50.0) worst = std::max (worst, levelAt (y, fa) - fund);
        }
        std::printf ("15 kHz -3 dBFS, input %+g dB: largest alias below 20 kHz %.1f dBc\n", in, worst);
        if (in <= 0.0) CHECK (worst < -90.0);
    }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.effect = 0.8; p.curve = 0.3; p.inputDb = 4.0;
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.6 * std::sin (twoPi * 220.0 * t), 0.4 * std::sin (twoPi * 3300.0 * t) }; };
    const auto ref = run (p, 20000, g, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, g, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
