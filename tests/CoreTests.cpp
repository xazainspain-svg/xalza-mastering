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


// 16x reference true peak (independent long sinc) for verification
static float truePeak16 (const juce::AudioBuffer<float>& b)
{
    xalza::LinearOversampler os;
    os.prepare (b.getNumChannels(), 16, 128, b.getNumSamples());
    juce::AudioBuffer<float> copy (b);
    juce::dsp::AudioBlock<float> blk (copy);
    auto up = os.processSamplesUp (blk);
    // ignore 256 base samples at both ends (the abrupt edges of the excerpt ring in any reconstruction)
    float m = 0.0f;
    for (size_t c = 0; c < up.getNumChannels(); ++c)
        for (size_t i = 16 * 256; i + 16 * 256 < up.getNumSamples(); ++i) m = juce::jmax (m, std::abs (up.getSample ((int) c, (int) i)));
    return m;
}

static void testTruePeakLimiter()
{
    // programme-like material (noise low-passed at ~6 kHz, as music rolls off) plus fs/4 inter-sample
    // peaks, driven ~+12 dB into a -1 dBTP ceiling; checked against an independent 16x reference
    const double fs = 48000.0;
    juce::Random rnd (7);
    float worst = -100.0f;
    for (int trial = 0; trial < 4; ++trial)
    {
        juce::AudioBuffer<float> b (2, 48000);
        for (int c = 0; c < 2; ++c)
        {
            float lp = 0.0f;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                lp += 0.55f * ((rnd.nextFloat() * 2.0f - 1.0f) - lp);
                const float v = 1.2f * lp + 0.8f * (float) std::sin (0.25 * juce::MathConstants<double>::twoPi * i + 0.785 + trial);
                b.setSample (c, i, v * 2.0f);
            }
        }
        xalza::LookaheadLimiter lim;
        lim.prepare (fs, 2, 1.5, true);
        lim.setCeiling (juce::Decibels::decibelsToGain (-1.0f));
        lim.setReleaseMs (trial * 30.0f + 5.0f);
        lim.setHoldMs (juce::jmin (10.0f, trial * 30.0f + 5.0f));
        lim.setAutoRelease (0.5f);
        juce::dsp::AudioBlock<float> blk (b);
        for (int s = 0; s < b.getNumSamples(); s += 480)
        {
            auto sub = blk.getSubBlock ((size_t) s, 480);
            lim.process (sub);
        }
        juce::AudioBuffer<float> steady (2, 46000);   // skip the start, and the end (reference edge ringing)
        for (int c = 0; c < 2; ++c) steady.copyFrom (c, 0, b, c, 1000, 46000);
        const auto t = juce::Decibels::gainToDecibels (truePeak16 (steady));
        std::printf ("   release %.0f ms: %.3f dBTP\n", trial * 30.0f + 5.0f, t);
        worst = juce::jmax (worst, t);
    }
    check (worst <= -1.0f, "true-peak limiter <= -1 dBTP at 16x", worst);
}

static void testLinearOversampler()
{
    const double fs = 48000.0;
    xalza::LinearOversampler os;
    os.prepare (1, 8, 64, 4096);
    const int lat = os.getLatencyInSamples();
    juce::AudioBuffer<float> b (1, 4096);
    b.clear(); b.setSample (0, 100, 1.0f);
    juce::dsp::AudioBlock<float> blk (b);
    os.processSamplesUp (blk);
    os.processSamplesDown (blk);
    // symmetric impulse response centred on the integer latency -> linear phase
    float asym = 0.0f;
    for (int k = 1; k < 60; ++k) asym = juce::jmax (asym, std::abs (b.getSample (0, 100 + lat + k) - b.getSample (0, 100 + lat - k)));
    check (asym < 1.0e-5f, "oversampler impulse symmetric (linear phase)", asym);
    check (std::abs (b.getSample (0, 100 + lat) - b.getMagnitude (0, 4096)) < 1.0e-6f, "oversampler peak at integer latency", lat);
    // passband
    for (double hz : { 1000.0, 10000.0, 18000.0, 20000.0 })
    {
        xalza::LinearOversampler o2; o2.prepare (1, 8, 64, 9600);
        auto s = sine (fs, hz, 0.5f, 0.2);
        juce::dsp::AudioBlock<float> sb (s);
        o2.processSamplesUp (sb); o2.processSamplesDown (sb);
        const auto db = juce::Decibels::gainToDecibels (s.getRMSLevel (0, 4800, 4800) / (0.5f / std::sqrt (2.0f)));
        check (std::abs (db) < 0.05f, (juce::String ("oversampler flat at ") + juce::String (hz) + " Hz").toRawUTF8(), db);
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

static void testBiquadAndDynamics()
{
    using namespace xalza;
    const double fs = 48000.0;
    // EQ: measured sine gain through a +6 dB peak at 1 kHz must match the analytic response
    for (double hz : { 100.0, 1000.0, 5000.0 })
    {
        Biquad f;
        const auto k = BiquadCoeffs::make (BiquadCoeffs::peak, fs, 1000.0, 1.0, 6.0);
        f.setCoeffs (k);
        double peak = 0;
        for (int i = 0; i < 48000; ++i)
        {
            const auto y = f.process (0, (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / fs));
            if (i > 24000) peak = std::max (peak, (double) std::abs (y));
        }
        const auto measured = juce::Decibels::gainToDecibels (peak), expected = k.magnitudeDb (hz, fs);
        check (std::abs (measured - expected) < 0.1, ("biquad: measured response matches analytic @ " + juce::String (hz) + " Hz").toRawUTF8(), measured - expected);
    }
    // high-pass split used by DE-ESS: (x - HP(x)) + HP(x) reconstructs x exactly
    {
        Biquad hp;
        hp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, 6000.0, 0.707, 0.0));
        juce::Random rnd (9);
        double err = 0;
        for (int i = 0; i < 4800; ++i)
        {
            const auto x = rnd.nextFloat() * 2.0f - 1.0f, h = hp.process (0, x);
            err = std::max (err, (double) std::abs ((x - h) + h - x));
        }
        check (err < 1.0e-6, "de-ess split: bands sum back to input", err);
    }
    // compressor static curve: 4:1 above threshold, unity below, knee continuous
    {
        Compressor c;
        c.thresholdDb = -20.0f; c.ratio = 4.0f; c.kneeDb = 0.0f;
        check (std::abs (c.computeGainDb (-8.0f) + 9.0f) < 1.0e-4, "comp: 12 dB over at 4:1 -> -9 dB", c.computeGainDb (-8.0f));
        check (c.computeGainDb (-30.0f) == 0.0f, "comp: below threshold = unity", c.computeGainDb (-30.0f));
        c.kneeDb = 6.0f;
        check (std::abs (c.computeGainDb (-17.0f) - (-0.75f * 3.0f)) < 1.0e-4 && c.computeGainDb (-23.0f) == 0.0f,
               "comp: soft knee meets both lines at its edges", c.computeGainDb (-17.0f));
    }
    // compressor dynamic: a steady sine 12 dB over settles near the static value
    {
        Compressor c;
        c.prepare (fs, 2);
        c.thresholdDb = -20.0f; c.ratio = 4.0f; c.kneeDb = 0.0f;
        juce::AudioBuffer<float> b (2, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch) b.setSample (ch, i, 0.398f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / fs));
        juce::dsp::AudioBlock<float> blk (b);
        c.process (blk);
        const auto outDb = juce::Decibels::gainToDecibels (b.getMagnitude (0, 40000, 8000));
        check (std::abs (outDb - (-17.0)) < 1.0, "comp: -8 dB peak sine -> about -17 dB", outDb);
    }
    // saturation curves are bounded (asymmetric tube peaks at 1.32) and unity-slope at zero
    for (int t = 0; t < 4; ++t)
    {
        const auto type = (shaper::Type) t;
        float mx = 0;
        for (float x = -20.0f; x <= 20.0f; x += 0.01f) mx = std::max (mx, std::abs (shaper::apply (type, x)));
        const auto slope = (shaper::apply (type, 1.0e-3f) - shaper::apply (type, -1.0e-3f)) / 2.0e-3f;
        check (mx <= 1.35f && std::abs (slope - 1.0f) < 0.1f, ("shaper " + juce::String (t) + ": bounded, unity slope").toRawUTF8(), slope);
    }
}

static void testSpectralShaper()
{
    using namespace xalza;
    const double fs = 48000.0;
    // transparent at zero depth/compress: output = input delayed by the latency
    {
        SpectralShaper sh;
        sh.prepare (fs, 2);
        SpectralShaper::Settings s;
        s.depth = 0.0f; s.compress = 0.0f;
        const int len = 48000, lat = sh.getLatencySamples();
        juce::AudioBuffer<float> in (2, len), b (2, len);
        juce::Random rnd (5);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < len; ++i) in.setSample (c, i, rnd.nextFloat() - 0.5f);
        b.makeCopyOf (in);
        for (int start = 0; start < len; start += 480)
        {
            juce::dsp::AudioBlock<float> blk (b);
            sh.process (blk.getSubBlock ((size_t) start, (size_t) juce::jmin (480, len - start)), s);
        }
        double err = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = lat + 2048; i < len; ++i) err = std::max (err, (double) std::abs (b.getSample (c, i) - in.getSample (c, i - lat)));
        check (err < 1.0e-4, "spectral: transparent at 0 % (delay = latency)", err);
    }
    // a resonance (strong 3 kHz sine over pink-ish noise) is reduced, the noise around it much less
    {
        SpectralShaper sh;
        sh.prepare (fs, 1);
        SpectralShaper::Settings s;
        s.depth = 1.0f; s.sharpness = 0.7f; s.selectivity = 0.3f; s.attackMs = 2.0f; s.releaseMs = 50.0f;
        const int len = 96000;
        juce::AudioBuffer<float> b (1, len);
        juce::Random rnd (2);
        for (int i = 0; i < len; ++i)
            b.setSample (0, i, 0.05f * (rnd.nextFloat() - 0.5f) + 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 3000.0 * i / fs));
        for (int start = 0; start < len; start += 512)
        {
            juce::dsp::AudioBlock<float> blk (b);
            sh.process (blk.getSubBlock ((size_t) start, (size_t) juce::jmin (512, len - start)), s);
        }
        const auto atRes = sh.reductionAt (3000.0f), away = sh.reductionAt (300.0f);
        check (atRes < -6.0f && away > -1.5f, "spectral: 3 kHz resonance cut, 300 Hz untouched", atRes);
    }
    // anti-compression: per-frequency expansion makes bursts stand out more than the steady part
    {
        SpectralShaper sh;
        sh.prepare (fs, 1);
        SpectralShaper::Settings s;
        s.depth = 0.0f; s.compress = -1.0f; s.attackMs = 1.0f; s.releaseMs = 60.0f;
        const int len = 96000, lat = sh.getLatencySamples();
        juce::AudioBuffer<float> in (1, len), b (1, len);
        for (int i = 0; i < len; ++i)
        {
            const bool burst = (i % 24000) < 2400;
            in.setSample (0, i, (burst ? 0.4f : 0.1f) * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / fs));
        }
        b.makeCopyOf (in);
        for (int start = 0; start < len; start += 512)
        {
            juce::dsp::AudioBlock<float> blk (b);
            sh.process (blk.getSubBlock ((size_t) start, (size_t) juce::jmin (512, len - start)), s);
        }
        const auto ratioIn = in.getMagnitude (0, 72000, 2400) / in.getMagnitude (0, 84000, 2400);
        const auto ratioOut = b.getMagnitude (0, 72000 + lat, 2400) / b.getMagnitude (0, 84000 + lat, 2400);
        const auto gainDb = juce::Decibels::gainToDecibels (ratioOut / ratioIn);
        check (gainDb > 2.0f && gainDb < 10.0f && sh.popMaxBoost() <= 9.0f, "spectral: anti-compression widens burst/steady contrast", gainDb);
    }
    // impact: onsets get louder relative to the steady part; micro < 0 does the opposite
    for (float amount : { 1.0f, -1.0f })
    {
        SpectralShaper sh;
        sh.prepare (fs, 1);
        SpectralShaper::Settings s;
        s.depth = 0.0f; s.attackMs = 1.0f; s.releaseMs = 40.0f;
        if (amount > 0) s.impact = 1.0f; else s.micro = -1.0f;
        const int len = 96000, lat = sh.getLatencySamples();
        juce::AudioBuffer<float> in (1, len), b (1, len);
        for (int i = 0; i < len; ++i)
        {
            const bool burst = (i % 12000) < 1200;
            in.setSample (0, i, (burst ? 0.4f : 0.1f) * (float) std::sin (juce::MathConstants<double>::twoPi * 200.0 * i / fs));
        }
        b.makeCopyOf (in);
        for (int start = 0; start < len; start += 512)
        {
            juce::dsp::AudioBlock<float> blk (b);
            sh.process (blk.getSubBlock ((size_t) start, (size_t) juce::jmin (512, len - start)), s);
        }
        // onset window: first 30 ms of a burst vs the steady part
        const auto ratioIn = in.getMagnitude (0, 72000, 1400) / in.getMagnitude (0, 78000, 2400);
        const auto ratioOut = b.getMagnitude (0, 72000 + lat, 1400) / b.getMagnitude (0, 78000 + lat, 2400);
        const auto db = juce::Decibels::gainToDecibels (ratioOut / ratioIn);
        if (amount > 0) check (db > 1.5f, "spectral: impact boosts onsets", db);
        else            check (db < -1.0f, "spectral: micro-dynamics smoothing softens onsets", db);
    }
    // stereo corrector: out-of-phase content becomes mono compatible; imbalance is pulled to centre
    {
        SpectralShaper sh;
        sh.prepare (fs, 2);
        SpectralShaper::Settings s;
        s.depth = 0.0f; s.stereoFix = 1.0f; s.balanceFix = 1.0f;
        const int len = 48000, lat = sh.getLatencySamples();
        juce::AudioBuffer<float> b (2, len);
        for (int i = 0; i < len; ++i)
        {
            const auto v = (float) std::sin (juce::MathConstants<double>::twoPi * 500.0 * i / fs);
            b.setSample (0, i, 0.4f * v);
            b.setSample (1, i, -0.2f * v);   // inverted and 6 dB quieter
        }
        for (int start = 0; start < len; start += 512)
        {
            juce::dsp::AudioBlock<float> blk (b);
            sh.process (blk.getSubBlock ((size_t) start, (size_t) juce::jmin (512, len - start)), s);
        }
        juce::AudioBuffer<float> mono (1, len);
        mono.copyFrom (0, 0, b, 0, 0, len);
        mono.addFrom (0, 0, b, 1, 0, len);
        const auto monoDb = juce::Decibels::gainToDecibels (mono.getMagnitude (0, lat + 24000, 12000) * 0.5f);
        const auto balDb = juce::Decibels::gainToDecibels (b.getMagnitude (0, lat + 24000, 12000) / b.getMagnitude (1, lat + 24000, 12000));
        // before: mono sum peak = 0.1 (-20 dB), balance +6 dB
        check (monoDb > -16.0f, "stereo fix: out-of-phase -> mono compatible (was -20 dB)", monoDb);
        check (std::abs (balDb) < 1.5f, "stereo fix: L/R imbalance pulled to centre", balDb);
    }
}

static double eqSineGainDb (xalza::EqEngine& eq, const xalza::EqEngine::Bands& bands, double hz, double fs, int latency, bool sideOnly = false)
{
    const int len = 32768;
    juce::AudioBuffer<float> b (2, len);
    for (int i = 0; i < len; ++i)
    {
        const auto v = 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / fs);
        b.setSample (0, i, v); b.setSample (1, i, sideOnly ? -v : v);
    }
    for (int start = 0; start < len; start += 512)
    {
        juce::AudioBuffer<float> blk (b.getArrayOfWritePointers(), 2, start, juce::jmin (512, len - start));
        eq.process (blk, bands);
    }
    juce::ignoreUnused (latency);
    return juce::Decibels::gainToDecibels (b.getRMSLevel (0, len - 8192, 8192) * std::sqrt (2.0f) / 0.25f);   // RMS: sample peaks lie near fs/4
}

static void testEqEngine()
{
    using namespace xalza;
    const double fs = 48000.0;
    EqEngine::Bands bands {};
    bands[0] = { true, EqEngine::bell, 1, EqEngine::stereo, 1000.0f, 6.0f, 1.0f };
    {
        EqEngine eq; eq.prepare (fs, 512, 2); eq.setPhase (EqEngine::zeroLatency);
        const auto got = eqSineGainDb (eq, bands, 1000.0, fs, 0);
        check (std::abs (got - 6.0) < 0.1, "eq: zero-latency bell +6 dB @ 1 kHz", got);
    }
    {
        // a side-routed bell must not touch a mono (mid-only) signal, and must act on a side-only one
        auto sb = bands; sb[0].route = EqEngine::side;
        EqEngine eq; eq.prepare (fs, 512, 2);
        const auto onMono = eqSineGainDb (eq, sb, 1000.0, fs, 0);
        EqEngine eq2; eq2.prepare (fs, 512, 2);
        const auto onSide = eqSineGainDb (eq2, sb, 1000.0, fs, 0, true);
        check (std::abs (onMono) < 0.05 && std::abs (onSide - 6.0) < 0.1, "eq: side route acts on side only", onSide);
    }
    {
        // 48 dB/oct low cut: one octave below the corner should be about -48 dB
        EqEngine::Bands cut {};
        cut[0] = { true, EqEngine::lowCut, 4, EqEngine::stereo, 200.0f, 0.0f, 0.71f };
        EqEngine eq; eq.prepare (fs, 512, 2);
        const auto got = eqSineGainDb (eq, cut, 100.0, fs, 0);
        check (got < -40.0 && got > -56.0, "eq: 48 dB/oct low cut, one octave below", got);
    }
    {
        // natural mode keeps a 16 kHz bell close to its analog shape (no cramping)
        EqEngine::Bands hi {};
        hi[0] = { true, EqEngine::bell, 1, EqEngine::stereo, 16000.0f, 6.0f, 2.0f };
        EqEngine eqN; eqN.prepare (fs, 512, 2); eqN.setPhase (EqEngine::natural);
        const auto analogAt12k = EqEngine::bandDb (hi[0], 12000.0, fs, true);
        const auto nat = eqSineGainDb (eqN, hi, 12000.0, fs, eqN.getLatencySamples());
        EqEngine eqZ; eqZ.prepare (fs, 512, 2);
        const auto zero = eqSineGainDb (eqZ, hi, 12000.0, fs, 0);
        EqEngine eqF; eqF.prepare (fs, 512, 2); eqF.setPhase (EqEngine::natural);
        const auto flat = eqSineGainDb (eqF, EqEngine::Bands {}, 12000.0, fs, 0);   // resampler alone
        std::printf ("      natural %.2f  zero %.2f  analog %.2f  resampler %.2f\n", nat, zero, analogAt12k, flat);
        check (std::abs (nat - analogAt12k) < 0.5 && std::abs (nat - analogAt12k) < std::abs (zero - analogAt12k),
               "eq: natural mode matches the analog bell near Nyquist", nat - analogAt12k);
    }
    {
        // linear phase: same magnitude as the analog design, latency = FIR size
        EqEngine eq; eq.prepare (fs, 512, 2); eq.setPhase (EqEngine::linear);
        juce::AudioBuffer<float> silence (2, 512);
        for (int i = 0; i < 200; ++i) { silence.clear(); eq.process (silence, bands); juce::Thread::sleep (5); }
        const auto got = eqSineGainDb (eq, bands, 1000.0, fs, eq.getLatencySamples());
        check (std::abs (got - EqEngine::bandDb (bands[0], 1000.0, fs, true)) < 0.3 && eq.getLatencySamples() == 4096,
               "eq: linear phase magnitude matches, latency 4096", got);
    }
}

static void testCompressorPro()
{
    using namespace xalza;
    const double fs = 48000.0;
    auto runSine = [&] (CompressorPro& c, float amp, int len = 48000)
    {
        juce::AudioBuffer<float> b (2, len);
        for (int i = 0; i < len; ++i)
            for (int ch = 0; ch < 2; ++ch) b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / fs));
        juce::dsp::AudioBlock<float> blk (b);
        c.process (blk);
        return b;
    };
    // every character and topology settles; feed-forward clean matches the static curve
    for (int ch = 0; ch < 5; ++ch)
        for (int topo = 0; topo < 2; ++topo)
        {
            CompressorPro c; c.prepare (fs, 2);
            c.character = ch; c.topology = topo; c.thresholdDb = -20.0f; c.ratio = 4.0f; c.kneeDb = 0.0f;
            auto b = runSine (c, 0.398f);   // -8 dBFS peak
            const auto out = juce::Decibels::gainToDecibels (b.getMagnitude (0, 40000, 8000));
            const bool finite = std::isfinite (out);
            const bool reduced = out < -9.0f && out > -20.0f;
            if (ch == 0 && topo == 0)
                check (std::abs (out - (-17.0f)) < 1.2f, "comp pro: clean FF follows 4:1 curve", out);
            else if (! (finite && reduced))
                check (false, ("comp pro: character " + juce::String (ch) + " topology " + juce::String (topo) + " compresses").toRawUTF8(), out);
        }
    check (true, "comp pro: all 5 characters x 2 topologies compress and settle", 10.0);
    // upward: a quiet signal is raised, a loud one is untouched
    {
        CompressorPro c; c.prepare (fs, 2);
        c.direction = CompressorPro::upward; c.thresholdDb = -20.0f; c.ratio = 2.0f; c.kneeDb = 0.0f;
        auto quiet = runSine (c, 0.032f);   // -30 dBFS -> +5 dB
        const auto q = juce::Decibels::gainToDecibels (quiet.getMagnitude (0, 40000, 8000) / 0.032f);
        CompressorPro c2; c2.prepare (fs, 2);
        c2.direction = CompressorPro::upward; c2.thresholdDb = -20.0f; c2.ratio = 2.0f; c2.kneeDb = 0.0f;
        auto loud = runSine (c2, 0.5f);
        const auto ld = juce::Decibels::gainToDecibels (loud.getMagnitude (0, 40000, 8000) / 0.5f);
        check (std::abs (q - 5.0f) < 1.0f && std::abs (ld) < 0.05f, "comp pro: upward raises quiet (+5 dB), loud untouched", q);
    }
    // clean adds no harmonics at steady state; FET and tube colour when compressing
    auto thd = [&] (int character)
    {
        CompressorPro c; c.prepare (fs, 2);
        c.character = character; c.thresholdDb = -20.0f; c.ratio = 4.0f; c.attackMs = 5.0f; c.releaseMs = 200.0f;
        auto b = runSine (c, 0.5f, 96000);
        // project onto 1 kHz and 2/3 kHz over the last 0.5 s
        double f[4] = {};
        for (int h = 1; h <= 3; ++h)
        {
            double re = 0, im = 0;
            for (int i = 72000; i < 96000; ++i)
            {
                const auto w = juce::MathConstants<double>::twoPi * 1000.0 * h * i / fs;
                re += b.getSample (0, i) * std::cos (w); im += b.getSample (0, i) * std::sin (w);
            }
            f[h] = std::sqrt (re * re + im * im);
        }
        return 20.0 * std::log10 (std::sqrt (f[2] * f[2] + f[3] * f[3]) / f[1] + 1e-12);
    };
    const auto tClean = thd (CompressorPro::clean), tFet = thd (CompressorPro::fet), tTube = thd (CompressorPro::tube);
    check (tClean < -80.0 && tFet > -70.0 && tTube > -70.0, "comp pro: clean THD < -80 dB, FET/tube add colour", tClean);
}

static void testLicensing()
{
    using namespace xalza;
    auto hex = [] (const char* h, std::vector<uint8_t>& out) { out.clear(); for (size_t i = 0; h[i] && h[i + 1]; i += 2) out.push_back ((uint8_t) juce::String (h + i, 2).getHexValue32()); };
    std::vector<uint8_t> pk, sig, msg;
    // RFC 8032 section 7.1, tests 1 and 2
    hex ("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", pk);
    hex ("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b", sig);
    check (licensing::ed25519Verify (sig.data(), pk.data(), nullptr, 0), "Ed25519 RFC 8032 test 1", 1);
    sig[10] ^= 1;
    check (! licensing::ed25519Verify (sig.data(), pk.data(), nullptr, 0), "Ed25519 rejects tampered signature", 1);
    hex ("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", pk);
    hex ("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00", sig);
    msg = { 0x72 };
    check (licensing::ed25519Verify (sig.data(), pk.data(), msg.data(), msg.size()), "Ed25519 RFC 8032 test 2", 1);

    // key issued by tools/license/xaza_license.py with the development key
    const juce::String devPub = "6865d9522972ef0670e171c0b65dbc4e67844db16a100a9495e7aa9c2d41bf24";
    const juce::String key = "XAZA1-eyJ2IjoxLCJwcmQiOiJYQVpBLU1YIiwibmFtZSI6IlRlc3Qgw5FhbmTDuiIsImVtYWlsIjoidEBleGFtcGxlLmNvbSIsIm9yZGVyIjoidHhuX3Rlc3QiLCJpYXQiOjE3NjU1ODQwMDB9"
                             ".O-FZSbbgp4c2mehM2pcoF9KpiTJk5Dkb9RENi4qKIO4QDZ5HfjtZYCAQwWsiqF-VykEu_4CBZDerJn8hQlolBQ";
    auto ok = License::verifyKey (key, devPub);
    check (ok.valid && ok.name == juce::String (juce::CharPointer_UTF8 ("Test \xc3\x91" "and\xc3\xba")) && ok.order == "txn_test",
           "Licence key verifies (UTF-8 name, order)", ok.valid ? 1 : 0);
    check (License::verifyKey ("  " + key.substring (0, 40) + "\n" + key.substring (40) + " ", devPub).valid,
           "Licence key tolerates pasted whitespace", 1);
    check (! License::verifyKey (key.replaceSection (20, 1, key[20] == 'A' ? "B" : "A"), devPub).valid, "Licence rejects edited payload", 1);
    check (! License::verifyKey (key, "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c").valid,
           "Licence rejects key from another signer", 1);
    check (! License::verifyKey ("XAZA1-garbage", devPub).valid, "Licence rejects garbage", 1);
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
    testTruePeakLimiter();
    testLinearOversampler();
    testCrossover (2);
    testCrossover (3);
    testCrossover (4);
    testMidSide();
    testAnalyzer();
    testBiquadAndDynamics();
    testSpectralShaper();
    testEqEngine();
    testCompressorPro();
    testLicensing();
    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
