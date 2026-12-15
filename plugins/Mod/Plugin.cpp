#include <JuceHeader.h>
using namespace xalza;

/** XAZA MO1: modulation. Chorus (two voices per side, sine LFOs in quadrature), flanger
    (0.3..6 ms sweep with feedback) and phaser (6 first-order all-pass stages swept on a log
    scale, with feedback). Stereo spread sets the right LFO's phase. Free rate or tempo sync.
    The auto gain compensates only the colour stage, never the effect. */
class ModPlugin : public PluginBase
{
public:
    ModPlugin() : PluginBase (layout(), Options { true, true, false }) {}

    enum Mode { chorus, flanger, phaser };
    static juce::StringArray syncNames() { return { "Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8" }; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("mode", "Mode", { "Chorus", "Flanger", "Phaser" }, 0));
        l.add (floatParam ("rate", "Rate", 0.02f, 10.0f, 0.6f, "Hz", 2, 1.0f));
        l.add (choiceParam ("sync", "Sync", syncNames(), 0));
        l.add (floatParam ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("delay", "Delay", 0.3f, 25.0f, 8.0f, "ms", 1, 6.0f));
        l.add (floatParam ("feedback", "Feedback", -95.0f, 95.0f, 0.0f, "%", 0));
        l.add (floatParam ("spread", "Spread", 0.0f, 180.0f, 90.0f, "deg", 0));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), 0));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, 25.0f, "%", 0));
        l.add (floatParam ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        color.prepare (sr, block, ch);
        setLatencySamples (color.getLatencySamples());
        line.prepare (2, (int) std::ceil (0.060 * sr) + 8);
        lfo = 0.0;
        for (auto& s : ap) for (auto& v : s) v = 0.0f;
        fbState[0] = fbState[1] = 0.0f;
        lastMix = -1.0f;
        dryBuf.setSize (2, block);
    }

    double rateHz() const
    {
        const int s = choice ("sync");
        if (s == 0) return param ("rate");
        const double beats[] = { 0.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5 };
        const auto t = transport();
        const auto bpm = t.bpm > 0.0 ? t.bpm : 120.0;
        return bpm / 60.0 / beats[juce::jlimit (1, 6, s)];
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (2, buffer.getNumChannels());
        const int mode = choice ("mode");
        const auto depth = param ("depth") * 0.01f, fb = param ("feedback") * 0.01f;
        const auto spread = param ("spread") / 360.0;
        const auto mixB = param ("mix") * 0.01f, mixA = lastMix < 0.0f ? mixB : lastMix;
        lastMix = mixB;
        const int s = choice ("sync");
        if (s != 0)   // lock the phase to the song position
        {
            const auto t = transport();
            const double beats[] = { 0.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5 };
            if (t.playing) lfo = std::fmod (t.ppq / beats[juce::jlimit (1, 6, s)], 1.0);
        }
        const auto inc = rateHz() / fs;
        const auto baseMs = param ("delay");
        for (int c = 0; c < ch; ++c) dryBuf.copyFrom (c, 0, buffer, c, 0, n);

        for (int i = 0; i < n; ++i)
        {
            const auto t = (float) (i + 1) / (float) n;
            const auto mix = mixA + (mixB - mixA) * t;
            for (int c = 0; c < ch; ++c)
            {
                const auto ph = juce::MathConstants<double>::twoPi * (lfo + (c == 1 ? spread : 0.0));
                const auto x = buffer.getSample (c, i);
                float wet = 0.0f;
                if (mode == chorus)
                {
                    // two voices in quadrature: centre delay +- depth (max 0.6 x centre)
                    const auto dms = baseMs * 0.6f * depth;
                    const auto d1 = (baseMs + dms * (float) std::sin (ph)) * 0.001f * (float) fs;
                    const auto d2 = (baseMs * 1.37f + dms * (float) std::cos (ph)) * 0.001f * (float) fs;
                    wet = 0.5f * (line.read (c, d1) + line.read (c, d2));
                    line.write (c, x + fb * 0.5f * wet);
                }
                else if (mode == flanger)
                {
                    // 0.3 ms .. centre (max 6 ms) swept
                    const auto top = juce::jmin (6.0f, baseMs);
                    const auto ms = 0.3f + (top - 0.3f) * (0.5f + 0.5f * depth * (float) std::sin (ph));
                    wet = line.read (c, ms * 0.001f * (float) fs);
                    line.write (c, x + fb * wet);
                }
                else
                {
                    // phaser: 6 first-order all-pass stages, notch sweep 200 Hz .. 200 * 20^depth
                    const auto sweep = 0.5 + 0.5 * std::sin (ph);
                    const auto hz = 200.0 * std::pow (1.0 + 19.0 * depth, sweep);
                    const auto tn = std::tan (juce::MathConstants<double>::pi * juce::jmin (hz, 0.45 * fs) / fs);
                    const auto a = (float) ((tn - 1.0) / (tn + 1.0));
                    auto y = x + fb * 0.7f * fbState[c];
                    for (int k = 0; k < 6; ++k)
                    {
                        const auto out = a * y + ap[c][k];
                        ap[c][k] = y - a * out;
                        y = out;
                    }
                    fbState[c] = y;
                    wet = y;
                }
                // insert mix law: dry at unity up to 50 %, the wet at unity from 50 %
                const auto dryG = juce::jmin (1.0f, 2.0f - 2.0f * mix), wetG = juce::jmin (1.0f, 2.0f * mix);
                buffer.setSample (c, i, dryG * x + wetG * wet);
            }
            line.advance();
            lfo += inc;
            if (lfo >= 1.0) lfo -= 1.0;
        }
        if (mixA == 0.0f && mixB == 0.0f)   // exact dry at mix 0
            for (int c = 0; c < ch; ++c) buffer.copyFrom (c, 0, dryBuf, c, 0, n);
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), flag ("autoGain"));
        applyGainRamp (buffer, "output");
    }

    bool staticAutoGainDb (float& db) override { db = 0.0f; return true; }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Wide Chorus", { { "mode", 0.0f }, { "rate", 0.5f }, { "depth", 45.0f }, { "delay", 10.0f }, { "spread", 120.0f }, { "mix", 50.0f } } },
            { "Vocal Doubler", { { "mode", 0.0f }, { "rate", 0.25f }, { "depth", 20.0f }, { "delay", 18.0f }, { "spread", 180.0f }, { "mix", 35.0f } } },
            { "Jet Flanger", { { "mode", 1.0f }, { "rate", 0.15f }, { "depth", 90.0f }, { "delay", 4.0f }, { "feedback", 70.0f }, { "mix", 50.0f } } },
            { "Slow Phaser", { { "mode", 2.0f }, { "rate", 0.2f }, { "depth", 70.0f }, { "feedback", 40.0f }, { "mix", 50.0f } } },
            { "Synced Phaser 1/4", { { "mode", 2.0f }, { "sync", 5.0f }, { "depth", 60.0f }, { "feedback", 30.0f }, { "mix", 50.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Mod", "Chorus / flanger / phaser",
                 { { "Modulation", { "mode", "rate", "sync", "depth", "delay", "feedback", "spread" } },
                   { "Color / output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 false, VisualEngine::process, "Mixing Engine MX-2026" };
    }

private:
    double fs = 48000.0, lfo = 0.0;
    FracDelay line;
    float ap[2][6] {}, fbState[2] {};
    float lastMix = -1.0f;
    juce::AudioBuffer<float> dryBuf;
    ColorStage color;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModPlugin(); }
