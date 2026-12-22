// XAZA HARMONIC GENERATOR - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/HarmonicGeneratorEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::hgn;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512, double rate = fs)
{
    Engine e; e.prepare (rate, block, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { const auto [a, b] = gen (i); l[i] = (float) a; r[i] = (float) b; }
    for (size_t s = 0; s < n; s += (size_t) block) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) block, n - s)); }
    return { l, r };
}

Gen sine (double hz, double dbfs, double rate = fs) { const double a = dbToGain (dbfs); return [=] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / rate); return std::pair<double, double> { v, v }; }; }

/** Amplitude (dBFS of a sine) at f over the second half, Blackman-Harris window. */
double levelAt (const std::vector<float>& y, double f, double rate = fs)
{
    const size_t n = y.size() / 2, s0 = y.size() - n;
    std::complex<double> a {}; double wsum = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = twoPi * (double) i / (double) (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a += w * (double) y[s0 + i] * std::polar (1.0, -twoPi * f / rate * (double) (s0 + i)); wsum += w;
    }
    return gainToDb (2.0 * std::abs (a) / wsum);
}
} // namespace

TEST_CASE ("All harmonics off: output = input delayed by the latency, bit-exact", "[neutral]")
{
    Params p; p.levelDb = { offDb, offDb, offDb, offDb };
    Engine e; e.prepare (fs, 512, 2);
    const int lat = e.latency();
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 997.0 * t), 0.2 * std::sin (twoPi * 131.0 * t) }; };
    const auto [l, r] = run (p, 24000, g);
    bool exact = true;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = g (i - (size_t) lat); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples @48k; all off: %s\n", lat, exact ? "bit-exact delayed copy" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("At the reference: each term alone gives its set level; mixed settings match the prediction", "[harmonics]")
{
    double worst = 0.0;
    for (double drive : { 0.0, 12.0 })
    {
        for (int h = 0; h < numHarmonics; ++h)
            for (double set : { -12.0, -30.0, -50.0 })
            {
                Params p; p.driveDb = drive; p.levelDb = { offDb, offDb, offDb, offDb }; p.levelDb[(size_t) h] = set;
                const auto y = run (p, 96000, sine (1000.0, -drive)).first;
                const double rel = levelAt (y, 1000.0 * (h + 2)) - levelAt (y, 1000.0);
                std::printf ("drive %4.1f, H%d alone %+5.1f dBc: measured %+8.3f\n", drive, h + 2, set, rel);
                worst = std::max (worst, std::abs (rel - set));
            }
        const std::array<double, numHarmonics> mixed { -20.0, -30.0, -40.0, -50.0 };
        Params p; p.driveDb = drive; p.levelDb = mixed;
        const auto y = run (p, 96000, sine (1000.0, -drive)).first;
        const auto pred = predictHarmonicsDb (mixed);
        const double fund = levelAt (y, 1000.0);
        std::printf ("drive %4.1f, set -20/-30/-40/-50: measured", drive);
        for (int h = 0; h < numHarmonics; ++h)
        {
            const double rel = levelAt (y, 1000.0 * (h + 2)) - fund;
            std::printf (" %+7.3f (pred %+7.3f)", rel, pred[(size_t) h]);
            worst = std::max (worst, std::abs (rel - pred[(size_t) h]));
        }
        std::printf ("; fundamental %+.3f dB (formula %+.3f)\n", fund + drive, gainToDb (fundamentalAtReference (solvePoly (mixed))));
        worst = std::max (worst, std::abs (fund + drive - gainToDb (fundamentalAtReference (solvePoly (mixed)))));
    }
    CHECK (worst < 0.1);
}

TEST_CASE ("Below the reference the nth term falls n dB per dB of input (n-1 dB relative to the input)", "[level]")
{
    double worst = 0.0;
    for (int h = 0; h < numHarmonics; ++h)
    {
        Params p; p.levelDb = { offDb, offDb, offDb, offDb }; p.levelDb[(size_t) h] = -20.0;
        const double f = 1000.0, fh = 1000.0 * (h + 2);
        const auto y0 = run (p, 96000, sine (f, 0.0)).first, y1 = run (p, 96000, sine (f, -10.0)).first;
        const double change = levelAt (y1, fh) - levelAt (y0, fh);
        std::printf ("H%d alone, input 10 dB lower: harmonic %+.3f dB (want %+.0f)\n", h + 2, change, -10.0 * (h + 2));
        worst = std::max (worst, std::abs (change + 10.0 * (h + 2)));
    }
    CHECK (worst < 0.05);
}

TEST_CASE ("No aliasing: 15 kHz at the reference, nothing above -100 dBc in the audio band off the harmonics", "[alias]")
{
    Params p; p.levelDb = { -20.0, -20.0, -20.0, -20.0 };
    const auto y = run (p, 96000, sine (15000.0, 0.0)).first;
    const double fund = levelAt (y, 15000.0);
    // 2nd..5th of 15 kHz are all above 24 kHz; an alias would land at |k*48000 - n*15000|
    double worst = -200.0;
    for (int n = 2; n <= 5; ++n)
        for (int k = 0; k <= 2; ++k)
        {
            const double fa = std::abs (k * 48000.0 - n * 15000.0);
            if (fa > 20.0 && fa < 23900.0) worst = std::max (worst, levelAt (y, fa) - fund);
        }
    std::printf ("15 kHz tone, all harmonics -20 dBc: largest alias %.1f dBc\n", worst);
    CHECK (worst < -100.0);
}

TEST_CASE ("Mix scales the generated signal; Side route leaves L+R untouched", "[mix-route]")
{
    Params p; p.levelDb = { -20.0, offDb, offDb, offDb };
    p.mix = 0.5;
    const auto y = run (p, 96000, sine (1000.0, 0.0)).first;
    const double h2 = levelAt (y, 2000.0) - levelAt (y, 1000.0);
    std::printf ("mix 50%%: H2 %+.2f dBc (want about -26.0)\n", h2);
    CHECK (std::abs (h2 + 26.02) < 0.1);
    Params q; q.levelDb = { -20.0, -30.0, offDb, offDb }; q.route = Route::Side;
    const Gen st = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.7 * std::sin (twoPi * 1000.0 * t), 0.2 * std::sin (twoPi * 1000.0 * t) }; };
    const auto [l, r] = run (q, 96000, st);
    Engine e; e.prepare (fs, 512, 2);
    const int lat = e.latency();
    double worstSum = 0.0;
    for (size_t i = 48000; i < l.size(); ++i) { const auto [a, b] = st (i - (size_t) lat); worstSum = std::max (worstSum, std::abs ((double) l[i] + r[i] - (a + b))); }
    std::vector<float> side (l.size());
    for (size_t i = 0; i < l.size(); ++i) side[i] = 0.5f * (l[i] - r[i]);
    std::printf ("route Side: max |(L+R) out - (L+R) in| %.2e; side H2 %+.2f dBc\n", worstSum, levelAt (side, 2000.0) - levelAt (side, 1000.0));
    CHECK (worstSum < 1.0e-6);
}

TEST_CASE ("Focus high-pass keeps low tones clean", "[focus]")
{
    Params p; p.levelDb = { -20.0, -20.0, offDb, offDb }; p.focusLowHz = 1000.0;
    const auto lo = run (p, 96000, sine (100.0, 0.0)).first, hi = run (p, 96000, sine (5000.0, 0.0)).first;
    const double l2 = levelAt (lo, 200.0) - levelAt (lo, 100.0), h2 = levelAt (hi, 10000.0) - levelAt (hi, 5000.0);
    std::printf ("focus HP 1 kHz: 100 Hz tone H2 %+.1f dBc; 5 kHz tone H2 %+.1f dBc\n", l2, h2);
    CHECK (l2 < -55.0);
    CHECK (h2 > -21.0);
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.levelDb = { -18.0, -24.0, -40.0, -45.0 }; p.driveDb = 6.0; p.focusLowHz = 80.0; p.mix = 0.8;
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.4 * std::sin (twoPi * 220.0 * t), 0.3 * std::sin (twoPi * 3300.0 * t) }; };
    const auto ref = run (p, 20000, g, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, g, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
