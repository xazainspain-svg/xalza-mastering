#include <JuceHeader.h>
using namespace xalza;

/** XAZA IMPACT: per-frequency onset boost. Each bin that jumps above its ~80 ms trend is lifted
    (up to +8 dB); Punch tone weights the effect to the low end (-) or the attack/click range (+). */
class ImpactPlugin : public SpectralPluginBase
{
public:
    ImpactPlugin() : SpectralPluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("impact", "Impact", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("impactTone", "Punch tone", -100.0f, 100.0f, 0.0f, "%", 0));
        addTimes (l, 1.0f, 60.0f);
        addFocus (l);
        addMode (l);
        addOutput (l);
        return l;
    }

    void configure (SpectralShaper::Settings& s) override
    {
        s.impact = param ("impact") * 0.01f;
        s.impactTone = param ("impactTone") * 0.01f;
        readTimes (s);
        readFocus (s);
    }

    EditorSpec editorSpec() const override
    {
        return { "Impact", "Spectral punch",
                 { { "Impact", { "impact", "impactTone", "attack", "release" } },
                   { "Focus", { "lowHz", "highHz", "mode" } },
                   { "Output", { "delta", "mix", "output" } } },
                 false, VisualEngine::waveform };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ImpactPlugin(); }
