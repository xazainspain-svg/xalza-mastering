// XAZA PROGRAM EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ProgramEqEngine.h"
#include <cstdio>
#include <functional>
#include <cmath>
#include <vector>

using namespace xaza::pgm;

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





double measure (const Params& p, double f)
{
    const auto [l, r] = run (p, 48000, sine (f, -20.0));
    const std::vector<float> tail (l.end() - 24000, l.end());
    return gainToDb (std::abs (dft (tail, f)) * 2.0 / (double) tail.size()) + 20.0;
}

struct Extremes { double maxDb, maxF, minDb, minF; };
Extremes extremes (const Params& p, double f0, double f1)
{
    Extremes e { -100.0, 0.0, 100.0, 0.0 };
    for (double f = f0; f <= f1; f *= 1.005)
    {
        const double v = responseDb (p, fs, f);
        if (v > e.maxDb) { e.maxDb = v; e.maxF = f; }
        if (v < e.minDb) { e.minDb = v; e.minF = f; }
    }
    return e;
}
} // namespace

TEST_CASE ("All knobs at 0: bit-exact pass-through", "[neutral]")
{
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.01 * std::sin (twoPi * 1000.0 * t), 0.008 * std::sin (twoPi * 230.0 * t) }; };
    const auto [l, r] = run (Params {}, 48000, sig);
    bool exact = true;
    for (size_t i = 0; i < l.size(); ++i) { const auto [a, b] = sig (i); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("neutral: %s\n", exact ? "bit-exact" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Knob scales: low boost / atten at DC, high boost at f", "[scales]")
{
    for (double k : { 2.0, 5.0, 10.0 })
    {
        Params b; b.lowBoost = k;
        Params a; a.lowAtten = k;
        Params h; h.highBoost = k; h.highFreq = 3;   // 8 kHz
        const double bDc = responseDb (b, fs, 0.01), aDc = responseDb (a, fs, 0.01), hF = measure (h, 8000.0);
        std::printf ("knob %.0f: low boost at DC %+.4f dB (want %+.2f); low atten at DC %+.4f dB (want %+.2f); high boost at 8 kHz (processed) %+.4f dB (want %+.2f)\n",
                     k, bDc, lowBoostPerStep * k, aDc, -lowAttenPerStep * k, hF, highBoostPerStep * k);
        CHECK (std::abs (bDc - lowBoostPerStep * k) < 0.001);
        CHECK (std::abs (aDc + lowAttenPerStep * k) < 0.001);
        CHECK (std::abs (hF - highBoostPerStep * k) < 0.01);
    }
}

TEST_CASE ("Boost and atten together on the low section: bump below, dip above", "[lowtrick]")
{
    for (int fi = 0; fi < (int) lowFreqs.size(); ++fi)
    {
        Params p; p.lowFreq = fi; p.lowBoost = 5.0; p.lowAtten = 5.0;
        const auto e = extremes (p, 5.0, 2000.0);
        std::printf ("%3.0f Hz, boost 5 + atten 5: bump %+.2f dB at %.1f Hz, dip %+.2f dB at %.1f Hz\n", lowFreqs[(size_t) fi], e.maxDb, e.maxF, e.minDb, e.minF);
        CHECK (e.maxDb > 0.5); CHECK (e.minDb < -2.5); CHECK (e.maxF < e.minF);
    }
}

TEST_CASE ("High boost bandwidth and high atten shelf", "[high]")
{
    Params s; s.highBoost = 6.0; s.highFreq = 4; s.bandwidth = 0.0;   // 10 kHz sharp
    Params w = s; w.bandwidth = 10.0;                                     // broad
    auto width = [] (const Params& p, double f0)
    {
        const double half = 0.5 * responseDb (p, fs, f0);
        double lo = f0, hi = f0;
        while (responseDb (p, fs, lo) > half) lo /= 1.002;
        while (hi < 23500.0 && responseDb (p, fs, hi) > half) hi *= 1.002;
        return std::log2 (hi / lo);
    };
    Params a; a.highAtten = 10.0; a.attenFreq = 1;   // 10 kHz
    std::printf ("high boost 9.6 dB at 10 kHz: half-gain width sharp %.2f oct, broad %.2f oct; atten 10 at 10 kHz: %.3f dB at f, %.3f dB at 20 kHz, %.3f dB at 1 kHz\n",
                 width (s, 10000.0), width (w, 10000.0), responseDb (a, fs, 10000.0), responseDb (a, fs, 20000.0), responseDb (a, fs, 1000.0));
    CHECK (width (w, 10000.0) > 2.5 * width (s, 10000.0));
    CHECK (std::abs (responseDb (a, fs, 10000.0) + 8.0) < 0.5);   // first order: about half the attenuation at f
    CHECK (responseDb (a, fs, 1000.0) > -0.6);
}

TEST_CASE ("Processed signal follows the designed curve (all sections)", "[curve]")
{
    Params p; p.lowFreq = 2; p.lowBoost = 4.0; p.lowAtten = 3.0; p.highFreq = 5; p.highBoost = 3.0; p.bandwidth = 6.0; p.attenFreq = 2; p.highAtten = 2.0; p.outputDb = -1.5;
    double worst = 0.0;
    for (double f : { 20.0, 40.0, 60.0, 120.0, 300.0, 1000.0, 3000.0, 8000.0, 12000.0, 16000.0, 20000.0 })
        worst = std::max (worst, std::abs (measure (p, f) - responseDb (p, fs, f)));
    std::printf ("processed vs design max |difference| %.5f dB\n", worst);
    CHECK (worst < 0.01);
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.lowBoost = 6.0; p.lowAtten = 4.0; p.highBoost = 4.0; p.highAtten = 3.0;
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 60.0 * t) + 0.1 * std::sin (twoPi * 9000.0 * t), 0.2 * std::sin (twoPi * 170.0 * t) }; };
    const auto ref = run (p, 20000, sig, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, sig, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}

TEST_CASE ("Stepped frequency changes glide without steps", "[smoothing]")
{
    Engine e; e.prepare (fs, 256, 2);
    Params p; p.highBoost = 10.0; p.highFreq = 0; e.snapParams (p);   // +16 dB at 3 kHz
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.05 * std::sin (twoPi * 3000.0 * (double) i / fs));
    for (size_t s = 0; s < l.size(); s += 256)
    {
        if (s == 24064) { p.highFreq = 6; e.setParams (p); }   // jump to 16 kHz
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
    std::printf ("high boost 3 kHz -> 16 kHz (+16 dB): largest envelope step per 1 ms %.3f dB\n", worst);
    CHECK (worst < 2.0);
}
