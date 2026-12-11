// Minimal DSP checks for xalza_core. Exit code != 0 on failure.
#include <xalza_core/xalza_core.h>
#include <cstdio>
#include <random>

static int failures = 0;

static void check (bool ok, const char* name, double value)
{
    std::printf ("[%s] %-48s %.3f\n", ok ? "PASS" : "FAIL", name, value);
    if (! ok) ++failures;
}

static juce::AudioBuffer<float> sine (double fs, double freq, float amp, double seconds, double phase = 0.0)
{
    juce::AudioBuffer<float> b (2, (int) (fs * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto v = amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / fs + phase);
        b.setSample (0, i, v);
        b.setSample (1, i, v);
    }
    return b;
}

static void testLoudness (double fs)
{
    // EBU Tech 3341 case: stereo 1 kHz sine at -23 dBFS -> -23.0 LUFS
    xalza::LoudnessMeter m;
    m.prepare (fs, 2);
    auto b = sine (fs, 1000.0, juce::Decibels::decibelsToGain (-23.0f), 20.0);
    for (int pos = 0; pos < b.getNumSamples(); pos += 512)
    {
        const auto n = juce::jmin (512, b.getNumSamples() - pos);
        juce::AudioBuffer<float> chunk (b.getArrayOfWritePointers(), 2, pos, n);
        m.process (chunk);
    }
    const auto name = juce::String ("integrated -23 LUFS @ ") + juce::String ((int) fs);
    check (std::abs (m.getIntegrated() + 23.0f) < 0.1f, name.toRawUTF8(), m.getIntegrated());
    check (std::abs (m.getShortTerm() + 23.0f) < 0.1f, "short-term -23 LUFS", m.getShortTerm());
    check (m.getRange() < 0.5f, "range ~0 LU for steady tone", m.getRange());
}

static void testTruePeak()
{
    // fs/4 sine with 45 deg phase: samples at 0.707, true peak at 1.0 (0 dBTP)
    const double fs = 48000.0;
    xalza::TruePeakMeter tp;
    tp.prepare (fs, 4800, 2);
    auto b = sine (fs, fs / 4.0, 1.0f, 0.1, juce::MathConstants<double>::pi / 4.0);
    tp.process (b);
    check (std::abs (tp.getMaxDb()) < 0.3f, "true peak of fs/4 sine ~0 dBTP", tp.getMaxDb());
    check (b.getMagnitude (0, b.getNumSamples()) < 0.72f, "sample peak is ~-3 dB", b.getMagnitude (0, b.getNumSamples()));
}

static void testLimiter()
{
    const double fs = 192000.0;
    const float ceiling = juce::Decibels::decibelsToGain (-1.0f);
    xalza::LookaheadLimiter lim;
    lim.prepare (fs, 2, 1.5);
    lim.setCeiling (ceiling);
    lim.setReleaseMs (50.0f);

    std::mt19937 rng (1);
    std::normal_distribution<float> dist (0.0f, 1.0f);   // ~+12 dB crest over ceiling
    juce::AudioBuffer<float> b (2, (int) fs);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, dist (rng) * 1.5f);

    // unity transparency check signal: quiet sine must pass unchanged (only delayed)
    juce::dsp::AudioBlock<float> block (b);
    for (size_t pos = 0; pos < block.getNumSamples(); pos += 480)
        lim.process (block.getSubBlock (pos, juce::jmin ((size_t) 480, block.getNumSamples() - pos)));

    check (b.getMagnitude (0, b.getNumSamples()) <= ceiling + 1.0e-6f, "limiter output <= ceiling", b.getMagnitude (0, b.getNumSamples()));

    xalza::LookaheadLimiter quiet;
    quiet.prepare (fs, 2, 1.5);
    quiet.setCeiling (ceiling);
    auto s = sine (fs, 440.0, 0.5f, 0.2);
    auto ref = s;
    juce::dsp::AudioBlock<float> sb (s);
    quiet.process (sb);
    float maxErr = 0.0f;
    const auto L = quiet.getLatencySamples();
    for (int i = L; i < s.getNumSamples(); ++i)
        maxErr = juce::jmax (maxErr, std::abs (s.getSample (0, i) - ref.getSample (0, i - L)));
    check (maxErr < 1.0e-6f, "below ceiling: bit-transparent (delayed)", maxErr);
}

static void testLimiterModes()
{
    const double fs = 96000.0;
    const float ceiling = juce::Decibels::decibelsToGain (-0.3f);
    std::mt19937 rng (7);
    std::normal_distribution<float> dist (0.0f, 1.0f);

    for (auto [link, autoRel] : { std::pair { 0.0f, 1.0f }, std::pair { 0.5f, 0.5f }, std::pair { 1.0f, 0.0f } })
    {
        xalza::LookaheadLimiter lim;
        lim.prepare (fs, 2, 1.0);
        lim.setCeiling (ceiling);
        lim.setReleaseMs (20.0f);
        lim.setStereoLink (link);
        lim.setAutoRelease (autoRel);

        juce::AudioBuffer<float> b (2, (int) fs);
        for (int i = 0; i < b.getNumSamples(); ++i)   // decorrelated, unbalanced channels
        {
            b.setSample (0, i, dist (rng) * 2.0f);
            b.setSample (1, i, dist (rng) * 0.6f);
        }
        juce::dsp::AudioBlock<float> block (b);
        for (size_t pos = 0; pos < block.getNumSamples(); pos += 333)
            lim.process (block.getSubBlock (pos, juce::jmin ((size_t) 333, block.getNumSamples() - pos)));
        const auto name = juce::String ("limiter <= ceiling, link ") + juce::String (link) + " auto " + juce::String (autoRel);
        check (b.getMagnitude (0, b.getNumSamples()) <= ceiling + 1.0e-6f, name.toRawUTF8(), b.getMagnitude (0, b.getNumSamples()));
    }
}

static void testClipper()
{
    xalza::SoftClipper c;
    c.threshold = 0.5f;
    float maxOut = 0.0f, maxSlopeJump = 0.0f, prevSlope = 1.0f;
    for (int i = 1; i < 20000; ++i)
    {
        const auto x = i * 0.0002f, dx = 1.0e-4f;
        maxOut = juce::jmax (maxOut, c.processSample (x));
        const auto slope = (c.processSample (x + dx) - c.processSample (x)) / dx;
        maxSlopeJump = juce::jmax (maxSlopeJump, std::abs (slope - prevSlope));
        prevSlope = slope;
    }
    check (maxOut <= 0.5f, "soft clipper never exceeds threshold", maxOut);
    check (maxSlopeJump < 0.01f, "soft clipper has a smooth knee", maxSlopeJump);
    check (c.processSample (0.2f) == 0.2f, "soft clipper is linear below the knee", c.processSample (0.2f));
}

static void testCrossover (int numBands)
{
    const double fs = 48000.0;
    const int n = 1 << 14;
    xalza::Crossover x;
    x.prepare ({ fs, (juce::uint32) n, 1 }, numBands);

    juce::AudioBuffer<float> in (1, n), out (1, n);
    in.clear();
    in.setSample (0, 0, 1.0f);
    x.process (in);
    x.sum (out, n);

    juce::dsp::FFT fft (14);
    std::vector<float> data ((size_t) n * 2, 0.0f);
    std::copy (out.getReadPointer (0), out.getReadPointer (0) + n, data.begin());
    fft.performFrequencyOnlyForwardTransform (data.data());
    float worst = 0.0f;
    for (int k = 1; k < n / 2; ++k)
        worst = juce::jmax (worst, std::abs (juce::Decibels::gainToDecibels (data[(size_t) k])));
    const auto name = juce::String (numBands) + "-band crossover sums flat (max dB dev)";
    check (worst < 0.01f, name.toRawUTF8(), worst);
}

static void testMidSide()
{
    juce::AudioBuffer<float> b (2, 64), ref;
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 64; ++i)
            b.setSample (ch, i, d (rng));
    ref.makeCopyOf (b);
    juce::dsp::AudioBlock<float> block (b);
    xalza::midside::encode (block);
    xalza::midside::decode (block);
    float err = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 64; ++i)
            err = juce::jmax (err, std::abs (b.getSample (ch, i) - ref.getSample (ch, i)));
    check (err < 1.0e-6f, "M/S encode + decode is lossless", err);
}

// Feeds a generator through AudioTap + SignalAnalyzer at 60 frames per second
template <typename Gen>
static void runAnalyzer (xalza::SignalAnalyzer& an, xalza::AudioTap& tap, double fs, double seconds, Gen&& gen)
{
    const int perFrame = (int) (fs / 60.0);
    juce::AudioBuffer<float> b (2, perFrame);
    int64_t n = 0;
    tap.setSampleRate (fs);
    for (int frame = 0; frame < (int) (seconds * 60.0); ++frame)
    {
        for (int i = 0; i < perFrame; ++i, ++n)
        {
            const auto [l, r] = gen (n);
            b.setSample (0, i, l);
            b.setSample (1, i, r);
        }
        tap.push (b);
        an.update (tap, 1.0f / 60.0f);
    }
}

static void testAnalyzer()
{
    const double fs = 48000.0;
    {
        xalza::AudioTap tap; xalza::SignalAnalyzer an;
        runAnalyzer (an, tap, fs, 2.0, [&] (int64_t n) {
            const auto v = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * n / fs);
            return std::pair { v, v }; });
        const auto& f = an.features();
        check (std::abs (f.centroidHz - 1000.0f) < 60.0f, "analyzer: centroid of 1 kHz sine", f.centroidHz);
        check (f.bands[xalza::AudioFeatures::mid] > 0.9f && f.bands[xalza::AudioFeatures::sub] < 0.2f,
               "analyzer: 1 kHz lands in the mid band", f.bands[xalza::AudioFeatures::mid]);
        check (f.correlation > 0.99f, "analyzer: mono correlation +1", f.correlation);
        check (std::abs (f.rmsDb + 9.03f) < 0.3f, "analyzer: RMS of 0.5 sine = -9 dBFS", f.rmsDb);
    }
    {
        xalza::AudioTap tap; xalza::SignalAnalyzer an;
        runAnalyzer (an, tap, fs, 1.0, [&] (int64_t n) {
            const auto v = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 300.0 * n / fs);
            return std::pair { v, -v }; });
        check (an.features().correlation < -0.99f, "analyzer: inverted correlation -1", an.features().correlation);
        check (an.features().width > 0.99f, "analyzer: inverted = all side", an.features().width);
    }
    {
        // kick-like bursts at 120 BPM (every 0.5 s) over quiet noise
        xalza::AudioTap tap; xalza::SignalAnalyzer an;
        std::mt19937 rng (5);
        std::normal_distribution<float> d (0.0f, 0.003f);
        int onsets = 0;
        const int perFrame = (int) (fs / 60.0);
        juce::AudioBuffer<float> b (2, perFrame);
        int64_t n = 0;
        tap.setSampleRate (fs);
        for (int frame = 0; frame < 8 * 60; ++frame)
        {
            for (int i = 0; i < perFrame; ++i, ++n)
            {
                const auto t = (double) (n % 24000) / fs;   // time since last kick
                const auto kick = (float) (0.9 * std::exp (-t * 30.0) * std::sin (juce::MathConstants<double>::twoPi * 60.0 * t));
                b.setSample (0, i, kick + d (rng));
                b.setSample (1, i, kick + d (rng));
            }
            tap.push (b);
            an.update (tap, 1.0f / 60.0f);
            onsets += an.features().onset ? 1 : 0;
        }
        check (onsets >= 14 && onsets <= 17, "analyzer: 16 kicks in 8 s -> onsets", (double) onsets);
        check (std::abs (an.features().bpm - 120.0f) < 3.0f, "analyzer: tempo 120 BPM", an.features().bpm);
    }
    {
        // the tap must not change the audio and must skip work when disabled
        xalza::AudioTap tap;
        juce::AudioBuffer<float> b (2, 64);
        b.setSample (0, 3, 0.25f);
        tap.setEnabled (false);
        tap.push (b);
        float l[64], r[64];
        const auto got = tap.readNew (l, r, 64);
        check (got == 0 && b.getSample (0, 3) == 0.25f, "tap: disabled = no copy, audio untouched", (double) got);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    testLoudness (44100.0);
    testLoudness (48000.0);
    testLoudness (96000.0);
    testTruePeak();
    testLimiter();
    testLimiterModes();
    testClipper();
    testCrossover (2);
    testCrossover (3);
    testCrossover (4);
    testMidSide();
    testAnalyzer();
    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
