// XAZA MULTIBAND SATURATOR - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultibandSaturatorEngine.h"
#include <cstdio>
#include <limits>

using namespace xaza::mbsat;

namespace
{
struct Stereo { std::vector<float> l, r; };

Stereo sine (double f, double fs, int n, double ampDb)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    const double a = dbToGain (ampDb);
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (a * std::sin (twoPi * f * i / fs));
    return s;
}

/** Portable noise (same sequence on every compiler): 64-bit LCG + sum of 4 uniforms. */
Stereo noise (int n, double amp, unsigned long long seed)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i)
    {
        s.l[(size_t) i] = (float) (amp * (u() + u() + u() + u()));
        s.r[(size_t) i] = (float) (amp * (u() + u() + u() + u()));
    }
    return s;
}

Stereo run (const Params& p, Stereo in, double fs, int block = 512, int maxBlock = 512)
{
    Engine e;
    e.prepare (fs, maxBlock, 2);
    e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int n = std::min (block, (int) in.l.size() - pos);
        float* ch[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ch, n);
    }
    return in;
}

int latencyFor (double fs) { Engine e; e.prepare (fs, 512, 2); return e.latency(); }

/** Reference: the plain LR4 tree (sum of selected bands), delayed by the plugin latency. */
std::vector<float> splitterReference (const Params& p, const std::vector<float>& x, double fs, int onlyBand = -1)
{
    MultibandSplitter s;
    std::vector<double> xo;
    for (int i = 0; i < p.numBands - 1; ++i) xo.push_back (p.crossoverHz[(size_t) i]);
    s.prepare (fs, xo);
    const int lat = latencyFor (fs);
    std::vector<float> y (x.size(), 0.0f);
    double b[MultibandSplitter::maxBands];
    for (size_t i = 0; i < x.size(); ++i)
    {
        s.process (x[i], b);
        double sum = 0.0;
        for (int k = 0; k < p.numBands; ++k) if (onlyBand < 0 || k == onlyBand) sum += b[k];
        if (i + (size_t) lat < y.size()) y[i + (size_t) lat] = (float) sum;
    }
    return y;
}

Params allOff (int nb = 3)
{
    Params p; p.numBands = nb;
    for (auto& b : p.bands) b.on = false;
    return p;
}

struct Spectrum { std::vector<double> pw; int n; };
Spectrum spectrum (const std::vector<float>& y, int start, int n)
{
    Fft fft (n);
    std::vector<std::complex<double>> X ((size_t) n);
    const auto w = window::blackmanHarris (n);
    for (int i = 0; i < n; ++i) X[(size_t) i] = y[(size_t) (start + i)] * w[(size_t) i];
    fft.forward (X.data());
    Spectrum s { std::vector<double> ((size_t) n / 2), n };
    for (int k = 0; k < n / 2; ++k) s.pw[(size_t) k] = std::norm (X[(size_t) k]);
    return s;
}
double binPower (const Spectrum& s, int k) { double a = 0; for (int d = -3; d <= 3; ++d) if (k + d > 0 && k + d < s.n / 2) a += s.pw[(size_t) (k + d)]; return a; }

/** Harmonic m of bin k0 relative to the fundamental (dBc). */
double harmonicDbc (const Spectrum& s, int k0, int m) { return powerToDb (binPower (s, m * k0) / binPower (s, k0)); }

/** Strongest component that is neither the fundamental nor one of its harmonics below Nyquist (aliases), dBc. */
double worstAliasDbc (const Spectrum& s, int k0)
{
    std::vector<bool> mask ((size_t) s.n / 2, false);
    for (int m = 1; m * k0 < s.n / 2; ++m) for (int d = -6; d <= 6; ++d) if (m * k0 + d >= 0 && m * k0 + d < s.n / 2) mask[(size_t) (m * k0 + d)] = true;
    for (int d = 0; d < 6; ++d) mask[(size_t) d] = true;   // DC region
    double worst = 0.0;
    for (int k = 0; k < s.n / 2; ++k) if (! mask[(size_t) k]) worst = std::max (worst, s.pw[(size_t) k]);
    return powerToDb (worst * 7.0 / binPower (s, k0));
}
} // namespace

TEST_CASE ("bands off: output = LR4 tree (allpass) delayed by the reported latency, every oversampling factor")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int nb : { 2, 3, 4 })
            for (int os = 0; os < numFactors; ++os)
            {
                Params p = allOff (nb); p.oversamplingIndex = os;
                const Stereo in = noise (16384, 0.25, 7);
                const Stereo out = run (p, in, fs);
                const auto ref = splitterReference (p, in.l, fs);
                double err = 0.0;
                for (size_t i = 0; i < ref.size(); ++i) err = std::max (err, (double) std::abs (out.l[i] - ref[i]));
                CHECK (err < 1.0e-5);
            }
    std::printf ("[latency] %d / %d / %d samples at 44.1 / 48 / 96 kHz\n", latencyFor (44100.0), latencyFor (48000.0), latencyFor (96000.0));
}

TEST_CASE ("bands off: magnitude is flat (sum of bands is an allpass)")
{
    const double fs = 48000.0;
    const int n = 1 << 15;
    for (int nb : { 2, 3, 4 })
    {
        Params p = allOff (nb);
        Stereo in { std::vector<float> ((size_t) n, 0.0f), std::vector<float> ((size_t) n, 0.0f) };
        in.l[0] = in.r[0] = 1.0f;
        const Stereo out = run (p, in, fs);
        Fft fft (n);
        std::vector<std::complex<double>> X ((size_t) n);
        for (int i = 0; i < n; ++i) X[(size_t) i] = out.l[(size_t) i];
        fft.forward (X.data());
        double worst = 0.0;
        for (int k = (int) (20.0 * n / fs); k <= (int) (20000.0 * n / fs); ++k) worst = std::max (worst, std::abs (gainToDb (std::abs (X[(size_t) k]))));
        std::printf ("[flat] %d bands: max |dev| 20 Hz-20 kHz = %.4f dB\n", nb, worst);
        CHECK (worst < 0.01);
    }
}

TEST_CASE ("level compensation: unity small-signal gain for every character")
{
    const double fs = 48000.0;
    for (int c = 0; c < 5; ++c)
        for (double even : { 0.0, 0.6 })
        {
            Params p = allOff (3);
            p.bands[1].on = true; p.bands[1].driveDb = 24.0; p.bands[1].character = (Character) c; p.bands[1].even = even;
            const Stereo out = run (p, sine (500.0, fs, 48000, -50.0), fs);
            double s = 0; for (int i = 24000; i < 48000; ++i) s += (double) out.l[(size_t) i] * out.l[(size_t) i];
            const double db = powerToDb (s / 24000.0) - (-50.0 - 3.0103);
            std::printf ("[levelcomp] character %d even %.1f: %+.3f dB\n", c, even, db);
            CHECK (std::abs (db) < 0.1);
        }
}

TEST_CASE ("harmonics: odd only without Even, Even adds the 2nd harmonic")
{
    const double fs = 48000.0;
    const int n = 1 << 15, k0 = 70;   // ~102.5 Hz (low band)
    const double f = k0 * fs / n;
    for (double even : { 0.0, 0.5 })
    {
        Params p = allOff (3);
        p.bands[0].on = true; p.bands[0].driveDb = 12.0; p.bands[0].character = Character::Soft; p.bands[0].even = even;
        const Stereo out = run (p, sine (f, fs, 3 * n, -12.0), fs);
        const auto s = spectrum (out.l, 2 * n, n);
        const double h2 = harmonicDbc (s, k0, 2), h3 = harmonicDbc (s, k0, 3);
        std::printf ("[harmonics] even %.1f: H2 %.1f dBc, H3 %.1f dBc\n", even, h2, h3);
        CHECK (h3 > -40.0);
        if (even == 0.0) CHECK (h2 < -90.0);
        else CHECK (h2 > -40.0);
    }
}

TEST_CASE ("aliasing of a 15 kHz tone driven hard, per oversampling factor")
{
    const double fs = 48000.0;
    const int n = 1 << 15, k0 = 10240;   // 15 kHz
    const double f = k0 * fs / n;
    double prev = 0.0;
    for (int os = 0; os < numFactors; ++os)
    {
        Params p = allOff (2); p.crossoverHz[0] = 2000.0; p.oversamplingIndex = os;
        p.bands[1].on = true; p.bands[1].driveDb = 18.0; p.bands[1].character = Character::Hard;
        const Stereo out = run (p, sine (f, fs, 3 * n, -6.0), fs);
        const double a = worstAliasDbc (spectrum (out.l, 2 * n, n), k0);
        std::printf ("[alias] Hard, 15 kHz, drive 18 dB, %dx: worst alias %.1f dBc\n", factors[os], a);
        // 2x is the economy setting: a full-scale 15 kHz tone at 18 dB of hard drive folds its 5th harmonic (75 kHz)
        // to 21 kHz. Criteria are regression guards around the measured values (TEST_REPORT.md).
        CHECK (a < (os == 0 ? -20.0 : os == 1 ? -60.0 : -70.0));
        if (os > 0) CHECK (a < prev + 1.0);
        prev = a;
    }
    for (int os = 0; os < numFactors; ++os)
    {
        Params p = allOff (2); p.crossoverHz[0] = 2000.0; p.oversamplingIndex = os;
        p.bands[1].on = true; p.bands[1].driveDb = 18.0; p.bands[1].character = Character::Soft;
        const Stereo out = run (p, sine (f, fs, 3 * n, -6.0), fs);
        const double a = worstAliasDbc (spectrum (out.l, 2 * n, n), k0);
        std::printf ("[alias] Soft, 15 kHz, drive 18 dB, %dx: worst alias %.1f dBc\n", factors[os], a);
        CHECK (a < (os == 0 ? -25.0 : os == 1 ? -60.0 : -100.0));
    }
    for (int os = 0; os < numFactors; ++os)
    {   // a more typical case: 5 kHz, Soft, 12 dB
        const int k5 = 3413;
        Params p = allOff (2); p.crossoverHz[0] = 2000.0; p.oversamplingIndex = os;
        p.bands[1].on = true; p.bands[1].driveDb = 12.0; p.bands[1].character = Character::Soft;
        const Stereo out = run (p, sine (k5 * fs / n, fs, 3 * n, -6.0), fs);
        const double a = worstAliasDbc (spectrum (out.l, 2 * n, n), k5);
        std::printf ("[alias] Soft, 5 kHz, drive 12 dB, %dx: worst alias %.1f dBc\n", factors[os], a);
        CHECK (a < -60.0);
    }
}

TEST_CASE ("band isolation: driving the low band leaves a 5 kHz tone clean")
{
    const double fs = 48000.0;
    const int n = 1 << 15, k0 = 3413;   // ~5 kHz
    Params p = allOff (3);
    p.bands[0].on = true; p.bands[0].driveDb = 36.0; p.bands[0].character = Character::Hard;
    const Stereo out = run (p, sine (k0 * fs / n, fs, 3 * n, -6.0), fs);
    const auto s = spectrum (out.l, 2 * n, n);
    double h = 0; for (int m = 2; m * k0 < n / 2 - 4; ++m) h += binPower (s, m * k0);
    const double thd = powerToDb (h / binPower (s, k0));
    const double alias = worstAliasDbc (s, k0);
    std::printf ("[isolation] 5 kHz with low band at 36 dB Hard: THD %.1f dB, other components %.1f dBc\n", thd, alias);
    CHECK (thd < -100.0);
    CHECK (alias < -100.0);
}

TEST_CASE ("solo and band switch")
{
    const double fs = 48000.0;
    const Stereo in = noise (16384, 0.25, 11);
    for (int b = 0; b < 3; ++b)
    {
        Params p = allOff (3); p.bands[(size_t) b].solo = true;
        const Stereo out = run (p, in, fs);
        const auto ref = splitterReference (p, in.l, fs, b);
        double err = 0.0;
        for (size_t i = 4096; i < ref.size(); ++i) err = std::max (err, (double) std::abs (out.l[i] - ref[i]));   // after the 20 ms solo ramp
        CHECK (err < 1.0e-5);
    }
}

TEST_CASE ("block independence")
{
    const double fs = 48000.0;
    Params p; p.numBands = 4; p.crossoverHz = { 150.0, 900.0, 5000.0 };
    p.bands[0].driveDb = 12.0; p.bands[1].driveDb = 6.0; p.bands[1].character = Character::Warm; p.bands[1].even = 0.3;
    p.bands[2].driveDb = 18.0; p.bands[2].character = Character::Knee; p.bands[3].driveDb = 9.0; p.bands[3].character = Character::Hard; p.bands[3].mix = 0.5;
    p.mix = 0.8; p.outputDb = -2.0;
    const Stereo in = noise (48000, 0.2, 3);
    const Stereo a = run (p, in, fs, 512, 512), b = run (p, in, fs, 1, 512), c = run (p, in, fs, 37, 64), d = run (p, in, fs, 4096, 512);
    for (size_t i = 0; i < in.l.size(); ++i)
    {
        REQUIRE (a.l[i] == b.l[i]); REQUIRE (a.l[i] == c.l[i]); REQUIRE (a.l[i] == d.l[i]);
        REQUIRE (a.r[i] == b.r[i]); REQUIRE (a.r[i] == c.r[i]); REQUIRE (a.r[i] == d.r[i]);
    }
}

TEST_CASE ("parameter automation does not click")
{
    // click detector: peak of a 4th-order 15 kHz high-pass of the output while every parameter jumps between two
    // settings every 20 blocks (20 ms ramps). The static endpoints are almost free of >15 kHz content (110 Hz tone),
    // so the criterion is absolute: transients must stay below -80 dBFS (the input is a -12 dBFS sine).
    const double fs = 48000.0;
    const int n = 96000;
    auto hpPeak = [&] (const std::vector<float>& y, int from)
    {
        Biquad h1, h2; const auto c = designBiquad (FilterType::HighPass, fs, 15000.0, std::numbers::sqrt2 / 2.0);
        h1.setCoeffs (c); h2.setCoeffs (c);
        double pk = 0; for (int i = 0; i < (int) y.size(); ++i) { const double v = h2.process (h1.process (y[(size_t) i])); if (i >= from) pk = std::max (pk, std::abs (v)); }
        return pk;
    };
    const Stereo in = sine (110.0, fs, n, -12.0);
    Params a; a.numBands = 3; for (auto& b : a.bands) { b.character = Character::Smooth; b.driveDb = 3.0; }
    Params b = a; b.crossoverHz = { 300.0, 3000.0, 6000.0 }; for (auto& x : b.bands) { x.driveDb = 18.0; x.even = 0.4; x.mix = 0.5; x.trimDb = -6.0; }
    b.mix = 0.6; b.outputDb = -3.0;
    const double staticPk = std::max (hpPeak (run (a, in, fs).l, 4800), hpPeak (run (b, in, fs).l, 4800));

    Engine e; e.prepare (fs, 512, 2); e.snapParams (a);
    Stereo y = in;
    for (int pos = 0, k = 0; pos < n; pos += 512, ++k)
    {
        e.setParams ((k / 20) % 2 ? b : a);
        float* ch[2] = { y.l.data() + pos, y.r.data() + pos };
        e.process (ch, std::min (512, n - pos));
    }
    const double autoPk = hpPeak (y.l, 4800);
    std::printf ("[automation] 15 kHz high-pass peak: automated %.2e, static endpoints %.2e\n", autoPk, staticPk);
    CHECK (autoPk < 1.0e-4);
}

TEST_CASE ("delta, mix 0 and NaN input")
{
    const double fs = 48000.0;
    const Stereo in = noise (16384, 0.25, 5);
    {   // delta with every band off is silence
        Params p = allOff (3); p.delta = true;
        const Stereo out = run (p, in, fs);
        for (float v : out.l) REQUIRE (v == 0.0f);
    }
    {   // global mix 0 = LR4 tree only
        Params p; p.mix = 0.0; p.bands[0].driveDb = 24.0;
        const Stereo out = run (p, in, fs);
        const auto ref = splitterReference (p, in.l, fs);
        double err = 0.0; for (size_t i = 0; i < ref.size(); ++i) err = std::max (err, (double) std::abs (out.l[i] - ref[i]));
        CHECK (err < 1.0e-5);
    }
    {   // NaN / inf never reach the output
        Stereo x = in; x.l[100] = std::numeric_limits<float>::quiet_NaN(); x.r[200] = std::numeric_limits<float>::infinity();
        Params p; p.bands[0].driveDb = 24.0;
        const Stereo out = run (p, x, fs);
        for (size_t i = 0; i < out.l.size(); ++i) { REQUIRE (std::isfinite (out.l[i])); REQUIRE (std::isfinite (out.r[i])); }
    }
}
