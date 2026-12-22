// XAZA STEREO WIDENER - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/StereoWidenerEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::wide;

namespace
{
constexpr double fs = 48000.0;
struct Stereo { std::vector<float> l, r; };

/** Noise: mid = white, side = sideGain * independent white. */
Stereo noise (double seconds, double sideGain, unsigned long long seed = 6)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i) { const double m = 0.3 * (u() + u()), sd = sideGain * 0.3 * (u() + u()); s.l[(size_t) i] = (float) (m + sd); s.r[(size_t) i] = (float) (m - sd); }
    return s;
}

Stereo tone (double f, double seconds = 1.5)
{
    const int n = (int) (seconds * fs);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (0.3 * std::sin (twoPi * f * i / fs));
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

double correlation (const Stereo& s, int from)
{
    double lr = 0, ll = 0, rr = 0;
    for (size_t i = (size_t) from; i < s.l.size(); ++i) { lr += (double) s.l[i] * s.r[i]; ll += (double) s.l[i] * s.l[i]; rr += (double) s.r[i] * s.r[i]; }
    return lr / std::sqrt (ll * rr);
}
} // namespace

TEST_CASE ("Amount 0 and width 100 %: output equals input exactly", "[neutral]")
{
    for (int m = 0; m < 2; ++m)
    {
        Params p; p.amount = 0.0; p.width = 1.0; p.mode = (Mode) m;
        auto in = noise (1.0, 0.5); auto x = in; Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        double err = 0; for (size_t i = 0; i < x.l.size(); ++i) err = std::max ({ err, (double) std::abs (x.l[i] - in.l[i]), (double) std::abs (x.r[i] - in.r[i]) });
        std::printf ("neutral mode %d: max error %.3g\n", m, err);
        REQUIRE (err == 0.0);
    }
}

TEST_CASE ("Mono sum is unchanged for any amount, mode and width", "[mono]")
{
    double worst = 0.0;
    for (int m = 0; m < 2; ++m)
        for (double a : { 0.3, 1.0 })
            for (double w : { 0.0, 1.0, 2.0 })
            {
                Params p; p.amount = a; p.width = w; p.mode = (Mode) m; p.lowCutHz = 20.0;
                auto in = noise (1.0, 0.5); auto x = in; Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
                double err = 0, ref = 0;
                for (size_t i = 0; i < x.l.size(); ++i) { err = std::max (err, std::abs (((double) x.l[i] + x.r[i]) - ((double) in.l[i] + in.r[i]))); ref = std::max (ref, std::abs ((double) in.l[i] + in.r[i])); }
                worst = std::max (worst, err / ref);
            }
    std::printf ("mono sum: worst error relative to peak %.3g (%.1f dB)\n", worst, gainToDb (worst, -300.0));
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Output correlation of mono noise against Amount", "[corr]")
{
    for (int m = 0; m < 2; ++m)
    {
        // rho = power of the decorrelated band relative to the mid (the 20 Hz .. 20 kHz band filter removes part of the
        // white noise above 20 kHz), measured with Amount 100 % on mono noise: S_out = D(M)
        double rho;
        {
            Params p; p.amount = 1.0; p.mode = (Mode) m; p.lowCutHz = 20.0; p.highCutHz = 20000.0;
            auto x = noise (3.0, 0.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
            double ss = 0, mm = 0;
            for (size_t i = (size_t) fs; i < x.l.size(); ++i) { const double sd = 0.5 * ((double) x.l[i] - x.r[i]), md = 0.5 * ((double) x.l[i] + x.r[i]); ss += sd * sd; mm += md * md; }
            rho = ss / mm;
            std::printf ("%s: decorrelated band power / mid power = %.4f\n", m ? "Diffuse" : "Haas   ", rho);
        }
        double prev = 1.1;
        for (double a : { 0.0, 0.25, 0.5, 0.75, 1.0 })
        {
            Params p; p.amount = a; p.mode = (Mode) m; p.lowCutHz = 20.0; p.highCutHz = 20000.0;
            auto x = noise (3.0, 0.0); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
            const double c = correlation (x, (int) fs), theory = (1.0 - a * a * rho) / (1.0 + a * a * rho);
            std::printf ("%s amount %3.0f %%: correlation %+.4f (theory %+.4f), meter %+.4f\n", m ? "Diffuse" : "Haas   ", a * 100, c, theory, e.outCorrelation.load());
            REQUIRE (c < prev); prev = c;
            REQUIRE (std::abs (c - theory) < 0.05);
        }
    }
}

TEST_CASE ("Low Cut: nothing below it is widened", "[lowcut]")
{
    Params p; p.amount = 1.0; p.lowCutHz = 300.0;
    for (double f : { 40.0, 80.0, 1000.0, 4000.0 })
    {
        auto x = tone (f); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
        double ss = 0, mm = 0;
        for (size_t i = (size_t) fs; i < x.l.size(); ++i) { const double s = 0.5 * ((double) x.l[i] - x.r[i]), m = 0.5 * ((double) x.l[i] + x.r[i]); ss += s * s; mm += m * m; }
        const double sm = 10.0 * std::log10 (ss / mm + 1e-30);
        std::printf ("mono tone %5.0f Hz, Low Cut 300 Hz, amount 100 %%: side/mid %+.1f dB\n", f, sm);
        if (f < 100.0) REQUIRE (sm < -30.0);
        if (f >= 1000.0) REQUIRE (sm > -6.0);
    }
}

TEST_CASE ("Block size independence, mono layout, NaN", "[misc]")
{
    Params p; p.amount = 0.8;
    for (int m = 0; m < 2; ++m)
    {
        p.mode = (Mode) m;
        auto ref = noise (1.0, 0.3); { Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, ref, 512); }
        for (int b : { 1, 37, 4096 })
        {
            auto x = noise (1.0, 0.3); Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x, b);
            double err = 0; for (size_t i = 0; i < x.l.size(); ++i) err = std::max (err, (double) std::abs (x.l[i] - ref.l[i]));
            std::printf ("mode %d block %d: max difference %.3g\n", m, b, err);
            REQUIRE (err == 0.0);
        }
    }
    { auto x = noise (0.5, 0.0); const auto in = x.l; Engine e; e.prepare (fs, 1); e.snapParams (p); float* ch[1] = { x.l.data() }; e.process (ch, (int) x.l.size());
      for (size_t i = 0; i < in.size(); ++i) REQUIRE (x.l[i] == in[i]); }
    { auto x = noise (0.2, 0.3); x.l[100] = std::numeric_limits<float>::quiet_NaN(); x.r[300] = std::numeric_limits<float>::infinity();
      Engine e; e.prepare (fs, 2); e.snapParams (p); run (e, x);
      for (size_t i = 0; i < x.l.size(); ++i) { REQUIRE (std::isfinite (x.l[i])); REQUIRE (std::isfinite (x.r[i])); } }
}
