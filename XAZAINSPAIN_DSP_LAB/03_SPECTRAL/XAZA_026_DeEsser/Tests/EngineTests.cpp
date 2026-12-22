// XAZA DE-ESSER - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/DeEsserEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::deess;

namespace
{
constexpr double fs = 48000.0;
struct Stereo { std::vector<float> l, r; };

/** "Voice": 220 Hz vowel-like tone (+ harmonics at 440/660) all the time; "sibilance": 6-9 kHz band-limited noise
    bursts of 80 ms every 400 ms (from 0.2 s). Levels relative to `gainDb`. */
Stereo voice (double seconds, double gainDb, bool withS = true, unsigned long long seed = 5)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    Biquad b1, b2; b1.setCoeffs (designBiquad (FilterType::BandPass, fs, 7350.0, 2.4)); b2.setCoeffs (designBiquad (FilterType::BandPass, fs, 7350.0, 2.4));
    const double g = dbToGain (gainDb);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        double v = 0.30 * std::sin (twoPi * 220.0 * t) + 0.12 * std::sin (twoPi * 440.0 * t) + 0.05 * std::sin (twoPi * 660.0 * t);
        const double noiseS = b2.process (b1.process (u() + u() + u() + u()));
        const double ph = std::fmod (t - 0.2, 0.4);
        if (withS && t >= 0.2 && ph < 0.08) v += 1.2 * noiseS;
        const double fade = t < 0.01 ? 0.5 - 0.5 * std::cos (pi * t / 0.01) : 1.0;   // 10 ms fade-in (an abrupt start is itself broadband)
        s.l[(size_t) i] = s.r[(size_t) i] = (float) (g * v * fade);
    }
    return s;
}

Stereo run (Engine& e, const Params& p, Stereo in, int block = 512)
{
    e.prepare (fs, 2); e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int len = std::min (block, (int) in.l.size() - pos);
        float* ptr[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ptr, len);
    }
    return in;
}

/** Energy (dB) of x in [a, b) after a 4th-order high-pass at 4 kHz (sibilance) or low-pass at 1 kHz (voice). */
double partDb (const std::vector<float>& x, int a, int b, bool high)
{
    Biquad f1, f2;
    const auto k = designBiquad (high ? FilterType::HighPass : FilterType::LowPass, fs, high ? 4000.0 : 1000.0);
    f1.setCoeffs (k); f2.setCoeffs (k);
    double e = 0;
    for (int i = 0; i < b; ++i) { const double y = f2.process (f1.process (x[(size_t) i])); if (i >= a) e += y * y; }
    return 10.0 * std::log10 (e / (b - a) + 1.0e-30);
}
/** Sum of energy over all bursts (k-th burst window [0.2 + 0.4k, +0.08 s)), shifted by `lat`. */
double burstsDb (const std::vector<float>& x, int lat, bool high)
{
    double e = 0;
    for (int k = 2; k < 7; ++k) { const int a = (int) ((0.2 + 0.4 * k) * fs) + lat, b = a + (int) (0.08 * fs); e += std::pow (10.0, partDb (x, a, b, high) / 10.0); }
    return 10.0 * std::log10 (e);
}
double gapsDb (const std::vector<float>& x, int lat)
{
    double e = 0;
    for (int k = 2; k < 7; ++k) { const int a = (int) ((0.2 + 0.4 * k + 0.2) * fs) + lat, b = a + (int) (0.15 * fs); e += std::pow (10.0, partDb (x, a, b, false) / 10.0); }
    return 10.0 * std::log10 (e);
}
} // namespace

TEST_CASE ("No sibilance: output identical to input (bit exact), all modes", "[neutral]")
{
    for (int m = 0; m < 3; ++m)
        for (bool la : { false, true })
        {
            Engine e; Params p; p.mode = (Mode) m; p.lookahead = la;
            const auto in = voice (2.0, -6.0, false);
            const auto out = run (e, p, in);
            const int L = e.latency();
            bool same = true; for (size_t i = (size_t) L; i < in.l.size(); ++i) same = same && out.l[i] == in.l[i - (size_t) L] && out.r[i] == in.r[i - (size_t) L];
            CHECK (same);
            CHECK (L == (la ? 96 : 0));
        }
}

TEST_CASE ("Sibilance is reduced; the voice is not (Split)", "[split]")
{
    Engine e; Params p; p.rangeDb = 12.0;
    const auto in = voice (3.0, -6.0);
    const auto out = run (e, p, in);
    const double sRed = burstsDb (out.l, 0, true) - burstsDb (in.l, 0, true);
    const double vBurst = burstsDb (out.l, 0, false) - burstsDb (in.l, 0, false);
    const double vGap = gapsDb (out.l, 0) - gapsDb (in.l, 0);
    double deepest = 0; for (int k = 0; k < History::size; ++k) deepest = std::min (deepest, (double) e.history.gainDb[(size_t) k].load());
    std::printf ("[split] sibilance %+.2f dB; voice (<1 kHz) during bursts %+.3f dB, between bursts %+.4f dB; deepest reduction %.2f dB\n", sRed, vBurst, vGap, deepest);
    CHECK (sRed < -4.0);
    CHECK (std::abs (vBurst) < 0.2);
    CHECK (std::abs (vGap) < 0.01);
}

TEST_CASE ("Wide ducks everything during sibilance; Shelf only the highs", "[modes]")
{
    const auto in = voice (3.0, -6.0);
    Params p; p.rangeDb = 12.0;
    p.mode = Mode::Wide; Engine e1; const auto w = run (e1, p, in);
    p.mode = Mode::Shelf; Engine e2; const auto s = run (e2, p, in);
    const double wS = burstsDb (w.l, 0, true) - burstsDb (in.l, 0, true), wV = burstsDb (w.l, 0, false) - burstsDb (in.l, 0, false);
    const double sS = burstsDb (s.l, 0, true) - burstsDb (in.l, 0, true), sV = burstsDb (s.l, 0, false) - burstsDb (in.l, 0, false);
    std::printf ("[modes] Wide: sibilance %+.2f, voice %+.2f dB | Shelf: sibilance %+.2f, voice %+.3f dB\n", wS, wV, sS, sV);
    CHECK (wS < -4.0); CHECK (wV < -2.0);
    CHECK (sS < -3.0); CHECK (std::abs (sV) < 0.5);   // first-order shelf: gentler than Split/Wide on purpose
}

TEST_CASE ("Relative detection is level independent; Range is the limit", "[relative]")
{
    Params p; p.rangeDb = 6.0;
    Engine a, b;
    const auto lo = voice (3.0, -30.0), hi = voice (3.0, -6.0);
    const auto oa = run (a, p, lo), ob = run (b, p, hi);
    double worst = 0, deepest = 0;
    for (size_t i = (size_t) (0.5 * fs); i < lo.l.size(); i += 7)
    {
        if (std::abs (lo.l[i]) < 1.0e-5f) continue;
        const double ga = (double) oa.l[i] / lo.l[i], gb = (double) ob.l[i] / hi.l[i];
        (void) ga; (void) gb;
    }
    // compare the gain trajectories via the history of the two engines (same detector, different levels)
    for (int k = 0; k < History::size; ++k)
    {
        const double d = a.history.gainDb[(size_t) k].load() - b.history.gainDb[(size_t) k].load();
        worst = std::max (worst, std::abs (d));
        deepest = std::min (deepest, (double) a.history.gainDb[(size_t) k].load());
    }
    std::printf ("[relative] -30 vs -6 dBFS input: max difference of the applied reduction %.6f dB; deepest %.3f dB (range 6)\n", worst, deepest);
    CHECK (worst < 0.01);
    CHECK (deepest >= -6.0 - 1e-9);
    CHECK (deepest < -5.5);
}

TEST_CASE ("Lookahead: exact latency, the burst onset is caught", "[lookahead]")
{
    const auto in = voice (3.0, -6.0);
    Params p; p.rangeDb = 12.0;
    Engine e0; const auto o0 = run (e0, p, in);
    p.lookahead = true; Engine e1; const auto o1 = run (e1, p, in);
    const int L = e1.latency();
    // first 2 ms of each burst
    double r0 = 0, r1 = 0, ri = 0;
    for (int k = 2; k < 7; ++k)
    {
        const int a = (int) ((0.2 + 0.4 * k) * fs), b = a + 96;
        r0 += std::pow (10.0, partDb (o0.l, a, b, true) / 10.0);
        r1 += std::pow (10.0, partDb (o1.l, a + L, b + L, true) / 10.0);
        ri += std::pow (10.0, partDb (in.l, a, b, true) / 10.0);
    }
    const double d0 = 10 * std::log10 (r0 / ri), d1 = 10 * std::log10 (r1 / ri);
    const double whole = burstsDb (o1.l, L, true) - burstsDb (in.l, 0, true);
    std::printf ("[lookahead] latency %d; first 2 ms of each burst: %+.2f dB without, %+.2f dB with lookahead; whole bursts %+.2f dB\n", L, d0, d1, whole);
    CHECK (L == 96);
    CHECK (d1 < d0 - 1.0);
}

TEST_CASE ("Delta = input - output; listen; block size; NaN; mono", "[misc]")
{
    const auto in = voice (3.0, -6.0);
    Params p; p.rangeDb = 12.0;
    Engine e; const auto wet = run (e, p, in);
    p.delta = true; const auto del = run (e, p, in);
    double m = 0; for (size_t i = 0; i < in.l.size(); ++i) m = std::max (m, (double) std::abs (del.l[i] - (in.l[i] - wet.l[i])));
    std::printf ("[misc] delta vs (input - output): max error %.2e\n", m);
    CHECK (m < 1.0e-6);
    p.delta = false; p.listen = true; const auto li = run (e, p, in);
    const double lv = gapsDb (li.l, 0) - gapsDb (in.l, 0);
    std::printf ("[misc] listen: voice (<1 kHz) %+.1f dB relative to the input\n", lv);
    CHECK (lv < -20.0);   // listen = detector band: the voice is mostly gone
    p.listen = false; p.lookahead = true; p.mode = Mode::Shelf;
    const auto ref = run (e, p, in, 512);
    for (int b : { 1, 37, 4096 }) { const auto o = run (e, p, in, b); CHECK (o.l == ref.l); CHECK (o.r == ref.r); }
    auto bad = voice (0.3, -6.0); bad.l[100] = std::numeric_limits<float>::quiet_NaN(); bad.r[200] = std::numeric_limits<float>::infinity();
    const auto ob = run (e, p, bad);
    bool ok = true; for (size_t i = 0; i < ob.l.size(); ++i) ok = ok && std::isfinite (ob.l[i]) && std::isfinite (ob.r[i]);
    CHECK (ok);
    Engine mono; mono.prepare (fs, 1); mono.snapParams (Params {});
    auto v = voice (1.0, -6.0); float* ptr[1] = { v.l.data() };
    mono.process (ptr, (int) v.l.size());
    bool fin = true; for (float x : v.l) fin = fin && std::isfinite (x);
    CHECK (fin);
}
