// XAZA MULTIBAND CLIP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultibandClipEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::mbc;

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

double peakOf (const std::vector<float>& y) { double m = 0; for (size_t i = y.size() / 2; i < y.size(); ++i) m = std::max (m, (double) std::abs (y[i])); return m; }

TEST_CASE ("Antiderivative matches the knee clip", "[curves]")
{
    double worst = 0.0;
    for (double k : { 0.0, 0.15, 0.5 })
        for (double c : { 0.25, 1.0 })
            for (double u = -3.0; u <= 3.0; u += 0.0113)
            {
                const double h = 1.0e-6, d = (clipA (u + h, c, k) - clipA (u - h, c, k)) / (2 * h);
                worst = std::max (worst, std::abs (d - clipF (u, c, k)));
                REQUIRE (std::abs (clipF (u, c, k)) <= c + 1e-12);
            }
    std::printf ("[curves] worst |A' - f| = %.2e\n", worst);
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Below every ceiling: flat magnitude with gain = Input (allpass), 40 Hz - 18 kHz", "[linear]")
{
    Params p; p.inputDb = 6.0; p.driveDb = { 6, 6, 6 };
    double worst = 0.0;
    for (double f : { 40.0, 150.0, 600.0, 2500.0, 10000.0, 18000.0 })
        worst = std::max (worst, std::abs (levelAt (run (p, 48000, sine (f, -40.0)).first, f) - (-34.0)));
    std::printf ("[linear] latency %d samples @48k; worst deviation from +6 dB: %.4f dB\n", latency(), worst);
    REQUIRE (worst < 0.02);
}

TEST_CASE ("Bands are clipped independently: a clipped bass leaves a 5 kHz tone clean", "[bands]")
{
    Params p; p.driveDb = { 12, 0, 0 }; p.ceilingDb = { -12, 0, 0 }; p.finalClip = false;
    auto two = [] (size_t i) { const double t = (double) i / fs; const double v = 0.5 * std::sin (twoPi * 60.0 * t) + 0.1 * std::sin (twoPi * 5000.0 * t); return std::pair<double, double> { v, v }; };
    const auto y = run (p, 96000, two).first;
    const double h3 = levelAt (y, 180.0) - levelAt (y, 60.0);
    const double imd = std::max (levelAt (y, 5060.0), levelAt (y, 5120.0)) - levelAt (y, 5000.0);
    std::printf ("[bands] low band clipped: H3 of 60 Hz %.1f dBc, IMD around 5 kHz %.1f dBc\n", h3, imd);
    REQUIRE (h3 > -30.0);
    REQUIRE (imd < -60.0);
}

TEST_CASE ("Per-band ceiling only reduces its band", "[ceiling]")
{
    Params p; p.ceilingDb = { 0, 0, -12 }; p.finalClip = false;
    auto two = [] (size_t i) { const double t = (double) i / fs; const double v = 0.1 * std::sin (twoPi * 100.0 * t) + 0.5 * std::sin (twoPi * 6000.0 * t); return std::pair<double, double> { v, v }; };
    const auto y = run (p, 96000, two).first;
    const double lo = levelAt (y, 100.0), hf = levelAt (y, 6000.0);
    std::printf ("[ceiling] high band ceiling -12: 100 Hz %.3f dBFS (in -20.000), 6 kHz %.2f dBFS (in -6.02)\n", lo, hf);
    REQUIRE (std::abs (lo + 20.0) < 0.05);
    REQUIRE (hf < -8.0);
}

TEST_CASE ("Final clip lowers the peak of the band sum", "[final]")
{
    Params p; p.inputDb = 12.0; p.finalCeilingDb = -3.0;
    auto mus = [] (size_t i) { const double t = (double) i / fs; const double v = 0.3 * std::sin (twoPi * 80.0 * t) + 0.3 * std::sin (twoPi * 900.0 * t) + 0.2 * std::sin (twoPi * 7000.0 * t); return std::pair<double, double> { v, v }; };
    p.finalClip = false;
    const double off = gainToDb (peakOf (run (p, 48000, mus).first));
    p.finalClip = true;
    const double on = gainToDb (peakOf (run (p, 48000, mus).first));
    std::printf ("[final] input +12, three tones: sample peak final off %.2f dBFS, on (ceiling -3) %.2f dBFS\n", off, on);
    REQUIRE (on < off);
    REQUIRE (on < -3.0 + 1.5);
}

TEST_CASE ("Aliasing: 15 kHz -6 dBFS, input +12: bands only, knee 50 % (checked); final clip on and other knees reported", "[alias]")
{
    for (int fin = 0; fin < 2; ++fin)
        for (double knee : { 0.5, 0.3, 0.0 })
        {
            Params p; p.inputDb = 12.0; p.knee = knee; p.finalClip = fin == 1;
            const auto [l, r] = run (p, 96000, sine (15000.0, -6.0));
            const double fund = levelAt (l, 15000.0);
            double worst = -300.0;
            for (int k = 2; k <= 15; ++k)
            {
                if (k * 15000.0 < fs / 2) continue;
                double f = std::fmod (15000.0 * k, fs); if (f > fs / 2) f = fs - f;
                if (f < 20.0 || f > 20000.0 || std::abs (f - 15000.0) < 50.0) continue;
                worst = std::max (worst, levelAt (l, f) - fund);
            }
            std::printf ("[alias] final clip %s, knee %.0f %%: worst alias below 20 kHz %.1f dBc\n", fin ? "on " : "off", knee * 100, worst);
            if (fin == 0 && knee >= 0.5) REQUIRE (worst < -90.0);
        }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.inputDb = 9.0; p.driveDb = { 6, 3, 0 }; p.ceilingDb = { -3, 0, -6 };
    const auto a = run (p, 30000, sine (440.0, -6.0), 512).first;
    const auto b = run (p, 30000, sine (440.0, -6.0), 37).first;
    for (size_t i = 0; i < a.size(); ++i) REQUIRE (a[i] == b[i]);
}
