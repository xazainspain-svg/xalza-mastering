// XAZA BUS COMP - tests (Catch2). Pass criteria and measured values: TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/BusCompEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::bus;

namespace
{
constexpr double fs = 48000.0;

/** Runs a constant (DC) stereo level through the engine; returns the last output sample in dB. */
double steady (Engine& e, double inDb, int n)
{
    std::vector<float> l ((size_t) n, (float) dbToGain (inDb)), r = l;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, n);
    return gainToDb (std::abs ((double) l.back()));
}

/** Gain-reduction trace (dB, per sample) for a DC input switching from `a` dB to `b` dB at sample `at`. */
std::vector<double> stepTrace (const Params& p, double a, double b, int at, int total)
{
    Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
    std::vector<double> gr ((size_t) total);
    for (int i = 0; i < total; ++i)
    {
        const double inDb = i < at ? a : b;
        float l = (float) dbToGain (inDb), r = l;
        float* ch[2] = { &l, &r };
        e.process (ch, 1);
        gr[(size_t) i] = gainToDb (std::abs ((double) l)) - inDb;
    }
    return gr;
}

/** Time (ms) after `from` until the trace has covered 63.2 % of the way from its value at `from` to `final`. */
double time63 (const std::vector<double>& gr, int from, double final)
{
    const double start = gr[(size_t) from], goal = start + (1.0 - std::exp (-1.0)) * (final - start);
    for (size_t i = (size_t) from; i < gr.size(); ++i)
        if ((final < start && gr[i] <= goal) || (final > start && gr[i] >= goal)) return (double) (i - (size_t) from) / fs * 1000.0;
    return -1.0;
}
} // namespace

TEST_CASE ("Below the knee the signal passes bit exact", "[pass]")
{
    Engine e; e.prepare (fs, 512, 2); Params p; p.thresholdDb = -6.0; e.snapParams (p);
    std::vector<float> l (48000), r (48000);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = (float) (0.3 * std::sin (twoPi * 440.0 * i / fs)); r[i] = (float) (0.25 * std::sin (twoPi * 660.0 * i / fs)); }
    const auto l0 = l, r0 = r;
    float* ch[2] = { l.data(), r.data() };
    e.process (ch, (int) l.size());
    std::printf ("threshold -6 dBFS, peaks -10.5 dBFS: output identical: %s\n", (l == l0 && r == r0) ? "yes" : "no");
    REQUIRE (l == l0); REQUIRE (r == r0);
}

TEST_CASE ("Static curve: feed-forward and feedback against theory", "[static]")
{
    for (Topology t : { Topology::FeedForward, Topology::Feedback })
        for (double ratio : { 1.5, 2.0, 4.0, 10.0 })
        {
            Params p; p.thresholdDb = -20.0; p.ratio = ratio; p.topology = t; p.attackMs = 1.0; p.releaseMs = 100.0;
            double worst = 0.0;
            for (double inDb : { -30.0, -22.0, -20.0, -18.0, -10.0, 0.0 })
            {
                Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
                const double out = steady (e, inDb, (int) (2.0 * fs));
                worst = std::max (worst, std::abs (out - steadyOutputDb (inDb, p)));
            }
            Engine e1, e2; e1.prepare (fs, 512, 2); e2.prepare (fs, 512, 2); e1.snapParams (p); e2.snapParams (p);
            const double slope = (steady (e2, 0.0, (int) (2.0 * fs)) - steady (e1, -8.0, (int) (2.0 * fs))) / 8.0;
            const double effRatio = 1.0 / slope, theory = t == Topology::FeedForward ? ratio : 2.0 - 1.0 / ratio;
            std::printf ("%s ratio %4.1f: worst error vs theory %.4f dB, measured ratio above knee %.3f (theory %.3f)\n",
                         t == Topology::FeedForward ? "feed-forward" : "feedback    ", ratio, worst, effRatio, theory);
            REQUIRE (worst < 0.05);
            REQUIRE (std::abs (effRatio - theory) < 0.01 * theory);
        }
}

TEST_CASE ("Attack and release times (63 % in dB)", "[times]")
{
    for (double att : { 0.1, 1.0, 10.0, 30.0 })
    {
        Params p; p.thresholdDb = -20.0; p.ratio = 10.0; p.attackMs = att; p.releaseMs = 300.0;
        const int at = 4800;
        const auto gr = stepTrace (p, -40.0, 0.0, at, at + (int) (0.3 * fs));
        const double final = staticGainDb (0.0, p), t = time63 (gr, at, final);
        std::printf ("attack %5.1f ms: measured %.3f ms\n", att, t);
        REQUIRE (std::abs (t - att) < 0.05 * att + 1.0 / fs * 1000.0);
    }
    for (double rel : { 100.0, 300.0, 600.0, 1200.0 })
    {
        Params p; p.thresholdDb = -20.0; p.ratio = 10.0; p.attackMs = 1.0; p.releaseMs = rel;
        const int at = (int) (0.5 * fs);
        const auto gr = stepTrace (p, 0.0, -40.0, at, at + (int) (6.0 * fs));
        const double t = time63 (gr, at, 0.0);
        std::printf ("release %6.0f ms: measured %.1f ms\n", rel, t);
        REQUIRE (std::abs (t - rel) < 0.05 * rel);
    }
}

TEST_CASE ("Auto release: fast after a short burst, slow after sustained compression", "[auto]")
{
    Params p; p.thresholdDb = -20.0; p.ratio = 4.0; p.attackMs = 3.0; p.releaseMs = 0.0;
    double t[2];
    int k = 0;
    for (double burst : { 0.05, 5.0 })
    {
        const int start = 4800, end = start + (int) (burst * fs);
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
        std::vector<double> gr;
        for (int i = 0; i < end + (int) (8.0 * fs); ++i)
        {
            const double inDb = (i >= start && i < end) ? 0.0 : -40.0;
            float l = (float) dbToGain (inDb), r = l; float* ch[2] = { &l, &r }; e.process (ch, 1);
            gr.push_back (gainToDb (std::abs ((double) l)) - inDb);
        }
        t[k++] = time63 (gr, end, 0.0);
        std::printf ("auto release after a %.2f s burst: depth %.2f dB, 63 %% recovery %.0f ms\n", burst, gr[(size_t) end], t[k - 1]);
    }
    REQUIRE (t[0] < 200.0);
    REQUIRE (t[1] > 3.0 * t[0]);
}

TEST_CASE ("Mix 0 is the dry signal, makeup, block independence", "[mix]")
{
    std::vector<float> src (96000);
    unsigned long long seed = 9;
    for (auto& v : src) { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; v = (float) (0.8 * ((double) (seed >> 11) / 9007199254740992.0 - 0.5)); }
    {
        Engine e; e.prepare (fs, 512, 2); Params p; p.thresholdDb = -30.0; p.mix = 0.0; p.makeupDb = 6.0; e.snapParams (p);
        auto l = src, r = src; float* ch[2] = { l.data(), r.data() }; e.process (ch, (int) l.size());
        std::printf ("mix 0: output identical to input: %s\n", l == src ? "yes" : "no");
        REQUIRE (l == src);
    }
    Params p; p.thresholdDb = -24.0; p.ratio = 4.0; p.releaseMs = 0.0; p.makeupDb = 4.0; p.mix = 0.7; p.sidechainHpfHz = 90.0; p.topology = Topology::Feedback;
    auto run = [&] (int block)
    {
        Engine e; e.prepare (fs, 512, 2); e.snapParams (p);
        auto l = src, r = src;
        for (size_t i = 0; i < r.size(); ++i) r[i] *= 0.5f;
        for (int pos = 0; pos < (int) l.size(); pos += block) { const int n = std::min (block, (int) l.size() - pos); float* ch[2] = { l.data() + pos, r.data() + pos }; e.process (ch, n); }
        return l;
    };
    const auto ref = run (512);
    for (int b : { 1, 37, 4096 })
    {
        const auto o = run (b);
        double err = 0; for (size_t i = 0; i < o.size(); ++i) err = std::max (err, (double) std::abs (o[i] - ref[i]));
        std::printf ("block %4d: max difference %.3g\n", b, err);
        REQUIRE (err == 0.0);
    }
}
