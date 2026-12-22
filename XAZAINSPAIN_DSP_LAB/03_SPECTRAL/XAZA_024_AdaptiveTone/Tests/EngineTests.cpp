// XAZA ADAPTIVE TONE - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/AdaptiveToneEngine.h"
#include <complex>
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::atone;

namespace
{
constexpr double fs = 48000.0;
struct Stereo { std::vector<float> l, r; };

Stereo noise (double seconds, double rmsDb, unsigned long long seed = 3)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    const double g = dbToGain (rmsDb) * std::sqrt (3.0);   // sum of 4 uniforms: variance 4/12
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = (float) (g * (u() + u() + u() + u())); s.r[(size_t) i] = (float) (g * (u() + u() + u() + u())); }
    return s;
}

/** Ideal pink noise band-limited to 20 Hz .. 20 kHz (FFT synthesis, random phase, 1/f power), one period of 2^18
    samples repeated twice, same on both channels. The second period is the steady-state measurement window. */
Stereo pink (unsigned long long seed = 9)
{
    const int M = 1 << 18;
    Fft t; t.prepare (M);
    std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0; };
    for (int k = 1; k <= M / 2; ++k)
    {
        const double f = k * fs / M;
        if (f >= 20.0 && f <= 20000.0) X[(size_t) k] = std::polar (1.0 / std::sqrt (f), twoPi * u());
    }
    std::vector<double> x ((size_t) M); t.inverseReal (X.data(), x.data());
    double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v));
    Stereo s { std::vector<float> ((size_t) 2 * M), std::vector<float> ((size_t) 2 * M) };
    for (int i = 0; i < 2 * M; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (0.25 * x[(size_t) (i % M)] / pk);
    return s;
}

/** Sum of sines (same on both channels) with total RMS rmsDb. */
Stereo tones (double seconds, const std::vector<double>& freqs, double rmsDb)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    const double a = dbToGain (rmsDb) * std::sqrt (2.0 / (double) freqs.size());
    for (int i = 0; i < n; ++i) { double v = 0; for (double f : freqs) v += a * std::sin (twoPi * f * i / fs); s.l[(size_t) i] = s.r[(size_t) i] = (float) v; }
    return s;
}

void run (Engine& e, Stereo& s, int block = 512)
{
    for (int pos = 0; pos < (int) s.l.size(); pos += block)
    {
        const int n = std::min (block, (int) s.l.size() - pos);
        float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
        e.process (ch, n);
    }
}

/** Gain (dB) of the component at f, last `seconds` of a and b, by correlation with sin/cos. */
double gainAt (const std::vector<float>& in, const std::vector<float>& out, double f, double seconds = 0.5)
{
    const int n = (int) in.size(), m = (int) (seconds * fs);
    double ic = 0, is = 0, oc = 0, os = 0;
    for (int i = n - m; i < n; ++i)
    {
        const double c = std::cos (twoPi * f * i / fs), s = std::sin (twoPi * f * i / fs);
        ic += in[(size_t) i] * c; is += in[(size_t) i] * s; oc += out[(size_t) i] * c; os += out[(size_t) i] * s;
    }
    return 10.0 * std::log10 ((oc * oc + os * os) / (ic * ic + is * is));
}

double rmsDb (const std::vector<float>& x, int from)
{
    double s = 0; for (size_t i = (size_t) from; i < x.size(); ++i) s += (double) x[i] * x[i];
    return 10.0 * std::log10 (s / (double) (x.size() - (size_t) from));
}
} // namespace

TEST_CASE ("Amount 0 or all gains 0: output equals input exactly", "[neutral]")
{
    for (int k = 0; k < 2; ++k)
    {
        Params p; if (k == 0) p.amount = 0.0; else p.bodyDb = p.presenceDb = p.airDb = 0.0;
        Engine e; e.prepare (fs, 2); e.snapParams (p);
        auto in = noise (1.0, -18.0); auto out = in; run (e, out);
        double err = 0; for (size_t i = 0; i < in.l.size(); ++i) err = std::max ({ err, (double) std::abs (out.l[i] - in.l[i]), (double) std::abs (out.r[i] - in.r[i]) });
        std::printf ("neutral case %d: max error %.3g\n", k, err);
        REQUIRE (err == 0.0);
    }
}

TEST_CASE ("Static (Adapt 0): applied response equals the displayed response", "[static]")
{
    Params p; p.adapt = 0.0; p.bodyDb = 6.0; p.presenceDb = -3.0; p.airDb = 4.0; p.levelComp = false;
    Engine e; e.prepare (fs, 2); e.snapParams (p);
    const std::vector<double> fr { 40.0, 120.0, 400.0, 1000.0, 2500.0, 6000.0, 10000.0, 16000.0 };
    double worst = 0.0;
    for (double f : fr)
    {
        auto in = tones (1.0, { f }, -20.0); auto out = in;
        Engine e2; e2.prepare (fs, 2); e2.snapParams (p); run (e2, out);
        const double meas = gainAt (in.l, out.l, f);
        const double disp = shapeDb (designShape (p, e2.currentGains(), fs), f, fs);
        std::printf ("static %6.0f Hz: measured %+.3f dB, displayed %+.3f dB\n", f, meas, disp);
        worst = std::max (worst, std::abs (meas - disp));
    }
    REQUIRE (worst < 0.01);
    const auto g = e.currentGains();
    REQUIRE (std::abs (g.body - 6.0) < 1e-9); REQUIRE (std::abs (g.presence + 3.0) < 1e-9); REQUIRE (std::abs (g.air - 4.0) < 1e-9);
}

TEST_CASE ("Adapt 100 %: depth follows how far the level is below the reference", "[adapt]")
{
    Params p; p.adapt = 1.0; p.bodyDb = 6.0; p.airDb = 6.0; p.referenceDb = -18.0; p.levelComp = false; p.speedMs = 200.0;
    struct Row { double level, expect; };
    for (auto r : { Row { -10.0, 0.0 }, Row { -18.0, 0.0 }, Row { -28.0, 3.0 }, Row { -38.0, 6.0 }, Row { -48.0, 9.0 }, Row { -60.0, 9.0 } })
    {
        auto in = tones (3.0, { 50.0, 1000.0, 16000.0 }, r.level); auto out = in;
        Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, out);
        const double b = gainAt (in.l, out.l, 50.0), a = gainAt (in.l, out.l, 16000.0);
        std::printf ("level %+.0f dBFS: body gain %.3f dB, 50 Hz %+.3f dB, 16 kHz %+.3f dB (expected gain %.1f)\n", r.level, e.currentGains().body, b, a, r.expect);
        REQUIRE (std::abs (e.currentGains().body - r.expect) < 0.05);
        REQUIRE (std::abs (e.currentGains().air - r.expect) < 0.05);
    }
}

TEST_CASE ("Level Comp keeps the broadband level of pink noise close to the input", "[comp]")
{
    Params p; p.adapt = 0.0; p.bodyDb = 6.0; p.airDb = 6.0;
    double d[2][2];
    for (int k = 0; k < 2; ++k)
        for (int w = 0; w < 2; ++w)
        {
            p.levelComp = k == 1;
            auto in = w == 0 ? pink() : noise (5.4, -20.0); auto out = in;
            Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, out);
            d[k][w] = rmsDb (out.l, (int) in.l.size() / 2) - rmsDb (in.l, (int) in.l.size() / 2);
            std::printf ("%s noise, comp %s: level change %+.2f dB (comp gain %+.2f dB)\n", w ? "white" : "pink ", k ? "on " : "off", d[k][w], e.currentCompDb());
        }
    REQUIRE (std::abs (d[1][0]) < 0.1);
    REQUIRE (std::abs (d[1][0]) < std::abs (d[0][0]));
    REQUIRE (std::abs (d[1][1]) < std::abs (d[0][1]));
}

TEST_CASE ("Block size independence, mix 0, delta, mono, NaN", "[misc]")
{
    Params p; p.adapt = 1.0; p.referenceDb = -12.0;
    auto ref = noise (2.0, -24.0); { Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, ref, 512); }
    for (int b : { 1, 37, 4096 })
    {
        auto x = noise (2.0, -24.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x, b);
        double err = 0; for (size_t i = 0; i < x.l.size(); ++i) err = std::max (err, (double) std::abs (x.l[i] - ref.l[i]));
        std::printf ("block %d: max difference %.3g\n", b, err);
        REQUIRE (err == 0.0);
    }
    { Params q = p; q.mix = 0.0; auto in = noise (1.0, -24.0); auto x = in; Engine e; e.prepare (fs, 2); e.snapParams (q); run (e, x);
      for (size_t i = 0; i < x.l.size(); ++i) REQUIRE (x.l[i] == in.l[i]); }
    { Params q = p; q.delta = true; auto in = noise (1.0, -24.0); auto x = in; Engine e; e.prepare (fs, 2); e.snapParams (q); run (e, x);
      auto w = in; Engine e2; e2.prepare (fs, 2); e2.snapParams (p); run (e2, w);
      double err = 0; for (size_t i = 0; i < x.l.size(); ++i) err = std::max (err, std::abs ((double) x.l[i] - ((double) w.l[i] - in.l[i])));
      std::printf ("delta error %.3g\n", err); REQUIRE (err < 1e-6); }
    { auto in = noise (1.0, -24.0); Engine e; e.prepare (fs, 1); e.snapParams (p); float* ch[1] = { in.l.data() }; e.process (ch, (int) in.l.size());
      for (float v : in.l) REQUIRE (std::isfinite (v)); }
    { auto in = noise (0.2, -24.0); in.l[100] = std::numeric_limits<float>::quiet_NaN(); in.r[200] = std::numeric_limits<float>::infinity();
      Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, in);
      for (size_t i = 0; i < in.l.size(); ++i) { REQUIRE (std::isfinite (in.l[i])); REQUIRE (std::isfinite (in.r[i])); } }
}
