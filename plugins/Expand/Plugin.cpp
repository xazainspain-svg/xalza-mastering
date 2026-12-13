#include <JuceHeader.h>
using namespace xalza;

/** XAZA EXPAND (anti-compression): per-frequency upward expansion. Bins that rise above their
    own slow average are pushed further up (up to +9 dB), restoring the dynamics of squashed material. */
class ExpandPlugin : public SpectralPluginBase
{
public:
    ExpandPlugin() : SpectralPluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("restore", "Restore", 0.0f, 100.0f, 50.0f, "%", 0));
        addTimes (l, 2.0f, 120.0f);
        addFocus (l);
        l.add (floatParam ("tilt", "Tilt", -100.0f, 100.0f, 0.0f, "%", 0));
        addMode (l);
        addOutput (l);
        return l;
    }

    void configure (SpectralShaper::Settings& s) override
    {
        s.compress = -param ("restore") * 0.01f;
        s.tilt = param ("tilt") * 0.01f;
        readTimes (s);
        readFocus (s);
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Restore Dynamics", { { "restore", 50.0f } } },
            { "Gentle Uncompress", { { "restore", 25.0f } } },
            { "Open Highs", { { "restore", 45.0f }, { "tilt", 40.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Expand", "Anti-compression / spectral expander",
                 { { "Expansion", { "restore", "attack", "release" } },
                   { "Focus", { "lowHz", "highHz", "tilt", "mode" } },
                   { "Output", { "delta", "mix", "output", "latency" } } },
                 false, VisualEngine::equalizer };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExpandPlugin(); }
