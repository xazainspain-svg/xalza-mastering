// XAZA PROTOTYPE EQ - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/PrototypeEqEngine.h"
#include <cstdio>
#include <functional>
#include <cmath>
#include <vector>

using namespace xaza::pte;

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


Params one (BandType t, double f, double g, double q, int order = 2, Proto pr = Proto::Butterworth, Route r = Route::Stereo)
{
    Params p; auto& b = p.bands[0];
    b.on = true; b.type = t; b.freq = f; b.gainDb = g; b.q = q; b.order = order; b.proto = pr; b.route = r;
    return p;
}

double bandDb (const Band& b, double f) { return gainToDb (std::abs (bandResponse (b, fs, f))); }

/** Group delay (samples) of a band from the phase slope. */
double groupDelay (const Band& b, double f)
{
    const double df = 0.5;
    const double p1 = std::arg (bandResponse (b, fs, f - df)), p2 = std::arg (bandResponse (b, fs, f + df));
    double d = p2 - p1; while (d > pi) d -= twoPi; while (d < -pi) d += twoPi;
    return -d / (twoPi * 2.0 * df) * fs;
}
} // namespace

TEST_CASE ("No active band: bit-exact pass-through", "[neutral]")
{
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.01 * std::sin (twoPi * 1000.0 * t), 0.008 * std::sin (twoPi * 230.0 * t) }; };
    Params p; p.bands[1].on = true; p.bands[1].gainDb = 0.0;   // a flat bell is skipped
    const auto [l, r] = run (p, 48000, sig);
    bool exact = true;
    for (size_t i = 0; i < l.size(); ++i) { const auto [a, b] = sig (i); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("neutral: %s\n", exact ? "bit-exact" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Cut prototypes: corner gain, slope, ripple and Linkwitz-Riley sum", "[prototypes]")
{
    const double fc = 1000.0;
    for (int n = 1; n <= 8; ++n)
    {
        Band hp; hp.on = true; hp.type = BandType::LowCut; hp.freq = fc; hp.order = n;
        Band lp = hp; lp.type = BandType::HighCut;
        hp.proto = lp.proto = Proto::Butterworth;
        const double bwC = bandDb (hp, fc), bwL = bandDb (lp, fc);
        const double slope = bandDb (hp, fc / 8.0) - bandDb (hp, fc / 16.0);
        hp.proto = lp.proto = Proto::Bessel;
        const double beC = bandDb (hp, fc), beL = bandDb (lp, fc);
        hp.proto = lp.proto = Proto::Chebyshev;
        double maxPb = -100.0, minPb = 100.0;
        for (double f = 10.0; f <= fc; f *= 1.002) { const double v = bandDb (lp, f); maxPb = std::max (maxPb, v); minPb = std::min (minPb, v); }
        const double chC = bandDb (lp, fc);
        std::printf ("order %d: Butterworth HP %.3f LP %.3f dB at fc, slope %.2f dB/oct | Bessel HP %.3f LP %.3f | Chebyshev LP passband %.3f..%.3f, at fc %.3f\n",
                     n, bwC, bwL, slope, beC, beL, minPb, maxPb, chC);
        CHECK (std::abs (bwC + 3.0103) < 0.02);  CHECK (std::abs (bwL + 3.0103) < 0.02);
        CHECK (std::abs (slope - 6.0206 * n) < 0.1 * n);
        CHECK (std::abs (beC + 3.0103) < 0.02);  CHECK (std::abs (beL + 3.0103) < 0.02);
        CHECK (maxPb < 0.01);  CHECK (minPb > -chebyRippleDb - 0.02);  CHECK (std::abs (chC + chebyRippleDb) < 0.03);
    }
    for (int n = 2; n <= 8; n += 2)
    {
        Band hp; hp.on = true; hp.type = BandType::LowCut; hp.freq = fc; hp.order = n; hp.proto = Proto::LinkwitzRiley;
        Band lp = hp; lp.type = BandType::HighCut;
        double worst = 0.0, worstF = 0.0, wide = 0.0;
        for (double f = 20.0; f <= 16000.0; f *= 1.01)
        {
            const double d = std::abs (gainToDb (std::abs (bandResponse (lp, fs, f) + (n % 4 == 2 ? -1.0 : 1.0) * bandResponse (hp, fs, f))));
            wide = std::max (wide, d);
            if (f <= 5000.0 && d > worst) { worst = d; worstF = f; }
        }
        std::printf ("Linkwitz-Riley %d: at fc %.3f dB, |LP %s HP| max deviation 20 Hz-5 kHz %.4f dB (at %.0f Hz), 20 Hz-16 kHz %.4f dB\n", n, bandDb (lp, fc), n % 4 == 2 ? "-" : "+", worst, worstF, wide);
        CHECK (std::abs (bandDb (lp, fc) + 6.0206) < 0.03);
        CHECK (wide < 0.001);
    }
}

TEST_CASE ("Bessel keeps the group delay flatter than Butterworth", "[prototypes]")
{
    for (int n : { 4, 8 })
    {
        double var[2];
        for (int k = 0; k < 2; ++k)
        {
            Band lp; lp.on = true; lp.type = BandType::HighCut; lp.freq = 2000.0; lp.order = n; lp.proto = k == 0 ? Proto::Bessel : Proto::Butterworth;
            const double g0 = groupDelay (lp, 50.0), g1 = groupDelay (lp, 1500.0);
            var[k] = std::abs (g1 - g0) / g0 * 100.0;
        }
        std::printf ("order %d, LP 2 kHz: group delay change 50 Hz -> 1.5 kHz: Bessel %.2f %%, Butterworth %.2f %%\n", n, var[0], var[1]);
        CHECK (var[0] < 0.25 * var[1]);
    }
}

TEST_CASE ("Processed signal follows the designed curve (all band types)", "[curve]")
{
    Params p;
    const BandType types[] = { BandType::LowCut, BandType::LowShelf, BandType::Bell, BandType::Bell, BandType::Notch, BandType::HighShelf, BandType::Tilt, BandType::AllPass };
    const double fr[] = { 30.0, 120.0, 400.0, 2500.0, 6000.0, 9000.0, 1000.0, 3000.0 }, gn[] = { 0, 3, -4, 2.5, 0, -2, 1.5, 0 };
    const int ord[] = { 3, 1, 2, 2, 2, 2, 2, 2 };
    const Proto pr[] = { Proto::Bessel, Proto::Butterworth, Proto::Butterworth, Proto::Butterworth, Proto::Butterworth, Proto::Butterworth, Proto::Butterworth, Proto::Butterworth };
    for (int i = 0; i < numBands; ++i) { auto& b = p.bands[(size_t) i]; b.on = true; b.type = types[i]; b.freq = fr[i]; b.gainDb = gn[i]; b.q = i == 4 ? 8.0 : 1.0; b.order = ord[i]; b.proto = pr[i]; }
    double worst = 0.0;
    for (double f : { 25.0, 60.0, 150.0, 400.0, 1000.0, 2500.0, 5000.0, 8000.0, 12000.0, 16000.0 })
    {
        const auto [l, r] = run (p, 48000, sine (f, -20.0));
        const std::vector<float> tail (l.end() - 24000, l.end());
        const double meas = gainToDb (std::abs (dft (tail, f)) * 2.0 / (double) tail.size()) + 20.0;
        worst = std::max (worst, std::abs (meas - responseDb (p, fs, f)));
    }
    std::printf ("processed vs design, 8 bands: max |difference| %.5f dB\n", worst);
    CHECK (worst < 0.01);
}

TEST_CASE ("Notch depth, all-pass magnitude, first-order shelf", "[types]")
{
    Band n; n.on = true; n.type = BandType::Notch; n.freq = 1000.0; n.q = 4.0;
    Band a = n; a.type = BandType::AllPass;
    double apWorst = 0.0;
    for (double f = 20.0; f <= 20000.0; f *= 1.05) apWorst = std::max (apWorst, std::abs (bandDb (a, f)));
    Band s; s.on = true; s.type = BandType::LowShelf; s.freq = 200.0; s.gainDb = 6.0; s.order = 1;
    const double sDc = bandDb (s, 12.0), sMid = bandDb (s, 200.0), sHf = bandDb (s, 15000.0);
    std::printf ("notch at f %.1f dB; all-pass max |dB| %.5f; 1st-order low shelf +6: 12 Hz %.3f, f %.3f, 15 kHz %.3f dB\n", bandDb (n, 1000.0), apWorst, sDc, sMid, sHf);
    CHECK (bandDb (n, 1000.0) < -60.0);
    CHECK (apWorst < 0.001);
    CHECK (std::abs (sMid - 3.0) < 0.05);  CHECK (sDc > 5.7);  CHECK (std::abs (sHf) < 0.05);
}

TEST_CASE ("Routes: Left, Right, Mid and Side act only where they should", "[routes]")
{
    struct Case { Route r; const char* name; };
    for (const auto& c : { Case { Route::Left, "Left" }, Case { Route::Right, "Right" }, Case { Route::Mid, "Mid" }, Case { Route::Side, "Side" } })
    {
        Params p = one (BandType::Bell, 1000.0, -12.0, 1.0, 2, Proto::Butterworth, c.r);
        p.bands[1] = p.bands[0]; p.bands[1].route = Route::Stereo; p.bands[1].freq = 100.0; p.bands[1].gainDb = 3.0;   // Stereo band before / after domain changes
        // left-only input and mid-only input
        Gen leftOnly = [] (size_t i) { return std::pair<double, double> { 0.1 * std::sin (twoPi * 1000.0 * (double) i / fs), 0.0 }; };
        Gen midOnly = sine (1000.0, -20.0);
        const auto [l1, r1] = run (p, 48000, leftOnly);
        const auto [l2, r2] = run (p, 48000, midOnly);
        auto lvl = [] (const std::vector<float>& x) { const std::vector<float> t (x.end() - 24000, x.end()); return gainToDb (std::abs (dft (t, 1000.0)) * 2.0 / 24000.0 + 1.0e-12); };
        const double b100 = gainToDb (std::abs (bandResponse (p.bands[1], fs, 1000.0)));
        const double eL = lvl (l1) - (-20.0) - b100, eR = lvl (r1) - (-20.0) - b100, mL = lvl (l2) + 20.0 - b100, mR = lvl (r2) + 20.0 - b100;
        std::printf ("%s band -12 dB: left-only input -> L %.3f dB, R %.1f dBFS; mid input -> L %.3f, R %.3f dB\n", c.name, eL, lvl (r1), mL, mR);
        switch (c.r)
        {
            case Route::Left:  CHECK (std::abs (eL + 12.0) < 0.01); CHECK (lvl (r1) < -200.0); CHECK (std::abs (mL + 12.0) < 0.01); CHECK (std::abs (mR) < 0.01); break;
            case Route::Right: CHECK (std::abs (eL) < 0.01); CHECK (lvl (r1) < -200.0); CHECK (std::abs (mL) < 0.01); CHECK (std::abs (mR + 12.0) < 0.01); break;
            case Route::Mid:   CHECK (std::abs (mL + 12.0) < 0.01); CHECK (std::abs (mR + 12.0) < 0.01); break;
            case Route::Side:  CHECK (std::abs (mL) < 0.01); CHECK (std::abs (mR) < 0.01); break;
            default: break;
        }
    }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p = one (BandType::HighCut, 8000.0, 0.0, 0.7, 6, Proto::Chebyshev);
    p.bands[1] = p.bands[0]; p.bands[1].type = BandType::Bell; p.bands[1].freq = 300.0; p.bands[1].gainDb = 4.0; p.bands[1].route = Route::Side;
    Gen sig = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.3 * std::sin (twoPi * 300.0 * t) + 0.1 * std::sin (twoPi * 9000.0 * t), 0.2 * std::sin (twoPi * 170.0 * t) }; };
    const auto ref = run (p, 20000, sig, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, sig, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
