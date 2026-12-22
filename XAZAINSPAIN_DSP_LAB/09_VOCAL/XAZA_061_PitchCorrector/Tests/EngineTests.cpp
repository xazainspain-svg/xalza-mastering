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
                if (det.push (x) && det.estimate.voiced) last = det.estimate.hz;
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

TEST_CASE ("octave robustness: strong second harmonic, weak fundamental, breath")
{
    // The first version jumped an octave on 5-11 % of the frames of a real voice; these are the signals that provoke it.
    struct Case { const char* name; double h1, h2, breath; };
    for (const auto& k : { Case { "2nd harmonic +12 dB", 0.25, 1.0, 0.0 }, Case { "fundamental -26 dB", 0.05, 0.6, 0.0 }, Case { "breathy", 0.6, 0.5, 0.25 } })
        for (double hz : { 98.0, 164.8, 277.2, 466.2 })
        {
            tn::PitchDetector det; det.prepare (sr); det.setRange (80, 1000); det.setTracking (0.5f); det.setLookahead (3);
            unsigned long long s = 11; double ph = 0; int frames = 0, bad = 0, voiced = 0;
            for (int i = 0; i < (int) (1.0 * sr); ++i)
            {
                ph += hz * std::exp2 (0.4 / 12 * std::sin (xaza::dsp::twoPi * 5.5 * i / sr)) / sr;
                double x = k.h1 * std::sin (xaza::dsp::twoPi * ph) + k.h2 * std::sin (xaza::dsp::twoPi * 2 * ph + 1);
                for (int h = 3; h < 12; ++h) x += 0.4 / h * std::sin (xaza::dsp::twoPi * h * ph + h);
                s = s * 6364136223846793005ULL + 1442695040888963407ULL;
                x += k.breath * ((double) (s >> 40) / 8388608.0 - 1.0);
                if (det.push ((float) (0.2 * x)) && i > (int) (0.1 * sr))
                {
                    ++frames;
                    if (det.estimate.voiced) { ++voiced; if (std::abs (cents (det.estimate.hz, hz)) > 100) ++bad; }
                }
            }
            INFO (k.name << " " << hz << " Hz: wrong " << bad << " voiced " << voiced << " of " << frames);
            CHECK (bad == 0);
            CHECK (voiced > frames * 95 / 100);
        }
}

TEST_CASE ("target does not flicker with vibrato across the midpoint, but follows a real note change")
{
    for (bool hard : { false, true })
    {
        tn::Controller c; c.prepare (0.0025);
        std::array<bool, 128> held {}; c.held = &held;
        tn::Settings s; s.hardTune = hard;
        int changes = 0; float last = tn::kNoPitch;
        for (int i = 0; i < 800; ++i)
        {
            const auto midi = 60.35f + 0.25f * (float) std::sin (xaza::dsp::twoPi * 5.5 * i * 0.0025);   // crosses 60.5 on every cycle
            c.update (s, true, tn::midiToHz (midi, 440.0f));
            if (last != tn::kNoPitch && c.frame.target != last) ++changes;
            last = c.frame.target;
        }
        CHECK (changes <= 1);
        int ticks = 0;
        const auto from = c.frame.target;
        while (c.frame.target == from && ticks < 100) { c.update (s, true, tn::midiToHz (from + 1.0f, 440.0f)); ++ticks; }
        CHECK (ticks <= 2);
    }
}

TEST_CASE ("classic: the target is the nearest note at every instant")
{
    tn::Controller c; c.prepare (0.0025);
    std::array<bool, 128> held {}; c.held = &held;
    tn::Settings s; s.classic = s.hardTune = true;
    int changes = 0; float last = tn::kNoPitch;
    for (int i = 0; i < 800; ++i)
    {
        const auto midi = 60.35f + 0.25f * (float) std::sin (xaza::dsp::twoPi * 5.5 * i * 0.0025);
        c.update (s, true, tn::midiToHz (midi, 440.0f));
        CHECK (c.frame.target == (midi > 60.5f ? 61.0f : 60.0f));
        CHECK (std::abs (c.frame.outMidi - c.frame.target) < 1.0e-3f);
        if (last != tn::kNoPitch && c.frame.target != last) ++changes;
        last = c.frame.target;
    }
    CHECK (changes == 22);   // 11 cycles, up and down
}

TEST_CASE ("live mode: latency and correction")
{
    for (int type = 0; type < 5; ++type)
    {
        Run r (sr, type);
        r.eng.settings.liveMode = true; r.eng.prepare (sr, 1);
        r.eng.settings.scale = 1; r.eng.settings.retuneMs = 0;
        Voice v (sr);
        r.go (1.0, [&] (int) { return 0.3f * v.next (225.0); });
        const auto e = cents (measureHz (r.out, (int) (0.6 * sr), 4800, sr), 220.0);
        std::printf ("live, %s: latency %.1f ms, error %+.2f ct\n", tn::inputTypes[(size_t) type].name, r.eng.getLatency() * 1000.0 / sr, e);
        CHECK (std::abs (e) < 2.0);
        CHECK (r.eng.getLatency() < (int) (0.001 * sr));
    }
}

TEST_CASE ("live mode: no clicks, exact when nothing is corrected, same sound at any block size, transposing falls back")
{
    std::vector<float> x ((size_t) (3.0 * sr));
    Voice v (sr);
    auto sung = [] (double t) { return t < 1.0 ? 57.3 + 0.3 * std::sin (xaza::dsp::twoPi * 5.5 * t) : t < 1.1 ? 57.3 + 29.0 * (t - 1.0) : t < 2.0 ? 60.2 : 55.7; };
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.3f * v.next (440.0 * std::exp2 ((sung ((double) i / sr) - 69.0) / 12.0));
    auto render = [&] (int block, bool correct, float transpose)
    {
        tn::TuneEngine e; e.settings.liveMode = true; e.settings.scale = 1; e.settings.retuneMs = 0; e.settings.classic = true; e.settings.transpose = transpose;
        if (! correct) e.settings.customMask = 0, e.settings.scale = (int) tn::scaleNames().size() - 1;
        e.prepare (sr, 1);
        auto y = x;
        for (size_t i = 0; i < y.size(); i += (size_t) block) { float* p = y.data() + i; e.process (&p, 1, (int) std::min ((size_t) block, y.size() - i), 1.0f, 1.0f); }
        return std::pair { y, e.getLatency() };
    };
    const auto [y, L] = render (480, true, 0.0f);
    const auto other = render (37, true, 0.0f).first;
    double diff = 0, in2 = 0, out2 = 0;
    for (size_t i = 1000; i < x.size(); ++i)
    {
        diff = std::max (diff, (double) std::abs (y[i] - other[i]));
        in2 = std::max (in2, (double) std::abs (x[i] - 2 * x[i - 1] + x[i - 2]));          // a click is a jump of the second difference
        out2 = std::max (out2, (double) std::abs (y[i] - 2 * y[i - 1] + y[i - 2]));
    }
    const auto dry = render (480, false, 0.0f).first;
    double null = 0; for (size_t i = (size_t) L; i < x.size(); ++i) null = std::max (null, (double) std::abs (dry[i] - x[i - (size_t) L]));
    const auto e1 = cents (measureHz (y, (int) (1.5 * sr), 4800, sr), 440.0 * std::exp2 (-9.0 / 12.0));
    const auto up = render (480, true, 5.0f);
    const auto e2 = cents (measureHz (up.first, (int) (1.5 * sr), 4800, sr), 440.0 * std::exp2 (-4.0 / 12.0));
    std::printf ("live: latency %d samples, uncorrected vs input %.2g, blocks 480 vs 37 %.2g, sharpest corner in %.3f out %.3f, held note %+.2f ct; +5 st: latency %d, %+.2f ct\n", L, null, diff, in2, out2, e1, up.second, e2);
    CHECK (null == 0.0); CHECK (diff < 1.0e-6); CHECK (out2 < 1.3 * in2); CHECK (std::abs (e1) < 2.0); CHECK (std::abs (e2) < 2.0); CHECK (up.second > L);
}

TEST_CASE ("tuning keeps the top end and the level")
{
    // harmonic voice plus high-passed noise, +40 ct: compare energy above 8 kHz and level fluctuation
    Run r (sr);
    r.eng.settings.scale = 1; r.eng.settings.retuneMs = 0;
    Voice v (sr); unsigned long long s = 5; double z = 0;
    const auto hz = 220.0 * std::exp2 (40.0 / 1200.0);
    r.go (2.0, [&] (int) { s = s * 6364136223846793005ULL + 1442695040888963407ULL; const double w = (double) (s >> 40) / 8388608.0 - 1.0; const double h = w - z; z = w; return (float) (0.3 * v.next (hz) + 0.02 * h); });
    auto top = [&] (const std::vector<float>& x)
    {
        tn::Biquad a, b; a.highPass (sr, 8000, 0.54); b.highPass (sr, 8000, 1.31);
        double e = 0; for (int i = 0; i < (int) x.size(); ++i) { const auto y = b.process (a.process (x[(size_t) i])); if (i > (int) sr / 2) e += y * y; }
        return 10 * std::log10 (e);
    };
    const auto d = top (r.out) - top (r.in);
    double lo = 1e9, hi = -1e9;
    for (int i = (int) sr / 2; i + 2400 < (int) r.out.size(); i += 1200) { const auto l = 20 * std::log10 (rms (r.out, i, 2400) / rms (r.in, i - r.eng.getLatency(), 2400)); lo = std::min (lo, l); hi = std::max (hi, l); }
    std::printf ("+40 ct corrected: above 8 kHz %+.2f dB, level %+.2f .. %+.2f dB\n", d, lo, hi);
    CHECK (std::abs (d) < 0.5);
    CHECK (hi < 0.5); CHECK (lo > -0.5);
}

TEST_CASE ("key detection")
{
    const int major[7] { 0, 2, 4, 5, 7, 9, 11 }, minor[7] { 0, 2, 3, 5, 7, 8, 10 };
    const int tune[16] { 0, 0, 1, 2, 4, 4, 3, 2, 0, 0, 4, 5, 4, 2, 1, 0 };   // melody in scale degrees, resting on the tonic
    int right = 0;
    for (int key = 0; key < 12; ++key)
        for (int scale = 1; scale <= 2; ++scale)
        {
            tn::KeyDetector k;
            for (int rep = 0; rep < 3; ++rep)
                for (int d : tune)
                    for (int i = 0; i < 120; ++i) k.push (true, (float) (48 + key + (scale == 1 ? major : minor)[d]) + 0.1f * (float) std::sin (i * 0.1), 0.0025f);
            const auto g = k.get();
            right += g.key == key && g.scale == scale;
        }
    std::printf ("key detection: %d of 24 keys\n", right);
    CHECK (right == 24);
}

TEST_CASE ("harmony voices sing the notes of the scale, start and stop without touching the lead")
{
    Voice v (sr);
    std::vector<float> x ((size_t) (2.0 * sr));
    for (auto& s : x) s = 0.3f * v.next (440.0 * std::exp2 (30.0 / 1200.0));      // A4 +30 ct
    auto render = [&] (int interval, int stopAt)
    {
        tn::TuneEngine e;
        e.settings.key = 0; e.settings.scale = 1; e.settings.retuneMs = 0;
        e.prepare (sr, 2);
        std::vector<float> l = x, r = x;
        for (size_t i = 0; i < x.size(); i += 480)
        {
            e.settings.harmony[0] = { (int) i < stopAt ? interval : 0, 1.0f, -1.0f };
            float* p[2] = { l.data() + i, r.data() + i };
            e.process (p, 2, 480, 1.0f, 1.0f);
        }
        return std::pair { l, r };
    };
    const auto lead = render (0, 1 << 30);
    const int start = (int) (1.0 * sr);
    const struct { int interval; double midi; } cases[] = { { 1, 69 }, { 2, 72 }, { 3, 74 }, { 4, 76 }, { 5, 81 }, { 6, 65 }, { 7, 64 }, { 8, 60 }, { 9, 57 } };
    for (const auto& c : cases)
    {
        const auto y = render (c.interval, 1 << 30);
        std::vector<float> h (x.size());
        double other = 0;
        for (size_t i = 0; i < h.size(); ++i) { h[i] = y.first[i] - lead.first[i]; other = std::max (other, (double) std::abs (y.second[i] - lead.second[i])); }
        const double hz = measureHz (h, start, 4096, sr), want = 440.0 * std::exp2 ((c.midi - 69) / 12);
        const double level = 20 * std::log10 (rms (h, start, 24000) / rms (lead.first, start, 24000));
        std::printf ("harmony %-12s A4 in C major -> %.2f Hz (%.2f, %+.1f ct), level %+.2f dB re lead (hard left: +3 dB)\n",
                     tn::harmonyIntervals[(size_t) c.interval].name, hz, want, cents (hz, want), level);
        CHECK (std::abs (cents (hz, want)) < 12.0);       // it drifts a few cents on purpose
        CHECK (std::abs (level - 3.01) < 1.0);
        CHECK (other < 1.0e-6);                            // panned hard left: nothing on the right
    }
    const auto y = render (2, (int) (1.0 * sr));
    double tail = 0; for (size_t i = (size_t) (1.2 * sr); i < x.size(); ++i) tail = std::max (tail, (double) std::abs (y.first[i] - lead.first[i]));
    CHECK (tail == 0.0);                                   // switched off: the lead alone again, bit for bit
}
