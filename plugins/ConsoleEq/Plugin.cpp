#include <JuceHeader.h>
#include "../common/MixEqBase.h"
using namespace xalza;

/** XAZA CQ1: console equaliser. High / low pass, low and high bands (shelf or bell), two
    parametric mids; "Proportional Q" narrows a band the more it boosts or cuts, like a console
    channel EQ. Colour Console by default. */
class ConsoleEqPlugin : public MixEqBase<6>
{
public:
    ConsoleEqPlugin() : MixEqBase<6> (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (boolParam ("hpfOn", "HPF", false));
        l.add (floatParam ("hpf", "HPF Hz", 16.0f, 400.0f, 60.0f, "Hz", 0, 80.0f));
        l.add (boolParam ("lpfOn", "LPF", false));
        l.add (floatParam ("lpf", "LPF Hz", 3000.0f, 22000.0f, 16000.0f, "Hz", 0, 10000.0f));
        l.add (floatParam ("lfG", "LF", -15.0f, 15.0f, 0.0f, "dB", 1));
        l.add (floatParam ("lfF", "LF Hz", 30.0f, 450.0f, 100.0f, "Hz", 0, 120.0f));
        l.add (boolParam ("lfBell", "LF bell", false));
        l.add (floatParam ("lmG", "LMF", -15.0f, 15.0f, 0.0f, "dB", 1));
        l.add (floatParam ("lmF", "LMF Hz", 200.0f, 2500.0f, 600.0f, "Hz", 0, 700.0f));
        l.add (floatParam ("lmQ", "LMF Q", 0.4f, 4.0f, 1.0f, "", 2, 1.2f));
        l.add (floatParam ("hmG", "HMF", -15.0f, 15.0f, 0.0f, "dB", 1));
        l.add (floatParam ("hmF", "HMF Hz", 600.0f, 7000.0f, 2500.0f, "Hz", 0, 2000.0f));
        l.add (floatParam ("hmQ", "HMF Q", 0.4f, 4.0f, 1.0f, "", 2, 1.2f));
        l.add (floatParam ("hfG", "HF", -15.0f, 15.0f, 0.0f, "dB", 1));
        l.add (floatParam ("hfF", "HF Hz", 1500.0f, 16000.0f, 8000.0f, "Hz", 0, 6000.0f));
        l.add (boolParam ("hfBell", "HF bell", false));
        l.add (choiceParam ("qMode", "Q mode", { "Constant", "Proportional" }, 1));
        addCommon (l, 2, 30.0f);
        return l;
    }

    float q (float base, float gainDb) const
    {
        if (choice ("qMode") == 0) return base;
        return base * (0.55f + 0.065f * std::abs (gainDb));   // 0.55x flat .. ~1.5x at 15 dB
    }

    void configure (std::array<EqEngine::Band, 6>& b) override
    {
        set (b[0], flag ("hpfOn"), EqEngine::lowCut, param ("hpf"), 0.0f, 0.7071f, 2);   // 24 dB/oct
        set (b[1], flag ("lpfOn"), EqEngine::highCut, param ("lpf"), 0.0f, 0.7071f, 1);  // 12 dB/oct
        const bool lb = flag ("lfBell"), hb = flag ("hfBell");
        set (b[2], param ("lfG") != 0.0f, lb ? EqEngine::bell : EqEngine::lowShelf, param ("lfF"), param ("lfG"), lb ? q (0.9f, param ("lfG")) : 0.71f);
        set (b[3], param ("lmG") != 0.0f, EqEngine::bell, param ("lmF"), param ("lmG"), q (param ("lmQ"), param ("lmG")));
        set (b[4], param ("hmG") != 0.0f, EqEngine::bell, param ("hmF"), param ("hmG"), q (param ("hmQ"), param ("hmG")));
        set (b[5], param ("hfG") != 0.0f, hb ? EqEngine::bell : EqEngine::highShelf, param ("hfF"), param ("hfG"), hb ? q (0.9f, param ("hfG")) : 0.71f);
    }

    int numNodes() const override { return 4; }
    std::pair<const char*, const char*> nodeParams (int i) const override
    {
        const char* f[] = { "lfF", "lmF", "hmF", "hfF" };
        const char* g[] = { "lfG", "lmG", "hmG", "hfG" };
        return { f[i], g[i] };
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Vocal Presence", { { "hpfOn", 1.0f }, { "hpf", 90.0f }, { "lmG", -3.0f }, { "lmF", 350.0f }, { "hmG", 3.0f }, { "hmF", 3200.0f }, { "hfG", 2.5f }, { "hfF", 10000.0f } } },
            { "Kick Weight", { { "lfG", 4.0f }, { "lfF", 60.0f }, { "lfBell", 1.0f }, { "lmG", -5.0f }, { "lmF", 380.0f }, { "lmQ", 1.5f }, { "hmG", 3.0f }, { "hmF", 3500.0f } } },
            { "Snare Crack", { { "hpfOn", 1.0f }, { "hpf", 80.0f }, { "lfG", 3.0f }, { "lfF", 200.0f }, { "lfBell", 1.0f }, { "hmG", 4.0f }, { "hmF", 5000.0f } } },
            { "Guitar Clean Up", { { "hpfOn", 1.0f }, { "hpf", 100.0f }, { "lmG", -4.0f }, { "lmF", 300.0f }, { "hmG", 2.0f }, { "hmF", 2500.0f }, { "lpfOn", 1.0f }, { "lpf", 12000.0f } } },
            { "Bass Definition", { { "hpfOn", 1.0f }, { "hpf", 30.0f }, { "lfG", 2.0f }, { "lfF", 80.0f }, { "lmG", -3.0f }, { "lmF", 250.0f }, { "hmG", 3.0f }, { "hmF", 1200.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Console EQ", "Console equaliser",
                 { { "Filters", { "hpfOn", "hpf", "lpfOn", "lpf" } },
                   { "Low", { "lfG", "lfF", "lfBell", "lmG", "lmF", "lmQ" } },
                   { "High", { "hmG", "hmF", "hmQ", "hfG", "hfF", "hfBell" } },
                   { "Color / output", { "qMode", "colorModel", "color", "output", "autoGain" } } },
                 false, VisualEngine::equalizer, "Mixing Engine MX-2026" };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ConsoleEqPlugin(); }
