#include <JuceHeader.h>
#include "../common/MixCompBase.h"
using namespace xalza;

/** XAZA VC1: vari-mu tube compressor. Ratio that grows with the level (1:1 at the threshold to
    the nominal ratio 18 dB above), RMS detector, slow stepped time constants with a dual auto
    recovery, input drive into the tube colour. Colour Tube by default. */
class VariMuPlugin : public MixCompBase
{
public:
    VariMuPlugin() : MixCompBase (layout()) {}

    static juce::StringArray attackNames()   { return { "1 ms", "3 ms", "8 ms", "15 ms", "30 ms", "60 ms" }; }
    static juce::StringArray recoveryNames() { return { "0.2 s", "0.4 s", "0.8 s", "1.6 s", "3 s", "Auto" }; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("input", "Input", -12.0f, 24.0f, 0.0f, "dB", 1));
        l.add (floatParam ("threshold", "Threshold", -40.0f, 0.0f, -18.0f, "dB", 1));
        l.add (floatParam ("ratio", "Max ratio", 1.5f, 8.0f, 4.0f, ":1", 1, 3.0f));
        l.add (choiceParam ("attack", "Attack", attackNames(), 3));
        l.add (choiceParam ("release", "Recovery", recoveryNames(), 5));
        l.add (floatParam ("scHpf", "Key HPF", 20.0f, 300.0f, 20.0f, "Hz", 0, 80.0f));
        addCommon (l, 1, 50.0f);
        return l;
    }

    float configure() override
    {
        auto& c = chain.comp;
        c.style = MixCompressor::varimu;
        const float atk[] = { 1.0f, 3.0f, 8.0f, 15.0f, 30.0f, 60.0f };
        const float rel[] = { 200.0f, 400.0f, 800.0f, 1600.0f, 3000.0f, 600.0f };
        c.thresholdDb = param ("threshold");
        c.ratio = param ("ratio");
        c.attackMs = atk[juce::jlimit (0, 5, choice ("attack"))];
        const int r = juce::jlimit (0, 5, choice ("release"));
        c.releaseMs = rel[r];
        c.autoRelease = r == 5;
        c.keyHpfHz = param ("scHpf") > 20.5f ? param ("scHpf") : 0.0f;
        return param ("input");
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Mix Warmth", { { "threshold", -16.0f }, { "ratio", 2.5f }, { "attack", 4.0f }, { "release", 5.0f } } },
            { "Vocal Velvet", { { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 2.0f }, { "release", 2.0f }, { "color", 60.0f } } },
            { "Bass Round", { { "threshold", -22.0f }, { "ratio", 5.0f }, { "attack", 3.0f }, { "release", 3.0f }, { "scHpf", 40.0f } } },
            { "Drive the Tubes", { { "input", 10.0f }, { "threshold", -12.0f }, { "ratio", 3.0f }, { "color", 80.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "VariMu", "Vari-mu tube compressor",
                 { { "Compressor", { "input", "threshold", "ratio", "attack", "release" } },
                   { "Key", { "key", "scHpf" } },
                   { "Color / output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VariMuPlugin(); }
