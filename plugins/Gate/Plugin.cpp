#include <JuceHeader.h>
using namespace xalza;

/** XAZA GT1: mixing gate / expander with an external sidechain key, key filters, key listen,
    hysteresis, hold and optional lookahead (reported latency). Colour stage at the output; its auto gain
    compensates only the colour, never the gating. */
class GatePlugin : public PluginBase
{
public:
    GatePlugin() : PluginBase (layout(), Options { true, true, true }) {}

    static juce::StringArray lookaheadNames() { return { "Off", "0.5 ms", "2 ms", "5 ms" }; }
    static float lookaheadMs (int i) { const float v[] = { 0.0f, 0.5f, 2.0f, 5.0f }; return v[juce::jlimit (0, 3, i)]; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("mode", "Mode", GateEngine::modeNames(), 0));
        l.add (choiceParam ("key", "Key", { "Internal", "External" }, 0));
        l.add (floatParam ("threshold", "Threshold", -80.0f, 0.0f, -40.0f, "dB", 1));
        l.add (floatParam ("hysteresis", "Hysteresis", 0.0f, 12.0f, 4.0f, "dB", 1));
        l.add (floatParam ("ratio", "Ratio", 1.0f, 10.0f, 3.0f, ":1", 1, 3.0f));
        l.add (floatParam ("range", "Range", 0.0f, 80.0f, 40.0f, "dB", 1));
        l.add (floatParam ("attack", "Attack", 0.05f, 50.0f, 0.5f, "ms", 2, 2.0f));
        l.add (floatParam ("hold", "Hold", 0.0f, 500.0f, 30.0f, "ms", 0, 60.0f));
        l.add (floatParam ("release", "Release", 5.0f, 2000.0f, 150.0f, "ms", 0, 150.0f));
        l.add (floatParam ("scHpf", "Key HPF", 20.0f, 2000.0f, 20.0f, "Hz", 0, 200.0f));
        l.add (floatParam ("scLpf", "Key LPF", 500.0f, 20000.0f, 20000.0f, "Hz", 0, 4000.0f));
        l.add (choiceParam ("lookahead", "Lookahead", lookaheadNames(), 0));
        l.add (boolParam ("listen", "Key listen", false));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 2));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, 35.0f, "%", 0));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        channels = ch;
        engine.prepare (sr);
        hp.reset(); lp.reset();
        lastHp = lastLp = -1.0f;
        delay.prepare (ch, (int) std::ceil (0.005 * sr) + 1);
        color.prepare (sr, block, ch);
        lastLookahead = -1;
        updateLookahead();
        gains.assign ((size_t) block, 1.0f);
        key.setSize (2, block);
    }

    void updateLookahead()
    {
        if (choice ("lookahead") == lastLookahead) return;
        lastLookahead = choice ("lookahead");
        const auto d = (int) std::round (lookaheadMs (lastLookahead) * 0.001 * fs);
        delay.setDelay (d);
        setLatencySamples (d + color.getLatencySamples());
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        updateLookahead();
        const int n = buffer.getNumSamples();
        engine.mode = choice ("mode");
        engine.thresholdDb = param ("threshold");
        engine.hysteresisDb = param ("hysteresis");
        engine.ratio = param ("ratio");
        engine.rangeDb = param ("range");
        engine.attackMs = param ("attack");
        engine.holdMs = param ("hold");
        engine.releaseMs = param ("release");
        if (param ("scHpf") != lastHp) { lastHp = param ("scHpf"); hp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, lastHp, 0.7071, 0.0)); }
        if (param ("scLpf") != lastLp) { lastLp = param ("scLpf"); lp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, lastLp, 0.7071, 0.0)); }
        const bool useHp = lastHp > 20.5f, useLp = lastLp < 19900.0f;

        // key: external sidechain when selected and connected, otherwise the input itself
        const auto& src = (choice ("key") == 1 && hasSidechainSignal()) ? sidechain() : buffer;
        const int kch = juce::jmin (2, src.getNumChannels());
        if (gains.size() < (size_t) n) return;   // never: sub-blocks are at most 32 samples
        float deepest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float pk = 0.0f;
            for (int c = 0; c < kch; ++c)
            {
                auto x = src.getSample (c, i);
                if (useHp) x = hp.process (c, x);
                if (useLp) x = lp.process (c, x);
                key.setSample (c, i, x);
                pk = juce::jmax (pk, std::abs (x));
            }
            gains[(size_t) i] = engine.step (pk);
            deepest = juce::jmin (deepest, engine.getGainDb());
        }

        if (flag ("listen"))   // monitor the filtered key (time-aligned with the audio path)
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                buffer.copyFrom (c, 0, key, juce::jmin (c, kch - 1), 0, n);
        delay.process (buffer);
        if (! flag ("listen"))
            for (int c = 0; c < buffer.getNumChannels(); ++c)
            {
                auto* d = buffer.getWritePointer (c);
                for (int i = 0; i < n; ++i) d[i] *= gains[(size_t) i];
            }
        reportGainReduction (juce::jmax (-60.0f, deepest));
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), flag ("autoGain"));
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Kick Tight", { { "threshold", -30.0f }, { "range", 30.0f }, { "attack", 0.1f }, { "hold", 40.0f }, { "release", 90.0f }, { "scLpf", 3000.0f }, { "lookahead", 2.0f } } },
            { "Snare Clean (Hats Out)", { { "threshold", -26.0f }, { "range", 24.0f }, { "attack", 0.2f }, { "hold", 50.0f }, { "release", 140.0f }, { "scHpf", 150.0f }, { "scLpf", 6000.0f }, { "lookahead", 1.0f } } },
            { "Toms Open", { { "threshold", -34.0f }, { "range", 20.0f }, { "attack", 0.5f }, { "hold", 120.0f }, { "release", 400.0f }, { "scLpf", 2500.0f } } },
            { "Vocal Expander", { { "mode", 1.0f }, { "threshold", -45.0f }, { "ratio", 2.0f }, { "range", 12.0f }, { "attack", 2.0f }, { "release", 250.0f }, { "scHpf", 100.0f } } },
            { "Noise Floor Gentle", { { "mode", 1.0f }, { "threshold", -55.0f }, { "ratio", 1.8f }, { "range", 10.0f }, { "attack", 3.0f }, { "release", 300.0f } } },
            { "Keyed Gate (External)", { { "key", 1.0f }, { "threshold", -30.0f }, { "range", 60.0f }, { "attack", 0.1f }, { "hold", 10.0f }, { "release", 60.0f } } },
        };
    }

    // auto gain compensates only the colour stage (ColorStage measures its own in/out), never the
    // gating itself
    bool staticAutoGainDb (float& db) override { db = 0.0f; return true; }

    EditorSpec editorSpec() const override
    {
        return { "Gate", "Mixing gate / expander",
                 { { "Detector", { "mode", "key", "threshold", "hysteresis", "ratio" } },
                   { "Envelope", { "attack", "hold", "release", "range" } },
                   { "Key", { "scHpf", "scLpf", "lookahead", "listen" } },
                   { "Color", { "colorModel", "color", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0;
    int channels = 2, lastLookahead = -1;
    float lastHp = -1.0f, lastLp = -1.0f;
    GateEngine engine;
    Biquad hp, lp;
    SampleDelay delay;
    std::vector<float> gains;
    juce::AudioBuffer<float> key;
    ColorStage color;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GatePlugin(); }
