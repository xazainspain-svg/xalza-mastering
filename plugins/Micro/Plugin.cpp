#include <JuceHeader.h>
using namespace xalza;

/** XAZA MICRO: micro-dynamics. Scales each bin's fast deviation from its ~80 ms trend:
    positive enhances detail and texture, negative smooths it (up to +-3 dB per bin). */
class MicroPlugin : public SpectralPluginBase
{
public:
    MicroPlugin() : SpectralPluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("micro", "Detail", -100.0f, 100.0f, 30.0f, "%", 0));
        addTimes (l, 1.0f, 40.0f);
        addFocus (l);
        addMode (l);
        addOutput (l);
        return l;
    }

    void configure (SpectralShaper::Settings& s) override
    {
        s.micro = param ("micro") * 0.01f;
        readTimes (s);
        readFocus (s);
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Enhance Detail", { { "micro", 40.0f } } },
            { "Smooth Edges", { { "micro", -35.0f } } },
            { "Grain Polish", { { "micro", 15.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Micro", "Micro-dynamics",
                 { { "Detail", { "micro", "attack", "release" } },
                   { "Focus", { "lowHz", "highHz", "mode" } },
                   { "Output", { "delta", "mix", "output", "latency" } } },
                 false, VisualEngine::spectrogram };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MicroPlugin(); }
