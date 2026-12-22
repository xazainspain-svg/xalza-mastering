// XAZA LOUDNESS ANALYZER - engine tests (Catch2). EBU Tech 3341 / 3342 signals are synthesised from their
// published definitions (stereo, 1 kHz sines, levels in dBFS per channel). Pass criteria: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/LoudnessAnalyzerEngine.h"
#include <cstdio>
#include <limits>

using namespace xaza::lufs;

namespace
{
struct Seg { double dbfs, seconds; };
struct Stereo { std::vector<float> l, r; };

Stereo make (double fs, const std::vector<Seg>& segs, double hz = 1000.0)
{
    Stereo s;
    double ph = 0.0;
    for (const auto& g : segs)
    {
        const int n = (int) std::llround (g.seconds * fs);
        const double a = dbToGain (g.dbfs);
        for (int i = 0; i < n; ++i) { const float v = (float) (a * std::sin (ph)); ph += twoPi * hz / fs; s.l.push_back (v); s.r.push_back (v); }
    }
    return s;
}

struct Result { double m, s, i, lra, tp, mMin = 1e9, mMax = -1e9, sMin = 1e9, sMax = -1e9; };

Result run (double fs, const Stereo& x, double watchFrom = 1e9, int block = 512)
{
    Engine e; e.prepare (fs, 2);
    Result r {};
    for (int p = 0; p < (int) x.l.size(); p += block)
    {
        const int n = std::min (block, (int) x.l.size() - p);
        const float* ch[2] = { x.l.data() + p, x.r.data() + p };
        e.process (ch, n);
        if ((p + n) / fs >= watchFrom)
        {
            const double m = e.readings.momentary.load(), s = e.readings.shortTerm.load();
            r.mMin = std::min (r.mMin, m); r.mMax = std::max (r.mMax, m);
            r.sMin = std::min (r.sMin, s); r.sMax = std::max (r.sMax, s);
        }
    }
    r.m = e.readings.momentary.load(); r.s = e.readings.shortTerm.load(); r.i = e.readings.integrated.load();
    r.lra = e.readings.range.load(); r.tp = e.readings.truePeakDb.load();
    return r;
}

std::vector<Seg> repeat (int times, Seg a, Seg b) { std::vector<Seg> v; for (int k = 0; k < times; ++k) { v.push_back (a); v.push_back (b); } return v; }
} // namespace

TEST_CASE ("EBU Tech 3341 cases 1-5 (M, S, I)")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        auto r = run (fs, make (fs, { { -23.0, 20.0 } }));
        std::printf ("[3341 #1] %.0f Hz: M %.3f S %.3f I %.3f\n", fs, r.m, r.s, r.i);
        CHECK (std::abs (r.m + 23.0) <= 0.1); CHECK (std::abs (r.s + 23.0) <= 0.1); CHECK (std::abs (r.i + 23.0) <= 0.1);
        r = run (fs, make (fs, { { -33.0, 20.0 } }));
        std::printf ("[3341 #2] %.0f Hz: M %.3f S %.3f I %.3f\n", fs, r.m, r.s, r.i);
        CHECK (std::abs (r.m + 33.0) <= 0.1); CHECK (std::abs (r.s + 33.0) <= 0.1); CHECK (std::abs (r.i + 33.0) <= 0.1);
        r = run (fs, make (fs, { { -36, 10 }, { -23, 60 }, { -36, 10 } }));
        std::printf ("[3341 #3] %.0f Hz: I %.3f\n", fs, r.i);
        CHECK (std::abs (r.i + 23.0) <= 0.1);
        r = run (fs, make (fs, { { -72, 10 }, { -36, 10 }, { -23, 60 }, { -36, 10 }, { -72, 10 } }));
        std::printf ("[3341 #4] %.0f Hz: I %.3f\n", fs, r.i);
        CHECK (std::abs (r.i + 23.0) <= 0.1);
        r = run (fs, make (fs, { { -26, 20 }, { -20, 20.1 }, { -26, 20 } }));
        std::printf ("[3341 #5] %.0f Hz: I %.3f\n", fs, r.i);
        CHECK (std::abs (r.i + 23.0) <= 0.1);
    }
}

TEST_CASE ("EBU Tech 3341 cases 9 and 12 (short-term / momentary constancy)")
{
    for (double fs : { 44100.0, 48000.0 })
    {
        auto r = run (fs, make (fs, repeat (20, { -20, 1.34 }, { -30, 1.66 })), 3.0);
        std::printf ("[3341 #9] %.0f Hz: S min %.3f max %.3f\n", fs, r.sMin, r.sMax);
        CHECK (r.sMin >= -23.1); CHECK (r.sMax <= -22.9);
        r = run (fs, make (fs, repeat (25, { -20, 0.18 }, { -30, 0.22 })), 0.4);
        std::printf ("[3341 #12] %.0f Hz: M min %.3f max %.3f\n", fs, r.mMin, r.mMax);
        CHECK (r.mMin >= -23.1); CHECK (r.mMax <= -22.9);
    }
}

TEST_CASE ("EBU Tech 3342 loudness range cases 1-4")
{
    struct C { std::vector<Seg> segs; double expected; };
    const C cases[] = { { { { -20, 20 }, { -30, 20 } }, 10 }, { { { -20, 20 }, { -15, 20 } }, 5 },
                        { { { -40, 20 }, { -20, 20 } }, 20 }, { { { -50, 20 }, { -35, 20 }, { -20, 20 }, { -35, 20 }, { -50, 20 } }, 15 } };
    int k = 1;
    for (const auto& c : cases)
    {
        const auto r = run (48000.0, make (48000.0, c.segs));
        std::printf ("[3342 #%d] LRA %.3f (expected %.0f +-1)\n", k++, r.lra, c.expected);
        CHECK (std::abs (r.lra - c.expected) <= 1.0);
    }
}

TEST_CASE ("EBU Tech 3341 true peak cases 15-18 (+ the same at 0 dBTP)")
{
    const double fs = 48000.0;
    struct T { double div, phaseDeg, peakDb; };
    const T cases[] = { { 4, 0, -6 }, { 4, 45, -6 }, { 6, 60, -6 }, { 8, 67.5, -6 }, { 4, 45, 0 }, { 6, 60, 0 }, { 8, 67.5, 0 } };
    for (const auto& t : cases)
    {
        Stereo x;
        const int n = (int) fs, fade = (int) (0.05 * fs);
        double samplePk = 0.0;
        for (int i = 0; i < n; ++i)
        {
            // 50 ms raised-cosine fades: an abrupt start would make the band-limited signal itself overshoot
            const double env = i < fade ? 0.5 - 0.5 * std::cos (pi * i / fade) : i > n - fade ? 0.5 - 0.5 * std::cos (pi * (n - i) / fade) : 1.0;
            const float v = (float) (env * dbToGain (t.peakDb) * std::sin (twoPi * i / t.div + t.phaseDeg * pi / 180.0));
            x.l.push_back (v); x.r.push_back (v);
            samplePk = std::max (samplePk, (double) std::abs (v));
        }
        const auto r = run (fs, x);
        std::printf ("[true peak] fs/%.0f phase %.1f: %.3f dBTP (sample peak %.2f dBFS, expected %.1f +0.2/-0.4)\n",
                     t.div, t.phaseDeg, r.tp, gainToDb (samplePk), t.peakDb);
        CHECK (r.tp - t.peakDb <= 0.2);
        CHECK (r.tp - t.peakDb >= -0.4);
    }
}

TEST_CASE ("pass-through: the audio is never modified")
{
    Engine e; e.prepare (48000.0, 2);
    Stereo x = make (48000.0, { { -10, 1.0 } });
    const Stereo copy = x;
    for (int p = 0; p < (int) x.l.size(); p += 256)
    {
        const float* ch[2] = { x.l.data() + p, x.r.data() + p };
        e.process (ch, std::min (256, (int) x.l.size() - p));
    }
    REQUIRE (x.l == copy.l);
    REQUIRE (x.r == copy.r);
}

TEST_CASE ("readings do not depend on the block size")
{
    const double fs = 48000.0;
    const Stereo x = make (fs, { { -30, 4 }, { -14, 6 }, { -40, 3 }, { -20, 5 } });
    const auto a = run (fs, x, 1e9, 512), b = run (fs, x, 1e9, 1), c = run (fs, x, 1e9, 37), d = run (fs, x, 1e9, 4096);
    for (const auto* o : { &b, &c, &d })
    {
        REQUIRE (o->i == a.i); REQUIRE (o->lra == a.lra); REQUIRE (o->tp == a.tp); REQUIRE (o->m == a.m); REQUIRE (o->s == a.s);
    }
}

TEST_CASE ("reset, pause and history")
{
    const double fs = 48000.0;
    Engine e; e.prepare (fs, 2);
    auto feed = [&] (const Stereo& x) { for (int p = 0; p < (int) x.l.size(); p += 512) { const float* ch[2] = { x.l.data() + p, x.r.data() + p }; e.process (ch, std::min (512, (int) x.l.size() - p)); } };
    feed (make (fs, { { -10, 5 } }));
    CHECK (std::abs (e.readings.integrated.load() + 10.0) <= 0.1);
    CHECK (e.histCount.load() == 50);   // 10 points per second
    e.requestReset();
    feed (make (fs, { { -30, 5 } }));
    std::printf ("[reset] after reset: I %.3f (expected -30), %.2f s measured\n", (double) e.readings.integrated.load(), e.readings.seconds.load());
    CHECK (std::abs (e.readings.integrated.load() + 30.0) <= 0.1);
    CHECK (std::abs (e.readings.seconds.load() - 5.0) < 0.02);
    e.setPaused (true);
    feed (make (fs, { { 0, 5 } }));
    CHECK (std::abs (e.readings.integrated.load() + 30.0) <= 0.1);   // paused: nothing measured
}

TEST_CASE ("NaN input does not poison the measurement")
{
    Stereo x = make (48000.0, { { -23, 10 } });
    x.l[1000] = std::numeric_limits<float>::quiet_NaN(); x.r[2000] = std::numeric_limits<float>::infinity();
    const auto r = run (48000.0, x);
    CHECK (std::abs (r.i + 23.0) <= 0.1);
    CHECK (std::isfinite (r.tp));
}

TEST_CASE ("suggested gain respects target loudness and true-peak limit")
{
    CHECK (std::abs (suggestedGainDb (-20.0, -6.0, -14.0, -1.0) - 5.0) < 1e-9);   // limited by true peak (-6 -> -1)
    CHECK (std::abs (suggestedGainDb (-20.0, -12.0, -14.0, -1.0) - 6.0) < 1e-9);  // reaches the target
    CHECK (std::abs (suggestedGainDb (-8.0, -0.1, -14.0, -1.0) + 6.0) < 1e-9);    // turn down
    CHECK (suggestedGainDb (-200.0, -200.0, -14.0, -1.0) == 0.0);                 // nothing measured
}
