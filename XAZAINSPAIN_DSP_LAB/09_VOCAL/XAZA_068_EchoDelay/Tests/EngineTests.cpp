// XAZA Echo Delay - engine tests: echo time (free and from tempo), feedback ratio, ping-pong alternation,
// loop filter per repeat vs prediction, wow pitch deviation vs setting, ducking, stability, mix 0, block size.
#include <catch2/catch_test_macros.hpp>
#include "EchoDelayEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::ech;

namespace
{
constexpr double fs = 48000.0;

struct Out { std::vector<float> l, r; };

Out run (Settings s, std::vector<float> inL, std::vector<float> inR, int block = 512)
{
    EchoEngine e; e.prepare (fs); e.setSettings (s); e.reset();
    for (size_t i = 0; i < inL.size(); i += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, inL.size() - i);
        e.process (inL.data() + i, inR.data() + i, n);
    }
    return { inL, inR };
}

Out impulse (Settings s, double seconds)
{
    s.mix = 1.0f;
    std::vector<float> x ((size_t) (seconds * fs), 0.0f); x[0] = 1.0f;
    return run (s, x, x);
}

Settings clean()
{
    Settings s; s.character = Character::Clean; s.wow = s.flutter = 0.0f; s.lowCut = 20.0f; s.highCut = 20000.0f; s.drive = 0.0f;
    return s;
}

double energy (const std::vector<float>& x, size_t a, size_t b)
{
    double e = 0; for (size_t i = a; i < std::min (b, x.size()); ++i) e += (double) x[i] * x[i]; return e;
}

size_t peakIndex (const std::vector<float>& x, size_t a, size_t b)
{
    size_t k = a; for (size_t i = a; i < std::min (b, x.size()); ++i) if (std::abs (x[i]) > std::abs (x[k])) k = i; return k;
}
}

TEST_CASE ("echo time and tempo-synced time are sample-exact", "[time]")
{
    for (float ms : { 1.0f, 125.0f, 500.0f, 1999.0f })
    {
        Settings s = clean(); s.timeMsL = ms; s.feedback = 0.0f;
        const auto o = impulse (s, ms * 0.001 + 0.05);
        const size_t k = peakIndex (o.l, 0, o.l.size()), want = (size_t) std::lround (ms * 0.001 * fs);
        std::printf ("[MEDIDO] time %.0f ms: echo at sample %zu (expected %zu), peak %.6f\n", ms, k, want, o.l[k]);
        CHECK (k == want);
        CHECK (std::abs (o.l[k] - 1.0f) < 1e-5f);
    }
    // 120 BPM, dotted eighth = 0.75 beat = 375 ms (the processor computes ms = 60000 / bpm * beats)
    Settings s = clean(); s.timeMsL = (float) (60000.0 / 120.0 * 0.75); s.feedback = 0.0f;
    const auto o = impulse (s, 0.5);
    std::printf ("[MEDIDO] 120 BPM dotted 1/8: echo at %.3f ms\n", peakIndex (o.l, 0, o.l.size()) / fs * 1000);
    CHECK (peakIndex (o.l, 0, o.l.size()) == 18000);
}

TEST_CASE ("feedback sets the ratio between repeats", "[feedback]")
{
    for (float fb : { 0.25f, 0.5f, 0.9f })
    {
        Settings s = clean(); s.timeMsL = 100.0f; s.feedback = fb;
        const auto o = impulse (s, 0.65);
        const size_t T = 4800;
        double worst = 0;
        for (int k = 1; k <= 4; ++k)
        {
            const double e1 = energy (o.l, k * T - 100, k * T + 100), e2 = energy (o.l, (k + 1) * T - 100, (k + 1) * T + 100);
            const double ratioDb = 10 * std::log10 (e2 / e1);
            worst = std::max (worst, std::abs (ratioDb - 20 * std::log10 (fb)));
        }
        std::printf ("[MEDIDO] feedback %.2f: repeat-to-repeat ratio error max %.4f dB (target %.2f dB)\n", fb, worst, 20 * std::log10 (fb));
        CHECK (worst < 0.05);
    }
}

TEST_CASE ("ping-pong alternates channels; dual keeps two times", "[modes]")
{
    Settings s = clean(); s.mode = Mode::PingPong; s.timeMsL = 100.0f; s.feedback = 0.5f;
    const auto o = impulse (s, 0.45);
    const double l1 = energy (o.l, 4700, 4900), r1 = energy (o.r, 4700, 4900), l2 = energy (o.l, 9500, 9700), r2 = energy (o.r, 9500, 9700);
    std::printf ("[MEDIDO] ping-pong: echo 1 L/R %.1f dB, echo 2 R/L %.1f dB, echo 2 / echo 1 %.2f dB\n",
                 10 * std::log10 (l1 / (r1 + 1e-30)), 10 * std::log10 (r2 / (l2 + 1e-30)), 10 * std::log10 (r2 / l1));
    CHECK (10 * std::log10 (l1 / (r1 + 1e-30)) > 60);
    CHECK (10 * std::log10 (r2 / (l2 + 1e-30)) > 60);
    CHECK (std::abs (10 * std::log10 (r2 / l1) - 20 * std::log10 (0.5)) < 0.05);   // mono sum of the unit impulse in both = 1

    Settings d = clean(); d.mode = Mode::Dual; d.timeMsL = 100.0f; d.timeMsR = 150.0f; d.feedback = 0.0f;
    const auto od = impulse (d, 0.2);
    std::printf ("[MEDIDO] dual: L echo at %zu, R echo at %zu\n", peakIndex (od.l, 0, od.l.size()), peakIndex (od.r, 0, od.r.size()));
    CHECK (peakIndex (od.l, 0, od.l.size()) == 4800);
    CHECK (peakIndex (od.r, 0, od.r.size()) == 7200);
}

TEST_CASE ("loop filters shape each repeat as predicted", "[filters]")
{
    // tones through the delay: level of repeat k at hz = k * (passDb + feedback dB) (+ first pass), measured on steady sine bursts
    for (auto ch : { Character::Clean, Character::Tape, Character::LoFi })
    {
        Settings s = clean(); s.character = ch; s.drive = 0.0f; s.lowCut = 200.0f; s.highCut = 5000.0f; s.timeMsL = 50.0f; s.feedback = 0.7f; s.mix = 1.0f;
        double worst = 0;
        for (double hz : { 100.0, 1000.0, 8000.0 })
        {
            // a 40 ms burst at -40 dBFS (small signal: curve is linear)
            std::vector<float> x ((size_t) (0.4 * fs), 0.0f);
            for (size_t i = 0; i < (size_t) (0.04 * fs); ++i) x[i] = 0.01f * (float) std::sin (2 * xaza::dsp::pi * hz * i / fs);
            const auto o = run (s, x, x);
            auto rms = [&] (const std::vector<float>& v, double t0) { return std::sqrt (energy (v, (size_t) ((t0 + 0.01) * fs), (size_t) ((t0 + 0.03) * fs)) / (0.02 * fs)); };
            const double in = rms (x, 0.0);
            for (int k = 1; k <= 3; ++k)
            {
                const double got = 20 * std::log10 (rms (o.l, 0.05 * k) / in);
                const double want = k * EchoEngine::passDb (s, hz, fs) + (k - 1) * 20 * std::log10 (s.feedback);
                worst = std::max (worst, std::abs (got - want));
                if (k == 3) std::printf ("[MEDIDO] char %d %5.0f Hz repeat 3: %.2f dB (predicted %.2f)\n", (int) ch, hz, got, want);
            }
        }
        CHECK (worst < 0.5);
    }
}

TEST_CASE ("wow sets the pitch deviation of the echoes", "[wow]")
{
    // 1 kHz tone, wow only (flutter 0): instantaneous frequency from zero-crossing intervals of the wet signal
    for (float w : { 0.5f, 1.0f })
    {
        Settings s = clean(); s.wow = w; s.timeMsL = 300.0f; s.feedback = 0.0f; s.mix = 1.0f;
        std::vector<float> x ((size_t) (5.0 * fs));
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * (float) std::sin (2 * xaza::dsp::pi * 1000.0 * i / fs);
        const auto o = run (s, x, x);
        double prev = -1, fmin = 1e9, fmax = 0;
        for (size_t i = (size_t) (1.0 * fs); i + 1 < o.l.size(); ++i)
            if (o.l[i] <= 0 && o.l[i + 1] > 0)
            {
                const double t = i + o.l[i] / (o.l[i] - o.l[i + 1]);
                if (prev > 0) { const double f = fs / (t - prev); fmin = std::min (fmin, f); fmax = std::max (fmax, f); }
                prev = t;
            }
        const double devPct = 100.0 * (fmax - fmin) / 2000.0;
        std::printf ("[MEDIDO] wow %.1f: pitch deviation +/-%.3f %% (setting %.3f %%)\n", w, devPct, 0.5 * w);
        CHECK (std::abs (devPct / (0.5 * w) - 1.0) < 0.1);
    }
}

TEST_CASE ("ducking, mix 0, stability and block size", "[basic]")
{
    std::mt19937 rng (7); std::normal_distribution<float> nd (0.0f, 0.3f);
    // ducking: steady 0 dBFS-peak tone -> echoes lowered by the full ducking range
    {
        Settings s = clean(); s.timeMsL = 100.0f; s.feedback = 0.0f; s.mix = 1.0f;
        std::vector<float> x ((size_t) (1.0 * fs));
        for (size_t i = 0; i < x.size(); ++i) x[i] = (float) std::sin (2 * xaza::dsp::pi * 500.0 * i / fs);
        const auto a = run (s, x, x);
        s.ducking = 0.5f;
        const auto b = run (s, x, x);
        const double d = 10 * std::log10 (energy (b.l, 24000, 48000) / energy (a.l, 24000, 48000));
        std::printf ("[MEDIDO] ducking 50 %% with a 0 dBFS tone: echoes %.2f dB (expected -12)\n", d);
        CHECK (std::abs (d + 12.0) < 0.3);
    }
    {
        Settings s; s.mix = 0.0f;
        std::vector<float> x ((size_t) fs); for (auto& v : x) v = nd (rng);
        const auto o = run (s, x, x);
        float md = 0; for (size_t i = 0; i < x.size(); ++i) md = std::max (md, std::abs (o.l[i] - x[i]));
        std::printf ("[MEDIDO] mix 0: max difference to input %g\n", md);
        CHECK (md == 0.0f);
    }
    for (auto ch : { Character::Clean, Character::Tape, Character::Analog, Character::LoFi })
    {
        Settings s; s.character = ch; s.feedback = 1.0f; s.drive = 1.0f; s.lowCut = 20.0f; s.highCut = 20000.0f; s.timeMsL = 30.0f; s.mix = 1.0f; s.wow = s.flutter = 1.0f;
        std::vector<float> x ((size_t) (20.0 * fs)); for (auto& v : x) v = std::clamp (nd (rng) * 3.0f, -1.0f, 1.0f);
        const auto o = run (s, x, x);
        float pk = 0; bool fin = true;
        for (float v : o.l) { pk = std::max (pk, std::abs (v)); fin = fin && std::isfinite (v); }
        std::printf ("[MEDIDO] char %d feedback 100 %% drive max, 20 s full-scale noise: peak %.2f, finite %d\n", (int) ch, pk, (int) fin);
        CHECK (fin);
        CHECK (pk < 6.0f);
    }
    {
        Settings s; s.mode = Mode::PingPong; s.feedback = 0.6f; s.wow = s.flutter = 0.7f;
        std::vector<float> x ((size_t) fs), y ((size_t) fs); for (auto& v : x) v = nd (rng); for (auto& v : y) v = nd (rng);
        const auto a = run (s, x, y, 480), b = run (s, x, y, 37);
        float md = 0; for (size_t i = 0; i < x.size(); ++i) md = std::max ({ md, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
        std::printf ("[MEDIDO] blocks 480 vs 37: max difference %g\n", md);
        CHECK (md == 0.0f);
    }
}
