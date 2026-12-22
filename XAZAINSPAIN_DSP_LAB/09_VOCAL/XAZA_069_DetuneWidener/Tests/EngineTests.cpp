// XAZA Detune Widener - engine tests: pitch of each voice vs Detune, voice delay, voice level (equal-power windows),
// focus high-pass vs prediction, stereo decorrelation and width 0, mix 0 exact, block-size independence.
#include <catch2/catch_test_macros.hpp>
#include "DetuneWidenerEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::dtw;

namespace
{
constexpr double fs = 48000.0;
struct Out { std::vector<float> l, r; };

Out run (Settings s, std::vector<float> l, std::vector<float> r, int block = 512)
{
    WidenerEngine e; e.prepare (fs); e.setSettings (s); e.reset();
    for (size_t i = 0; i < l.size(); i += (size_t) block)
        e.process (l.data() + i, r.data() + i, (int) std::min<size_t> ((size_t) block, l.size() - i));
    return { l, r };
}

std::vector<float> sine (double hz, double sec, float a = 0.5f)
{
    std::vector<float> x ((size_t) (sec * fs)); for (size_t i = 0; i < x.size(); ++i) x[i] = a * (float) std::sin (2 * xaza::dsp::pi * hz * i / fs); return x;
}

/** frequency of the strongest component by a fine DFT search around f0 (Hann window) */
double peakFreq (const std::vector<float>& x, size_t a, size_t b, double f0)
{
    double best = 0, bf = f0;
    for (double f = f0 - 25; f <= f0 + 25; f += 0.01)
    {
        double re = 0, im = 0; const size_t N = b - a;
        for (size_t i = 0; i < N; i += 2)
        {
            const double w = 0.5 - 0.5 * std::cos (2 * xaza::dsp::pi * i / N), ph = 2 * xaza::dsp::pi * f * (double) (a + i) / fs;
            re += w * x[a + i] * std::cos (ph); im += w * x[a + i] * std::sin (ph);
        }
        if (re * re + im * im > best) { best = re * re + im * im; bf = f; }
    }
    return bf;
}

double rms (const std::vector<float>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
}

TEST_CASE ("each voice is shifted by the Detune amount", "[pitch]")
{
    for (float c : { 5.0f, 15.0f, 30.0f })
    {
        Settings s; s.detuneCents = c; s.mix = 1.0f; s.focusHz = 20.0f; s.width = 1.0f;
        const auto x = sine (1000.0, 1.2);
        const auto o = run (s, x, x);
        const double fl = peakFreq (o.l, 9600, 57600, 1000.0), fr = peakFreq (o.r, 9600, 57600, 1000.0);
        const double cl = 1200 * std::log2 (fl / 1000.0), cr = 1200 * std::log2 (fr / 1000.0);
        std::printf ("[MEDIDO] detune %.0f cents: L %.2f Hz (%+.2f cents), R %.2f Hz (%+.2f cents)\n", c, fl, cl, fr, cr);
        CHECK (std::abs (cl - c) < 0.5);
        CHECK (std::abs (cr + c) < 0.5);
    }
}

TEST_CASE ("voice delay = window centre + Delay at 0 cents", "[delay]")
{
    for (float d : { 0.0f, 12.0f, 30.0f })
    {
        Settings s; s.detuneCents = 0.0f; s.delayMs = d; s.mix = 1.0f; s.focusHz = 20.0f;
        std::vector<float> x ((size_t) (0.1 * fs), 0.0f); x[0] = 1.0f;
        const auto o = run (s, x, x);
        size_t k = 0; for (size_t i = 0; i < o.l.size(); ++i) if (std::abs (o.l[i]) > std::abs (o.l[k])) k = i;
        WidenerEngine e; e.prepare (fs); e.setSettings (s);
        const size_t want = (size_t) std::lround (e.averageDelayMs() * 0.001 * fs) + 1;
        std::printf ("[MEDIDO] delay %.0f ms: impulse at sample %zu (model %zu = %.1f ms + 1), peak %.5f\n", d, k, want, e.averageDelayMs(), o.l[k]);
        CHECK (k == want);
        CHECK (std::abs (o.l[k] - 1.0f) < 1e-4f);
    }
}

TEST_CASE ("voice level stays constant for wideband input", "[level]")
{
    std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, 0.2f);
    std::vector<float> x ((size_t) (3.0 * fs)); for (auto& v : x) v = nd (rng);
    double worst = 0;
    for (auto st : { Style::Fixed, Style::Spread, Style::Drift })
    {
        Settings s; s.style = st; s.detuneCents = 20.0f; s.mix = 1.0f; s.focusHz = 20.0f;
        const auto o = run (s, x, x);
        // 50 ms windows: worst deviation of the voice level from the input level
        double lo = 1e9, hi = -1e9;
        for (size_t a = (size_t) (0.2 * fs); a + 2400 <= x.size(); a += 2400)
        {
            const double d = 20 * std::log10 (rms (o.l, a, a + 2400) / rms (x, a, a + 2400));
            lo = std::min (lo, d); hi = std::max (hi, d);
        }
        const double mean = 20 * std::log10 (rms (o.l, 9600, x.size()) / rms (x, 9600, x.size()));
        std::printf ("[MEDIDO] style %d, noise: mean voice level %+.2f dB, 50 ms windows %+.2f..%+.2f dB\n", (int) st, mean, lo, hi);
        worst = std::max (worst, std::abs (mean));
        CHECK (hi - lo < 2.5);
    }
    CHECK (worst < 1.2);   // white noise: the cubic fractional read rolls off the top octave (about -0.9 dB in total)
}

TEST_CASE ("focus high-pass keeps the bass out of the voices", "[focus]")
{
    for (double hz : { 50.0, 150.0, 1000.0 })
    {
        Settings s; s.detuneCents = 0.0f; s.mix = 1.0f; s.focusHz = 200.0f;
        const auto x = sine (hz, 1.0);
        const auto o = run (s, x, x);
        const double got = 20 * std::log10 (rms (o.l, 24000, 48000) / rms (x, 24000, 48000));
        const double want = xaza::dsp::designBiquad (xaza::dsp::FilterType::HighPass, fs, 200.0).magnitudeDb (hz, fs);
        std::printf ("[MEDIDO] focus 200 Hz, %.0f Hz: voices %.2f dB (predicted %.2f)\n", hz, got, want);
        CHECK (std::abs (got - want) < 0.2);
    }
}

TEST_CASE ("stereo, mix 0 and block size", "[basic]")
{
    std::mt19937 rng (5); std::normal_distribution<float> nd (0.0f, 0.2f);
    std::vector<float> x ((size_t) (2.0 * fs)); for (auto& v : x) v = nd (rng);
    {
        Settings s; s.detuneCents = 12.0f; s.mix = 1.0f; s.focusHz = 20.0f;
        const auto o = run (s, x, x);
        double sl = 0, sr = 0, slr = 0;
        for (size_t i = 9600; i < x.size(); ++i) { sl += (double) o.l[i] * o.l[i]; sr += (double) o.r[i] * o.r[i]; slr += (double) o.l[i] * o.r[i]; }
        const double corr = slr / std::sqrt (sl * sr);
        s.width = 0.0f;
        const auto m = run (s, x, x);
        float md = 0; for (size_t i = 0; i < x.size(); ++i) md = std::max (md, std::abs (m.l[i] - m.r[i]));
        std::printf ("[MEDIDO] mono noise in: voice L/R correlation %.3f; width 0 max L-R %g\n", corr, md);
        CHECK (corr < 0.5);
        CHECK (md == 0.0f);
    }
    {
        Settings s; s.mix = 0.0f;
        const auto o = run (s, x, x);
        float md = 0; for (size_t i = 0; i < x.size(); ++i) md = std::max (md, std::abs (o.l[i] - x[i]));
        std::printf ("[MEDIDO] mix 0: max difference to input %g\n", md);
        CHECK (md == 0.0f);
    }
    {
        Settings s; s.style = Style::Drift; s.detuneCents = 20.0f; s.mix = 0.6f;
        std::vector<float> y ((size_t) (2.0 * fs)); for (auto& v : y) v = nd (rng);
        const auto a = run (s, x, y, 480), b = run (s, x, y, 37);
        float md = 0; for (size_t i = 0; i < x.size(); ++i) md = std::max ({ md, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
        std::printf ("[MEDIDO] blocks 480 vs 37: max difference %g\n", md);
        CHECK (md == 0.0f);
    }
}
