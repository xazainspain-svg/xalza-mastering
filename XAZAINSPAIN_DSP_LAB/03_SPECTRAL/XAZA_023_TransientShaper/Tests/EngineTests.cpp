// XAZA TRANSIENT SHAPER - engine tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/TransientShaperEngine.h"
#include <cstdio>
#include <limits>
#include <vector>

using namespace xaza::transient;

namespace
{
struct Stereo { std::vector<float> l, r; };

/** Percussive test signal: every 500 ms a 1 kHz + 3.1 kHz burst with instant onset and exponential decay (tau 80 ms). */
Stereo hits (double fs, int n, double peakDb, double tau = 0.08)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    const double a = dbToGain (peakDb);
    const int period = (int) (0.5 * fs);
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) (i % period) / fs;
        const double v = a * std::exp (-t / tau) * (0.6 * std::sin (twoPi * 1000.0 * t) + 0.4 * std::sin (twoPi * 3100.0 * t));
        s.l[(size_t) i] = s.r[(size_t) i] = (float) v;
    }
    return s;
}

Stereo noise (int n, double amp, unsigned long long seed)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = (float) (amp * (u() + u() + u() + u())); s.r[(size_t) i] = (float) (amp * (u() + u() + u() + u())); }
    return s;
}

Stereo run (const Params& p, Stereo in, double fs = 48000.0, int block = 512)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    for (int pos = 0; pos < (int) in.l.size(); pos += block)
    {
        const int len = std::min (block, (int) in.l.size() - pos);
        float* ptr[2] = { in.l.data() + pos, in.r.data() + pos };
        e.process (ptr, len);
    }
    return in;
}

double rmsDb (const std::vector<float>& x, int from, int to)
{
    double s = 0; for (int i = from; i < to; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return powerToDb (s / std::max (1, to - from), -240.0);
}

/** Level change (dB) of a window of every hit after the first, averaged over hits. */
double windowGain (const Stereo& in, const Stereo& out, double fs, double fromS, double toS)
{
    const int period = (int) (0.5 * fs);
    double sum = 0; int k = 0;
    for (int start = period; start + period <= (int) in.l.size(); start += period, ++k)
        sum += rmsDb (out.l, start + (int) (fromS * fs), start + (int) (toS * fs)) - rmsDb (in.l, start + (int) (fromS * fs), start + (int) (toS * fs));
    return sum / std::max (1, k);
}
} // namespace

TEST_CASE ("Attack and sustain at 0: bit-exact pass-through", "[neutral]")
{
    const auto in = noise (48000, 0.4, 3);
    const auto out = run (Params {}, in);
    CHECK (out.l == in.l);
    CHECK (out.r == in.r);
}

TEST_CASE ("Attack +/-: onset raised/lowered, tail almost unchanged", "[attack]")
{
    const double fs = 48000.0; const int n = (int) (3.0 * fs);
    const auto in = hits (fs, n, -6.0);
    Params p; p.attack = 1.0;
    const auto up = run (p, in, fs);
    p.attack = -1.0;
    const auto down = run (p, in, fs);
    const double onUp = windowGain (in, up, fs, 0.0, 0.005), tailUp = windowGain (in, up, fs, 0.15, 0.3);
    const double onDn = windowGain (in, down, fs, 0.0, 0.005), tailDn = windowGain (in, down, fs, 0.15, 0.3);
    std::printf ("[attack] +100 %%: first 5 ms %+.2f dB, 150-300 ms %+.2f dB | -100 %%: first 5 ms %+.2f dB, 150-300 ms %+.2f dB\n", onUp, tailUp, onDn, tailDn);
    CHECK (onUp > 3.0);
    CHECK (onDn < -3.0);
    CHECK (std::abs (tailUp) < 0.5);
    CHECK (std::abs (tailDn) < 0.5);
}

TEST_CASE ("Sustain +/-: tail raised/lowered", "[sustain]")
{
    const double fs = 48000.0; const int n = (int) (3.0 * fs);
    const auto in = hits (fs, n, -6.0);
    Params p; p.sustain = 1.0;
    const auto up = run (p, in, fs);
    p.sustain = -1.0;
    const auto down = run (p, in, fs);
    const double onUp = windowGain (in, up, fs, 0.0, 0.003), tailUp = windowGain (in, up, fs, 0.1, 0.3);
    const double tailDn = windowGain (in, down, fs, 0.1, 0.3);
    std::printf ("[sustain] +100 %%: first 3 ms %+.2f dB, 100-300 ms %+.2f dB | -100 %%: 100-300 ms %+.2f dB\n", onUp, tailUp, tailDn);
    CHECK (tailUp > 3.0);
    CHECK (tailDn < -3.0);
    CHECK (std::abs (onUp) < 1.0);
    // a sustain boost must never land on the next onset: peak of each onset (first 3 ms) not above the input's
    double over = -200.0;
    for (int start = (int) (0.5 * fs); start + (int) (0.003 * fs) < n; start += (int) (0.5 * fs))
    {
        float pi = 0, po = 0;
        for (int i = start; i < start + (int) (0.003 * fs); ++i) { pi = std::max (pi, std::abs (in.l[(size_t) i])); po = std::max (po, std::abs (up.l[(size_t) i])); }
        over = std::max (over, gainToDb (po / pi));
    }
    std::printf ("[sustain] onset peak after a boosted tail: %+.4f dB vs input\n", over);
    CHECK (over < 0.01);
}

TEST_CASE ("Level independence: same gain curve at -36 and -6 dBFS", "[level]")
{
    const double fs = 48000.0; const int n = (int) (2.0 * fs);
    Params p; p.attack = 0.7; p.sustain = -0.5;
    const auto a = hits (fs, n, -36.0), b = hits (fs, n, -6.0);
    const auto oa = run (p, a, fs), ob = run (p, b, fs);
    double worst = 0.0;
    for (int i = (int) (0.5 * fs); i < n; ++i)
        if (std::abs (a.l[(size_t) i]) > 1.0e-4)
        {
            const double ga = gainToDb (std::abs (oa.l[(size_t) i] / a.l[(size_t) i])), gb = gainToDb (std::abs (ob.l[(size_t) i] / b.l[(size_t) i]));
            worst = std::max (worst, std::abs (ga - gb));
        }
    std::printf ("[level] max difference of the applied gain between -36 and -6 dBFS: %.4f dB\n", worst);
    CHECK (worst < 0.05);
}

TEST_CASE ("Range limits the gain; steady signals are not changed", "[range]")
{
    const double fs = 48000.0; const int n = (int) (2.0 * fs);
    const auto in = hits (fs, n, -6.0, 0.02);
    Params p; p.attack = 1.0; p.sustain = 1.0; p.rangeDb = 6.0;
    const auto out = run (p, in, fs);
    double gmax = -200.0;
    for (int i = 0; i < n; ++i)
        if (std::abs (in.l[(size_t) i]) > 1.0e-5) gmax = std::max (gmax, gainToDb (std::abs (out.l[(size_t) i] / in.l[(size_t) i])));
    // steady 1 kHz tone: after settling, the gain must return to ~0
    Stereo tone { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) tone.l[(size_t) i] = tone.r[(size_t) i] = (float) (0.5 * std::sin (twoPi * 1000.0 * i / fs));
    Params q; q.attack = 1.0; q.sustain = 1.0;
    const auto ot = run (q, tone, fs);
    const double steady = rmsDb (ot.l, n / 2, n) - rmsDb (tone.l, n / 2, n);
    std::printf ("[range] range 6 dB: max applied gain %+.3f dB | steady tone with attack/sustain +100 %%: %+.3f dB\n", gmax, steady);
    CHECK (gmax <= 6.0 + 1.0e-6);
    CHECK (std::abs (steady) < 0.3);
}

TEST_CASE ("Mix 0 = dry; delta = processed - dry", "[mix]")
{
    const auto in = hits (48000.0, 48000, -6.0);
    Params p; p.attack = 0.8; p.mix = 0.0;
    const auto dry = run (p, in);
    double e = 0; for (size_t i = 0; i < in.l.size(); ++i) e = std::max (e, (double) std::abs (dry.l[i] - in.l[i]));
    CHECK (e == 0.0);
    p.mix = 1.0;
    const auto wet = run (p, in);
    p.delta = true;
    const auto del = run (p, in);
    double d = 0; for (size_t i = 0; i < in.l.size(); ++i) d = std::max (d, (double) std::abs (del.l[i] - (wet.l[i] - in.l[i])));
    std::printf ("[mix] delta vs (processed - dry): max error %.2e\n", d);
    CHECK (d < 1.0e-6);
}

TEST_CASE ("Output does not depend on the host block size", "[blocks]")
{
    const auto in = hits (48000.0, 48000, -10.0);
    Params p; p.attack = 0.5; p.sustain = -0.4; p.focusHz = 100.0; p.link = 0.5;
    const auto ref = run (p, in, 48000.0, 512);
    for (int b : { 1, 37, 4096 })
    {
        const auto o = run (p, in, 48000.0, b);
        CHECK (o.l == ref.l);
        CHECK (o.r == ref.r);
    }
}

TEST_CASE ("Non-finite input is cleaned; mono layout works", "[robust]")
{
    auto in = noise (4800, 0.3, 2);
    in.l[100] = std::numeric_limits<float>::quiet_NaN(); in.r[300] = std::numeric_limits<float>::infinity();
    Params p; p.attack = 1.0; p.sustain = 1.0;
    const auto o = run (p, in);
    bool ok = true; for (size_t i = 0; i < o.l.size(); ++i) ok = ok && std::isfinite (o.l[i]) && std::isfinite (o.r[i]);
    CHECK (ok);
    Engine e; e.prepare (48000.0, 512, 1); e.snapParams (Params {});
    std::vector<float> x (480, 0.25f); auto ref = x; float* ptr[1] = { x.data() };
    e.process (ptr, 480);
    CHECK (x == ref);
}
