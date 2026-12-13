#include <JuceHeader.h>
using namespace xalza;

/** XAZA STEREOFIX: per-frequency stereo corrector. Phase fix rotates out-of-phase bins towards
    each other (mono compatible, channel levels kept), Mono below sums the lows, Balance fix
    centres per-frequency L/R imbalance (300 ms smoothing). */
class StereoFixPlugin : public SpectralPluginBase
{
public:
    StereoFixPlugin() : SpectralPluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("stereoFix", "Phase fix", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("monoBelow", "Mono below", 20.0f, 300.0f, 20.0f, "Hz", 0, 100.0f));   // 20 = off
        l.add (floatParam ("balanceFix", "Balance fix", 0.0f, 100.0f, 0.0f, "%", 0));
        addOutput (l);
        return l;
    }

    void configure (SpectralShaper::Settings& s) override
    {
        s.stereoFix = param ("stereoFix") * 0.01f;
        s.monoBelowHz = param ("monoBelow") > 21.0f ? param ("monoBelow") : 0.0f;
        s.balanceFix = param ("balanceFix") * 0.01f;
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Phase Rescue", { { "stereoFix", 70.0f } } },
            { "Mono Low + Fix", { { "stereoFix", 50.0f }, { "monoBelow", 110.0f } } },
            { "Center Balance", { { "stereoFix", 30.0f }, { "balanceFix", 60.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "StereoFix", "Stereo corrector",
                 { { "Correction", { "stereoFix", "monoBelow", "balanceFix" } },
                   { "Output", { "delta", "mix", "output", "latency" } } },
                 false, VisualEngine::vectorscope };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StereoFixPlugin(); }
