// XAZA Audio Repair - engine tests. Programme: three harmonic tones with slow level movement (a stand-in for music);
// each fault (hum, clicks, clipping, noise) is added to it and the output is compared with the clean programme.
#include <catch2/catch_test_macros.hpp>
#include "AudioRepairEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::rep;

namespace
{
constexpr double fs = 48000.0;

std::vector<float> programme (double seconds, double level = 0.25)
{
    std::vector<float> x ((size_t) (seconds * fs));
    const double f[] = { 220.0, 277.18, 329.63 };
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / fs;
        double v = 0;
        for (int k = 0; k < 3; ++k)
        {
            const double env = 0.6 + 0.4 * std::sin (2 * xaza::dsp::pi * (0.3 + 0.2 * k) * t);
            for (int h = 1; h <= 6; ++h) v += env * std::sin (2 * xaza::dsp::pi * h * f[k] * t + k) / (h * 3.0);
        }
        x[i] = (float) (level * v);
    }
    return x;
}

std::vector<float> run (RepairEngine& e, std::vector<float> x, const Settings& s, int block = 480)
{
    e.reset();
    for (size_t i = 0; i < x.size(); i += (size_t) block)
    {
        float* p = x.data() + i;
        e.process (&p, 1, (int) std::min<size_t> ((size_t) block, x.size() - i), s);
    }
    x.erase (x.begin(), x.begin() + e.getLatency()); x.resize (x.size() + (size_t) e.getLatency(), 0.0f);
    return x;
}

/** error energy of y against the clean reference over [a, b) seconds, in dB relative to the reference. */
double errDb (const std::vector<float>& y, const std::vector<float>& ref, double a, double b)
{
    double e = 0, s = 1e-30;
    for (size_t i = (size_t) (a * fs); i < (size_t) (b * fs); ++i) { const double d = (double) y[i] - ref[i]; e += d * d; s += (double) ref[i] * ref[i]; }
    return e <= 0 ? -300.0 : 10 * std::log10 (e / s);
}

double toneDb (const std::vector<float>& x, double hz, double a, double b)
{
    double re = 0, im = 0; int n = 0;
    for (size_t i = (size_t) (a * fs); i < (size_t) (b * fs); ++i, ++n) { re += x[i] * std::cos (2 * xaza::dsp::pi * hz * (double) i / fs); im += x[i] * std::sin (2 * xaza::dsp::pi * hz * (double) i / fs); }
    return 20 * std::log10 (2 * std::sqrt (re * re + im * im) / n + 1e-15);
}
} // namespace

TEST_CASE ("all modules off: exact delayed input; block size independent", "[null]")
{
    const auto x = programme (3.0);
    RepairEngine e; e.prepare (fs, 1);
    const auto y = run (e, x, Settings {});
    const double n0 = errDb (y, x, 0.0, 2.5);
    Settings all; all.declip = all.declick = all.dehum = all.denoise = true; all.adaptive = true;
    RepairEngine e1, e2; e1.prepare (fs, 1); e2.prepare (fs, 1);
    const auto a = run (e1, x, all, 480), b = run (e2, x, all, 37);
    double md = 0; for (size_t i = 0; i < a.size(); ++i) md = std::max (md, (double) std::abs (a[i] - b[i]));
    std::printf ("[MEDIDO] all off: residual %.1f dB; all on, blocks 480 vs 37: max difference %.3g\n", n0, md);
    CHECK (n0 < -200.0);
    CHECK (md == 0.0);
}

TEST_CASE ("de-click removes impulses and leaves a clean programme untouched", "[declick]")
{
    const auto clean = programme (4.0);
    auto x = clean;
    std::mt19937 rng (7); std::uniform_int_distribution<int> pos ((int) (0.3 * fs), (int) (3.7 * fs)), len (1, 8);
    std::uniform_real_distribution<float> amp (-0.6f, 0.6f);
    for (int c = 0; c < 30; ++c) { const int p = pos (rng), l = len (rng); for (int k = 0; k < l; ++k) x[(size_t) (p + k)] += amp (rng) * (1.0f - (float) k / (float) l); }
    RepairEngine e; e.prepare (fs, 1);
    Settings s; s.declick = true;
    const auto y = run (e, x, s);
    const int fixed = e.clicksFixed.load();
    const double before = errDb (x, clean, 0.2, 3.8), after = errDb (y, clean, 0.2, 3.8);
    e.clicksFixed = 0;
    const auto yc = run (e, clean, s);
    const double untouched = errDb (yc, clean, 0.2, 3.8);
    std::printf ("[MEDIDO] de-click: 30 clicks, %d regions repaired; error %.1f dB -> %.1f dB; clean programme: %d repairs, residual %.1f dB\n",
                 fixed, before, after, e.clicksFixed.load(), untouched);
    CHECK (after < before - 25.0);
    CHECK (e.clicksFixed.load() == 0);
    CHECK (untouched < -200.0);
}

TEST_CASE ("de-clip redraws clipped peaks", "[declip]")
{
    const auto clean = programme (3.0, 0.4);
    float peak = 0; for (float v : clean) peak = std::max (peak, std::abs (v));
    const float clip = 0.8f * peak;
    auto x = clean; int clipped = 0;
    for (auto& v : x) if (std::abs (v) > clip) { v = std::copysign (clip, v); ++clipped; }
    RepairEngine e; e.prepare (fs, 1);
    Settings s; s.declip = true; s.clipLevelDb = (float) (20 * std::log10 (clip));
    const auto y = run (e, x, s);
    const double before = errDb (x, clean, 0.2, 2.8), after = errDb (y, clean, 0.2, 2.8);
    std::printf ("[MEDIDO] de-clip at -1.9 dB below peak (%d samples clipped, %d runs redrawn): error %.1f dB -> %.1f dB\n", clipped, e.clipsFixed.load(), before, after);
    CHECK (after < before - 10.0);
}

TEST_CASE ("de-hum removes 50 Hz and harmonics, programme kept", "[dehum]")
{
    const auto clean = programme (4.0);
    auto x = clean;
    for (size_t i = 0; i < x.size(); ++i)
    {
        double h = 0; for (int k = 1; k <= 6; ++k) h += std::sin (2 * xaza::dsp::pi * 50.0 * k * (double) i / fs + k) / k;
        x[i] += (float) (0.03 * h);
    }
    RepairEngine e; e.prepare (fs, 1);
    Settings s; s.dehum = true; s.humHz = 50.0f; s.humHarmonics = 6;
    const auto y = run (e, x, s);
    double worstHum = -300, worstTone = 0;
    for (int k = 1; k <= 6; ++k) worstHum = std::max (worstHum, toneDb (y, 50.0 * k, 1.0, 3.8) - toneDb (x, 50.0 * k, 1.0, 3.8));
    for (double f : { 220.0, 277.18, 329.63, 660.0 }) worstTone = std::max (worstTone, std::abs (toneDb (y, f, 1.0, 3.8) - toneDb (clean, f, 1.0, 3.8)));
    std::printf ("[MEDIDO] de-hum 50 Hz x6: hum change worst %.1f dB; programme tones change max %.3f dB\n", worstHum, worstTone);
    CHECK (worstHum < -30.0);
    CHECK (worstTone < 0.2);
}

TEST_CASE ("de-noise with a learned profile lowers the noise floor", "[denoise]")
{
    const double secs = 6.0;
    auto clean = programme (secs);
    for (size_t i = 0; i < (size_t) (1.5 * fs); ++i) clean[i] = 0.0f;                 // first 1.5 s: noise only
    for (size_t i = (size_t) (4.0 * fs); i < (size_t) (4.8 * fs); ++i) clean[i] = 0.0f; // a gap to measure the floor
    std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, 0.01f);           // -40 dBFS white noise
    auto x = clean; for (auto& v : x) v += nd (rng);
    RepairEngine e; e.prepare (fs, 1);
    Settings s; s.denoise = true; s.reductionDb = 20.0f;
    // learn on the noise-only part, then process the whole take with the profile
    Settings learn = s; learn.learn = true;
    { auto lx = std::vector<float> (x.begin(), x.begin() + (size_t) (1.4 * fs)); run (e, lx, learn); }
    REQUIRE (e.hasProfile());
    const auto y = run (e, x, s);
    auto rmsDb = [] (const std::vector<float>& v, double a, double b) { double q = 1e-30; size_t n = 0; for (size_t i = (size_t) (a * fs); i < (size_t) (b * fs); ++i, ++n) q += (double) v[i] * v[i]; return 10 * std::log10 (q / n); };
    const double floorBefore = rmsDb (x, 4.1, 4.7), floorAfter = rmsDb (y, 4.1, 4.7);
    double worstTone = 0;
    for (double f : { 220.0, 277.18, 329.63 }) worstTone = std::max (worstTone, std::abs (toneDb (y, f, 2.0, 3.9) - toneDb (clean, f, 2.0, 3.9)));
    std::printf ("[MEDIDO] de-noise (20 dB reduction): noise floor %.1f -> %.1f dBFS; programme tones change max %.2f dB; error vs clean %.1f -> %.1f dB\n",
                 floorBefore, floorAfter, worstTone, errDb (x, clean, 2.0, 3.9), errDb (y, clean, 2.0, 3.9));
    CHECK (floorAfter < floorBefore - 15.0);
    CHECK (worstTone < 1.0);
    CHECK (errDb (y, clean, 2.0, 3.9) < errDb (x, clean, 2.0, 3.9) - 6.0);
}

TEST_CASE ("adaptive de-noise follows the noise floor without a profile", "[denoise][adaptive]")
{
    const double secs = 8.0;
    auto clean = programme (secs);
    for (size_t i = (size_t) (6.0 * fs); i < (size_t) (6.8 * fs); ++i) clean[i] = 0.0f;
    std::mt19937 rng (9); std::normal_distribution<float> nd (0.0f, 0.01f);
    auto x = clean; for (auto& v : x) v += nd (rng);
    RepairEngine e; e.prepare (fs, 1);
    Settings s; s.denoise = true; s.adaptive = true; s.reductionDb = 20.0f;
    const auto y = run (e, x, s);
    auto rmsDb = [] (const std::vector<float>& v, double a, double b) { double q = 1e-30; size_t n = 0; for (size_t i = (size_t) (a * fs); i < (size_t) (b * fs); ++i, ++n) q += (double) v[i] * v[i]; return 10 * std::log10 (q / n); };
    double worstTone = 0;
    for (double f : { 220.0, 277.18, 329.63 }) worstTone = std::max (worstTone, std::abs (toneDb (y, f, 3.0, 5.9) - toneDb (clean, f, 3.0, 5.9)));
    const double before = rmsDb (x, 6.1, 6.7), after = rmsDb (y, 6.1, 6.7);
    std::printf ("[MEDIDO] adaptive de-noise: noise floor %.1f -> %.1f dBFS; error vs clean during music %.1f -> %.1f dB; tones change max %.2f dB\n",
                 before, after, errDb (x, clean, 3.0, 5.9), errDb (y, clean, 3.0, 5.9), worstTone);
    CHECK (after < before - 10.0);
    CHECK (errDb (y, clean, 3.0, 5.9) < errDb (x, clean, 3.0, 5.9) - 1.0);   // dense steady chord: worst case for a blind estimate
    CHECK (worstTone < 1.5);
}
