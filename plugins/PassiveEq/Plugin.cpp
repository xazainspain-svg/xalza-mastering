#include <JuceHeader.h>
#include "../common/MixEqBase.h"
using namespace xalza;

/** XAZA PQ1: passive tube program equaliser. Low boost and low attenuation at the same stepped
    frequency (the attenuation shelf is wider, so boosting and cutting together gives a bump with
    a dip above it), a high peak with bandwidth and a high attenuation shelf. Broad, musical curves;
    colour Tube by default. */
class PassiveEqPlugin : public MixEqBase<4>
{
public:
    PassiveEqPlugin() : MixEqBase<4> (layout()) {}

    static juce::StringArray lowNames()     { return { "20 Hz", "30 Hz", "60 Hz", "100 Hz" }; }
    static juce::StringArray highNames()    { return { "3 kHz", "4 kHz", "5 kHz", "8 kHz", "10 kHz", "12 kHz", "16 kHz" }; }
    static juce::StringArray attenNames()   { return { "5 kHz", "10 kHz", "20 kHz" }; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (choiceParam ("lowF", "Low freq", lowNames(), 2));
        l.add (floatParam ("lowBoost", "Low boost", 0.0f, 10.0f, 0.0f, "", 1));
        l.add (floatParam ("lowAtten", "Low atten", 0.0f, 10.0f, 0.0f, "", 1));
        l.add (choiceParam ("highF", "High freq", highNames(), 4));
        l.add (floatParam ("highBoost", "High boost", 0.0f, 10.0f, 0.0f, "", 1));
        l.add (floatParam ("bandwidth", "Bandwidth", 0.0f, 10.0f, 5.0f, "", 1));
        l.add (choiceParam ("attenF", "Atten freq", attenNames(), 1));
        l.add (floatParam ("highAtten", "High atten", 0.0f, 10.0f, 0.0f, "", 1));
        addCommon (l, 1, 40.0f);
        return l;
    }

    void configure (std::array<EqEngine::Band, 4>& b) override
    {
        const float lowHz[] = { 20.0f, 30.0f, 60.0f, 100.0f };
        const float highHz[] = { 3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f };
        const float attHz[] = { 5000.0f, 10000.0f, 20000.0f };
        const auto lf = lowHz[juce::jlimit (0, 3, choice ("lowF"))];
        // boost: gentle shelf, up to +13.5 dB; atten: wider, flatter shelf a bit higher, up to -11 dB
        set (b[0], param ("lowBoost") > 0.0f, EqEngine::lowShelf, lf, 1.35f * param ("lowBoost"), 0.55f);
        set (b[1], param ("lowAtten") > 0.0f, EqEngine::lowShelf, lf * 1.6f, -1.1f * param ("lowAtten"), 0.3f);
        // high peak: bandwidth 0 = sharp (Q 2.5) .. 10 = broad (Q 0.35), up to +16 dB
        const auto bw = param ("bandwidth") / 10.0f;
        set (b[2], param ("highBoost") > 0.0f, EqEngine::bell, highHz[juce::jlimit (0, 6, choice ("highF"))],
             1.6f * param ("highBoost"), 2.5f * std::pow (0.14f, bw));
        set (b[3], param ("highAtten") > 0.0f, EqEngine::highShelf, juce::jmin (attHz[juce::jlimit (0, 2, choice ("attenF"))], 0.45f * (float) (getSampleRate() > 0 ? getSampleRate() : 48000.0)),
             -1.6f * param ("highAtten"), 0.6f);
    }

    int numNodes() const override { return 0; }   // stepped frequencies: no free nodes to drag
    std::pair<const char*, const char*> nodeParams (int) const override { return { nullptr, nullptr }; }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Kick Low-End Trick", { { "lowF", 2.0f }, { "lowBoost", 5.0f }, { "lowAtten", 3.0f } } },
            { "Bass Body", { { "lowF", 3.0f }, { "lowBoost", 3.0f }, { "highF", 1.0f }, { "highBoost", 2.0f }, { "bandwidth", 6.0f } } },
            { "Vocal Air", { { "highF", 4.0f }, { "highBoost", 3.5f }, { "bandwidth", 8.0f }, { "attenF", 2.0f }, { "highAtten", 1.0f } } },
            { "Mix Sheen", { { "lowF", 1.0f }, { "lowBoost", 1.5f }, { "highF", 6.0f }, { "highBoost", 2.0f }, { "bandwidth", 9.0f } } },
            { "Dark Warmth", { { "lowF", 3.0f }, { "lowBoost", 2.0f }, { "attenF", 0.0f }, { "highAtten", 3.0f }, { "color", 60.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Passive EQ", "Passive tube equaliser",
                 { { "Low", { "lowF", "lowBoost", "lowAtten" } },
                   { "High", { "highF", "highBoost", "bandwidth", "attenF", "highAtten" } },
                   { "Color / output", { "colorModel", "color", "output", "autoGain" } } },
                 false, VisualEngine::equalizer, "Mixing Engine MX-2026" };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PassiveEqPlugin(); }
