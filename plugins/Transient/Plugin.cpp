#include <JuceHeader.h>
using namespace xalza;

/** XAZA TRANSIENT: transient designer with selectable algorithm.
    Envelope   fast vs slow envelopes in dB (level independent), zero latency
    Lookahead  same detector, audio delayed 5 ms so gain changes land before the attack
    Clip       transients above the sustain envelope are soft-clipped (4x oversampled, no aliasing)
    Split: full band or 3 bands (LR4) with an attack amount per band. Detector HPF, Stereo/Mid/Side. */
class TransientPlugin : public PluginBase
{
public:
    static constexpr int maxBands = 3;
    TransientPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("algorithm", "Algorithm", { "Envelope", "Lookahead", "Clip" }, 0));
        l.add (choiceParam ("split", "Split", { "Full band", "3 bands" }, 0));
        l.add (choiceParam ("route", "Route", { "Stereo", "Mid", "Side" }, 0));
        l.add (floatParam ("attack", "Attack", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("attackLow", "Low attack", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("attackHigh", "High attack", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("x1", "Low split", 60.0f, 600.0f, 200.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("x2", "High split", 1500.0f, 10000.0f, 4000.0f, "Hz", 0, 4000.0f));
        l.add (floatParam ("sustain", "Sustain", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("speed", "Speed", 5.0f, 80.0f, 20.0f, "ms", 0, 20.0f));
        l.add (floatParam ("scHpf", "Det HPF", 10.0f, 1000.0f, 10.0f, "Hz", 0, 100.0f));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        channels = ch;
        xover.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch }, 3);
        for (auto& e : env) e = {};
        os.prepare (ch, sr <= 50000.0 ? 8 : (sr <= 100000.0 ? 4 : 2), 64, block);
        lookahead = (int) std::round (0.005 * sr);
        detCoeff = coeff (sr, 4.0f);
        relShared = coeff (sr, 80.0f);
        smoothCoeff = coeff (sr, 3.0f);
        const int maxLat = juce::jmax (lookahead, (int) os.getLatencyInSamples()) + 1;
        for (auto* d : { &audioDelay, &dryDelay })
        {
            d->prepare ({ sr, (juce::uint32) block, (juce::uint32) ch });
            d->setMaximumDelayInSamples (maxLat);
            d->reset();
        }
        dry.setSize (ch, block);
        det.reset();
        mixGain.reset (sr, 0.05); outGain.reset (sr, 0.05);
        mixGain.setCurrentAndTargetValue (param ("mix") * 0.01f);
        outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
        algorithm = -1;
        updateLatency();
    }

    static float coeff (double fs, float ms) { return std::exp (-1.0f / (0.001f * ms * (float) fs)); }
    static float follow (float e, float x, float a, float r) { return x > e ? a * e + (1.0f - a) * x : r * e + (1.0f - r) * x; }
    static float db (float v) { return juce::Decibels::gainToDecibels (v, -100.0f); }

    struct Env { float det = 0, fastAtk = 0, slowAtk = 0, fastRel = 0, slowRel = 0, gain = 0; };

    /** Gain in dB for one detector sample.
        Detector: mean-square over ~4 ms (no per-cycle ripple from the waveform itself).
        Attack: fast (0.5 ms) vs slow (speed) attack envelopes with the same release, so their
        difference is non-zero only at onsets. Sustain: same attack, fast (speed) vs slow (8x speed)
        release, non-zero only in decays. A 2 dB deadband ignores steady-state ripple and the gain
        is smoothed (3 ms), so steady tones pass untouched and gain changes stay distortion-free. */
    float shapeGain (Env& e, float x, float atkAmt, float susAmt, float aFast, float aSlow, float rFast, float rSlow) const
    {
        e.det = detCoeff * e.det + (1.0f - detCoeff) * x * x;
        const float lvl = std::sqrt (e.det);
        e.fastAtk = follow (e.fastAtk, lvl, aFast, relShared);
        e.slowAtk = follow (e.slowAtk, lvl, aSlow, relShared);
        e.fastRel = follow (e.fastRel, lvl, aFast, rFast);
        e.slowRel = follow (e.slowRel, lvl, aFast, rSlow);
        const float transient = juce::jmax (0.0f, db (e.fastAtk) - db (e.slowAtk) - 2.0f);
        const float tail = juce::jmax (0.0f, db (e.slowRel) - db (e.fastRel) - 2.0f);
        const float target = juce::jlimit (-18.0f, 18.0f, atkAmt * transient + susAmt * tail);
        e.gain = smoothCoeff * e.gain + (1.0f - smoothCoeff) * target;
        return e.gain;
    }

    void updateLatency()
    {
        const int a = choice ("algorithm");
        if (a == algorithm) return;
        algorithm = a;
        latency = a == 1 ? lookahead : a == 2 ? (int) os.getLatencyInSamples() : 0;
        for (auto* d : { &audioDelay, &dryDelay }) d->setDelay ((float) latency);
        setLatencySamples (latency);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        updateLatency();
        const int n = buffer.getNumSamples(), ch = buffer.getNumChannels();
        if (dry.getNumSamples() < n) dry.setSize (ch, n, false, false, true);
        for (int c = 0; c < ch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);

        juce::dsp::AudioBlock<float> block (buffer);
        const int route = choice ("route");
        const bool ms = route > 0 && ch > 1;
        if (ms) midside::encode (block);
        auto uses = [&] (int c) { return ! ms || (route == 1 ? c == 0 : c == 1); };

        const float speed = param ("speed");
        const float aFast = coeff (fs, 0.5f), aSlow = coeff (fs, speed), rFast = coeff (fs, speed), rSlow = coeff (fs, speed * 12.0f);
        const float sus = param ("sustain") * 0.01f;
        if (param ("scHpf") > 10.5f) det.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, param ("scHpf"), 0.707, 0.0));
        const bool useHp = param ("scHpf") > 10.5f;
        float deepest = 0.0f;

        if (algorithm == 2)
            processClip (block, uses, aFast, aSlow, rFast, rSlow, useHp);
        else if (choice ("split") == 1)
        {
            // 3 bands: per band detector and attack amount, sustain shared
            xover.setFrequency (0, param ("x1"));
            xover.setFrequency (1, juce::jmax (param ("x2"), param ("x1") * 2.0f));
            xover.process (buffer);
            const float amounts[] = { param ("attackLow") * 0.01f, param ("attack") * 0.01f, param ("attackHigh") * 0.01f };
            for (int b = 0; b < maxBands; ++b)
            {
                auto& band = xover.getBand (b);
                for (int i = 0; i < n; ++i)
                {
                    float x = 0.0f;
                    for (int c = 0; c < ch; ++c) if (uses (c)) x = juce::jmax (x, std::abs (band.getSample (c, i)));
                    const float g = shapeGain (env[(size_t) b], x, amounts[b], sus, aFast, aSlow, rFast, rSlow);
                    deepest = juce::jmin (deepest, g);
                    gainBuf[(size_t) (i % gainBuf.size())] = g;
                    const float lin = juce::Decibels::decibelsToGain (g);
                    for (int c = 0; c < ch; ++c) if (uses (c)) band.setSample (c, i, band.getSample (c, i) * lin);
                }
            }
            xover.sum (buffer, n);
            applyLatency (buffer);
        }
        else
        {
            const float atk = param ("attack") * 0.01f;
            for (int i = 0; i < n; ++i)
            {
                float x = 0.0f;
                for (int c = 0; c < ch; ++c)
                    if (uses (c))
                    {
                        auto v = buffer.getSample (c, i);
                        if (useHp) v = det.process (c, v);
                        x = juce::jmax (x, std::abs (v));
                    }
                const float g = shapeGain (env[0], x, atk, sus, aFast, aSlow, rFast, rSlow);
                deepest = juce::jmin (deepest, g);
                const float lin = juce::Decibels::decibelsToGain (g);
                for (int c = 0; c < ch; ++c)
                {
                    // lookahead: the gain computed now applies to audio delayed by 5 ms
                    audioDelay.pushSample (c, buffer.getSample (c, i));
                    const float d = audioDelay.popSample (c);
                    buffer.setSample (c, i, uses (c) ? d * lin : d);
                }
            }
        }
        if (ms) midside::decode (block);
        reportGainReduction (deepest);

        mixGain.setTargetValue (param ("mix") * 0.01f);
        outGain.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));
        for (int i = 0; i < n; ++i)
        {
            const float m = mixGain.getNextValue(), o = outGain.getNextValue();
            for (int c = 0; c < ch; ++c)
            {
                dryDelay.pushSample (c, dry.getSample (c, i));
                const float d = dryDelay.popSample (c);
                buffer.setSample (c, i, (buffer.getSample (c, i) * m + d * (1.0f - m)) * o);
            }
        }
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Drum Punch", { { "attack", 40.0f }, { "sustain", -10.0f } } },
            { "Tighten Room", { { "sustain", -40.0f }, { "speed", 15.0f } } },
            { "Master Snap", { { "attack", 15.0f }, { "split", 1.0f }, { "attackLow", 10.0f }, { "attackHigh", 20.0f } } },
            { "Soften Attack", { { "attack", -35.0f } } },
            { "Lookahead Precision", { { "algorithm", 1.0f }, { "attack", 30.0f } } },
            { "Clip Transients", { { "algorithm", 2.0f }, { "attack", -20.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Transient", "Transient designer",
                 { { "Algorithm", { "algorithm", "split", "route" } },
                   { "Shape", { "attack", "sustain", "speed", "scHpf" } },
                   { "Bands", { "attackLow", "attackHigh", "x1", "x2" } },
                   { "Output", { "mix", "output" } } },
                 true, VisualEngine::waveform };
    }

private:
    /** Keep the latency constant when a path has none of its own (3-band at algorithm Lookahead). */
    void applyLatency (juce::AudioBuffer<float>& buffer)
    {
        if (latency == 0) return;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            for (int c = 0; c < buffer.getNumChannels(); ++c)
            {
                audioDelay.pushSample (c, buffer.getSample (c, i));
                buffer.setSample (c, i, audioDelay.popSample (c));
            }
    }

    template <typename Uses>
    void processClip (juce::dsp::AudioBlock<float>& block, Uses uses, float, float aSlow, float rFast, float rSlow, bool useHp)
    {
        // threshold follows the sustain envelope; Attack < 0 lowers the margin (more clipping)
        const float atk = param ("attack") * 0.01f;
        const float marginDb = 12.0f * (1.0f - juce::jlimit (0.0f, 1.0f, -atk));
        auto up = os.processSamplesUp (block);
        const int f = (int) os.getOversamplingFactor();
        const float aS = std::pow (aSlow, 1.0f / (float) f), rS = std::pow (rSlow, 1.0f / (float) f);
        juce::ignoreUnused (rFast, useHp);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            float x = 0.0f;
            for (size_t c = 0; c < up.getNumChannels(); ++c) if (uses ((int) c)) x = juce::jmax (x, std::abs (up.getSample ((int) c, (int) i)));
            env[0].slowAtk = follow (env[0].slowAtk, x, aS, rS);
            const float thr = juce::jmax (1.0e-4f, env[0].slowAtk * juce::Decibels::decibelsToGain (marginDb));
            for (size_t c = 0; c < up.getNumChannels(); ++c)
                if (uses ((int) c))
                {
                    const float v = up.getSample ((int) c, (int) i);
                    up.setSample ((int) c, (int) i, thr * std::tanh (v / thr));
                }
        }
        os.processSamplesDown (block);
    }

    double fs = 48000.0;
    int channels = 2, lookahead = 240, latency = 0, algorithm = -1;
    Crossover xover;
    std::array<Env, maxBands> env {};
    float detCoeff = 0.99f, relShared = 0.999f, smoothCoeff = 0.99f;
    std::array<float, 64> gainBuf {};
    LinearOversampler os;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> audioDelay { 4096 }, dryDelay { 4096 };
    juce::AudioBuffer<float> dry;
    Biquad det;
    juce::SmoothedValue<float> mixGain, outGain;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransientPlugin(); }
