#include <JuceHeader.h>
#include "../common/MixCompBase.h"
using namespace xalza;

/** XAZA FC1: FET compressor. Fixed threshold driven by the input knob, very fast attack
    (20 us .. 0.8 ms), ratios 4/8/12/20 and an "All" mode that over-compresses (output falls
    when pushed). Peak detector; colour Console by default. */
class FetPlugin : public MixCompBase
{
public:
    FetPlugin() : MixCompBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("input", "Input", -12.0f, 36.0f, 0.0f, "dB", 1));
        l.add (choiceParam ("ratio", "Ratio", { "4:1", "8:1", "12:1", "20:1", "All" }, 0));
        l.add (floatParam ("attack", "Attack", 0.02f, 0.8f, 0.2f, "ms", 2, 0.15f));
        l.add (floatParam ("release", "Release", 50.0f, 1100.0f, 300.0f, "ms", 0, 250.0f));
        l.add (floatParam ("scHpf", "Key HPF", 20.0f, 500.0f, 20.0f, "Hz", 0, 100.0f));
        addCommon (l, 2, 40.0f);
        return l;
    }

    float configure() override
    {
        auto& c = chain.comp;
        c.style = MixCompressor::fet;
        const int r = choice ("ratio");
        const float ratios[] = { 4.0f, 8.0f, 12.0f, 20.0f, 20.0f };
        c.ratio = ratios[juce::jlimit (0, 4, r)];
        c.allButtons = r == 4;
        c.thresholdDb = r == 4 ? -21.0f : -18.0f;   // fixed threshold: the input knob drives into it
        c.kneeDb = r == 4 ? 0.0f : 2.0f;
        c.attackMs = param ("attack") * (r == 4 ? 2.0f : 1.0f);
        c.releaseMs = param ("release") * (r == 4 ? 0.7f : 1.0f);
        c.keyHpfHz = param ("scHpf") > 20.5f ? param ("scHpf") : 0.0f;
        return param ("input");
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Forward", { { "input", 12.0f }, { "ratio", 0.0f }, { "attack", 0.3f }, { "release", 250.0f } } },
            { "Bass Even", { { "input", 10.0f }, { "ratio", 1.0f }, { "attack", 0.5f }, { "release", 400.0f }, { "scHpf", 60.0f } } },
            { "Drum Room Smash", { { "input", 24.0f }, { "ratio", 4.0f }, { "attack", 0.8f }, { "release", 120.0f }, { "mix", 40.0f } } },
            { "Snare Snap", { { "input", 14.0f }, { "ratio", 1.0f }, { "attack", 0.8f }, { "release", 90.0f } } },
            { "Parallel Drums", { { "input", 20.0f }, { "ratio", 3.0f }, { "attack", 0.1f }, { "release", 200.0f }, { "mix", 35.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "FET", "FET compressor",
                 { { "Compressor", { "input", "ratio", "attack", "release" } },
                   { "Key", { "key", "scHpf" } },
                   { "Color / output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FetPlugin(); }
