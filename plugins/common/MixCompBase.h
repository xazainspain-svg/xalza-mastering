#pragma once
#include <JuceHeader.h>

namespace xalza
{
/** Base of the XAZA MIX compressors (FC1, OC1, BC1, VC1): external key, latency of the colour
    stage, gain-reduction report and the PluginBase auto gain (compensates compression, drive and
    colour; "output" / "makeup" pass through untouched). */
class MixCompBase : public PluginBase
{
public:
    explicit MixCompBase (juce::AudioProcessorValueTreeState::ParameterLayout l) : PluginBase (std::move (l), Options { true, true, true }) {}

    static void addCommon (juce::AudioProcessorValueTreeState::ParameterLayout& l, int colorModel, float color)
    {
        l.add (choiceParam ("key", "Key", { "Internal", "External" }, 0));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), colorModel));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, color, "%", 0));
        l.add (floatParam ("output", "Output", -24.0f, 24.0f, 0.0f, "dB", 1));
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        chain.prepare (sr, block, ch);
        setLatencySamples (chain.color.getLatencySamples());
    }

    /** Subclasses set chain.comp from their parameters; returns the gain into the compressor (dB). */
    virtual float configure() = 0;

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const auto inDb = configure();
        const bool ext = choice ("key") == 1 && hasSidechainSignal();
        const auto& key = ext ? sidechain() : buffer;
        const auto g = chain.process (buffer, key, ext, inDb, param ("mix") * 0.01f, param ("color") * 0.01f, choice ("colorModel"));
        reportGainReduction (juce::jmax (-60.0f, g));
        if (hasParam ("makeup")) applyGainRamp (buffer, "makeup");
        applyGainRamp (buffer, "output");
    }

protected:
    double fs = 48000.0;
    MixCompChain chain;
};
} // namespace xalza
