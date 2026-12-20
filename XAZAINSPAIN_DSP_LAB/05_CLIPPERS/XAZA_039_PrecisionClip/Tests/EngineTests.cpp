// XAZA PRECISION CLIP - engine tests (Catch2). Pass criteria are recorded in TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "../DSP/PrecisionClipEngine.h"
#include <limits>
#include <random>

using namespace xaza::clip;
using Catch::Matchers::WithinAbs;

namespace
{
struct Stereo { std::vector<float> l, r; };

Stereo tone (double f, double fs, int n, double amp, double phaseR = 0.0)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
    {
        s.l[(size_t) i] = (float) (amp * std::sin (twoPi * f * i / fs));
        s.r[(size_t) i] = (float) (amp * std::sin (twoPi * f * i / fs + phaseR));
    }
    return s;
}

Stereo noise (int n, double amp, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> g;
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    // pink noise (Kellet's economy filter, -3 dB/oct like a music spectrum) with 12 dB bursts (transients)
    double p0[3] {}, p1[3] {};
    auto pink = [] (double* q, double w) { q[0] = 0.99765 * q[0] + w * 0.0990460; q[1] = 0.96300 * q[1] + w * 0.2965164; q[2] = 0.57000 * q[2] + w * 1.0526913; return (q[0] + q[1] + q[2] + w * 0.1848) * 0.25; };
    for (int i = 0; i < n; ++i)
    {
        const double burst = ((i / 3000) % 4 == 0) ? 4.0 : 1.0;
        const double a = pink (p0, g (rng)), b = pink (p1, g (rng));
        s.l[(size_t) i] = (float) (amp * burst * a);
        s.r[(size_t) i] = (float) (amp * burst * (0.7 * a + 0.3 * b));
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

int latencyOf (double fs) { Engine e; e.prepare (fs, 512, 2); return e.latency(); }

double maxTruePeakDb (const std::vector<float>& x, double fs, int skip)
{
    TruePeakDetector t; t.prepare (fs, 1, 16, 128);
    for (int i = 0; i < (int) x.size(); ++i) { if (i == skip) t.resetMax(); t.process (0, x[(size_t) i]); }
    return t.getMaxTruePeakDb();
}

/** Power (dB rel. total) of everything that is not a harmonic of the bin-centred fundamental k0. */
double aliasDb (const std::vector<float>& y, int start, int n, int k0)
{
    Fft fft (n);
    std::vector<std::complex<double>> X ((size_t) n);
    const auto w = window::blackmanHarris (n);
    for (int i = 0; i < n; ++i) X[(size_t) i] = y[(size_t) (start + i)] * w[(size_t) i];
    fft.forward (X.data());
    double alias = 0, total = 0;
    for (int k = 1; k < n / 2; ++k)
    {
        const double p = std::norm (X[(size_t) k]);
        total += p;
        bool harmonic = false;
        for (int h = 1; h * k0 < n / 2 + 4; ++h) if (std::abs (k - h * k0) <= 4) harmonic = true;
        if (! harmonic) alias += p;
    }
    return powerToDb (alias / total);
}

double amplitudeAt (const std::vector<float>& x, double f, double fs, int start, int end)
{
    double ss = 0, cc = 0, sc = 0, xs = 0, xc = 0;
    for (int i = start; i < end; ++i)
    {
        const double s = std::sin (twoPi * f * i / fs), c = std::cos (twoPi * f * i / fs);
        ss += s * s; cc += c * c; sc += s * c; xs += x[(size_t) i] * s; xc += x[(size_t) i] * c;
    }
    const double det = ss * cc - sc * sc, a = (xs * cc - xc * sc) / det, b = (xc * ss - xs * sc) / det;
    return std::sqrt (a * a + b * b);
}
} // namespace

TEST_CASE ("Latency is constant and reported exactly at every rate and oversampling factor", "[latency]")
{
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (int os = 0; os < 5; ++os)
        {
            Params p; p.oversamplingIndex = os; p.curve = Curve::Hard;
            Stereo imp { std::vector<float> (4096, 0.0f), std::vector<float> (4096, 0.0f) };
            imp.l[100] = imp.r[100] = 0.25f;
            const auto out = run (p, imp, fs);
            const auto peak = std::max_element (out.l.begin(), out.l.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }) - out.l.begin();
            INFO ("fs " << fs << " os " << os);
            CHECK (peak - 100 == latencyOf (fs));
        }
}

TEST_CASE ("Transparent below the clip region (Hard / Knee)", "[transparency]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (auto curve : { Curve::Hard, Curve::Knee })
            for (int os : { 0, 2, 4 })
            {
                Params p; p.curve = curve; p.knee = 0.25; p.oversamplingIndex = os; p.ceilingDb = -0.3;
                const int n = (int) fs;
                const auto in = tone (1000.0, fs, n, dbToGain (-12.0));
                const auto out = run (p, in, fs);
                const int L = latencyOf (fs);
                double err = 0;
                for (int i = n / 2; i < n; ++i) err = std::max (err, (double) std::abs (out.l[(size_t) i] - in.l[(size_t) (i - L)]));
                INFO ("fs " << fs << " curve " << Shaper::name (curve) << " os " << os << " null " << gainToDb (err / dbToGain (-12.0)) << " dB");
                CHECK (gainToDb (err / dbToGain (-12.0)) < -80.0);
            }
}

TEST_CASE ("True-peak guard keeps the output at the ceiling (all curves, all factors, all rates)", "[ceiling]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (auto curve : { Curve::Hard, Curve::Knee, Curve::Cubic, Curve::Tanh, Curve::Sigmoid })
            for (int os : { 0, 3, 4 })
                for (double asym : { 0.0, 0.7 })
                {
                    Params p; p.curve = curve; p.oversamplingIndex = os; p.inputDb = 18.0; p.ceilingDb = -1.0; p.asymmetry = asym;
                    const auto out = run (p, noise ((int) fs, 0.25, 7), fs);
                    const double tpL = maxTruePeakDb (out.l, fs, 2000), tpR = maxTruePeakDb (out.r, fs, 2000);
                    INFO ("fs " << fs << " curve " << Shaper::name (curve) << " os " << os << " asym " << asym << " TP " << tpL << " / " << tpR);
                    CHECK (std::max (tpL, tpR) <= -1.0 + 0.05);
                }
}

TEST_CASE ("Oversampling + ADAA reduce aliasing by orders of magnitude", "[aliasing]")
{
    const double fs = 48000.0;
    const int n = 16384, k0 = 3072;                   // 9 kHz, bin centred at n = 16384
    const double f0 = k0 * fs / n;
    auto measure = [&] (int os, bool adaa)
    {
        Params p; p.curve = Curve::Hard; p.oversamplingIndex = os; p.adaa = adaa; p.inputDb = 12.0; p.ceilingDb = -1.0; p.guard = false;
        const auto out = run (p, tone (f0, fs, 3 * n, dbToGain (-6.0)), fs);
        return aliasDb (out.l, n, n, k0);
    };
    const double raw = measure (0, false), os8 = measure (3, false), os8a = measure (3, true), os16a = measure (4, true);
    INFO ("alias 1x " << raw << " | 8x " << os8 << " | 8x+ADAA " << os8a << " | 16x+ADAA " << os16a);
    CHECK (os8 < raw - 20.0);
    CHECK (os8a < os8 - 6.0);
    CHECK (os16a < -90.0);
}

TEST_CASE ("Output does not depend on the host block size", "[blocks]")
{
    Params p; p.curve = Curve::Tanh; p.inputDb = 9.0; p.asymmetry = 0.3;
    const auto in = noise (48000, 0.3, 11);
    const auto ref = run (p, in, 48000.0, 512, 2048);
    for (int block : { 16, 37, 128, 2048 })
    {
        const auto out = run (p, in, 48000.0, block, 2048);
        bool same = true;
        for (size_t i = 0; i < in.l.size(); ++i) same &= out.l[i] == ref.l[i] && out.r[i] == ref.r[i];
        INFO ("block " << block);
        CHECK (same);
    }
    // hosts that exceed the prepared block size are split internally
    const auto big = run (p, in, 48000.0, 4096, 512);
    bool same = true;
    for (size_t i = 0; i < in.l.size(); ++i) same &= big.l[i] == ref.l[i];
    CHECK (same);
}

TEST_CASE ("Delta, mix and gain match identities", "[routing]")
{
    const double fs = 48000.0;
    const auto in = noise (48000, 0.3, 5);
    Params p; p.inputDb = 6.0; p.curve = Curve::Knee; p.guard = false;
    const auto wet = run (p, in, fs);
    p.delta = true;
    const auto delta = run (p, in, fs);
    const int L = latencyOf (fs);
    double err = 0;
    for (int i = L; i < 48000; ++i) err = std::max (err, std::abs ((double) wet.l[(size_t) i] - delta.l[(size_t) i] - in.l[(size_t) (i - L)] * dbToGain (6.0)));
    CHECK (err < 1e-5);

    Params m; m.mix = 0.0; m.inputDb = 6.0; m.guard = false;
    const auto dryOnly = run (m, in, fs);
    err = 0;
    for (int i = L; i < 48000; ++i) err = std::max (err, std::abs ((double) dryOnly.l[(size_t) i] - in.l[(size_t) (i - L)] * dbToGain (6.0)));
    CHECK (err < 1e-6);

    Params g; g.inputDb = 6.0; g.gainMatch = true; g.curve = Curve::Hard;
    const auto quiet = tone (1000.0, fs, 48000, dbToGain (-30.0));
    const auto matched = run (g, quiet, fs);
    CHECK_THAT (gainToDb (amplitudeAt (matched.l, 1000.0, fs, 24000, 48000)), WithinAbs (-30.0, 0.01));
}

TEST_CASE ("Asymmetry adds even harmonics without DC", "[asymmetry]")
{
    const double fs = 48000.0;
    Params p; p.curve = Curve::Tanh; p.inputDb = 12.0; p.asymmetry = 1.0; p.guard = false;
    const auto out = run (p, tone (500.0, fs, 96000, dbToGain (-6.0)), fs);
    const double h1 = amplitudeAt (out.l, 500.0, fs, 48000, 96000), h2 = amplitudeAt (out.l, 1000.0, fs, 48000, 96000);
    double mean = 0; for (int i = 48000; i < 96000; ++i) mean += out.l[(size_t) i]; mean /= 48000;
    INFO ("H2 " << gainToDb (h2 / h1) << " dBc, DC " << gainToDb (std::abs (mean)) << " dBFS");
    CHECK (gainToDb (h2 / h1) > -40.0);
    CHECK (gainToDb (std::abs (mean)) < -70.0);
    p.asymmetry = 0.0;
    const auto sym = run (p, tone (500.0, fs, 96000, dbToGain (-6.0)), fs);
    CHECK (gainToDb (amplitudeAt (sym.l, 1000.0, fs, 48000, 96000) / h1) < -90.0);
}

TEST_CASE ("Mid/Side mode equals L/R mode on a mono signal", "[stereo]")
{
    const auto in = noise (24000, 0.3, 9);
    Stereo mono { in.l, in.l };
    Params p; p.inputDb = 9.0; p.guard = false;
    const auto lr = run (p, mono, 48000.0);
    p.stereo = StereoMode::MidSide;
    const auto ms = run (p, mono, 48000.0);
    double err = 0;
    for (size_t i = 0; i < mono.l.size(); ++i) err = std::max (err, (double) std::abs (lr.l[i] - ms.l[i]));
    CHECK (err < 1e-6);
}

TEST_CASE ("Robustness: NaN/Inf input, extreme drive, automation without clicks", "[robustness]")
{
    Params p; p.inputDb = 24.0; p.curve = Curve::Hard; p.oversamplingIndex = 4;
    auto in = noise (4800, 1.0, 3);
    in.l[100] = std::numeric_limits<float>::quiet_NaN();
    in.r[200] = std::numeric_limits<float>::infinity();
    in.l[300] = 1.0e30f;
    const auto out = run (p, in, 48000.0);
    CHECK (allFinite (out.l.data(), (int) out.l.size()));
    CHECK (allFinite (out.r.data(), (int) out.r.size()));

    // step every continuous parameter mid-signal: the sample-to-sample step during the 20 ms ramps must not exceed
    // the steady state before or after (a click would show up as a larger step)
    Engine e; e.prepare (48000.0, 256, 2);
    Params a; a.curve = Curve::Knee; a.guard = false;
    e.snapParams (a);
    const int total = 256 * 300;
    auto t = tone (220.0, 48000.0, total, dbToGain (-6.0));
    for (int pos = 0; pos < total; pos += 256)
    {
        if (pos == 256 * 100) { a.inputDb = 12.0; a.ceilingDb = -9.0; a.outputDb = 6.0; a.mix = 0.5; a.knee = 0.8; a.asymmetry = 0.5; e.setParams (a); }
        float* ch[2] = { t.l.data() + pos, t.r.data() + pos };
        e.process (ch, 256);
    }
    auto maxStep = [&] (int from, int to) { double m = 0; for (int i = from; i < to; ++i) m = std::max (m, (double) std::abs (t.l[(size_t) i] - t.l[(size_t) (i - 1)])); return m; };
    const int change = 256 * 100 + e.latency();
    const double before = maxStep (8000, change), during = maxStep (change, change + 2400), after = maxStep (change + 9600, total);
    INFO ("max step before " << before << " during " << during << " after " << after);
    CHECK (during <= 1.1 * std::max (before, after));
}
