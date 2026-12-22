// XAZA TONE EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/ToneEqEngine.h"
#include <cstdio>
#include <functional>
#include <cmath>
#include <vector>

using namespace xaza::tne;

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



Params flat (bool ag = true)
{
    Params p; p.autoGain = ag;
    const double f[] = { 100.0, 400.0, 3000.0, 10000.0 };
    for (int i = 0; i < numBands; ++i) { p.bands[(size_t) i].freq = f[i]; p.bands[(size_t) i].gainDb = 0.0; }
    return p;
}

double bandDb (int idx, const Band& b, double f) { BiquadCoeffs c; return designBand (idx, b, fs, c) ? gainToDb (std::abs (c.response (f, fs))) : 0.0; }

/** Width (octaves) between the half-gain (dB) points of a bell. */
double halfGainWidth (const Band& b, int idx)
{
    const double half = 0.5 * b.gainDb;
    double lo = b.freq, hi = b.freq;
    while (lo > 10.0 && std::abs (bandDb (idx, b, lo)) > std::abs (half)) lo /= 1.001;
    while (hi < 23000.0 && std::abs (bandDb (idx, b, hi)) > std::abs (half)) hi *= 1.001;
    return std::log2 (hi / lo);
}

/** Pink noise (Paul Kellet's refined filter on white noise), both channels the same. */
std::vector<double> pink (size_t n, unsigned seed)
{
    std::vector<double> y (n);
    unsigned long long st = seed;
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (size_t i = 0; i < n; ++i)
    {
        st = st * 6364136223846793005ULL + 1442695040888963407ULL;
        const double w = ((double) (st >> 11) / 9007199254740992.0 - 0.5) * 2.0;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        y[i] = 0.02 * (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362); b6 = w * 0.115926;
    }
    // band-limit to 20 Hz - 20 kHz (8th-order high-pass and low-pass), the range the auto gain covers
    for (auto [t, f] : { std::pair<FilterType, double> { FilterType::HighPass, 20.0 }, { FilterType::LowPass, 20000.0 } })
        for (double q : { 0.5098, 0.6013, 0.9000, 2.5629 })
        {
            const auto c = designBiquad (t, fs, f, q);
            double z1 = 0.0, z2 = 0.0;
            for (auto& x : y) { const double o = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * o + z2; z2 = c.b2 * x - c.a2 * o; x = o; }
        }
    return y;
}
} // namespace

TEST_CASE ("All gains at 0 dB (auto gain on): bit-exact pass-through", "[neutral]")
{
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.01 * std::sin (twoPi * 1000.0 * t), 0.008 * std::sin (twoPi * 230.0 * t) }; };
    const auto [l, r] = run (flat(), 48000, sig);
    bool exact = true;
    for (size_t i = 0; i < l.size(); ++i) { const auto [a, b] = sig (i); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("neutral: %s\n", exact ? "bit-exact" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Processed signal follows the designed curve (all styles, auto gain off)", "[curve]")
{
    for (int st = 0; st < 3; ++st)
    {
        Params p = flat (false);
        const double g[] = { 4.0, -3.0, 2.5, -5.0 };
        for (int i = 0; i < numBands; ++i) { auto& b = p.bands[(size_t) i]; b.gainDb = g[i]; b.style = (Style) st; b.widthOct = 1.2; }
        p.bands[Low].shape = p.bands[High].shape = Shape::Shelf;
        double worst = 0.0;
        for (double f : { 30.0, 80.0, 200.0, 400.0, 1000.0, 3000.0, 6000.0, 10000.0, 15000.0 })
        {
            const auto [l, r] = run (p, 48000, sine (f, -20.0));
            const std::vector<float> tail (l.end() - 24000, l.end());
            const double meas = gainToDb (std::abs (dft (tail, f)) * 2.0 / (double) tail.size()) + 20.0;
            worst = std::max (worst, std::abs (meas - curveDb (p, fs, f)));
        }
        std::printf ("style %d: processed vs design max |difference| %.5f dB\n", st, worst);
        CHECK (worst < 0.01);
    }
}

TEST_CASE ("Styles: Broad widens small boosts, first-order shelf; Contour shelf bump", "[styles]")
{
    Band b; b.freq = 1000.0; b.widthOct = 1.0;
    double wClean[2], wBroad[2];
    int k = 0;
    for (double g : { 3.0, 12.0 })
    {
        b.gainDb = g; b.style = Style::Clean; wClean[k] = halfGainWidth (b, LowMid);
        b.style = Style::Broad; wBroad[k] = halfGainWidth (b, LowMid); ++k;
    }
    std::printf ("bell 1 oct: half-gain width +3 dB Clean %.2f / Broad %.2f oct; +12 dB Clean %.2f / Broad %.2f oct\n", wClean[0], wBroad[0], wClean[1], wBroad[1]);
    CHECK (wBroad[0] > 1.5 * wClean[0]);
    CHECK (std::abs (wBroad[1] - wClean[1]) < 0.01);

    Band s; s.shape = Shape::Shelf; s.freq = 100.0; s.gainDb = 6.0;
    s.style = Style::Broad;
    const double bf = bandDb (Low, s, 100.0), slope = bandDb (Low, s, 100.0 / 16.0) - bandDb (Low, s, 100.0 / 8.0);
    s.style = Style::Contour;
    double dip = 0.0;
    for (double f = 100.0; f < 5000.0; f *= 1.01) dip = std::min (dip, bandDb (Low, s, f));
    s.style = Style::Clean;
    double dipClean = 0.0;
    for (double f = 100.0; f < 5000.0; f *= 1.01) dipClean = std::min (dipClean, bandDb (Low, s, f));
    std::printf ("low shelf +6 dB at 100 Hz: Broad %.3f dB at f (first order); Contour lowest point above f %.3f dB, Clean %.3f dB\n", bf, dip, dipClean);
    CHECK (std::abs (bf - 3.0) < 0.05);
    CHECK (dip < -0.3);
    CHECK (dipClean > -0.01);
    (void) slope;
}

TEST_CASE ("Auto gain keeps pink-noise level", "[autogain]")
{
    const auto pn = pink (48000 * 6, 7);
    Gen sig = [&pn] (size_t i) { return std::pair<double, double> { pn[i], pn[i] }; };
    struct Case { const char* name; double g[4]; bool shelf; };
    const Case cases[] = { { "warm +4 / -2", { 4, 0, -2, 0 }, true }, { "bright +6 air", { 0, -1, 2, 6 }, true },
                           { "scoop", { 3, -6, -3, 3 }, false }, { "loud +12 all", { 12, 12, 12, 12 }, false } };
    double worst = 0.0;
    for (const auto& c : cases)
    {
        Params p = flat (true);
        for (int i = 0; i < numBands; ++i) p.bands[(size_t) i].gainDb = c.g[i];
        p.bands[Low].shape = p.bands[High].shape = c.shelf ? Shape::Shelf : Shape::Bell;
        const auto [l, r] = run (p, pn.size(), sig);
        double ei = 0.0, eo = 0.0;
        for (size_t i = 48000; i < pn.size(); ++i) { ei += pn[i] * pn[i]; eo += (double) l[i] * l[i]; }
        const double d = powerToDb (eo / ei);
        std::printf ("%-14s auto gain %+.2f dB, pink noise out - in %+.3f dB\n", c.name, autoGainDb (p, fs), d);
        worst = std::max (worst, std::abs (d));
    }
    CHECK (worst < 0.1);
}

TEST_CASE ("Routes: Mid and Side bands", "[routes]")
{
    Params p = flat (false);
    p.bands[LowMid].gainDb = -6.0; p.bands[LowMid].route = Route::Side; p.bands[LowMid].freq = 1000.0;
    p.bands[HighMid].gainDb = 4.0; p.bands[HighMid].route = Route::Mid; p.bands[HighMid].freq = 1000.0;
    Gen midOnly = sine (1000.0, -20.0);
    Gen sideOnly = [] (size_t i) { const double v = 0.1 * std::sin (twoPi * 1000.0 * (double) i / fs); return std::pair<double, double> { v, -v }; };
    auto lvl = [] (const std::vector<float>& x) { const std::vector<float> t (x.end() - 24000, x.end()); return gainToDb (std::abs (dft (t, 1000.0)) * 2.0 / 24000.0) + 20.0; };
    const auto [lm, rm] = run (p, 48000, midOnly);
    const auto [ls, rs] = run (p, 48000, sideOnly);
    std::printf ("mid input: L %.3f R %.3f dB (Mid band +4); side input: L %.3f R %.3f dB (Side band -6)\n", lvl (lm), lvl (rm), lvl (ls), lvl (rs));
    CHECK (std::abs (lvl (lm) - 4.0) < 0.01); CHECK (std::abs (lvl (rm) - 4.0) < 0.01);
    CHECK (std::abs (lvl (ls) + 6.0) < 0.01); CHECK (std::abs (lvl (rs) + 6.0) < 0.01);
}

TEST_CASE ("Output independent of the host block size (auto gain on, M/S band)", "[blocks]")
{
    Params p = flat (true);
    p.bands[Low].gainDb = 3.0; p.bands[Low].shape = Shape::Shelf; p.bands[HighMid].gainDb = -2.0; p.bands[HighMid].route = Route::Side;
    p.bands[High].gainDb = 2.0; p.bands[High].style = Style::Broad;
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 300.0 * t) + 0.1 * std::sin (twoPi * 9000.0 * t), 0.2 * std::sin (twoPi * 170.0 * t) }; };
    const auto ref = run (p, 20000, sig, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, sig, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}

TEST_CASE ("Gain changes glide without steps (auto gain follows)", "[smoothing]")
{
    Engine e; e.prepare (fs, 256, 2);
    Params p = flat (true); e.snapParams (p);
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.25 * std::sin (twoPi * 1000.0 * (double) i / fs));
    double worstStep = 0.0;
    for (size_t s = 0; s < l.size(); s += 256)
    {
        if (s == 24064) { p.bands[LowMid].gainDb = 12.0; p.bands[LowMid].freq = 1000.0; e.setParams (p); }
        float* ch[2] = { l.data() + s, r.data() + s };
        e.process (ch, 256);
    }
    // largest sample-to-sample change of the envelope (peak per 48-sample cycle)
    double prev = -1.0;
    for (size_t s = 0; s + 48 <= l.size(); s += 48)
    {
        double pk = 0.0;
        for (size_t i = s; i < s + 48; ++i) pk = std::max (pk, (double) std::abs (l[i]));
        if (prev > 0.0) worstStep = std::max (worstStep, std::abs (gainToDb (pk / prev)));
        prev = pk;
    }
    std::printf ("+12 dB bell switched on: largest envelope step per 1 ms cycle %.3f dB\n", worstStep);
    CHECK (worstStep < 1.5);
}
