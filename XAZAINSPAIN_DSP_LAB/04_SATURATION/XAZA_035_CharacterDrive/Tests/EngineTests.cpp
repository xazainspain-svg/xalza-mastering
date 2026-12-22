// XAZA CHARACTER DRIVE - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/CharacterDriveEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::chd;

namespace
{
constexpr double fs = 48000.0;
using Gen = std::function<std::pair<double, double> (size_t)>;

std::pair<std::vector<float>, std::vector<float>> run (const Params& p, size_t n, const Gen& gen, int block = 512)
{
    Engine e; e.prepare (fs, block, 2); e.snapParams (p);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) { const auto [a, b] = gen (i); l[i] = (float) a; r[i] = (float) b; }
    for (size_t s = 0; s < n; s += (size_t) block) { float* ch[2] = { l.data() + s, r.data() + s }; e.process (ch, (int) std::min ((size_t) block, n - s)); }
    return { l, r };
}

Gen sine (double hz, double dbfs) { const double a = dbToGain (dbfs); return [=] (size_t i) { const double v = a * std::sin (twoPi * hz * (double) i / fs); return std::pair<double, double> { v, v }; }; }

double levelAt (const std::vector<float>& y, double f)
{
    const size_t n = y.size() / 2, s0 = y.size() - n;
    std::complex<double> a {}; double wsum = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = twoPi * (double) i / (double) (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a += w * (double) y[s0 + i] * std::polar (1.0, -twoPi * f / fs * (double) (s0 + i)); wsum += w;
    }
    return gainToDb (std::max (2.0 * std::abs (a) / wsum, 1.0e-15));
}

int latency() { Engine e; e.prepare (fs, 512, 2); return e.latency(); }
} // namespace

const char* nameOf (Style s) { return s == Style::Soft ? "soft " : s == Style::Hard ? "hard " : s == Style::Asym ? "asym " : "diode"; }

TEST_CASE ("Mix 0: output = input delayed by the latency, bit-exact", "[neutral]")
{
    Params p; p.driveDb = 30.0; p.style = Style::Diode; p.lowCutHz = 200.0; p.mix = 0.0;
    const int lat = latency();
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.5 * std::sin (twoPi * 997.0 * t), 0.3 * std::sin (twoPi * 131.0 * t) }; };
    const auto [l, r] = run (p, 24000, g);
    bool exact = true;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = g (i - (size_t) lat); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples @48k; mix 0: %s\n", lat, exact ? "bit-exact delayed copy" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Antiderivatives match the curves (numerical derivative)", "[curves]")
{
    double worst = 0.0;
    for (auto s : { Style::Soft, Style::Hard, Style::Asym, Style::Diode })
        for (double u = -4.0; u <= 4.0; u += 0.01)
        {
            const double h = 1.0e-5, num = (styleA (s, u + h) - styleA (s, u - h)) / (2.0 * h);
            worst = std::max (worst, std::abs (num - styleF (s, u)));
        }
    std::printf ("max |dA/du - f| over -4..4, all styles: %.2e\n", worst);
    CHECK (worst < 1.0e-6);
}

TEST_CASE ("Small-signal response = low cut * high cut * tone, every style", "[response]")
{
    double worst = 0.0;
    for (auto s : { Style::Soft, Style::Hard, Style::Asym, Style::Diode })
    {
        Params p; p.driveDb = 24.0; p.style = s; p.lowCutHz = 120.0; p.highCutHz = 8000.0; p.toneDb = 3.0;
        Params flat; flat.driveDb = 24.0; flat.style = s;
        double w = 0.0;
        for (double hz : { 40.0, 120.0, 1000.0, 3000.0, 8000.0, 14000.0 })
        {
            const auto y = run (p, 48000, sine (hz, -70.0)).first, z = run (flat, 48000, sine (hz, -70.0)).first;
            w = std::max ({ w, std::abs ((levelAt (y, hz) + 70.0) - smallSignalDb (p, fs, hz)), std::abs (levelAt (z, hz) + 70.0) });
        }
        std::printf ("%s drive +24, -70 dBFS: max deviation from the predicted response %.4f dB\n", nameOf (s), w);
        worst = std::max (worst, w);
    }
    CHECK (worst < 0.05);
}

TEST_CASE ("Soft/Hard make only odd harmonics; Asym/Diode add even", "[styles]")
{
    for (auto s : { Style::Soft, Style::Hard, Style::Asym, Style::Diode })
    {
        Params p; p.driveDb = 12.0; p.style = s;
        const auto y = run (p, 48000, sine (1000.0, -12.0)).first;
        const double f = levelAt (y, 1000.0), h2 = levelAt (y, 2000.0) - f, h3 = levelAt (y, 3000.0) - f;
        std::printf ("%s drive +12, 1 kHz -12 dBFS: H2 %.1f H3 %.1f dBc\n", nameOf (s), h2, h3);
        if (s == Style::Soft || s == Style::Hard) CHECK (h2 < -110.0); else CHECK (h2 > -40.0);
        CHECK (h3 > -40.0);
    }
}

TEST_CASE ("Distortion grows with drive", "[drive]")
{
    bool rising = true;
    for (auto s : { Style::Soft, Style::Hard, Style::Asym, Style::Diode })
    {
        double prev = -1.0e9;
        std::printf ("%s 1 kHz -18 dBFS, THD (H2..H7) for drive 0/12/24/36:", nameOf (s));
        for (double d : { 0.0, 12.0, 24.0, 36.0 })
        {
            Params p; p.driveDb = d; p.style = s;
            const auto y = run (p, 48000, sine (1000.0, -18.0)).first;
            double pw = 0.0; const double f = dbToGain (levelAt (y, 1000.0));
            for (int n = 2; n <= 7; ++n) { const double a = dbToGain (levelAt (y, 1000.0 * n)); pw += a * a; }
            const double thd = gainToDb (std::sqrt (pw) / f);
            std::printf (" %.1f", thd);
            rising = rising && thd > prev; prev = thd;
        }
        std::printf (" dB\n");
    }
    CHECK (rising);
}

TEST_CASE ("Aliasing: 15 kHz at -6 dBFS, drive +12 (checked), +24/+36 reported", "[alias]")
{
    for (auto s : { Style::Soft, Style::Hard, Style::Asym, Style::Diode })
        for (double dr : { 12.0, 24.0, 36.0 })
        {
            Params p; p.driveDb = dr; p.style = s;
            const auto y = run (p, 96000, sine (15000.0, -6.0)).first;
            const double fund = levelAt (y, 15000.0);
            double worst = -300.0;
            for (int n = 2; n <= 15; ++n)
            {
                double fa = std::fmod (n * 15000.0, 48000.0); if (fa > 24000.0) fa = 48000.0 - fa;
                if (fa > 20.0 && fa < 20000.0 && std::abs (fa - 15000.0) > 50.0) worst = std::max (worst, levelAt (y, fa) - fund);
            }
            std::printf ("%s 15 kHz, drive +%g: largest alias below 20 kHz %.1f dBc\n", nameOf (s), dr, worst);
            if (dr <= 12.0) CHECK (worst < -80.0);
        }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.driveDb = 20.0; p.style = Style::Diode; p.lowCutHz = 80.0; p.highCutHz = 9000.0; p.toneDb = -2.0; p.mix = 0.8;
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.6 * std::sin (twoPi * 220.0 * t), 0.4 * std::sin (twoPi * 3300.0 * t) }; };
    const auto ref = run (p, 20000, g, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, g, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
