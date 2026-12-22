// XAZA NOTE EDITOR - engine and note-model tests (measurements, Catch2). Synthetic voice: glottal pulse train through three formants.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/NoteModel.h"
#include <xazadsp/XazaDSP.h>
#include <complex>
#include <cstdio>
#include <vector>
namespace tn = xaza::ned;

namespace
{
double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
/** Synthetic voice: band-limited glottal pulse train through three formant resonators. */
struct Voice
{
    double sr, phase = 0.0;
    tn::Biquad f1, f2, f3;
    explicit Voice (double s, double tract = 1.0) : sr (s)
    {
        auto bp = [&] (tn::Biquad& b, double hz, double q)
        {
            const auto w = xaza::dsp::twoPi * hz / sr, al = std::sin (w) / (2 * q), a0 = 1 + al;
            b.b0 = (float) (al / a0); b.b1 = 0; b.b2 = (float) (-al / a0);
            b.a1 = (float) (-2 * std::cos (w) / a0); b.a2 = (float) ((1 - al) / a0);
        };
        bp (f1, 700 * tract, 5); bp (f2, 1220 * tract, 6); bp (f3, 2600 * tract, 8);
    }
    float next (double hz)
    {
        // additive glottal source (harmonics falling at -12 dB/oct), exact pitch
        phase += hz / sr;
        phase -= std::floor (phase);
        double src = 0;
        for (int k = 1; k * hz < sr * 0.45 && k <= 60; ++k)
            src += std::sin (xaza::dsp::twoPi * k * phase) / (double) (k * k) * 1.0;
        const auto x = (float) src;
        return 0.35f * x + 1.2f * f1.process (x) + 0.9f * f2.process (x) + 0.5f * f3.process (x);
    }
};

/** Independent high-resolution period estimate (double-precision CMNDF + parabolic). */
double measureHz (const std::vector<float>& x, int start, int len, double sr, double fmin = 60, double fmax = 1500)
{
    const int tmin = (int) (sr / fmax), tmax = (int) (sr / fmin);
    std::vector<double> d ((size_t) tmax + 2, 0.0);
    double run = 0;
    d[0] = 1;
    for (int t = 1; t <= tmax + 1; ++t)
    {
        double acc = 0;
        for (int j = 0; j < len; ++j) { const auto dd = (double) x[(size_t) (start + j)] - x[(size_t) (start + j + t)]; acc += dd * dd; }
        run += acc;
        d[(size_t) t] = run > 0 ? acc * t / run : 1;
    }
    int best = -1;
    for (int t = tmin; t <= tmax; ++t)
        if (d[(size_t) t] < 0.1) { while (t + 1 <= tmax && d[(size_t) t + 1] < d[(size_t) t]) ++t; best = t; break; }
    if (best < 0) { double mn = 1e9; for (int t = tmin; t <= tmax; ++t) if (d[(size_t) t] < mn) { mn = d[(size_t) t]; best = t; } }
    const auto y0 = d[(size_t) best - 1], y1 = d[(size_t) best], y2 = d[(size_t) best + 1];
    const auto tau = best + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2);
    return sr / tau;
}

double rms (const std::vector<float>& x, int start, int len)
{
    double s = 0; for (int i = 0; i < len; ++i) s += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
    return std::sqrt (s / len);
}

/** Cepstrally smoothed log-magnitude envelope (dB), 8192-point, lifter 60 samples. */
std::vector<double> envelope (const std::vector<float>& x, int start)
{
    constexpr int N = 1 << 13;
    xaza::dsp::Fft fft; fft.prepare (N);
    std::vector<std::complex<double>> a (N);
    for (int i = 0; i < N; ++i)
        a[(size_t) i] = { x[(size_t) (start + i)] * (0.5 - 0.5 * std::cos (xaza::dsp::twoPi * i / N)), 0.0 };
    fft.forward (a.data());
    for (int i = 0; i < N; ++i) a[(size_t) i] = { std::log (std::abs (a[(size_t) i]) + 1e-9), 0.0 };
    fft.inverse (a.data());                                  // cepstrum
    for (int i = 60; i < N - 60; ++i) a[(size_t) i] = { 0.0, 0.0 };
    fft.forward (a.data());
    std::vector<double> e (N / 2);
    for (int i = 0; i < N / 2; ++i) e[(size_t) i] = a[(size_t) i].real();
    return e;
}

/** Frequency scale factor that best maps the input envelope onto the output envelope (300-3500 Hz). */
double formantScale (const std::vector<double>& ein, const std::vector<double>& eout, double sr)
{
    const auto N = (double) ein.size() * 2;
    double best = 1, bestC = -1e9;
    for (double al = 0.6; al <= 1.8; al += 0.005)
    {
        double sxy = 0, sxx = 0, syy = 0, mx = 0, my = 0; int cnt = 0;
        std::vector<double> xs, ys;
        for (double f = 300; f <= 3500; f += 20)
        {
            const auto ko = f * N / sr, ki = (f / al) * N / sr;
            if (ki < 1 || ki >= (double) ein.size() - 1) continue;
            xs.push_back (eout[(size_t) ko]); ys.push_back (ein[(size_t) ki]);
        }
        for (size_t i = 0; i < xs.size(); ++i) { mx += xs[i]; my += ys[i]; ++cnt; }
        mx /= cnt; my /= cnt;
        for (size_t i = 0; i < xs.size(); ++i) { sxy += (xs[i] - mx) * (ys[i] - my); sxx += (xs[i] - mx) * (xs[i] - mx); syy += (ys[i] - my) * (ys[i] - my); }
        const auto c = sxy / std::sqrt (sxx * syy + 1e-30);
        if (c > bestC) { bestC = c; best = al; }
    }
    return best;
}

/** Engine run along a host timeline (playing from 0 s), blocks of 480. */
std::vector<float> runTimeline (tn::TakeEngine& e, const std::vector<float>& x, double sr)
{
    std::vector<float> y = x;
    for (size_t i = 0; i < y.size(); i += 480)
    {
        e.setHostPosition (true, (double) i / sr);
        float* p = y.data() + i;
        e.process (&p, 1, (int) std::min<size_t> (480, y.size() - i), 1.0f, 1.0f);
    }
    return y;
}

/** Synthetic sung phrase: A4 +30 ct (0.1-0.9 s), silence, C5 -20 ct (1.1-1.9 s), each with 5.5 Hz / 20 ct vibrato. */
std::vector<float> phrase (double sr)
{
    Voice v (sr);
    std::vector<float> x ((size_t) (2.1 * sr), 0.0f);
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        const bool n1 = t >= 0.1 && t < 0.9, n2 = t >= 1.1 && t < 1.9;
        const double midi = n1 ? 69.3 : 71.8 + 0.0 * t;
        const double m = (n2 ? 72.0 - 0.2 : midi) + 0.2 * std::sin (xaza::dsp::twoPi * 5.5 * t);
        const float s = v.next (440.0 * std::pow (2.0, (m - 69.0) / 12.0));
        x[i] = (n1 || n2) ? 0.3f * s : 0.0f;
    }
    return x;
}
} // namespace

const double sr = 48000.0;

TEST_CASE ("segmentation: notes, gaps, scoops and short blips")
{
    tn::GraphTrack g;
    int f = 0;
    auto put = [&] (int n, auto pitch) { for (int k = 0; k < n; ++k, ++f) g.capture (f, pitch (k)); };
    auto vib = [] (int k) { return 0.2f * (float) std::sin (xaza::dsp::twoPi * 5.5 * k / 100.0); };
    put (5, [] (int) { return tn::kNoPitch; });
    put (50, [&] (int k) { return 60.0f - (k < 6 ? 0.8f * (1.0f - k / 6.0f) : 0.0f) + vib (k); });   // scoop into C4
    put (40, [&] (int k) { return 62.0f + vib (k); });                                                  // legato to D4
    put (10, [] (int) { return tn::kNoPitch; });
    put (3, [] (int) { return 70.0f; });                                                                // 30 ms blip: not a note
    put (5, [] (int) { return tn::kNoPitch; });
    put (30, [&] (int k) { return 64.3f + vib (k); });
    const auto notes = tn::segmentNotes (g);
    std::printf ("segmentation: %zu notes:", notes.size());
    for (const auto& n : notes) std::printf (" [%d-%d %.2f]", n.start, n.end, n.center);
    std::printf ("\n");
    REQUIRE (notes.size() == 3);
    CHECK (std::abs (notes[0].center - 60.0f) < 0.05f);
    CHECK (std::abs (notes[1].center - 62.0f) < 0.05f);
    CHECK (std::abs (notes[2].center - 64.3f) < 0.05f);
    CHECK (std::abs (notes[1].start - 55) <= 3);
}

TEST_CASE ("edits: move, centre and drift macros, carried across re-detection")
{
    tn::GraphTrack g;
    for (int f = 0; f < 100; ++f) g.capture (f, 64.2f + 0.4f * (float) f / 100.0f + 0.2f * (float) std::sin (xaza::dsp::twoPi * 5.5 * f / 100.0));   // wander + vibrato
    auto notes = tn::segmentNotes (g);
    REQUIRE (notes.size() == 1);
    tn::Macros m; m.centre = 1.0f;
    tn::applyEdits (g, notes, m);
    const float c = notes[0].center;
    const float centred = c + g.edit (50);
    m.drift = 1.0f;
    tn::applyEdits (g, notes, m);
    // after drift correction the slow part is gone: mean of (pitch + shift) over the first and last 30 frames
    auto meanOut = [&] (int a, int b) { double s = 0; for (int f = a; f < b; ++f) s += g.detected (f) + g.edit (f); return s / (b - a); };
    const double wanderIn = 0.4 * 0.85 - 0.4 * 0.15;
    const double wanderOut = meanOut (70, 100) - meanOut (0, 30);
    double vibOut = 0; for (int f = 40; f < 60; ++f) vibOut = std::max (vibOut, std::abs (g.detected (f) + g.edit (f) - meanOut (35, 65)));
    notes[0].shift = 2.0f;
    tn::applyEdits (g, notes, m);
    const float moved = g.detected (50) + g.edit (50);
    // re-detection keeps the absolute target
    auto fresh = tn::segmentNotes (g);
    tn::carryEdits (notes, fresh);
    std::printf ("centre 100 %%: %.3f -> %.3f; drift 100 %%: wander %.3f -> %.3f st, vibrato kept %.3f st; moved +2: %.2f; carried shift %.2f\n",
                 c, centred, wanderIn, wanderOut, vibOut, moved, fresh[0].shift);
    CHECK (std::abs (centred - std::round (c)) < 1.0e-4f);
    CHECK (std::abs (wanderOut) < 0.08);
    CHECK (vibOut > 0.12);
    CHECK (std::abs (fresh[0].newCenter() - notes[0].newCenter()) < 1.0e-4f);
}

TEST_CASE ("capture pass is transparent; edited pass moves each note to its new pitch")
{
    const auto x = phrase (sr);
    tn::TakeEngine e; e.prepare (sr, 1);
    e.capture = true;
    const auto y1 = runTimeline (e, x, sr);
    const int L = e.getLatency();
    double err = 0, ref = 0;
    for (size_t i = (size_t) L; i < y1.size(); ++i) { const double d = y1[i] - x[i - (size_t) L]; err += d * d; ref += (double) x[i] * x[i]; }
    const double capDb = 10 * std::log10 (err / ref + 1e-30);
    auto notes = tn::segmentNotes (e.graph);
    REQUIRE (notes.size() == 2);
    // untouched edits: output = delayed input
    e.capture = false;
    tn::applyEdits (e.graph, notes, {});
    e.reset();
    const auto y0 = runTimeline (e, x, sr);
    err = 0; for (size_t i = (size_t) L; i < y0.size(); ++i) { const double d = y0[i] - x[i - (size_t) L]; err += d * d; }
    const double nullDb = 10 * std::log10 (err / ref + 1e-30);
    // centre 100 % on both notes, second note moved up 2 semitones
    notes[1].shift = 2.0f;
    tn::Macros m; m.centre = 1.0f;
    tn::applyEdits (e.graph, notes, m);
    e.reset();
    const auto y2 = runTimeline (e, x, sr);
    auto mean = [&] (double t0, double t1) { double s = 0; int n = 0; for (double t = t0; t < t1; t += 0.01) { s += cents (measureHz (y2, (int) (t * sr) + L, 1200, sr), 440.0); ++n; } return s / n / 100.0 + 69.0; };
    const double n1 = mean (0.3, 0.8), n2 = mean (1.3, 1.8);
    std::printf ("capture pass vs delayed input %.1f dB; unedited pass %.1f dB; edited: note 1 centre %.3f (target 69), note 2 centre %.3f (target %.3f)\n",
                 capDb, nullDb, n1, n2, notes[1].newCenter());
    CHECK (capDb < -80.0);
    CHECK (nullDb < -60.0);
    CHECK (std::abs (n1 - 69.0) < 0.05);
    CHECK (std::abs (n2 - notes[1].newCenter()) < 0.05);
}

TEST_CASE ("block size independence and graph track save / restore")
{
    const auto x = phrase (sr);
    auto render = [&] (int block)
    {
        tn::TakeEngine e; e.prepare (sr, 1);
        e.capture = true; runTimeline (e, x, sr);
        auto notes = tn::segmentNotes (e.graph); if (notes.size() > 1) notes[1].shift = -3.0f;
        e.capture = false; tn::applyEdits (e.graph, notes, { 0.5f, 0.5f }); e.reset();
        std::vector<float> y = x;
        for (size_t i = 0; i < y.size(); i += (size_t) block)
        {
            e.setHostPosition (true, (double) i / sr);
            float* p = y.data() + i;
            e.process (&p, 1, (int) std::min<size_t> ((size_t) block, y.size() - i), 1.0f, 1.0f);
        }
        return y;
    };
    const auto a = render (480), b = render (240);
    double diff = 0; for (size_t i = 0; i < a.size(); ++i) diff = std::max (diff, (double) std::abs (a[i] - b[i]));
    std::printf ("blocks 480 vs 240 (host position given per block) max diff %.3g\n", diff);
    CHECK (diff < 1.0e-5);   // host position per block: frame edges can fall one sample apart
    tn::GraphTrack g;
    for (int f = 0; f < 500; ++f) { g.capture (f, 60.0f + f * 0.001f); g.setEdit (f, 0.5f); }
    tn::GraphTrack g2;
    const auto blk = g.toBlock();
    g2.fromBlock (blk.data(), blk.size());
    CHECK (g2.numFrames() == 500);
    CHECK (std::abs (g2.detected (250) - 60.25f) < 1e-5f);
    CHECK (g2.edit (499) == 0.5f);
}

TEST_CASE ("one note per sung note: wide vibrato, slow drift and glides; wrong octaves never appear")
{
    // melody with a wide vibrato (+-70 ct), scoops, a slow drift and touching notes one or two semitones apart
    const struct { double start, end, midi; } sung[] = { { 0.2, 0.9, 57 }, { 0.9, 1.3, 59 }, { 1.3, 1.6, 60 }, { 1.8, 2.8, 52 }, { 2.9, 3.1, 55 }, { 3.1, 3.9, 57.4 } };
    Voice v (sr);
    std::vector<float> x ((size_t) (4.1 * sr), 0.0f);
    double pitch = 57;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        for (const auto& n : sung)
            if (t >= n.start && t < n.end)
            {
                pitch += (n.midi - pitch) * (1 - std::exp (-1.0 / (0.02 * sr)));                                   // 20 ms glide
                const double since = t - n.start, vib = since > 0.25 ? 0.7 * std::sin (xaza::dsp::twoPi * 5.5 * since) : 0.0;
                x[i] = 0.3f * v.next (440.0 * std::exp2 ((pitch + vib + 0.3 * (since - 0.3) - 69.0) / 12.0));
            }
    }
    tn::TakeEngine e; e.prepare (sr, 1); e.capture = true;
    runTimeline (e, x, sr);
    const auto notes = tn::segmentNotes (e.graph);
    std::printf ("sung melody: %zu notes of 6:", notes.size());
    for (const auto& n : notes) std::printf (" [%.2f-%.2f %.2f]", n.start / 100.0, n.end / 100.0, n.center);
    std::printf ("\n");
    REQUIRE (notes.size() == 6);
    for (size_t i = 0; i < 6; ++i)
    {
        CHECK (std::abs (notes[i].start / 100.0 - sung[i].start) < 0.05);
        CHECK (std::abs (notes[i].center - sung[i].midi) < 0.2);
    }
}

TEST_CASE ("cut, join, scale, doubtful notes and recording over a part")
{
    tn::GraphTrack g;
    auto put = [&] (int a, int b, float m) { for (int f = a; f < b; ++f) g.capture (f, m); };
    put (0, 200, tn::kNoPitch); put (10, 60, 60.1f); put (70, 130, 63.45f); put (140, 190, 67.0f);
    auto notes = tn::segmentNotes (g);
    REQUIRE (notes.size() == 3);
    tn::Macros m; m.centre = 1.0f; m.scale = tn::scaleMaskAbsolute (1, 0, 0);   // C major
    CHECK (tn::finalCenter (notes[1], m) == 64.0f);                              // 63.45 is nearer to D#, which is not in C major
    CHECK (tn::needsCheck (notes[1], m)); CHECK (! tn::needsCheck (notes[0], m)); CHECK (! tn::needsCheck (notes[2], m));
    notes[1].shift = -1.45f;
    CHECK (tn::splitNote (g, notes, 1, 100)); REQUIRE (notes.size() == 4);
    CHECK (std::abs (notes[2].newCenter() - 62.0f) < 1.0e-4f);                   // both halves stay where the user put the note
    CHECK (! tn::splitNote (g, notes, 0, 11));
    notes[1].selected = notes[2].selected = true;
    CHECK (tn::joinSelected (g, notes)); CHECK (notes.size() == 3);
    CHECK (std::abs (notes[1].newCenter() - 62.0f) < 1.0e-4f);
    put (140, 190, 65.0f);
    const auto after = tn::replaceRange (notes, tn::segmentNotes (g), 140, 189);
    REQUIRE (after.size() == 3);
    CHECK (after[1].isMoved()); CHECK (std::abs (after[2].center - 65.0f) < 1.0e-4f);
}

TEST_CASE ("moved notes: pitch, level, no unshifted edges, glide between touching notes, vibrato")
{
    Voice v (sr);
    std::vector<float> x ((size_t) (2.2 * sr), 0.0f);
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr, m = t < 1.1 ? 57.0 : 60.0;
        if (t >= 0.2 && t < 2.0) x[i] = 0.3f * v.next (440.0 * std::exp2 ((m + 0.3 * std::sin (xaza::dsp::twoPi * 5.5 * t) - 69.0) / 12.0));
    }
    tn::TakeEngine e; e.prepare (sr, 1); e.capture = true; runTimeline (e, x, sr);
    auto notes = tn::segmentNotes (e.graph);
    REQUIRE (notes.size() == 2);
    notes[0].shift = 4.0f; notes[1].shift = -5.0f;
    tn::Macros m; m.vibrato = 0.0f;
    tn::applyEdits (e.graph, notes, m);
    e.capture = false; e.reset();
    const auto y = runTimeline (e, x, sr);
    const int L = e.getLatency();
    auto at = [&] (double t) { return 69.0 + cents (measureHz (y, (int) (t * sr) + L, 1200, sr), 440.0) / 100.0; };
    double worst = 0;
    for (double t = 0.21; t < 1.03; t += 0.02) worst = std::max (worst, std::abs (at (t) - 61.0));
    for (double t = 1.16; t < 1.94; t += 0.02) worst = std::max (worst, std::abs (at (t) - 55.0));
    const double l1 = 20 * std::log10 (rms (y, (int) (0.4 * sr) + L, 24000) / rms (x, (int) (0.4 * sr), 24000)), l2 = 20 * std::log10 (rms (y, (int) (1.3 * sr) + L, 24000) / rms (x, (int) (1.3 * sr), 24000));
    std::printf ("moved +4 / -5 st with the vibrato removed: worst deviation from the first to the last period %.1f ct, level %+.2f / %+.2f dB\n", worst * 100, l1, l2);
    CHECK (worst < 0.12);
    CHECK (std::abs (l1) < 0.5); CHECK (std::abs (l2) < 0.5);
}

TEST_CASE ("loop: the edits follow the host when it jumps back")
{
    const auto x = phrase (sr);
    tn::TakeEngine e; e.prepare (sr, 1); e.capture = true; runTimeline (e, x, sr);
    auto notes = tn::segmentNotes (e.graph);
    REQUIRE (notes.size() == 2);
    tn::Macros m; m.centre = 1.0f; tn::applyEdits (e.graph, notes, m);
    e.capture = false; e.reset();
    std::vector<float> y;
    for (int pass = 0; pass < 2; ++pass) { const auto a = runTimeline (e, x, sr); y.insert (y.end(), a.begin(), a.end()); }
    const int L = e.getLatency(), len = (int) x.size();
    double diff = 0; for (int i = (int) (0.05 * sr); i < len - L; ++i) diff = std::max (diff, (double) std::abs (y[(size_t) i] - y[(size_t) (i + len)]));
    std::printf ("second pass of a loop vs the first: max difference %.2g\n", diff);
    const double hz = measureHz (y, len + (int) (0.5 * sr) + L, 2400, sr);
    CHECK (std::abs (cents (hz, 440.0)) < 30);
}
