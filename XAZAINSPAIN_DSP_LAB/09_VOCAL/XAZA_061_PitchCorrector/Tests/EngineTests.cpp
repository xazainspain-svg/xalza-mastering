// XAZA PITCH CORRECTOR - engine tests (measurements, Catch2). Synthetic voice: glottal pulse train through three formants.
#include <catch2/catch_test_macros.hpp>
#include "../DSP/PitchCorrectorEngine.h"
#include <xazadsp/XazaDSP.h>
#include <complex>
#include <cstdio>
#include <vector>
namespace tn = xaza::ptc;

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

struct Run
{
    tn::TuneEngine eng;
    double sr;
    std::vector<float> in, out;
    Run (double s, int type = 1) : sr (s) { eng.settings.inputType = type; eng.prepare (sr, 1); }
    template <typename Gen>
    void go (double seconds, Gen gen)
    {
        const auto n = (int) (seconds * sr);
        in.resize ((size_t) n); out.resize ((size_t) n);
        for (int i = 0; i < n; ++i) in[(size_t) i] = gen (i);
        out = in;
        for (int i = 0; i < n; i += 480)
        {
            float* p = out.data() + i;
            eng.process (&p, 1, std::min (480, n - i), 1.0f, 1.0f);
        }
    }
};

} // namespace

const double sr = 48000.0;

TEST_CASE ("detector accuracy: synthetic voice and sine, 82-880 Hz")
{
    double worstV = 0, worstS = 0;
    for (double hz : { 82.4, 110.0, 146.8, 220.0, 293.7, 440.0, 587.3, 880.0 })
        for (int kind = 0; kind < 2; ++kind)
        {
            tn::PitchDetector det; det.prepare (sr); det.setRange (55, 1400); det.setTracking (0.5f);
            Voice v (sr);
            double ph = 0, last = 0;
            for (int i = 0; i < (int) (0.5 * sr); ++i)
            {
                float x;
                if (kind == 0) x = v.next (hz);
                else { ph += hz / sr; x = 0.5f * (float) std::sin (xaza::dsp::twoPi * ph); }
                if (det.push (x) && det.voiced) last = det.hz;
            }
            const auto e = std::abs (cents (last, hz));
            (kind == 0 ? worstV : worstS) = std::max (kind == 0 ? worstV : worstS, e);
        }
    std::printf ("detector worst error: voice %.3f ct, sine %.3f ct\n", worstV, worstS);
    CHECK (worstV < 1.0);
    CHECK (worstS < 0.5);
}

TEST_CASE ("correction to the scale (C major, retune 0) and level")
{
    for (double off : { 35.0, -40.0, 18.0 })
    {
        Run r (sr);
        r.eng.settings.scale = 1; r.eng.settings.key = 0; r.eng.settings.retuneMs = 0;
        Voice v (sr);
        const auto hz = 440.0 * std::pow (2.0, off / 1200.0);
        r.go (1.0, [&] (int) { return 0.3f * v.next (hz); });
        const auto m = measureHz (r.out, (int) (0.6 * sr), 4800, sr);
        const auto lvl = 20 * std::log10 (rms (r.out, (int) (0.5 * sr), 9600) / rms (r.in, (int) (0.5 * sr), 9600));
        std::printf ("input %+.0f ct from A4 -> output %+.2f ct, level %+.2f dB\n", off, cents (m, 440.0), lvl);
        CHECK (std::abs (cents (m, 440.0)) < 2.0);
        CHECK (std::abs (lvl) < 1.0);
    }
}

TEST_CASE ("retune speed: 0 ms vs 100 ms")
{
    Run fast (sr), slow (sr);
    fast.eng.settings.retuneMs = 0; slow.eng.settings.retuneMs = 100; fast.eng.settings.scale = slow.eng.settings.scale = 1;
    Voice v1 (sr), v2 (sr);
    const auto hz = 440.0 * std::pow (2.0, 40.0 / 1200.0);
    fast.go (1.0, [&] (int) { return 0.3f * v1.next (hz); });
    slow.go (1.0, [&] (int) { return 0.3f * v2.next (hz); });
    const auto at = fast.eng.getLatency() + (int) (0.06 * sr);
    const auto ef = std::abs (cents (measureHz (fast.out, at, 1200, sr), 440.0));
    const auto es = std::abs (cents (measureHz (slow.out, at, 1200, sr), 440.0));
    const auto esLate = std::abs (cents (measureHz (slow.out, (int) (0.8 * sr), 4800, sr), 440.0));
    std::printf ("+40 ct input, 60 ms after onset: retune 0 ms %.1f ct, 100 ms %.1f ct; 100 ms settles to %.2f ct\n", ef, es, esLate);
    CHECK (ef < 3.0); CHECK (es > 10.0); CHECK (esLate < 3.0);
}

TEST_CASE ("transpose accuracy and level")
{
    for (int st : { 12, 7, -5, -12 })
    {
        Run r (sr);
        r.eng.settings.scale = 0; r.eng.settings.retuneMs = 0; r.eng.settings.transpose = (float) st;
        Voice v (sr);
        r.go (1.0, [&] (int) { return 0.3f * v.next (220.0); });
        const auto m = measureHz (r.out, (int) (0.6 * sr), 4800, sr);
        const auto err = cents (m, 220.0 * std::pow (2.0, st / 12.0));
        const auto lvl = 20 * std::log10 (rms (r.out, (int) (0.5 * sr), 9600) / rms (r.in, (int) (0.5 * sr), 9600));
        std::printf ("transpose %+d st: error %+.2f ct, level %+.2f dB\n", st, err, lvl);
        CHECK (std::abs (err) < 3.0);
        CHECK (std::abs (lvl) < 2.0);
    }
}

TEST_CASE ("formants: lock, unlocked, shift and throat")
{
    auto runF = [&] (bool lock, float formant, float throat, double expectedTract)
    {
        Run r (sr);
        r.eng.settings.transpose = 7; r.eng.settings.formantPreserve = lock;
        r.eng.settings.formantSemis = formant; r.eng.settings.throat = throat;
        Voice v (sr);
        r.go (1.0, [&] (int) { return 0.3f * v.next (196.0); });
        Voice ref (sr, expectedTract);
        std::vector<float> xr ((size_t) sr);
        for (auto& x : xr) x = ref.next (196.0 * std::pow (2.0, 7.0 / 12.0));
        return formantScale (envelope (xr, (int) (0.5 * sr)), envelope (r.out, (int) (0.5 * sr)), sr);
    };
    const auto locked = runF (true, 0, 1, 1.0), unlocked = runF (false, 0, 1, std::pow (2.0, 7.0 / 12)),
               up4 = runF (true, 4, 1, std::pow (2.0, 4.0 / 12)), throat = runF (true, 0, 1.25f, 0.8);
    std::printf ("formant envelope vs ideal (1 = exact), pitch +7 st: lock %.3f, unlocked %.3f, +4 st %.3f, throat 125 %% %.3f\n", locked, unlocked, up4, throat);
    CHECK (std::abs (locked - 1.0) < 0.04);
    CHECK (std::abs (unlocked - 1.0) < 0.04);
    CHECK (std::abs (up4 - 1.0) < 0.04);
    CHECK (std::abs (throat - 1.0) < 0.04);
}

TEST_CASE ("latency, noise null and phase-coherent in-tune voice")
{
    {
        Run r (sr);
        unsigned long long s = 7;
        r.go (1.0, [&] (int) { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (float) (((s >> 40) / 8388608.0 - 1.0) * 0.2); });
        const auto L = r.eng.getLatency();
        double err = 0, ref = 0;
        for (int i = 20000; i < 40000; ++i) { const auto e = r.out[(size_t) i] - r.in[(size_t) (i - L)]; err += e * e; ref += r.in[(size_t) i] * r.in[(size_t) i]; }
        const auto db = 10 * std::log10 (err / ref + 1e-30);
        std::printf ("latency Alto/Tenor @48k %d samples; noise vs delayed input %.1f dB\n", L, db);
        CHECK (L == 1200);
        CHECK (db < -80.0);
    }
    {
        Run r (sr);
        r.eng.settings.scale = 0;
        Voice v (sr);
        r.go (1.5, [&] (int) { return 0.3f * v.next (440.0); });
        const auto L = r.eng.getLatency();
        double err = 0, ref = 0;
        for (int i = (int) (1.0 * sr); i < (int) (1.4 * sr); ++i) { const auto e = r.out[(size_t) i] - r.in[(size_t) (i - L)]; err += e * e; ref += r.in[(size_t) i] * r.in[(size_t) i]; }
        const auto db = 10 * std::log10 (err / ref + 1e-30);
        std::printf ("in-tune A4 voice, chromatic: wet vs delayed dry %.1f dB\n", db);
        CHECK (db < -60.0);
    }
}

TEST_CASE ("hard tune, MIDI target and created vibrato")
{
    {
        Run r (sr);
        r.eng.settings.scale = 1; r.eng.settings.hardTune = true;
        Voice v (sr);
        const auto n = (int) (1.5 * sr);
        r.go (1.5, [&] (int i) { return 0.3f * v.next (425.0 + 30.0 * i / n); });
        double worst = 0;
        for (double t = 0.3; t < 1.4; t += 0.1) worst = std::max (worst, std::abs (cents (measureHz (r.out, (int) (t * sr), 2400, sr), 440.0)));
        std::printf ("hard tune, glide 425-455 Hz held on A4: worst %.2f ct\n", worst);
        CHECK (worst < 3.0);
    }
    {
        Run r (sr);
        r.eng.settings.midiMode = 2; r.eng.settings.retuneMs = 0;
        r.eng.held[64] = true;
        Voice v (sr);
        r.go (1.0, [&] (int) { return 0.3f * v.next (440.0); });
        const auto m = measureHz (r.out, (int) (0.6 * sr), 4800, sr);
        std::printf ("MIDI target exact, held E4: A4 input -> %.2f Hz (E4 329.63)\n", m);
        CHECK (std::abs (cents (m, 329.628)) < 3.0);
    }
    {
        Run r (sr);
        r.eng.settings.scale = 1; r.eng.settings.retuneMs = 0; r.eng.settings.vibDepthCents = 50; r.eng.settings.vibRate = 5;
        r.eng.settings.vibDelayMs = 0; r.eng.settings.vibOnsetMs = 0;
        Voice v (sr);
        r.go (2.0, [&] (int) { return 0.3f * v.next (440.0); });
        double lo = 1e9, hi = -1e9;
        for (double t = 1.0; t < 1.6; t += 0.01) { const auto c = cents (measureHz (r.out, (int) (t * sr), 480, sr), 440.0); lo = std::min (lo, c); hi = std::max (hi, c); }
        std::printf ("created vibrato 50 ct at 5 Hz: measured %.1f .. %.1f ct\n", lo, hi);
        CHECK (hi > 40); CHECK (hi < 60); CHECK (lo < -40); CHECK (lo > -60);
    }
}

TEST_CASE ("silence, block size and robustness")
{
    {
        Run r (sr);
        r.go (0.5, [&] (int) { return 0.0f; });
        float pk = 0; for (auto v : r.out) pk = std::max (pk, std::abs (v));
        CHECK (pk == 0.0f);
    }
    // same input in blocks of 480 (Run) and of 37
    Run a (sr);
    a.eng.settings.scale = 1; a.eng.settings.retuneMs = 10;
    Voice v1 (sr), v2 (sr);
    a.go (1.0, [&] (int i) { return 0.3f * v1.next (420.0 + 40.0 * i / sr); });
    tn::TuneEngine b; b.settings.scale = 1; b.settings.retuneMs = 10; b.prepare (sr, 1);
    std::vector<float> y (a.in.size());
    for (size_t i = 0; i < y.size(); ++i) y[i] = 0.3f * v2.next (420.0 + 40.0 * (double) i / sr);
    for (size_t i = 0; i < y.size(); i += 37) { float* p = y.data() + i; b.process (&p, 1, (int) std::min<size_t> (37, y.size() - i), 1.0f, 1.0f); }
    double diff = 0; for (size_t i = 0; i < y.size(); ++i) diff = std::max (diff, (double) std::abs (y[i] - a.out[i]));
    // extreme settings stay finite and bounded
    tn::TuneEngine c; c.prepare (sr, 2);
    c.settings.transpose = 24; c.settings.formantSemis = -12; c.settings.throat = 0.5f; c.settings.vibDepthCents = 100; c.settings.hardTune = true;
    bool finite = true; float mx = 0; double ph = 0;
    std::vector<float> L (512), R (512);
    for (int k = 0; k < 400; ++k)
    {
        if (k % 50 == 0) { c.settings.inputType = k / 50 % 5; c.settings.transpose = (float) (k % 7) * 6 - 18; }
        for (int i = 0; i < 512; ++i) { ph += (80.0 + 1200.0 * (k % 40) / 40.0) / sr; L[(size_t) i] = 0.9f * (float) std::sin (xaza::dsp::twoPi * ph); R[(size_t) i] = 0.7f * L[(size_t) i]; }
        float* p[2] = { L.data(), R.data() };
        c.process (p, 2, 512, 1.0f, 1.0f);
        for (int i = 0; i < 512; ++i) { finite = finite && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); mx = std::max (mx, std::abs (L[(size_t) i])); }
    }
    std::printf ("block 480 vs 37 max diff %.3g; extreme settings: finite %d, peak %.1f dBFS\n", diff, (int) finite, 20 * std::log10 (mx + 1e-12));
    CHECK (diff < 1.0e-6);
    CHECK (finite);
    CHECK (mx < 8.0f);
}

TEST_CASE ("graph track save / restore")
{
    tn::GraphTrack g;
    for (int f = 0; f < 500; ++f) { g.capture (f, 60.0f + f * 0.001f); g.setEdit (f, 0.5f); }
    tn::GraphTrack g2;
    const auto blk = g.toBlock();
    g2.fromBlock (blk.data(), blk.size());
    CHECK (g2.numFrames() == 500);
    CHECK (std::abs (g2.detected (250) - 60.25f) < 1e-5f);
    CHECK (g2.edit (499) == 0.5f);
}
