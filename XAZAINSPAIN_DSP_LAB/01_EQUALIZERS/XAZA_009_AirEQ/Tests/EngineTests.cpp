// XAZA AIR EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/AirEqEngine.h"
#include <cstdio>
#include <functional>
#include <cmath>
#include <vector>

using namespace xaza::air;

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





double measure (const Params& p, double f, double rate = fs)
{
    Engine e; e.prepare (rate, 512, 2); e.snapParams (p);
    const size_t n = (size_t) rate;
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) (0.1 * std::sin (twoPi * f * (double) i / rate));
    for (size_t s = 0; s < n; s += 512) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) 512, n - s)); }
    // whole number of cycles in the second half
    const size_t len = (size_t) (std::floor ((double) (n / 2) * f / rate) * rate / f);
    std::complex<double> a {};
    for (size_t i = n - len; i < n; ++i) a += (double) l[i] * std::polar (1.0, -twoPi * f / rate * (double) i);
    return gainToDb (std::abs (a) * 2.0 / (double) len) + 20.0;
}

double analogAirDb (double gainDb, double fc, double f) { return airPrototype (gainDb).magnitudeDb (f / fc); }
} // namespace

TEST_CASE ("All gains at 0: bit-exact pass-through", "[neutral]")
{
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.01 * std::sin (twoPi * 1000.0 * t), 0.008 * std::sin (twoPi * 230.0 * t) }; };
    const auto [l, r] = run (Params {}, 48000, sig);
    bool exact = true;
    for (size_t i = 0; i < l.size(); ++i) { const auto [a, b] = sig (i); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("neutral: %s\n", exact ? "bit-exact" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Each bell: exact gain at its frequency, boost and cut symmetric", "[bells]")
{
    for (int b = 0; b < numBells; ++b)
        for (double g : { -10.0, -4.0, 4.0, 10.0 })
        {
            Params p; p.gainDb[(size_t) b] = g;
            const double f = bellFreqs[(size_t) b];
            const double v = b == 0 ? responseDb (p, fs, f) : measure (p, f);
            std::printf ("%6.0f Hz %+5.1f dB: %s %+.4f dB\n", f, g, b == 0 ? "designed " : "processed", v);
            CHECK (std::abs (v - g) < 0.01);
        }
}

TEST_CASE ("Air shelf follows the analog prototype within 0.6 dB up to 20 kHz at 44.1 / 48 / 96 kHz", "[air]")
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int k = 0; k < (int) airFreqs.size(); ++k)
        {
            Params p; p.airFreq = k; p.airDb = 10.0;
            double worst = 0.0;
            for (double f = 1000.0; f <= 20000.0; f *= 1.05) worst = std::max (worst, std::abs (responseDb (p, rate, f) - analogAirDb (10.0, airFreqs[(size_t) k], f)));
            std::printf ("rate %6.0f, Air %5.0f Hz +10 dB: max |digital - analog| 1-20 kHz %.3f dB; at 20 kHz %.2f dB\n", rate, airFreqs[(size_t) k], worst, responseDb (p, rate, 20000.0));
            CHECK (worst < 0.6);
        }
}

TEST_CASE ("Air only boosts and rises monotonically", "[air]")
{
    bool ok = true;
    for (int k = 0; k < (int) airFreqs.size(); ++k)
    {
        Params p; p.airFreq = k; p.airDb = airMaxDb;
        double prev = -1.0;
        for (double f = 10.0; f <= 23000.0; f *= 1.02) { const double v = responseDb (p, fs, f); ok = ok && v >= -1.0e-9 && v >= prev - 1.0e-9; prev = v; }
    }
    std::printf ("Air +15 dB, all frequencies: never below 0 dB and rising: %s\n", ok ? "yes" : "NO");
    CHECK (ok);
}

TEST_CASE ("Processed signal follows the designed curve", "[curve]")
{
    Params p; p.gainDb = { 2.0, -3.0, 1.5, -2.0, 1.0 }; p.airFreq = 3; p.airDb = 4.0; p.outputDb = -1.0;
    double worst = 0.0;
    for (double f : { 25.0, 40.0, 100.0, 160.0, 400.0, 650.0, 1500.0, 2500.0, 6000.0, 12000.0, 18000.0 })
        worst = std::max (worst, std::abs (measure (p, f) - responseDb (p, fs, f)));
    std::printf ("processed vs design max |difference| %.5f dB\n", worst);
    CHECK (worst < 0.01);
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.gainDb = { 3.0, -2.0, 1.0, 0.0, 2.0 }; p.airDb = 6.0;
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 60.0 * t) + 0.1 * std::sin (twoPi * 9000.0 * t), 0.2 * std::sin (twoPi * 170.0 * t) }; };
    const auto ref = run (p, 20000, sig, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, sig, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}

TEST_CASE ("Air frequency changes glide without steps", "[smoothing]")
{
    Engine e; e.prepare (fs, 256, 2);
    Params p; p.airDb = 15.0; p.airFreq = 5; e.snapParams (p);   // 40 kHz
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.05 * std::sin (twoPi * 8000.0 * (double) i / fs));
    for (size_t s = 0; s < l.size(); s += 256)
    {
        if (s == 24064) { p.airFreq = 0; e.setParams (p); }   // jump to 2.5 kHz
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
    std::printf ("Air +15 dB 40 kHz -> 2.5 kHz: largest envelope step per 1 ms %.3f dB\n", worst);
    CHECK (worst < 2.0);
}
