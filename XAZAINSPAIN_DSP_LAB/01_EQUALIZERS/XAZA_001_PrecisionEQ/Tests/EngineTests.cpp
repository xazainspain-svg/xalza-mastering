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
    a.bands[12] = band (BandType::Bell, 3000, 0, 2); a.bands[12].dynamic = true; a.bands[12].thresholdDb = -40; a.bands[12].rangeDb = -9;
    a.bands[13] = band (BandType::HighShelf, 6000, 2, 0.7071, 1, Route::Side); a.bands[13].dynamic = true; a.bands[13].thresholdDb = -45; a.bands[13].rangeDb = 4;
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

namespace
{
/** Sine through one dynamic band; returns the output/input level ratio (dB) over the last 0.25 s. */
double dynamicGainOnTone (const Band& bd, double freq, double ampDb, double fs = 48000.0)
{
    Params p; p.bands[5] = bd;
    Engine e; e.prepare (fs, 256, 2); e.snapParams (p);
    const int n = (int) (fs * 1.5);
    const double amp = dbToGain (ampDb);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (amp * std::sin (twoPi * freq * i / fs));
    const auto in = s;
    run (e, s, 256);
    double pi = 0, po = 0;
    for (int i = n - (int) (fs / 4); i < n; ++i) { pi += (double) in.l[(size_t) i] * in.l[(size_t) i]; po += (double) s.l[(size_t) i] * s.l[(size_t) i]; }
    return powerToDb (po / pi);
}
}

TEST_CASE ("dynamic band: static gain computer is met on a steady tone")
{
    Band b = band (BandType::Bell, 2000, 0, 1);
    b.dynamic = true; b.thresholdDb = -20; b.ratio = 4; b.rangeDb = -12; b.attackMs = 5; b.releaseMs = 100;
    // -6 dBFS tone at the centre: 14 dB over, 4:1 -> 10.5 dB of cut (inside the 12 dB range)
    const double cut = dynamicGainOnTone (b, 2000, -6);
    INFO ("cut " << cut << " dB (expected -10.5)"); if (std::getenv ("XAZA_REPORT")) WARN ("cut " << cut << " dB (expected -10.5)");
    CHECK (std::abs (cut + 10.5) < 0.3);
    // range limits the cut
    b.rangeDb = -6;
    CHECK (std::abs (dynamicGainOnTone (b, 2000, -6) + 6.0) < 0.3);
    // upward (positive range): 14 dB over at 2:1 -> +7 dB, capped at +5
    b.rangeDb = 5; b.ratio = 2;
    const double boost = dynamicGainOnTone (b, 2000, -6);
    INFO ("boost " << boost); if (std::getenv ("XAZA_REPORT")) WARN ("boost " << boost << " dB (expected +5)");
    CHECK (std::abs (boost - 5.0) < 0.3);
    // a tone far outside the band does not trigger it (detector is band-limited)
    b.rangeDb = -12; b.ratio = 4;
    CHECK (std::abs (dynamicGainOnTone (b, 200, -6)) < 0.2);
}

TEST_CASE ("dynamic band below threshold is bit-identical to the static band")
{
    Params stat, dyn;
    stat.bands[2] = band (BandType::Bell, 1000, 3, 1);
    dyn = stat; dyn.bands[2].dynamic = true; dyn.bands[2].thresholdDb = -10; dyn.bands[2].rangeDb = -6;
    auto s1 = noise (24000, 0.003, 4), s2 = s1;   // about -50 dBFS
    Engine a; a.prepare (48000.0, 256, 2); a.snapParams (stat); run (a, s1, 256);
    Engine b; b.prepare (48000.0, 256, 2); b.snapParams (dyn);  run (b, s2, 256);
    CHECK (s1.l == s2.l);
    CHECK (s1.r == s2.r);
}

TEST_CASE ("dynamic band: fast gain riding does not click")
{
    // 1 kHz tone bursts alternating -40 / -6 dBFS every 100 ms, 12 dB range; fast (1/20 ms) and moderate (10/100 ms) timing
  for (double attack : { 1.0, 10.0 })
  {
    const double fs = 48000.0;
    const int n = (int) fs * 2;
    Params p; p.bands[0] = band (BandType::Bell, 1000, 0, 1);
    auto& b = p.bands[0]; b.dynamic = true; b.thresholdDb = -30; b.ratio = 10; b.rangeDb = -12; b.attackMs = attack; b.releaseMs = attack * 20.0;
    Engine e; e.prepare (fs, 128, 2); e.snapParams (p);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    double env = 0.01;
    for (int i = 0; i < n; ++i)
    {
        const double target = (i / 4800) % 2 ? 0.5 : 0.01;
        env += 0.002 * (target - env);   // ~10 ms amplitude ramp so the input itself is smooth
        s.l[(size_t) i] = s.r[(size_t) i] = (float) (env * std::sin (twoPi * 1000.0 * i / fs));
    }
    const auto in = s;
    run (e, s, 128);
    double maxStepIn = 0, maxStepOut = 0;
    for (int i = 1; i < n; ++i)
    {
        maxStepIn = std::max (maxStepIn, (double) std::abs (in.l[(size_t) i] - in.l[(size_t) i - 1]));
        maxStepOut = std::max (maxStepOut, (double) std::abs (s.l[(size_t) i] - s.l[(size_t) i - 1]));
    }
    INFO ("max step in " << maxStepIn << " out " << maxStepOut);
    CHECK (maxStepOut <= maxStepIn * 1.05);   // only cuts: never steeper than the input
    // the residual (output - input) must stay band-limited: energy above 6 kHz < -80 dB re the input
    std::vector<double> diff ((size_t) n);
    for (int i = 0; i < n; ++i) diff[(size_t) i] = (double) s.l[(size_t) i] - in.l[(size_t) i];
    // 6 kHz high-pass, 8 sections (1 kHz is > 120 dB down, so only what the processing adds above 6 kHz is measured)
    std::array<Biquad, 8> hp;
    for (auto& h : hp) h.setCoeffs (designBiquad (FilterType::HighPass, fs, 6000.0, 0.7071));
    double eHf = 0, eIn = 0;
    for (int i = 0; i < n; ++i)
    {
        double y = diff[(size_t) i];
        for (auto& h : hp) y = h.process (y);
        if (i > 4800) eHf += y * y;
        eIn += (double) in.l[(size_t) i] * in.l[(size_t) i];
    }
    const double rel = powerToDb (eHf / eIn);
    INFO ("HF residual " << rel << " dB"); if (std::getenv ("XAZA_REPORT")) WARN ("attack " << attack << " ms: HF residual " << rel << " dB re input; max step in " << maxStepIn << " out " << maxStepOut);
    CHECK (rel < -100.0);
  }
}

//============================================================================== resonance mode (1.2)
namespace
{
Band resoBand (BandType t, double f, double q, double sens, double depth, Route r = Route::Stereo)
{
    Band b = band (t, f, 0.0, q, 1, r);
    b.resonance = true; b.sensDb = sens; b.rangeDb = -depth; b.ratio = 20.0; b.attackMs = 1.0; b.releaseMs = 50.0; b.widthOct = 1.0;
    return b;
}

void resoEngine (Engine& e, double fs, const Params& p)
{
    e.prepare (fs, 512, 2);
    e.snapParams (p);
    Stereo warm { std::vector<float> (8192, 0.0f), std::vector<float> (8192, 0.0f) };
    run (e, warm, 512);   // the 5 ms switch fade and the STFT warm-up happen here
}

/** Amplitude of a sine at f over the last `len` samples (single-bin DFT, Hann). */
double toneDb (const std::vector<float>& x, double f, double fs, int len)
{
    std::complex<double> acc {};
    double ws = 0.0;
    const size_t start = x.size() - (size_t) len;
    for (int i = 0; i < len; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (twoPi * i / len);
        acc += w * (double) x[start + (size_t) i] * std::polar (1.0, -twoPi * f * (double) i / fs);
        ws += w;
    }
    return gainToDb (2.0 * std::abs (acc) / ws);
}

Stereo noisePlusTone (int n, double fs, double noiseAmp, double f, double amp, bool mono)
{
    auto s = noise (n, noiseAmp, 7);
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (amp * std::sin (twoPi * f * i / fs));
        s.l[(size_t) i] += t;
        s.r[(size_t) i] = mono ? s.l[(size_t) i] : s.r[(size_t) i] + t;
    }
    return s;
}
} // namespace

TEST_CASE ("resonance mode: latency is reported only while active and the STFT reconstructs exactly")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Params p;
        Engine off; off.prepare (fs, 512, 2); off.snapParams (p);
        CHECK (off.latency() == 0);
        p.bands[0] = resoBand (BandType::Bell, 1000.0, 1.0, 24.0, 12.0);
        Engine e; resoEngine (e, fs, p);
        const int N = e.latency();
        CHECK (N == (fs <= 50000.0 ? 1024 : 2048));
        // impulse: flat spectrum -> no excess -> gains exactly 1 -> output = input delayed by N
        Stereo s { std::vector<float> (8192, 0.0f), std::vector<float> (8192, 0.0f) };
        s.l[100] = 0.5f; s.r[100] = -0.25f;
        run (e, s, 256);
        double err = 0.0;
        for (size_t i = 0; i < s.l.size(); ++i)
        {
            const double el = (i == (size_t) (100 + N) ? 0.5 : 0.0), er = (i == (size_t) (100 + N) ? -0.25 : 0.0);
            err = std::max ({ err, std::abs (s.l[i] - el), std::abs (s.r[i] - er) });
        }
        if (std::getenv ("XAZA_REPORT")) WARN ("reso fs " << fs << " latency " << N << " max reconstruction error " << gainToDb (err, -300.0) << " dB");
        CHECK (err < 1.0e-6);
    }
}

TEST_CASE ("resonance mode pulls a resonant tone down by the depth and leaves other regions alone")
{
    const double fs = 48000.0;
    const int n = (int) (2.0 * fs), len = 16384;
    {
        Params p; p.bands[0] = resoBand (BandType::Bell, 3000.0, 0.7, 6.0, 9.0);
        Engine e; resoEngine (e, fs, p);
        auto s = noisePlusTone (n, fs, 0.05, 3000.0, 0.3, false);
        const double before = toneDb (s.l, 3000.0, fs, len);
        run (e, s, 512);
        const double change = toneDb (s.l, 3000.0, fs, len) - before;
        if (std::getenv ("XAZA_REPORT")) WARN ("reso tone in region: " << change << " dB (depth 9)");
        CHECK (change < -8.0);
        CHECK (change > -10.0);
    }
    {
        Params p; p.bands[0] = resoBand (BandType::Bell, 8000.0, 2.0, 6.0, 9.0);
        Engine e; resoEngine (e, fs, p);
        auto s = noisePlusTone (n, fs, 0.05, 300.0, 0.3, false);
        const double before = toneDb (s.l, 300.0, fs, len);
        run (e, s, 512);
        const double change = toneDb (s.l, 300.0, fs, len) - before;
        if (std::getenv ("XAZA_REPORT")) WARN ("reso tone outside region: " << change << " dB");
        CHECK (std::abs (change) < 0.05);
    }
}

TEST_CASE ("resonance mode on Side leaves a mono signal untouched (delayed only)")
{
    const double fs = 48000.0;
    Params p; p.bands[0] = resoBand (BandType::Bell, 2000.0, 0.5, 0.0, 24.0, Route::Side);
    Engine e; resoEngine (e, fs, p);
    const int N = e.latency();
    auto s = noisePlusTone (24000, fs, 0.1, 2000.0, 0.5, true);
    const auto in = s.l;
    run (e, s, 333);
    double err = 0.0;
    for (size_t i = 0; i + (size_t) N < in.size(); ++i)
        err = std::max ({ err, std::abs ((double) s.l[i + (size_t) N] - in[i]), std::abs ((double) s.r[i + (size_t) N] - in[i]) });
    CHECK (err < 1.0e-5);
}

TEST_CASE ("switching resonance mode off returns to the bit-exact zero-latency path")
{
    const double fs = 48000.0;
    Params p; p.bands[0] = resoBand (BandType::Bell, 3000.0, 0.7, 6.0, 9.0);
    Engine e; resoEngine (e, fs, p);
    auto s = noisePlusTone (24000, fs, 0.05, 3000.0, 0.3, false);
    run (e, s, 512);
    p.bands[0].resonance = false;   // band stays on as a 0 dB bell: identity
    e.setParams (p);
    CHECK (e.latency() == 0);
    auto t = noisePlusTone (48000, fs, 0.05, 3000.0, 0.3, false);
    const auto in = t;
    run (e, t, 512);
    bool exact = true;
    for (size_t i = 12000; i < t.l.size(); ++i) exact = exact && t.l[i] == in.l[i] && t.r[i] == in.r[i];
    CHECK (exact);
}

//============================================================================== harmonic tracking (1.3)
namespace
{
/** Band-limited sawtooth (additive, harmonics below 0.45 fs), phase-continuous across frequency changes. */
struct Saw
{
    double fs, phase = 0.0;
    float next (double f)
    {
        double y = 0.0;
        for (int h = 1; h * f < 0.45 * fs && h <= 40; ++h) y += std::sin (h * phase) / h;
        phase += twoPi * f / fs;
        if (phase > twoPi) phase -= twoPi;
        return (float) (0.3 * y);
    }
};
} // namespace

TEST_CASE ("pitch tracker: sawtooth pitch within 2 cents up to 440 Hz and 6 cents up to 1.2 kHz")
{
    double worst = 0.0;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (double f : { 45.0, 55.0, 110.0, 220.0, 330.0, 440.0, 880.0, 1200.0 })
        {
            PitchTracker t; t.prepare (fs);
            Saw s { fs };
            std::vector<float> x ((size_t) (0.4 * fs));
            for (auto& v : x) v = s.next (f);
            const float* ch[1] = { x.data() };
            t.process (ch, 1, (int) x.size());
            REQUIRE (t.pitchHz() > 0.0);
            const double cents = 1200.0 * std::log2 (t.pitchHz() / f);
            worst = std::max (worst, std::abs (cents));
            if (std::getenv ("XAZA_REPORT")) WARN ("fs " << fs << " f " << f << ": " << cents << " ct");
            CHECK (std::abs (cents) < (f <= 440.0 ? 2.0 : 6.0));
        }
    if (std::getenv ("XAZA_REPORT")) WARN ("pitch tracker worst error: " << worst << " cents");
}

TEST_CASE ("tracked band follows the pitch x harmonic and holds it through silence")
{
    const double fs = 48000.0;
    Params p;
    p.bands[0] = band (BandType::Bell, 1000.0, -12.0, 8.0);
    p.bands[0].track = true; p.bands[0].harmonic = 2;
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    Saw saw { fs };
    const int n = (int) (0.6 * fs), len = 16384;
    auto runTone = [&] (double f, std::vector<float>& in, std::vector<float>& out)
    {
        in.resize ((size_t) n); out.resize ((size_t) n);
        for (int i = 0; i < n; ++i) in[(size_t) i] = saw.next (f);
        out = in;
        std::vector<float> r = in;
        for (int i = 0; i < n; i += 512)
        {
            float* ch[2] = { out.data() + i, r.data() + i };
            e.process (ch, std::min (512, n - i));
        }
    };
    std::vector<float> in, out;
    for (double f0 : { 200.0, 300.0 })
    {
        runTone (f0, in, out);
        const double h2 = toneDb (out, 2 * f0, fs, len) - toneDb (in, 2 * f0, fs, len);
        const double h3 = toneDb (out, 3 * f0, fs, len) - toneDb (in, 3 * f0, fs, len);
        if (std::getenv ("XAZA_REPORT")) WARN ("tracking f0 " << f0 << ": pitch " << e.meters.pitchHz.load() << " Hz, H2 " << h2 << " dB, H3 " << h3 << " dB");
        CHECK (std::abs (e.meters.pitchHz.load() - f0) < 0.5);
        CHECK (std::abs (h2 + 12.0) < 0.5);
        CHECK (std::abs (h3) < 0.5);
    }
    // silence: the pitch is held, output finite
    std::vector<float> z ((size_t) 24000, 0.0f), z2 = z;
    float* ch[2] = { z.data(), z2.data() };
    e.process (ch, 24000);
    CHECK (std::abs (e.meters.pitchHz.load() - 300.0) < 0.5);
    for (float v : z) REQUIRE (std::isfinite (v));
}

//============================================================================== global mix / delta and resonance macros (1.5)
#include "../DSP/MixDelta.h"

TEST_CASE ("mix / delta: 100 % is bit-exact, 0 % is the dry signal, delta is wet minus dry")
{
    auto wet = noise (4096, 0.3, 11), dry = noise (4096, 0.3, 12);
    LinearSmoother mix, delta;
    mix.prepare (48000.0, 0.02, 1.0); delta.prepare (48000.0, 0.02, 0.0);
    auto w = wet.l;
    applyMixDelta (w.data(), dry.l.data(), 4096, mix, delta);
    CHECK (w == wet.l);
    mix.snap (0.0); w = wet.l;
    applyMixDelta (w.data(), dry.l.data(), 4096, mix, delta);
    CHECK (w == dry.l);
    mix.snap (1.0); delta.snap (1.0); w = wet.l;
    applyMixDelta (w.data(), dry.l.data(), 4096, mix, delta);
    double err = 0.0;
    for (size_t i = 0; i < w.size(); ++i) err = std::max (err, std::abs ((double) w[i] - ((double) wet.l[i] - dry.l[i])));
    CHECK (err < 1.0e-6);
}

TEST_CASE ("global resonance depth scales every resonance band")
{
    const double fs = 48000.0;
    for (double scale : { 0.5, 1.0 })
    {
        Params p; p.bands[0] = resoBand (BandType::Bell, 3000.0, 0.7, 6.0, 12.0);
        p.resoDepthScale = scale;
        Engine e; resoEngine (e, fs, p);
        auto s = noisePlusTone ((int) (2.0 * fs), fs, 0.05, 3000.0, 0.3, false);
        const double before = toneDb (s.l, 3000.0, fs, 16384);
        run (e, s, 512);
        const double change = toneDb (s.l, 3000.0, fs, 16384) - before;
        if (std::getenv ("XAZA_REPORT")) WARN ("global depth " << scale << ": " << change << " dB (band depth 12)");
        CHECK (std::abs (change + 12.0 * scale) < 1.0);
    }
}
