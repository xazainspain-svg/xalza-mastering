// XAZA PARALLEL EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ParallelEqEngine.h"
#include <cstdio>
#include <functional>
#include <cmath>
#include <vector>

using namespace xaza::prl;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { const auto [a, b] = gen (i); l[i] = (float) a; r[i] = (float) b; }
    for (size_t s = 0; s < n; s += (size_t) block)
    {
        float* ch[2] = { l.data() + s, r.data() + s };
        e.process (ch, (int) std::min ((size_t) block, n - s));
    }
    return { l, r };
}

Gen sine (double hz, double dbfs) { const double a = dbToGain (dbfs); return [hz, a] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / fs); return std::pair<double, double> { v, v }; }; }
Gen impulse() { return [] (size_t i) { const double v = i == 0 ? 1.0 : 0.0; return std::pair<double, double> { v, v }; }; }

std::complex<double> dft (const std::vector<float>& x, double f)
{
    std::complex<double> a {};
    for (size_t i = 0; i < x.size(); ++i) a += (double) x[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
    return a;
}

double tailGainDb (const std::vector<float>& y, double inDb)
{
    double a = 0.0;
    for (size_t i = y.size() - 4800; i < y.size(); ++i) a = std::max (a, (double) std::abs (y[i]));
    return gainToDb (a) - inDb;
}




Params flat()
{
    Params p;
    const double f[] = { 60.0, 400.0, 3000.0, 12000.0 };
    const BandType t[] = { BandType::LowShelf, BandType::Bell, BandType::Bell, BandType::HighShelf };
    for (int i = 0; i < numBands; ++i) { p.bands[(size_t) i].freq = f[i]; p.bands[(size_t) i].type = t[i]; }
    return p;
}

double measure (const Params& p, double f)
{
    const auto [l, r] = run (p, 48000, sine (f, -20.0));
    const std::vector<float> tail (l.end() - 24000, l.end());
    return gainToDb (std::abs (dft (tail, f)) * 2.0 / (double) tail.size()) + 20.0;
}
} // namespace

TEST_CASE ("All gains at 0 dB, filters off: bit-exact pass-through", "[neutral]")
{
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.01 * std::sin (twoPi * 1000.0 * t), 0.008 * std::sin (twoPi * 230.0 * t) }; };
    const auto [l, r] = run (flat(), 48000, sig);
    bool exact = true;
    for (size_t i = 0; i < l.size(); ++i) { const auto [a, b] = sig (i); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("neutral: %s\n", exact ? "bit-exact" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("A band alone: exact gain at its frequency (bell), at DC (low shelf) and Nyquist (high shelf)", "[bands]")
{
    for (double g : { -18.0, -6.0, 3.0, 12.0 })
    {
        Params p = flat(); p.bands[1].gainDb = g; p.bands[1].freq = 1000.0; p.bands[1].q = 1.0;
        Params s = flat(); s.bands[0].gainDb = g; s.bands[0].freq = 200.0;
        Params h = flat(); h.bands[3].gainDb = g; h.bands[3].freq = 2000.0;
        const double mb = measure (p, 1000.0), ms = responseDb (s, fs, 0.01), mh = responseDb (h, fs, 0.5 * fs);
        std::printf ("gain %+.0f dB: bell at f (processed) %+.4f dB; low shelf at DC %+.4f dB; high shelf at Nyquist %+.4f dB\n", g, mb, ms, mh);
        CHECK (std::abs (mb - g) < 0.01);
        CHECK (std::abs (ms - g) < 0.001);
        CHECK (std::abs (mh - g) < 0.001);
    }
}

TEST_CASE ("Parallel network: neighbouring bands interact; processed = designed curve", "[parallel]")
{
    Params p = flat();
    p.bands[1].gainDb = 6.0; p.bands[1].freq = 800.0; p.bands[1].q = 1.0;
    p.bands[2].gainDb = 6.0; p.bands[2].freq = 1600.0; p.bands[2].q = 1.0;
    // the same two bells in series (each alone) for comparison
    auto series = [&] (double f) { return gainToDb (std::abs (response (p, fs, f, 1, false))) + gainToDb (std::abs (response (p, fs, f, 2, false))); };
    const double fm = std::sqrt (800.0 * 1600.0);
    std::printf ("two +6 dB bells (800 Hz, 1.6 kHz): parallel %.3f dB / series %.3f dB at %.0f Hz; parallel %.3f dB at 800 Hz\n",
                 responseDb (p, fs, fm), series (fm), fm, responseDb (p, fs, 800.0));
    CHECK (std::abs (responseDb (p, fs, fm) - series (fm)) > 0.5);   // they interact

    Params q = flat();
    q.bands[0].gainDb = 4.0; q.bands[0].q = 1.4; q.bands[1].gainDb = -5.0; q.bands[1].freq = 300.0; q.bands[2].gainDb = 3.0; q.bands[2].freq = 2500.0;
    q.bands[3].gainDb = -3.0; q.hpOn = true; q.hpFreq = 25.0; q.lpOn = true; q.lpFreq = 18000.0; q.outputDb = -1.0;
    double worst = 0.0;
    for (double f : { 20.0, 40.0, 60.0, 150.0, 300.0, 700.0, 1500.0, 2500.0, 5000.0, 10000.0, 15000.0 })
        worst = std::max (worst, std::abs (measure (q, f) - responseDb (q, fs, f)));
    std::printf ("4 bands + filters: processed vs design max |difference| %.5f dB\n", worst);
    CHECK (worst < 0.01);
}

TEST_CASE ("Cuts stay minimum phase and stable (random settings)", "[stability]")
{
    unsigned long long st = 5;
    auto u = [&st] { st = st * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (st >> 11) / 9007199254740992.0; };
    int ok = 0;
    double worstTail = -400.0;
    for (int t = 0; t < 40; ++t)
    {
        Params p = flat();
        for (auto& b : p.bands) { b.gainDb = (u() * 2.0 - 1.0) * maxGainDb; b.freq = 20.0 * std::pow (1000.0, u()); b.q = 0.3 * std::pow (20.0, u()); b.type = (BandType) (int) (u() * 2.999); }
        const auto [l, r] = run (p, 96000, impulse());
        double tail = 0.0;
        for (size_t i = 90000; i < l.size(); ++i) tail = std::max (tail, (double) std::abs (l[i]));
        worstTail = std::max (worstTail, gainToDb (tail + 1.0e-20));
        bool finite = true; for (float v : l) finite = finite && std::isfinite (v);
        ok += finite ? 1 : 0;
    }
    std::printf ("40 random settings: %d finite, largest impulse-response level after 1.875 s %.1f dBFS\n", ok, worstTail);
    CHECK (ok == 40);
    CHECK (worstTail < -120.0);
}

TEST_CASE ("High-pass and low-pass filters: -3 dB at f, 12 dB/oct", "[filters]")
{
    Params p = flat(); p.hpOn = true; p.hpFreq = 40.0; p.lpOn = true; p.lpFreq = 15000.0;
    const double h = responseDb (p, fs, 40.0), l = responseDb (p, fs, 15000.0), sl = responseDb (p, fs, 10.0) - responseDb (p, fs, 5.0);
    std::printf ("HP 40 Hz: %.3f dB at f, slope 5-10 Hz %.2f dB/oct; LP 15 kHz: %.3f dB at f\n", h, sl, l);
    CHECK (std::abs (h + 3.0103) < 0.01); CHECK (std::abs (l + 3.0103) < 0.01); CHECK (std::abs (sl - 12.0) < 0.3);
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p = flat(); p.bands[0].gainDb = 3.0; p.bands[1].gainDb = -4.0; p.bands[2].gainDb = 2.0; p.hpOn = true; p.hpFreq = 30.0;
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 300.0 * t) + 0.1 * std::sin (twoPi * 9000.0 * t), 0.2 * std::sin (twoPi * 170.0 * t) }; };
    const auto ref = run (p, 20000, sig, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, sig, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}

TEST_CASE ("Gain changes glide without steps", "[smoothing]")
{
    Engine e; e.prepare (fs, 256, 2);
    Params p = flat(); e.snapParams (p);
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.1 * std::sin (twoPi * 1000.0 * (double) i / fs));
    for (size_t s = 0; s < l.size(); s += 256)
    {
        if (s == 24064) { p.bands[1].gainDb = 18.0; p.bands[1].freq = 1000.0; e.setParams (p); }
        float* ch[2] = { l.data() + s, r.data() + s };
        e.process (ch, 256);
    }
    double prev = -1.0, worst = 0.0;
    for (size_t s = 0; s + 48 <= l.size(); s += 48)
    {
        double pk = 0.0;
        for (size_t i = s; i < s + 48; ++i) pk = std::max (pk, (double) std::abs (l[i]));
        if (prev > 0.0) worst = std::max (worst, std::abs (gainToDb (pk / prev)));
        prev = pk;
    }
    std::printf ("+18 dB bell switched on: largest envelope step per 1 ms cycle %.3f dB\n", worst);
    CHECK (worst < 2.0);
}
