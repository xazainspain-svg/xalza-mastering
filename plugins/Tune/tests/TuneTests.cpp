// XAZA TUNE measurement tests: detector accuracy, correction accuracy, transpose, formants,
// latency / null, hard tune, MIDI targets, created vibrato, plugin state and robustness.
#include <JuceHeader.h>
#include "../TuneDsp.h"
juce::AudioProcessor* createPluginFilter();
namespace tn = xaza::tune;

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}
static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

/** Synthetic voice: band-limited glottal pulse train through three formant resonators. */
struct Voice
{
    double sr, phase = 0.0;
    tn::Biquad f1, f2, f3;
    explicit Voice (double s, double tract = 1.0) : sr (s)
    {
        auto bp = [&] (tn::Biquad& b, double hz, double q)
        {
            const auto w = juce::MathConstants<double>::twoPi * hz / sr, al = std::sin (w) / (2 * q), a0 = 1 + al;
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
            src += std::sin (juce::MathConstants<double>::twoPi * k * phase) / (double) (k * k) * 1.0;
        const auto x = (float) src;
        return 0.35f * x + 1.2f * f1.process (x) + 0.9f * f2.process (x) + 0.5f * f3.process (x);
    }
};

/** Independent high-resolution period estimate (double-precision CMNDF + parabolic). */
static double measureHz (const std::vector<float>& x, int start, int len, double sr, double fmin = 60, double fmax = 1500)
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

static double rms (const std::vector<float>& x, int start, int len)
{
    double s = 0; for (int i = 0; i < len; ++i) s += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
    return std::sqrt (s / len);
}

static double centroid (const std::vector<float>& x, int start, double sr)
{
    constexpr int order = 13, N = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf (2 * N, 0.0f);
    for (int i = 0; i < N; ++i)
        buf[(size_t) i] = x[(size_t) (start + i)] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / N));
    fft.performFrequencyOnlyForwardTransform (buf.data());
    double num = 0, den = 0;
    for (int k = 1; k < N / 2; ++k) { const auto f = k * sr / N; if (f > 4000) break; num += f * buf[(size_t) k]; den += buf[(size_t) k]; }
    return num / den;
}


/** Cepstrally smoothed log-magnitude envelope (dB), 8192-point, lifter 60 samples. */
static std::vector<double> envelope (const std::vector<float>& x, int start)
{
    constexpr int order = 13, N = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<juce::dsp::Complex<float>> a (N), b (N);
    for (int i = 0; i < N; ++i)
        a[(size_t) i] = { x[(size_t) (start + i)] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / N)), 0.0f };
    fft.perform (a.data(), b.data(), false);
    for (int i = 0; i < N; ++i) a[(size_t) i] = { std::log (std::abs (b[(size_t) i]) + 1e-9f), 0.0f };
    fft.perform (a.data(), b.data(), true);                 // cepstrum
    for (int i = 60; i < N - 60; ++i) b[(size_t) i] = { 0.0f, 0.0f };
    fft.perform (b.data(), a.data(), false);
    std::vector<double> e (N / 2);
    for (int i = 0; i < N / 2; ++i) e[(size_t) i] = a[(size_t) i].real() / N;
    return e;
}

/** Frequency scale factor that best maps the input envelope onto the output envelope (300-3500 Hz). */
static double formantScale (const std::vector<double>& ein, const std::vector<double>& eout, double sr)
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
            eng.process (&p, 1, juce::jmin (480, n - i), 1.0f, 1.0f);
        }
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;

    // 1. detector accuracy (synthetic voice and pure sine)
    {
        double worstV = 0, worstS = 0;
        for (double hz : { 82.4, 110.0, 146.8, 220.0, 293.7, 440.0, 587.3, 880.0 })
        {
            for (int kind = 0; kind < 2; ++kind)
            {
                tn::PitchDetector det; det.prepare (sr); det.setRange (55, 1400); det.setTracking (0.5f);
                Voice v (sr);
                double ph = 0, last = 0;
                for (int i = 0; i < (int) (0.5 * sr); ++i)
                {
                    float x;
                    if (kind == 0) x = v.next (hz);
                    else { ph += hz / sr; x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * ph); }
                    if (det.push (x) && det.voiced) last = det.hz;
                }
                const auto e = std::abs (cents (last, hz));
                if (e > 1.0) std::printf ("   detector miss: %s %.1f Hz -> %.2f Hz\n", kind == 0 ? "voice" : "sine", hz, last);
                (kind == 0 ? worstV : worstS) = std::max (kind == 0 ? worstV : worstS, e);
            }
        }
        check (worstV < 1.0, "detector, synthetic voice 82-880 Hz: worst error " + juce::String (worstV, 3) + " ct (< 1)");
        check (worstS < 0.5, "detector, sine 82-880 Hz: worst error " + juce::String (worstS, 3) + " ct (< 0.5)");
    }

    // 2. correction accuracy: sharp / flat input, C major, retune 0
    for (double off : { 35.0, -40.0, 18.0 })
    {
        Run r (sr);
        r.eng.settings.scale = 1; r.eng.settings.key = 0; r.eng.settings.retuneMs = 0;
        Voice v (sr);
        const auto hz = 440.0 * std::pow (2.0, off / 1200.0);
        r.go (1.0, [&] (int) { return 0.3f * v.next (hz); });
        const auto m = measureHz (r.out, (int) (0.6 * sr), 4800, sr);
        check (std::abs (cents (m, 440.0)) < 2.0, "correction from " + juce::String (off, 0) + " ct -> A4: output "
               + juce::String (cents (m, 440.0), 2) + " ct (< 2)");
        const auto lvl = 20 * std::log10 (rms (r.out, (int) (0.5 * sr), 9600) / rms (r.in, (int) (0.5 * sr), 9600));
        check (std::abs (lvl) < 1.0, "  level change " + juce::String (lvl, 2) + " dB (< 1)");
    }

    // 3. retune speed: 100 ms is slower than 0 ms
    {
        Run fast (sr), slow (sr);
        fast.eng.settings.retuneMs = 0; slow.eng.settings.retuneMs = 100; fast.eng.settings.scale = slow.eng.settings.scale = 1;
        Voice v1 (sr), v2 (sr);
        const auto hz = 440.0 * std::pow (2.0, 40.0 / 1200.0);
        fast.go (1.0, [&] (int) { return 0.3f * v1.next (hz); });
        slow.go (1.0, [&] (int) { return 0.3f * v2.next (hz); });
        const auto lat = fast.eng.getLatency();
        const auto at = lat + (int) (0.06 * sr);
        const auto ef = std::abs (cents (measureHz (fast.out, at, 1200, sr), 440.0));
        const auto es = std::abs (cents (measureHz (slow.out, at, 1200, sr), 440.0));
        const auto esLate = std::abs (cents (measureHz (slow.out, (int) (0.8 * sr), 4800, sr), 440.0));
        check (ef < 3.0 && es > 10.0 && esLate < 3.0, "retune 0 ms vs 100 ms at +60 ms: " + juce::String (ef, 1) + " / "
               + juce::String (es, 1) + " ct, slow settles to " + juce::String (esLate, 2) + " ct");
    }

    // 4. transpose accuracy and level
    for (int st : { 12, 7, -5, -12 })
    {
        Run r (sr);
        r.eng.settings.scale = 0; r.eng.settings.retuneMs = 0; r.eng.settings.transpose = (float) st;
        Voice v (sr);
        r.go (1.0, [&] (int) { return 0.3f * v.next (220.0); });
        const auto m = measureHz (r.out, (int) (0.6 * sr), 4800, sr);
        const auto err = cents (m, 220.0 * std::pow (2.0, st / 12.0));
        const auto lvl = 20 * std::log10 (rms (r.out, (int) (0.5 * sr), 9600) / rms (r.in, (int) (0.5 * sr), 9600));
        check (std::abs (err) < 3.0 && std::abs (lvl) < 2.0, "transpose " + juce::String (st) + " st: error " + juce::String (err, 2)
               + " ct, level " + juce::String (lvl, 2) + " dB");
    }

    // 5. formants: the output envelope is compared with the same voice synthesised at the target
    //    pitch with the expected vocal tract (scale 1.0 = exact match)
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
        check (std::abs (locked - 1.0) < 0.04, "formant lock, pitch +7 st: envelope vs ideal " + juce::String (locked, 3));
        check (std::abs (unlocked - 1.0) < 0.04, "formant unlocked (chipmunk), pitch +7 st: envelope vs ideal " + juce::String (unlocked, 3));
        check (std::abs (up4 - 1.0) < 0.04, "formant +4 st: envelope vs ideal " + juce::String (up4, 3));
        check (std::abs (throat - 1.0) < 0.04, "throat 125 %: envelope vs ideal " + juce::String (throat, 3));
    }

    // 6. latency and null: unvoiced noise passes untouched, exactly delayed
    {
        Run r (sr);
        juce::Random rnd (7);
        r.go (1.0, [&] (int) { return (rnd.nextFloat() * 2 - 1) * 0.2f; });
        const auto L = r.eng.getLatency();
        double err = 0, ref = 0;
        for (int i = 20000; i < 40000; ++i) { const auto e = r.out[(size_t) i] - r.in[(size_t) (i - L)]; err += e * e; ref += r.in[(size_t) i] * r.in[(size_t) i]; }
        const auto db = 10 * std::log10 (err / ref + 1e-30);
        check (L == 1200, "latency Alto/Tenor @48k = " + juce::String (L) + " samples (25.0 ms)");
        check (db < -80.0, "noise null vs delayed input: " + juce::String (db, 1) + " dB (< -80)");
    }
    // 6b. in-tune voice in chromatic mode stays phase-aligned with the dry signal
    {
        Run r (sr);
        r.eng.settings.scale = 0;
        Voice v (sr);
        r.go (1.5, [&] (int) { return 0.3f * v.next (440.0); });
        const auto L = r.eng.getLatency();
        double err = 0, ref = 0;
        for (int i = (int) (1.0 * sr); i < (int) (1.4 * sr); ++i) { const auto e = r.out[(size_t) i] - r.in[(size_t) (i - L)]; err += e * e; ref += r.in[(size_t) i] * r.in[(size_t) i]; }
        const auto db = 10 * std::log10 (err / ref + 1e-30);
        check (db < -60.0, "in-tune voice, wet vs dry residual " + juce::String (db, 1) + " dB (< -60: phase-coherent with Mix)");
    }

    // 7. hard tune: a slow glide 425 -> 455 Hz stays on A4
    {
        Run r (sr);
        r.eng.settings.scale = 1; r.eng.settings.hardTune = true;
        Voice v (sr);
        const auto n = (int) (1.5 * sr);
        r.go (1.5, [&] (int i) { return 0.3f * v.next (425.0 + 30.0 * i / n); });
        double worst = 0;
        for (double t = 0.3; t < 1.4; t += 0.1) worst = std::max (worst, std::abs (cents (measureHz (r.out, (int) (t * sr), 2400, sr), 440.0)));
        check (worst < 3.0, "hard tune glide 425-455 Hz held on A4: worst " + juce::String (worst, 2) + " ct (< 3)");
    }

    // 8. MIDI target (exact): held E4 pulls an A4 input down to E4
    {
        Run r (sr);
        r.eng.settings.midiMode = 2; r.eng.settings.retuneMs = 0;
        r.eng.held[64] = true;
        Voice v (sr);
        r.go (1.0, [&] (int) { return 0.3f * v.next (440.0); });
        const auto m = measureHz (r.out, (int) (0.6 * sr), 4800, sr);
        check (std::abs (cents (m, 329.628)) < 3.0, "MIDI target exact E4: output " + juce::String (m, 2) + " Hz");
    }

    // 9. created vibrato: 50 ct at 5 Hz
    {
        Run r (sr);
        r.eng.settings.scale = 1; r.eng.settings.retuneMs = 0; r.eng.settings.vibDepthCents = 50; r.eng.settings.vibRate = 5;
        r.eng.settings.vibDelayMs = 0; r.eng.settings.vibOnsetMs = 0;
        Voice v (sr);
        r.go (2.0, [&] (int) { return 0.3f * v.next (440.0); });
        double lo = 1e9, hi = -1e9;
        for (double t = 1.0; t < 1.6; t += 0.01) { const auto c = cents (measureHz (r.out, (int) (t * sr), 480, sr), 440.0); lo = std::min (lo, c); hi = std::max (hi, c); }
        check (hi > 40 && hi < 60 && lo < -40 && lo > -60, "created vibrato 50 ct: measured " + juce::String (lo, 1) + " .. " + juce::String (hi, 1) + " ct");
    }

    // 10. plugin: latency per input type and sample rate, state (with graph), silence, robustness
    {
        std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            p->setPlayConfigDetails (2, 2, rate, 512);
            p->prepareToPlay (rate, 512);
            check (p->getLatencySamples() == 2 * (int) std::ceil (rate / 80.0), "plugin latency @" + juce::String (rate, 0) + " = "
                   + juce::String (p->getLatencySamples()));
        }
        p->setPlayConfigDetails (2, 2, 48000.0, 512);
        p->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        b.clear();
        float peak = 0;
        for (int k = 0; k < 50; ++k) { p->processBlock (b, midi); peak = std::max (peak, b.getMagnitude (0, 512)); }
        check (peak == 0.0f, "silence in -> silence out");

        // random parameters + loud noise / sweeps: finite output, bounded level
        juce::Random rnd (11);
        bool finite = true;
        float maxOut = 0;
        double ph = 0;
        for (int k = 0; k < 600; ++k)
        {
            if (k % 20 == 0)
                for (auto* prm : p->getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
            for (int i = 0; i < 512; ++i)
            {
                ph += (100.0 + 900.0 * (k % 50) / 50.0) / 48000.0;
                const auto x = (float) std::sin (juce::MathConstants<double>::twoPi * ph) * 0.7f + (rnd.nextFloat() - 0.5f) * 0.05f;
                b.setSample (0, i, x); b.setSample (1, i, x * 0.8f);
            }
            p->processBlock (b, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { finite = finite && std::isfinite (b.getSample (c, i)); maxOut = std::max (maxOut, std::abs (b.getSample (c, i))); }
        }
        check (finite, "random parameters: output always finite");
        check (maxOut < 8.0f, "random parameters: output peak " + juce::String (juce::Decibels::gainToDecibels (maxOut), 1) + " dBFS (bounded)");

        juce::MemoryBlock st;
        p->getStateInformation (st);
        std::unique_ptr<juce::AudioProcessor> q (createPluginFilter());
        q->setStateInformation (st.getData(), (int) st.getSize());
        bool same = true;
        for (int i = 0; i < p->getParameters().size(); ++i)
        {
            const auto ok = p->getParameters()[i]->getCurrentValueAsText() == q->getParameters()[i]->getCurrentValueAsText();
            if (! ok) std::printf ("   state mismatch: %s %f vs %f\n", p->getParameters()[i]->getName (30).toRawUTF8(), p->getParameters()[i]->getValue(), q->getParameters()[i]->getValue());
            same = same && ok;
        }
        check (same, "state save / restore: all " + juce::String (p->getParameters().size()) + " parameters");

        tn::GraphTrack g;
        for (int f = 0; f < 500; ++f) { g.capture (f, 60.0f + f * 0.001f); g.setEdit (f, 0.5f); }
        tn::GraphTrack g2;
        g2.fromBlock (g.toBlock());
        check (g2.numFrames() == 500 && std::abs (g2.detected (250) - 60.25f) < 1e-5f && g2.edit (499) == 0.5f, "graph track save / restore");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILURES", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
