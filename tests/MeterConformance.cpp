// EBU Tech 3341 (loudness, true peak) and Tech 3342 (loudness range) conformance checks for the
// XAZA meters, with the test signals synthesised from their published definitions (stereo cases).
// Exit code != 0 on failure.
#include <xalza_core/xalza_core.h>
#include <cstdio>
#include <algorithm>

static int failures = 0;
static void check (bool ok, const juce::String& name, double value, double expected)
{
    std::printf ("[%s] %-62s %8.3f  (expected %.1f)\n", ok ? "PASS" : "FAIL", name.toRawUTF8(), value, expected);
    if (! ok) ++failures;
}

struct Seg { double dbfs, seconds; double hz = 1000.0; };

// stereo sine segments, phase-continuous, peak level in dBFS per channel
static juce::AudioBuffer<float> make (double fs, std::initializer_list<Seg> segs)
{
    int total = 0;
    for (auto& s : segs) total += (int) std::llround (s.seconds * fs);
    juce::AudioBuffer<float> b (2, total);
    int pos = 0; double ph = 0.0;
    for (auto& s : segs)
    {
        const int n = (int) std::llround (s.seconds * fs);
        const auto a = std::pow (10.0, s.dbfs / 20.0);
        for (int i = 0; i < n; ++i, ++pos)
        {
            const auto v = (float) (a * std::sin (ph));
            ph += juce::MathConstants<double>::twoPi * s.hz / fs;
            b.setSample (0, pos, v); b.setSample (1, pos, v);
        }
    }
    return b;
}

struct Readings { float m, s, i, lra, mMin = 1e9f, mMax = -1e9f, sMin = 1e9f, sMax = -1e9f; };

static Readings run (double fs, const juce::AudioBuffer<float>& sig, double watchFromS = 1e9, int block = 512)
{
    xalza::LoudnessMeter lm;
    lm.prepare (fs, 2);
    Readings r {};
    juce::AudioBuffer<float> blk (2, block);
    for (int p = 0; p < sig.getNumSamples(); p += block)
    {
        const int n = juce::jmin (block, sig.getNumSamples() - p);
        blk.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c) blk.copyFrom (c, 0, sig, c, p, n);
        lm.process (blk);
        if ((p + n) / fs >= watchFromS)
        {
            r.mMin = juce::jmin (r.mMin, lm.getMomentary()); r.mMax = juce::jmax (r.mMax, lm.getMomentary());
            r.sMin = juce::jmin (r.sMin, lm.getShortTerm()); r.sMax = juce::jmax (r.sMax, lm.getShortTerm());
        }
    }
    r.m = lm.getMomentary(); r.s = lm.getShortTerm(); r.i = lm.getIntegrated(); r.lra = lm.getRange();
    return r;
}

static void loudnessCases (double fs)
{
    const auto tag = " @" + juce::String ((int) fs) + " Hz";
    {   // 3341 case 1 / 2: steady tone
        auto r = run (fs, make (fs, { { -23.0, 20.0 } }));
        check (std::abs (r.m + 23) <= 0.1 && std::abs (r.s + 23) <= 0.1 && std::abs (r.i + 23) <= 0.1, "3341 #1 -23 dBFS tone: M/S/I -23.0" + tag, r.i, -23.0);
        r = run (fs, make (fs, { { -33.0, 20.0 } }));
        check (std::abs (r.m + 33) <= 0.1 && std::abs (r.s + 33) <= 0.1 && std::abs (r.i + 33) <= 0.1, "3341 #2 -33 dBFS tone: M/S/I -33.0" + tag, r.i, -33.0);
    }
    auto r3 = run (fs, make (fs, { { -36, 10 }, { -23, 60 }, { -36, 10 } }));
    check (std::abs (r3.i + 23) <= 0.1, "3341 #3 relative gate: I -23.0" + tag, r3.i, -23.0);
    auto r4 = run (fs, make (fs, { { -72, 10 }, { -36, 10 }, { -23, 60 }, { -36, 10 }, { -72, 10 } }));
    check (std::abs (r4.i + 23) <= 0.1, "3341 #4 absolute + relative gate: I -23.0" + tag, r4.i, -23.0);
    auto r5 = run (fs, make (fs, { { -26, 20 }, { -20, 20.1 }, { -26, 20 } }));
    check (std::abs (r5.i + 23) <= 0.1, "3341 #5 level steps: I -23.0" + tag, r5.i, -23.0);

    {   // 3341 case 9: short-term constancy, 20 x (1.34 s @ -20 + 1.66 s @ -30)
        juce::AudioBuffer<float> sig;
        std::vector<Seg> v;
        for (int k = 0; k < 20; ++k) { v.push_back ({ -20, 1.34 }); v.push_back ({ -30, 1.66 }); }
        int total = 0; for (auto& s : v) total += (int) std::llround (s.seconds * fs);
        sig.setSize (2, total); int pos = 0; double ph = 0;
        for (auto& s : v)
        {
            const int n = (int) std::llround (s.seconds * fs); const auto a = std::pow (10.0, s.dbfs / 20.0);
            for (int i = 0; i < n; ++i, ++pos) { const auto x = (float) (a * std::sin (ph)); ph += juce::MathConstants<double>::twoPi * 1000.0 / fs; sig.setSample (0, pos, x); sig.setSample (1, pos, x); }
        }
        auto r = run (fs, sig, 3.0);
        check (r.sMin >= -23.1f && r.sMax <= -22.9f, "3341 #9 short-term constant at -23.0 (min..max)" + tag, r.sMax - r.sMin, 0.0);
        check (r.sMin >= -23.1f, "3341 #9 short-term min" + tag, r.sMin, -23.0);
    }
    {   // 3341 case 12: momentary constancy, 25 x (0.18 s @ -20 + 0.22 s @ -30)
        std::vector<Seg> v;
        for (int k = 0; k < 25; ++k) { v.push_back ({ -20, 0.18 }); v.push_back ({ -30, 0.22 }); }
        juce::AudioBuffer<float> sig; int total = 0; for (auto& s : v) total += (int) std::llround (s.seconds * fs);
        sig.setSize (2, total); int pos = 0; double ph = 0;
        for (auto& s : v)
        {
            const int n = (int) std::llround (s.seconds * fs); const auto a = std::pow (10.0, s.dbfs / 20.0);
            for (int i = 0; i < n; ++i, ++pos) { const auto x = (float) (a * std::sin (ph)); ph += juce::MathConstants<double>::twoPi * 1000.0 / fs; sig.setSample (0, pos, x); sig.setSample (1, pos, x); }
        }
        auto r = run (fs, sig, 0.4);
        check (r.mMin >= -23.1f && r.mMax <= -22.9f, "3341 #12 momentary constant at -23.0 (max)" + tag, r.mMax, -23.0);
        check (r.mMin >= -23.1f, "3341 #12 momentary min" + tag, r.mMin, -23.0);
    }

    // Tech 3342 loudness range
    struct L { std::initializer_list<Seg> segs; double expected; const char* name; };
    const L cases[] = { { { { -20, 20 }, { -30, 20 } }, 10, "3342 #1 -20/-30: LRA 10" },
                        { { { -20, 20 }, { -15, 20 } }, 5, "3342 #2 -20/-15: LRA 5" },
                        { { { -40, 20 }, { -20, 20 } }, 20, "3342 #3 -40/-20: LRA 20" },
                        { { { -50, 20 }, { -35, 20 }, { -20, 20 }, { -35, 20 }, { -50, 20 } }, 15, "3342 #4 -50/-35/-20/-35/-50: LRA 15" } };
    for (auto& c : cases)
    {
        auto r = run (fs, make (fs, c.segs));
        check (std::abs (r.lra - c.expected) <= 1.0, juce::String (c.name) + tag, r.lra, c.expected);
    }
}

static void truePeakCases()
{
    // Tech 3341 #15-#18 at 48 kHz: sines at fs/4, fs/6, fs/8 with phase offsets; true peak -6.0 (+0.2 / -0.4)
    // plus the same signals at 0 dBTP (#19-like)
    const double fs = 48000.0;
    struct T { double div, phaseDeg, peakDb; };
    const T cases[] = { { 4, 0, -6 }, { 4, 45, -6 }, { 6, 60, -6 }, { 8, 67.5, -6 }, { 4, 45, 0 }, { 6, 60, 0 }, { 8, 67.5, 0 } };
    for (auto& t : cases)
    {
        juce::AudioBuffer<float> b (2, (int) fs);
        const auto a = std::pow (10.0, t.peakDb / 20.0);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            // 50 ms raised-cosine fades: an abrupt start would make the band-limited signal itself overshoot
            const int fade = (int) (0.05 * fs), n = b.getNumSamples();
            const auto env = i < fade ? 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * i / fade)
                           : i > n - fade ? 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * (n - i) / fade) : 1.0;
            const auto v = (float) (env * a * std::sin (juce::MathConstants<double>::twoPi * i / t.div + t.phaseDeg * juce::MathConstants<double>::pi / 180.0));
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        xalza::TruePeakMeter tp;
        tp.prepare (fs, 512, 2);
        juce::AudioBuffer<float> blk (2, 512);
        for (int p = 0; p < b.getNumSamples(); p += 512)
        {
            const int n = juce::jmin (512, b.getNumSamples() - p);
            blk.setSize (2, n, false, false, true);
            for (int c = 0; c < 2; ++c) blk.copyFrom (c, 0, b, c, p, n);
            tp.process (blk);
        }
        const auto v = tp.getMaxDb();
        const auto samplePeak = juce::Decibels::gainToDecibels (b.getMagnitude (0, b.getNumSamples()));
        check (v - t.peakDb <= 0.2 && v - t.peakDb >= -0.4,
               juce::String ("3341 true peak fs/") + juce::String ((int) t.div) + " phase " + juce::String (t.phaseDeg, 1)
                   + " (sample peak " + juce::String (samplePeak, 2) + ")", v, t.peakDb);
    }
}

static void analyzerCases()
{
    const double fs = 48000.0;
    auto runAn = [&] (auto gen, double seconds)
    {
        xalza::SignalAnalyzer an;
        const int hop = 800;   // 60 updates per second
        std::vector<float> l (xalza::SignalAnalyzer::fftSize, 0.0f), r (l.size(), 0.0f);
        for (int p = 0; p < (int) (seconds * fs); p += hop)
        {
            std::rotate (l.begin(), l.begin() + hop, l.end()); std::rotate (r.begin(), r.begin() + hop, r.end());
            for (int i = 0; i < hop; ++i) { auto lr = gen (p + i); l[l.size() - hop + (size_t) i] = lr.first; r[r.size() - hop + (size_t) i] = lr.second; }
            an.analyse (l.data(), r.data(), (int) l.size(), hop, fs, (float) (hop / fs));
        }
        return std::pair<xalza::AudioFeatures, std::vector<float>> (an.features(), an.spectrumDb());
    };
    const auto tw = juce::MathConstants<double>::twoPi;
    {
        auto [f, spec] = runAn ([&] (int i) { const auto v = (float) (0.5 * std::sin (tw * 1000.0 * i / fs)); return std::pair<float, float> (v, v); }, 2.0);
        check (std::abs (f.rmsMeterDb - (-6.0206f - 3.0103f)) < 0.02f, "RMS meter: -6 dBFS sine = -9.03 dB RMS", f.rmsMeterDb, -9.03);
        check (std::abs (f.correlationMeter - 1.0f) < 0.01f, "correlation: L = R -> +1", f.correlationMeter, 1.0);
    }
    {
        auto [f, spec] = runAn ([&] (int i) { const auto v = (float) (0.5 * std::sin (tw * 1000.0 * i / fs)); return std::pair<float, float> (v, -v); }, 2.0);
        check (std::abs (f.correlationMeter + 1.0f) < 0.01f, "correlation: L = -R -> -1", f.correlationMeter, -1.0);
    }
    {
        juce::Random rng (7);
        auto [f, spec] = runAn ([&] (int) { return std::pair<float, float> (rng.nextFloat() - 0.5f, rng.nextFloat() - 0.5f); }, 4.0);
        check (std::abs (f.correlationMeter) < 0.1f, "correlation: independent noise -> 0", f.correlationMeter, 0.0);
    }
    {
        auto [f, spec] = runAn ([&] (int i) { return std::pair<float, float> ((float) std::sin (tw * 1000.0 * i / fs), (float) std::cos (tw * 1000.0 * i / fs)); }, 2.0);
        check (std::abs (f.correlationMeter) < 0.02f, "correlation: 90 degree pair -> 0", f.correlationMeter, 0.0);
    }
    // spectrum: a -12 dBFS sine (mid) reads -12 dB at its bin, on and between bins
    const auto binHz = fs / xalza::SignalAnalyzer::fftSize;
    for (double off : { 0.0, 0.25, 0.5 })
    {
        const auto hz = (40.0 + off) * binHz;
        auto [f, spec] = runAn ([&] (int i) { const auto v = (float) (0.25 * std::sin (tw * hz * i / fs)); return std::pair<float, float> (v, v); }, 1.0);
        const auto peak = *std::max_element (spec.begin() + 30, spec.begin() + 50);
        check (std::abs (peak + 12.04f) < 0.1f, "spectrum: -12 dBFS sine, " + juce::String (off, 2) + " bin offset", peak, -12.04);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    for (double fs : { 44100.0, 48000.0, 96000.0 }) loudnessCases (fs);
    truePeakCases();
    analyzerCases();
    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
