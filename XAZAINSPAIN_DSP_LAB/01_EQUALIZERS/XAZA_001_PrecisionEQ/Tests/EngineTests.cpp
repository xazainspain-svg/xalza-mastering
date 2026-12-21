// XAZA PRECISION EQ - engine tests (Catch2). Pass criteria are recorded in TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/PrecisionEqEngine.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>

using namespace xaza::eq;

namespace
{
struct Stereo { std::vector<float> l, r; };

Stereo noise (int n, double amp, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> g;
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = (float) (amp * g (rng)); s.r[(size_t) i] = (float) (amp * g (rng)); }
    return s;
}

void run (Engine& e, Stereo& s, int block)
{
    const int n = (int) s.l.size();
    for (int i = 0; i < n; i += block)
    {
        const int len = std::min (block, n - i);
        float* ch[2] = { s.l.data() + i, s.r.data() + i };
        e.process (ch, len);
    }
}

Band band (BandType t, double f, double g, double q = 0.7071067811865476, int slope = 1, Route r = Route::Stereo)
{
    Band b; b.on = true; b.type = t; b.freq = f; b.gainDb = g; b.q = q; b.slope = slope; b.route = r;
    return b;
}

/** Magnitude (dB) of the measured impulse response at f (direct DFT of a long impulse response). */
double measuredDb (const std::vector<float>& ir, double f, double fs)
{
    std::complex<double> acc {};
    for (size_t i = 0; i < ir.size(); ++i) acc += (double) ir[i] * std::polar (1.0, -twoPi * f * (double) i / fs);
    return gainToDb (std::abs (acc));
}

std::vector<double> testFreqs (double fs)
{
    std::vector<double> f;
    for (double x = 20.0; x < std::min (20000.0, 0.49 * fs); x *= 1.12) f.push_back (x);
    return f;
}
} // namespace

TEST_CASE ("matched designs follow the analog prototype far better than bilinear")
{
    // max |digital - analog| over 20 Hz..20 kHz (cuts: where the analog response is above -12 dB)
    struct Case { BandType t; double f, g, q; int slope; double tol; };
    const Case cases[] = {
        { BandType::Bell, 1000, 12, 1, 1, 0.05 },   { BandType::Bell, 10000, 12, 1, 1, 0.70 },
        { BandType::Bell, 16000, 12, 1, 1, 1.30 },  { BandType::Bell, 10000, -12, 4, 1, 0.70 },
        { BandType::Bell, 16000, -6, 0.5, 1, 1.0 }, { BandType::LowShelf, 100, 9, 0.7071, 1, 0.05 },
        { BandType::HighShelf, 10000, 6, 0.7071, 1, 0.30 }, { BandType::HighShelf, 16000, -9, 0.7071, 1, 0.90 },
        { BandType::HighCut, 10000, 0, 0.7071, 3, 0.40 },   { BandType::LowCut, 5000, 0, 0.7071, 1, 0.20 },
        { BandType::Tilt, 1000, 6, 0.7071, 1, 0.10 },
    };
    for (double fs : { 44100.0, 48000.0 })
        for (const auto& c : cases)
        {
            Params p; p.bands[0] = band (c.t, c.f, c.g, c.q, c.slope);
            double err = 0.0, worstAnalog = 0.0;
            for (double f : testFreqs (fs))
            {
                // analog reference: same band designed at a very high rate (no cramping at audio frequencies)
                const double a = responseDb (p, 48.0 * fs, f);
                if ((c.t == BandType::LowCut || c.t == BandType::HighCut) && a < -12.0) continue;
                err = std::max (err, std::abs (responseDb (p, fs, f) - a));
                worstAnalog = std::max (worstAnalog, std::abs (a));
            }
            INFO ("fs " << fs << " type " << typeName (c.t) << " f " << c.f << " err " << err); if (std::getenv ("XAZA_REPORT")) WARN ("fs " << fs << " type " << typeName (c.t) << " f " << c.f << " err " << err);
            CHECK (err <= c.tol);
        }
}

TEST_CASE ("displayed curve equals the measured response of the audio path")
{
    const double fs = 48000.0;
    Params p;
    p.bands[0] = band (BandType::LowCut, 30, 0, 0.7071, 3);
    p.bands[1] = band (BandType::LowShelf, 120, 3, 0.7071);
    p.bands[2] = band (BandType::Bell, 350, -4, 1.5);
    p.bands[3] = band (BandType::Bell, 2500, 2.5, 0.8);
    p.bands[4] = band (BandType::Notch, 6000, 0, 8);
    p.bands[5] = band (BandType::HighShelf, 12000, 4, 0.7071);
    p.bands[6] = band (BandType::HighCut, 19000, 0, 0.7071, 1);
    p.bands[7] = band (BandType::Tilt, 1000, 1.5);
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    const int n = 1 << 16;
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    s.l[0] = s.r[0] = 1.0f;
    run (e, s, 512);
    double worst = 0.0;
    for (double f : testFreqs (fs))
    {
        const double shown = responseDb (p, fs, f), meas = measuredDb (s.l, f, fs);
        if (shown < -40.0) continue;   // notch bottom / cut stop band: float noise floor dominates
        worst = std::max (worst, std::abs (shown - meas));
    }
    INFO ("worst display/measurement difference " << worst << " dB"); if (std::getenv ("XAZA_REPORT")) WARN ("worst display/measurement difference " << worst << " dB");
    CHECK (worst < 0.01);
}

TEST_CASE ("neutral settings are bit-transparent")
{
    Params p;
    for (int i = 0; i < numBands; ++i) p.bands[(size_t) i] = band (i % 2 ? BandType::Bell : BandType::HighShelf, 200.0 * (i + 1), 0.0, 1.0);
    Engine e; e.prepare (48000.0, 256, 2); e.snapParams (p);
    auto s = noise (48000, 0.25, 3);
    const auto ref = s;
    run (e, s, 256);
    CHECK (s.l == ref.l);
    CHECK (s.r == ref.r);
}

TEST_CASE ("output does not depend on the host block size")
{
    Params a, b;
    a.bands[0] = band (BandType::Bell, 1000, 6, 1);
    a.bands[1] = band (BandType::LowCut, 80, 0, 0.7071, 3);
    b = a; b.bands[0].freq = 4000; b.bands[0].gainDb = -6; b.bands[2] = band (BandType::HighShelf, 8000, 3); b.outputDb = -2;
    auto render = [&] (int block, bool change)
    {
        Engine e; e.prepare (48000.0, 1024, 2); e.snapParams (a);
        auto s = noise (24000, 0.2, 9);
        for (int pos = 0; pos < 24000; pos += block)
        {
            if (change && pos >= 6144) e.setParams (b);   // 6144 is a block boundary for every size below
            float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
            e.process (ch, std::min (block, 24000 - pos));
        }
        return s.l;
    };
    const auto ref = render (512, false);
    for (int block : { 1, 7, 333, 1024 }) CHECK (render (block, false) == ref);
    const auto refC = render (1024, true);
    for (int block : { 1, 16, 64, 512 }) CHECK (render (block, true) == refC);
}

TEST_CASE ("automation and discrete switches do not click")
{
    // 1 kHz sine; every 50 ms change gain / freq / type / slope / route / on. The largest
    // sample-to-sample step must stay within the bound of a smooth signal of the same peak.
    const double fs = 48000.0;
    const int n = (int) fs * 2;
    Engine e; e.prepare (fs, 256, 2);
    Params p; p.bands[0] = band (BandType::Bell, 1000, 0, 1);
    e.snapParams (p);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (0.25 * std::sin (twoPi * 1000.0 * i / fs));
    std::mt19937 rng (5);
    std::uniform_real_distribution<double> u (0.0, 1.0);
    for (int pos = 0, step = 0; pos < n; pos += 256)
    {
        if (pos % 2400 < 256)
        {
            auto& b = p.bands[0];
            switch (step++ % 6)
            {
                case 0: b.gainDb = -12.0 + 24.0 * u (rng); break;
                case 1: b.freq = 200.0 * std::pow (50.0, u (rng)); break;
                case 2: b.type = (BandType) (int) (u (rng) * 7.0); break;
                case 3: b.slope = (int) (u (rng) * 8.0); break;
                case 4: b.route = (Route) (int) (u (rng) * 5.0); break;
                case 5: b.on = ! b.on; break;
            }
            e.setParams (p);
        }
        float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
        e.process (ch, std::min (256, n - pos));
    }
    // 1 kHz with |gain| <= +12 dB  ->  peak <= 0.25 * 4 = 1.0, max step <= 2 pi 1000 / fs * peak
    double maxStep = 0.0;
    for (int i = 1; i < n; ++i) maxStep = std::max (maxStep, (double) std::abs (s.l[(size_t) i] - s.l[(size_t) i - 1]));
    const double bound = twoPi * 1000.0 / fs * 1.0 * 1.25;
    INFO ("max step " << maxStep << " bound " << bound); if (std::getenv ("XAZA_REPORT")) WARN ("max step " << maxStep << " bound " << bound);
    CHECK (maxStep <= bound);
    CHECK (allFinite (s.l.data(), n));
}

TEST_CASE ("gain step: transition energy stays near the tone")
{
    // 0 -> +12 dB bell at 1 kHz on a 1 kHz tone. Spectrum of the transition (Blackman-Harris, 8192):
    // everything above 4 kHz must be below -100 dB re the tone.
    const double fs = 48000.0;
    const int n = 8192;
    Engine e; e.prepare (fs, 64, 2);
    Params p; p.bands[0] = band (BandType::Bell, 1000, 0, 1);
    e.snapParams (p);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (0.1 * std::sin (twoPi * 1000.0 * i / fs));
    for (int pos = 0; pos < n; pos += 64)
    {
        if (pos == 4096) { p.bands[0].gainDb = 12.0; e.setParams (p); }
        float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
        e.process (ch, 64);
    }
    const auto w = window::blackmanHarris (n);
    double tone = 0.0, worst = 0.0;
    for (double f = 1000.0; f < 23000.0; f += fs / n)
    {
        std::complex<double> acc {};
        for (int i = 0; i < n; ++i) acc += (double) s.l[(size_t) i] * w[(size_t) i] * std::polar (1.0, -twoPi * f * i / fs);
        const double m = std::abs (acc);
        if (f < 1001.0) tone = m;
        else if (f > 4000.0) worst = std::max (worst, m);
    }
    const double rel = gainToDb (worst / tone);
    INFO ("worst > 4 kHz: " << rel << " dB re tone"); if (std::getenv ("XAZA_REPORT")) WARN ("worst > 4 kHz: " << rel << " dB re tone");
    CHECK (rel < -100.0);
}

TEST_CASE ("routing: mid/side/left/right touch only their path")
{
    const double fs = 48000.0;
    auto check = [&] (Route r, const Stereo& in, bool expectL, bool expectR)
    {
        Params p; p.bands[0] = band (BandType::Bell, 1000, 9, 1, 1, r);
        Engine e; e.prepare (fs, 256, 2); e.snapParams (p);
        auto s = in;
        run (e, s, 256);
        CHECK ((s.l != in.l) == expectL);
        CHECK ((s.r != in.r) == expectR);
    };
    auto st = noise (9600, 0.2, 11);
    Stereo mono { st.l, st.l };
    Stereo side { st.l, st.l };
    for (auto& v : side.r) v = -v;
    check (Route::Left, st, true, false);
    check (Route::Right, st, false, true);
    check (Route::Side, mono, false, false);   // a centred signal has no side
    check (Route::Mid, side, false, false);    // an out-of-phase signal has no mid
    check (Route::Mid, mono, true, true);
}

TEST_CASE ("extreme settings stay stable and finite")
{
    const double fs = 44100.0;
    std::mt19937 rng (21);
    std::uniform_real_distribution<double> u (0.0, 1.0);
    for (int trial = 0; trial < 200; ++trial)
    {
        Params p;
        for (auto& b : p.bands)
            b = band ((BandType) (int) (u (rng) * 7.0), minFreq * std::pow (maxFreq / minFreq, u (rng)),
                      -30.0 + 60.0 * u (rng), 0.1 * std::pow (400.0, u (rng)), (int) (u (rng) * 8.0), (Route) (int) (u (rng) * 5.0));
        for (const auto& b : p.bands)
        {
            Sections s;
            designBand (b.type, b.slope, b.freq, b.gainDb, b.q, fs, s);
            for (int i = 0; i < s.count; ++i) REQUIRE (s.c[(size_t) i].isStable());
        }
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
        auto s = noise (4096, 0.1, (unsigned) trial);
        run (e, s, 512);
        REQUIRE (allFinite (s.l.data(), 4096));
        REQUIRE (allFinite (s.r.data(), 4096));
    }
}

TEST_CASE ("auto gain keeps pink-noise loudness within 0.5 LU")
{
    const double fs = 48000.0;
    const int n = (int) fs * 20;
    // pink-ish noise: white through a -3 dB/oct filter bank (Kellet's economy method)
    std::mt19937 rng (17);
    std::normal_distribution<double> g;
    Stereo pink { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (auto* v : { &pink.l, &pink.r })
    {
        double b0 = 0, b1 = 0, b2 = 0;
        for (auto& x : *v)
        {
            const double w = g (rng);
            b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913;
            x = (float) (0.05 * (b0 + b1 + b2 + w * 0.1848));
        }
    }
    auto lufs = [&] (const Stereo& s)
    {
        LoudnessMeter m; m.prepare (fs, 2);
        const float* ch[2] = { s.l.data(), s.r.data() };
        m.process (ch, n);
        return m.getIntegrated();
    };
    const double ref = lufs (pink);
    Params cases[3];
    cases[0].bands[0] = band (BandType::HighShelf, 3000, 6);
    cases[1].bands[0] = band (BandType::LowShelf, 150, -6); cases[1].bands[1] = band (BandType::Bell, 2500, 4, 0.7);
    cases[2].bands[0] = band (BandType::LowCut, 120, 0, 0.7071, 3); cases[2].bands[1] = band (BandType::Tilt, 1000, 4);
    for (auto& p : cases)
    {
        p.autoGain = true;
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
        auto s = pink;
        run (e, s, 512);
        const double d = lufs (s) - ref;
        INFO ("delta LUFS " << d << " (compensation " << e.meters.autoGainDb.load() << " dB)"); if (std::getenv ("XAZA_REPORT")) WARN ("delta LUFS " << d << " (compensation " << e.meters.autoGainDb.load() << " dB)");
        CHECK (std::abs (d) < 0.5);
    }
}
