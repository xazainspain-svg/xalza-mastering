// XAZA Air Exciter - engine tests: static response vs the parallel-filter formula, dynamic back-off vs the static law,
// harmonics (off = linear exactly, level scales with the control), bit-exact neutral, mix 0, blocks, stability.
#include <catch2/catch_test_macros.hpp>
#include "AirExciterEngine.h"
#include <cstdio>
#include <random>
#include <vector>

using namespace xaza::axc;

namespace
{
constexpr double fs = 48000.0;

/** Sine in, steady-state output amplitude (dB re input) at the same frequency over the last 0.25 s. */
double sineGainDb (const Params& p, double hz, double ampDb, double seconds = 0.6, double* h2Db = nullptr)
{
    Engine e; e.prepare (fs, 2); e.snapParams (p);
    const int n = (int) (seconds * fs), a = n - (int) (0.25 * fs);
    const double amp = dbToGain (ampDb);
    std::vector<float> l ((size_t) n), r;
    for (int i = 0; i < n; ++i) l[(size_t) i] = (float) (amp * std::sin (twoPi * hz * i / fs));
    r = l;
    for (int b = 0; b < n; b += 480) { float* ch[2] = { l.data() + b, r.data() + b }; e.process (ch, std::min (480, n - b)); }
    auto comp = [&] (double f) { double c = 0, s = 0; for (int i = a; i < n; ++i) { const double w = twoPi * f * i / fs; c += l[(size_t) i] * std::cos (w); s += l[(size_t) i] * std::sin (w); } return 2 * std::sqrt (c * c + s * s) / (n - a); };
    if (h2Db) *h2Db = gainToDb (comp (2 * hz) / amp, -200.0);   // re the input level
    return gainToDb (comp (hz) / amp, -200.0);
}
} // namespace

TEST_CASE ("static response equals |1 + aM BP + aH HP| (below the sensitivity)", "[static]")
{
    double worst = 0;
    for (auto [m, h] : { std::pair { 6.0, 0.0 }, std::pair { 0.0, 8.0 }, std::pair { 4.0, 10.0 } })
    {
        Params p; p.midAirDb = m; p.highAirDb = h; p.sensitivityDb = 0.0; p.smooth = 1.0;
        std::printf ("[MEDIDO] mid %.0f dB @5 kHz, high %.0f dB @10 kHz:", m, h);
        for (double hz : { 100.0, 1000.0, 3000.0, 5000.0, 8000.0, 12000.0, 16000.0 })
        {
            const double got = sineGainDb (p, hz, -40.0), want = responseDb (p, { m, h }, hz, fs);
            std::printf (" %.0f Hz %+.2f (%+.2f)", hz, got, want);
            worst = std::max (worst, std::abs (got - want));
        }
        std::printf ("\n");
    }
    std::printf ("[MEDIDO] worst deviation from the formula %.4f dB\n", worst);
    // no dip below 0 dB anywhere for positive boosts (positive-real filters)
    double minDb = 1e9;
    for (double m : { 0.0, 6.0, 12.0 }) for (double h : { 0.0, 6.0, 12.0 }) for (int q = 0; q <= 300; ++q)
    { Params p; p.midAirDb = m; p.highAirDb = h; minDb = std::min (minDb, responseDb (p, { m, h }, 20.0 * std::pow (1100.0, q / 300.0), fs)); }
    std::printf ("[MEDIDO] lowest response 20 Hz .. 22 kHz over boosts 0/6/12 dB: %+.6f dB\n", minDb);
    CHECK (minDb > -1e-9);
    CHECK (worst < 0.01);
    Params p; p.midAirDb = 7.0; p.highAirDb = 0.0;
    CHECK (std::abs (responseDb (p, { 7.0, 0.0 }, 5000.0, fs) - 7.0) < 1e-9);
}

TEST_CASE ("dynamic back-off follows the static law", "[dynamic]")
{
    double worst = 0;
    for (double lvl : { -50.0, -36.0, -30.0, -24.0, -18.0, -12.0 })
    {
        Params p; p.midAirDb = 0.0; p.highAirDb = 8.0; p.sensitivityDb = -30.0; p.smooth = 0.75;
        // 10 kHz sine: detector (HP 4 kHz) sees almost the whole sine; RMS = peak - 3.01 dB, minus the detector filter
        const double detLvl = lvl - 3.0103 + designBiquad (FilterType::HighPass, fs, kDetHz, kHpQ).magnitudeDb (10000.0, fs);
        const double r = reductionFor (p, detLvl), want = responseDb (p, { 0.0, 8.0 * (1 - r) }, 10000.0, fs);
        const double got = sineGainDb (p, 10000.0, lvl);
        std::printf ("[MEDIDO] 10 kHz at %.0f dBFS peak (detector %.1f dBFS): gain %+.3f dB, predicted %+.3f (reduction %.0f %%)\n", lvl, detLvl, got, want, 100 * r);
        worst = std::max (worst, std::abs (got - want));
    }
    CHECK (worst < 0.1);
}

TEST_CASE ("harmonics: off is linear exactly; level scales with the control", "[harmonics]")
{
    double h50, h100, h0;
    Params p; p.midAirDb = 0.0; p.highAirDb = 0.0; p.harmonics = 0.0;
    sineGainDb (p, 4000.0, -12.0, 0.6, &h0);
    p.harmonics = 0.5; sineGainDb (p, 4000.0, -12.0, 0.6, &h50);
    p.harmonics = 1.0; sineGainDb (p, 4000.0, -12.0, 0.6, &h100);
    std::printf ("[MEDIDO] 4 kHz at -12 dBFS: 2nd harmonic %.1f dB re input (harmonics 0), %.1f (50 %%), %.1f (100 %%); 100 vs 50 %% = %+.2f dB\n", h0, h50, h100, h100 - h50);
    CHECK (h0 < -150.0);
    CHECK (h100 > -40.0);
    CHECK (std::abs ((h100 - h50) - 6.02) < 0.05);
    // low frequencies get no harmonics (3 kHz high-pass before and after the curve)
    double hl; p.harmonics = 1.0; sineGainDb (p, 200.0, -6.0, 0.6, &hl);
    std::printf ("[MEDIDO] 200 Hz at -6 dBFS, harmonics 100 %%: 2nd harmonic %.1f dB re input\n", hl);
    CHECK (hl < -60.0);
}

TEST_CASE ("neutral is bit exact; mix 0 exact; blocks identical; stable", "[safety]")
{
    std::mt19937 rng (4); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    const int n = 96000; std::vector<float> x ((size_t) n); for (auto& v : x) v = u (rng);
    auto run = [&] (Params p, int block) { Engine e; e.prepare (fs, 2); e.snapParams (p); auto l = x, r = x; for (int b = 0; b < n; b += block) { float* ch[2] = { l.data() + b, r.data() + b }; e.process (ch, std::min (block, n - b)); } return l; };
    Params z; z.midAirDb = 0; z.highAirDb = 0; z.harmonics = 0;
    Params m0; m0.midAirDb = 12; m0.highAirDb = 12; m0.harmonics = 1; m0.mix = 0;
    Params full; full.midAirDb = 12; full.highAirDb = 12; full.harmonics = 1; full.smooth = 1; full.sensitivityDb = -40; full.outputDb = 12;
    auto dz = run (z, 480), dm = run (m0, 480), a = run (full, 480), b = run (full, 37);
    double ez = 0, em = 0, eb = 0, pk = 0; bool fin = true;
    for (int i = 0; i < n; ++i) { ez = std::max (ez, (double) std::abs (dz[i] - x[i])); em = std::max (em, (double) std::abs (dm[i] - x[i])); eb = std::max (eb, (double) std::abs (a[i] - b[i])); pk = std::max (pk, (double) std::abs (a[i])); fin = fin && std::isfinite (a[i]); }
    std::printf ("[MEDIDO] neutral: max difference %.3g; mix 0: %.3g; blocks 480 vs 37: %.3g; full settings + 12 dB output on full-scale noise: peak %.2f, finite %d\n", ez, em, eb, pk, (int) fin);
    CHECK (ez == 0.0); CHECK (em == 0.0); CHECK (eb == 0.0); CHECK (fin); CHECK (pk < 40.0);
}
