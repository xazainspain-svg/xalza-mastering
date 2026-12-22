// XAZA Bucket Delay - engine tests: echo = delayed, filtered impulse (model exact); bandwidth tracks the delay time;
// feedback ratio; ping-pong; modulation pitch deviation vs setting; stability above 100 % feedback; mix 0; blocks.
#include <catch2/catch_test_macros.hpp>
#include "BucketDelayEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::bbd;
using namespace xaza;

namespace
{
constexpr double fs = 48000.0;

struct Out { std::vector<float> l, r; };

Out run (Settings s, std::vector<float> inL, std::vector<float> inR, int block = 512)
{
    BucketEngine e; e.prepare (fs); e.setSettings (s); e.reset();
    for (size_t i = 0; i < inL.size(); i += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, inL.size() - i);
        e.process (inL.data() + i, inR.data() + i, n);
    }
    return { inL, inR };
}

Settings linear()
{
    Settings s; s.modCents = 0.0f; s.lowCut = 20.0f; s.drive = 0.0f; s.feedback = 0.0f; s.mix = 1.0f;
    return s;
}

double sineAmp (const std::vector<float>& x, size_t a, size_t b, double hz)
{
    double c = 0, si = 0;
    for (size_t i = a; i < b; ++i) { const double w = dsp::twoPi * hz * (double) i / fs; c += x[i] * std::cos (w); si += x[i] * std::sin (w); }
    return 2.0 * std::sqrt (c * c + si * si) / (double) (b - a);
}
}

TEST_CASE ("first echo = input delayed by T through the 8th-order loop filter (model exact)", "[model]")
{
    for (auto st : { Stages::Short, Stages::Long })
        for (float ms : { 40.0f, 300.0f, 1200.0f })
        {
            Settings s = linear(); s.stages = st; s.timeMsL = ms;
            const int D = (int) std::lround (ms * 0.001 * fs), n = D + 4800;
            std::vector<float> x ((size_t) n, 0.0f); x[0] = 1.0f;
            const auto o = run (s, x, x);
            // prediction: same two Butterworth sections twice (write + read), delayed by D
            const double fc = BucketEngine::bandwidthHz (st, ms, fs);
            dsp::Biquad b[4];
            for (int k = 0; k < 4; ++k) b[k].setCoeffs (dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, k % 2 == 0 ? 0.5411961001461970 : 1.3065629648763766));
            double worst = 0, peak = 0; bool silentBefore = true;
            for (int i = 0; i < n; ++i)
            {
                double v = i == 0 ? 1.0 : 0.0;
                for (auto& f : b) v = f.process (v);
                const double got = i + D < n ? o.l[(size_t) (i + D)] : v;
                worst = std::max (worst, std::abs (got - v)); peak = std::max (peak, std::abs (v));
                if (i < D && o.l[(size_t) i] != 0.0f) silentBefore = false;
            }
            std::printf ("[MEDIDO] %s line, %.0f ms: bandwidth %.0f Hz, max |echo - model| %.2e (model peak %.3f)\n", st == Stages::Short ? "2048" : "8192", ms, fc, worst, peak);
            CHECK (worst < 1e-5);
            CHECK (silentBefore);
        }
}

TEST_CASE ("bandwidth follows the delay time: -6.02 dB at f_c = 0.2 N / T", "[bandwidth]")
{
    for (float ms : { 100.0f, 300.0f, 900.0f })
    {
        Settings s = linear(); s.stages = Stages::Medium; s.timeMsL = ms;
        const double fc = BucketEngine::bandwidthHz (s.stages, ms, fs);
        double got[2];
        int k = 0;
        for (double hz : { 50.0, fc })
        {
            const int n = (int) ((ms * 0.001 + 0.6) * fs);
            std::vector<float> x ((size_t) n);
            for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (0.5 * std::sin (dsp::twoPi * hz * i / fs));
            auto o = run (s, x, x);
            const size_t a = (size_t) (n - (int) (0.3 * fs));
            got[k++] = dsp::gainToDb (sineAmp (o.l, a, (size_t) n, hz) / 0.5);
        }
        const double rel = got[1] - got[0], want = BucketEngine::passDb (s, fc, fs) - BucketEngine::passDb (s, 50.0, fs);
        std::printf ("[MEDIDO] 4096 line, %.0f ms: f_c %.0f Hz, echo at f_c %.2f dB vs 50 Hz (prediction %.2f)\n", ms, fc, rel, want);
        CHECK (std::abs (rel - want) < 0.05);
        CHECK (std::abs (rel + 6.02) < 0.1);
    }
}

TEST_CASE ("feedback ratio between repeats and ping-pong alternation", "[feedback]")
{
    Settings s = linear(); s.stages = Stages::Long; s.timeMsL = 100.0f; s.feedback = 0.5f;
    const int D = 4800, n = 6 * D;
    std::vector<float> x ((size_t) n, 0.0f);
    for (int i = 0; i < 960; ++i) x[(size_t) i] = (float) (0.5 * std::sin (dsp::twoPi * 300.0 * i / fs) * std::sin (dsp::pi * i / 960.0));
    auto o = run (s, x, x);
    auto e = [&] (const std::vector<float>& v, int k) { double a = 0; for (int i = k * D; i < k * D + 1400; ++i) a += (double) v[(size_t) i] * v[(size_t) i]; return a; };
    double worst = 0;
    for (int k = 1; k < 4; ++k)
    {
        const double r = 10 * std::log10 (e (o.l, k + 1) / e (o.l, k)), want = 20 * std::log10 (0.5) + BucketEngine::passDb (s, 300.0, fs);
        worst = std::max (worst, std::abs (r - want));
    }
    std::printf ("[MEDIDO] feedback 50 %%: repeat-to-repeat ratio error %.4f dB (expected %.3f dB per repeat)\n", worst, 20 * std::log10 (0.5) + BucketEngine::passDb (s, 300.0, fs));
    CHECK (worst < 0.02);

    s.mode = Mode::PingPong; s.feedback = 1.0f;
    auto p = run (s, x, std::vector<float> ((size_t) n, 0.0f));
    const double l1 = e (p.l, 1), r1 = e (p.r, 1), l2 = e (p.l, 2), r2 = e (p.r, 2);
    std::printf ("[MEDIDO] ping-pong (input L only): echo 1 energy L %.3g / R %.3g, echo 2 L %.3g / R %.3g\n", l1, r1, l2, r2);
    CHECK (l1 > 1000 * r1);
    CHECK (r2 > 1000 * l2);
}

TEST_CASE ("modulation: peak pitch deviation equals the cents setting", "[mod]")
{
    for (float cents : { 5.0f, 25.0f })
    {
        Settings s = linear(); s.stages = Stages::Long; s.timeMsL = 200.0f; s.modRate = 1.0f; s.modCents = cents;
        const int n = (int) (3.2 * fs);
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (0.5 * std::sin (dsp::twoPi * 1000.0 * i / fs));
        auto o = run (s, x, x);
        // instantaneous frequency from zero crossings over the last 2 s (two LFO cycles)
        double lo = 1e9, hi = 0, prev = -1;
        for (int i = (int) (1.2 * fs); i < n - 1; ++i)
            if (o.l[(size_t) i] <= 0 && o.l[(size_t) i + 1] > 0)
            {
                const double t = i + o.l[(size_t) i] / (o.l[(size_t) i] - o.l[(size_t) i + 1]);
                if (prev > 0) { const double f = fs / (t - prev); lo = std::min (lo, f); hi = std::max (hi, f); }
                prev = t;
            }
        const double up = 1200 * std::log2 (hi / 1000.0), dn = 1200 * std::log2 (1000.0 / lo);
        std::printf ("[MEDIDO] modulation %.0f cents @1 Hz: measured +%.2f / -%.2f cents\n", cents, up, dn);
        CHECK (std::abs (up - cents) < 0.1 * cents + 0.3);
        CHECK (std::abs (dn - cents) < 0.1 * cents + 0.3);
    }
}

TEST_CASE ("stable above 100 % feedback, mix 0 exact, block size independent", "[safety]")
{
    std::mt19937 rng (3); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    const int n = (int) (10 * fs);
    std::vector<float> x ((size_t) n);
    for (auto& v : x) v = u (rng);
    for (float dr : { 0.0f, 1.0f })
    {
        Settings s; s.feedback = 1.2f; s.drive = dr; s.timeMsL = 50.0f; s.stages = Stages::Long; s.modCents = 50.0f; s.modRate = 10.0f; s.mix = 1.0f;
        auto o = run (s, x, x);
        double pk = 0; bool finite = true;
        for (float v : o.l) { pk = std::max (pk, (double) std::abs (v)); finite = finite && std::isfinite (v); }
        std::printf ("[MEDIDO] feedback 120 %%, drive %.0f %%, full-scale noise 10 s: peak %.2f, finite %d\n", dr * 100, pk, (int) finite);
        CHECK (finite); CHECK (pk < 8.0);
    }
    Settings s; s.mix = 0.0f; s.drive = 0.5f;
    auto o = run (s, x, x);
    double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::abs (o.l[i] - x[i]));
    std::printf ("[MEDIDO] mix 0: max difference to input %.3g\n", d);
    CHECK (d == 0.0);
    Settings t; t.mode = Mode::Dual; t.timeMsR = 410.0f; t.modCents = 10.0f; t.drive = 0.4f; t.feedback = 0.6f;
    auto a = run (t, x, x, 480), b = run (t, x, x, 37);
    double db = 0; for (size_t i = 0; i < x.size(); ++i) db = std::max ({ db, (double) std::abs (a.l[i] - b.l[i]), (double) std::abs (a.r[i] - b.r[i]) });
    std::printf ("[MEDIDO] blocks 480 vs 37: max difference %.3g\n", db);
    CHECK (db == 0.0);
}
