#include <JuceHeader.h>
using namespace xalza;

/** XAZA DE-ESS: sibilance control. High-pass detector (linked), wide or split-band reduction,
    listen mode to audition the detector band. Split mode is exact: low = x - HP(x), so it sums back to x. */
class DeEssPlugin : public PluginBase
{
public:
    DeEssPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("freq", "Frequency", 2000.0f, 14000.0f, 6500.0f, "Hz", 0, 6000.0f));
        l.add (floatParam ("threshold", "Threshold", -60.0f, 0.0f, -30.0f, "dB", 1));
        l.add (floatParam ("range", "Range", 0.0f, 24.0f, 8.0f, "dB", 1));
        l.add (choiceParam ("mode", "Mode", { "Split", "Wide" }, 0));
        l.add (boolParam ("listen", "Listen", false));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int, int) override
    {
        fs = sr;
        detector.reset(); split.reset(); env = 0.0f;
        atk = std::exp (-1.0f / (0.0005f * (float) sr));
        rel = std::exp (-1.0f / (0.06f * (float) sr));
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (buffer.getNumChannels(), Biquad::maxChannels);
        const auto hp = BiquadCoeffs::make (BiquadCoeffs::highPass, fs, param ("freq"), 0.707, 0.0);
        detector.setCoeffs (hp); split.setCoeffs (hp);
        const float thr = param ("threshold"), range = param ("range"), out = juce::Decibels::decibelsToGain (param ("output"));
        const bool wide = choice ("mode") == 1, listen = flag ("listen");
        float deepest = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float lvl = 0.0f;
            for (int c = 0; c < ch; ++c) lvl = juce::jmax (lvl, std::abs (detector.process (c, buffer.getSample (c, i))));
            env = lvl > env ? atk * env + (1.0f - atk) * lvl : rel * env + (1.0f - rel) * lvl;
            const float over = juce::Decibels::gainToDecibels (env, -120.0f) - thr;
            const float redDb = -juce::jlimit (0.0f, range, over * 0.75f);
            deepest = juce::jmin (deepest, redDb);
            const float g = juce::Decibels::decibelsToGain (redDb);
            for (int c = 0; c < ch; ++c)
            {
                const float x = buffer.getSample (c, i), high = split.process (c, x);
                float y;
                if (listen)     y = high * g;
                else if (wide)  y = x * g;
                else            y = (x - high) + high * g;
                buffer.setSample (c, i, y * out);
            }
        }
        reportGainReduction (deepest);
    }

    EditorSpec editorSpec() const override
    {
        return { "De-Ess", "Sibilance processor",
                 { { "Detector", { "freq", "threshold", "range" } },
                   { "Mode", { "mode", "listen", "output" } } },
                 true, VisualEngine::spectrum };
    }

private:
    double fs = 48000.0;
    Biquad detector, split;
    float env = 0.0f, atk = 0.0f, rel = 0.0f;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeEssPlugin(); }
