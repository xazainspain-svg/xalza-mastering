// XAZA MULTITRACK TAPE - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/MultitrackTapeEngine.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace xaza::mtt;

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

TEST_CASE ("Mix 0: output = input delayed by the latency, bit-exact", "[neutral]")
{
    Params p; p.inputDb = 18.0; p.speed = Speed::Ips7_5; p.calibration = 3; p.mix = 0.0;
    const int lat = latency();
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.5 * std::sin (twoPi * 997.0 * t), 0.3 * std::sin (twoPi * 131.0 * t) }; };
    const auto [l, r] = run (p, 24000, g);
    bool exact = true;
    for (size_t i = (size_t) lat; i < l.size(); ++i) { const auto [a, b] = g (i - (size_t) lat); exact = exact && l[i] == (float) a && r[i] == (float) b; }
    std::printf ("latency %d samples @48k; mix 0: %s\n", lat, exact ? "bit-exact delayed copy" : "DIFFERENT");
    CHECK (exact);
}

TEST_CASE ("Small-signal response = head bump * dip * HF loss (emphasis cancels)", "[response]")
{
    double worst = 0.0;
    for (auto sp : { Speed::Ips7_5, Speed::Ips15, Speed::Ips30 })
        for (auto st : { Standard::Nab, Standard::Ccir })
        {
            Params p; p.inputDb = 6.0; p.speed = sp; p.standard = st; p.calibration = 3;
            double w = 0.0;
            for (double hz : { 30.0, 60.0, 120.0, 1000.0, 5000.0, 10000.0, 16000.0 })
            {
                const auto y = run (p, 48000, sine (hz, -70.0)).first;
                w = std::max (w, std::abs ((levelAt (y, hz) + 70.0) - smallSignalDb (p, fs, hz)));
            }
            std::printf ("%s ips %s (turnover %.0f Hz), -70 dBFS: max deviation %.4f dB (bump %+.2f dB, 16 kHz %+.2f dB)\n",
                         sp == Speed::Ips7_5 ? "7.5" : sp == Speed::Ips15 ? " 15" : " 30", st == Standard::Nab ? "NAB " : "CCIR", turnoverHz (sp, st), w,
                         smallSignalDb (p, fs, voicing (sp).bumpHz), smallSignalDb (p, fs, 16000.0));
            worst = std::max (worst, w);
        }
    CHECK (worst < 0.05);
}

TEST_CASE ("Calibration: each +3 dB of tape level saturates like +3 dB of input", "[calibration]")
{
    double worst = 0.0;
    for (int c = 0; c <= 3; ++c)
    {
        Params a; a.calibration = c; a.inputDb = 0.0;
        Params b; b.calibration = 0; b.inputDb = 3.0 * c;
        const auto ya = run (a, 48000, sine (1000.0, -12.0)).first, yb = run (b, 48000, sine (1000.0, -12.0)).first;
        const double ha = levelAt (ya, 3000.0) - levelAt (ya, 1000.0), hb = levelAt (yb, 3000.0) - levelAt (yb, 1000.0);
        std::printf ("calibration +%d dB: H3 %.2f dBc (input +%d without calibration: %.2f)\n", 3 * c, ha, 3 * c, hb);
        worst = std::max (worst, std::abs (ha - hb));
    }
    CHECK (worst < 0.01);
}

TEST_CASE ("Highs saturate earlier than lows (pre-emphasis)", "[emphasis]")
{
    Params p; p.inputDb = 6.0; p.speed = Speed::Ips15; p.calibration = 0;
    auto h3 = [&] (double hz) { const auto y = run (p, 48000, sine (hz, -12.0)).first; return levelAt (y, 3.0 * hz) - levelAt (y, hz); };
    const double lo = h3 (300.0), hi = h3 (5000.0);
    std::printf ("input +6, -12 dBFS, 15 ips NAB: H3 at 300 Hz %.1f dBc, at 5 kHz %.1f dBc\n", lo, hi);
    CHECK (hi - lo > 6.0);
}

TEST_CASE ("Distortion grows with the input drive; quiet material stays clean", "[drive]")
{
    double prev = -300.0; bool rising = true;
    for (double d : { -12.0, -6.0, 0.0, 6.0, 12.0, 18.0 })
    {
        Params p; p.inputDb = d; p.calibration = 0;
        const auto y = run (p, 48000, sine (1000.0, -12.0)).first;
        const double f = levelAt (y, 1000.0);
        const double h2 = levelAt (y, 2000.0) - f, h3 = levelAt (y, 3000.0) - f;
        std::printf ("input %+5.1f dB, 1 kHz -12 dBFS: H2 %.1f H3 %.1f dBc\n", d, h2, h3);
        rising = rising && h3 > prev; prev = h3;
    }
    Params q; q.inputDb = 18.0; q.calibration = 0;
    const auto y = run (q, 48000, sine (1000.0, -60.0)).first;
    const double h3q = levelAt (y, 3000.0) - levelAt (y, 1000.0);
    std::printf ("input +18 dB, 1 kHz -60 dBFS: H3 %.1f dBc\n", h3q);
    CHECK (rising);
    CHECK (h3q < -60.0);
}

TEST_CASE ("Aliasing: 15 kHz at -3 dBFS (checked up to +12 dB input; +18 reported)", "[alias]")
{
  for (double dr : { 6.0, 12.0, 18.0 })
  {
    Params p; p.inputDb = dr; p.speed = Speed::Ips30; p.calibration = 0;
    const auto y = run (p, 96000, sine (15000.0, -3.0)).first;
    const double fund = levelAt (y, 15000.0);
    double worst = -300.0;
    for (int n = 2; n <= 15; ++n)
    {
        double fa = std::fmod (n * 15000.0, 48000.0); if (fa > 24000.0) fa = 48000.0 - fa;
        if (fa > 20.0 && fa < 20000.0 && std::abs (fa - 15000.0) > 50.0) worst = std::max (worst, levelAt (y, fa) - fund);
    }
    std::printf ("15 kHz, input +%g: largest alias below 20 kHz %.1f dBc\n", dr, worst);
    if (dr <= 12.0) CHECK (worst < -90.0);
  }
}

TEST_CASE ("Output independent of the host block size", "[blocks]")
{
    Params p; p.inputDb = 9.0; p.speed = Speed::Ips7_5; p.standard = Standard::Ccir; p.calibration = 2; p.mix = 0.8;
    const Gen g = [] (size_t i) { const double t = (double) i / fs; return std::pair<double, double> { 0.6 * std::sin (twoPi * 220.0 * t), 0.4 * std::sin (twoPi * 3300.0 * t) }; };
    const auto ref = run (p, 20000, g, 512);
    bool same = true;
    for (int bl : { 1, 37, 256 }) { const auto o = run (p, 20000, g, bl); same = same && o.first == ref.first && o.second == ref.second; }
    std::printf ("blocks 512 / 1 / 37 / 256: %s\n", same ? "identical" : "DIFFERENT");
    CHECK (same);
}
