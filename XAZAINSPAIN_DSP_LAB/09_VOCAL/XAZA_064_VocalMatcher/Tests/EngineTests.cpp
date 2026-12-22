// XAZA Vocal Matcher - engine tests (timing, pitch and level transfer). Synthetic "voice": syllables of harmonic tone with vowel formants, some with a
// noise consonant in front. The guide and the dub sing the same syllables with different timing, length, pitch and level.
#include <catch2/catch_test_macros.hpp>
#include "VocalMatcherEngine.h"
#include <cstdio>
#include <random>

using namespace xaza::vmt;

namespace
{
constexpr double fs = 48000.0;
struct Syl { double on, dur, f0; int vowel; bool consonant; double gainDb = 0.0; };

std::vector<float> sing (const std::vector<Syl>& syl, double seconds, double gain, double semis, unsigned seed)
{
    static const double F1[] = { 730, 270, 530, 570, 440 }, F2[] = { 1090, 2290, 1840, 840, 1020 };
    std::vector<float> x ((size_t) (seconds * fs), 0.0f);
    std::mt19937 rng (seed); std::normal_distribution<double> nd;
    for (const auto& s : syl)
    {
        const double f0 = s.f0 * std::exp2 (semis / 12.0);
        double ph = 0, lp = 0;
        const int a = (int) (s.on * fs), len = (int) (s.dur * fs);
        if (s.consonant)
            for (int i = 0; i < (int) (0.035 * fs); ++i)
            {
                const double w = nd (rng), hp = w - lp; lp = w;
                const int k = a - (int) (0.035 * fs) + i;
                if (k >= 0 && k < (int) x.size()) x[(size_t) k] += (float) (gain * std::pow (10.0, s.gainDb / 20.0) * 0.08 * hp * std::sin (xaza::dsp::pi * i / (0.035 * fs)));
            }
        for (int i = 0; i < len && a + i < (int) x.size(); ++i)
        {
            const double t = i / fs;
            const double env = std::min ({ 1.0, t / 0.01, (s.dur - t) / 0.03 });
            ph += f0 * std::exp2 (0.15 * std::sin (2 * xaza::dsp::pi * 5.0 * t) / 12.0) / fs; ph -= std::floor (ph);
            double v = 0;
            for (int h = 1; h * f0 < 5000.0; ++h)
            {
                const double hz = h * f0;
                const double amp = std::exp (-std::pow ((hz - F1[s.vowel]) / 150.0, 2)) + 0.5 * std::exp (-std::pow ((hz - F2[s.vowel]) / 200.0, 2)) + 0.02;
                v += amp * std::sin (2 * xaza::dsp::pi * h * ph) / std::sqrt ((double) h);
            }
            x[(size_t) (a + i)] += (float) (gain * std::pow (10.0, s.gainDb / 20.0) * 0.25 * env * v);
        }
    }
    return x;
}

std::vector<Syl> phrase()
{
    std::vector<Syl> s;
    const double durs[] = { 0.22, 0.35, 0.18, 0.40, 0.25, 0.30, 0.20, 0.45, 0.28, 0.33 };
    const double f0s[] = { 220, 247, 262, 220, 196, 247, 294, 262, 220, 196 };
    double t = 0.5;
    for (int i = 0; i < 10; ++i) { s.push_back ({ t, durs[i], f0s[i], i % 5, i % 3 == 0 }); t += durs[i] + 0.30 + 0.05 * (i % 4); }
    return s;
}

/** the dub: same syllables, each moved by up to +-120 ms and stretched by up to +-20 %. */
std::vector<Syl> dubPhrase (const std::vector<Syl>& g)
{
    const double shift[] = { 0.06, -0.08, 0.11, -0.04, 0.09, -0.11, 0.03, 0.12, -0.07, 0.05 };
    const double stretch[] = { 1.1, 0.85, 1.2, 0.9, 1.0, 1.15, 0.8, 0.95, 1.1, 0.88 };
    auto d = g;
    for (size_t i = 0; i < d.size(); ++i) { d[i].on += shift[i]; d[i].dur *= stretch[i]; }
    return d;
}

std::vector<float> runAligner (MatchEngine& e, const std::vector<float>& guide, const std::vector<float>& dub, int block, MatchEngine::Amounts amount,
                               AlignResult* res = nullptr, bool alignToo = true)
{
    const int n = (int) dub.size();
    auto pass = [&] (bool cap)
    {
        std::vector<float> y = dub;
        for (int i = 0; i < n; i += block)
        {
            const int len = std::min (block, n - i);
            float* io = y.data() + i; const float* gp = guide.data() + i;
            e.process (&io, 1, &gp, 1, len, i, true, cap, amount);
        }
        return y;
    };
    e.capture.clear(); e.reset();
    pass (true);
    AlignSettings s; s.maxShiftFrames = (int) std::lround (e.getMaxShiftSamples() * kFps / fs);
    const auto r = alignToo ? computeAlignment (e.capture, s) : AlignResult {};
    if (res) *res = r;
    e.setMap (r); e.reset();
    auto y = pass (false);
    y.erase (y.begin(), y.begin() + e.getLatency()); y.resize ((size_t) n, 0.0f);
    return y;
}

/** syllable onsets / ends from a 2 ms RMS envelope, threshold -30 dB from the peak. */
std::vector<std::pair<double, double>> segments (const std::vector<float>& x)
{
    const int hop = (int) (0.002 * fs);
    std::vector<double> env;
    for (size_t i = 0; i + (size_t) hop <= x.size(); i += (size_t) hop)
    {
        double e = 0; for (int j = 0; j < hop; ++j) e += (double) x[i + (size_t) j] * x[i + (size_t) j];
        env.push_back (10 * std::log10 (e / hop + 1e-20));
    }
    const double peak = *std::max_element (env.begin(), env.end()), th = peak - 30.0;
    std::vector<std::pair<double, double>> seg;
    bool on = false; double start = 0;
    for (size_t k = 0; k < env.size(); ++k)
    {
        if (! on && env[k] > th) { on = true; start = k * 0.002; }
        else if (on && env[k] < th)
        {
            // end only after 40 ms below threshold
            size_t j = k; while (j < env.size() && j < k + 20 && env[j] < th) ++j;
            if (j >= k + 20 || j == env.size()) { on = false; seg.push_back ({ start, k * 0.002 }); }
        }
    }
    return seg;
}

double periodHz (const std::vector<float>& x, double centre)
{
    const int c = (int) (centre * fs), w = (int) (0.04 * fs);
    double best = -1; int bl = 0;
    for (int lag = (int) (fs / 400); lag <= (int) (fs / 150); ++lag)
    {
        double xy = 0, xx = 1e-12, yy = 1e-12;
        for (int i = c - w / 2; i < c + w / 2; ++i) { xy += x[(size_t) i] * x[(size_t) (i + lag)]; xx += x[(size_t) i] * x[(size_t) i]; yy += x[(size_t) (i + lag)] * x[(size_t) (i + lag)]; }
        const double r = xy / std::sqrt (xx * yy);
        if (r > best) { best = r; bl = lag; }
    }
    // parabolic refinement
    auto r = [&] (int lag) { double xy = 0, xx = 1e-12, yy = 1e-12; for (int i = c - w / 2; i < c + w / 2; ++i) { xy += x[(size_t) i] * x[(size_t) (i + lag)]; xx += x[(size_t) i] * x[(size_t) i]; yy += x[(size_t) (i + lag)] * x[(size_t) (i + lag)]; } return xy / std::sqrt (xx * yy); };
    const double a = r (bl - 1), b = r (bl), cc = r (bl + 1), d = 0.5 * (a - cc) / (a - 2 * b + cc);
    return fs / (bl + d);
}
} // namespace

TEST_CASE ("dub syllables are moved onto the guide timing", "[align]")
{
    const auto gs = phrase(), ds = dubPhrase (gs);
    const auto guide = sing (gs, 8.5, 1.0, 0.0, 1), dub = sing (ds, 8.5, 0.6, 0.3, 2);
    MatchEngine e; e.prepare (fs, 1, 250.0);
    AlignResult r;
    const auto y = runAligner (e, guide, dub, 480, { 1, 0, 0 }, &r);
    REQUIRE (r.valid());
    const auto sg = segments (guide), sd = segments (dub), sy = segments (y);
    REQUIRE (sg.size() == 10); REQUIRE (sd.size() == 10); REQUIRE (sy.size() == 10);
    double before = 0, onMean = 0, onMax = 0, endMean = 0, endMax = 0;
    for (size_t i = 0; i < 10; ++i)
    {
        before += std::abs (sd[i].first - sg[i].first) / 10;
        const double eo = std::abs (sy[i].first - sg[i].first), ee = std::abs (sy[i].second - sg[i].second);
        onMean += eo / 10; onMax = std::max (onMax, eo); endMean += ee / 10; endMax = std::max (endMax, ee);
    }
    std::printf ("[MEDIDO] onset error before %.1f ms -> after mean %.1f ms max %.1f ms; end error mean %.1f ms max %.1f ms; map mean %.1f max %.1f ms\n",
                 before * 1e3, onMean * 1e3, onMax * 1e3, endMean * 1e3, endMax * 1e3, r.meanAbsMs, r.maxAbsMs);
    CHECK (before > 0.05);
    CHECK (onMean < 0.010); CHECK (onMax < 0.020);
    CHECK (endMean < 0.015); CHECK (endMax < 0.030);

    // pitch is kept (time alignment only): middle of each sung syllable, output vs dub
    double worst = 0;
    for (size_t i = 0; i < 10; ++i)
    {
        const double fy = periodHz (y, 0.5 * (sy[i].first + sy[i].second)), fd = periodHz (dub, 0.5 * (sd[i].first + sd[i].second));
        worst = std::max (worst, std::abs (1200.0 * std::log2 (fy / fd)));
    }
    std::printf ("[MEDIDO] pitch change through alignment: max %.2f cents\n", worst);
    CHECK (worst < 15.0);
}

TEST_CASE ("pitch of the guide is transferred to the aligned dub", "[pitch]")
{
    const auto gs = phrase(), ds = dubPhrase (gs);
    const auto guide = sing (gs, 8.5, 1.0, 0.0, 1), dub = sing (ds, 8.5, 0.6, 0.5, 2);    // dub sung 50 cents sharp
    MatchEngine e; e.prepare (fs, 1, 250.0);
    AlignResult r;
    const auto y = runAligner (e, guide, dub, 480, { 1, 1, 0 }, &r);
    const auto sg = segments (guide), sd = segments (dub), sy = segments (y);
    REQUIRE (sg.size() == 10); REQUIRE (sy.size() == 10);
    double before = 0, after = 0, worst = 0;
    for (size_t i = 0; i < 10; ++i)
    {
        const double fg = periodHz (guide, 0.5 * (sg[i].first + sg[i].second)), fy = periodHz (y, 0.5 * (sg[i].first + sg[i].second));
        const double fd = periodHz (dub, 0.5 * (sd[i].first + sd[i].second));
        auto fold = [] (double c) { return std::abs (c - 1200.0 * std::round (c / 1200.0)); };   // the period meter may jump an octave
        before += fold (1200.0 * std::log2 (fd / fg)) / 10; const double ey = fold (1200.0 * std::log2 (fy / fg));
        after += ey / 10; worst = std::max (worst, ey);
    }
    std::printf ("[MEDIDO] pitch vs guide (syllable middles): before %.1f ct -> after mean %.1f ct max %.1f ct; map mean %.1f ct\n", before, after, worst, r.meanAbsCents);
    CHECK (before > 40.0);
    CHECK (after < 8.0); CHECK (worst < 15.0);
}

TEST_CASE ("level contour of the guide is transferred", "[level]")
{
    const auto gs = phrase();
    auto ds = dubPhrase (gs);
    const double pattern[] = { 0, -6, 4, -3, 5, -5, 2, -2, 6, -4 };
    for (size_t i = 0; i < ds.size(); ++i) ds[i].gainDb = pattern[i];
    const auto guide = sing (gs, 8.5, 1.0, 0.0, 1), dub = sing (ds, 8.5, 0.6, 0.0, 2);
    MatchEngine e; e.prepare (fs, 1, 250.0);
    const auto y = runAligner (e, guide, dub, 480, { 1, 0, 1 });
    const auto sg = segments (guide), sd = segments (dub), sy = segments (y);
    REQUIRE (sy.size() == 10);
    auto rms = [] (const std::vector<float>& x, std::pair<double, double> seg)
    {
        const double a = seg.first + 0.25 * (seg.second - seg.first), b = seg.second - 0.25 * (seg.second - seg.first);
        double s = 1e-20; int n = 0; for (int i = (int) (a * fs); i < (int) (b * fs); ++i) { s += (double) x[(size_t) i] * x[(size_t) i]; ++n; }
        return 10 * std::log10 (s / n);
    };
    std::vector<double> db, da;
    for (size_t i = 0; i < 10; ++i) { db.push_back (rms (dub, sd[i]) - rms (guide, sg[i])); da.push_back (rms (y, sg[i]) - rms (guide, sg[i])); }
    auto spread = [] (std::vector<double> v) { double m = 0; for (double x : v) m += x / v.size(); double w = 0; for (double x : v) w = std::max (w, std::abs (x - m)); return w; };
    std::printf ("[MEDIDO] syllable level vs guide, max deviation from the mean: before %.2f dB -> after %.2f dB\n", spread (db), spread (da));
    CHECK (spread (db) > 4.0);
    CHECK (spread (da) < 1.5);
}

TEST_CASE ("identical takes, amount 0 and stopped transport give the exact delayed input", "[align][null]")
{
    const auto gs = phrase();
    const auto guide = sing (gs, 8.5, 1.0, 0.0, 1), dub = sing (dubPhrase (gs), 8.5, 0.6, 0.3, 2);
    auto nullDb = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        double e = 0, s = 1e-30; for (size_t i = 0; i < a.size(); ++i) { e += std::pow ((double) a[i] - b[i], 2); s += (double) b[i] * b[i]; }
        return e <= 0 ? -300.0 : 10 * std::log10 (e / s);
    };
    MatchEngine e; e.prepare (fs, 1, 250.0);
    AlignResult r;
    const auto same = runAligner (e, guide, guide, 480, { 1, 1, 1 }, &r);
    const double n1 = nullDb (same, guide);
    const auto zero = runAligner (e, guide, dub, 480, { 0, 0, 0 });
    const double n2 = nullDb (zero, dub);
    // stopped transport: the map is not applied
    std::vector<float> y = dub;
    e.reset();
    for (int i = 0; i < (int) y.size(); i += 480) { float* io = y.data() + i; const float* gp = guide.data() + i; e.process (&io, 1, &gp, 1, std::min (480, (int) y.size() - i), i, false, false, { 1, 1, 1 }); }
    y.erase (y.begin(), y.begin() + e.getLatency()); y.resize (dub.size(), 0.0f);
    const double n3 = nullDb (y, dub);
    std::printf ("[MEDIDO] identical takes: map max %.2f ms, residual %.1f dB; amount 0: %.1f dB; transport stopped: %.1f dB\n", r.maxAbsMs, n1, n2, n3);
    CHECK (r.maxAbsMs < 1.0);
    CHECK (n1 < -200.0); CHECK (n2 < -200.0); CHECK (n3 < -200.0);
}

TEST_CASE ("a constant late dub is pulled back to the guide", "[align]")
{
    const auto gs = phrase();
    auto ds = gs; for (auto& s : ds) s.on += 0.080;
    const auto guide = sing (gs, 8.5, 1.0, 0.0, 1), dub = sing (ds, 8.5, 0.6, 0.0, 1);
    MatchEngine e; e.prepare (fs, 1, 125.0);
    const auto y = runAligner (e, guide, dub, 256, { 1, 0, 0 });
    // lag of the best cross-correlation between output and guide over 1.0 - 5.5 s
    const int a = (int) (1.0 * fs), b = (int) (7.5 * fs), maxLag = (int) (0.1 * fs);
    int bestLag = 0; double best = -1e300;
    for (int lag = -maxLag; lag <= maxLag; ++lag)
    {
        double xy = 0; for (int i = a; i < b; i += 2) xy += (double) y[(size_t) (i + lag)] * guide[(size_t) i];
        if (xy > best) { best = xy; bestLag = lag; }
    }
    std::printf ("[MEDIDO] constant 80 ms late dub: residual lag %.2f ms\n", bestLag * 1000.0 / fs);
    CHECK (std::abs (bestLag) <= (int) (0.001 * fs));
}

TEST_CASE ("result does not depend on the host block size", "[align]")
{
    const auto gs = phrase();
    const auto guide = sing (gs, 8.5, 1.0, 0.0, 1), dub = sing (dubPhrase (gs), 8.5, 0.6, 0.3, 2);
    MatchEngine e1, e2; e1.prepare (fs, 1, 250.0); e2.prepare (fs, 1, 250.0);
    const auto y1 = runAligner (e1, guide, dub, 480, { 1, 1, 1 }), y2 = runAligner (e2, guide, dub, 37, { 1, 1, 1 });
    double md = 0; for (size_t i = 0; i < y1.size(); ++i) md = std::max (md, (double) std::abs (y1[i] - y2[i]));
    std::printf ("[MEDIDO] blocks 480 vs 37: max difference %.3g\n", md);
    CHECK (md == 0.0);
}
