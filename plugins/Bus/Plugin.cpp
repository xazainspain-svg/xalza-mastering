#include <JuceHeader.h>
#include "../common/MixCompBase.h"
using namespace xalza;

/** XAZA BC1: bus compressor (VCA). Stepped ratio / attack / release with a dual auto release,
    key high pass and external key. Glues drum and mix buses. Colour Console by default. */
class BusPlugin : public MixCompBase
{
public:
    BusPlugin() : MixCompBase (layout()) {}

    static juce::StringArray attackNames()  { return { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }; }
    static juce::StringArray releaseNames() { return { "0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto" }; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("threshold", "Threshold", -40.0f, 0.0f, -12.0f, "dB", 1));
        l.add (choiceParam ("ratio", "Ratio", { "1.5:1", "2:1", "4:1", "10:1" }, 1));
        l.add (choiceParam ("attack", "Attack", attackNames(), 4));
        l.add (choiceParam ("release", "Release", releaseNames(), 4));
        l.add (choiceParam ("scHpf", "Key HPF", { "Off", "60 Hz", "90 Hz", "150 Hz" }, 0));
        l.add (floatParam ("makeup", "Makeup", 0.0f, 20.0f, 0.0f, "dB", 1));
        addCommon (l, 2, 30.0f);
        return l;
    }

    float configure() override
    {
        auto& c = chain.comp;
        c.style = MixCompressor::bus;
        const float ratios[] = { 1.5f, 2.0f, 4.0f, 10.0f };
        const float atk[] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
        const float rel[] = { 100.0f, 300.0f, 600.0f, 1200.0f, 400.0f };
        const float hpf[] = { 0.0f, 60.0f, 90.0f, 150.0f };
        c.thresholdDb = param ("threshold");
        c.ratio = ratios[juce::jlimit (0, 3, choice ("ratio"))];
        c.kneeDb = c.ratio < 3.0f ? 6.0f : 3.0f;
        c.attackMs = atk[juce::jlimit (0, 5, choice ("attack"))];
        const int r = juce::jlimit (0, 4, choice ("release"));
        c.releaseMs = rel[r];
        c.autoRelease = r == 4;
        c.keyHpfHz = hpf[juce::jlimit (0, 3, choice ("scHpf"))];
        return 0.0f;
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Mix Glue", { { "threshold", -14.0f }, { "ratio", 1.0f }, { "attack", 4.0f }, { "release", 4.0f }, { "scHpf", 1.0f } } },
            { "Drum Bus Punch", { { "threshold", -18.0f }, { "ratio", 2.0f }, { "attack", 3.0f }, { "release", 1.0f }, { "makeup", 3.0f } } },
            { "Gentle 1.5", { { "threshold", -10.0f }, { "ratio", 0.0f }, { "attack", 5.0f }, { "release", 4.0f } } },
            { "Parallel Crush", { { "threshold", -30.0f }, { "ratio", 3.0f }, { "attack", 0.0f }, { "release", 0.0f }, { "mix", 30.0f } } },
            { "Keyed Pump", { { "key", 1.0f }, { "threshold", -24.0f }, { "ratio", 2.0f }, { "attack", 1.0f }, { "release", 1.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Bus", "Bus compressor",
                 { { "Compressor", { "threshold", "ratio", "attack", "release", "makeup" } },
                   { "Key", { "key", "scHpf" } },
                   { "Color / output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BusPlugin(); }
