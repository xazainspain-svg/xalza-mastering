#include <JuceHeader.h>
#include "../common/MixCompBase.h"
using namespace xalza;

/** XAZA OC1: optical compressor. One "peak reduction" control, ~10 ms attack, two-stage
    release with memory (the longer the cell is lit, the slower the tail), Compress / Limit,
    detector HF emphasis. Colour Tube by default. */
class OptoPlugin : public MixCompBase
{
public:
    OptoPlugin() : MixCompBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("reduction", "Peak reduction", 0.0f, 100.0f, 40.0f, "", 0));
        l.add (choiceParam ("mode", "Mode", { "Compress", "Limit" }, 0));
        l.add (floatParam ("emphasis", "Emphasis", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("makeup", "Gain", -12.0f, 24.0f, 0.0f, "dB", 1));
        addCommon (l, 1, 40.0f);
        return l;
    }

    float configure() override
    {
        auto& c = chain.comp;
        c.style = MixCompressor::opto;
        const bool lim = choice ("mode") == 1;
        c.limitMode = lim;
        c.thresholdDb = -0.45f * param ("reduction");   // 0 .. -45 dB
        c.ratio = lim ? 12.0f : 3.0f;
        c.kneeDb = lim ? 4.0f : 10.0f;
        c.attackMs = lim ? 5.0f : 10.0f;
        c.emphasisDb = 0.1f * param ("emphasis");      // 0 .. +10 dB above 2.5 kHz in the key
        c.keyHpfHz = 0.0f;
        return 0.0f;
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Smooth", { { "reduction", 45.0f }, { "makeup", 4.0f } } },
            { "Bass Leveler", { { "reduction", 50.0f }, { "makeup", 5.0f } } },
            { "Acoustic Gentle", { { "reduction", 30.0f }, { "emphasis", 40.0f }, { "makeup", 2.0f } } },
            { "Limit Lead", { { "mode", 1.0f }, { "reduction", 55.0f }, { "makeup", 5.0f } } },
            { "Bus Glow", { { "reduction", 25.0f }, { "mix", 60.0f }, { "color", 60.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Opto", "Optical compressor",
                 { { "Compressor", { "reduction", "mode", "emphasis", "makeup" } },
                   { "Key", { "key" } },
                   { "Color / output", { "colorModel", "color", "mix", "output", "autoGain" } } },
                 true, VisualEngine::process, "Mixing Engine MX-2026" };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OptoPlugin(); }
